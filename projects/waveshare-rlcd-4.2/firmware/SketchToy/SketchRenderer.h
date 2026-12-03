// SPDX-License-Identifier: MIT
#pragma once

#include "Metadata.h"
#include "SketchBrush.h"
#include "SketchEngine.h"
#include "SketchScheduler.h"

#if __has_include("TinyFont3x5.h")
#include "TinyFont3x5.h"
#else
#include "../../../animatronic-eyes/shared/TinyFont3x5.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace sketch_toy {

// Display-only 400x300 1-bit framebuffer: bit 1 = white paper, bit 0 = black ink.
// Completely separate from persistent SketchCanvas so cursor and overlays never persist.
struct DisplayFrame {
  static constexpr size_t kBytesPerRow = size_t(kWidth) / 8u;
  static constexpr size_t kTotalBytes = kBytesPerRow * size_t(kHeight);

  uint8_t bytes[kTotalBytes]{};

  void clearWhite() { std::memset(bytes, 0xFF, sizeof(bytes)); }

  bool isWhite(int x, int y) const {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return true;
    const size_t idx = size_t(y) * kBytesPerRow + size_t(x >> 3);
    return (bytes[idx] & uint8_t(1u << (x & 7))) != 0;
  }

  void setWhite(int x, int y, bool white) {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return;
    const size_t idx = size_t(y) * kBytesPerRow + size_t(x >> 3);
    const uint8_t mask = uint8_t(1u << (x & 7));
    if (white) {
      bytes[idx] |= mask;
    } else {
      bytes[idx] &= uint8_t(~mask);
    }
  }

  void xorPixel(int x, int y) {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return;
    const size_t idx = size_t(y) * kBytesPerRow + size_t(x >> 3);
    bytes[idx] ^= uint8_t(1u << (x & 7));
  }

  uint32_t fnv1aHash() const {
    uint32_t h = 2166136261u;
    for (uint8_t b : bytes) {
      h ^= b;
      h *= 16777619u;
    }
    return h;
  }
};

namespace detail {

inline void fillRectFrame(DisplayFrame& f, int x, int y, int w, int h, bool white) {
  for (int py = y; py < y + h; ++py) {
    for (int px = x; px < x + w; ++px) {
      f.setWhite(px, py, white);
    }
  }
}

inline void drawHaloRect(DisplayFrame& f, int x, int y, int w, int h) {
  // White 1-px outer & inner halo around a 1-px black rectangle (transparent interior).
  for (int px = x - 1; px <= x + w; ++px) {
    f.setWhite(px, y - 1, true);
    f.setWhite(px, y + 1, true);
    f.setWhite(px, y + h - 2, true);
    f.setWhite(px, y + h, true);
  }
  for (int py = y - 1; py <= y + h; ++py) {
    f.setWhite(x - 1, py, true);
    f.setWhite(x + 1, py, true);
    f.setWhite(x + w - 2, py, true);
    f.setWhite(x + w, py, true);
  }
  for (int px = x; px < x + w; ++px) {
    f.setWhite(px, y, false);
    f.setWhite(px, y + h - 1, false);
  }
  for (int py = y; py < y + h; ++py) {
    f.setWhite(x, py, false);
    f.setWhite(x + w - 1, py, false);
  }
}

inline void drawCircleOutline(DisplayFrame& f, int cx, int cy, int r, bool halo) {
  for (int dy = -r - 1; dy <= r + 1; ++dy) {
    for (int dx = -r - 1; dx <= r + 1; ++dx) {
      const int d2 = dx * dx + dy * dy;
      if (halo && d2 >= (r - 1) * (r - 1) && d2 <= (r + 1) * (r + 1)) {
        f.setWhite(cx + dx, cy + dy, true);
      }
    }
  }
  for (int dy = -r; dy <= r; ++dy) {
    for (int dx = -r; dx <= r; ++dx) {
      const int d2 = dx * dx + dy * dy;
      if (d2 >= (r - 1) * (r - 1) && d2 <= r * r + 1) {
        f.setWhite(cx + dx, cy + dy, false);
      }
    }
  }
}

inline void drawTextRaw(DisplayFrame& frame,
                        int x,
                        int y,
                        const char* text,
                        bool white,
                        int scale = 1) {
  if (!text || scale < 1) return;
  int curX = x;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    const uint8_t* g = opentoy_tiny_ui::glyph3x5(text[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        for (int sy = 0; sy < scale; ++sy) {
          for (int sx = 0; sx < scale; ++sx) {
            frame.setWhite(curX + c * scale + sx, y + r * scale + sy, white);
          }
        }
      }
    }
    curX += 4 * scale;
  }
}

