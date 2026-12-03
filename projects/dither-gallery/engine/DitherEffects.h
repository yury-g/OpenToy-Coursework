// SPDX-License-Identifier: MIT
#pragma once

#include "DitherAlgorithms.h"
#include "DitherMetadata.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace dither_gallery {

// Portable procedural effect generator supporting both exact 128x64 JS parity
// and native 400x300 (or arbitrary) resolution re-evaluation without upscaling bitmaps.
class DitherEffectEngine {
 public:
  using AllocFn = void* (*)(size_t);
  using FreeFn = void (*)(void*);

  struct Star {
    double x = 0.0;
    double y = 0.0;
    double z = 1.0;
  };

  static void* defaultAlloc(size_t bytes) { return std::malloc(bytes); }
  static void defaultFree(void* ptr) { std::free(ptr); }

  ~DitherEffectEngine() { release(); }

  bool init(int width,
            int height,
            uint32_t seed = 0xD174E201u,
            AllocFn allocFn = defaultAlloc,
            FreeFn freeFn = defaultFree,
            YieldFn yieldFn = nullptr,
            void* yieldCtx = nullptr,
            AllocFn smallAllocFn = nullptr,
            FreeFn smallFreeFn = nullptr) {
    release();
    if (width <= 0 || height <= 0 || !allocFn || !freeFn) {
      return false;
    }
    allocFn_ = allocFn;
    freeFn_ = freeFn;
    smallFreeFn_ = smallFreeFn ? smallFreeFn : freeFn;
    const AllocFn sAlloc = smallAllocFn ? smallAllocFn : allocFn;
    yieldFn_ = yieldFn;
    yieldCtx_ = yieldCtx;
    width_ = width;
    height_ = height;
    rng_ = (seed != 0u) ? seed : 0xD174E201u;

    // Native Life grid policy:
    // - 128x64 parity mode uses exact 128x64 grid (1 px/cell).
    // - Larger displays (e.g. 400x300) use an integer-scaled cell grid (4x4 -> 100x75)
    //   so automata stay legible while phosphor trails dither smoothly at native 1-px resolution.
    lifeCellPx_ = (width == 128 && height == 64) ? 1 : std::max(1, std::min(width, height) / 75);
    lifeW_ = std::max(8, (width + lifeCellPx_ - 1) / lifeCellPx_);
    lifeH_ = std::max(8, (height + lifeCellPx_ - 1) / lifeCellPx_);

    const size_t pxCount = size_t(width_) * size_t(height_);
    const size_t lifeCount = size_t(lifeW_) * size_t(lifeH_);
    // Separable per-column / per-row float scratch (placed in internal SRAM when smallAllocFn targets DRAM):
    // 3 * width_ + 3 * height_ floats (e.g. 2,100 floats = 8,400 bytes at 400x300).
    const size_t lineScratchFloats = size_t(width_) * 3u + size_t(height_) * 3u;

    gray_ = static_cast<float*>(allocFn_(pxCount * sizeof(float)));
    stateBuf_ = static_cast<float*>(allocFn_(pxCount * sizeof(float)));
    lifeCells_ = static_cast<uint8_t*>(sAlloc(lifeCount));
    lifeNext_ = static_cast<uint8_t*>(sAlloc(lifeCount));
    rainDrops_ = static_cast<uint8_t*>(sAlloc(size_t(width_)));
    errScratch_ = static_cast<float*>(sAlloc(size_t(width_) * 3u * sizeof(float)));
    lineScratch_ = static_cast<float*>(sAlloc(lineScratchFloats * sizeof(float)));
    sinLutBuf_ = static_cast<float*>(sAlloc((1025u + 2048u) * sizeof(float)));

    if (!gray_ || !stateBuf_ || !lifeCells_ || !lifeNext_ || !rainDrops_ || !errScratch_ ||
        !lineScratch_ || !sinLutBuf_) {
      release();
      return false;
    }
    const float* baseLut = sinLut1024();
    std::memcpy(sinLutBuf_, baseLut, 1025u * sizeof(float));
    float* stepDst = sinLutBuf_ + 1025u;
    constexpr float kInv22 = 1.0f / 4194304.0f;
    for (size_t i = 0; i < 1024u; ++i) {
      stepDst[i * 2u + 0u] = baseLut[i];
      stepDst[i * 2u + 1u] = (baseLut[i + 1u] - baseLut[i]) * kInv22;
    }
    sinLut_ = sinLutBuf_;
    sinStepLut_ = stepDst;
    valid_ = true;
    activeGray_ = gray_;
    plasmaRadiusValid_ = false;
    cachedPlasmaScale_ = 0;
    spiralCacheValid_ = false;
    selectEffect(EffectId::Plasma, true);
    return true;
  }

