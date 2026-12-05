// SPDX-License-Identifier: MIT
#pragma once
#include "I2cMuxOled.h"
#include "Metadata.h"
#include "MonoCanvas.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace xiao_qwiic {

constexpr uint32_t kMouthCycleMs = 9000u;
constexpr uint32_t kMouthStageMs = 3000u;
constexpr uint32_t kMouthHoldMs = 1800u;
constexpr uint32_t kMouthBlendMs = 1200u;
constexpr uint32_t kMouth2PhaseOffsetMs = 3100u;

enum class MouthExpr : uint8_t {
  Smile = 0,
  Frown = 1,
  Confused = 2,
};

inline const char* mouthExprName(MouthExpr e) {
  switch (e) {
    case MouthExpr::Smile: return "smile";
    case MouthExpr::Frown: return "frown";
    case MouthExpr::Confused: return "confused";
  }
  return "smile";
}

inline const char* mouthExprOverlayTag(MouthExpr e) {
  switch (e) {
    case MouthExpr::Smile: return "SMILE";
    case MouthExpr::Frown: return "FROWN";
    case MouthExpr::Confused: return "CONF";
  }
  return "SMILE";
}

struct MouthPose {
  uint32_t phaseMs = 0;
  MouthExpr primary = MouthExpr::Smile;
  MouthExpr from = MouthExpr::Smile;
  MouthExpr to = MouthExpr::Smile;
  float blend = 0.0f;  // Smoothstep [0, 1] from `from` -> `to`.
};

inline float mouthSmoothstep(float t) {
  const float u = std::max(0.0f, std::min(1.0f, t));
  return u * u * (3.0f - 2.0f * u);
}

// Pure deterministic mouth timeline over [0, kMouthCycleMs):
// 0..1800ms Smile hold, 1800..3000ms Smile->Frown,
// 3000..4800ms Frown hold, 4800..6000ms Frown->Confused,
// 6000..7800ms Confused hold, 7800..9000ms Confused->Smile.
inline MouthPose mouthPoseAtPhase(uint32_t rawPhaseMs) {
  const uint32_t phase = rawPhaseMs % kMouthCycleMs;
  const uint32_t stage = phase / kMouthStageMs;
  const uint32_t inStage = phase % kMouthStageMs;

  const MouthExpr fromExpr = MouthExpr(stage % 3u);
  const MouthExpr toExpr = MouthExpr((stage + 1u) % 3u);

  MouthPose out;
  out.phaseMs = phase;
  out.from = fromExpr;
  out.to = toExpr;
  if (inStage < kMouthHoldMs) {
    out.blend = 0.0f;
    out.primary = fromExpr;
  } else {
    const float raw = float(inStage - kMouthHoldMs) / float(kMouthBlendMs);
    out.blend = mouthSmoothstep(raw);
    out.primary = (out.blend < 0.5f) ? fromExpr : toExpr;
  }
  return out;
}

class MouthAnimator {
 public:
  explicit MouthAnimator(uint32_t initialOffsetMs = 0)
      : initialOffsetMs_(initialOffsetMs % kMouthCycleMs),
        phaseMs_(initialOffsetMs % kMouthCycleMs) {}

  void reset(uint32_t nowMs) {
    inited_ = true;
    lastMs_ = nowMs;
    phaseMs_ = initialOffsetMs_;
  }

  // Millis-wrap-safe unsigned delta update.
  MouthPose update(uint32_t nowMs) {
    if (!inited_) {
      inited_ = true;
      lastMs_ = nowMs;
      phaseMs_ = initialOffsetMs_;
    } else {
      const uint32_t dt = uint32_t(nowMs - lastMs_);
      lastMs_ = nowMs;
      phaseMs_ = (phaseMs_ + (dt % kMouthCycleMs)) % kMouthCycleMs;
    }
    lastPose_ = mouthPoseAtPhase(phaseMs_);
    return lastPose_;
  }

  MouthPose currentPose() const { return lastPose_; }
  uint32_t phaseMs() const { return phaseMs_; }

 private:
  uint32_t initialOffsetMs_ = 0;
  uint32_t phaseMs_ = 0;
  uint32_t lastMs_ = 0;
  bool inited_ = false;
  MouthPose lastPose_{};
};

// Pure curve evaluation in native 128x32 coordinates for normalized u in [-1, 1].
// Kept strictly within y in [14, 28] (with stroke radius <= 1.85 -> y in [12.15, 29.85],
// pixels y in [13, 29] when rounded/bounded, below the compact 2-row y=1..11 header).
inline void evalMouthShapePoint(MouthExpr expr, float u, float& outX, float& outY) {
  constexpr float kCenterX = 63.5f;
  switch (expr) {
    case MouthExpr::Smile:
      outX = kCenterX + 36.0f * u;
      outY = 15.0f + 12.0f * (1.0f - u * u);
      break;
    case MouthExpr::Frown:
      outX = kCenterX + 34.0f * u;
      outY = 27.0f - 12.0f * (1.0f - u * u);
      break;
    case MouthExpr::Confused:
      outX = kCenterX + 33.0f * u;
      outY = 21.0f + 2.8f * u + 4.4f * std::sin(3.8f * u + 0.55f);
      break;
  }
}

inline void evalMouthPoint(const MouthPose& pose, float u, float& outX, float& outY) {
  float x0 = 0.0f, y0 = 0.0f;
  evalMouthShapePoint(pose.from, u, x0, y0);
  if (pose.blend <= 0.0f || pose.from == pose.to) {
    outX = x0;
    outY = y0;
    return;
  }
  float x1 = 0.0f, y1 = 0.0f;
  evalMouthShapePoint(pose.to, u, x1, y1);
  outX = x0 + (x1 - x0) * pose.blend;
  outY = y0 + (y1 - y0) * pose.blend;
}

