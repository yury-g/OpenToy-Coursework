// SPDX-License-Identifier: MIT
#pragma once

#include "Ws7GrandTourRenderer.h"
#include "Ws7SuiteMetadata.h"
#include "Ws7SuiteRouter.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ws7_suite {

inline constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((uint16_t(r & 0xF8U)) << 8U) |
                               ((uint16_t(g & 0xFCU)) << 3U) |
                               (uint16_t(b) >> 3U));
}

inline uint32_t hashRgb565Frame32(const uint16_t* px, size_t count) {
  if (!px || count == 0U) return 1u;
  uint32_t h = 2166136261u;
  const size_t pairs = count / 2U;
  for (size_t i = 0U; i < pairs; ++i) {
    const uint32_t pair = static_cast<uint32_t>(px[2U * i]) |
                          (static_cast<uint32_t>(px[2U * i + 1U]) << 16U);
    h ^= pair;
    h *= 16777619u;
  }
  if ((count & 1U) != 0U) {
    h ^= px[count - 1U];
    h *= 16777619u;
  }
  return h ? h : 1u;
}

struct CompositorColors {
  static constexpr uint16_t kPaperWhite = rgb565(242, 238, 224);
  static constexpr uint16_t kPaperInk = rgb565(22, 26, 30);
  static constexpr uint16_t kEyesBg = rgb565(12, 16, 22);
  static constexpr uint16_t kEyesWhite = rgb565(234, 244, 238);
  static constexpr uint16_t kRailBg = rgb565(24, 28, 34);
  static constexpr uint16_t kRailPanel = rgb565(42, 48, 58);
  static constexpr uint16_t kRailActive = rgb565(228, 174, 54);
  static constexpr uint16_t kRailAccent = rgb565(82, 178, 146);
  static constexpr uint16_t kRailWarn = rgb565(214, 92, 66);
  static constexpr uint16_t kRailBorder = rgb565(84, 96, 112);
  static constexpr uint16_t kRailText = rgb565(238, 242, 248);
  static constexpr uint16_t kDarkText = rgb565(18, 20, 24);
  static constexpr uint16_t kPickerBg = rgb565(16, 20, 26);
  static constexpr uint16_t kPickerCard = rgb565(34, 42, 52);
  static constexpr uint16_t kPickerSelected = rgb565(56, 86, 78);
  static constexpr uint16_t kPickerBorder = rgb565(140, 196, 174);
  static constexpr uint16_t kHaloWhite = rgb565(248, 246, 238);
  static constexpr uint16_t kHaloDark = rgb565(14, 16, 20);
};

// Holds precomputed Delsarte PSRAM buffers for 800x480 native rendering.
struct DelsartePsramBuffers {
  uint8_t* baseGray = nullptr;
  uint8_t* provGray = nullptr;
  uint8_t* anchorCrops[ws7_pack::GAZE_COUNT]{};
  uint8_t* dirtyGray = nullptr;
  bool valid = false;
};

// Pure C++17 native 800x480 RGB565 compositor shared by firmware and host preview tools.
class Ws7SuiteCompositor {
 public:
  Ws7SuiteCompositor() {
    for (int x = 0; x < VIEWPORT_W; ++x) {
      xSrc_[x] = uint16_t((x * road_chase::kWidth) / VIEWPORT_W);
    }
    for (int y = 0; y < SCREEN_H; ++y) {
      ySrc_[y] = uint16_t((y * road_chase::kHeight) / SCREEN_H);
    }
  }

  void setTourService(void (*service)()) { tourScratch_.service = service; }