  void release() {
    if (freeFn_) {
      if (gray_) freeFn_(gray_);
      if (stateBuf_) freeFn_(stateBuf_);
    }
    const FreeFn sFree = smallFreeFn_ ? smallFreeFn_ : freeFn_;
    if (sFree) {
      if (lifeCells_) sFree(lifeCells_);
      if (lifeNext_) sFree(lifeNext_);
      if (rainDrops_) sFree(rainDrops_);
      if (errScratch_) sFree(errScratch_);
      if (lineScratch_) sFree(lineScratch_);
      if (sinLutBuf_) sFree(sinLutBuf_);
    }
    gray_ = nullptr;
    stateBuf_ = nullptr;
    activeGray_ = nullptr;
    lifeCells_ = nullptr;
    lifeNext_ = nullptr;
    rainDrops_ = nullptr;
    errScratch_ = nullptr;
    lineScratch_ = nullptr;
    sinLutBuf_ = nullptr;
    sinLut_ = nullptr;
    sinStepLut_ = nullptr;
    width_ = 0;
    height_ = 0;
    lifeW_ = 0;
    lifeH_ = 0;
    plasmaRadiusValid_ = false;
    cachedPlasmaScale_ = 0;
    spiralCacheValid_ = false;
    valid_ = false;
  }

  void setYieldCallback(YieldFn yieldFn, void* yieldCtx = nullptr) {
    yieldFn_ = yieldFn;
    yieldCtx_ = yieldCtx;
  }

  YieldFn yieldCallback() const { return yieldFn_; }
  void* yieldContext() const { return yieldCtx_; }

  bool valid() const { return valid_; }
  int width() const { return width_; }
  int height() const { return height_; }
  int lifeWidth() const { return lifeW_; }
  int lifeHeight() const { return lifeH_; }
  EffectId effect() const { return effect_; }
  float* errScratch() { return errScratch_; }
  const float* lineScratchPtr() const { return lineScratch_; }
  const float* errScratchPtr() const { return errScratch_; }
  const float* sinLutPtr() const { return sinLut_; }
  const float* gray() const { return activeGray_; }
  uint32_t contentEpoch() const { return contentEpoch_; }
  uint32_t& rng() { return rng_; }

  void selectEffect(EffectId eff, bool resetParamsToDefault = true, bool runInit = true) {
    const int idx = (int(eff) >= 0 && int(eff) < int(EffectId::Count)) ? int(eff) : 0;
    effect_ = EffectId(idx);
    if (resetParamsToDefault) {
      resetParams();
    }
    if (runInit) {
      initEffectState();
    }
  }

  void resetParams() {
    const auto& desc = effectDescriptor(effect_);
    for (uint8_t i = 0; i < 3; ++i) {
      params_[i] = (i < desc.paramCount) ? desc.params[i].defaultVal : 0;
    }
  }

  int getParam(uint8_t idx) const {
    const auto& desc = effectDescriptor(effect_);
    if (idx >= desc.paramCount) return 0;
    return params_[idx];
  }

  void setParam(uint8_t idx, int value) {
    const auto& desc = effectDescriptor(effect_);
    if (idx >= desc.paramCount) return;
    const auto& pd = desc.params[idx];
    const int clamped = std::max(pd.minVal, std::min(pd.maxVal, value));
    if (params_[idx] != clamped) {
      params_[idx] = clamped;
      ++contentEpoch_;
    }
  }

  void adjustParam(uint8_t idx, int delta) { setParam(idx, getParam(idx) + delta); }

  void randomize(uint32_t& extRng) {
    const auto& desc = effectDescriptor(effect_);
    for (uint8_t i = 0; i < desc.paramCount; ++i) {
      const auto& pd = desc.params[i];
      const int range = pd.maxVal - pd.minVal;
      const int v = pd.minVal + int(std::floor(nextRand01(extRng) * double(range + 1)));
      params_[i] = std::max(pd.minVal, std::min(pd.maxVal, v));
    }
    initEffectState();
  }

