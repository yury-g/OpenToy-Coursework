/**
 * OpenToy Signed HTTPS OTA Agent Reference Sketch (v0.1.0-ota)
 *
 * Compiles with Arduino-ESP32 3.3.10 for dual-slot OTA boards:
 * - Arduino Nesso N1 (esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB)
 * - Waveshare 1.47B  (esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,USBMode=hwcdc,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB)
 *
 * Radio remains OFF at boot; Wi-Fi credentials are accepted only during an explicit local
 * USB setup window and never logged or committed.
 */

#include <Arduino.h>
#include "OtaPolicy.h"
#include "Esp32HttpsOtaAdapter.h"

namespace {

constexpr const char *AGENT_VERSION = "0.1.0-ota";
#if defined(ARDUINO_Nesso_N1) || defined(CONFIG_IDF_TARGET_ESP32C6)
constexpr const char *BOARD_ID = "arduino-nesso-n1";
constexpr const char *BOARD_REV = "TPX00227-rev1";
constexpr const char *BOARD_CHIP = "esp32c6";
#else
constexpr const char *BOARD_ID = "waveshare-1.47b";
constexpr const char *BOARD_REV = "B-variant";
constexpr const char *BOARD_CHIP = "esp32s3";
#endif

opentoy_ota::Esp32SlotInfo s_slots{};
opentoy_ota::OtaSessionPolicy s_policy{};
opentoy_ota::WifiProvisionState s_wifi{};
opentoy_ota::HealthSignals s_health{true, true, true, false};

void printStatus() {
    Serial.printf(
        "STATUS version=%s board=%s rev=%s chip=%s slot=0x%lx inactive=0x%lx dual_ota=%d pending_verify=%d rollback_cfg=%d %s\n",
        AGENT_VERSION,
        BOARD_ID,
        BOARD_REV,
        BOARD_CHIP,
        static_cast<unsigned long>(s_slots.runningOffset),
        static_cast<unsigned long>(s_slots.inactiveOffset),
        s_slots.dualSlotAvailable ? 1 : 0,
        s_slots.pendingVerify ? 1 : 0,
        s_slots.bootloaderRollbackConfigured ? 1 : 0,
        s_wifi.redactedSummary().c_str());
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(150);
    s_slots = opentoy_ota::inspectEsp32Slots();
    opentoy_ota::DeviceTargetSpec spec{
        BOARD_ID,
        BOARD_REV,
        BOARD_CHIP,
        "app3M_fat9M_16MB",
        "ota-v1",
        s_slots.runningOffset,
        s_slots.inactiveOffset,
        s_slots.inactiveSize,
        s_slots.bootloaderRollbackConfigured,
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
        const opentoy_ota::OtaStage st = s_policy.tickHealth(now, s_health);
        if (st == opentoy_ota::OtaStage::Confirmed) {
            opentoy_ota::confirmCandidateOrRollback(s_health, false);
        } else if (st == opentoy_ota::OtaStage::RolledBack) {
            opentoy_ota::confirmCandidateOrRollback(s_health, true);
        }
    }
    if (Serial.available()) {
        String line = Serial.readStringUntil('\n');
        line.trim();
        if (line == "?" || line == "status") {
            printStatus();
        } else if (line == "OT_WIFI_OPEN") {
            s_wifi.openSetupWindow(now);
            Serial.println("OK OT_WIFI_WINDOW_OPEN");
        } else if (s_wifi.applySerialProvisionLine(line.c_str(), now)) {
            Serial.println("OK OT_WIFI_PROVISIONED_REDACTED");
        }
    }
    delay(10);
}
