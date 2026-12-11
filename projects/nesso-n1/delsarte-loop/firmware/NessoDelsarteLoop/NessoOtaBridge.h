#pragma once
// SPDX-License-Identifier: MIT
/**
 * Portable Nesso N1 Delsarte OTA identity, real initialized hardware health adapter,
 * and fail-closed private bench enrollment boundary.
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
#if __has_include("NessoOtaPrivateEnrollment.h")
#include "NessoOtaPrivateEnrollment.h"
#define OPENTOY_NESSO_HAS_PRIVATE_ENROLLMENT 1
#endif
#endif

namespace nesso_delsarte {

static constexpr const char *NESSO_BOARD_ID = "arduino-nesso-n1";
static constexpr const char *NESSO_BOARD_WIRE_ID = "nesso_n1";
static constexpr const char *NESSO_BOARD_REV = "TPX00227-rev1";
static constexpr const char *NESSO_BOARD_CHIP = "esp32c6";
static constexpr const char *NESSO_LAYOUT_ID = "app3M_fat9M_16MB";
static constexpr const char *NESSO_ASSET_COMPAT = "nesso-delsarte-v2";
static constexpr uint16_t NESSO_EXPECTED_W = 240U;
static constexpr uint16_t NESSO_EXPECTED_H = 135U;

#ifdef OPENTOY_NESSO_HAS_PRIVATE_ENROLLMENT
static constexpr bool NESSO_PRIVATE_ENROLLMENT_PRESENT = true;
static constexpr bool NESSO_BOOTLOADER_ROLLBACK_ENROLLED = OPENTOY_PRIVATE_NESSO_ROLLBACK_ENROLLED;
static constexpr const opentoy_ota::TrustedKeySpec NESSO_TRUSTED_KEYS[] = OPENTOY_PRIVATE_NESSO_TRUST_KEYS;
static constexpr size_t NESSO_TRUST_KEY_COUNT = sizeof(NESSO_TRUSTED_KEYS) / sizeof(NESSO_TRUSTED_KEYS[0]);
static constexpr const char *NESSO_TLS_ROOT_CA_PEM = OPENTOY_PRIVATE_NESSO_TLS_ROOT_CA_PEM;
static constexpr const uint8_t *NESSO_TLS_CRT_BUNDLE = OPENTOY_PRIVATE_NESSO_TLS_CRT_BUNDLE;
static constexpr size_t NESSO_TLS_CRT_BUNDLE_SIZE = OPENTOY_PRIVATE_NESSO_TLS_CRT_BUNDLE_SIZE;
#else
static constexpr bool NESSO_PRIVATE_ENROLLMENT_PRESENT = false;
static constexpr bool NESSO_BOOTLOADER_ROLLBACK_ENROLLED = false;
static constexpr opentoy_ota::TrustedKeySpec NESSO_TRUSTED_KEYS[1] = {{"unprovisioned", "production", nullptr}};
static constexpr size_t NESSO_TRUST_KEY_COUNT = 1U;
static constexpr const char *NESSO_TLS_ROOT_CA_PEM = nullptr;
static constexpr const uint8_t *NESSO_TLS_CRT_BUNDLE = nullptr;
static constexpr size_t NESSO_TLS_CRT_BUNDLE_SIZE = 0U;
#endif

struct NessoRuntimeHealthSnapshot {
    bool boardDetected = false;
    bool displayGeometryOk = false;
    bool spriteAllocated = false;
    uint32_t fullFramesDrawn = 0U;
    bool touchInitialized = false;
    uint32_t touchSamples = 0U;
    uint32_t touchErrors = 0U;
    bool otaSubsystemReady = false;
    bool knobConnected = false;
    uint32_t knobErrors = 0U;
};

inline bool probeNessoDisplayHealth(void *ctx) {
    const auto *s = static_cast<const NessoRuntimeHealthSnapshot *>(ctx);
    return s != nullptr &&
           s->boardDetected &&
           s->displayGeometryOk &&
           s->spriteAllocated &&
           s->fullFramesDrawn >= 1U;
}

inline bool probeNessoRequiredPeripherals(void *ctx) {
    const auto *s = static_cast<const NessoRuntimeHealthSnapshot *>(ctx);
    return s != nullptr &&
           s->boardDetected &&
           s->touchInitialized &&
           (s->touchSamples == 0U || s->touchErrors < s->touchSamples);
}

inline bool probeNessoOtaInterface(void *ctx) {
    const auto *s = static_cast<const NessoRuntimeHealthSnapshot *>(ctx);
    return s != nullptr && s->otaSubsystemReady;
}

inline bool probeNessoOptionalKnob(void *ctx) {
    const auto *s = static_cast<const NessoRuntimeHealthSnapshot *>(ctx);
    return s != nullptr && s->knobConnected && s->knobErrors == 0U;
}

inline opentoy_ota::BoardHealthAdapter makeNessoBoardHealthAdapter(const NessoRuntimeHealthSnapshot *snap) {
    opentoy_ota::BoardHealthAdapter adapter{};
    adapter.probeDisplay = probeNessoDisplayHealth;
    adapter.probeRequiredPeripherals = probeNessoRequiredPeripherals;
    adapter.probeOtaInterface = probeNessoOtaInterface;
    adapter.probeOptionalAccessory = probeNessoOptionalKnob;
    adapter.ctx = const_cast<NessoRuntimeHealthSnapshot *>(snap);
    return adapter;
}

inline opentoy_ota::DeviceTargetSpec makeNessoDeviceTargetSpec(
    uint32_t runningSlotOffset,
    uint32_t inactiveSlotOffset,
    uint32_t inactiveSlotSize,
    bool bootloaderRollbackVerified) {
    opentoy_ota::DeviceTargetSpec spec{};
    spec.boardId = NESSO_BOARD_ID;
    spec.revision = NESSO_BOARD_REV;
    spec.chip = NESSO_BOARD_CHIP;
    spec.layoutId = NESSO_LAYOUT_ID;
    spec.assetCompat = NESSO_ASSET_COMPAT;
    spec.runningSlotOffset = runningSlotOffset;
    spec.inactiveSlotOffset = inactiveSlotOffset;
    spec.inactiveSlotSize = inactiveSlotSize;
    spec.bootloaderRollbackVerified = bootloaderRollbackVerified;
    return spec;
}

} // namespace nesso_delsarte