inline void drawHaloText(DisplayFrame& frame,
                         int x,
                         int y,
                         const char* text,
                         int scale = 2) {
  if (!text || scale < 1) return;
  int curX = x;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    const uint8_t* g = opentoy_tiny_ui::glyph3x5(text[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        const int x0 = curX + c * scale;
        const int y0 = y + r * scale;
        for (int py = y0 - 1; py <= y0 + scale; ++py) {
          for (int px = x0 - 1; px <= x0 + scale; ++px) {
            frame.setWhite(px, py, true);
          }
        }
      }
    }
    curX += 4 * scale;
  }
  drawTextRaw(frame, x, y, text, false, scale);
}

enum class ButtonVisualState : uint8_t { Idle = 0, Recent = 1, Held = 2 };

inline ButtonVisualState buttonState(uint32_t downMask, uint32_t recentMask, uint8_t pin) {
  const uint32_t bit = 1u << pin;
  if (downMask & bit) return ButtonVisualState::Held;
  if (recentMask & bit) return ButtonVisualState::Recent;
  return ButtonVisualState::Idle;
}

inline void drawMiniButton(DisplayFrame& f,
                           int x,
                           int y,
                           int w,
                           int h,
                           const char* label,
                           ButtonVisualState state) {
  const int labelW = opentoy_tiny_ui::textWidth3x5(label, 1);
  const int tx = x + (w - labelW) / 2;
  const int ty = y + (h - 5) / 2;
  if (state == ButtonVisualState::Held) {
    // Solid black filled pill/box with white label for active held state.
    fillRectFrame(f, x - 1, y - 1, w + 2, h + 2, true);
    fillRectFrame(f, x, y, w, h, false);
    drawTextRaw(f, tx, ty, label, true, 1);
  } else if (state == ButtonVisualState::Recent) {
    // Double-ring hollow highlight (outer black ring + white gap + inner box) for recent tap.
    drawHaloRect(f, x - 2, y - 2, w + 4, h + 4);
    fillRectFrame(f, x, y, w, h, true);
    drawHaloRect(f, x, y, w, h);
    drawTextRaw(f, tx, ty, label, false, 1);
  } else {
    fillRectFrame(f, x + 1, y + 1, w - 2, h - 2, true);
    drawHaloRect(f, x, y, w, h);
    drawTextRaw(f, tx, ty, label, false, 1);
  }
}

