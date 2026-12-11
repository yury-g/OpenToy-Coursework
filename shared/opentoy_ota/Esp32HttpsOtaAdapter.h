#pragma once
// SPDX-License-Identifier: MIT
/**
 * ESP32 Arduino core 3.3.10 (ESP-IDF 5.x) runtime adapter for verified TLS HTTPS pull OTA,
 * mbedTLS ECDSA P-256 verification, inactive OTA slot writing, and bootloader rollback confirmation.
 */

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_crt_bundle.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_task_wdt.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>

#include "OtaPolicy.h"

namespace opentoy_ota {

struct Esp32SlotInfo {
    uint32_t runningOffset = 0U;
    uint32_t inactiveOffset = 0U;
    uint32_t inactiveSize = 0U;
    bool dualSlotAvailable = false;
    bool pendingVerify = false;
    bool bootloaderRollbackConfigured = false;
};

inline Esp32SlotInfo inspectEsp32Slots() {
    Esp32SlotInfo info{};
    const esp_partition_t *running = esp_ota_get_running_partition();
    const esp_partition_t *next = esp_ota_get_next_update_partition(nullptr);
    if (running != nullptr) {
        info.runningOffset = running->address;
        esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
        if (esp_ota_get_state_partition(running, &st) == ESP_OK) {
            info.pendingVerify = (st == ESP_OTA_IMG_PENDING_VERIFY);
        }
    }
    if (next != nullptr && running != nullptr && next->address != running->address) {
        info.inactiveOffset = next->address;
        info.inactiveSize = next->size;
        info.dualSlotAvailable = true;
    }
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    info.bootloaderRollbackConfigured = true;
#else
    info.bootloaderRollbackConfigured = false;
#endif
    return info;
}

inline bool verifyEcdsaP256Spki(
    const char *pubSpkiPem,
    const uint8_t *msg,
    size_t msgLen,
    const uint8_t *derSig,
    size_t derSigLen) {
    if (!pubSpkiPem || !msg || !derSig || derSigLen == 0U) return false;
    uint8_t digest[32]{};
    mbedtls_sha256(msg, msgLen, digest, 0);

    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    bool ok = false;
    if (mbedtls_pk_parse_public_key(&pk, reinterpret_cast<const unsigned char *>(pubSpkiPem),
                                    std::strlen(pubSpkiPem) + 1U) == 0) {
        ok = (mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, digest, sizeof(digest), derSig, derSigLen) == 0);
    }
    mbedtls_pk_free(&pk);
    return ok;
}

inline bool confirmCandidateOrRollback(const HealthSignals &signals, bool forceRollback = false) {
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running == nullptr) return false;
    esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
    if (esp_ota_get_state_partition(running, &st) != ESP_OK) return false;
    if (st != ESP_OTA_IMG_PENDING_VERIFY) return true;

    if (forceRollback || !signals.displayReady || !signals.requiredPeripheralsReady || !signals.otaInterfaceReady) {
        esp_ota_mark_app_invalid_rollback_and_reboot();
        return false;
    }
    return esp_ota_mark_app_valid_cancel_rollback() == ESP_OK;
}

