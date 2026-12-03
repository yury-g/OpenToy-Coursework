// SPDX-License-Identifier: MIT
#pragma once

#include "DitherMetadata.h"
#include <algorithm>
#include <cstdint>

namespace dither_gallery {

// Exact ordered matrices from OLED Dither Browser (V6 Dither Contact Sheet, Feb 2026).
constexpr uint8_t kBayer2[2][2] = {
    {0, 2},
    {3, 1},
};

constexpr uint8_t kBayer4[4][4] = {
    {0, 8, 2, 10},
    {12, 4, 14, 6},
    {3, 11, 1, 9},
    {15, 7, 13, 5},
};

constexpr uint8_t kBayer8[8][8] = {
    {0, 32, 8, 40, 2, 34, 10, 42},
    {48, 16, 56, 24, 50, 18, 58, 26},
    {12, 44, 4, 36, 14, 46, 6, 38},
    {60, 28, 52, 20, 62, 30, 54, 22},
    {3, 35, 11, 43, 1, 33, 9, 41},
    {51, 19, 59, 27, 49, 17, 57, 25},
    {15, 47, 7, 39, 13, 45, 5, 37},
    {63, 31, 55, 23, 61, 29, 53, 21},
};

// Preserves original matrix verbatim: value 4 appears twice ((0,2) and (5,7)), 44 omitted.
constexpr uint8_t kBlueNoise8[8][8] = {
    {59, 22, 4, 16, 45, 60, 26, 54},
    {10, 43, 62, 32, 2, 35, 7, 18},
    {29, 51, 13, 56, 49, 20, 46, 39},
    {1, 37, 25, 8, 23, 58, 30, 5},
    {41, 63, 48, 61, 42, 11, 52, 28},
    {21, 15, 34, 19, 6, 36, 14, 4},
    {55, 47, 3, 53, 38, 50, 0, 24},
    {31, 9, 27, 57, 12, 40, 33, 17},
};

// Exact radial sorted halftone 8x8 rank matrix (ties broken in row-major order).
constexpr uint8_t kHalftone8[8][8] = {
    {60, 52, 44, 32, 33, 45, 53, 61},
    {54, 34, 24, 16, 17, 25, 35, 55},
    {46, 26, 12, 4, 5, 13, 27, 47},
    {36, 18, 6, 0, 1, 7, 19, 37},
    {38, 20, 8, 2, 3, 9, 21, 39},
    {48, 28, 14, 10, 11, 15, 29, 49},
    {56, 40, 30, 22, 23, 31, 41, 57},
    {62, 58, 50, 42, 43, 51, 59, 63},
};

inline uint32_t xorshift32(uint32_t& state) {
  if (state == 0u) state = 0x6D2B79F5u;
  uint32_t x = state;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  state = x;
  return x;
}

inline double nextRand01(uint32_t& state) {
  // 24-bit uniform float in [0.0, 1.0)
  return double(xorshift32(state) >> 8) * (1.0 / 16777216.0);
}

namespace detail {

template <int Dim>
inline void orderedDitherImpl(const float* gray,
                              uint8_t* out01,
                              int width,
                              int height,
                              const uint8_t (&matrix)[Dim][Dim],
                              int mVal) {
  for (int y = 0; y < height; ++y) {
    const uint8_t* mRow = matrix[y % Dim];
    const int rowOff = y * width;
    for (int x = 0; x < width; ++x) {
      const double v = double(mRow[x % Dim]) / double(mVal);
      // Preserves original JS strict '>' endpoint comparison and IEEE-754 double division.
      out01[rowOff + x] = ((double(gray[rowOff + x]) / 255.0) > v) ? 1u : 0u;
    }
  }
}

// 3-row rolling buffer error diffusion: zero per-frame allocation, bit-exact with full-frame Float32Array.
inline void errDiffImpl(const float* gray,
                        uint8_t* out01,
                        int width,
                        int height,
                        bool atkinson,
                        float* scratch3Rows) {
  if (!gray || !out01 || !scratch3Rows || width <= 0 || height <= 0) return;

  float* rows[3] = {scratch3Rows, scratch3Rows + width, scratch3Rows + width * 2};
  for (int r = 0; r < 3 && r < height; ++r) {
    const float* src = gray + size_t(r) * size_t(width);
    for (int x = 0; x < width; ++x) {
      rows[r][x] = src[x];
    }
  }

  for (int y = 0; y < height; ++y) {
    float* r0 = rows[y % 3];
    float* r1 = rows[(y + 1) % 3];
    float* r2 = rows[(y + 2) % 3];
    const int rowOff = y * width;

    for (int x = 0; x < width; ++x) {
      const float oldpx = r0[x];
      const float newpx = (oldpx >= 128.0f) ? 255.0f : 0.0f;
      out01[rowOff + x] = (newpx != 0.0f) ? 1u : 0u;
      // Match JS Float32Array += double arithmetic: compute product+sum in double, round to float32 on store.
      const double err = double(oldpx) - double(newpx);

      if (!atkinson) {
        if (x + 1 < width) r0[x + 1] = float(double(r0[x + 1]) + err * 7.0 / 16.0);
        if (y + 1 < height) {
          if (x - 1 >= 0) r1[x - 1] = float(double(r1[x - 1]) + err * 3.0 / 16.0);
          r1[x] = float(double(r1[x]) + err * 5.0 / 16.0);
          if (x + 1 < width) r1[x + 1] = float(double(r1[x + 1]) + err * 1.0 / 16.0);
        }
      } else {
        const double e8 = err / 8.0;
        if (x + 1 < width) r0[x + 1] = float(double(r0[x + 1]) + e8);
        if (x + 2 < width) r0[x + 2] = float(double(r0[x + 2]) + e8);
        if (y + 1 < height) {
          if (x - 1 >= 0) r1[x - 1] = float(double(r1[x - 1]) + e8);
          r1[x] = float(double(r1[x]) + e8);
          if (x + 1 < width) r1[x + 1] = float(double(r1[x + 1]) + e8);
        }
        if (y + 2 < height) {
          r2[x] = float(double(r2[x]) + e8);
        }
      }
    }

    if (y + 3 < height) {
      const float* nextSrc = gray + size_t(y + 3) * size_t(width);
      for (int x = 0; x < width; ++x) {
        r0[x] = nextSrc[x];
      }
    }
  }
}

}  // namespace detail

// Applies native 1-px dither algorithm to grayscale buffer `gray` [0..255] -> binary `out01` (0 or 1).
// `errScratch3Rows` must hold at least `3 * width` floats for Floyd/Atkinson.
inline void applyAlgorithm(AlgorithmId algo,
                           const float* gray,
                           uint8_t* out01,
                           int width,
                           int height,
                           uint32_t& rngState,
                           float* errScratch3Rows) {
  if (!gray || !out01 || width <= 0 || height <= 0) return;
  const int total = width * height;
  switch (algo) {
    case AlgorithmId::Bayer2:
      detail::orderedDitherImpl(gray, out01, width, height, kBayer2, 3);
      break;
    case AlgorithmId::Bayer4:
      detail::orderedDitherImpl(gray, out01, width, height, kBayer4, 15);
      break;
    case AlgorithmId::Bayer8:
      detail::orderedDitherImpl(gray, out01, width, height, kBayer8, 63);
      break;
    case AlgorithmId::Floyd:
      detail::errDiffImpl(gray, out01, width, height, false, errScratch3Rows);
      break;
    case AlgorithmId::Atkinson:
      detail::errDiffImpl(gray, out01, width, height, true, errScratch3Rows);
      break;
    case AlgorithmId::Stochastic:
      for (int i = 0; i < total; ++i) {
        out01[i] = ((double(gray[i]) / 255.0) > nextRand01(rngState)) ? 1u : 0u;
      }
      break;
    case AlgorithmId::BlueNoise:
      detail::orderedDitherImpl(gray, out01, width, height, kBlueNoise8, 63);
      break;
    case AlgorithmId::Halftone:
      detail::orderedDitherImpl(gray, out01, width, height, kHalftone8, 63);
      break;
    case AlgorithmId::Threshold:
    default:
      for (int i = 0; i < total; ++i) {
        out01[i] = (gray[i] >= 128.0f) ? 1u : 0u;
      }
      break;
  }
}

}  // namespace dither_gallery