  void clearLife() {
    if (!valid_) return;
    std::memset(lifeCells_, 0, size_t(lifeW_) * size_t(lifeH_));
    std::memset(stateBuf_, 0, size_t(width_) * size_t(height_) * sizeof(float));
    std::memset(gray_, 0, size_t(width_) * size_t(height_) * sizeof(float));
    activeGray_ = stateBuf_;
    plasmaRadiusValid_ = false;
    spiralCacheValid_ = false;
    lifeAccMs_ = 0.0;
    ++contentEpoch_;
  }

  void seedLifeCell(int gx, int gy, bool alive) {
    if (!valid_ || gx < 0 || gx >= lifeW_ || gy < 0 || gy >= lifeH_) return;
    lifeCells_[size_t(gy) * size_t(lifeW_) + size_t(gx)] = alive ? 1u : 0u;
    ++contentEpoch_;
  }

  // Exact dt step (used for 128x64 JS parity checks).
  void stepExact(uint32_t dtMs) {
    if (!valid_) return;
    stepInternal(double(dtMs));
    ++contentEpoch_;
  }

  // Clamped dt step (prevents huge catch-up after pause or app suspension).
  void stepClamped(uint32_t dtMs) {
    if (!valid_) return;
    const uint32_t clamped = std::min<uint32_t>(dtMs, kMaxStepMs);
    stepInternal(double(clamped));
    ++contentEpoch_;
  }

  void initEffectState() {
    if (!valid_) return;
    const size_t pxCount = size_t(width_) * size_t(height_);
    t_ = 0.0;
    ang_ = 0.0;
    lifeAccMs_ = 0.0;

    switch (effect_) {
      case EffectId::Ocean:
        activeGray_ = gray_;
        break;
      case EffectId::Plasma:
        activeGray_ = gray_;
        spiralCacheValid_ = false;
        break;
      case EffectId::Spiral:
        activeGray_ = gray_;
        plasmaRadiusValid_ = false;
        break;
      case EffectId::Noise:
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        for (size_t i = 0; i < pxCount; ++i) stateBuf_[i] = 128.0f;
        activeGray_ = stateBuf_;
        break;
      case EffectId::Rain:
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        std::memset(rainDrops_, 0, size_t(width_));
        std::memset(stateBuf_, 0, pxCount * sizeof(float));
        activeGray_ = stateBuf_;
        break;
      case EffectId::Stars:
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        for (int i = 0; i < 100; ++i) {
          stars_[i].x = nextRand01(rng_) * double(width_);
          stars_[i].y = nextRand01(rng_) * double(height_);
          stars_[i].z = nextRand01(rng_) * 3.0 + 1.0;
        }
        std::memset(stateBuf_, 0, pxCount * sizeof(float));
        activeGray_ = stateBuf_;
        break;
      case EffectId::Life: {
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        const size_t lifeCount = size_t(lifeW_) * size_t(lifeH_);
        for (size_t i = 0; i < lifeCount; ++i) {
          lifeCells_[i] = (nextRand01(rng_) < 0.2) ? 1u : 0u;
        }
        std::memset(stateBuf_, 0, pxCount * sizeof(float));
        activeGray_ = stateBuf_;
        break;
      }
      case EffectId::Waveform:
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        std::memset(stateBuf_, 0, pxCount * sizeof(float));
        activeGray_ = stateBuf_;
        break;
      case EffectId::Count:
      default:
        break;
    }

    if (effect_ == EffectId::Ocean || effect_ == EffectId::Plasma || effect_ == EffectId::Spiral) {
      stepInternal(0.0);
    } else if (width_ == 128 && height_ == 64) {
      std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
    }
    ++contentEpoch_;
  }

 private:
  void maybeYieldRow(int y) const {
    if (yieldFn_ && ((y & 63) == 63)) {
      yieldFn_(yieldCtx_);
    }
  }

  void ensurePlasmaPhaseCache(int scaleParam) {
    if (plasmaRadiusValid_ && cachedPlasmaScale_ == scaleParam) return;
    const int W = width_;
    const int H = height_;
    const double s = 128.0 / double(W);
    constexpr double kInvTwoPiD = 0.1591549430918953358;
    const double kCyc = (double(scaleParam) / 100.0) * kInvTwoPiD;
    uint32_t* dst = reinterpret_cast<uint32_t*>(stateBuf_);
    for (int y = 0; y < H; ++y) {
      const double ny = double(y) * s;
      const double ny2 = ny * ny;
      uint32_t* dstRow = dst + size_t(y) * size_t(W);
      for (int x = 0; x < W; ++x) {
        const double nx = double(x) * s;
        const double cyc = std::sqrt(nx * nx + ny2) * kCyc;
        const double frac = cyc - std::floor(cyc);
        dstRow[x] = uint32_t(std::llround(frac * 4294967296.0));
      }
      maybeYieldRow(y);
    }
    cachedPlasmaScale_ = scaleParam;
    plasmaRadiusValid_ = true;
    spiralCacheValid_ = false;
  }

