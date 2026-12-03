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

namespace dither_gallery {

// Canonical OpenToy app & status metadata (docs/APP-STATUS-BAR.md).
constexpr char appId[] = "dither-gallery";
constexpr char appName[] = "DITHER";
constexpr char displayName[] = "Dither Gallery";
constexpr char version[] = "0.1.5";
constexpr char created[] = "2026-12-03";
constexpr char target[] = "waveshare-esp32-s3-rlcd-4.2";
constexpr char batteryText[] = "BAT --";
constexpr char batterySource[] = "unqualified";
constexpr char revision[] = OPENTOY_BUILD_REV;

// Original Spring 2026 source lineage (attribution preserved; no invented MIT license).
constexpr char kOriginalTitle[] = "OLED Dither Browser";
constexpr char kOriginalAltTitle[] = "V6 Dither Contact Sheet";
constexpr char kOriginalAuthor[] = "Yury Gitman";
constexpr char kOriginalDate[] = "February 2026";
constexpr char kOriginalUrl[] = "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/";
constexpr char kOriginalIndexUrl[] = "https://b.parsons.edu/~gitmany/lab/";
constexpr char kOriginalSha256[] =
    "1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635";
constexpr char kOriginalLicenseNote[] =
    "No explicit license notice in retrieved HTML; owner-directed OpenToy port.";

// Verified Waveshare ESP32-S3-RLCD-4.2 display & controller hardware constants.
constexpr int kWidth = 400;
constexpr int kHeight = 300;
constexpr int kSt7305TileWidth = 38;
constexpr int kSt7305TileHeight = 50;
constexpr int kSt7305RowStride = kSt7305TileWidth * 8;                    // 304 bytes
constexpr int kSt7305BufferBytes = kSt7305RowStride * kSt7305TileHeight;  // 15,200 bytes

constexpr int kLcdSckPin = 11;
constexpr int kLcdMosiPin = 12;
constexpr int kLcdDcPin = 5;
constexpr int kLcdCsPin = 40;
constexpr int kLcdRstPin = 41;
constexpr int kKeyButtonPin = 18;   // Exposed user KEY button (active LOW); BOOT GPIO0 unused.
constexpr int kSpeakerPaPin = 46;   // Kept LOW (audio disabled; no mic recording).

constexpr int kI2cSdaPin = 13;
constexpr int kI2cSclPin = 14;
constexpr uint32_t kI2cClockHz = 100000;
constexpr uint16_t kI2cTimeoutMs = 4;

constexpr uint8_t kStickAddr = 0x20;
constexpr uint8_t kStickExpectedId = 0x20;
constexpr uint8_t kPadAddr = 0x50;
constexpr uint16_t kPadExpectedProduct = 5743;

constexpr uint8_t kSeesawAdcBase = 0x09;
constexpr uint8_t kSeesawAdcChannelOffset = 0x07;
constexpr uint8_t kSeesawAdcPinX = 14;
constexpr uint8_t kSeesawAdcPinY = 15;
constexpr uint16_t kSeesawMaxAdc = 1023;

constexpr uint8_t kPinSelect = 0;
constexpr uint8_t kPinB = 1;
constexpr uint8_t kPinY = 2;
constexpr uint8_t kPinA = 5;
constexpr uint8_t kPinX = 6;
constexpr uint8_t kPinStart = 16;

constexpr uint32_t kPadMask = (1u << kPinSelect) | (1u << kPinB) | (1u << kPinY) |
                              (1u << kPinA) | (1u << kPinX) | (1u << kPinStart);

constexpr uint32_t kInputPeriodMs = 10;
constexpr uint32_t kDisplayPeriodMs = 40;  // 25 Hz display loop cadence
constexpr uint32_t kMaxStepMs = 200;       // Anti-catchup dt clamp

// Bounded pre-dither grayscale viewport zoom range (centered 1x..4x).
constexpr float kZoomMin = 1.0f;
constexpr float kZoomMax = 4.0f;
constexpr float kZoomDefault = 1.0f;
constexpr float kZoomStep = 0.25f;

// Reusable effect & algorithm taxonomy for standalone firmware and downstream consumers.
enum class EffectId : uint8_t {
  Ocean = 0,
  Plasma = 1,
  Noise = 2,
  Rain = 3,
  Stars = 4,
  Spiral = 5,
  Life = 6,
  Waveform = 7,
  Count = 8,
};

enum class AlgorithmId : uint8_t {
  Bayer2 = 0,
  Bayer4 = 1,
  Bayer8 = 2,
  Floyd = 3,
  Atkinson = 4,
  Stochastic = 5,
  BlueNoise = 6,
  Halftone = 7,
  Threshold = 8,
  Count = 9,
};

struct ParamDescriptor {
  const char* id;
  const char* label;
  int minVal;
  int maxVal;
  int defaultVal;
};

struct EffectDescriptor {
  EffectId id;
  const char* idStr;
  const char* name;
  const char* shortName;
  int fps;
  uint8_t paramCount;
  ParamDescriptor params[3];
};

struct AlgorithmDescriptor {
  AlgorithmId id;
  const char* idStr;
  const char* name;
  const char* shortName;
  uint8_t matrixSize;
  bool stochastic;
  const char* quirkNote;
};

inline const EffectDescriptor* effectDescriptors() {
  static const EffectDescriptor kEffects[int(EffectId::Count)] = {
      {
          EffectId::Ocean,
          "ocean",
          "Ocean Waves",
          "OCEAN",
          20,
          3,
          {
              {"speed", "SPEED", 1, 10, 3},
              {"freq", "FREQ", 1, 20, 5},
              {"amp", "AMP", 1, 32, 16},
          },
      },
      {
          EffectId::Plasma,
          "plasma",
          "Plasma",
          "PLASMA",
          20,
          2,
          {
              {"speed", "SPEED", 1, 10, 5},
              {"scale", "SCALE", 1, 30, 10},
              {"", "", 0, 0, 0},
          },
      },
      {
          EffectId::Noise,
          "noise",
          "Noise Field",
          "NOISE",
          15,
          2,
          {
              {"threshold", "THRESH", 0, 255, 128},
              {"flicker", "FLICKER", 1, 50, 10},
              {"", "", 0, 0, 0},
          },
      },
      {
          EffectId::Rain,
          "rain",
          "Digital Rain",
          "RAIN",
          20,
          2,
          {
              {"density", "DENSITY", 1, 20, 5},
              {"speed", "SPEED", 1, 5, 2},
              {"", "", 0, 0, 0},
          },
      },
      {
          EffectId::Stars,
          "stars",
          "Starfield",
          "STARS",
          25,
          3,
          {
              {"speed", "SPEED", 1, 10, 3},
              {"count", "COUNT", 10, 100, 50},
              {"blur", "BLUR", 0, 10, 3},
          },
      },
      {
          EffectId::Spiral,
          "spiral",
          "Spiral",
          "SPIRAL",
          20,
          3,
          {
              {"speed", "SPEED", -10, 10, 2},
              {"turns", "TURNS", 1, 10, 3},
              {"width", "WIDTH", 1, 20, 5},
          },
      },
      {
          EffectId::Life,
          "life",
          "Game of Life",
          "LIFE",
          10,
          3,
          {
              {"speed", "SPEED", 1, 20, 10},
              {"regen", "REGEN", 0, 50, 5},
              {"glow", "GLOW", 0, 9, 4},
          },
      },
      {
          EffectId::Waveform,
          "waveform",
          "Waveform",
          "WAVE",
          25,
          3,
          {
              {"speed", "SPEED", 1, 20, 5},
              {"amp", "AMP", 10, 100, 50},
              {"decay", "DECAY", 5, 50, 20},
          },
      },
  };
  return kEffects;
}

inline const EffectDescriptor& effectDescriptor(EffectId id) {
  const int idx = (int(id) >= 0 && int(id) < int(EffectId::Count)) ? int(id) : 0;
  return effectDescriptors()[idx];
}

// Primary speed-axis parameter index for right-stick horizontal play control
// (Noise maps to Flicker at index 1; Rain has Speed at index 1; others use index 0).
inline constexpr uint8_t speedParamIndex(EffectId id) {
  return (id == EffectId::Noise || id == EffectId::Rain) ? 1u : 0u;
}

inline const AlgorithmDescriptor* algorithmDescriptors() {
  static const AlgorithmDescriptor kAlgos[int(AlgorithmId::Count)] = {
      {AlgorithmId::Bayer2, "bayer2", "Bayer 2x2", "BAYER2", 2, false,
       "Strict > endpoint: 255 yields 0 at matrix max 3."},
      {AlgorithmId::Bayer4, "bayer4", "Bayer 4x4", "BAYER4", 4, false,
       "Strict > endpoint: 255 yields 0 at matrix max 15."},
      {AlgorithmId::Bayer8, "bayer8", "Bayer 8x8", "BAYER8", 8, false,
       "Strict > endpoint: 255 yields 0 at matrix max 63."},
      {AlgorithmId::Floyd, "floyd", "Floyd-Steinberg", "FLOYD", 0, false,
       "128 cutoff (>=128 -> 255); 7/3/5/1 over 16 error diffusion."},
      {AlgorithmId::Atkinson, "atkinson", "Atkinson", "ATKINSON", 0, false,
       "128 cutoff (>=128 -> 255); 6/8 error diffusion."},
      {AlgorithmId::Stochastic, "stochastic", "Stochastic", "STOCH", 0, true,
       "Per-pixel random threshold (gray/255 > rand01)."},
      {AlgorithmId::BlueNoise, "bluenoise", "Blue Noise 8x8", "BLUENOISE", 8, false,
       "Preserves original 8x8 matrix with duplicate 4 (44 omitted) and strict > endpoint."},
      {AlgorithmId::Halftone, "halftone", "Halftone 8x8", "HALFTONE", 8, false,
       "Radial sorted 8x8 cluster dot with strict > endpoint."},
      {AlgorithmId::Threshold, "threshold", "128 Threshold", "THRESH", 0, false,
       "Fixed >= 128 cutoff."},
  };
  return kAlgos;
}

inline const AlgorithmDescriptor& algorithmDescriptor(AlgorithmId id) {
  const int idx = (int(id) >= 0 && int(id) < int(AlgorithmId::Count)) ? int(id) : 0;
  return algorithmDescriptors()[idx];
}

// Optional portable telemetry callbacks (nullptr when timing instrumentation is off).
using ClockUsFn = uint32_t (*)(void*);

struct RenderPhaseTimingsUs {
  uint32_t grayUs = 0;        // Procedural gray evaluation (step / eval / cache rebuild)
  uint32_t zoomUs = 0;        // Pre-dither bilinear viewport transform (0 at 1x)
  uint32_t ditherUs = 0;      // 1-px dither kernel execution (0 on cached reuse)
  uint32_t rasterPackUs = 0;  // Bitpack + HUD overlay raster + panel R1 pack
  uint32_t spiSendUs = 0;     // Panel SPI transfer (0 when frame hash unchanged)
  uint32_t yields = 0;        // Cooperative yield invocations during render
  uint32_t maxYieldGapUs = 0; // Longest uninterrupted phase span across yield points
  uint32_t yieldSleepUs = 0;  // Aggregate vTaskDelay yield sleep time separated from compute
};

// Wrap-safe 25 Hz fast-path cap without skipping an extra 40 ms grid slot after late completions.
struct DisplayCadenceTracker {
  uint32_t periodMs = kDisplayPeriodMs;
  uint32_t nextDeadlineMs = 0;
  uint32_t scheduledDeadlineMs = 0;
  uint32_t lastStartMs = 0;

