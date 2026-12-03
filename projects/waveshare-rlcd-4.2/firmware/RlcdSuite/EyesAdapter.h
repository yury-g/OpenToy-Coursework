// SPDX-License-Identifier: MIT
#pragma once

#include "SuiteRenderScratch.h"

#if __has_include("eyes/NativeEyes.h")
#include "eyes/NativeEyes.h"
#include "eyes/Metadata.h"
#else
#include "../RlcdEyes/NativeEyes.h"
#include "../RlcdEyes/Metadata.h"
#endif

#if __has_include("rc/controls/RoadChaseControllers.h")
#include "rc/controls/RoadChaseControllers.h"
#include "rc/renderer/RoadChaseRenderer.h"
#else
#include "../RoadChase/controls/RoadChaseControllers.h"
#include "../RoadChase/renderer/RoadChaseRenderer.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace rlcd_suite {

// Canonical Eyes 1 adapter using feather_face::Companion + rlcd_eyes::renderNative.
// Adapts 400x300 black polarity directly into DisplayFrame without altering Eyes behavior.
class EyesAdapter {
 public:
  void reset(uint32_t nowMs, uint32_t seed = 0x51A7E1E5u) {
    seed_ = seed;
    persona_ = 1;
    companion_ = feather_face::Companion(persona_);
    auto settings = feather_face::Companion::settings(persona_);
    settings.seed ^= seed_;
    companion_.idle = nesso_eyes::Idle(settings);
    suspended_ = false;
    suspendStartMs_ = nowMs;
    suspendedOffsetMs_ = 0;
    pokeUntilVirtualMs_ = 0;
    syntheticPoke_ = 0;
    pokes_ = 0;
    pose_ = companion_.update(512, 512, 0, false, nowMs, 0);
  }

  void enter(uint32_t nowMs) {
    if (suspended_) {
      suspendedOffsetMs_ += uint32_t(nowMs - suspendStartMs_);
      suspended_ = false;
    }
  }

  void suspend(uint32_t nowMs) {
    if (suspended_) return;
    suspendStartMs_ = nowMs;
    suspended_ = true;
    pokeUntilVirtualMs_ = 0;
    syntheticPoke_ = 0;
  }

  void selectPersonality(unsigned id, uint32_t nowMs) {
    if (id < 1u || id > 3u) id = 1u;
    persona_ = id;
    companion_ = feather_face::Companion(persona_);
    auto settings = feather_face::Companion::settings(persona_);
    settings.seed ^= seed_ ^ uint32_t(virtualNow(nowMs));
    companion_.idle = nesso_eyes::Idle(settings);
    pokeUntilVirtualMs_ = 0;
    syntheticPoke_ = 0;
  }

  void cyclePersonality(uint32_t nowMs) {
    const unsigned nextId = (persona_ % 3u) + 1u;
    selectPersonality(nextId, nowMs);
  }

  void onInputPoll(uint32_t nowMs,
                   const road_chase::StickSample& stick,
                   const road_chase::PadEvents& pad) {
    if (suspended_) return;
    const uint32_t vNow = virtualNow(nowMs);

    if (int32_t(pokeUntilVirtualMs_ - vNow) <= 0) {
      syntheticPoke_ = 0;
    }

    // Solo debounced SELECT cycles CURIOUS -> DREAMY -> CHEEKY cleanly unless paired with X wink poke.
    if (pad.online && pad.select && !(pad.downMask & (1u << road_chase::kPinX))) {
      cyclePersonality(nowMs);
    }

    if (stick.online && stick.clickEdge) {
      ++pokes_;
      syntheticPoke_ = 3u;
      pokeUntilVirtualMs_ = vNow + 300u;
    }

    // Combine dual sticks cleanly per axis into Companion's 0..1023 eye coordinate space
    // so one physical stick axis can be overridden while the orthogonal axis tracks tilt/stick.
    float vx = 0.0f;
    float vy = 0.0f;
    if (pad.online && std::fabs(pad.vx) > 0.0f) {
      vx = pad.vx;
    } else if (stick.online && std::fabs(stick.vx) > 0.0f) {
      vx = stick.vx;
    }
    if (pad.online && std::fabs(pad.vy) > 0.0f) {
      vy = pad.vy;
    } else if (stick.online && std::fabs(stick.vy) > 0.0f) {
      vy = stick.vy;
    }
    const int eyeRawX = 512 - int(std::lround(vx * 511.0f));
    const int eyeRawY = 512 - int(std::lround(vy * 511.0f));

    // Translate Gamepad QT GPIO bits cleanly into Companion logical mask while leaving Y for HUD toggle.
    uint32_t compButtons = 0;
    const bool anyControllerOnline = pad.online || stick.online;
    if (pad.online) {
      if (pad.downMask & (1u << road_chase::kPinA)) compButtons |= feather_face::A;
      if (pad.downMask & (1u << road_chase::kPinB)) compButtons |= feather_face::B;
      if (pad.downMask & (1u << road_chase::kPinX)) compButtons |= feather_face::X;
      if (pad.downMask & (1u << road_chase::kPinStart)) compButtons |= feather_face::START;
      // Forward held SELECT only when paired with X for left-eye wink poke, not standalone cycle.
      if ((pad.downMask & (1u << road_chase::kPinSelect)) && (compButtons & feather_face::X)) {
        compButtons |= feather_face::SELECT;
      }
      if (pad.b) {
        ++pokes_;
      }
    }

    const unsigned activeMask = (int32_t(pokeUntilVirtualMs_ - vNow) > 0) ? syntheticPoke_ : 0u;
    pose_ = companion_.update(eyeRawX, eyeRawY, compButtons, anyControllerOnline, vNow, activeMask);
  }