  void ensureSpiralBaseCache(int turnsParam, int widthParam) {
    if (spiralCacheValid_ && cachedSpiralTurns_ == turnsParam && cachedSpiralWidth_ == widthParam) {
      return;
    }
    const int W = width_;
    const int H = height_;
    const float cx = float(W) * 0.5f;
    const float cy = float(H) * 0.5f;
    const float iso = 64.0f / float(H);
    const double turns = double(turnsParam);
    const double invWidth = (widthParam > 0) ? (1.0 / double(widthParam)) : 1.0;
    constexpr double kInvTwoPiD = 0.1591549430918953358;
    uint32_t* dst = reinterpret_cast<uint32_t*>(stateBuf_);
    for (int y = 0; y < H; ++y) {
      const float dy = (float(y) - cy) * iso;
      const float dy2 = dy * dy;
      uint32_t* dstRow = dst + size_t(y) * size_t(W);
      for (int x = 0; x < W; ++x) {
        const float dx = (float(x) - cx) * iso;
        const double dist = double(std::sqrt(dx * dx + dy2));
        const double a = double(fastAtan2f(dy, dx));
        const double cyc = (a * turns + dist * invWidth) * kInvTwoPiD;
        const double frac = cyc - std::floor(cyc);
        dstRow[x] = uint32_t(std::llround(frac * 4294967296.0));
      }
      maybeYieldRow(y);
    }
    cachedSpiralTurns_ = turnsParam;
    cachedSpiralWidth_ = widthParam;
    spiralCacheValid_ = true;
    plasmaRadiusValid_ = false;
  }

