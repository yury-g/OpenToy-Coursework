#pragma once
// SPDX-License-Identifier: MIT
/**
 * ESP32 Arduino core 3.3.10 (ESP-IDF 5.x) runtime adapter for verified TLS HTTPS pull OTA,
 * canonical manifest download + mbedTLS ECDSA P-256 verification, bounded deadlines,
 * inactive OTA slot writing, and bootloader rollback confirmation.
 */

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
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
    bool appSdkRollbackFlag = false;
    bool runtimeRollbackObserved = false;
    bool bootloaderRollbackVerified = false;
};

struct TlsTrustConfig {
    const char *rootCaPem = nullptr;
    const uint8_t *crtBundle = nullptr;
    size_t crtBundleSize = 0U;
};

inline bool configureTlsClient(WiFiClientSecure &client, const TlsTrustConfig &tls) {
    // Never call setInsecure() or setCACertBundle(nullptr).
    if (tls.crtBundle != nullptr && tls.crtBundleSize > 0U) {
        client.setCACertBundle(tls.crtBundle, tls.crtBundleSize);
        return true;
    }
    if (tls.rootCaPem != nullptr && tls.rootCaPem[0] != '\0') {
        client.setCACert(tls.rootCaPem);
        return true;
    }
    return false;
}

inline Esp32SlotInfo inspectEsp32Slots(bool verifiedRollbackFromEnrollment = false) {
    Esp32SlotInfo info{};
    const esp_partition_t *running = esp_ota_get_running_partition();
    const esp_partition_t *next = esp_ota_get_next_update_partition(nullptr);
    if (running != nullptr) {
        info.runningOffset = running->address;
        esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
        if (esp_ota_get_state_partition(running, &st) == ESP_OK) {
            info.pendingVerify = (st == ESP_OTA_IMG_PENDING_VERIFY);
            info.runtimeRollbackObserved = info.pendingVerify;
        }
    }
    if (next != nullptr && running != nullptr && next->address != running->address) {
        info.inactiveOffset = next->address;
        info.inactiveSize = next->size;
        info.dualSlotAvailable = true;
    }
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    info.appSdkRollbackFlag = true;
#else
    info.appSdkRollbackFlag = false;
#endif
    // Bootloader rollback support cannot be assumed from app SDK macro alone.
    info.bootloaderRollbackVerified = info.runtimeRollbackObserved || verifiedRollbackFromEnrollment;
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

inline bool confirmCandidateOrRollback(const BoardHealthAdapter &healthAdapter, bool forceRollback = false) {
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running == nullptr) return false;
    esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
    if (esp_ota_get_state_partition(running, &st) != ESP_OK) return false;
    if (st != ESP_OTA_IMG_PENDING_VERIFY) return true;

    const HealthSignals signals = sampleBoardHealth(healthAdapter);
    if (forceRollback || !signals.displayReady || !signals.requiredPeripheralsReady || !signals.otaInterfaceReady) {
        esp_ota_mark_app_invalid_rollback_and_reboot();
        return false;
    }
    return esp_ota_mark_app_valid_cancel_rollback() == ESP_OK;
}

inline bool connectWifiTemporary(const char *wifiSsid, const char *wifiPass, uint32_t timeoutMs = 15000U) {
    if (wifiSsid == nullptr || wifiSsid[0] == '\0') return false;
    WiFi.mode(WIFI_STA);
    WiFi.begin(wifiSsid, (wifiPass != nullptr) ? wifiPass : "");
    const uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeoutMs) {
        delay(100);
    }
    if (WiFi.status() == WL_CONNECTED) {
        return true;
    }
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    return false;
}

inline void disconnectWifiCleanly() {
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
}

