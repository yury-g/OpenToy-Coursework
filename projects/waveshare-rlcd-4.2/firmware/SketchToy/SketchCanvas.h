// SPDX-License-Identifier: MIT
#pragma once

#include "Metadata.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace sketch_toy {

// Persistent 400x300 bit-packed landscape canvas (15,000 bytes).
// Stored separately from display framebuffer, brush cursor, and status overlays:
// bit 1 = ink mark, bit 0 = blank paper.
class SketchCanvas {
 public:
  static constexpr int kCanvasWidth = kWidth;
  static constexpr int kCanvasHeight = kHeight;
  static constexpr size_t kBytesPerRow = size_t(kCanvasWidth) / 8u;  // 50
  static constexpr size_t kTotalBytes = kBytesPerRow * size_t(kCanvasHeight);  // 15,000

  SketchCanvas() { clear(); }

  void clear() { std::memset(bits_, 0, sizeof(bits_)); }

  bool get(int x, int y) const {
    if (x < 0 || x >= kCanvasWidth || y < 0 || y >= kCanvasHeight) {
      return false;
    }
    const size_t idx = size_t(y) * kBytesPerRow + size_t(x >> 3);
    const uint8_t mask = uint8_t(1u << (x & 7));
    return (bits_[idx] & mask) != 0;
  }

  void set(int x, int y, bool mark) {
    if (x < 0 || x >= kCanvasWidth || y < 0 || y >= kCanvasHeight) {
      return;
    }
    const size_t idx = size_t(y) * kBytesPerRow + size_t(x >> 3);
    const uint8_t mask = uint8_t(1u << (x & 7));
    if (mark) {
      bits_[idx] |= mask;
    } else {
      bits_[idx] &= uint8_t(~mask);
    }
  }

  const uint8_t* data() const { return bits_; }

  size_t markedCount() const {
    size_t count = 0;
    for (uint8_t b : bits_) {
      uint8_t v = b;
      while (v) {
        v &= uint8_t(v - 1u);
        ++count;
      }
    }
    return count;
  }

  uint32_t fnv1aHash() const {
    uint32_t h = 2166136261u;
    for (uint8_t b : bits_) {
      h ^= b;
      h *= 16777619u;
    }
    return h;
  }

 private:
  uint8_t bits_[kTotalBytes]{};
};

}  // namespace sketch_toy