  void composeFullRgb565(const Ws7SuiteRouter& router,
                         const road_chase::DisplayFrame& rlcdFrame,
                         const DelsartePsramBuffers& dBuf,
                         uint16_t* dst800x480) const {
    if (!dst800x480) return;

    if (router.pickerOpen()) {
      drawPickerFull(router, dst800x480);
      return;
    }

    const Ws7AppId app = router.activeApp();
    if (app == WS7_APP_DELSARTE && dBuf.valid) {
      drawDelsarteFull(router.delsarte(), dBuf, dst800x480);
      drawCornerPillsAndStatus(router, dst800x480, true);
      return;
    }

    if (app == WS7_APP_ROADCHASE) {
      if (router.isGrandTourModeSelected()) {
        Ws7GrandTourRenderer::renderFullRgb565(
            router.grandTour(),
            router.tourUiHighlight(),
            router.overlayVisible(),
            router.telemetry().fbUpdateFps,
            tourScratch_,
            dst800x480);
        return;
      }
      drawCenteredRlcdViewport(rlcdFrame, dst800x480, CompositorColors::kPaperWhite, CompositorColors::kPaperInk);
      drawRoadChaseRails(router, dst800x480);
      if (router.overlayVisible()) {
        drawStatusBar(router, dst800x480, VIEWPORT_X0 + 8, VIEWPORT_X0 + VIEWPORT_W - 8, false);
      }
      return;
    }

    const uint16_t fg = (app == WS7_APP_EYES1) ? CompositorColors::kEyesWhite : CompositorColors::kPaperWhite;
    const uint16_t bg = (app == WS7_APP_EYES1) ? CompositorColors::kEyesBg : CompositorColors::kPaperInk;
    const uint16_t sideBg = CompositorColors::kRailBg;
    drawPillarboxedRlcdViewport(rlcdFrame, dst800x480, sideBg, fg, bg);
    drawSubAppRails(app, router, dst800x480);
    drawCornerPillsAndStatus(router, dst800x480, false);
  }

