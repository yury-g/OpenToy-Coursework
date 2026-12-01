// SPDX-License-Identifier: MIT
#pragma once
#include "Companion.h"
#include "I2cMuxOled.h"
#include "Metadata.h"
#include "MonoCanvas.h"
#include "SeesawGamepad.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace xiao_qwiic {

struct XiaoQwiicApp {
  AppMode mode = AppMode::Curious;
  bool headerVisible = true;  // Default ON at normal boot (APP-STATUS-BAR.md).
  feather_face::Companion companion{1};  // Curious = personality 1.
  uint32_t lastDisconnectGen_ = 0;
  feather_face::CompanionPose lastPose_{};

  explicit XiaoQwiicApp(AppMode initialMode = AppMode::Curious)
      : mode(initialMode), headerVisible(true), companion(1) {}

  void togglePerformance() { headerVisible = !headerVisible; }

  void setMode(AppMode nextMode) { mode = nextMode; }

  static void drawStatusOverlay(uint8_t* mono,
                                AppMode activeMode,
                                EyeSide side = EyeSide::WholeFace) {
    char row1Left[24];
    std::snprintf(row1Left, sizeof(row1Left), "%s V%s", appShortName(activeMode), version);
    drawMonoText3x5Halo(mono, 2, 2, row1Left, 1);

    const int batX = kWidth - 2 - opentoy_tiny_ui::textWidth3x5(batteryText, 1);
    drawMonoText3x5Halo(mono, batX, 2, batteryText, 1);

    drawMonoText3x5Halo(mono, 2, 10, created, 1);

    const char* note = activeMode == AppMode::Curious ? "CURIOUS" : "SH1106";
    if (side == EyeSide::Left) note = "LEFT";
    else if (side == EyeSide::Right) note = "RIGHT";
    const int noteX = kWidth - 2 - opentoy_tiny_ui::textWidth3x5(note, 1);
    drawMonoText3x5Halo(mono, noteX, 10, note, 1);
  }

  static void renderHelloWorld(uint8_t* mono,
                               const DiscoveryResult& disc,
                               uint8_t endpointIdx,
                               EyeSide side,
                               uint32_t nowMs) {
    std::fill(mono, mono + kMonoBytes, uint8_t(0));
    // Full 128x64 edge-to-edge frame border + bottom orientation markers.
    drawMonoRect(mono, 0, 0, kWidth, kHeight, true);
    fillMonoRect(mono, kWidth - 5, kHeight - 5, 3, 3, true);
    fillMonoRect(mono, 2, kHeight - 5, 3, 3, true);

    const bool dual = disc.displayCount == 2 && endpointIdx < disc.displayCount &&
                      (side == EyeSide::Left || side == EyeSide::Right);
    const char* headline = dual
        ? (side == EyeSide::Left ? "LEFT EYE" : "RIGHT EYE")
        : "HELLO OPENTOY";
    const int headY = dual ? 19 : 22;
    const int headX = (kWidth - opentoy_tiny_ui::textWidth3x5(headline, 2)) / 2;
    drawMonoText3x5(mono, headX, headY, headline, true, 2);

    const char* sub = "XIAO ESP32S3 SH1106";
    const int subY = dual ? 32 : 37;
    const int subX = (kWidth - opentoy_tiny_ui::textWidth3x5(sub, 1)) / 2;
    drawMonoText3x5(mono, subX, subY, sub, true, 1);

    char busLine[32];
    if (dual) {
      const auto& ep = disc.displays[endpointIdx];
      std::snprintf(busLine, sizeof(busLine), "D%u %02X CH%u OLED %02X",
                    unsigned(endpointIdx), ep.muxAddr, unsigned(ep.channel), ep.oledAddr);
    } else if (disc.displayCount >= 1) {
      const auto& ep = disc.displays[0];
      std::snprintf(busLine, sizeof(busLine), "MUX %02X CH%u OLED %02X",
                    ep.muxAddr, unsigned(ep.channel), ep.oledAddr);
    } else {
      std::snprintf(busLine, sizeof(busLine), "BUS: %s",
                    discoveryStatusName(disc.status));
    }
    const int busY = dual ? 42 : 46;
    const int busX = (kWidth - opentoy_tiny_ui::textWidth3x5(busLine, 1)) / 2;
    drawMonoText3x5(mono, busX, busY, busLine, true, 1);

    // Subtle live activity sweep along bottom interior so refresh is visibly alive.
    const int dotX = 8 + int((nowMs / 100) % 112);
    fillMonoRect(mono, dotX, 56, 3, 2, true);
  }

  static void renderHelloWorld(uint8_t* mono,
                               const DiscoveryResult& disc,
                               const TransferStats& stats,
                               uint32_t nowMs) {
    (void)stats;
    renderHelloWorld(mono, disc, 0,
                     disc.displayCount == 2 ? EyeSide::Left : EyeSide::WholeFace,
                     nowMs);
  }

