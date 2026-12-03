// SPDX-License-Identifier: MIT
#pragma once

#include "DitherMetadata.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dither_gallery {

using YieldFn = void (*)(void*);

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

inline float nextRand01f(uint32_t& state) {
  return float(xorshift32(state) >> 8) * (1.0f / 16777216.0f);
}

// 1024-entry periodic sine lookup table (4.1 KB static, max linear-interp error < 5e-6).
inline const float* sinLut1024() {
  struct Holder {
    float table[1025]{};
    Holder() {
      constexpr double kTwoPi = 6.28318530717958647692;
      for (int i = 0; i <= 1024; ++i) {
        table[i] = float(std::sin((double(i) * kTwoPi) / 1024.0));
      }
      table[1024] = table[0];
    }
  };
  static const Holder holder;
  return holder.table;
}

#if defined(__GNUC__) || defined(__clang__)
#define DITHER_FORCEINLINE inline __attribute__((always_inline))
#else
#define DITHER_FORCEINLINE inline
#endif

// Guard-free lookup helper for per-pixel loops (caller resolves sinLut1024() once).
DITHER_FORCEINLINE float fastSinCycWithLut(const float* lut, float cyc) {
  if (!std::isfinite(cyc)) return 0.0f;
  float frac = 0.0f;
  if (cyc >= -10000000.0f && cyc <= 10000000.0f) {
    const int32_t q = int32_t(cyc);
    frac = cyc - ((cyc < float(q)) ? float(q - 1) : float(q));
  } else {
    frac = cyc - std::floor(cyc);
  }
  const float pos = frac * 1024.0f;
  const int idx = int(pos) & 1023;
  const float f = pos - float(idx);
  return lut[idx] + f * (lut[idx + 1] - lut[idx]);
}

DITHER_FORCEINLINE float fastSinRadWithLut(const float* lut, float rad) {
  constexpr float kInvTwoPi = 0.15915494309189535f;
  return fastSinCycWithLut(lut, rad * kInvTwoPi);
}

// Zero-branch 10.22 fixed-point lookup against interleaved [sin, delta/2^22] pairs.
DITHER_FORCEINLINE float fastSinFp10_22(const float* lutStep, uint32_t phase10_22) {
  const float* pair = lutStep + ((phase10_22 >> 21) & 0x7FEu);
  return std::fmaf(float(int32_t(phase10_22 & 0x3FFFFFu)), pair[1], pair[0]);
}

inline float fastSinCyc(float cyc) {
  return fastSinCycWithLut(sinLut1024(), cyc);
}

inline float fastSinRad(float rad) {
  constexpr float kInvTwoPi = 0.15915494309189535f;
  return fastSinCyc(rad * kInvTwoPi);
}

inline float fastCosRad(float rad) {
  constexpr float kInvTwoPi = 0.15915494309189535f;
  return fastSinCyc(rad * kInvTwoPi + 0.25f);
}

// Octant-reduced rational/minimax atan2f for native Spiral geometry cache rebuilds (max error < 3e-5 rad).
inline float fastAtan2f(float y, float x) {
  const float ax = std::fabs(x);
  const float ay = std::fabs(y);
  const float mx = (ax > ay) ? ax : ay;
  if (mx <= 0.0f) return 0.0f;
  const float mn = (ax > ay) ? ay : ax;
  const float a = mn / mx;
  const float s = a * a;
  float r = ((((-0.01172120f * s + 0.05265332f) * s - 0.11643287f) * s + 0.19354346f) * s -
             0.33262347f) *
                s * a +
            a;
  if (ay > ax) r = 1.5707963268f - r;
  if (x < 0.0f) r = 3.1415926536f - r;
  if (y < 0.0f) r = -r;
  return r;
}