inline OtaRejectReason pullHttpsFirmwareToInactiveSlot(
    OtaSessionPolicy &policy,
    const ManifestView &manifest,
    const char *wifiSsid,
    const char *wifiPass,
    const char *rootCaPem) {
    if (rootCaPem == nullptr || rootCaPem[0] == '\0') {
        return OtaRejectReason::UntrustedOrInvalidSignature;
    }
    const OtaRejectReason gate = policy.beginPull(manifest);
    if (gate != OtaRejectReason::None) {
        return gate;
    }
    const esp_partition_t *targetPart = esp_ota_get_next_update_partition(nullptr);
    const esp_partition_t *runningPart = esp_ota_get_running_partition();
    if (targetPart == nullptr || runningPart == nullptr || targetPart->address == runningPart->address) {
        return OtaRejectReason::NoInactiveSlot;
    }

    WiFi.mode(WIFI_STA);
    WiFi.begin(wifiSsid, wifiPass);
    const uint32_t wifiStart = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - wifiStart) < 15000U) {
        delay(100);
    }
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.disconnect(true, true);
        WiFi.mode(WIFI_OFF);
        return OtaRejectReason::RetryExhausted;
    }

    OtaRejectReason finalResult = OtaRejectReason::RetryExhausted;
    for (uint8_t attempt = 0; attempt <= MAX_PULL_RETRIES; ++attempt) {
        if (attempt > 0U && !policy.restartTransferFromZero()) break;

        WiFiClientSecure client;
        // Strict verified TLS against pinned release-origin CA certificate (never client.setInsecure()).
        client.setCACert(rootCaPem);
        HTTPClient http;
        if (!http.begin(client, manifest.artifactUrl)) {
            if (!policy.onNetworkInterruption()) {
                finalResult = OtaRejectReason::RetryExhausted;
                break;
            }
            continue;
        }
        const int code = http.GET();
        if (code != HTTP_CODE_OK) {
            http.end();
            if (!policy.onNetworkInterruption()) {
                finalResult = OtaRejectReason::RetryExhausted;
                break;
            }
            continue;
        }

        esp_ota_handle_t otaHandle = 0;
        if (esp_ota_begin(targetPart, manifest.byteLength, &otaHandle) != ESP_OK) {
            http.end();
            finalResult = OtaRejectReason::TruncatedOrCorruptImage;
            break;
        }

        mbedtls_sha256_context shaCtx;
        mbedtls_sha256_init(&shaCtx);
        mbedtls_sha256_starts(&shaCtx, 0);

        WiFiClient *stream = http.getStreamPtr();
        uint8_t buf[1024]{};
        bool streamErr = false;
        while (http.connected() && policy.bytesStaged() < manifest.byteLength) {
            const size_t avail = stream->available();
            if (avail == 0U) {
                delay(5);
                continue;
            }
            const size_t toRead = (avail > sizeof(buf)) ? sizeof(buf) : avail;
            const int got = stream->readBytes(buf, toRead);
            if (got <= 0) {
                streamErr = true;
                break;
            }
            if (!policy.ingestChunk(buf, static_cast<size_t>(got)) ||
                esp_ota_write(otaHandle, buf, static_cast<size_t>(got)) != ESP_OK) {
                streamErr = true;
                break;
            }
            mbedtls_sha256_update(&shaCtx, buf, static_cast<size_t>(got));
        }
        http.end();

        if (streamErr || policy.bytesStaged() != manifest.byteLength) {
            esp_ota_abort(otaHandle);
            mbedtls_sha256_free(&shaCtx);
            if (!policy.onNetworkInterruption()) {
                finalResult = OtaRejectReason::RetryExhausted;
                break;
            }
            continue;
        }

        uint8_t digest[32]{};
        mbedtls_sha256_finish(&shaCtx, digest);
        mbedtls_sha256_free(&shaCtx);
        char hexDigest[65]{};
        for (size_t i = 0; i < 32U; ++i) {
            std::snprintf(hexDigest + i * 2U, 3U, "%02x", digest[i]);
        }

        const bool endOk = (esp_ota_end(otaHandle) == ESP_OK);
        finalResult = policy.finishAndActivate(hexDigest, endOk);
        if (finalResult == OtaRejectReason::None) {
            if (esp_ota_set_boot_partition(targetPart) == ESP_OK) {
                WiFi.disconnect(true, true);
                WiFi.mode(WIFI_OFF);
                return OtaRejectReason::None;
            }
            finalResult = OtaRejectReason::TruncatedOrCorruptImage;
        }
        break;
    }

    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    return finalResult;
}

} // namespace opentoy_ota