 private:
  static inline void putPx(uint16_t* buf, int x, int y, uint16_t c) {
    if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) {
      buf[size_t(y) * SCREEN_W + size_t(x)] = c;
    }
  }

  static void fillRect(uint16_t* buf, int x, int y, int w, int h, uint16_t c) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(SCREEN_W, x + w);
    const int y1 = std::min(SCREEN_H, y + h);
    for (int py = y0; py < y1; ++py) {
      uint16_t* row = buf + size_t(py) * SCREEN_W;
      for (int px = x0; px < x1; ++px) {
        row[px] = c;
      }
    }
  }

  static void drawRectOutline(uint16_t* buf, int x, int y, int w, int h, uint16_t c, int t = 2) {
    fillRect(buf, x, y, w, t, c);
    fillRect(buf, x, y + h - t, w, t, c);
    fillRect(buf, x, y, t, h, c);
    fillRect(buf, x + w - t, y, t, h, c);
  }

  static void drawText(uint16_t* buf, int x, int y, const char* text, uint16_t c, int scale = 2) {
    if (!text || scale < 1) return;
    int cx = x;
    for (size_t i = 0; text[i] != '\0'; ++i) {
      const uint8_t* g = road_chase::render_detail::glyph3x5Ext(text[i]);
      for (int r = 0; r < 5; ++r) {
        const uint8_t bits = g[r];
        for (int col = 0; col < 3; ++col) {
          if ((bits & (4u >> col)) == 0u) continue;
          fillRect(buf, cx + col * scale, y + r * scale, scale, scale, c);
        }
      }
      cx += 4 * scale;
    }
  }

  static void drawHaloText(uint16_t* buf,
                           int x,
                           int y,
                           const char* text,
                           uint16_t fg,
                           uint16_t halo,
                           int scale = 2) {
    if (!text || scale < 1) return;
    const int pad = (scale >= 2) ? 2 : 1;
    int cx = x;
    for (size_t i = 0; text[i] != '\0'; ++i) {
      const uint8_t* g = road_chase::render_detail::glyph3x5Ext(text[i]);
      for (int r = 0; r < 5; ++r) {
        const uint8_t bits = g[r];
        for (int col = 0; col < 3; ++col) {
          if ((bits & (4u >> col)) == 0u) continue;
          fillRect(buf, cx + col * scale - pad, y + r * scale - pad, scale + 2 * pad, scale + 2 * pad, halo);
        }
      }
      cx += 4 * scale;
    }
    drawText(buf, x, y, text, fg, scale);
  }

  static void drawCenteredText(uint16_t* buf, int boxX, int boxW, int y, const char* text, uint16_t c, int scale = 2) {
    const int tw = road_chase::render_detail::textWidth(text, scale);
    drawText(buf, boxX + (boxW - tw) / 2, y, text, c, scale);
  }

  static void drawRailButton(uint16_t* buf,
                             int x,
                             int y,
                             int w,
                             int h,
                             const char* line1,
                             const char* line2,
                             uint16_t bg,
                             uint16_t border,
                             uint16_t textCol) {
    fillRect(buf, x + 4, y + 3, w - 8, h - 6, bg);
    drawRectOutline(buf, x + 4, y + 3, w - 8, h - 6, border, 2);
    if (line2 && line2[0]) {
      drawCenteredText(buf, x, w, y + (h / 2) - 13, line1, textCol, 2);
      drawCenteredText(buf, x, w, y + (h / 2) + 4, line2, textCol, 2);
    } else {
      drawCenteredText(buf, x, w, y + (h / 2) - 5, line1, textCol, 2);
    }
  }

  void drawCenteredRlcdViewport(const road_chase::DisplayFrame& rlcdFrame,
                                uint16_t* dst,
                                uint16_t whiteColor,
                                uint16_t blackColor) const {
    for (int y = 0; y < SCREEN_H; ++y) {
      const int sy = ySrc_[y];
      const uint8_t* srcRow = rlcdFrame.bytes + size_t(sy) * road_chase::DisplayFrame::kBytesPerRow;
      uint16_t* dstRow = dst + size_t(y) * SCREEN_W + VIEWPORT_X0;
      for (int x = 0; x < VIEWPORT_W; ++x) {
        const int sx = xSrc_[x];
        const bool isWhite = (srcRow[sx >> 3] & uint8_t(1u << (sx & 7))) != 0;
        dstRow[x] = isWhite ? whiteColor : blackColor;
      }
    }
  }

  void drawPillarboxedRlcdViewport(const road_chase::DisplayFrame& rlcdFrame,
                                   uint16_t* dst,
                                   uint16_t sideColor,
                                   uint16_t whiteColor,
                                   uint16_t blackColor) const {
    for (int y = 0; y < SCREEN_H; ++y) {
      uint16_t* fullRow = dst + size_t(y) * SCREEN_W;
      for (int x = 0; x < VIEWPORT_X0; ++x) {
        fullRow[x] = sideColor;
      }
      for (int x = VIEWPORT_X0 + VIEWPORT_W; x < SCREEN_W; ++x) {
        fullRow[x] = sideColor;
      }
    }
    drawCenteredRlcdViewport(rlcdFrame, dst, whiteColor, blackColor);
  }

  void drawRoadChaseRails(const Ws7SuiteRouter& router, uint16_t* dst) const {
    fillRect(dst, 0, 0, RAIL_W, SCREEN_H, CompositorColors::kRailBg);
    fillRect(dst, SCREEN_W - RAIL_W, 0, RAIL_W, SCREEN_H, CompositorColors::kRailBg);

    const Ws7RailHighlight& hl = router.railHighlight();
    const auto& g = router.roadChase().game();
    const bool paused = (g.state == road_chase::ST_PAUSE);
    const bool af = router.autoFireAssist();

    // Left rail
    drawRailButton(dst, 0, 0, RAIL_W, 64, "APPS", nullptr,
                   hl.apps ? CompositorColors::kRailActive : CompositorColors::kRailPanel,
                   CompositorColors::kRailBorder, CompositorColors::kRailText);
    drawRailButton(dst, 0, 66, RAIL_W, 64, paused ? "PLAY" : "PAUSE", nullptr,
                   (hl.pause || paused) ? CompositorColors::kRailActive : CompositorColors::kRailPanel,
                   CompositorColors::kRailBorder, CompositorColors::kRailText);

    // Analog steer/throttle pad
    fillRect(dst, 4, 134, RAIL_W - 8, 192,
             hl.steerPad ? CompositorColors::kRailAccent : CompositorColors::kRailPanel);
    drawRectOutline(dst, 4, 134, RAIL_W - 8, 192, CompositorColors::kRailBorder, 2);
    fillRect(dst, 40 - 1, 146, 2, 168, CompositorColors::kRailBorder);
    fillRect(dst, 12, 230, RAIL_W - 24, 2, CompositorColors::kRailBorder);
    drawCenteredText(dst, 0, RAIL_W, 144, "SPD+", CompositorColors::kRailText, 1);
    drawCenteredText(dst, 0, RAIL_W, 224, "STEER", CompositorColors::kRailText, 1);
    drawCenteredText(dst, 0, RAIL_W, 312, "BRK-", CompositorColors::kRailText, 1);

    drawRailButton(dst, 0, 330, RAIL_W, 72, "<<", "LEFT",
                   hl.steerLeft ? CompositorColors::kRailActive : CompositorColors::kRailPanel,
                   CompositorColors::kRailBorder, CompositorColors::kRailText);
    drawRailButton(dst, 0, 404, RAIL_W, 74, ">>", "RIGHT",
                   hl.steerRight ? CompositorColors::kRailActive : CompositorColors::kRailPanel,
                   CompositorColors::kRailBorder, CompositorColors::kRailText);

    // Right rail
    const int rx = SCREEN_W - RAIL_W;
    drawRailButton(dst, rx, 0, RAIL_W, 64, "HUD", router.overlayVisible() ? "ON" : "OFF",
                   hl.hud ? CompositorColors::kRailActive : CompositorColors::kRailPanel,
                   CompositorColors::kRailBorder, CompositorColors::kRailText);
    drawRailButton(dst, rx, 66, RAIL_W, 68, "MODE",
                   g.mode == road_chase::MODE_CREATIVE ? "CRTV" : (g.mode == road_chase::MODE_AUTO ? "AUTO" : "NORM"),
                   hl.mode ? CompositorColors::kRailActive : CompositorColors::kRailAccent,
                   CompositorColors::kRailBorder, CompositorColors::kRailText);
    drawRailButton(dst, rx, 136, RAIL_W, 68, "AF", af ? "ON" : "OFF",
                   hl.autoFire ? CompositorColors::kRailActive
                               : (af ? CompositorColors::kRailAccent : CompositorColors::kRailPanel),
                   CompositorColors::kRailBorder, CompositorColors::kRailText);
    drawRailButton(dst, rx, 206, RAIL_W, 70, "WPN", road_chase::specialName(g.pl.sp),
                   hl.wpn ? CompositorColors::kRailActive : CompositorColors::kRailPanel,
                   CompositorColors::kRailBorder, CompositorColors::kRailText);
    drawRailButton(dst, rx, 278, RAIL_W, 92, "SPEC", "GO",
                   hl.special ? CompositorColors::kRailActive : CompositorColors::kRailPanel,
                   CompositorColors::kRailBorder, CompositorColors::kRailText);
    drawRailButton(dst, rx, 372, RAIL_W, 106, "FIRE", "MG",
                   hl.fire ? CompositorColors::kRailActive : CompositorColors::kRailWarn,
                   CompositorColors::kRailBorder, CompositorColors::kRailText);
  }

  void drawSubAppRails(Ws7AppId app, const Ws7SuiteRouter& router, uint16_t* dst) const {
    const int rx = SCREEN_W - RAIL_W;
    if (app == WS7_APP_EYES1) {
      drawRailButton(dst, rx, 408, RAIL_W, 68, "PERS", router.eyes().personalityName(),
                     CompositorColors::kRailPanel, CompositorColors::kRailBorder, CompositorColors::kRailText);
    } else if (app == WS7_APP_DITHER || app == WS7_APP_VIBES) {
      drawRailButton(dst, 0, 200, RAIL_W, 88, "ALG", "MODE",
                     CompositorColors::kRailPanel, CompositorColors::kRailBorder, CompositorColors::kRailText);
      drawRailButton(dst, rx, 200, RAIL_W, 88, "NEXT", "SCENE",
                     CompositorColors::kRailAccent, CompositorColors::kRailBorder, CompositorColors::kRailText);
    }
  }

  void drawDelsarteFull(const ws7_delsarte::Controller& ctrl,
                        const DelsartePsramBuffers& dBuf,
                        uint16_t* dst) const {
    if (ctrl.isProvenance()) {
      for (size_t i = 0; i < size_t(SCREEN_W) * SCREEN_H; ++i) {
        dst[i] = ws7_pack::ARCHIVAL_LUT_LE[dBuf.provGray[i]];
      }
      return;
    }
    for (size_t i = 0; i < size_t(SCREEN_W) * SCREEN_H; ++i) {
      dst[i] = ws7_pack::ARCHIVAL_LUT_LE[dBuf.baseGray[i]];
    }
    const int8_t settled = ctrl.settledAnchor();
    const uint8_t* exactCrop = (settled >= 0 && settled < ws7_pack::GAZE_COUNT) ? dBuf.anchorCrops[settled] : nullptr;
    ws7_delsarte::composeScleraDirtyRectGray(
        dBuf.dirtyGray,
        dBuf.baseGray,
        ws7_pack::WIDTH,
        ws7_pack::SCLERA_X0,
        ws7_pack::SCLERA_Y0,
        ws7_pack::SCLERA_W,
        ws7_pack::SCLERA_H,
        ws7_pack::SCLERA_MASK_BITS,
        ws7_pack::IRIS_LUMA,
        ws7_pack::IRIS_W,
        ws7_pack::IRIS_H,
        exactCrop,
        ctrl.currentPupilX16(),
        ctrl.currentPupilY16());
    for (uint16_t ly = 0; ly < ws7_pack::SCLERA_H; ++ly) {
      uint16_t* row = dst + size_t(ws7_pack::SCLERA_Y0 + ly) * SCREEN_W + ws7_pack::SCLERA_X0;
      const uint8_t* src = dBuf.dirtyGray + size_t(ly) * ws7_pack::SCLERA_W;
      for (uint16_t lx = 0; lx < ws7_pack::SCLERA_W; ++lx) {
        row[lx] = ws7_pack::ARCHIVAL_LUT_LE[src[lx]];
      }
    }
  }

  void drawCornerPillsAndStatus(const Ws7SuiteRouter& router, uint16_t* dst, bool delSarteEdgeToEdge) const {
    const int leftBound = delSarteEdgeToEdge ? 88 : (VIEWPORT_X0 + 8);
    const int rightBound = delSarteEdgeToEdge ? (SCREEN_W - 88) : (VIEWPORT_X0 + VIEWPORT_W - 8);
    if (router.overlayVisible()) {
      drawRailButton(dst, 0, 0, RAIL_W, 52, "APPS", nullptr,
                     CompositorColors::kRailPanel, CompositorColors::kRailBorder, CompositorColors::kRailText);
      drawRailButton(dst, SCREEN_W - RAIL_W, 0, RAIL_W, 52, "HUD", "ON",
                     CompositorColors::kRailPanel, CompositorColors::kRailBorder, CompositorColors::kRailText);
      drawStatusBar(router, dst, leftBound, rightBound, router.activeApp() == WS7_APP_EYES1);
    } else if (delSarteEdgeToEdge) {
      // Discreet corner affordance in the empty upper-left margin; leaves non-game plate clean.
      drawRailButton(dst, 6, 6, 56, 24, "APPS", nullptr,
                     CompositorColors::kPaperWhite, CompositorColors::kRailBorder, CompositorColors::kDarkText);
    } else {
      // Discreet pill inside the dark 80px sidebar outside the 640x480 art frame.
      drawRailButton(dst, 8, 6, 64, 28, "APPS", nullptr,
                     CompositorColors::kRailPanel, CompositorColors::kRailBorder, CompositorColors::kRailText);
    }
  }

  void drawStatusBar(const Ws7SuiteRouter& router,
                     uint16_t* dst,
                     int leftX,
                     int rightX,
                     bool lightInk) const {
    if (!router.overlayVisible()) return;
    const uint16_t fg = lightInk ? CompositorColors::kEyesWhite : CompositorColors::kDarkText;
    const uint16_t halo = lightInk ? CompositorColors::kHaloDark : CompositorColors::kHaloWhite;
    const auto& info = kWs7Apps[uint8_t(router.activeApp()) % kWs7AppCount];

    char header[64];
    std::snprintf(header, sizeof(header), "%s V%s %s", info.label, SUITE_VERSION, SUITE_CREATED);
    drawHaloText(dst, leftX, 6, header, fg, halo, 2);

    const int batW = road_chase::render_detail::textWidth(SUITE_BATTERY_TEXT, 2);
    drawHaloText(dst, rightX - batW, 6, SUITE_BATTERY_TEXT, fg, halo, 2);
    drawCompactPerfFpsGauge(router, dst, rightX, SCREEN_H - 20);
  }

  void drawCompactPerfFpsGauge(const Ws7SuiteRouter& router, uint16_t* dst, int rightX, int y) const {
    const auto& t = router.telemetry();
    char fpsText[32];
    std::snprintf(fpsText, sizeof(fpsText), "%lu FB/S", static_cast<unsigned long>(t.fbUpdateFps));
    const int tw = road_chase::render_detail::textWidth(fpsText, 2);
    drawHaloText(dst, rightX - tw, y, fpsText, CompositorColors::kDarkText, CompositorColors::kHaloWhite, 2);
  }

  void drawPickerFull(const Ws7SuiteRouter& router, uint16_t* dst) const {
    fillRect(dst, 0, 0, SCREEN_W, SCREEN_H, CompositorColors::kPickerBg);
    drawRectOutline(dst, 8, 8, SCREEN_W - 16, SCREEN_H - 16, CompositorColors::kPickerBorder, 2);

    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), "%s V%s %s", SUITE_NAME, SUITE_VERSION, SUITE_CREATED);
    drawText(dst, 26, 24, hdr, CompositorColors::kRailText, 3);
    const int bw = road_chase::render_detail::textWidth(SUITE_BATTERY_TEXT, 2);
    drawText(dst, SCREEN_W - 26 - bw, 28, SUITE_BATTERY_TEXT, CompositorColors::kRailText, 2);
    drawText(dst, 26, 56, "TOUCH ANY APP CARD TO LAUNCH OR RESUME", CompositorColors::kRailAccent, 2);

    for (size_t i = 0; i < kWs7AppCount; ++i) {
      const int row = int(i) / 3;
      const int col = int(i) % 3;
      const int cx = 44 + col * 244;
      const int cy = 88 + row * 144;
      const bool selected = (router.activeApp() == kWs7Apps[i].id);
      fillRect(dst, cx, cy, 224, 124,
               selected ? CompositorColors::kPickerSelected : CompositorColors::kPickerCard);
      drawRectOutline(dst, cx, cy, 224, 124,
                      selected ? CompositorColors::kRailActive : CompositorColors::kPickerBorder,
                      selected ? 3 : 2);
      drawText(dst, cx + 14, cy + 16, kWs7Apps[i].label, CompositorColors::kRailText, 3);
      drawText(dst, cx + 14, cy + 52, kWs7Apps[i].subtitle, CompositorColors::kRailAccent, 1);
      drawText(dst, cx + 14, cy + 70, kWs7Apps[i].statusNote, CompositorColors::kRailText, 1);
      drawText(dst, cx + 14, cy + 96, selected ? "> ACTIVE" : "TAP TO OPEN",
               selected ? CompositorColors::kRailActive : CompositorColors::kRailBorder, 2);
    }

    drawRailButton(dst, 260, 404, 280, 50, "RESUME APP", nullptr,
                   CompositorColors::kRailAccent, CompositorColors::kRailText, CompositorColors::kDarkText);
    drawRailButton(dst, 600, 404, 160, 50, "HUD", router.overlayVisible() ? "ON" : "OFF",
                   CompositorColors::kRailPanel, CompositorColors::kPickerBorder, CompositorColors::kRailText);
  }

  uint16_t xSrc_[VIEWPORT_W]{};
  uint16_t ySrc_[SCREEN_H]{};
  mutable GrandTourRenderScratch tourScratch_{};
};

}  // namespace ws7_suite
