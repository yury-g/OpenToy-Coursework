#pragma once
// SPDX-License-Identifier: MIT
/**
 * Portable C++17 signed inactive-slot OTA state machine, manifest verifier,
 * bounded retry/rollback gate, startup health monitor, and redacted local Wi-Fi provisioning.
 */

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>

namespace opentoy_ota {

static constexpr uint8_t MAX_PULL_RETRIES = 3U;
static constexpr uint32_t DEFAULT_HEALTH_SETTLE_MS = 3000U;
static constexpr uint32_t DEFAULT_WATCHDOG_TIMEOUT_MS = 10000U;
static constexpr uint32_t WIFI_OPT_IN_WINDOW_MS = 120000U;

enum class OtaRejectReason : uint8_t {
    None = 0,
    NoInactiveSlot,
    BootloaderRollbackUnverified,
    UntrustedOrInvalidSignature,
    CiKeyRejected,
    UrlOutsideAllowlist,
    BoardOrRevisionMismatch,
    LayoutMismatch,
    AssetIncompatible,
    OversizeImage,
    TruncatedOrCorruptImage,
    InvalidImageMagic,
    RetryExhausted,
    PendingConfirmBlocksMigration,
};

enum class OtaStage : uint8_t {
    Idle = 0,
    ValidatingManifest,
    DownloadingToInactiveSlot,
    RetryWaitFromZero,
    VerifyingStagedImage,
    ReadyToReboot,
    PendingFirstBootHealth,
    Confirmed,
    RolledBack,
    Rejected,
};

struct DeviceTargetSpec {
    const char *boardId = "";
    const char *revision = "";
    const char *chip = "";
    const char *layoutId = "";
    const char *assetCompat = "";
    uint32_t runningSlotOffset = 0;
    uint32_t inactiveSlotOffset = 0;
    uint32_t inactiveSlotSize = 0;
    bool bootloaderRollbackVerified = false;
};

struct ManifestView {
    const char *schemaVersion = "";
    const char *releaseId = "";
    const char *version = "";
    const char *channel = "";
    const char *boardId = "";
    const char *revision = "";
    const char *chip = "";
    const char *layoutId = "";
    const char *assetCompat = "";
    const char *artifactUrl = "";
    const char *expectedSha256Hex = "";
    const char *keyId = "";
    bool isCiTestKey = false;
    bool allowCiTestKeys = false;
    bool signatureVerified = false;
    uint32_t byteLength = 0;
    uint8_t expectedMagic = 0xE9U;
};

struct HealthSignals {
    bool displayReady = false;
    bool requiredPeripheralsReady = false;
    bool otaInterfaceReady = false;
    bool optionalAccessoryError = false;
};

struct WifiProvisionState {
    bool optInWindowOpen = false;
    uint32_t windowOpenedMs = 0U;
    bool credentialsLoaded = false;
    char ssid[33] = {};
    char passphrase[64] = {};

    void openSetupWindow(uint32_t nowMs) {
        optInWindowOpen = true;
        windowOpenedMs = nowMs;
    }

    void closeAndClearSensitive() {
        optInWindowOpen = false;
        std::memset(passphrase, 0, sizeof(passphrase));
    }

    bool applySerialProvisionLine(const char *line, uint32_t nowMs) {
        if (!optInWindowOpen || line == nullptr) return false;
        if ((nowMs - windowOpenedMs) > WIFI_OPT_IN_WINDOW_MS) {
            closeAndClearSensitive();
            return false;
        }
        static constexpr char kPrefix[] = "OT_WIFI_SET ";
        static constexpr size_t kPrefixLen = sizeof(kPrefix) - 1U;
        if (std::strncmp(line, kPrefix, kPrefixLen) != 0) return false;
        const char *rest = line + kPrefixLen;
        const char *tab = std::strchr(rest, '\t');
        if (tab == nullptr) return false;
        const size_t ssidLen = static_cast<size_t>(tab - rest);
        const char *passStart = tab + 1;
        const size_t passLen = std::strlen(passStart);
        if (ssidLen == 0U || ssidLen >= sizeof(ssid) || passLen >= sizeof(passphrase)) {
            return false;
        }
        std::memcpy(ssid, rest, ssidLen);
        ssid[ssidLen] = '\0';
        std::memcpy(passphrase, passStart, passLen);
        passphrase[passLen] = '\0';
        credentialsLoaded = true;
        return true;
    }