  void stepInternal(double dt) {
    const int W = width_;
    const int H = height_;
    const size_t pxCount = size_t(W) * size_t(H);
    const bool parity128 = (W == 128 && H == 64);

    switch (effect_) {
      case EffectId::Ocean: {
        activeGray_ = gray_;
        const double speed = double(params_[0]);
        const double freq = double(params_[1]);
        const double amp = double(params_[2]);
        t_ += (speed / 100.0) * dt;
        if (parity128) {
          for (int y = 0; y < H; ++y) {
            const double yy = double(y) - 32.0;
            for (int x = 0; x < W; ++x) {
              const double v = std::sin(double(x) * (freq / 100.0) + t_) * amp;
              const double v2 = std::sin(double(x) * (freq / 150.0) - t_ * 1.5) * (amp * 0.5);
              const double diff = yy - (v + v2);
              const double val = std::max(0.0, std::min(255.0, diff * 10.0 + 128.0));
              gray_[y * W + x] = float(val);
            }
          }
        } else {
          // Separable precomputation: 800 LUT calls instead of 240,000 per frame (guard-free LUT ptr).
          constexpr double kTwoPi = 6.28318530717958647692;
          const float* lut = sinLut_ ? sinLut_ : sinLut1024();
          const float sx = 128.0f / float(W);
          const float sy = 64.0f / float(H);
          const float k1 = float(freq / 100.0);
          const float k2 = float(freq / 150.0);
          const float tf = float(std::fmod(t_, kTwoPi * 2.0));
          const float ampf = float(amp);
          float* wave = lineScratch_;
          for (int x = 0; x < W; ++x) {
            const float nx = float(x) * sx;
            wave[x] = fastSinRadWithLut(lut, nx * k1 + tf) * ampf +
                      fastSinRadWithLut(lut, nx * k2 - tf * 1.5f) * (ampf * 0.5f);
          }
          const float halfH = float(H) * 0.5f;
          for (int y = 0; y < H; ++y) {
            const float yy = (float(y) - halfH) * sy;
            const float base = yy * 10.0f + 128.0f;
            float* dst = gray_ + size_t(y) * size_t(W);
            for (int x = 0; x < W; ++x) {
              const float v = base - wave[x] * 10.0f;
              dst[x] = (v <= 0.0f) ? 0.0f : ((v >= 255.0f) ? 255.0f : v);
            }
            maybeYieldRow(y);
          }
        }
        break;
      }

      case EffectId::Plasma: {
        activeGray_ = gray_;
        const double speed = double(params_[0]);
        const double scale = double(params_[1]);
        t_ += (speed / 50.0) * dt;
        const double k = scale / 100.0;
        if (parity128) {
          for (int y = 0; y < H; ++y) {
            const double ny = double(y);
            for (int x = 0; x < W; ++x) {
              const double nx = double(x);
              const double v1 = std::sin(nx * k + t_);
              const double v2 = std::sin(ny * k + t_);
              const double v3 = std::sin((nx + ny + t_) * k);
              const double v4 = std::sin(std::sqrt(nx * nx + ny * ny) * k + t_);
              gray_[y * W + x] = float(((v1 + v2 + v3 + v4 + 4.0) / 8.0) * 255.0);
            }
          }
        } else {
          // Separable v1(x), v2(y), angle-addition v3(x,y), and 10.22 fixed-point radial phase cache.
          ensurePlasmaPhaseCache(params_[1]);
          const float* lut = sinLut_ ? sinLut_ : sinLut1024();
          const float* lutStep = sinStepLut_;
          const float s = 128.0f / float(W);
          const float kf = float(k);
          const float tf = float(t_);
          constexpr double kInvTwoPiD = 0.1591549430918953358;
          constexpr float kInvTwoPi = 0.15915494309189535f;
          constexpr float kOutScale = 255.0f / 8.0f;
          const double tCycD = t_ * kInvTwoPiD;
          const double tFracD = tCycD - std::floor(tCycD);
          const float tCyc = float(tCycD);
          const uint32_t t32 = uint32_t(std::llround(tFracD * 4294967296.0));

          float* vx = lineScratch_;
          float* sax = vx + W;
          float* cax = sax + W;
          float* vy = cax + W;
          float* sby = vy + H;
          float* cby = sby + H;

          for (int x = 0; x < W; ++x) {
            const float nkx = (float(x) * s) * kf;
            vx[x] = fastSinCycWithLut(lut, nkx * kInvTwoPi + tCyc) * kOutScale;
            const float axCyc = nkx * kInvTwoPi;
            sax[x] = fastSinCycWithLut(lut, axCyc) * kOutScale;
            cax[x] = fastSinCycWithLut(lut, axCyc + 0.25f) * kOutScale;
          }
          for (int y = 0; y < H; ++y) {
            const float ny = float(y) * s;
            vy[y] = (fastSinCycWithLut(lut, (ny * kf) * kInvTwoPi + tCyc) + 4.0f) * kOutScale;
            const float byCyc = ((ny + tf) * kf) * kInvTwoPi;
            sby[y] = fastSinCycWithLut(lut, byCyc);
            cby[y] = fastSinCycWithLut(lut, byCyc + 0.25f);
          }

          const uint32_t* pBuf = reinterpret_cast<const uint32_t*>(stateBuf_);
          for (int y = 0; y < H; ++y) {
            const float rowBase = vy[y];
            const float sb = sby[y];
            const float cb = cby[y];
            const uint32_t* pRow = pBuf + size_t(y) * size_t(W);
            float* dst = gray_ + size_t(y) * size_t(W);
            for (int x = 0; x < W; ++x) {
              const float v3 = std::fmaf(sax[x], cb, cax[x] * sb);
              const float v4 = fastSinFp10_22(lutStep, pRow[x] + t32);
              dst[x] = std::fmaf(v4, kOutScale, (vx[x] + rowBase) + v3);
            }
            maybeYieldRow(y);
          }
        }
        break;
      }

      case EffectId::Noise: {
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        if (parity128) {
          activeGray_ = gray_;
          const double thresh = double(params_[0]);
          const double flicker = double(params_[1]) / 100.0;
          for (size_t i = 0; i < pxCount; ++i) {
            if (nextRand01(rng_) < flicker) {
              stateBuf_[i] = float(nextRand01(rng_) * 255.0);
            }
            stateBuf_[i] += float((thresh - double(stateBuf_[i])) * 0.1);
            gray_[i] = stateBuf_[i];
          }
        } else {
          // Direct stateBuf_ output avoids 480 KB memcpy; integer 24-bit threshold avoids double casts.
          activeGray_ = stateBuf_;
          const float threshF = float(params_[0]);
          const uint32_t flicker24 = uint32_t(std::lround((double(params_[1]) / 100.0) * 16777216.0));
          for (int y = 0; y < H; ++y) {
            float* row = stateBuf_ + size_t(y) * size_t(W);
            for (int x = 0; x < W; ++x) {
              if ((xorshift32(rng_) >> 8) < flicker24) {
                row[x] = nextRand01f(rng_) * 255.0f;
              }
              row[x] += (threshF - row[x]) * 0.1f;
            }
            maybeYieldRow(y);
          }
        }
        break;
      }

      case EffectId::Rain: {
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        const double density = double(params_[0]);
        const int speedParam = params_[1];
        const int stepY = parity128
                              ? speedParam
                              : std::max(1, int(std::lround(double(speedParam) * (double(H) / 64.0))));
        if (parity128) {
          activeGray_ = gray_;
          for (int x = 0; x < W; ++x) {
            for (int y = H - 1; y >= stepY; --y) {
              stateBuf_[y * W + x] = stateBuf_[(y - stepY) * W + x] * 0.8f;
            }
            for (int y = 0; y < std::min(stepY, H); ++y) {
              stateBuf_[y * W + x] = 0.0f;
            }
            if (nextRand01(rng_) * 100.0 < density) {
              rainDrops_[x] = uint8_t(int(std::floor(nextRand01(rng_) * 5.0)) + 2);
            }
            if (rainDrops_[x] > 0) {
              stateBuf_[x] = 255.0f;
              --rainDrops_[x];
            }
          }
          std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
        } else {
          // Sequential row-major PSRAM shift cuts SPI cache misses by >16x.
          activeGray_ = stateBuf_;
          for (int y = H - 1; y >= stepY; --y) {
            const float* src = stateBuf_ + size_t(y - stepY) * size_t(W);
            float* dst = stateBuf_ + size_t(y) * size_t(W);
            for (int x = 0; x < W; ++x) {
              dst[x] = src[x] * 0.8f;
            }
            maybeYieldRow(y);
          }
          const int topRows = std::min(stepY, H);
          std::memset(stateBuf_, 0, size_t(topRows) * size_t(W) * sizeof(float));
          for (int x = 0; x < W; ++x) {
            if (nextRand01f(rng_) * 100.0f < float(density)) {
              rainDrops_[x] = uint8_t(int(std::floor(nextRand01f(rng_) * 5.0f)) + 2);
            }
            if (rainDrops_[x] > 0) {
              for (int y = 0; y < topRows; ++y) {
                stateBuf_[size_t(y) * size_t(W) + size_t(x)] = 255.0f;
              }
              --rainDrops_[x];
            }
          }
        }
        break;
      }

      case EffectId::Stars: {
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        const double speed = double(params_[0]);
        const int count = std::max(1, std::min(100, params_[1]));
        const double blur = double(params_[2]);
        const float fade = float(1.0 - (blur / 20.0));
        for (size_t i = 0; i < pxCount; ++i) {
          stateBuf_[i] *= fade;
        }
        const double velScale = parity128 ? 1.0 : (double(W) / 128.0);
        for (int i = 0; i < count; ++i) {
          Star& s = stars_[i];
          const double prevX = s.x;
          s.x -= (speed / s.z) * velScale;
          bool wrapped = false;
          if (s.x < 0.0) {
            s.x = double(W);
            s.y = nextRand01(rng_) * double(H);
            s.z = nextRand01(rng_) * 3.0 + 1.0;
            wrapped = true;
          }
          const int ix = int(std::floor(s.x));
          const int iy = int(std::floor(s.y));
          const float lum = float(255.0 / (s.z * 0.5));
          if (parity128) {
            if (ix >= 0 && ix < W && iy >= 0 && iy < H) {
              stateBuf_[iy * W + ix] = lum;
            }
          } else {
            // Native 400x300: crisp parallax spot (2x2 for close stars z<2.2, 1x1 far) and continuous streak.
            const int xStart = wrapped ? ix : std::max(0, ix);
            const int xEnd = wrapped ? ix : std::min(W - 1, int(std::floor(prevX)));
            const int radius = (s.z < 2.2) ? 1 : 0;
            for (int sx = xStart; sx <= xEnd; ++sx) {
              if (sx < 0 || sx >= W) continue;
              for (int dy = 0; dy <= radius; ++dy) {
                const int py = iy + dy;
                if (py >= 0 && py < H) {
                  stateBuf_[py * W + sx] = std::max(stateBuf_[py * W + sx], lum);
                }
              }
            }
          }
        }
        if (parity128) {
          activeGray_ = gray_;
          std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
        } else {
          activeGray_ = stateBuf_;
        }
        break;
      }

      case EffectId::Spiral: {
        activeGray_ = gray_;
        const double speed = double(params_[0]);
        const double turns = double(params_[1]);
        const double widthParam = double(params_[2]);
        ang_ += (speed / 10.0) * (dt / 50.0);
        if (parity128) {
          const double cx = double(W) * 0.5;
          const double cy = double(H) * 0.5;
          for (int y = 0; y < H; ++y) {
            const double dy = double(y) - cy;
            for (int x = 0; x < W; ++x) {
              const double dx = double(x) - cx;
              const double dist = std::sqrt(dx * dx + dy * dy);
              const double a = std::atan2(dy, dx);
              const double val = std::sin(a * turns + dist / widthParam + ang_);
              gray_[y * W + x] = float(((val + 1.0) / 2.0) * 255.0);
            }
          }
        } else {
          // Cache static 10.22 fixed-point polar phase in stateBuf_; animated frames do branch-free lookup.
          constexpr double kTwoPi = 6.28318530717958647692;
          constexpr double kInvTwoPiD = 0.1591549430918953358;
          ang_ = std::fmod(ang_, kTwoPi);
          ensureSpiralBaseCache(params_[1], params_[2]);
          const float* lutStep = sinStepLut_;
          const double angCyc = ang_ * kInvTwoPiD;
          const double angFrac = angCyc - std::floor(angCyc);
          const uint32_t ang32 = uint32_t(std::llround(angFrac * 4294967296.0));
          const uint32_t* pBuf = reinterpret_cast<const uint32_t*>(stateBuf_);
          for (int y = 0; y < H; ++y) {
            const uint32_t* pRow = pBuf + size_t(y) * size_t(W);
            float* dst = gray_ + size_t(y) * size_t(W);
            for (int x = 0; x < W; ++x) {
              const float val = fastSinFp10_22(lutStep, pRow[x] + ang32);
              dst[x] = std::fmaf(val, 127.5f, 127.5f);
            }
            maybeYieldRow(y);
          }
        }
        break;
      }

      case EffectId::Life: {
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        const double speed = double(params_[0]);
        const double regen = double(params_[1]);
        const float glowSub = float(10 - params_[2]);
        lifeAccMs_ += dt;
        if (lifeAccMs_ >= (1000.0 / speed)) {
          lifeAccMs_ = 0.0;
          for (int gy = 0; gy < lifeH_; ++gy) {
            for (int gx = 0; gx < lifeW_; ++gx) {
              const uint8_t alive = lifeCells_[gy * lifeW_ + gx];
              int n = 0;
              for (int dy = -1; dy <= 1; ++dy) {
                const int ny = (gy + dy + lifeH_) % lifeH_;
                for (int dx = -1; dx <= 1; ++dx) {
                  if (dx == 0 && dy == 0) continue;
                  const int nx = (gx + dx + lifeW_) % lifeW_;
                  n += lifeCells_[ny * lifeW_ + nx];
                }
              }
              uint8_t nextVal = 0;
              if (alive && (n == 2 || n == 3)) nextVal = 1;
              else if (!alive && n == 3) nextVal = 1;
              if (nextRand01(rng_) < (regen / 1000.0)) nextVal = 1;
              lifeNext_[gy * lifeW_ + gx] = nextVal;
            }
          }
          std::memcpy(lifeCells_, lifeNext_, size_t(lifeW_) * size_t(lifeH_));
        }

        if (parity128) {
          activeGray_ = gray_;
          for (size_t i = 0; i < pxCount; ++i) {
            stateBuf_[i] = std::max(0.0f, stateBuf_[i] - glowSub);
            if (lifeCells_[i]) stateBuf_[i] = 255.0f;
          }
          std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
        } else {
          // Sequential row-major PSRAM expansion from compact internal-SRAM lifeCells_ grid.
          activeGray_ = stateBuf_;
          for (int py = 0; py < H; ++py) {
            const uint8_t* lifeRow = lifeCells_ + size_t(py / lifeCellPx_) * size_t(lifeW_);
            float* dst = stateBuf_ + size_t(py) * size_t(W);
            for (int gx = 0; gx < lifeW_; ++gx) {
              const int x0 = gx * lifeCellPx_;
              const int x1 = std::min(W, x0 + lifeCellPx_);
              if (lifeRow[gx]) {
                for (int px = x0; px < x1; ++px) {
                  dst[px] = 255.0f;
                }
              } else {
                for (int px = x0; px < x1; ++px) {
                  const float v = dst[px] - glowSub;
                  dst[px] = (v > 0.0f) ? v : 0.0f;
                }
              }
            }
            maybeYieldRow(py);
          }
        }
        break;
      }

      case EffectId::Waveform: {
        plasmaRadiusValid_ = false;
        spiralCacheValid_ = false;
        const double speed = double(params_[0]);
        const double amp = double(params_[1]);
        const double decay = double(params_[2]);
        t_ += speed * dt * 0.001;
        const float decayMul = float(1.0 - (decay / 100.0));
        for (size_t i = 0; i < pxCount; ++i) {
          stateBuf_[i] *= decayMul;
        }
        const double cy = double(H) * 0.5;
        const double sx = parity128 ? 1.0 : (128.0 / double(W));
        const double ampScale = parity128 ? 1.0 : (double(H) / 64.0);
        int lastY = int(cy);
        for (int x = 0; x < W; ++x) {
          const double nx = double(x) * sx;
          const int y = int(std::floor(
              cy + std::sin(nx * 0.1 + t_) * ((amp * 0.5 * ampScale) * std::sin(t_ * 0.5 + nx * 0.05))));
          if (x > 0) {
            const int dx = 1;
            const int dy = std::abs(y - lastY);
            const int sxStep = 1;
            const int syStep = (lastY < y) ? 1 : -1;
            int err = dx - dy;
            int tx = x - 1;
            int ty = lastY;
            while (true) {
              if (tx >= 0 && tx < W && ty >= 0 && ty < H) {
                stateBuf_[ty * W + tx] = 255.0f;
                if (!parity128) {
                  if (ty - 1 >= 0) stateBuf_[(ty - 1) * W + tx] = std::max(stateBuf_[(ty - 1) * W + tx], 175.0f);
                  if (ty + 1 < H) stateBuf_[(ty + 1) * W + tx] = std::max(stateBuf_[(ty + 1) * W + tx], 175.0f);
                }
              }
              if (tx == x && ty == y) break;
              const int e2 = 2 * err;
              if (e2 > -dy) {
                err -= dy;
                tx += sxStep;
              }
              if (e2 < dx) {
                err += dx;
                ty += syStep;
              }
            }
          }
          lastY = y;
        }
        if (parity128) {
          activeGray_ = gray_;
          std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
        } else {
          activeGray_ = stateBuf_;
        }
        break;
      }

      case EffectId::Count:
      default:
        break;
    }
  }