inline void drawDeveloperHud(DisplayFrame& out, const SketchSnapshot& snap) {
  // 1. Top metadata + live FPS / render duration.
  char row1Left[48];
  std::snprintf(row1Left, sizeof(row1Left), "%s V%s %s", appName, version, created);
  drawHaloText(out, 8, 6, row1Left, 2);

  const int batW = opentoy_tiny_ui::textWidth3x5(batteryText, 2);
  drawHaloText(out, kWidth - 8 - batW, 6, batteryText, 2);

  char row2Left[32];
  if (snap.mode == ToolMode::Bold) {
    std::snprintf(row2Left, sizeof(row2Left), "SZ:%d(%d) %s BOLD",
                  snap.effectiveBrushSize, snap.brushSize, brushShapeName(snap.brushShape));
  } else {
    std::snprintf(row2Left, sizeof(row2Left), "SZ:%d %s %s",
                  snap.effectiveBrushSize, brushShapeName(snap.brushShape), toolModeName(snap.mode));
  }
  drawHaloText(out, 8, 20, row2Left, 2);

  char row2Right[28];
  std::snprintf(row2Right, sizeof(row2Right), "%luFPS R:%luMS",
                static_cast<unsigned long>(snap.telemetry.fps),
                static_cast<unsigned long>(snap.telemetry.lastRenderMs));
  const int r2W = opentoy_tiny_ui::textWidth3x5(row2Right, 2);
  drawHaloText(out, kWidth - 8 - r2W, 20, row2Right, 2);

  constexpr int kHudPadX = 6;
  constexpr int kHudPadArenaX = kHudPadX + 4;   // 10..35 (26x26)
  constexpr int kHudPadArenaY = 249;
  constexpr int kHudPadArenaCx = kHudPadArenaX + 13;  // 23
  constexpr int kHudPadArenaCy = kHudPadArenaY + 13;  // 262
  constexpr int kHudTimingX = 154;
  constexpr int kHudStickX = 302;
  constexpr int kHudStickArenaCx = kHudStickX + 18;
  constexpr int kHudStickArenaCy = 264;
  constexpr int kHudStickTextX = kHudStickX + 40;

  // 2. Bottom-left: Miniature Adafruit Seesaw Gamepad (0x50) — Left Erase Stick + 6 buttons.
  drawHaloText(out, kHudPadX, 238, snap.padOnline ? "PAD:ON 0X50" : "PAD:OFF 0X50", 1);
  drawHaloText(out, kHudPadX + 113, 238, "Y:HUD", 1);
  drawHaloRect(out, kHudPadX, 246, 133, 46);

  // Gamepad left analog stick arena (canonical #5743: raw14=0 right, raw15=0 up).
  drawHaloRect(out, kHudPadArenaX, kHudPadArenaY, 26, 26);
  out.setWhite(kHudPadArenaCx, kHudPadArenaCy, false);
  out.setWhite(kHudPadArenaCx - 3, kHudPadArenaCy, false);
  out.setWhite(kHudPadArenaCx + 3, kHudPadArenaCy, false);
  out.setWhite(kHudPadArenaCx, kHudPadArenaCy - 3, false);
  out.setWhite(kHudPadArenaCx, kHudPadArenaCy + 3, false);

  const int padDx = -int(std::lround((float(snap.padRawX) - 512.0f) / 512.0f * 8.0f));
  const int padDy = int(std::lround((float(snap.padRawY) - 512.0f) / 512.0f * 8.0f));
  const int padDotX = std::max(kHudPadArenaX + 3, std::min(kHudPadArenaX + 22, kHudPadArenaCx + padDx));
  const int padDotY = std::max(kHudPadArenaY + 3, std::min(kHudPadArenaY + 22, kHudPadArenaCy + padDy));
  fillRectFrame(out, padDotX - 2, padDotY - 2, 5, 5, true);
  fillRectFrame(out, padDotX - 1, padDotY - 1, 3, 3, false);

  char rawLine[20];
  std::snprintf(rawLine, sizeof(rawLine), "X:%04u", unsigned(snap.padRawX));
  drawHaloText(out, kHudPadArenaX, 278, rawLine, 1);
  std::snprintf(rawLine, sizeof(rawLine), "Y:%04u", unsigned(snap.padRawY));
  drawHaloText(out, kHudPadArenaX, 285, rawLine, 1);

  if (snap.padStickMoving) {
    fillRectFrame(out, kHudPadX + 35, 249, 31, 9, true);
    fillRectFrame(out, kHudPadX + 36, 250, 29, 7, false);
    drawTextRaw(out, kHudPadX + 37, 251, "L:ERASE", true, 1);
  } else {
    drawHaloText(out, kHudPadX + 37, 251, "L:IDLE", 1);
  }

  // SELECT / START center buttons.
  drawMiniButton(out, kHudPadX + 36, 261, 20, 11, "SEL",
                 buttonState(snap.padDownMask, snap.padRecentMask, kPinSelect));
  drawMiniButton(out, kHudPadX + 59, 261, 20, 11, "STR",
                 buttonState(snap.padDownMask, snap.padRecentMask, kPinStart));

  // A / B / X / Y diamond (Adafruit #5743 SNES layout: X top, Y left, A right, B bottom).
  drawMiniButton(out, kHudPadX + 100, 249, 13, 12, "X",
                 buttonState(snap.padDownMask, snap.padRecentMask, kPinX));
  drawMiniButton(out, kHudPadX + 85, 263, 13, 12, "Y",
                 buttonState(snap.padDownMask, snap.padRecentMask, kPinY));
  drawMiniButton(out, kHudPadX + 115, 263, 13, 12, "A",
                 buttonState(snap.padDownMask, snap.padRecentMask, kPinA));
  drawMiniButton(out, kHudPadX + 100, 277, 13, 12, "B",
                 buttonState(snap.padDownMask, snap.padRecentMask, kPinB));

  // 3. Bottom-center: Honest timing & sample-to-transfer latency readout.
  drawHaloText(out, kHudTimingX, 238, "XFER LAT O/N/MAX", 1);
  char latBuf[24];
  if (snap.telemetry.hasLatency) {
    std::snprintf(latBuf, sizeof(latBuf), "%lu/%lu/%lu",
                  static_cast<unsigned long>(snap.telemetry.lastOldestLatencyMs),
                  static_cast<unsigned long>(snap.telemetry.lastLatestLatencyMs),
                  static_cast<unsigned long>(snap.telemetry.maxInputLatencyMs));
  } else {
    std::snprintf(latBuf, sizeof(latBuf), "--/--/--");
  }
  drawHaloText(out, kHudTimingX, 246, latBuf, 2);

  drawHaloText(out, kHudTimingX, 260, "XGAP / RND MAX", 1);
  char gapBuf[24];
  if (snap.telemetry.hasTransferGap) {
    std::snprintf(gapBuf, sizeof(gapBuf), "%lu / %lu",
                  static_cast<unsigned long>(snap.telemetry.transferMaxGapMs),
                  static_cast<unsigned long>(snap.telemetry.maxRenderMs));
  } else if (snap.telemetry.transfers > 0) {
    std::snprintf(gapBuf, sizeof(gapBuf), "-- / %lu",
                  static_cast<unsigned long>(snap.telemetry.maxRenderMs));
  } else {
    std::snprintf(gapBuf, sizeof(gapBuf), "-- / --");
  }
  drawHaloText(out, kHudTimingX, 268, gapBuf, 2);

  char subBuf[32];
  std::snprintf(subBuf, sizeof(subBuf), "CYC:%lu COAL:%lu",
                static_cast<unsigned long>(snap.telemetry.displayMaxGapMs),
                static_cast<unsigned long>(snap.telemetry.coalescedInputs));
  drawHaloText(out, kHudTimingX, 284, subBuf, 1);

  // 4. Bottom-right: Miniature SparkFun Qwiic Joystick (0x20) diagram & raw axes/click.
  drawHaloText(out, kHudStickX, 238, snap.stickOnline ? "STK:ON" : "STK:OFF", 1);
  drawHaloRect(out, kHudStickX, 246, 36, 36);
  // Subtle deadzone center mark inside arena.
  out.setWhite(kHudStickArenaCx, kHudStickArenaCy, false);
  out.setWhite(kHudStickArenaCx - 4, kHudStickArenaCy, false);
  out.setWhite(kHudStickArenaCx + 4, kHudStickArenaCy, false);
  out.setWhite(kHudStickArenaCx, kHudStickArenaCy - 4, false);
  out.setWhite(kHudStickArenaCx, kHudStickArenaCy + 4, false);

  // Match right stick mapping (vx=-decodeAxis(rawY), vy=+decodeAxis(rawX)); raw X/Y stay raw.
  const int dx = -int(std::lround((float(snap.stickRawY) - 512.0f) / 512.0f * 13.0f));
  const int dy = int(std::lround((float(snap.stickRawX) - 512.0f) / 512.0f * 13.0f));
  const int dotX = std::max(kHudStickX + 3, std::min(kHudStickX + 32, kHudStickArenaCx + dx));
  const int dotY = std::max(249, std::min(278, kHudStickArenaCy + dy));
  fillRectFrame(out, dotX - 2, dotY - 2, 5, 5, true);
  fillRectFrame(out, dotX - 1, dotY - 1, 3, 3, false);
  if (snap.stickButtonDown) {
    drawHaloRect(out, dotX - 4, dotY - 4, 9, 9);
  }

  std::snprintf(rawLine, sizeof(rawLine), "X:%04u", unsigned(snap.stickRawX));
  drawHaloText(out, kHudStickTextX, 247, rawLine, 1);
  std::snprintf(rawLine, sizeof(rawLine), "Y:%04u", unsigned(snap.stickRawY));
  drawHaloText(out, kHudStickTextX, 255, rawLine, 1);
  if (snap.stickButtonDown) {
    fillRectFrame(out, kHudStickTextX - 1, 263, 36, 8, true);
    fillRectFrame(out, kHudStickTextX, 264, 34, 7, false);
    drawTextRaw(out, kHudStickTextX + 1, 265, "CLK:BOLD", true, 1);
  } else {
    drawHaloText(out, kHudStickTextX, 264, "CLK:DRAW", 1);
  }
  std::snprintf(rawLine, sizeof(rawLine), "IGAP:%luMS",
                static_cast<unsigned long>(snap.telemetry.inputMaxGapMs));
  drawHaloText(out, kHudStickTextX, 274, rawLine, 1);
  drawHaloText(out, kHudStickX, 286, "JOY 0X20", 1);
}

