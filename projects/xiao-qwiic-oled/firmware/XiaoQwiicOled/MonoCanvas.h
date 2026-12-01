// SPDX-License-Identifier: MIT
#pragma once
#include "Metadata.h"
#include "TinyFont3x5.h"
#include <algorithm>
#include <cstdint>

namespace xiao_qwiic {

// SH1106 128x64 page-layout buffer: 8 pages x 128 columns, bit 0 = top pixel of page.
// Matches feather_face::drawCompanion and Adafruit_SH1106G::getBuffer() directly.
inline void setMonoPixel(uint8_t* mono, int x, int y, bool on) {
  if (!mono || x < 0 || x >= kWidth || y < 0 || y >= kHeight) return;
  const uint8_t bit = uint8_t(1u << (y & 7));
  const size_t idx = size_t(y / 8) * kWidth + size_t(x);
  if (on) {
    mono[idx] |= bit;
  } else {
    mono[idx] &= uint8_t(~bit);
  }
}

inline void fillMonoRect(uint8_t* mono, int x, int y, int w, int h, bool on) {
  if (!mono || w <= 0 || h <= 0) return;
  const int x0 = std::max(0, x);
  const int y0 = std::max(0, y);
  const int x1 = std::min(kWidth, x + w);
  const int y1 = std::min(kHeight, y + h);
  for (int py = y0; py < y1; ++py) {
    for (int px = x0; px < x1; ++px) {
      setMonoPixel(mono, px, py, on);
    }
  }
}

inline void drawMonoRect(uint8_t* mono, int x, int y, int w, int h, bool on) {
  if (w <= 0 || h <= 0) return;
  fillMonoRect(mono, x, y, w, 1, on);
  fillMonoRect(mono, x, y + h - 1, w, 1, on);
  fillMonoRect(mono, x, y, 1, h, on);
  fillMonoRect(mono, x + w - 1, y, 1, h, on);
}

inline void drawMonoText3x5(uint8_t* mono,
                            int x,
                            int y,
                            const char* text,
                            bool on = true,
                            int scale = 1,
                            int clipW = kWidth) {
  if (!mono || !text || scale < 1) return;
  const int maxX = std::min(kWidth, clipW);
  int curX = x;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    const uint8_t* g = opentoy_tiny_ui::glyph3x5(text[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        for (int sy = 0; sy < scale; ++sy) {
          const int py = y + r * scale + sy;
          if (py < 0 || py >= kHeight) continue;
          for (int sx = 0; sx < scale; ++sx) {
            const int px = curX + c * scale + sx;
            if (px >= 0 && px < maxX) {
              setMonoPixel(mono, px, py, on);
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
inline void drawMonoText3x5Halo(uint8_t* mono,
                                int x,
                                int y,
                                const char* text,
                                int scale = 1,
                                int clipW = kWidth) {
  if (!mono || !text || scale < 1) return;
  const int maxX = std::min(kWidth, clipW);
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
          if (py < 0 || py >= kHeight) continue;
          for (int px = x0 - 1; px <= x0 + scale; ++px) {
            if (px >= 0 && px < maxX) {
              setMonoPixel(mono, px, py, false);
            }
          }
        }
      }
    }
    curX += 4 * scale;
  }
  drawMonoText3x5(mono, x, y, text, true, scale, clipW);
}

}  // namespace xiao_qwiic
