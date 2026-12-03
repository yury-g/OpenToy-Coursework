// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>

#if __has_include("BuildRevision.h")
#include "BuildRevision.h"
#endif

#ifndef OPENTOY_BUILD_REV
#define OPENTOY_BUILD_REV "local"
#endif

#if __has_include("rc/Metadata.h")
#include "rc/Metadata.h"
#include "eyes/Metadata.h"
#include "dg/DitherMetadata.h"
#include "vibes/VibesMetadata.h"
#else
#include "../RoadChase/Metadata.h"
#include "../RlcdEyes/Metadata.h"
#include "../../../dither-gallery/engine/DitherMetadata.h"
#include "../../../vibes/engine/VibesMetadata.h"
#endif

namespace rlcd_suite {

constexpr char suiteAppId[] = "rlcd-suite";
constexpr char suiteName[] = "RLCD SUITE";
constexpr char suiteVersion[] = "0.2.3";
constexpr char suiteCreated[] = "2026-12-03";
constexpr char suiteTarget[] = "waveshare-esp32-s3-rlcd-4.2";
constexpr char batteryText[] = "BAT --";
constexpr char batterySource[] = "unqualified";
constexpr char revision[] = OPENTOY_BUILD_REV;

constexpr uint32_t kMenuChordHoldMs = 800;
constexpr uint32_t kChordDisambigWindowMs = 150;
constexpr uint32_t kMenuRepeatMs = 240;
constexpr float kCenterStickThreshold = 0.25f;
constexpr float kMenuAxisThreshold = 0.45f;

enum AppSlot : uint8_t {
  APP_ROADCHASE = 0,
  APP_EYES1 = 1,
  APP_DITHER = 2,
  APP_VIBES = 3,
};

constexpr size_t kAppCount = 4;

struct AppRegistryEntry {
  AppSlot slot;
  const char* appId;
  const char* displayName;
  const char* subtitle;
  const char* version;
  const char* created;
  const char* attribution;
  bool usesAudio;
};

constexpr AppRegistryEntry kAppRegistry[kAppCount] = {
    {
        APP_ROADCHASE,
        road_chase::appId,
        "ROADCHASE",
        "1-BIT ROAD ACTION",
        road_chase::version,
        road_chase::created,
        "AGENT RUN MIT / W.MORGAN",
        true,
    },
    {
        APP_EYES1,
        rlcd_eyes::appId,
        "EYES 1",
        "CURIOUS / DREAMY / CHEEKY",
        rlcd_eyes::version,
        rlcd_eyes::created,
        "OPENTOY COMPANION MIT",
        false,
    },
    {
        APP_DITHER,
        dither_gallery::appId,
        "DITHER",
        "8 EFFECTS / 9 DITHERS",
        dither_gallery::version,
        dither_gallery::created,
        "OLED DITHER BROWSER PORT",
        false,
    },
    {
        APP_VIBES,
        vibes_app::appId,
        "VIBES",
        "12 STUDIES + 9 DITHERS",
        vibes_app::version,
        vibes_app::created,
        "THEVIBESAREPEOPLE.COM",
        false,
    },
};

inline const char* appShortLabel(AppSlot slot) {
  const size_t idx = size_t(slot);
  return (idx < kAppCount) ? kAppRegistry[idx].displayName : "UNKNOWN";
}

}  // namespace rlcd_suite