  AllocFn allocFn_ = defaultAlloc;
  FreeFn freeFn_ = defaultFree;
  FreeFn smallFreeFn_ = defaultFree;
  YieldFn yieldFn_ = nullptr;
  void* yieldCtx_ = nullptr;
  float* gray_ = nullptr;
  float* stateBuf_ = nullptr;
  const float* activeGray_ = nullptr;
  uint8_t* lifeCells_ = nullptr;
  uint8_t* lifeNext_ = nullptr;
  uint8_t* rainDrops_ = nullptr;
  float* errScratch_ = nullptr;
  float* lineScratch_ = nullptr;
  float* sinLutBuf_ = nullptr;
  const float* sinLut_ = nullptr;
  const float* sinStepLut_ = nullptr;

  int width_ = 0;
  int height_ = 0;
  int lifeCellPx_ = 1;
  int lifeW_ = 0;
  int lifeH_ = 0;
  bool valid_ = false;
  bool plasmaRadiusValid_ = false;
  int cachedPlasmaScale_ = 0;
  bool spiralCacheValid_ = false;
  int cachedSpiralTurns_ = 0;
  int cachedSpiralWidth_ = 0;

  EffectId effect_ = EffectId::Plasma;
  int params_[3] = {5, 10, 0};
  uint32_t contentEpoch_ = 0;
  uint32_t rng_ = 0xD174E201u;
  double t_ = 0.0;
  double ang_ = 0.0;
  double lifeAccMs_ = 0.0;
  Star stars_[100]{};
};

}  // namespace dither_gallery