  void reset(uint32_t nowMs, uint32_t framePeriodMs = kDisplayPeriodMs) {
    periodMs = (framePeriodMs > 0u) ? framePeriodMs : kDisplayPeriodMs;
    nextDeadlineMs = nowMs;
    scheduledDeadlineMs = nowMs;
    lastStartMs = uint32_t(nowMs - periodMs);
  }

  bool isDue(uint32_t nowMs) const {
    return int32_t(nowMs - nextDeadlineMs) >= 0;
  }

  void beginFrame(uint32_t startMs) {
    const uint32_t lag = uint32_t(startMs - nextDeadlineMs);
    if (int32_t(lag) < 0 || lag > 1000u) {
      scheduledDeadlineMs = startMs;
    } else {
      scheduledDeadlineMs = nextDeadlineMs;
    }
    lastStartMs = startMs;
  }

  void completeFrame(uint32_t doneMs) {
    const uint32_t gridNext = uint32_t(scheduledDeadlineMs + periodMs);
    if (int32_t(doneMs - gridNext) < 0) {
      // Completed inside current slot: preserve phase-locked 25 Hz cadence.
      nextDeadlineMs = gridNext;
    } else {
      // Late completion: prevent catch-up burst after long stall (< period from start),
      // otherwise service next overdue frame immediately without waiting for next grid tick.
      const uint32_t minPeriodNext = uint32_t(lastStartMs + periodMs);
      nextDeadlineMs = (int32_t(minPeriodNext - doneMs) > 0) ? minPeriodNext : doneMs;
    }
  }
};

enum class ContentActivityState : uint8_t {
  Idle = 0,
  Active = 1,
  Paused = 2,
  Static = 3,
  Hold = 4,
};

inline const char* contentStateLabel(ContentActivityState s) {
  switch (s) {
    case ContentActivityState::Active: return "active";
    case ContentActivityState::Paused: return "paused";
    case ContentActivityState::Static: return "static";
    case ContentActivityState::Hold: return "hold";
    case ContentActivityState::Idle:
    default:
      return "idle";
  }
}

inline constexpr bool isAnimatedContentState(ContentActivityState s) {
  return (s == ContentActivityState::Active) || (s == ContentActivityState::Hold);
}

// Rolling half-open (nowMs - 1000, nowMs] completed changed-content transfer counter decoupled
// from HUD/gauge/battery pixels. Clears transient stamps across pause/idle/static/session changes.
struct ContentFpsTracker {
  static constexpr uint32_t kWindowMs = 1000u;
  static constexpr uint32_t kUiQuantMs = 250u;
  static constexpr uint32_t kTargetFps = 30u;
  static constexpr uint32_t kFloorFps = 12u;
  static constexpr size_t kCap = 64u;

