// SPDX-License-Identifier: MIT
#pragma once
#include "Metadata.h"
#include "TinyFont3x5.h"
#include <algorithm>
#include <cstdint>

namespace xiao_qwiic {

// Page-layout monochrome buffer helpers (pages x width, bit 0 = top pixel of page).
// Matches feather_face::drawCompanion and Adafruit_SH1106G::getBuffer() for 128x64,
// and native 128x32 (4 pages = 512 bytes) for SSD1306 0.91" mouth displays.
inline void setMonoPixelSized(uint8_t* mono, int w, int h, int x, int y, bool on) {
  if (!mono || w <= 0 || h <= 0 || x < 0 || x >= w || y < 0 || y >= h) return;
  const uint8_t bit = uint8_t(1u << (y & 7));
  const size_t idx = size_t(y / 8) * size_t(w) + size_t(x);
  if (on) {
    mono[idx] |= bit;
  } else {
    mono[idx] &= uint8_t(~bit);
  }
}

inline void fillMonoRectSized(uint8_t* mono, int w, int h, int x, int y, int rw, int rh, bool on) {
  if (!mono || w <= 0 || h <= 0 || rw <= 0 || rh <= 0) return;
  const int x0 = std::max(0, x);
  const int y0 = std::max(0, y);
  const int x1 = std::min(w, x + rw);
  const int y1 = std::min(h, y + rh);
  for (int py = y0; py < y1; ++py) {
    for (int px = x0; px < x1; ++px) {
      setMonoPixelSized(mono, w, h, px, py, on);
    }
  }
}

inline void drawMonoRectSized(uint8_t* mono, int w, int h, int x, int y, int rw, int rh, bool on) {
  if (rw <= 0 || rh <= 0) return;
  fillMonoRectSized(mono, w, h, x, y, rw, 1, on);
  fillMonoRectSized(mono, w, h, x, y + rh - 1, rw, 1, on);
  fillMonoRectSized(mono, w, h, x, y, 1, rh, on);
  fillMonoRectSized(mono, w, h, x + rw - 1, y, 1, rh, on);
}

inline void drawMonoText3x5Sized(uint8_t* mono,
                                 int w,
                                 int h,
                                 int x,
                                 int y,
                                 const char* text,
                                 bool on = true,
                                 int scale = 1,
                                 int clipW = -1) {
  if (!mono || !text || w <= 0 || h <= 0 || scale < 1) return;
  const int maxX = (clipW >= 0) ? std::min(w, clipW) : w;
  int curX = x;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    const uint8_t* g = opentoy_tiny_ui::glyph3x5(text[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        for (int sy = 0; sy < scale; ++sy) {
          const int py = y + r * scale + sy;
          if (py < 0 || py >= h) continue;
          for (int sx = 0; sx < scale; ++sx) {
            const int px = curX + c * scale + sx;
            if (px >= 0 && px < maxX) {
              setMonoPixelSized(mono, w, h, px, py, on);
            }
          }
        }
      }
    }
    curX += 4 * scale;
  }
}

// Draws 3x5 text over an existing monochrome scene using a 1-pixel dark halo so
// status metadata stays legible over bright pixels without an opaque reserved bar.
inline void drawMonoText3x5HaloSized(uint8_t* mono,
                                     int w,
                                     int h,
                                     int x,
                                     int y,
                                     const char* text,
                                     int scale = 1,
                                     int clipW = -1) {
  if (!mono || !text || w <= 0 || h <= 0 || scale < 1) return;
  const int maxX = (clipW >= 0) ? std::min(w, clipW) : w;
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
          if (py < 0 || py >= h) continue;
          for (int px = x0 - 1; px <= x0 + scale; ++px) {
            if (px >= 0 && px < maxX) {
              setMonoPixelSized(mono, w, h, px, py, false);
            }
          }
        }
      }
    }
    curX += 4 * scale;
  }
  drawMonoText3x5Sized(mono, w, h, x, y, text, true, scale, maxX);
}

inline void setMonoPixel(uint8_t* mono, int x, int y, bool on) {
  setMonoPixelSized(mono, kWidth, kHeight, x, y, on);
}

inline void fillMonoRect(uint8_t* mono, int x, int y, int w, int h, bool on) {
  fillMonoRectSized(mono, kWidth, kHeight, x, y, w, h, on);
}

inline void drawMonoRect(uint8_t* mono, int x, int y, int w, int h, bool on) {
  drawMonoRectSized(mono, kWidth, kHeight, x, y, w, h, on);
}

inline void drawMonoText3x5(uint8_t* mono,
                            int x,
                            int y,
                            const char* text,
                            bool on = true,
                            int scale = 1,
                            int clipW = kWidth) {
  drawMonoText3x5Sized(mono, kWidth, kHeight, x, y, text, on, scale, clipW);
}

inline void drawMonoText3x5Halo(uint8_t* mono,
                                int x,
                                int y,
                                const char* text,
                                int scale = 1,
                                int clipW = kWidth) {
  drawMonoText3x5HaloSized(mono, kWidth, kHeight, x, y, text, scale, clipW);
}

}  // namespace xiao_qwiic