  unsigned personality() const { return persona_; }
  const char* personalityName() const { return feather_face::personality(persona_).name; }
  const feather_face::CompanionPose& pose() const { return pose_; }
  uint32_t virtualNow(uint32_t nowMs) const { return uint32_t(nowMs - suspendedOffsetMs_); }
  uint32_t pokes() const { return pokes_; }
  uint32_t blinksTotal() const { return companion_.idle.blinks[0] + companion_.idle.blinks[1]; }

  // Renders canonical NativeEyes output into DisplayFrame (black polarity, pixel-for-pixel exact).
  static void renderToDisplayFrame(const feather_face::CompanionPose& pose,
                                   uint32_t virtualMs,
                                   bool overlayVisible,
                                   road_chase::DisplayFrame& out,
                                   SuiteRenderScratch& scratch,
                                   const char* batteryLabel = "--",
                                   uint32_t* outContentHash = nullptr) {
    auto& nativeBuf = scratch.eyes;
    // Render with header=false so eyes stay full-screen and stationary across Y overlay toggles.
    rlcd_eyes::renderNative(pose, virtualMs, nativeBuf, false);

    std::memset(out.bytes, 0x00, sizeof(out.bytes));
    for (int y = 0; y < road_chase::kHeight; ++y) {
      const int ry = (road_chase::kHeight - 1) - y;
      const int rowGroup = ry >> 2;
      const int rowShiftBase = (ry & 3) * 2;
      for (int x = 0; x < road_chase::kWidth; ++x) {
        const size_t idx = size_t(x >> 1) * 75u + size_t(rowGroup);
        const uint8_t mask = uint8_t(128u >> (rowShiftBase + (x & 1)));
        if ((nativeBuf[idx] & mask) != 0) {
          out.setWhite(x, y, true);
        }
      }
    }
    if (outContentHash) {
      *outContentHash = road_chase::render_detail::hashDisplayFrame(out);
    }

    if (overlayVisible) {
      char leftRow[48];
      std::snprintf(leftRow, sizeof(leftRow), "EYES 1 V%s %s", rlcd_eyes::version, rlcd_eyes::created);
      drawDarkHaloWhiteText(out, 8, 6, leftRow, 2);

      road_chase::render_detail::drawBatteryUnknownBadge(
          out, road_chase::kWidth - 8, 4, batteryLabel, 3, true);

      char subLeft[44];
      std::snprintf(subLeft, sizeof(subLeft), "%s SEL:STYLE A/X:MOOD",
                    feather_face::personality(pose.personality).name);
      drawDarkHaloWhiteText(out, 8, 258, subLeft, 3);

      drawDarkHaloWhiteText(out, 8, 281, "Y:HUD SEL+STR:MENU", 3);
    }
  }

  static void drawDarkHaloWhiteText(road_chase::DisplayFrame& frame,
                                    int x,
                                    int y,
                                    const char* text,
                                    int scale = 2) {
    if (!text || scale < 1) return;
    const int pad = (scale >= 2) ? 2 : 1;
    int curX = x;
    for (size_t i = 0; text[i] != '\0'; ++i) {
      const uint8_t* g = road_chase::render_detail::glyph3x5Ext(text[i]);
      for (int r = 0; r < 5; ++r) {
        const uint8_t bits = g[r];
        for (int c = 0; c < 3; ++c) {
          if (!(bits & (4u >> c))) continue;
          const int x0 = curX + c * scale;
          const int y0 = y + r * scale;
          for (int py = y0 - pad; py < y0 + scale + pad; ++py) {
            for (int px = x0 - pad; px < x0 + scale + pad; ++px) {
              frame.setWhite(px, py, false);
            }
          }
        }
      }
      curX += 4 * scale;
    }
    road_chase::render_detail::drawTextRaw(frame, x, y, text, true, scale);
  }

 private:
  feather_face::Companion companion_{1};
  feather_face::CompanionPose pose_{};
  uint32_t seed_ = 0x51A7E1E5u;
  unsigned persona_ = 1;
  uint32_t suspendStartMs_ = 0;
  uint32_t suspendedOffsetMs_ = 0;
  uint32_t pokeUntilVirtualMs_ = 0;
  unsigned syntheticPoke_ = 0;
  uint32_t pokes_ = 0;
  bool suspended_ = false;
};

}  // namespace rlcd_suite