inline OtaRejectReason fetchBoundedManifestOverConnectedWifi(
    const char *manifestUrl,
    const char *allowedOriginPrefix,
    const TlsTrustConfig &tls,
    const DownloadBudget &budget,
    std::vector<uint8_t> &outJson) {
    outJson.clear();
    if (!isCanonicalHttpsUrlAllowed(manifestUrl, allowedOriginPrefix)) {
        return OtaRejectReason::UrlOutsideAllowlist;
    }
    WiFiClientSecure client;
    if (!configureTlsClient(client, tls)) {
        return OtaRejectReason::UntrustedOrInvalidSignature;
    }
    HTTPClient http;
    http.setConnectTimeout(static_cast<int32_t>(budget.connectTimeoutMs));
    http.setTimeout(static_cast<uint16_t>(budget.readIdleTimeoutMs > 65535U ? 65535U : budget.readIdleTimeoutMs));
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

    if (!http.begin(client, manifestUrl)) {
        return OtaRejectReason::RetryExhausted;
    }
    const int code = http.GET();
    const OtaRejectReason redirCheck = validateRedirectTarget(code, nullptr, allowedOriginPrefix, budget, 0U);
    if (redirCheck != OtaRejectReason::None) {
        http.end();
        return redirCheck;
    }
    if (code != HTTP_CODE_OK) {
        http.end();
        return OtaRejectReason::RetryExhausted;
    }

    const int contentLen = http.getSize();
    if (contentLen > static_cast<int>(MAX_MANIFEST_BYTES)) {
        http.end();
        return OtaRejectReason::MalformedManifest;
    }

    WiFiClient *stream = http.getStreamPtr();
    DownloadDeadlineTracker tracker;
    tracker.start(millis());
    uint8_t buf[512]{};

    while (true) {
        const size_t avail = stream->available();
        if (avail == 0U) {
            if (!http.connected() || (contentLen >= 0 && outJson.size() >= static_cast<size_t>(contentLen))) {
                break;
            }
            if (tracker.checkTick(millis(), 0U, budget) != OtaRejectReason::None) {
                http.end();
                outJson.clear();
                return OtaRejectReason::DownloadTimeoutOrStall;
            }
            delay(5);
            continue;
        }
        const size_t toRead = (avail > sizeof(buf)) ? sizeof(buf) : avail;
        const int got = stream->readBytes(buf, toRead);
        if (got <= 0) {
            break;
        }
        if (outJson.size() + static_cast<size_t>(got) > MAX_MANIFEST_BYTES) {
            http.end();
            outJson.clear();
            return OtaRejectReason::MalformedManifest;
        }
        if (tracker.checkTick(millis(), static_cast<size_t>(got), budget) != OtaRejectReason::None) {
            http.end();
            outJson.clear();
            return OtaRejectReason::DownloadTimeoutOrStall;
        }
        outJson.insert(outJson.end(), buf, buf + got);
        if (contentLen >= 0 && outJson.size() >= static_cast<size_t>(contentLen)) {
            break;
        }
    }
    http.end();
    if (contentLen >= 0 && outJson.size() != static_cast<size_t>(contentLen)) {
        outJson.clear();
        return OtaRejectReason::MalformedManifest;
    }
    return outJson.empty() ? OtaRejectReason::MalformedManifest : OtaRejectReason::None;
}

