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
            FreeFn freeFn = defaultFree) {
    release();
    if (width <= 0 || height <= 0 || !allocFn || !freeFn) {
      return false;
    }
    allocFn_ = allocFn;
    freeFn_ = freeFn;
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

    gray_ = static_cast<float*>(allocFn_(pxCount * sizeof(float)));
    stateBuf_ = static_cast<float*>(allocFn_(pxCount * sizeof(float)));
    lifeCells_ = static_cast<uint8_t*>(allocFn_(lifeCount));
    lifeNext_ = static_cast<uint8_t*>(allocFn_(lifeCount));
    rainDrops_ = static_cast<uint8_t*>(allocFn_(size_t(width_)));
    errScratch_ = static_cast<float*>(allocFn_(size_t(width_) * 3u * sizeof(float)));

    if (!gray_ || !stateBuf_ || !lifeCells_ || !lifeNext_ || !rainDrops_ || !errScratch_) {
      release();
      return false;
    }
    valid_ = true;
    selectEffect(EffectId::Plasma, true);
    return true;
  }

  void release() {
    if (freeFn_) {
      if (gray_) freeFn_(gray_);
      if (stateBuf_) freeFn_(stateBuf_);
      if (lifeCells_) freeFn_(lifeCells_);
      if (lifeNext_) freeFn_(lifeNext_);
      if (rainDrops_) freeFn_(rainDrops_);
      if (errScratch_) freeFn_(errScratch_);
    }
    gray_ = nullptr;
    stateBuf_ = nullptr;
    lifeCells_ = nullptr;
    lifeNext_ = nullptr;
    rainDrops_ = nullptr;
    errScratch_ = nullptr;
    width_ = 0;
    height_ = 0;
    lifeW_ = 0;
    lifeH_ = 0;
    valid_ = false;
  }

  bool valid() const { return valid_; }
  int width() const { return width_; }
  int height() const { return height_; }
  int lifeWidth() const { return lifeW_; }
  int lifeHeight() const { return lifeH_; }
  EffectId effect() const { return effect_; }
  float* errScratch() { return errScratch_; }
  const float* gray() const { return gray_; }
  uint32_t& rng() { return rng_; }

  void selectEffect(EffectId eff, bool resetParamsToDefault = true) {
    const int idx = (int(eff) >= 0 && int(eff) < int(EffectId::Count)) ? int(eff) : 0;
    effect_ = EffectId(idx);
    if (resetParamsToDefault) {
      resetParams();
    }
    initEffectState();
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
    params_[idx] = std::max(pd.minVal, std::min(pd.maxVal, value));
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
    lifeAccMs_ = 0.0;
  }

  void seedLifeCell(int gx, int gy, bool alive) {
    if (!valid_ || gx < 0 || gx >= lifeW_ || gy < 0 || gy >= lifeH_) return;
    lifeCells_[size_t(gy) * size_t(lifeW_) + size_t(gx)] = alive ? 1u : 0u;
  }

  // Exact dt step (used for 128x64 JS parity checks).
  void stepExact(uint32_t dtMs) {
    if (!valid_) return;
    stepInternal(double(dtMs));
  }

  // Clamped dt step (prevents huge catch-up after pause or app suspension).
  void stepClamped(uint32_t dtMs) {
    if (!valid_) return;
    const uint32_t clamped = std::min<uint32_t>(dtMs, kMaxStepMs);
    stepInternal(double(clamped));
  }

  void initEffectState() {
    if (!valid_) return;
    const size_t pxCount = size_t(width_) * size_t(height_);
    t_ = 0.0;
    ang_ = 0.0;
    lifeAccMs_ = 0.0;

    switch (effect_) {
      case EffectId::Ocean:
      case EffectId::Plasma:
      case EffectId::Spiral:
        break;
      case EffectId::Noise:
        for (size_t i = 0; i < pxCount; ++i) stateBuf_[i] = 128.0f;
        break;
      case EffectId::Rain:
        std::memset(rainDrops_, 0, size_t(width_));
        std::memset(stateBuf_, 0, pxCount * sizeof(float));
        break;
      case EffectId::Stars:
        for (int i = 0; i < 100; ++i) {
          stars_[i].x = nextRand01(rng_) * double(width_);
          stars_[i].y = nextRand01(rng_) * double(height_);
          stars_[i].z = nextRand01(rng_) * 3.0 + 1.0;
        }
        std::memset(stateBuf_, 0, pxCount * sizeof(float));
        break;
      case EffectId::Life: {
        const size_t lifeCount = size_t(lifeW_) * size_t(lifeH_);
        for (size_t i = 0; i < lifeCount; ++i) {
          lifeCells_[i] = (nextRand01(rng_) < 0.2) ? 1u : 0u;
        }
        std::memset(stateBuf_, 0, pxCount * sizeof(float));
        break;
      }
      case EffectId::Waveform:
        std::memset(stateBuf_, 0, pxCount * sizeof(float));
        break;
      case EffectId::Count:
      default:
        break;
    }
    // Render one initial frame so paused or freshly switched effects are immediately visible.
    std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
    if (effect_ == EffectId::Ocean || effect_ == EffectId::Plasma || effect_ == EffectId::Spiral) {
      stepInternal(0.0);
    }
  }

 private:
  void stepInternal(double dt) {
    const int W = width_;
    const int H = height_;
    const size_t pxCount = size_t(W) * size_t(H);
    const bool parity128 = (W == 128 && H == 64);

    switch (effect_) {
      case EffectId::Ocean: {
        const double speed = double(params_[0]);
        const double freq = double(params_[1]);
        const double amp = double(params_[2]);
        t_ += (speed / 100.0) * dt;
        const double sx = parity128 ? 1.0 : (128.0 / double(W));
        const double sy = parity128 ? 1.0 : (64.0 / double(H));
        for (int y = 0; y < H; ++y) {
          const double yy = (double(y) - double(H) * 0.5) * sy;
          for (int x = 0; x < W; ++x) {
            const double nx = double(x) * sx;
            const double v = std::sin(nx * (freq / 100.0) + t_) * amp;
            const double v2 = std::sin(nx * (freq / 150.0) - t_ * 1.5) * (amp * 0.5);
            const double diff = yy - (v + v2);
            const double val = std::max(0.0, std::min(255.0, diff * 10.0 + 128.0));
            gray_[y * W + x] = float(val);
          }
        }
        break;
      }

      case EffectId::Plasma: {
        const double speed = double(params_[0]);
        const double scale = double(params_[1]);
        t_ += (speed / 50.0) * dt;
        // Isotropic scaling preserves radial circular rings on 400x300 (4:3) while matching 128-wide spatial density.
        const double s = parity128 ? 1.0 : (128.0 / double(W));
        const double k = scale / 100.0;
        for (int y = 0; y < H; ++y) {
          const double ny = double(y) * s;
          for (int x = 0; x < W; ++x) {
            const double nx = double(x) * s;
            const double v1 = std::sin(nx * k + t_);
            const double v2 = std::sin(ny * k + t_);
            const double v3 = std::sin((nx + ny + t_) * k);
            const double v4 = std::sin(std::sqrt(nx * nx + ny * ny) * k + t_);
            gray_[y * W + x] = float(((v1 + v2 + v3 + v4 + 4.0) / 8.0) * 255.0);
          }
        }
        break;
      }

      case EffectId::Noise: {
        const double thresh = double(params_[0]);
        const double flicker = double(params_[1]) / 100.0;
        for (size_t i = 0; i < pxCount; ++i) {
          if (nextRand01(rng_) < flicker) {
            stateBuf_[i] = float(nextRand01(rng_) * 255.0);
          }
          stateBuf_[i] += float((thresh - double(stateBuf_[i])) * 0.1);
          gray_[i] = stateBuf_[i];
        }
        break;
      }

      case EffectId::Rain: {
        const double density = double(params_[0]);
        const int speedParam = params_[1];
        const int stepY = parity128
                              ? speedParam
                              : std::max(1, int(std::lround(double(speedParam) * (double(H) / 64.0))));
        for (int x = 0; x < W; ++x) {
          // Shift down in-place from bottom up: equivalent to reading previous frame temp buffer.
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
            const int fillRows = parity128 ? 1 : std::min(stepY, H);
            for (int y = 0; y < fillRows; ++y) {
              stateBuf_[y * W + x] = 255.0f;
            }
            --rainDrops_[x];
          }
        }
        std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
        break;
      }

      case EffectId::Stars: {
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
            // Native 400x300: draw crisp parallax spot (2x2 for close stars z<2.2, 1x1 far) and continuous streak.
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
        std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
        break;
      }

      case EffectId::Spiral: {
        const double speed = double(params_[0]);
        const double turns = double(params_[1]);
        const double widthParam = double(params_[2]);
        ang_ += (speed / 10.0) * (dt / 50.0);
        const double cx = double(W) * 0.5;
        const double cy = double(H) * 0.5;
        // Isotropic normalization keeps spiral circular on 400x300 while preserving arm ring spacing.
        const double iso = parity128 ? 1.0 : (64.0 / double(H));
        for (int y = 0; y < H; ++y) {
          const double dy = (double(y) - cy) * iso;
          for (int x = 0; x < W; ++x) {
            const double dx = (double(x) - cx) * iso;
            const double dist = std::sqrt(dx * dx + dy * dy);
            const double a = std::atan2(dy, dx);
            const double val = std::sin(a * turns + dist / widthParam + ang_);
            gray_[y * W + x] = float(((val + 1.0) / 2.0) * 255.0);
          }
        }
        break;
      }

      case EffectId::Life: {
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
          for (size_t i = 0; i < pxCount; ++i) {
            stateBuf_[i] = std::max(0.0f, stateBuf_[i] - glowSub);
            if (lifeCells_[i]) stateBuf_[i] = 255.0f;
          }
        } else {
          for (int gy = 0; gy < lifeH_; ++gy) {
            for (int gx = 0; gx < lifeW_; ++gx) {
              const bool alive = lifeCells_[gy * lifeW_ + gx] != 0;
              const int y0 = gy * lifeCellPx_;
              const int x0 = gx * lifeCellPx_;
              const int y1 = std::min(H, y0 + lifeCellPx_);
              const int x1 = std::min(W, x0 + lifeCellPx_);
              for (int py = y0; py < y1; ++py) {
                for (int px = x0; px < x1; ++px) {
                  const size_t idx = size_t(py) * size_t(W) + size_t(px);
                  stateBuf_[idx] = alive ? 255.0f : std::max(0.0f, stateBuf_[idx] - glowSub);
                }
              }
            }
          }
        }
        std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
        break;
      }

      case EffectId::Waveform: {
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
                  // Native 400x300: 1-px vertical phosphor shoulder for readable dither ribbon.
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
        std::memcpy(gray_, stateBuf_, pxCount * sizeof(float));
        break;
      }

      case EffectId::Count:
      default:
        break;
    }
  }

  AllocFn allocFn_ = defaultAlloc;
  FreeFn freeFn_ = defaultFree;
  float* gray_ = nullptr;
  float* stateBuf_ = nullptr;
  uint8_t* lifeCells_ = nullptr;
  uint8_t* lifeNext_ = nullptr;
  uint8_t* rainDrops_ = nullptr;
  float* errScratch_ = nullptr;

  int width_ = 0;
  int height_ = 0;
  int lifeCellPx_ = 1;
  int lifeW_ = 0;
  int lifeH_ = 0;
  bool valid_ = false;

  EffectId effect_ = EffectId::Plasma;
  int params_[3] = {5, 10, 0};
  uint32_t rng_ = 0xD174E201u;
  double t_ = 0.0;
  double ang_ = 0.0;
  double lifeAccMs_ = 0.0;
  Star stars_[100]{};
};

}  // namespace dither_gallery