inline void drawBrushCursor(DisplayFrame& frame,
                            int cx,
                            int cy,
                            int size,
                            BrushShape shape,
                            ToolMode mode) {
  const int w = clampBrushSize(size);
  const int x0 = cx - (w - 1) / 2;
  const int y0 = cy - (w - 1) / 2;

  auto inside = [&](int lx, int ly) -> bool {
    return brushLocalContains(lx, ly, w, shape);
  };

  for (int ly = 0; ly < w; ++ly) {
    for (int lx = 0; lx < w; ++lx) {
      if (!inside(lx, ly)) continue;
      const bool onBoundary = !inside(lx - 1, ly) || !inside(lx + 1, ly) ||
                              !inside(lx, ly - 1) || !inside(lx, ly + 1);
      if (!onBoundary) continue;
      if (mode == ToolMode::Erase && w >= 3 && (((lx + ly) & 1) != 0)) {
        continue;  // Dashed XOR outline in ERASE mode.
      }
      frame.xorPixel(x0 + lx, y0 + ly);
    }
  }

  if (mode == ToolMode::Erase) {
    if (w >= 5) {
      frame.xorPixel(cx - 1, cy - 1);
      frame.xorPixel(cx + 1, cy - 1);
      frame.xorPixel(cx - 1, cy + 1);
      frame.xorPixel(cx + 1, cy + 1);
    } else {
      frame.xorPixel(cx - 2, cy - 2);
      frame.xorPixel(cx + 2, cy - 2);
      frame.xorPixel(cx - 2, cy + 2);
      frame.xorPixel(cx + 2, cy + 2);
    }
  } else {
    if (w <= 4) {
      frame.xorPixel(cx - 3, cy);
      frame.xorPixel(cx - 2, cy);
      frame.xorPixel(cx + 2, cy);
      frame.xorPixel(cx + 3, cy);
      frame.xorPixel(cx, cy - 3);
      frame.xorPixel(cx, cy - 2);
      frame.xorPixel(cx, cy + 2);
      frame.xorPixel(cx, cy + 3);
    } else {
      frame.xorPixel(cx, cy);
    }
  }
}

}  // namespace detail

