// SPDX-License-Identifier: MIT
#pragma once

#include "VibesCatalogGenerated.h"

#if __has_include("DitherMetadata.h")
#include "DitherMetadata.h"
#elif __has_include("../dg/DitherMetadata.h")
#include "../dg/DitherMetadata.h"
#elif __has_include("dg/DitherMetadata.h")
#include "dg/DitherMetadata.h"
#else
#include "../../dither-gallery/engine/DitherMetadata.h"
#endif

#if __has_include("BuildRevision.h")
#include "BuildRevision.h"
#endif

#ifndef OPENTOY_BUILD_REV
#define OPENTOY_BUILD_REV "local"
#endif

namespace vibes_app {

// Canonical OpenToy app & status metadata (docs/APP-STATUS-BAR.md).
constexpr char appId[] = "vibes-app";
constexpr char appName[] = "VIBES";
constexpr char displayName[] = "The Vibes Are People";
constexpr char version[] = "0.1.1";
constexpr char created[] = "2026-12-03";
constexpr char target[] = "waveshare-esp32-s3-rlcd-4.2";
constexpr char batteryText[] = "BAT --";
constexpr char batterySource[] = "unqualified";
constexpr char revision[] = OPENTOY_BUILD_REV;

enum class VibesMode : uint8_t {
  Browse = 0,
  Live = 1,
  Parameter = 2,
  Info = 3,
};

enum class MenuPage : uint8_t {
  Root = 0,
  Apps = 1,
  Personality = 2,
  Sound = 3,
  Display = 4,
  Controls = 5,
  About = 6,
};

constexpr dither_gallery::AppSuiteDescriptor kAppDescriptor = {
    appId,
    appName,
    version,
    created,
    target,
    batterySource,
    dither_gallery::kWidth,
    dither_gallery::kHeight,
};

}  // namespace vibes_app