inline void stampMouthDisk(uint8_t* mono512, float cx, float cy, float radius) {
  const int rCeil = int(std::ceil(radius));
  const int x0 = std::max(0, int(std::floor(cx)) - rCeil);
  const int x1 = std::min(kMouthWidth - 1, int(std::ceil(cx)) + rCeil);
  // Clamp y >= 13 so the mouth never crosses into the y=0..12 top 2-row overlay + halo band.
  const int y0 = std::max(13, int(std::floor(cy)) - rCeil);
  const int y1 = std::min(kMouthHeight - 1, int(std::ceil(cy)) + rCeil);
  const float r2 = radius * radius;
  for (int py = y0; py <= y1; ++py) {
    const float dy = (float(py) + 0.5f) - cy;
    for (int px = x0; px <= x1; ++px) {
      const float dx = (float(px) + 0.5f) - cx;
      if (dx * dx + dy * dy <= r2) {
        setMonoPixelSized(mono512, kMouthWidth, kMouthHeight, px, py, true);
      }
    }
  }
}

// Render native 128x32 mouth buffer (strictly <= 512 bytes).
inline void renderMouthScene(uint8_t* mono512, size_t bufBytes, const MouthPose& pose) {
  if (!mono512 || bufBytes < kMouthMonoBytes) return;
  std::fill(mono512, mono512 + kMouthMonoBytes, uint8_t(0));
  constexpr int kSteps = 160;
  constexpr float kRadius = 1.75f;
  for (int i = 0; i <= kSteps; ++i) {
    const float u = -1.0f + 2.0f * (float(i) / float(kSteps));
    float cx = 0.0f, cy = 0.0f;
    evalMouthPoint(pose, u, cx, cy);
    stampMouthDisk(mono512, cx, cy, kRadius);
  }
}

// Compact 2-row haloed status overlay strictly bounded within 128x32 (y=1..11, halo y=0..12).
inline void drawMouthStatusOverlay(uint8_t* mono512,
                                   size_t bufBytes,
                                   AppId activeApp,
                                   const char* rightNote) {
  if (!mono512 || bufBytes < kMouthMonoBytes) return;
  char row1Left[24];
  std::snprintf(row1Left, sizeof(row1Left), "%s V%s", appShortName(activeApp), version);
  drawMonoText3x5HaloSized(mono512, kMouthWidth, kMouthHeight, 2, 1, row1Left, 1, kMouthWidth);

  const int batX = kMouthWidth - 2 - opentoy_tiny_ui::textWidth3x5(batteryText, 1);
  drawMonoText3x5HaloSized(mono512, kMouthWidth, kMouthHeight, batX, 1, batteryText, 1, kMouthWidth);

  drawMonoText3x5HaloSized(mono512, kMouthWidth, kMouthHeight, 2, 7, created, 1, kMouthWidth);

  const char* note = rightNote ? rightNote : "";
  if (note[0] != '\0') {
    const int noteX = kMouthWidth - 2 - opentoy_tiny_ui::textWidth3x5(note, 1);
    drawMonoText3x5HaloSized(mono512, kMouthWidth, kMouthHeight, noteX, 7, note, 1, kMouthWidth);
  }
}

// Native 128x32 Hello / diagnostic screen (strictly <= 512 bytes, fixed geometry under overlay).
inline void renderMouthHello(uint8_t* mono512,
                             size_t bufBytes,
                             const DiscoveryResult& disc,
                             uint8_t endpointIdx,
                             EyeSide side,
                             uint32_t nowMs) {
  if (!mono512 || bufBytes < kMouthMonoBytes) return;
  std::fill(mono512, mono512 + kMouthMonoBytes, uint8_t(0));
  drawMonoRectSized(mono512, kMouthWidth, kMouthHeight, 0, 0, kMouthWidth, kMouthHeight, true);
  fillMonoRectSized(mono512, kMouthWidth, kMouthHeight, 2, kMouthHeight - 4, 2, 2, true);
  fillMonoRectSized(mono512, kMouthWidth, kMouthHeight, kMouthWidth - 4, kMouthHeight - 4, 2, 2, true);

  char line1[32] = {};
  if (endpointIdx < disc.displayCount) {
    const auto& ep = disc.displays[endpointIdx];
    std::snprintf(line1, sizeof(line1), "%s D%u %02X CH%u 1306 %02X",
                  side == EyeSide::Mouth2 ? "MOUTH2" : "MOUTH1",
                  unsigned(endpointIdx), ep.muxAddr, unsigned(ep.channel), ep.oledAddr);
  } else {
    std::snprintf(line1, sizeof(line1), "%s 128X32 512B",
                  side == EyeSide::Mouth2 ? "MOUTH2" : "MOUTH1");
  }
  const int x1 = std::max(2, (kMouthWidth - opentoy_tiny_ui::textWidth3x5(line1, 1)) / 2);
  drawMonoText3x5Sized(mono512, kMouthWidth, kMouthHeight, x1, 14, line1, true, 1, kMouthWidth - 2);

  const char* line2 = (side == EyeSide::Mouth2) ? "128X32 512B LEAD 3.1S" : "128X32 512B 9S LOOP";
  const int x2 = std::max(2, (kMouthWidth - opentoy_tiny_ui::textWidth3x5(line2, 1)) / 2);
  drawMonoText3x5Sized(mono512, kMouthWidth, kMouthHeight, x2, 21, line2, true, 1, kMouthWidth - 2);

  const int dotX = 8 + int((nowMs / 100) % 112);
  fillMonoRectSized(mono512, kMouthWidth, kMouthHeight, dotX, 28, 3, 2, true);
}

}  // namespace xiao_qwiic