  uint32_t stamps[kCap]{};
  uint8_t head = 0u;
  uint8_t count = 0u;

  uint32_t activeStartMs = 0u;
  bool wasActive = false;

  uint32_t lastContentHash = 0u;
  bool hasContentHash = false;
  uint32_t lastGeneratedContentHash = 0u;
  bool hasGeneratedContentHash = false;
  uint32_t lastPresentedContentHash = 0u;
  bool hasPresentedContentHash = false;
  uint32_t changedContentCount = 0u;
  uint32_t lastIntervalMs = 0u;
  uint32_t lastChangedMs = 0u;
  bool hasChanged = false;

  uint32_t lastDispUpdateMs = 0u;
  bool hasDispUpdate = false;
  uint8_t displayFps = 0u;
  ContentActivityState displayState = ContentActivityState::Idle;

  void reset(uint32_t nowMs) {
    head = 0u;
    count = 0u;
    activeStartMs = nowMs;
    wasActive = false;
    lastContentHash = 0u;
    hasContentHash = false;
    lastGeneratedContentHash = 0u;
    hasGeneratedContentHash = false;
    lastPresentedContentHash = 0u;
    hasPresentedContentHash = false;
    changedContentCount = 0u;
    lastIntervalMs = 0u;
    lastChangedMs = nowMs;
    hasChanged = false;
    lastDispUpdateMs = nowMs;
    hasDispUpdate = false;
    displayFps = 0u;
    displayState = ContentActivityState::Idle;
  }

