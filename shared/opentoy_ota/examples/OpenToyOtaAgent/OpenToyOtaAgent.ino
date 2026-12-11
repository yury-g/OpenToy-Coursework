/**
 * OpenToy Signed HTTPS OTA Agent — Compile-Only Reference Sketch (v0.2.0-ref)
 *
 * Compiles with Arduino-ESP32 3.3.10 for dual-slot OTA boards:
 * - Arduino Nesso N1 (esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB)
 * - Waveshare 1.47B  (esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,USBMode=hwcdc,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB)
 *
 * IMPORTANT: This standalone sketch uses fail-closed null BoardHealthAdapter probes and
 * unprovisioned TLS/trust roots by default. Integrate a real board display/peripheral health
 * adapter (such as the Delsarte Eye app) and pinned public verifying key/CA root before
 * deploying OTA candidate confirmation on hardware.
 */

#include <Arduino.h>
#include "OtaPolicy.h"
#include "Esp32HttpsOtaAdapter.h"

namespace {

constexpr const char *AGENT_VERSION = "0.2.0-ref";
#if defined(ARDUINO_Nesso_N1) || defined(CONFIG_IDF_TARGET_ESP32C6)
constexpr const char *BOARD_ID = "arduino-nesso-n1";
constexpr const char *BOARD_REV = "TPX00227-rev1";
constexpr const char *BOARD_CHIP = "esp32c6";
#else
constexpr const char *BOARD_ID = "waveshare-1.47b";
constexpr const char *BOARD_REV = "B-variant";
constexpr const char *BOARD_CHIP = "esp32s3";
#endif

// Fail-closed health callbacks: replace with real display/touch/peripheral probes when integrated into a board app.
bool probeDisplayUnimplemented(void *) { return false; }
bool probePeripheralsUnimplemented(void *) { return false; }
bool probeOtaInterface(void *) { return WiFi.getMode() != WIFI_MODE_MAX; }

const opentoy_ota::BoardHealthAdapter s_healthAdapter{
    probeDisplayUnimplemented,
    probePeripheralsUnimplemented,
    probeOtaInterface,
    nullptr,
    nullptr,
};

// Public production keys & TLS trust config remain unprovisioned in this compile-only reference sketch.
const opentoy_ota::TrustedKeySpec s_trustedKeys[1] = {{"unprovisioned", "production", nullptr}};
const opentoy_ota::TlsTrustConfig s_tlsTrust{};

opentoy_ota::Esp32SlotInfo s_slots{};
opentoy_ota::OtaSessionPolicy s_policy{};
opentoy_ota::WifiProvisionState s_wifi{};

void printStatus() {
    Serial.printf(
        "STATUS version=%s board=%s rev=%s chip=%s layout=app3M_fat9M_16MB slot=0x%lx inactive=0x%lx dual_ota=%d pending_verify=%d rollback_verified=%d sdk_rollback_macro=%d compile_only_reference=1 display_adapter=none_unimplemented wifi_setup=1 %s\n",
        AGENT_VERSION,
        BOARD_ID,
        BOARD_REV,
        BOARD_CHIP,
        static_cast<unsigned long>(s_slots.runningOffset),
        static_cast<unsigned long>(s_slots.inactiveOffset),
        s_slots.dualSlotAvailable ? 1 : 0,
        s_slots.pendingVerify ? 1 : 0,
        s_slots.bootloaderRollbackVerified ? 1 : 0,
        s_slots.appSdkRollbackFlag ? 1 : 0,
        s_wifi.redactedSummary().c_str());
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(150);
    s_slots = opentoy_ota::inspectEsp32Slots(false);
    opentoy_ota::DeviceTargetSpec spec{
        BOARD_ID,
        BOARD_REV,
        BOARD_CHIP,
        "app3M_fat9M_16MB",
        "ota-v1",
        s_slots.runningOffset,
        s_slots.inactiveOffset,
        s_slots.inactiveSize,
        s_slots.bootloaderRollbackVerified,
    };
    s_policy = opentoy_ota::OtaSessionPolicy(spec);
    if (s_slots.pendingVerify) {
        s_policy.enterPendingBootVerification(millis());
    }
    WiFi.mode(WIFI_OFF);
    printStatus();
}

void loop() {
    const uint32_t now = millis();
    if (s_policy.pendingBootVerify()) {
        const opentoy_ota::HealthSignals sig = opentoy_ota::sampleBoardHealth(s_healthAdapter);
        const opentoy_ota::OtaStage st = s_policy.tickHealth(now, sig);
        if (st == opentoy_ota::OtaStage::Confirmed) {
            opentoy_ota::confirmCandidateOrRollback(s_healthAdapter, false);
        } else if (st == opentoy_ota::OtaStage::RolledBack) {
            opentoy_ota::confirmCandidateOrRollback(s_healthAdapter, true);
        }
    }
    if (Serial.available()) {
        String line = Serial.readStringUntil('\n');
        line.trim();
        if (line == "?" || line == "status") {
            printStatus();
        } else if (line == "OT_WIFI_OPEN") {
            s_wifi.openSetupWindow(now);
            Serial.println(s_wifi.lastAck.c_str());
        } else if (opentoy_ota::WifiProvisionState::isWifiCommandLine(line.c_str())) {
            s_wifi.applySerialProvisionLine(line.c_str(), now);
            Serial.println(s_wifi.lastAck.c_str());
        } else if (line.startsWith("OT_OTA_PULL ")) {
            String url = line.substring(12);
            url.trim();
            if (!s_wifi.credentialsLoaded) {
                Serial.println("ERR OT_OTA_REJECTED reason=no_wifi_creds");
            } else {
                const opentoy_ota::OtaRejectReason rc = opentoy_ota::pullSignedManifestAndFirmware(
                    s_policy,
                    url.c_str(),
                    s_trustedKeys,
                    1U,
                    s_wifi.ssid,
                    s_wifi.passphrase,
                    s_tlsTrust);
                if (rc == opentoy_ota::OtaRejectReason::None) {
                    Serial.println("OK OT_OTA_STAGED_REBOOT_READY");
                    ESP.restart();
                } else {
                    Serial.printf("ERR OT_OTA_REJECTED code=%u\n", static_cast<unsigned>(rc));
                }
            }
        }
    }
    delay(10);
}
