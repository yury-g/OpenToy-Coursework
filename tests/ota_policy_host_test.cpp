// SPDX-License-Identifier: MIT
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../shared/opentoy_ota/OtaPolicy.h"

using namespace opentoy_ota;

static DeviceTargetSpec makeNessoDualSlot(uint32_t runningOffset, uint32_t inactiveOffset) {
    DeviceTargetSpec t{};
    t.boardId = "arduino-nesso-n1";
    t.revision = "TPX00227-rev1";
    t.chip = "esp32c6";
    t.layoutId = "app3M_fat9M_16MB";
    t.assetCompat = "ota-v1";
    t.runningSlotOffset = runningOffset;
    t.inactiveSlotOffset = inactiveOffset;
    t.inactiveSlotSize = 3145728U;
    t.bootloaderRollbackVerified = true;
    return t;
}

static ManifestView makeValidManifest() {
    ManifestView m{};
    m.schemaVersion = "opentoy.release.v1";
    m.releaseId = "nesso-ota-0.2.0";
    m.version = "0.2.0";
    m.channel = "stable";
    m.boardId = "arduino-nesso-n1";
    m.revision = "TPX00227-rev1";
    m.chip = "esp32c6";
    m.layoutId = "app3M_fat9M_16MB";
    m.assetCompat = "ota-v1";
    m.artifactUrl = "https://yury-g.github.io/OpenToy-Coursework/installer/releases/nesso.bin";
    m.expectedSha256Hex = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    m.keyId = "opentoy-prod-1";
    m.isCiTestKey = false;
    m.allowCiTestKeys = false;
    m.signatureVerified = true;
    m.byteLength = 512U;
    m.expectedMagic = 0xE9U;
    return m;
}

static void testSlotEnforcementAndRollbackPolicy() {
    // 1. Refuse 1-slot boards (e.g. Waveshare 1.85C factory or 7-inch/1.47B huge_app)
    DeviceTargetSpec oneSlot = makeNessoDualSlot(0x10000U, 0U);
    OtaSessionPolicy onePolicy(oneSlot);
    assert(onePolicy.beginPull(makeValidManifest()) == OtaRejectReason::NoInactiveSlot);
    assert(!onePolicy.slotActivated());

    // 2. Refuse unverified bootloader rollback
    DeviceTargetSpec noRb = makeNessoDualSlot(0x10000U, 0x310000U);
    noRb.bootloaderRollbackVerified = false;
    OtaSessionPolicy noRbPolicy(noRb);
    assert(noRbPolicy.beginPull(makeValidManifest()) == OtaRejectReason::BootloaderRollbackUnverified);
}

static void testManifestAndNegativeImageCases() {
    const DeviceTargetSpec slotA = makeNessoDualSlot(0x10000U, 0x310000U);
    {
        OtaSessionPolicy p(slotA);
        ManifestView m = makeValidManifest();
        m.signatureVerified = false;
        assert(p.beginPull(m) == OtaRejectReason::UntrustedOrInvalidSignature);
    }
    {
        OtaSessionPolicy p(slotA);
        ManifestView m = makeValidManifest();
        m.isCiTestKey = true;
        m.allowCiTestKeys = false;
        assert(p.beginPull(m) == OtaRejectReason::CiKeyRejected);
    }
    {
        OtaSessionPolicy p(slotA);
        ManifestView m = makeValidManifest();
        m.artifactUrl = "http://yury-g.github.io/OpenToy-Coursework/fw.bin";
        assert(p.beginPull(m) == OtaRejectReason::UrlOutsideAllowlist);
    }
    {
        OtaSessionPolicy p(slotA);
        ManifestView m = makeValidManifest();
        m.artifactUrl = "https://evil.example.com/fw.bin";
        assert(p.beginPull(m) == OtaRejectReason::UrlOutsideAllowlist);
    }
    {
        OtaSessionPolicy p(slotA);
        ManifestView m = makeValidManifest();
        m.boardId = "waveshare-1.85c-rev2";
        assert(p.beginPull(m) == OtaRejectReason::BoardOrRevisionMismatch);
    }
    {
        OtaSessionPolicy p(slotA);
        ManifestView m = makeValidManifest();
        m.layoutId = "huge_app";
        assert(p.beginPull(m) == OtaRejectReason::LayoutMismatch);
    }
    {
        OtaSessionPolicy p(slotA);
        ManifestView m = makeValidManifest();
        m.assetCompat = "ota-v99";
        assert(p.beginPull(m) == OtaRejectReason::AssetIncompatible);
    }
    {
        OtaSessionPolicy p(slotA);
        ManifestView m = makeValidManifest();
        m.byteLength = slotA.inactiveSlotSize + 1U;
        assert(p.beginPull(m) == OtaRejectReason::OversizeImage);
    }
    {
        // Reject bad ESP image magic byte on first chunk
        OtaSessionPolicy p(slotA);
        assert(p.beginPull(makeValidManifest()) == OtaRejectReason::None);
        uint8_t bad[4] = {0x00U, 0x01U, 0x02U, 0x03U};
        assert(!p.ingestChunk(bad, sizeof(bad)));
        assert(p.lastReject() == OtaRejectReason::InvalidImageMagic);
        assert(!p.slotActivated());
    }
}

