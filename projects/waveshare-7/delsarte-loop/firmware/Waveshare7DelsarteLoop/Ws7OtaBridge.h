#pragma once
/**
 * Portable Waveshare 7" Touch LCD (ESP32-S3-Touch-LCD-7 V1.2, SKU 27078)
 * OTA identity, fail-closed external knob policy, real initialized hardware health adapter,
 * and private bench enrollment seam.
 */

#include <cstdint>

#if defined(__has_include)
#if __has_include("OtaPolicy.h")
#include "OtaPolicy.h"
#elif __has_include("../../../../../shared/opentoy_ota/OtaPolicy.h")
#include "../../../../../shared/opentoy_ota/OtaPolicy.h"
#else
#include "OtaPolicy.h"
#endif
#else
#include "OtaPolicy.h"
#endif

#if defined(ARDUINO)
#if defined(__has_include)
#if __has_include("Esp32HttpsOtaAdapter.h")
#include "Esp32HttpsOtaAdapter.h"
#elif __has_include("../../../../../shared/opentoy_ota/Esp32HttpsOtaAdapter.h")
#include "../../../../../shared/opentoy_ota/Esp32HttpsOtaAdapter.h"
#else
#include "Esp32HttpsOtaAdapter.h"
#endif
#else
#include "Esp32HttpsOtaAdapter.h"
#endif
#endif

#if defined(__has_include)
#if __has_include("Ws7OtaPrivateEnrollment.h")
#include "Ws7OtaPrivateEnrollment.h"
#define OPENTOY_WS7_HAS_PRIVATE_ENROLLMENT 1
#endif
#endif