namespace detail {

template <int Dim>
inline void orderedDitherImplExact(const float* gray,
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

// Fast native ordered dither: precomputes exact float cutoffs via std::nextafter so
// `g > thr[r][c]` matches `(double(g)/255.0) > (double(m)/double(mVal))` bit-for-bit
// for all finite float32 values with zero divisions and strict '>' at g=255 -> 0.
template <int Dim>
inline void orderedDitherImplFast(const float* gray,
                                  uint8_t* out01,
                                  int width,
                                  int height,
                                  const uint8_t (&matrix)[Dim][Dim],
                                  int mVal,
                                  YieldFn yieldFn,
                                  void* yieldCtx) {
  float thr[Dim][Dim];
  const double vScale = 1.0 / double(mVal);
  const double scale255 = 255.0 / double(mVal);
  for (int r = 0; r < Dim; ++r) {
    for (int c = 0; c < Dim; ++c) {
      const double v = double(matrix[r][c]) * vScale;
      float t = float(double(matrix[r][c]) * scale255);
      // Adjust within +/- 2 ULPs so (double(t)/255.0) <= v < (double(next(t))/255.0).
      while ((double(t) / 255.0) > v) {
        t = std::nextafter(t, -1e30f);
      }
      while (true) {
        const float nextT = std::nextafter(t, 1e30f);
        if ((double(nextT) / 255.0) > v) break;
        t = nextT;
      }
      thr[r][c] = t;
    }
  }
  constexpr int kMask = Dim - 1;
  for (int y = 0; y < height; ++y) {
    const float* tRow = thr[y & kMask];
    const int rowOff = y * width;
    const float* gRow = gray + rowOff;
    uint8_t* oRow = out01 + rowOff;
    int x = 0;
    if (Dim == 4) {
      const float t0 = tRow[0], t1 = tRow[1], t2 = tRow[2], t3 = tRow[3];
      for (; x + 4 <= width; x += 4) {
        oRow[x + 0] = (gRow[x + 0] > t0) ? 1u : 0u;
        oRow[x + 1] = (gRow[x + 1] > t1) ? 1u : 0u;
        oRow[x + 2] = (gRow[x + 2] > t2) ? 1u : 0u;
        oRow[x + 3] = (gRow[x + 3] > t3) ? 1u : 0u;
      }
    } else if (Dim == 8) {
      const float t0 = tRow[0], t1 = tRow[1], t2 = tRow[2], t3 = tRow[3];
      const float t4 = tRow[4], t5 = tRow[5], t6 = tRow[6], t7 = tRow[7];
      for (; x + 8 <= width; x += 8) {
        oRow[x + 0] = (gRow[x + 0] > t0) ? 1u : 0u;
        oRow[x + 1] = (gRow[x + 1] > t1) ? 1u : 0u;
        oRow[x + 2] = (gRow[x + 2] > t2) ? 1u : 0u;
        oRow[x + 3] = (gRow[x + 3] > t3) ? 1u : 0u;
        oRow[x + 4] = (gRow[x + 4] > t4) ? 1u : 0u;
        oRow[x + 5] = (gRow[x + 5] > t5) ? 1u : 0u;
        oRow[x + 6] = (gRow[x + 6] > t6) ? 1u : 0u;
        oRow[x + 7] = (gRow[x + 7] > t7) ? 1u : 0u;
      }
    } else if (Dim == 2) {
      const float t0 = tRow[0], t1 = tRow[1];
      for (; x + 2 <= width; x += 2) {
        oRow[x + 0] = (gRow[x + 0] > t0) ? 1u : 0u;
        oRow[x + 1] = (gRow[x + 1] > t1) ? 1u : 0u;
      }
    }
    for (; x < width; ++x) {
      oRow[x] = (gRow[x] > tRow[x & kMask]) ? 1u : 0u;
    }
    if (yieldFn && ((y & 63) == 63)) {
      yieldFn(yieldCtx);
    }
  }
}

// 3-row rolling buffer error diffusion (exact double intermediates for 128x64 JS parity).
inline void errDiffImplExact(const float* gray,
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

// Fast native error diffusion using hardware float32 FPU (exact dyadic weights).
// Floyd-Steinberg keeps a single in-place SRAM row buffer plus rolling registers, preserving
// bit-identical FMA evaluation order while eliminating per-pixel r0/r1 SRAM reloads & next-row copies.
inline void errDiffImplFast(const float* gray,
                            uint8_t* out01,
                            int width,
                            int height,
                            bool atkinson,
                            float* scratch3Rows,
                            YieldFn yieldFn,
                            void* yieldCtx) {
  if (!gray || !out01 || !scratch3Rows || width <= 0 || height <= 0) return;

  if (!atkinson && width >= 2) {
    float* buf = scratch3Rows;
    for (int x = 0; x < width; ++x) {
      buf[x] = gray[x];
    }
    for (int y = 0; y < height - 1; ++y) {
      const float* src1 = gray + size_t(y + 1) * size_t(width);
      uint8_t* outRow = out01 + size_t(y) * size_t(width);

      float curR0 = buf[0];
      const bool white0 = (curR0 >= 128.0f);
      outRow[0] = white0 ? 1u : 0u;
      const float err0 = curR0 - (white0 ? 255.0f : 0.0f);
      curR0 = std::fmaf(err0, 0.4375f, buf[1]);
      float r1Prev = std::fmaf(err0, 0.3125f, src1[0]);
      float r1Curr = std::fmaf(err0, 0.0625f, src1[1]);

      for (int x = 1; x < width - 1; ++x) {
        const bool white = (curR0 >= 128.0f);
        outRow[x] = white ? 1u : 0u;
        const float err = curR0 - (white ? 255.0f : 0.0f);
        const float nextR0 = std::fmaf(err, 0.4375f, buf[x + 1]);
        buf[x - 1] = std::fmaf(err, 0.1875f, r1Prev);
        r1Prev = std::fmaf(err, 0.3125f, r1Curr);
        r1Curr = std::fmaf(err, 0.0625f, src1[x + 1]);
        curR0 = nextR0;
      }

      const int lastX = width - 1;
      const bool whiteLast = (curR0 >= 128.0f);
      outRow[lastX] = whiteLast ? 1u : 0u;
      const float errLast = curR0 - (whiteLast ? 255.0f : 0.0f);
      buf[lastX - 1] = std::fmaf(errLast, 0.1875f, r1Prev);
      buf[lastX] = std::fmaf(errLast, 0.3125f, r1Curr);

      if (yieldFn && ((y & 63) == 63)) {
        yieldFn(yieldCtx);
      }
    }
    // Bottom row: no lower-row diffusion, carry horizontally in register.
    uint8_t* outRow = out01 + size_t(height - 1) * size_t(width);
    float curR0 = buf[0];
    for (int x = 0; x < width; ++x) {
      const bool white = (curR0 >= 128.0f);
      outRow[x] = white ? 1u : 0u;
      if (x + 1 < width) {
        curR0 = std::fmaf(curR0 - (white ? 255.0f : 0.0f), 0.4375f, buf[x + 1]);
      }
    }
    return;
  }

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
    uint8_t* outRow = out01 + size_t(y) * size_t(width);
    const bool hasNext1 = (y + 1 < height);
    const bool hasNext2 = (y + 2 < height);

    if (!atkinson) {
      if (hasNext1 && width >= 2) {
        // x = 0
        {
          const float oldpx = r0[0];
          const bool white = (oldpx >= 128.0f);
          outRow[0] = white ? 1u : 0u;
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r0[1] = std::fmaf(err, 0.4375f, r0[1]);
          r1[0] = std::fmaf(err, 0.3125f, r1[0]);
          r1[1] = std::fmaf(err, 0.0625f, r1[1]);
        }
        // interior x = 1 .. width - 2 (branch-free)
        for (int x = 1; x < width - 1; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          outRow[x] = white ? 1u : 0u;
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r0[x + 1] = std::fmaf(err, 0.4375f, r0[x + 1]);
          r1[x - 1] = std::fmaf(err, 0.1875f, r1[x - 1]);
          r1[x] = std::fmaf(err, 0.3125f, r1[x]);
          r1[x + 1] = std::fmaf(err, 0.0625f, r1[x + 1]);
        }
        // x = width - 1
        {
          const int x = width - 1;
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          outRow[x] = white ? 1u : 0u;
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r1[x - 1] = std::fmaf(err, 0.1875f, r1[x - 1]);
          r1[x] = std::fmaf(err, 0.3125f, r1[x]);
        }
      } else {
        for (int x = 0; x < width; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          outRow[x] = white ? 1u : 0u;
          const float err = oldpx - (white ? 255.0f : 0.0f);
          // Hardware FMA (madd.s on ESP32-S3) gives single-round multiply-add precision.
          if (x + 1 < width) r0[x + 1] = std::fmaf(err, 0.4375f, r0[x + 1]);
          if (hasNext1) {
            if (x > 0) r1[x - 1] = std::fmaf(err, 0.1875f, r1[x - 1]);
            r1[x] = std::fmaf(err, 0.3125f, r1[x]);
            if (x + 1 < width) r1[x + 1] = std::fmaf(err, 0.0625f, r1[x + 1]);
          }
        }
      }
    } else {
      if (hasNext1 && hasNext2 && width >= 3) {
        // x = 0
        {
          const float oldpx = r0[0];
          const bool white = (oldpx >= 128.0f);
          outRow[0] = white ? 1u : 0u;
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r0[1] = std::fmaf(err, 0.125f, r0[1]);
          r0[2] = std::fmaf(err, 0.125f, r0[2]);
          r1[0] = std::fmaf(err, 0.125f, r1[0]);
          r1[1] = std::fmaf(err, 0.125f, r1[1]);
          r2[0] = std::fmaf(err, 0.125f, r2[0]);
        }
        // interior x = 1 .. width - 3 (branch-free)
        for (int x = 1; x < width - 2; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          outRow[x] = white ? 1u : 0u;
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r0[x + 1] = std::fmaf(err, 0.125f, r0[x + 1]);
          r0[x + 2] = std::fmaf(err, 0.125f, r0[x + 2]);
          r1[x - 1] = std::fmaf(err, 0.125f, r1[x - 1]);
          r1[x] = std::fmaf(err, 0.125f, r1[x]);
          r1[x + 1] = std::fmaf(err, 0.125f, r1[x + 1]);
          r2[x] = std::fmaf(err, 0.125f, r2[x]);
        }
        for (int x = width - 2; x < width; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          outRow[x] = white ? 1u : 0u;
          const float err = oldpx - (white ? 255.0f : 0.0f);
          if (x + 1 < width) r0[x + 1] = std::fmaf(err, 0.125f, r0[x + 1]);
          if (x + 2 < width) r0[x + 2] = std::fmaf(err, 0.125f, r0[x + 2]);
          r1[x - 1] = std::fmaf(err, 0.125f, r1[x - 1]);
          r1[x] = std::fmaf(err, 0.125f, r1[x]);
          if (x + 1 < width) r1[x + 1] = std::fmaf(err, 0.125f, r1[x + 1]);
          r2[x] = std::fmaf(err, 0.125f, r2[x]);
        }
      } else {
        for (int x = 0; x < width; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          outRow[x] = white ? 1u : 0u;
          const float err = oldpx - (white ? 255.0f : 0.0f);
          if (x + 1 < width) r0[x + 1] = std::fmaf(err, 0.125f, r0[x + 1]);
          if (x + 2 < width) r0[x + 2] = std::fmaf(err, 0.125f, r0[x + 2]);
          if (hasNext1) {
            if (x > 0) r1[x - 1] = std::fmaf(err, 0.125f, r1[x - 1]);
            r1[x] = std::fmaf(err, 0.125f, r1[x]);
            if (x + 1 < width) r1[x + 1] = std::fmaf(err, 0.125f, r1[x + 1]);
          }
          if (hasNext2) {
            r2[x] = std::fmaf(err, 0.125f, r2[x]);
          }
        }
      }
    }

    if (y + 3 < height) {
      const float* nextSrc = gray + size_t(y + 3) * size_t(width);
      for (int x = 0; x < width; ++x) {
        r0[x] = nextSrc[x];
      }
    }
    if (yieldFn && ((y & 63) == 63)) {
      yieldFn(yieldCtx);
    }
  }
}

}  // namespace detail

// Applies native 1-px dither algorithm to grayscale buffer `gray` [0..255] -> binary `out01` (0 or 1).
// Exact double-intermediate arithmetic is retained automatically for 128x64 parity mode (`parityExact`),
// while native 400x300 runs single-precision FPU kernels with optional cooperative yield callbacks.
inline void applyAlgorithm(AlgorithmId algo,
                           const float* gray,
                           uint8_t* out01,
                           int width,
                           int height,
                           uint32_t& rngState,
                           float* errScratch3Rows,
                           bool parityExact = false,
                           YieldFn yieldFn = nullptr,
                           void* yieldCtx = nullptr) {
  if (!gray || !out01 || width <= 0 || height <= 0) return;
  const int total = width * height;
  const bool exact = parityExact || (width == 128 && height == 64);
  switch (algo) {
    case AlgorithmId::Bayer2:
      if (exact) detail::orderedDitherImplExact(gray, out01, width, height, kBayer2, 3);
      else detail::orderedDitherImplFast(gray, out01, width, height, kBayer2, 3, yieldFn, yieldCtx);
      break;
    case AlgorithmId::Bayer4:
      if (exact) detail::orderedDitherImplExact(gray, out01, width, height, kBayer4, 15);
      else detail::orderedDitherImplFast(gray, out01, width, height, kBayer4, 15, yieldFn, yieldCtx);
      break;
    case AlgorithmId::Bayer8:
      if (exact) detail::orderedDitherImplExact(gray, out01, width, height, kBayer8, 63);
      else detail::orderedDitherImplFast(gray, out01, width, height, kBayer8, 63, yieldFn, yieldCtx);
      break;
    case AlgorithmId::Floyd:
      if (exact) detail::errDiffImplExact(gray, out01, width, height, false, errScratch3Rows);
      else detail::errDiffImplFast(gray, out01, width, height, false, errScratch3Rows, yieldFn, yieldCtx);
      break;
    case AlgorithmId::Atkinson:
      if (exact) detail::errDiffImplExact(gray, out01, width, height, true, errScratch3Rows);
      else detail::errDiffImplFast(gray, out01, width, height, true, errScratch3Rows, yieldFn, yieldCtx);
      break;
    case AlgorithmId::Stochastic:
      if (exact) {
        for (int i = 0; i < total; ++i) {
          out01[i] = ((double(gray[i]) / 255.0) > nextRand01(rngState)) ? 1u : 0u;
        }
      } else {
        constexpr float kInv255 = 1.0f / 255.0f;
        for (int y = 0; y < height; ++y) {
          const int rowOff = y * width;
          const float* gRow = gray + rowOff;
          uint8_t* oRow = out01 + rowOff;
          for (int x = 0; x < width; ++x) {
            oRow[x] = ((gRow[x] * kInv255) > nextRand01f(rngState)) ? 1u : 0u;
          }
          if (yieldFn && ((y & 63) == 63)) {
            yieldFn(yieldCtx);
          }
        }
      }
      break;
    case AlgorithmId::BlueNoise:
      if (exact) detail::orderedDitherImplExact(gray, out01, width, height, kBlueNoise8, 63);
      else detail::orderedDitherImplFast(gray, out01, width, height, kBlueNoise8, 63, yieldFn, yieldCtx);
      break;
    case AlgorithmId::Halftone:
      if (exact) detail::orderedDitherImplExact(gray, out01, width, height, kHalftone8, 63);
      else detail::orderedDitherImplFast(gray, out01, width, height, kHalftone8, 63, yieldFn, yieldCtx);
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