static void testNetworkRetryFromZeroAndABASlots() {
    std::vector<uint8_t> goodChunk(256U, 0xA5U);
    goodChunk[0] = 0xE9U;
    ManifestView m = makeValidManifest();

    // Slot A (0x10000) pulling into Slot B (0x310000), interrupted mid-transfer, retries from byte 0
    {
        OtaSessionPolicy p(makeNessoDualSlot(0x10000U, 0x310000U));
        assert(p.beginPull(m) == OtaRejectReason::None);
        assert(p.ingestChunk(goodChunk.data(), 256U));
        assert(p.bytesStaged() == 256U);

        assert(p.onNetworkInterruption());
        assert(p.stage() == OtaStage::RetryWaitFromZero);
        assert(p.bytesStaged() == 0U);
        assert(!p.slotActivated());

        assert(p.restartTransferFromZero());
        assert(p.ingestChunk(goodChunk.data(), 256U));
        assert(p.ingestChunk(goodChunk.data(), 256U));

        // Corrupt digest rejected without activating slot
        OtaSessionPolicy pBadSha(makeNessoDualSlot(0x10000U, 0x310000U));
        assert(pBadSha.beginPull(m) == OtaRejectReason::None);
        assert(pBadSha.ingestChunk(goodChunk.data(), 256U));
        assert(pBadSha.ingestChunk(goodChunk.data(), 256U));
        assert(pBadSha.finishAndActivate("ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff", true) ==
               OtaRejectReason::TruncatedOrCorruptImage);
        assert(!pBadSha.slotActivated());

        // Clean digest activates inactive slot
        assert(p.finishAndActivate(m.expectedSha256Hex, true) == OtaRejectReason::None);
        assert(p.slotActivated() && p.stage() == OtaStage::ReadyToReboot);
    }

    // Slot B (0x310000) pulling back to Slot A (0x10000) + retry exhaustion
    {
        OtaSessionPolicy pB(makeNessoDualSlot(0x310000U, 0x10000U));
        assert(pB.beginPull(m) == OtaRejectReason::None);
        assert(pB.onNetworkInterruption()); // retry 1
        assert(pB.restartTransferFromZero());
        assert(pB.onNetworkInterruption()); // retry 2
        assert(pB.restartTransferFromZero());
        assert(pB.onNetworkInterruption()); // retry 3
        assert(pB.restartTransferFromZero());
        assert(!pB.onNetworkInterruption()); // exhausted
        assert(pB.lastReject() == OtaRejectReason::RetryExhausted);
    }
}

static void testHealthConfirmationWatchdogRollbackAndWifiRedaction() {
    // 1. Healthy boot confirms after settle period AND keeps breaking migration deferred until confirmed
    {
        OtaSessionPolicy p(makeNessoDualSlot(0x310000U, 0x10000U));
        p.enterPendingBootVerification(1000U);
        assert(p.pendingBootVerify());
        assert(!p.canRunBreakingSettingsMigration());

        // Optional unplugged accessory error MUST NOT block candidate confirmation
        HealthSignals sig{true, true, true, true};
        assert(p.tickHealth(2500U, sig) == OtaStage::PendingFirstBootHealth);
        assert(!p.canRunBreakingSettingsMigration());
        assert(p.tickHealth(4100U, sig) == OtaStage::PendingFirstBootHealth);
        assert(p.tickHealth(5600U, sig) == OtaStage::Confirmed);
        assert(!p.pendingBootVerify());
        assert(p.canRunBreakingSettingsMigration());
    }

    // 2. Display / required peripheral hang triggers watchdog rollback and keeps migration deferred
    {
        OtaSessionPolicy p(makeNessoDualSlot(0x310000U, 0x10000U));
        p.enterPendingBootVerification(1000U);
        HealthSignals bad{false, true, true, false};
        assert(p.tickHealth(5000U, bad) == OtaStage::PendingFirstBootHealth);
        assert(p.tickHealth(11500U, bad) == OtaStage::RolledBack);
        assert(p.settingsMigrationDeferred());
    }

    // 3. Explicit Wi-Fi opt-in window + credential redaction in telemetry
    {
        WifiProvisionState wifi{};
        assert(!wifi.applySerialProvisionLine("OT_WIFI_SET LabNet\tSecretPass123", 1000U)); // closed window rejected
        wifi.openSetupWindow(1000U);
        assert(wifi.applySerialProvisionLine("OT_WIFI_SET LabNet\tSecretPass123", 5000U));
        const std::string summary = wifi.redactedSummary();
        assert(summary.find("LabNet") == std::string::npos);
        assert(summary.find("SecretPass123") == std::string::npos);
        assert(summary.find("redacted") != std::string::npos);
        wifi.closeAndClearSensitive();
        assert(wifi.passphrase[0] == '\0');
    }
}

int main() {
    testSlotEnforcementAndRollbackPolicy();
    testManifestAndNegativeImageCases();
    testNetworkRetryFromZeroAndABASlots();
    testHealthConfirmationWatchdogRollbackAndWifiRedaction();
    std::printf("PASS: all OpenToy OtaPolicy C++17 host tests passed.\n");
    return 0;
}