  void invalidateContentIdentity() {
    head = 0u;
    count = 0u;
    wasActive = false;
    hasContentHash = false;
    lastContentHash = 0u;
    hasDispUpdate = false;
    displayFps = 0u;
  }

  void beginSession(uint32_t nowMs) {
    invalidateContentIdentity();
    activeStartMs = nowMs;
    lastDispUpdateMs = nowMs;
  }

  void prune(uint32_t nowMs) {
    while (count > 0u) {
      const size_t tail = (size_t(head) + kCap - size_t(count)) % kCap;
      if (uint32_t(nowMs - stamps[tail]) < kWindowMs) break;
      --count;
    }
  }

  // Records a completed display cycle. Requires underlying `contentHash` captured BEFORE HUD/gauge.
  // Returns true if this completed cycle pushed a new changed content frame on panel SPI.
  bool recordCompleted(uint32_t doneMs,
                       uint32_t contentHash,
                       bool transferOk,
                       ContentActivityState activity) {
    lastGeneratedContentHash = contentHash;
    hasGeneratedContentHash = true;
    prune(doneMs);

    const bool anim = isAnimatedContentState(activity);
    if (!anim) {
      wasActive = false;
      head = 0u;
      count = 0u;
    } else if (!wasActive) {
      head = 0u;
      count = 0u;
      activeStartMs = doneMs;
      wasActive = true;
    }

    if (!transferOk) {
      refreshDisplay(doneMs, activity);
      return false;
    }

    const bool changed = !hasContentHash || (contentHash != lastContentHash);
    lastContentHash = contentHash;
    hasContentHash = true;
    lastPresentedContentHash = contentHash;
    hasPresentedContentHash = true;
    if (!changed) {
      refreshDisplay(doneMs, activity);
      return false;
    }

    if (hasChanged) {
      lastIntervalMs = uint32_t(doneMs - lastChangedMs);
    }
    lastChangedMs = doneMs;
    hasChanged = true;
    ++changedContentCount;

    if (anim) {
      if (count == kCap) {
        --count;
      }
      stamps[head] = doneMs;
      head = uint8_t((head + 1u) % kCap);
      ++count;
    }

    refreshDisplay(doneMs, activity);
    return true;
  }