inline OtaRejectReason pullVerifiedFirmwareOverConnectedWifi(
    OtaSessionPolicy &policy,
    const VerifiedManifest &verified,
    const TlsTrustConfig &tls,
    const DownloadBudget &budget = DownloadBudget{},
    const char *allowedOriginPrefix = "https://yury-g.github.io/OpenToy-Coursework/installer/releases/",
    bool allowCiTestKeys = false) {
    const OtaRejectReason gate = policy.beginPull(verified, allowedOriginPrefix, allowCiTestKeys);
    if (gate != OtaRejectReason::None) {
        return gate;
    }
    const esp_partition_t *targetPart = esp_ota_get_next_update_partition(nullptr);
    const esp_partition_t *runningPart = esp_ota_get_running_partition();
    if (targetPart == nullptr || runningPart == nullptr || targetPart->address == runningPart->address) {
        return OtaRejectReason::NoInactiveSlot;
    }

    OtaRejectReason finalResult = OtaRejectReason::RetryExhausted;
    for (uint8_t attempt = 0; attempt <= MAX_PULL_RETRIES; ++attempt) {
        if (attempt > 0U && !policy.restartTransferFromZero()) break;

        WiFiClientSecure client;
        if (!configureTlsClient(client, tls)) {
            return OtaRejectReason::UntrustedOrInvalidSignature;
        }
        HTTPClient http;
        http.setConnectTimeout(static_cast<int32_t>(budget.connectTimeoutMs));
        http.setTimeout(static_cast<uint16_t>(budget.readIdleTimeoutMs > 65535U ? 65535U : budget.readIdleTimeoutMs));
        http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

        if (!http.begin(client, verified.artifactUrl().c_str())) {
            if (!policy.onNetworkInterruption()) {
                finalResult = OtaRejectReason::RetryExhausted;
                break;
            }
            continue;
        }
        const int code = http.GET();
        const OtaRejectReason redirCheck = validateRedirectTarget(code, nullptr, allowedOriginPrefix, budget, 0U);
        if (redirCheck != OtaRejectReason::None) {
            http.end();
            return redirCheck;
        }
        if (code != HTTP_CODE_OK) {
            http.end();
            if (!policy.onNetworkInterruption()) {
                finalResult = OtaRejectReason::RetryExhausted;
                break;
            }
            continue;
        }

        const int contentLen = http.getSize();
        if (contentLen >= 0 && static_cast<uint32_t>(contentLen) != verified.byteLength()) {
            http.end();
            return OtaRejectReason::TruncatedOrCorruptImage;
        }

        esp_ota_handle_t otaHandle = 0;
        if (esp_ota_begin(targetPart, verified.byteLength(), &otaHandle) != ESP_OK) {
            http.end();
            return OtaRejectReason::TruncatedOrCorruptImage;
        }

        mbedtls_sha256_context shaCtx;
        mbedtls_sha256_init(&shaCtx);
        mbedtls_sha256_starts(&shaCtx, 0);

        WiFiClient *stream = http.getStreamPtr();
        uint8_t buf[1024]{};
        bool streamErr = false;
        bool stalled = false;
        DownloadDeadlineTracker tracker;
        tracker.start(millis());

        while (policy.bytesStaged() < verified.byteLength()) {
            const size_t avail = stream->available();
            if (avail == 0U) {
                if (!http.connected()) {
                    streamErr = true;
                    break;
                }
                if (tracker.checkTick(millis(), 0U, budget) != OtaRejectReason::None) {
                    stalled = true;
                    break;
                }
                delay(5);
                continue;
            }
            const size_t remaining = verified.byteLength() - policy.bytesStaged();
            const size_t toRead = (avail > sizeof(buf)) ? sizeof(buf) : avail;
            const size_t capped = (toRead > remaining) ? remaining : toRead;
            const int got = stream->readBytes(buf, capped);
            if (got <= 0) {
                streamErr = true;
                break;
            }
            if (tracker.checkTick(millis(), static_cast<size_t>(got), budget) != OtaRejectReason::None) {
                stalled = true;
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

        if (stalled) {
            esp_ota_abort(otaHandle);
            mbedtls_sha256_free(&shaCtx);
            policy.failDownloadStallOrTimeout();
            return OtaRejectReason::DownloadTimeoutOrStall;
        }
        if (streamErr || policy.bytesStaged() != verified.byteLength()) {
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
                return OtaRejectReason::None;
            }
            finalResult = OtaRejectReason::TruncatedOrCorruptImage;
        }
        break;
    }

    return finalResult;
}

inline OtaRejectReason pullSignedManifestAndFirmware(
    OtaSessionPolicy &policy,
    const char *manifestUrl,
    const TrustedKeySpec *trustedKeys,
    size_t trustedKeyCount,
    const char *wifiSsid,
    const char *wifiPass,
    const TlsTrustConfig &tls,
    const DownloadBudget &budget = DownloadBudget{},
    const char *allowedOriginPrefix = "https://yury-g.github.io/OpenToy-Coursework/installer/releases/",
    bool allowCiTestKeys = false) {
    if (!isCanonicalHttpsUrlAllowed(manifestUrl, allowedOriginPrefix)) {
        return OtaRejectReason::UrlOutsideAllowlist;
    }
    if (!connectWifiTemporary(wifiSsid, wifiPass)) {
        return OtaRejectReason::RetryExhausted;
    }

    std::vector<uint8_t> manifestJson;
    OtaRejectReason rc = fetchBoundedManifestOverConnectedWifi(
        manifestUrl, allowedOriginPrefix, tls, budget, manifestJson);
    if (rc != OtaRejectReason::None) {
        disconnectWifiCleanly();
        return rc;
    }

    VerifiedManifest verified;
    OtaRejectReason verifyReject = OtaRejectReason::UntrustedOrInvalidSignature;
    if (!SignedManifestVerifier::verifyAndBind(
            manifestJson.data(),
            manifestJson.size(),
            trustedKeys,
            trustedKeyCount,
            verifyEcdsaP256Spki,
            allowCiTestKeys,
            verified,
            &verifyReject)) {
        disconnectWifiCleanly();
        return verifyReject;
    }

    rc = pullVerifiedFirmwareOverConnectedWifi(
        policy, verified, tls, budget, allowedOriginPrefix, allowCiTestKeys);
    disconnectWifiCleanly();
    return rc;
}

} // namespace opentoy_ota