  // Project one canonical Companion eye (0=left, 1=right) centered and scaled into
  // 128x64 with preserved aspect ratio, motion-envelope fit (including manual vertical
  // shift and anger jitter), and fixed geometry independent of status overlay visibility.
  static void drawSingleEye(const feather_face::CompanionPose& pose,
                            unsigned eye,
                            uint32_t nowMs,
                            uint8_t* mono) {
    if (!mono) return;
    std::fill(mono, mono + kMonoBytes, uint8_t(0));
    if (eye > 1) return;

    const auto& face = pose.eye[eye];
    const int mood = pose.mood[eye];
    const auto shake = nesso_eyes::jitter(nowMs, mood, eye);
    const auto& pers = feather_face::personality(pose.personality);
    const int shift = eyeWhiteY(face) - 16;
    const int offsetY = pers.eyeOffset[eye];

    const float envelopeH = 36.0f + 2.0f * float(std::abs(shift)) + 2.0f * float(std::abs(offsetY));
    const float scale = std::max(1.0f, float(kHeight) / envelopeH);
    const float invScale = 1.0f / scale;

    const float centerX = 14.0f - float(shake.x);
    const float centerY = 16.0f - float(shift + shake.y + offsetY);

    for (int py = 0; py < kHeight; ++py) {
      const int ly = int(std::floor(centerY + (float(py) + 0.5f - float(kHeight) * 0.5f) * invScale));
      if (ly < 0 || ly >= 32) continue;
      for (int px = 0; px < kWidth; ++px) {
        const int lx = int(std::floor(centerX + (float(px) + 0.5f - float(kWidth) * 0.5f) * invScale));
        if (lx < 0 || lx >= 28) continue;
        if (feather_face::companionPixel(face, mood, pose.originalShape, eye, lx, ly, pose.personality)) {
          setMonoPixel(mono, px, py, true);
        }
      }
    }
  }

  feather_face::CompanionPose advancePose(const SeesawGamepadController& gamepad, uint32_t nowMs) {
    if (gamepad.input.disconnectGen != lastDisconnectGen_) {
      lastDisconnectGen_ = gamepad.input.disconnectGen;
      companion.update(512, 512, 0, false, nowMs);
    }
    const bool valid = gamepad.isInputValid(nowMs);
    const int gx = valid ? gamepad.input.x : 512;
    const int gy = valid ? gamepad.input.y : 512;
    const uint32_t gbtn = valid ? gamepad.input.buttons : 0;
    lastPose_ = companion.update(gx, gy, gbtn, valid, nowMs);
    return lastPose_;
  }

  void renderDisplays(uint8_t monoOut[kMaxDisplays][kMonoBytes],
                      const Sh1106MuxController& ctrl,
                      const SeesawGamepadController& gamepad,
                      uint32_t nowMs) {
    const auto& disc = ctrl.discovery;
    if (mode == AppMode::Hello) {
      if (disc.displayCount == 2) {
        for (uint8_t i = 0; i < 2; ++i) {
          const EyeSide side = ctrl.sideForDisplay(i);
          renderHelloWorld(monoOut[i], disc, i, side, nowMs);
          if (headerVisible) drawStatusOverlay(monoOut[i], mode, side);
        }
      } else {
        renderHelloWorld(monoOut[0], disc, 0, EyeSide::WholeFace, nowMs);
        if (headerVisible) drawStatusOverlay(monoOut[0], mode, EyeSide::WholeFace);
      }
      return;
    }

    // Compute ONE CompanionPose per frame and project both eyes from that same pose.
    const auto pose = advancePose(gamepad, nowMs);
    if (disc.displayCount == 2) {
      for (uint8_t i = 0; i < 2; ++i) {
        const EyeSide side = ctrl.sideForDisplay(i);
        const unsigned eyeIdx = (side == EyeSide::Right) ? 1u : 0u;
        drawSingleEye(pose, eyeIdx, nowMs, monoOut[i]);
        if (headerVisible) drawStatusOverlay(monoOut[i], mode, side);
      }
    } else {
      feather_face::drawCompanion(pose, nowMs, monoOut[0]);
      if (headerVisible) drawStatusOverlay(monoOut[0], mode, EyeSide::WholeFace);
    }
  }

  void render(uint8_t* mono,
              const DiscoveryResult& disc,
              const TransferStats& stats,
              const SeesawGamepadController& gamepad,
              uint32_t nowMs) {
    if (!mono) return;
    if (mode == AppMode::Hello) {
      renderHelloWorld(mono, disc, stats, nowMs);
    } else {
      const auto pose = advancePose(gamepad, nowMs);
      feather_face::drawCompanion(pose, nowMs, mono);
    }
    if (headerVisible) {
      drawStatusOverlay(mono, mode, EyeSide::WholeFace);
    }
  }

  void render(uint8_t* mono,
              const DiscoveryResult& disc,
              const TransferStats& stats,
              uint32_t nowMs) {
    const SeesawGamepadController disconnected;
    render(mono, disc, stats, disconnected, nowMs);
  }
};

}  // namespace xiao_qwiic
