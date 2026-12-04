// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "FlipCamTypes.h"

namespace flipcam {

inline float contrastGain(uint8_t contrast) {
  switch (static_cast<ContrastLevel>(contrast)) {
    case ContrastLevel::C_LOW: return 0.72f;
    case ContrastLevel::C_HIGH: return 2.0f;  // High-contrast default per FAST-MONO.md
    default: return 1.0f;
  }
}

inline const uint8_t* getContrastLut(uint8_t contrast) {
  static uint8_t luts[3][256];
  static bool inited = false;
  if (!inited) {
    const float gains[3] = {0.72f, 1.0f, 2.0f};
    for (int c = 0; c < 3; ++c) {
      for (int v = 0; v < 256; ++v) {
        float adj = (static_cast<float>(v) / 255.0f - 0.5f) * gains[c] + 0.5f;
        if (adj < 0.0f) adj = 0.0f;
        if (adj > 1.0f) adj = 1.0f;
        luts[c][v] = static_cast<uint8_t>(adj * 255.0f + 0.5f);
      }
    }
    inited = true;
  }
  const int idx = (contrast <= 2) ? static_cast<int>(contrast) : 1;
  return luts[idx];
}

// Reusable fixed-size 3-row rolling scratch workspace for bounded 1-bit error diffusion
// (Floyd-Steinberg and Atkinson) up to 400 px output width without per-frame heap allocation.
struct DitherScratch {
  static constexpr int kMaxWidth = 400;
  float rows[3][kMaxWidth]{};
};

// Provenance for ported Vibes / Dither Gallery kernels:
//   Source: projects/dither-gallery/engine/DitherAlgorithms.h & projects/vibes/engine/VibesCatalogGenerated.h
//   Origin: OLED Dither Browser / V6 Dither Contact Sheet by Yury Gitman (February 2026),
//           https://b.parsons.edu/~gitmany/lab/dither-contact-v6/ (owner-directed OpenToy port).
//   - Bayer 8x8: exact 8x8 rank matrix kBayer8 with strict '>' threshold ((gray/255) > (m/63)).
//   - Floyd-Steinberg (1976): >=128 threshold; 7/16, 3/16, 5/16, 1/16 error diffusion.
//   - Atkinson (OLED Dither Browser): >=128 threshold; six-neighbor 1/8 error diffusion (6/8 total).
//   - Stochastic: xorshift32 (seed 0x6D2B79F5u) spatial hash per (x,y) so static scenes do not shimmer.
//   - Bayer4 (default, LookMode::DITHER=0) and legacy Threshold (LookMode::THRESHOLD=1) retain exact
//     original FlipCam threshold mappings byte-for-byte.
inline constexpr uint8_t kBayer8Matrix[8][8] = {
    {0, 32, 8, 40, 2, 34, 10, 42},
    {48, 16, 56, 24, 50, 18, 58, 26},
    {12, 44, 4, 36, 14, 46, 6, 38},
    {60, 28, 52, 20, 62, 30, 54, 22},
    {3, 35, 11, 43, 1, 33, 9, 41},
    {51, 19, 59, 27, 49, 17, 57, 25},
    {15, 47, 7, 39, 13, 45, 5, 37},
    {63, 31, 55, 23, 61, 29, 53, 21},
};

inline bool quantizeStochastic1Bit(uint8_t adjLuma, int x, int y) {
  // Deterministic spatial hash using DitherAlgorithms.h's xorshift32 seed (0x6D2B79F5u)
  // and 3 xorshift32 rounds so static input produces stable grain across frames.
  uint32_t h = 0x6D2B79F5u ^
               (static_cast<uint32_t>(x) * 0x9E3779B1u) ^
               (static_cast<uint32_t>(y) * 0x85EBCA77u);
  h ^= h << 13;
  h ^= h >> 17;
  h ^= h << 5;
  h ^= h << 13;
  h ^= h >> 17;
  h ^= h << 5;
  h ^= h << 13;
  h ^= h >> 17;
  h ^= h << 5;
  const uint32_t r16 = (h >> 16) & 0xFFFFu;
  return static_cast<uint32_t>(adjLuma) * 65536u > r16 * 255u;
}

inline bool quantizeLuma1BitFast(uint8_t adjLuma, int x, int y, uint8_t look) {
  // Original 4x4 Bayer thresholds scaled to 0..255: ((b + 0.5) / 16) * 255
  static constexpr uint8_t kBayerThresh[16] = {
      8, 136, 40, 168,
      200, 72, 232, 104,
      56, 184, 24, 152,
      248, 120, 216, 88,
  };
  switch (static_cast<LookMode>(look)) {
    case LookMode::THRESHOLD:
      return adjLuma >= 128u;
    case LookMode::BAYER8: {
      // Exact integer equivalent of (double(adjLuma) / 255.0) > (double(m) / 63.0)
      const uint8_t t = static_cast<uint8_t>((static_cast<uint16_t>(kBayer8Matrix[y & 7][x & 7]) * 255u) / 63u);
      return adjLuma > t;
    }
    case LookMode::STOCHASTIC:
      return quantizeStochastic1Bit(adjLuma, x, y);
    case LookMode::BAYER4:
    default:
      return adjLuma > kBayerThresh[(y & 3) * 4 + (x & 3)];
  }
}

namespace detail {

template <typename SampleFn, typename EmitFn>
inline void runErrDiffMapped(int w, int dstH, bool atkinson, DitherScratch& scratch,
                             SampleFn sampleLuma, EmitFn emitPx) {
  if (w <= 0 || dstH <= 0) return;
  const int safeW = (w > DitherScratch::kMaxWidth) ? DitherScratch::kMaxWidth : w;
  const int primeRows = (dstH < 3) ? dstH : 3;
  for (int r = 0; r < primeRows; ++r) {
    for (int x = 0; x < safeW; ++x) {
      scratch.rows[r][x] = static_cast<float>(sampleLuma(x, r));
    }
  }

  for (int y = 0; y < dstH; ++y) {
    float* r0 = scratch.rows[y % 3];
    float* r1 = scratch.rows[(y + 1) % 3];
    float* r2 = scratch.rows[(y + 2) % 3];
    const bool hasNext1 = (y + 1 < dstH);
    const bool hasNext2 = (y + 2 < dstH);

    if (!atkinson) {
      if (hasNext1 && safeW >= 2) {
        {
          const float oldpx = r0[0];
          const bool white = (oldpx >= 128.0f);
          emitPx(0, y, white);
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r0[1] = std::fmaf(err, 0.4375f, r0[1]);
          r1[0] = std::fmaf(err, 0.3125f, r1[0]);
          r1[1] = std::fmaf(err, 0.0625f, r1[1]);
        }
        for (int x = 1; x < safeW - 1; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          emitPx(x, y, white);
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r0[x + 1] = std::fmaf(err, 0.4375f, r0[x + 1]);
          r1[x - 1] = std::fmaf(err, 0.1875f, r1[x - 1]);
          r1[x] = std::fmaf(err, 0.3125f, r1[x]);
          r1[x + 1] = std::fmaf(err, 0.0625f, r1[x + 1]);
        }
        {
          const int x = safeW - 1;
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          emitPx(x, y, white);
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r1[x - 1] = std::fmaf(err, 0.1875f, r1[x - 1]);
          r1[x] = std::fmaf(err, 0.3125f, r1[x]);
        }
      } else {
        for (int x = 0; x < safeW; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          emitPx(x, y, white);
          const float err = oldpx - (white ? 255.0f : 0.0f);
          if (x + 1 < safeW) r0[x + 1] = std::fmaf(err, 0.4375f, r0[x + 1]);
          if (hasNext1) {
            if (x > 0) r1[x - 1] = std::fmaf(err, 0.1875f, r1[x - 1]);
            r1[x] = std::fmaf(err, 0.3125f, r1[x]);
            if (x + 1 < safeW) r1[x + 1] = std::fmaf(err, 0.0625f, r1[x + 1]);
          }
        }
      }
    } else {
      if (hasNext1 && hasNext2 && safeW >= 3) {
        {
          const float oldpx = r0[0];
          const bool white = (oldpx >= 128.0f);
          emitPx(0, y, white);
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r0[1] = std::fmaf(err, 0.125f, r0[1]);
          r0[2] = std::fmaf(err, 0.125f, r0[2]);
          r1[0] = std::fmaf(err, 0.125f, r1[0]);
          r1[1] = std::fmaf(err, 0.125f, r1[1]);
          r2[0] = std::fmaf(err, 0.125f, r2[0]);
        }
        for (int x = 1; x < safeW - 2; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          emitPx(x, y, white);
          const float err = oldpx - (white ? 255.0f : 0.0f);
          r0[x + 1] = std::fmaf(err, 0.125f, r0[x + 1]);
          r0[x + 2] = std::fmaf(err, 0.125f, r0[x + 2]);
          r1[x - 1] = std::fmaf(err, 0.125f, r1[x - 1]);
          r1[x] = std::fmaf(err, 0.125f, r1[x]);
          r1[x + 1] = std::fmaf(err, 0.125f, r1[x + 1]);
          r2[x] = std::fmaf(err, 0.125f, r2[x]);
        }
        for (int x = safeW - 2; x < safeW; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          emitPx(x, y, white);
          const float err = oldpx - (white ? 255.0f : 0.0f);
          if (x + 1 < safeW) r0[x + 1] = std::fmaf(err, 0.125f, r0[x + 1]);
          if (x + 2 < safeW) r0[x + 2] = std::fmaf(err, 0.125f, r0[x + 2]);
          r1[x - 1] = std::fmaf(err, 0.125f, r1[x - 1]);
          r1[x] = std::fmaf(err, 0.125f, r1[x]);
          if (x + 1 < safeW) r1[x + 1] = std::fmaf(err, 0.125f, r1[x + 1]);
          r2[x] = std::fmaf(err, 0.125f, r2[x]);
        }
      } else {
        for (int x = 0; x < safeW; ++x) {
          const float oldpx = r0[x];
          const bool white = (oldpx >= 128.0f);
          emitPx(x, y, white);
          const float err = oldpx - (white ? 255.0f : 0.0f);
          if (x + 1 < safeW) r0[x + 1] = std::fmaf(err, 0.125f, r0[x + 1]);
          if (x + 2 < safeW) r0[x + 2] = std::fmaf(err, 0.125f, r0[x + 2]);
          if (hasNext1) {
            if (x > 0) r1[x - 1] = std::fmaf(err, 0.125f, r1[x - 1]);
            r1[x] = std::fmaf(err, 0.125f, r1[x]);
            if (x + 1 < safeW) r1[x + 1] = std::fmaf(err, 0.125f, r1[x + 1]);
          }
          if (hasNext2) {
            r2[x] = std::fmaf(err, 0.125f, r2[x]);
          }
        }
      }
    }

    if (y + 3 < dstH) {
      for (int x = 0; x < safeW; ++x) {
        r0[x] = static_cast<float>(sampleLuma(x, y + 3));
      }
    }
  }
}

// Isolated noinline stack fallback so callers passing a pre-allocated DitherScratch
// never incur a 4.8 KB stack frame reservation on small FreeRTOS tasks.
template <typename SampleFn, typename EmitFn>
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
inline void runErrDiffWithTempScratch(int w, int dstH, bool atkinson,
                                      SampleFn sampleLuma, EmitFn emitPx) {
  DitherScratch temp;
  runErrDiffMapped(w, dstH, atkinson, temp, sampleLuma, emitPx);
}

}  // namespace detail

template <typename SampleFn, typename EmitFn>
inline void ditherMappedGrid1Bit(int dstW, int dstH, uint8_t look,
                                 DitherScratch* scratch,
                                 SampleFn sampleLuma, EmitFn emitPx) {
  if (dstW <= 0 || dstH <= 0) return;
  const int safeW = (dstW > DitherScratch::kMaxWidth) ? DitherScratch::kMaxWidth : dstW;
  const auto mode = static_cast<LookMode>(look);
  if (mode == LookMode::FLOYD || mode == LookMode::ATKINSON) {
    const bool atkinson = (mode == LookMode::ATKINSON);
    if (scratch) {
      detail::runErrDiffMapped(safeW, dstH, atkinson, *scratch, sampleLuma, emitPx);
    } else {
      detail::runErrDiffWithTempScratch(safeW, dstH, atkinson, sampleLuma, emitPx);
    }
    return;
  }

  for (int y = 0; y < dstH; ++y) {
    for (int x = 0; x < safeW; ++x) {
      emitPx(x, y, quantizeLuma1BitFast(sampleLuma(x, y), x, y, look));
    }
  }
}

inline bool quantizeLuma1Bit(uint8_t luma, int x, int y, uint8_t look, uint8_t contrast) {
  const uint8_t* lut = getContrastLut(contrast);
  return quantizeLuma1BitFast(lut[luma], x, y, look);
}

// Rotates src (srcW x srcH) by 90 degrees clockwise (rotW=srcH, rotH=srcW),
// center-crops to 4:3 landscape, and samples into dstGray (dstW x dstH).
// When rotate180 is true (rear orientation), adds 180 deg rotation after selfie baseline (not mirror).
// Example: src 800x600 -> 90CW 600x800 -> center 4:3 crop 600x450 (exact 1:1, zero upsample).
inline void rotate90CwCrop43Gray(const uint8_t* src, int srcW, int srcH,
                                 uint8_t* dstGray, int dstW, int dstH,
                                 bool mirror = false, bool rotate180 = false) {
  if (!src || !dstGray || srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) return;
  const int rotW = srcH;
  const int rotH = srcW;

  // Center 4:3 crop within (rotW x rotH)
  int cropW = rotW;
  int cropH = (rotW * 3) / 4;
  if (cropH > rotH) {
    cropH = rotH;
    cropW = (rotH * 4) / 3;
  }
  const int offX = (rotW - cropW) / 2;
  const int offY = (rotH - cropH) / 2;

  for (int dy = 0; dy < dstH; ++dy) {
    const int oy = rotate180 ? (dstH - 1 - dy) : dy;
    const int ry = offY + (oy * cropH) / dstH;
    // 90CW inverse map: sx = ry, sy = srcH - 1 - rx
    const int sx = ry;
    uint8_t* outRow = dstGray + dy * dstW;
    for (int dx = 0; dx < dstW; ++dx) {
      const int ox = rotate180 ? (dstW - 1 - dx) : dx;
      const int mx = mirror ? (dstW - 1 - ox) : ox;
      const int rx = offX + (mx * cropW) / dstW;
      const int sy = srcH - 1 - rx;
      outRow[dx] = src[sy * srcW + sx];
    }
  }
}

// Fast integer-LUT fused 90CW + center 4:3 crop + contrast LUT + 1-bit dither
// directly into a packed MSB-first 1-bit plane (dstW divisible by 8; 1 = light/white, 0 = dark/ink).
inline void dither90CwCrop43ToMonoPlane(const uint8_t* src, int srcW, int srcH,
                                        uint8_t* dstPlane, int dstW, int dstH,
                                        uint8_t look, uint8_t contrast, bool mirror,
                                        DitherScratch* scratch = nullptr) {
  if (!src || !dstPlane || srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) return;
  const int rotW = srcH;
  const int rotH = srcW;
  int cropW = rotW;
  int cropH = (rotW * 3) / 4;
  if (cropH > rotH) {
    cropH = rotH;
    cropW = (rotH * 4) / 3;
  }
  const int offX = (rotW - cropW) / 2;
  const int offY = (rotH - cropH) / 2;

  // Precompute sy[dx] coordinate lookup (zero division in inner loop!)
  int syLut[DitherScratch::kMaxWidth];
  const int clampedW = dstW > DitherScratch::kMaxWidth ? DitherScratch::kMaxWidth : dstW;
  for (int dx = 0; dx < clampedW; ++dx) {
    const int mx = mirror ? (dstW - 1 - dx) : dx;
    const int rx = offX + (mx * cropW) / dstW;
    syLut[dx] = (srcH - 1 - rx) * srcW;
  }

  const uint8_t* lut = getContrastLut(contrast);
  const int rowBytes = (dstW + 7) / 8;
  const auto mode = static_cast<LookMode>(look);

  if (mode == LookMode::FLOYD || mode == LookMode::ATKINSON) {
    std::memset(dstPlane, 0, static_cast<size_t>(dstH) * static_cast<size_t>(rowBytes));
    auto sampleFn = [&](int dx, int dy) -> uint8_t {
      const int sx = offY + (dy * cropH) / dstH;
      return lut[src[syLut[dx] + sx]];
    };
    auto emitFn = [&](int dx, int dy, bool light) {
      if (light) {
        dstPlane[dy * rowBytes + (dx >> 3)] |= static_cast<uint8_t>(0x80u >> (dx & 7));
      }
    };
    ditherMappedGrid1Bit(clampedW, dstH, look, scratch, sampleFn, emitFn);
    return;
  }

  for (int dy = 0; dy < dstH; ++dy) {
    const int sx = offY + (dy * cropH) / dstH;
    uint8_t* outRow = dstPlane + dy * rowBytes;
    for (int bx = 0; bx < rowBytes; ++bx) {
      const int dxBase = bx << 3;
      uint8_t acc = 0;
      const int rem = clampedW - dxBase;
      const int bits = rem >= 8 ? (8) : (rem > 0 ? rem : 0);
      for (int bit = 0; bit < bits; ++bit) {
        const int dx = dxBase + bit;
        const uint8_t luma = lut[src[syLut[dx] + sx]];
        if (quantizeLuma1BitFast(luma, dx, dy, look)) {
          acc |= static_cast<uint8_t>(0x80u >> bit);
        }
      }
      outRow[bx] = acc;
    }
  }
}

// Fast 4:3 letterboxed OLED 1-bit renderer from already-rotated/cropped 4:3 grayscale (or raw 90CW source)
template <typename SetPxFn>
inline void blitGray90Cw43LetterboxOled(const uint8_t* src, int srcW, int srcH,
                                        int dstX, int dstY, int dstW, int dstH,
                                        SetPxFn setPx, uint8_t look, uint8_t contrast, bool mirror,
                                        DitherScratch* scratch = nullptr) {
  if (!src || srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) return;
  const int rotW = srcH;
  const int rotH = srcW;
  int cropW = rotW;
  int cropH = (rotW * 3) / 4;
  if (cropH > rotH) {
    cropH = rotH;
    cropW = (rotH * 4) / 3;
  }
  const int offX = (rotW - cropW) / 2;
  const int offY = (rotH - cropH) / 2;

  // Exact 4:3 letterbox inside dstW x dstH (e.g. 68x51 centered inside 128x53)
  int boxH = (dstH / 3) * 3;
  if (boxH < 3) boxH = dstH;
  int boxW = (boxH * 4) / 3;
  if (boxW > dstW) {
    boxW = (dstW / 4) * 4;
    if (boxW < 4) boxW = dstW;
    boxH = (boxW * 3) / 4;
  }
  const int padX = (dstW - boxW) / 2;
  const int padY = (dstH - boxH) / 2;
  const uint8_t* lut = getContrastLut(contrast);

  auto sampleFn = [&](int x, int y) -> uint8_t {
    const int ry = offY + (y * cropH) / boxH;
    const int sx = ry;
    const int mx = mirror ? (boxW - 1 - x) : x;
    const int rx = offX + (mx * cropW) / boxW;
    const int sy = srcH - 1 - rx;
    return lut[src[sy * srcW + sx]];
  };
  auto emitFn = [&](int x, int y, bool lit) {
    setPx(dstX + padX + x, dstY + padY + y, lit);
  };
  ditherMappedGrid1Bit(boxW, boxH, look, scratch, sampleFn, emitFn);
}

// Aspect-preserving center-crop blit from ALREADY-ORIENTED 8-bit grayscale (used for saved 600x450 photos)
template <typename SetPxFn>
inline void blitGrayAspectCrop1Bit(const uint8_t* src, int srcW, int srcH,
                                   int dstX, int dstY, int dstW, int dstH,
                                   SetPxFn setPx, uint8_t look, uint8_t contrast,
                                   bool mirror, bool invertOutput,
                                   DitherScratch* scratch = nullptr) {
  if (!src || srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) return;
  const uint8_t* lut = getContrastLut(contrast);

  const float srcAspect = static_cast<float>(srcW) / static_cast<float>(srcH);
  const float dstAspect = static_cast<float>(dstW) / static_cast<float>(dstH);
  int cropW = srcW;
  int cropH = srcH;
  if (srcAspect > dstAspect) {
    cropW = static_cast<int>(static_cast<float>(srcH) * dstAspect + 0.5f);
    if (cropW < 1) cropW = 1;
    if (cropW > srcW) cropW = srcW;
  } else {
    cropH = static_cast<int>(static_cast<float>(srcW) / dstAspect + 0.5f);
    if (cropH < 1) cropH = 1;
    if (cropH > srcH) cropH = srcH;
  }
  const int offX = (srcW - cropW) / 2;
  const int offY = (srcH - cropH) / 2;

  auto sampleFn = [&](int x, int y) -> uint8_t {
    const int sy = offY + (y * cropH) / dstH;
    const int rx = mirror ? (dstW - 1 - x) : x;
    const int sx = offX + (rx * cropW) / dstW;
    return lut[src[sy * srcW + sx]];
  };
  auto emitFn = [&](int x, int y, bool light) {
    const bool pxVal = invertOutput ? !light : light;
    setPx(dstX + x, dstY + y, pxVal);
  };
  ditherMappedGrid1Bit(dstW, dstH, look, scratch, sampleFn, emitFn);
}

// Aspect-preserving letterbox fit from ALREADY-ORIENTED 8-bit grayscale (no crop, no stretch).
// For 4:3 source in dstW x dstH (e.g. 300x225 or 600x450 into 384x206 gallery box), fits 272x204 exact 4:3.
template <typename SetPxFn>
inline void blitGrayFitAspect1Bit(const uint8_t* src, int srcW, int srcH,
                                  int dstX, int dstY, int dstW, int dstH,
                                  SetPxFn setPx, uint8_t look, uint8_t contrast,
                                  bool mirror, bool invertOutput,
                                  DitherScratch* scratch = nullptr) {
  if (!src || srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) return;
  const uint8_t* lut = getContrastLut(contrast);

  int fitW = dstW;
  int fitH = dstH;
  if (srcW * 3 == srcH * 4) {
    // Exact 4:3 integer box
    fitH = (dstH / 3) * 3;
    if (fitH < 3) fitH = dstH;
    fitW = (fitH * 4) / 3;
    if (fitW > dstW) {
      fitW = (dstW / 4) * 4;
      if (fitW < 4) fitW = dstW;
      fitH = (fitW * 3) / 4;
    }
  } else {
    fitW = (fitH * srcW) / srcH;
    if (fitW > dstW) {
      fitW = dstW;
      fitH = (fitW * srcH) / srcW;
    }
  }
  if (fitW < 1) fitW = 1;
  if (fitH < 1) fitH = 1;
  const int padX = (dstW - fitW) / 2;
  const int padY = (dstH - fitH) / 2;

  auto sampleFn = [&](int x, int y) -> uint8_t {
    const int sy = (y * srcH) / fitH;
    const int rx = mirror ? (fitW - 1 - x) : x;
    const int sx = (rx * srcW) / fitW;
    return lut[src[sy * srcW + sx]];
  };
  auto emitFn = [&](int x, int y, bool light) {
    const bool pxVal = invertOutput ? !light : light;
    setPx(dstX + padX + x, dstY + padY + y, pxVal);
  };
  ditherMappedGrid1Bit(fitW, fitH, look, scratch, sampleFn, emitFn);
}

// Explicit non-private synthetic asymmetric pattern generator for TESTMODE verification.
// Top-left bright marker block + gradient + frame bar makes 90CW rotation unambiguously testable!
inline void generateSyntheticGray(uint8_t* dst, int w, int h, uint32_t seq) {
  if (!dst || w <= 0 || h <= 0) return;
  const int barX = static_cast<int>((seq * 11u) % static_cast<uint32_t>(w));
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      uint8_t val = static_cast<uint8_t>((x * 255) / std::max(1, w - 1));
      // Asymmetric bright corner marker in top-left (x < w/4, y < h/4)
      if (x < w / 4 && y < h / 4) {
        val = 250;
      } else if (x > (3 * w) / 4 && y > (3 * h) / 4) {
        val = 15;  // Dark bottom-right corner marker
      }
      if (std::abs(x - barX) < 6) {
        val = 30;
      }
      dst[y * w + x] = val;
    }
  }
}

}  // namespace flipcam
