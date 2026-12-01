// SPDX-License-Identifier: MIT
#pragma once
#include "Companion.h"
#include "I2cMuxOled.h"
#include "Metadata.h"
#include "MonoCanvas.h"
#include <algorithm>
#include <cstdio>

namespace xiao_qwiic {

struct XiaoQwiicApp {
  AppMode mode = AppMode::Curious;
  bool headerVisible = true;  // Default ON at normal boot (APP-STATUS-BAR.md).
  feather_face::Companion companion{1};  // Curious = personality 1.

  explicit XiaoQwiicApp(AppMode initialMode = AppMode::Curious)
      : mode(initialMode), headerVisible(true), companion(1) {}

  void togglePerformance() { headerVisible = !headerVisible; }

  void setMode(AppMode nextMode) { mode = nextMode; }

  static void drawStatusOverlay(uint8_t* mono, AppMode activeMode) {
    char row1Left[24];
    std::snprintf(row1Left, sizeof(row1Left), "%s V%s", appShortName(activeMode), version);
    drawMonoText3x5Halo(mono, 2, 2, row1Left, 1);

    const int batX = kWidth - 2 - opentoy_tiny_ui::textWidth3x5(batteryText, 1);
    drawMonoText3x5Halo(mono, batX, 2, batteryText, 1);

    drawMonoText3x5Halo(mono, 2, 10, created, 1);

    const char* note = activeMode == AppMode::Curious ? "CURIOUS" : "SH1106";
    const int noteX = kWidth - 2 - opentoy_tiny_ui::textWidth3x5(note, 1);
    drawMonoText3x5Halo(mono, noteX, 10, note, 1);
  }

  static void renderHelloWorld(uint8_t* mono,
                               const DiscoveryResult& disc,
                               const TransferStats& stats,
                               uint32_t nowMs) {
    std::fill(mono, mono + kMonoBytes, uint8_t(0));
    // Full 128x64 edge-to-edge frame border + bottom-right orientation marker.
    drawMonoRect(mono, 0, 0, kWidth, kHeight, true);
    fillMonoRect(mono, kWidth - 5, kHeight - 5, 3, 3, true);
    fillMonoRect(mono, 2, kHeight - 5, 3, 3, true);

    const char* headline = "HELLO OPENTOY";
    const int headX = (kWidth - opentoy_tiny_ui::textWidth3x5(headline, 2)) / 2;
    drawMonoText3x5(mono, headX, 22, headline, true, 2);

    const char* sub = "XIAO ESP32S3 SH1106";
    const int subX = (kWidth - opentoy_tiny_ui::textWidth3x5(sub, 1)) / 2;
    drawMonoText3x5(mono, subX, 37, sub, true, 1);

    char busLine[32];
    if (disc.hasSelected) {
      std::snprintf(busLine, sizeof(busLine), "MUX %02X CH%u OLED %02X",
                    disc.selected.muxAddr, unsigned(disc.selected.channel),
                    disc.selected.oledAddr);
    } else {
      std::snprintf(busLine, sizeof(busLine), "BUS: %s",
                    discoveryStatusName(disc.status));
    }
    const int busX = (kWidth - opentoy_tiny_ui::textWidth3x5(busLine, 1)) / 2;
    drawMonoText3x5(mono, busX, 46, busLine, true, 1);

    // Subtle live activity sweep along bottom interior so refresh is visibly alive.
    const int dotX = 8 + int((nowMs / 100) % 112);
    fillMonoRect(mono, dotX, 56, 3, 2, true);
    (void)stats;
  }

  void render(uint8_t* mono,
              const DiscoveryResult& disc,
              const TransferStats& stats,
              uint32_t nowMs) {
    if (!mono) return;
    if (mode == AppMode::Hello) {
      renderHelloWorld(mono, disc, stats, nowMs);
    } else {
      const auto pose = companion.update(512, 512, 0, true, nowMs);
      feather_face::drawCompanion(pose, nowMs, mono);
    }
    if (headerVisible) {
      drawStatusOverlay(mono, mode);
    }
  }
};

}  // namespace xiao_qwiic
