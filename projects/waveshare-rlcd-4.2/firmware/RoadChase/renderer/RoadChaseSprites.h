// SPDX-License-Identifier: MIT
// Original 1-bit chunky top-down vehicle, hazard, and roadside silhouettes for RoadChase.
// No proprietary sprites, flicker grayscale, or 1-pixel checkerboard textures.
#pragma once

#include "../Metadata.h"
#include "../core/RoadChaseTypes.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace road_chase {

// 400x300 1-bit framebuffer: bit 1 = white/light reflective surface, bit 0 = dark ink.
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

  uint32_t fnv1aHash() const {
    uint32_t h = 2166136261u;
    for (uint8_t b : bytes) {
      h ^= b;
      h *= 16777619u;
    }
    return h;
  }
};

namespace sprites {

inline void fillRect(DisplayFrame& f, int x, int y, int w, int h, bool white) {
  const int x0 = std::max(0, x);
  const int y0 = std::max(0, y);
  const int x1 = std::min(kWidth, x + w);
  const int y1 = std::min(kHeight, y + h);
  for (int py = y0; py < y1; ++py) {
    for (int px = x0; px < x1; ++px) {
      f.setWhite(px, py, white);
    }
  }
}

inline void drawRectOutline(DisplayFrame& f, int x, int y, int w, int h, bool white, int thick = 1) {
  for (int t = 0; t < thick; ++t) {
    fillRect(f, x + t, y + t, w - 2 * t, 1, white);
    fillRect(f, x + t, y + h - 1 - t, w - 2 * t, 1, white);
    fillRect(f, x + t, y + t, 1, h - 2 * t, white);
    fillRect(f, x + w - 1 - t, y + t, 1, h - 2 * t, white);
  }
}

inline void fillDisc(DisplayFrame& f, int cx, int cy, int r, bool white) {
  const int r2 = r * r;
  for (int dy = -r; dy <= r; ++dy) {
    const int py = cy + dy;
    if (py < 0 || py >= kHeight) continue;
    for (int dx = -r; dx <= r; ++dx) {
      if (dx * dx + dy * dy <= r2) {
        f.setWhite(cx + dx, py, white);
      }
    }
  }
}

// Player Interceptor (22x29 px centered horizontally at cx, top at yTop):
// Sleek white-bodied spy sports car with 2px black outline, twin racing stripes,
// dark wrap-around windshield, flared tires, and twin front gun barrels.
inline void drawPlayerCar(DisplayFrame& f, int cx, int yTop) {
  const int x = cx - 11;
  // White separation halo
  fillRect(f, x - 1, yTop - 3, 24, 33, true);
  // Twin front cannon barrels
  fillRect(f, cx - 6, yTop - 3, 2, 5, false);
  fillRect(f, cx + 4, yTop - 3, 2, 5, false);
  // Four chunky tires
  fillRect(f, x - 1, yTop + 4, 3, 7, false);
  fillRect(f, x + 20, yTop + 4, 3, 7, false);
  fillRect(f, x - 1, yTop + 19, 3, 7, false);
  fillRect(f, x + 20, yTop + 19, 3, 7, false);
  // Tapered front nose & main white chassis with 2px black frame
  fillRect(f, x + 2, yTop, 18, 4, false);
  fillRect(f, x + 1, yTop + 3, 20, 26, false);
  fillRect(f, x + 4, yTop + 2, 14, 3, true);
  fillRect(f, x + 3, yTop + 5, 16, 22, true);
  // Twin racing stripes on hood
  fillRect(f, cx - 3, yTop + 2, 2, 7, false);
  fillRect(f, cx + 1, yTop + 2, 2, 7, false);
  // Wrap-around dark windshield & rear louvers
  fillRect(f, x + 4, yTop + 10, 14, 5, false);
  fillRect(f, x + 5, yTop + 21, 12, 3, false);
}

// Civilian Car (20x27 px — peaceful WHITE body with clean 2px black outline, unarmed).
inline void drawCivilianCar(DisplayFrame& f, int cx, int yTop, uint8_t style) {
  const int x = cx - 10;
  fillRect(f, x - 1, yTop - 1, 22, 29, true);
  // Tires
  fillRect(f, x - 1, yTop + 4, 2, 6, false);
  fillRect(f, x + 19, yTop + 4, 2, 6, false);
  fillRect(f, x - 1, yTop + 18, 2, 6, false);
  fillRect(f, x + 19, yTop + 18, 2, 6, false);
  // Rounded white chassis
  fillRect(f, x + 2, yTop, 16, 27, false);
  fillRect(f, x + 1, yTop + 2, 18, 23, false);
  fillRect(f, x + 3, yTop + 2, 14, 23, true);
  // Windshield & rear window
  fillRect(f, x + 4, yTop + 7, 12, 4, false);
  fillRect(f, x + 4, yTop + 19, 12, 3, false);
  if (style & 1u) {
    // Roof rack bars on station-wagon civilian variant
    fillRect(f, x + 5, yTop + 13, 10, 1, false);
    fillRect(f, x + 5, yTop + 16, 10, 1, false);
  }
}

// Enemy Rammer (24x29 px — SOLID BLACK armored wedge with spiked front ram bar & white 'V').
inline void drawEnemyRammer(DisplayFrame& f, int cx, int yTop) {
  const int x = cx - 12;
  fillRect(f, x - 1, yTop - 2, 26, 32, true);
  // Spiked front ramming bumper (3 aggressive teeth)
  fillRect(f, x + 2, yTop - 2, 3, 4, false);
  fillRect(f, cx - 1, yTop - 2, 3, 4, false);
  fillRect(f, x + 19, yTop - 2, 3, 4, false);
  // Wide heavy black body + tires
  fillRect(f, x, yTop + 4, 24, 7, false);
  fillRect(f, x, yTop + 19, 24, 7, false);
  fillRect(f, x + 2, yTop + 1, 20, 28, false);
  // White armored slit visor
  fillRect(f, x + 5, yTop + 8, 14, 3, true);
  // Bold white 'V' rammer chevron on roof/hood
  for (int i = 0; i < 5; ++i) {
    fillRect(f, cx - 5 + i, yTop + 15 + i, 2, 2, true);
    fillRect(f, cx + 3 - i, yTop + 15 + i, 2, 2, true);
  }
}

// Enemy Gunner (24x30 px — SOLID BLACK heavy chassis with rear cannons & white 'X' emblem).
inline void drawEnemyGunner(DisplayFrame& f, int cx, int yTop) {
  const int x = cx - 12;
  fillRect(f, x - 1, yTop - 1, 26, 34, true);
  // Side wheel sponsons + solid black hull
  fillRect(f, x, yTop + 3, 24, 8, false);
  fillRect(f, x, yTop + 18, 24, 8, false);
  fillRect(f, x + 2, yTop, 20, 29, false);
  // Rear-facing twin gun barrels (shoots downward at player!)
  fillRect(f, cx - 5, yTop + 28, 3, 4, false);
  fillRect(f, cx + 2, yTop + 28, 3, 4, false);
  // White slit windshield
  fillRect(f, x + 5, yTop + 5, 14, 3, true);
  // Bold white 'X' turret emblem on roof
  for (int i = -4; i <= 4; ++i) {
    fillRect(f, cx + i, yTop + 16 + i, 2, 2, true);
    fillRect(f, cx + i, yTop + 16 - i, 2, 2, true);
  }
}

// Allied "W" Weapon / Supply Van (30x46 px — large cargo rig with bold 'W' roof emblem).
inline void drawWeaponVan(DisplayFrame& f, int cx, int yTop) {
  const int x = cx - 15;
  fillRect(f, x - 1, yTop - 1, 32, 48, true);
  // Cab & trailer black frame
  fillRect(f, x + 3, yTop, 24, 11, false);
  fillRect(f, x + 5, yTop + 2, 20, 7, true);
  fillRect(f, x + 6, yTop + 4, 18, 3, false);  // Cab windshield
  // Cargo trailer
  fillRect(f, x + 1, yTop + 11, 28, 35, false);
  fillRect(f, x + 3, yTop + 13, 24, 31, true);
  drawRectOutline(f, x + 5, yTop + 15, 20, 23, false, 1);
  // Chunky symmetric 'W' emblem centered in trailer box
  fillRect(f, cx - 6, yTop + 20, 2, 11, false);
  fillRect(f, cx + 4, yTop + 20, 2, 11, false);
  fillRect(f, cx - 1, yTop + 24, 2, 7, false);
  fillRect(f, cx - 6, yTop + 29, 12, 2, false);
  // Rear docking ramp chevrons
  fillRect(f, x + 6, yTop + 41, 4, 2, false);
  fillRect(f, cx - 2, yTop + 41, 4, 2, false);
  fillRect(f, x + 20, yTop + 41, 4, 2, false);
}

// Billowy 1-bit Smoke Screen cloud (3 overlapping outlined white puffs).
inline void drawSmokeCloud(DisplayFrame& f, int cx, int cy, float timer) {
  const int grow = std::max(0, std::min(6, int((3.2f - timer) * 2.5f)));
  const int rMain = 10 + grow;
  const int rSide = 8 + grow / 2;
  // Outer dark comic outline discs
  fillDisc(f, cx - 8, cy + 3, rSide + 2, false);
  fillDisc(f, cx + 8, cy + 2, rSide + 2, false);
  fillDisc(f, cx, cy - 3, rMain + 2, false);
  // Crisp white billowy interiors
  fillDisc(f, cx - 8, cy + 3, rSide, true);
  fillDisc(f, cx + 8, cy + 2, rSide, true);
  fillDisc(f, cx, cy - 3, rMain, true);
  // Small dark swirl accents inside puff
  fillRect(f, cx - 3, cy - 5, 5, 2, false);
  fillRect(f, cx + 4, cy + 2, 4, 2, false);
}

// Solid black Oil Slick puddle with white shine arc.
inline void drawOilSlick(DisplayFrame& f, int cx, int cy) {
  fillDisc(f, cx - 6, cy + 1, 7, false);
  fillDisc(f, cx + 6, cy + 2, 7, false);
  fillDisc(f, cx, cy - 1, 9, false);
  fillRect(f, cx - 5, cy - 4, 6, 2, true);
}

inline void drawPlayerBullet(DisplayFrame& f, int cx, int cy, bool missile) {
  if (missile) {
    fillRect(f, cx - 3, cy - 6, 7, 13, true);
    fillRect(f, cx - 2, cy - 5, 5, 10, false);
    fillRect(f, cx - 3, cy + 2, 7, 3, false);
    fillRect(f, cx - 1, cy - 3, 3, 4, true);
  } else {
    // Twin parallel cannon bolts
    fillRect(f, cx - 6, cy - 4, 4, 9, true);
    fillRect(f, cx + 2, cy - 4, 4, 9, true);
    fillRect(f, cx - 5, cy - 3, 2, 7, false);
    fillRect(f, cx + 3, cy - 3, 2, 7, false);
  }
}

inline void drawEnemyBullet(DisplayFrame& f, int cx, int cy) {
  fillDisc(f, cx, cy, 5, true);
  fillDisc(f, cx, cy, 3, false);
  f.setWhite(cx, cy, true);
}

inline void drawExplosion(DisplayFrame& f, int cx, int cy, float timer) {
  const float progress = 1.0f - std::max(0.0f, std::min(1.0f, timer / 0.55f));
  const int r = 5 + int(progress * 13.0f);
  fillDisc(f, cx, cy, r + 1, true);
  fillDisc(f, cx, cy, r, false);
  fillDisc(f, cx, cy, std::max(2, (r * 3) / 5), true);
  // Chunky shrapnel spokes
  fillRect(f, cx - r - 2, cy - 1, 4, 3, false);
  fillRect(f, cx + r - 1, cy - 1, 4, 3, false);
  fillRect(f, cx - 1, cy - r - 2, 3, 4, false);
  fillRect(f, cx - 1, cy + r - 1, 3, 4, false);
}

// Chunky 1-bit roadside landmarks per AGENT RUN highway scene.
inline void drawRoadsideDeco(DisplayFrame& f, int cx, int cy, Deco deco) {
  switch (deco) {
    case D_TREES:
      fillDisc(f, cx, cy, 8, false);
      fillDisc(f, cx, cy, 6, true);
      fillDisc(f, cx - 2, cy - 1, 3, false);
      break;
    case D_SNOW:
      // Layered evergreen pine
      for (int row = 0; row < 12; ++row) {
        const int half = 1 + (row % 6);
        fillRect(f, cx - half, cy - 6 + row, half * 2 + 1, 1, false);
      }
      fillRect(f, cx - 1, cy + 6, 3, 3, false);
      break;
    case D_DESERT:
      // Saguaro cactus
      fillRect(f, cx - 1, cy - 7, 3, 14, false);
      fillRect(f, cx - 5, cy - 4, 2, 5, false);
      fillRect(f, cx - 5, cy, 4, 2, false);
      fillRect(f, cx + 3, cy - 5, 2, 5, false);
      fillRect(f, cx + 1, cy - 1, 4, 2, false);
      break;
    case D_LAKE:
      // Lakeside reed clump & wooden pier bollard on left shore
      fillRect(f, cx - 7, cy - 3, 14, 6, false);
      fillRect(f, cx - 5, cy - 1, 10, 2, true);
      fillRect(f, cx - 2, cy - 7, 2, 14, false);
      fillRect(f, cx + 3, cy - 6, 2, 12, false);
      break;
    case D_BRIDGE:
      // Heavy bridge abutment / river pier protruding from deck
      fillRect(f, cx - 7, cy - 5, 14, 10, false);
      fillRect(f, cx - 4, cy - 2, 8, 4, true);
      break;
    case D_CITY:
      // Rooftop block with skylight windows
      fillRect(f, cx - 9, cy - 8, 18, 16, false);
      fillRect(f, cx - 6, cy - 5, 4, 4, true);
      fillRect(f, cx + 2, cy - 5, 4, 4, true);
      fillRect(f, cx - 6, cy + 1, 4, 4, true);
      fillRect(f, cx + 2, cy + 1, 4, 4, true);
      break;
  }
}

}  // namespace sprites
}  // namespace road_chase