inline void renderDisplayFrame(const SketchSnapshot& snap, DisplayFrame& out) {
  // Copy persistent artwork canvas (inverted: mark=1 -> white=false/black ink).
  const uint8_t* src = snap.canvas.data();
  for (size_t i = 0; i < DisplayFrame::kTotalBytes; ++i) {
    out.bytes[i] = uint8_t(~src[i]);
  }

  if (snap.overlayVisible) {
    detail::drawDeveloperHud(out, snap);
  }

  // Draw brush cursor last (always visible, even when HUD/metadata are hidden).
  detail::drawBrushCursor(out,
                          snap.cursorX,
                          snap.cursorY,
                          snap.effectiveBrushSize,
                          snap.brushShape,
                          snap.mode);
}

inline void renderDisplayFrame(const SketchEngine& engine, DisplayFrame& out) {
  SketchSnapshot snap;
  snap.canvas = engine.canvas;
  snap.cursorX = engine.cursorX();
  snap.cursorY = engine.cursorY();
  snap.brushSize = engine.brushSize;
  snap.effectiveBrushSize = engine.effectiveBrushSize();
  snap.brushShape = engine.brushShape;
  snap.mode = engine.mode;
  snap.overlayVisible = engine.overlayVisible;
  snap.stickFrozen = engine.stickFrozen;
  renderDisplayFrame(snap, out);
}

// Pack 400x300 DisplayFrame into ST7305_U8g2 U8G2_R1 buffer (15,200 bytes, stride 304).
// Leaves padding columns 300..303 untouched.
inline void packToU8g2R1(const DisplayFrame& frame, uint8_t* u8g2Buf, size_t bufBytes) {
  if (!u8g2Buf || bufBytes < size_t(kSt7305BufferBytes)) return;
  for (int tileRow = 0; tileRow < kSt7305TileHeight; ++tileRow) {
    const int xBase = tileRow * 8;
    uint8_t* dstRow = u8g2Buf + size_t(tileRow) * size_t(kSt7305RowStride);
    for (int y = 0; y < kHeight; ++y) {
      const int col = (kHeight - 1) - y;  // U8G2_R1: xx = 299 - y
      const size_t srcOffset = size_t(y) * DisplayFrame::kBytesPerRow + size_t(xBase >> 3);
      dstRow[col] = frame.bytes[srcOffset];
    }
  }
}

}  // namespace sketch_toy
