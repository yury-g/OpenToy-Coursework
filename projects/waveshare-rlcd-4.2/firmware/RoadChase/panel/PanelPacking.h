// SPDX-License-Identifier: MIT
#pragma once

#include "../Metadata.h"
#include "../renderer/RoadChaseSprites.h"
#include <cstddef>
#include <cstdint>

namespace road_chase {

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

}  // namespace road_chase