    std::string redactedSummary() const {
        return std::string("wifi_opt_in=") + (optInWindowOpen ? "1" : "0") +
               " wifi_creds=" + (credentialsLoaded ? "configured(redacted)" : "none");
    }
};

inline bool urlMatchesAllowlist(const char *url, const char *allowedPrefix) {
    if (url == nullptr || allowedPrefix == nullptr) return false;
    if (std::strncmp(url, "https://", 8U) != 0) return false;
    const size_t plen = std::strlen(allowedPrefix);
    return std::strncmp(url, allowedPrefix, plen) == 0;
}

class OtaSessionPolicy {
public:
    explicit OtaSessionPolicy(
        const DeviceTargetSpec &target = DeviceTargetSpec{},
        const char *allowedOriginPrefix = "https://yury-g.github.io/OpenToy-Coursework/")
        : target_(target), allowedOriginPrefix_(allowedOriginPrefix) {}

    OtaStage stage() const { return stage_; }
    OtaRejectReason lastReject() const { return lastReject_; }
    uint8_t retriesUsed() const { return retriesUsed_; }
    uint32_t bytesStaged() const { return bytesStaged_; }
    uint32_t expectedBytes() const { return expectedBytes_; }
    bool slotActivated() const { return slotActivated_; }
    bool settingsMigrationDeferred() const { return settingsMigrationDeferred_; }
    bool pendingBootVerify() const { return pendingBootVerify_; }

    OtaRejectReason beginPull(const ManifestView &m, const char *allowedOriginOverride = nullptr) {
        stage_ = OtaStage::ValidatingManifest;
        slotActivated_ = false;
        bytesStaged_ = 0U;
        expectedBytes_ = m.byteLength;
        retriesUsed_ = 0U;

        const char *originPrefix = allowedOriginOverride ? allowedOriginOverride : allowedOriginPrefix_;
        if (target_.inactiveSlotOffset == 0U ||
            target_.inactiveSlotOffset == target_.runningSlotOffset ||
            target_.inactiveSlotSize == 0U) {
            return fail_(OtaRejectReason::NoInactiveSlot);
        }
        if (!target_.bootloaderRollbackVerified) {
            return fail_(OtaRejectReason::BootloaderRollbackUnverified);
        }
        if (!m.signatureVerified) {
            return fail_(OtaRejectReason::UntrustedOrInvalidSignature);
        }
        if (m.isCiTestKey && !m.allowCiTestKeys) {
            return fail_(OtaRejectReason::CiKeyRejected);
        }
        if (!urlMatchesAllowlist(m.artifactUrl, originPrefix)) {
            return fail_(OtaRejectReason::UrlOutsideAllowlist);
        }
        if (std::strcmp(m.boardId, target_.boardId) != 0 ||
            std::strcmp(m.revision, target_.revision) != 0 ||
            std::strcmp(m.chip, target_.chip) != 0) {
            return fail_(OtaRejectReason::BoardOrRevisionMismatch);
        }
        if (std::strcmp(m.layoutId, target_.layoutId) != 0) {
            return fail_(OtaRejectReason::LayoutMismatch);
        }
        if (std::strcmp(m.assetCompat, target_.assetCompat) != 0) {
            return fail_(OtaRejectReason::AssetIncompatible);
        }
        if (m.byteLength < 256U || m.byteLength > target_.inactiveSlotSize) {
            return fail_(OtaRejectReason::OversizeImage);
        }

        expectedMagic_ = m.expectedMagic;
        expectedSha256_ = m.expectedSha256Hex ? m.expectedSha256Hex : "";
        stage_ = OtaStage::DownloadingToInactiveSlot;
        lastReject_ = OtaRejectReason::None;
        return OtaRejectReason::None;
    }

    bool ingestChunk(const uint8_t *chunk, size_t len) {
        if (stage_ != OtaStage::DownloadingToInactiveSlot) return false;
        if (chunk == nullptr || len == 0U) return false;
        if (bytesStaged_ == 0U && chunk[0] != expectedMagic_) {
            fail_(OtaRejectReason::InvalidImageMagic);
            return false;
        }
        if (bytesStaged_ + static_cast<uint32_t>(len) > expectedBytes_) {
            fail_(OtaRejectReason::OversizeImage);
            return false;
        }
        bytesStaged_ += static_cast<uint32_t>(len);
        return true;
    }

