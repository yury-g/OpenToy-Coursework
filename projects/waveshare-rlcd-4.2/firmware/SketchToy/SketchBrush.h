// SPDX-License-Identifier: MIT
#pragma once

#include "Metadata.h"
#include "SketchCanvas.h"
#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace sketch_toy {

enum class BrushShape : uint8_t {
  Round = 0,
  Square = 1,
  Diamond = 2,
};

inline const char* brushShapeName(BrushShape shape) {
  switch (shape) {
    case BrushShape::Round: return "ROUND";
    case BrushShape::Square: return "SQUARE";
    case BrushShape::Diamond: return "DIAMOND";
  }
  return "ROUND";
}

inline int clampBrushSize(int size) {
  return std::max(kMinBrushSize, std::min(kMaxBrushSize, size));
}

// Anchoring rule for brush width w in [1..31] centered around (cx, cy):
//   x0 = cx - (w - 1) / 2, x1 = x0 + w - 1
//   y0 = cy - (w - 1) / 2, y1 = y0 + w - 1
// For odd w, the box is strictly symmetric about (cx, cy); for even w,
// (cx, cy) sits at the upper-left center pixel ((w - 1)/2 from left/top).
// Using doubled coordinates rx = 2*(px - x0) - (w - 1) ensures exact pixel
// width w and height w for every shape across all odd and even sizes 1..31.
inline bool brushLocalContains(int localX, int localY, int size, BrushShape shape) {
  if (localX < 0 || localX >= size || localY < 0 || localY >= size) {
    return false;
  }
  if (shape == BrushShape::Square || size <= 2) {
    return true;
  }
  const int rx = 2 * localX - (size - 1);
  const int ry = 2 * localY - (size - 1);
  const int absX = rx < 0 ? -rx : rx;
  const int absY = ry < 0 ? -ry : ry;
  if (shape == BrushShape::Diamond) {
    return (absX + absY) <= size;
  }
  return (rx * rx + ry * ry) <= (size * size - 2);
}

inline bool brushContains(int dx, int dy, int size, BrushShape shape) {
  const int w = clampBrushSize(size);
  const int half = (w - 1) / 2;
  return brushLocalContains(dx + half, dy + half, w, shape);
}

inline void stampBrush(SketchCanvas& canvas,
                       int cx,
                       int cy,
                       int size,
                       BrushShape shape,
                       bool mark) {
  const int w = clampBrushSize(size);
  const int x0 = cx - (w - 1) / 2;
  const int y0 = cy - (w - 1) / 2;
  for (int ly = 0; ly < w; ++ly) {
    const int py = y0 + ly;
    if (py < 0 || py >= kHeight) continue;
    for (int lx = 0; lx < w; ++lx) {
      const int px = x0 + lx;
      if (px < 0 || px >= kWidth) continue;
      if (brushLocalContains(lx, ly, w, shape)) {
        canvas.set(px, py, mark);
      }
    }
  }
}

// Bresenham stroke interpolation ensures continuous marks without gaps at any speed.
inline void strokeBrush(SketchCanvas& canvas,
                        int x0,
                        int y0,
                        int x1,
                        int y1,
                        int size,
                        BrushShape shape,
                        bool mark) {
  int x = x0;
  int y = y0;
  const int dx = std::abs(x1 - x0);
  const int sx = (x0 < x1) ? 1 : -1;
  const int dy = -std::abs(y1 - y0);
  const int sy = (y0 < y1) ? 1 : -1;
  int err = dx + dy;

  for (;;) {
    stampBrush(canvas, x, y, size, shape, mark);
    if (x == x1 && y == y1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y += sy;
    }
  }
}

}  // namespace sketch_toy