  void refreshDisplay(uint32_t nowMs, ContentActivityState activity) {
    prune(nowMs);
    const bool anim = isAnimatedContentState(activity);
    if (!anim) {
      wasActive = false;
      head = 0u;
      count = 0u;
    } else if (!wasActive) {
      head = 0u;
      count = 0u;
      activeStartMs = nowMs;
      wasActive = true;
    }

    const bool due = !hasDispUpdate || (activity != displayState) ||
                     (uint32_t(nowMs - lastDispUpdateMs) >= kUiQuantMs);
    if (!due) return;

    displayState = activity;
    lastDispUpdateMs = nowMs;
    hasDispUpdate = true;

    if (!anim) {
      displayFps = 0u;
      return;
    }
    const uint32_t fpsVal = (uint32_t(count) < 60u) ? uint32_t(count) : 60u;
    displayFps = uint8_t(fpsVal);
  }
};

// Explicit portable suite descriptor matching RlcdSuite's AppSuiteDescriptor contract.
struct AppSuiteDescriptor {
  const char* app_id;
  const char* display_name_short;
  const char* firmware_version;
  const char* version_created;
  const char* hardware_target;
  const char* battery_source;
  int canvas_width;
  int canvas_height;
};

constexpr AppSuiteDescriptor kAppDescriptor = {
    appId, appName, version, created, target, batterySource, kWidth, kHeight,
};

}  // namespace dither_gallery