namespace ws7_delsarte {

static constexpr const char *WS7_BOARD_ID = "waveshare-7-v12";
static constexpr const char *WS7_BOARD_WIRE_ID = "waveshare_7_v12";
static constexpr const char *WS7_BOARD_REV = "V1.2-SKU27078";
static constexpr const char *WS7_BOARD_CHIP = "esp32s3";
static constexpr const char *WS7_LAYOUT_1SLOT = "huge_app_3m_installed";
static constexpr const char *WS7_LAYOUT_DUAL = "ws7_dual_ota_16mb";
static constexpr const char *WS7_ASSET_COMPAT = "ws7-delsarte-v1";
static constexpr uint16_t WS7_EXPECTED_W = 800U;
static constexpr uint16_t WS7_EXPECTED_H = 480U;

#ifdef OPENTOY_WS7_HAS_PRIVATE_ENROLLMENT
static constexpr bool WS7_PRIVATE_ENROLLMENT_PRESENT = true;
static constexpr bool WS7_BOOTLOADER_ROLLBACK_ENROLLED = OPENTOY_PRIVATE_WS7_ROLLBACK_ENROLLED;
static constexpr const opentoy_ota::TrustedKeySpec WS7_TRUSTED_KEYS[] = OPENTOY_PRIVATE_WS7_TRUST_KEYS;
static constexpr size_t WS7_TRUST_KEY_COUNT = sizeof(WS7_TRUSTED_KEYS) / sizeof(WS7_TRUSTED_KEYS[0]);
static constexpr const char *WS7_TLS_ROOT_CA_PEM = OPENTOY_PRIVATE_WS7_TLS_ROOT_CA_PEM;
static constexpr const uint8_t *WS7_TLS_CRT_BUNDLE = OPENTOY_PRIVATE_WS7_TLS_CRT_BUNDLE;
static constexpr size_t WS7_TLS_CRT_BUNDLE_SIZE = OPENTOY_PRIVATE_WS7_TLS_CRT_BUNDLE_SIZE;
#ifdef OPENTOY_PRIVATE_WS7_ALLOWED_URL_PREFIX
static constexpr const char *WS7_ALLOWED_URL_PREFIX = OPENTOY_PRIVATE_WS7_ALLOWED_URL_PREFIX;
#else
static constexpr const char *WS7_ALLOWED_URL_PREFIX = "https://yury-g.github.io/OpenToy-Coursework/releases/";
#endif
#ifdef OPENTOY_PRIVATE_WS7_SKIP_CONFIRM_FOR_ROLLBACK_TEST
static constexpr bool WS7_SKIP_FIRST_BOOT_CONFIRM = OPENTOY_PRIVATE_WS7_SKIP_CONFIRM_FOR_ROLLBACK_TEST;
#else
static constexpr bool WS7_SKIP_FIRST_BOOT_CONFIRM = false;
#endif
#else
static constexpr bool WS7_PRIVATE_ENROLLMENT_PRESENT = false;
static constexpr bool WS7_BOOTLOADER_ROLLBACK_ENROLLED = false;
static constexpr opentoy_ota::TrustedKeySpec WS7_TRUSTED_KEYS[1] = {{"unprovisioned", "production", nullptr}};
static constexpr size_t WS7_TRUST_KEY_COUNT = 1U;
static constexpr const char *WS7_TLS_ROOT_CA_PEM = nullptr;
static constexpr const uint8_t *WS7_TLS_CRT_BUNDLE = nullptr;
static constexpr size_t WS7_TLS_CRT_BUNDLE_SIZE = 0U;
static constexpr const char *WS7_ALLOWED_URL_PREFIX = "https://yury-g.github.io/OpenToy-Coursework/releases/";
static constexpr bool WS7_SKIP_FIRST_BOOT_CONFIRM = false;
#endif

struct Ws7RuntimeHealthSnapshot {
    bool ch422gOk = false;
    bool displayReady = false;
    bool buffersOk = false;
    uint32_t fullFramesDrawn = 0U;
    uint32_t displayErrs = 0U;
    uint8_t gt911Addr = 0U;
    uint32_t touchSamples = 0U;
    uint32_t touchErrs = 0U;
    bool otaSubsystemReady = false;
    bool knobEnabled = false;
    bool knobConnected = false;
    uint32_t knobErrors = 0U;
};

inline bool probeWs7DisplayHealth(void *ctx) {
    const auto *s = static_cast<const Ws7RuntimeHealthSnapshot *>(ctx);
    return s != nullptr &&
           s->ch422gOk &&
           s->displayReady &&
           s->buffersOk &&
           s->fullFramesDrawn >= 1U &&
           s->displayErrs == 0U;
}

inline bool probeWs7RequiredPeripherals(void *ctx) {
    const auto *s = static_cast<const Ws7RuntimeHealthSnapshot *>(ctx);
    return s != nullptr &&
           s->ch422gOk &&
           s->gt911Addr != 0U &&
           (s->touchSamples == 0U || s->touchErrs < s->touchSamples);
}

inline bool probeWs7OtaInterface(void *ctx) {
    const auto *s = static_cast<const Ws7RuntimeHealthSnapshot *>(ctx);
    return s != nullptr && s->otaSubsystemReady;
}

inline bool probeWs7OptionalKnob(void *ctx) {
    const auto *s = static_cast<const Ws7RuntimeHealthSnapshot *>(ctx);
    if (s == nullptr) return false;
    // When external knob polling is disabled fail-closed, optional accessory does not fault OTA health.
    if (!s->knobEnabled) return true;
    return s->knobConnected && s->knobErrors == 0U;
}

inline opentoy_ota::BoardHealthAdapter makeWs7BoardHealthAdapter(const Ws7RuntimeHealthSnapshot *snap) {
    opentoy_ota::BoardHealthAdapter adapter{};
    adapter.probeDisplay = probeWs7DisplayHealth;
    adapter.probeRequiredPeripherals = probeWs7RequiredPeripherals;
    adapter.probeOtaInterface = probeWs7OtaInterface;
    adapter.probeOptionalAccessory = probeWs7OptionalKnob;
    adapter.ctx = const_cast<Ws7RuntimeHealthSnapshot *>(snap);
    return adapter;
}

inline opentoy_ota::DeviceTargetSpec makeWs7DeviceTargetSpec(
    const char *layoutId,
    uint32_t runningSlotOffset,
    uint32_t inactiveSlotOffset,
    uint32_t inactiveSlotSize,
    bool bootloaderRollbackVerified) {
    opentoy_ota::DeviceTargetSpec spec{};
    spec.boardId = WS7_BOARD_ID;
    spec.revision = WS7_BOARD_REV;
    spec.chip = WS7_BOARD_CHIP;
    spec.layoutId = (layoutId != nullptr) ? layoutId : WS7_LAYOUT_1SLOT;
    spec.assetCompat = WS7_ASSET_COMPAT;
    spec.runningSlotOffset = runningSlotOffset;
    spec.inactiveSlotOffset = inactiveSlotOffset;
    spec.inactiveSlotSize = inactiveSlotSize;
    spec.bootloaderRollbackVerified = bootloaderRollbackVerified;
    return spec;
}

} // namespace ws7_delsarte