    bool onNetworkInterruption() {
        if (stage_ != OtaStage::DownloadingToInactiveSlot) return false;
        // Pilot policy restarts interrupted transfers cleanly from byte zero without activating partial flash.
        bytesStaged_ = 0U;
        slotActivated_ = false;
        if (retriesUsed_ >= MAX_PULL_RETRIES) {
            fail_(OtaRejectReason::RetryExhausted);
            return false;
        }
        retriesUsed_++;
        stage_ = OtaStage::RetryWaitFromZero;
        return true;
    }

    bool restartTransferFromZero() {
        if (stage_ != OtaStage::RetryWaitFromZero) return false;
        bytesStaged_ = 0U;
        stage_ = OtaStage::DownloadingToInactiveSlot;
        return true;
    }

    OtaRejectReason finishAndActivate(const char *actualSha256Hex, bool structuralValid) {
        if (stage_ != OtaStage::DownloadingToInactiveSlot) {
            return OtaRejectReason::TruncatedOrCorruptImage;
        }
        stage_ = OtaStage::VerifyingStagedImage;
        if (bytesStaged_ != expectedBytes_ || !structuralValid || actualSha256Hex == nullptr ||
            expectedSha256_ != actualSha256Hex) {
            bytesStaged_ = 0U;
            slotActivated_ = false;
            return fail_(OtaRejectReason::TruncatedOrCorruptImage);
        }
        slotActivated_ = true;
        stage_ = OtaStage::ReadyToReboot;
        return OtaRejectReason::None;
    }

    // Boot-side confirmation & watchdog rollback state machine
    void enterPendingBootVerification(uint32_t bootMs) {
        pendingBootVerify_ = true;
        settingsMigrationDeferred_ = true;
        bootStartMs_ = bootMs;
        healthySinceMs_ = 0U;
        hasHealthySince_ = false;
        stage_ = OtaStage::PendingFirstBootHealth;
    }

    bool canRunBreakingSettingsMigration() const {
        return !pendingBootVerify_;
    }

    OtaStage tickHealth(
        uint32_t nowMs,
        const HealthSignals &signals,
        uint32_t settleMs = DEFAULT_HEALTH_SETTLE_MS,
        uint32_t watchdogMs = DEFAULT_WATCHDOG_TIMEOUT_MS) {
        if (stage_ != OtaStage::PendingFirstBootHealth) {
            return stage_;
        }
        // Optional accessories (e.g. unplugged knob) NEVER fail candidate confirmation.
        const bool coreHealthy = signals.displayReady &&
                                 signals.requiredPeripheralsReady &&
                                 signals.otaInterfaceReady;
        if (!coreHealthy) {
            hasHealthySince_ = false;
            if ((nowMs - bootStartMs_) >= watchdogMs) {
                pendingBootVerify_ = false;
                stage_ = OtaStage::RolledBack;
                return stage_;
            }
            return stage_;
        }
        if (!hasHealthySince_) {
            healthySinceMs_ = nowMs;
            hasHealthySince_ = true;
        }
        if ((nowMs - healthySinceMs_) >= settleMs) {
            pendingBootVerify_ = false;
            settingsMigrationDeferred_ = false;
            stage_ = OtaStage::Confirmed;
        }
        return stage_;
    }

    void triggerRollback() {
        pendingBootVerify_ = false;
        stage_ = OtaStage::RolledBack;
    }

private:
    OtaRejectReason fail_(OtaRejectReason reason) {
        lastReject_ = reason;
        slotActivated_ = false;
        stage_ = OtaStage::Rejected;
        return reason;
    }

    DeviceTargetSpec target_;
    const char *allowedOriginPrefix_;
    OtaStage stage_ = OtaStage::Idle;
    OtaRejectReason lastReject_ = OtaRejectReason::None;
    uint8_t retriesUsed_ = 0U;
    uint32_t bytesStaged_ = 0U;
    uint32_t expectedBytes_ = 0U;
    uint8_t expectedMagic_ = 0xE9U;
    std::string expectedSha256_;
    bool slotActivated_ = false;
    bool pendingBootVerify_ = false;
    bool settingsMigrationDeferred_ = false;
    uint32_t bootStartMs_ = 0U;
    uint32_t healthySinceMs_ = 0U;
    bool hasHealthySince_ = false;
};

} // namespace opentoy_ota
