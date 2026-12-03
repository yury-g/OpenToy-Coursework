// SPDX-License-Identifier: MIT
#pragma once

#include "VibesMetadata.h"

#if __has_include("DitherAlgorithms.h")
#include "DitherAlgorithms.h"
#include "DitherEffects.h"
#include "DitherEngine.h"
#elif __has_include("../dg/DitherAlgorithms.h")
#include "../dg/DitherAlgorithms.h"
#include "../dg/DitherEffects.h"
#include "../dg/DitherEngine.h"
#elif __has_include("dg/DitherAlgorithms.h")
#include "dg/DitherAlgorithms.h"
#include "dg/DitherEffects.h"
#include "dg/DitherEngine.h"
#else
#include "../../dither-gallery/engine/DitherAlgorithms.h"
#include "../../dither-gallery/engine/DitherEffects.h"
#include "../../dither-gallery/engine/DitherEngine.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace vibes_app {

// Portable Vibes technique engine reusing dither_gallery::DitherEngine for the
// 8 OLED Dither Browser effects + 9 native 1-px dither kernels, and adding 4
// Vibes-grounded native procedural studies (Moire, Wave Interference,
// Lissajous, and Lenticular view-interlacing model) evaluated at native pixels.
class VibesEngine {
 public:
  using AllocFn = dither_gallery::DitherEffectEngine::AllocFn;
  using FreeFn = dither_gallery::DitherEffectEngine::FreeFn;
  using YieldFn = dither_gallery::YieldFn;

  static constexpr size_t kGallerySceneCount = size_t(dither_gallery::EffectId::Count);
  static constexpr size_t kMoireIndex = 8;
  static constexpr size_t kWaveInterfIndex = 9;
  static constexpr size_t kLissajousIndex = 10;
  static constexpr size_t kLenticularIndex = 11;

  ~VibesEngine() { release(); }

  bool init(int width,
            int height,
            uint32_t seed = 0x561B3501u,
            AllocFn allocFn = dither_gallery::DitherEffectEngine::defaultAlloc,
            FreeFn freeFn = dither_gallery::DitherEffectEngine::defaultFree,
            YieldFn yieldFn = nullptr,
            void* yieldCtx = nullptr,
            dither_gallery::DitherEngine* externalGallery = nullptr) {
    release();
    if (width <= 0 || height <= 0 || !allocFn || !freeFn) {
      return false;
    }
    allocFn_ = allocFn;
    freeFn_ = freeFn;
    yieldFn_ = yieldFn;
    yieldCtx_ = yieldCtx;
    seed_ = (seed != 0u) ? seed : 0x561B3501u;
    customRng_ = seed_;

    if (externalGallery != nullptr) {
      if (!externalGallery->valid() || externalGallery->width() != width ||
          externalGallery->height() != height) {
        return false;
      }
      galleryPtr_ = externalGallery;
      usingExternalGallery_ = true;
    } else {
      galleryPtr_ = &ownedGallery_;
      usingExternalGallery_ = false;
      if (!ownedGallery_.init(width, height, seed_, allocFn, freeFn, yieldFn, yieldCtx)) {
        return false;
      }
    }

    const size_t pxCount = size_t(width) * size_t(height);
    customGray_ = static_cast<float*>(allocFn(pxCount * sizeof(float)));
    if (!customGray_) {
      if (!usingExternalGallery_) {
        ownedGallery_.release();
      }
      galleryPtr_ = &ownedGallery_;
      usingExternalGallery_ = false;
      return false;
    }
    std::memset(customGray_, 0, pxCount * sizeof(float));

    sinLut_ = dither_gallery::sinLut1024();
    width_ = width;
    height_ = height;
    valid_ = true;
    isPlaying_ = true;
    algo_ = dither_gallery::AlgorithmId::Bayer4;
    selectScene(0, true, true);
    return true;
  }

  void release() {
    if (!usingExternalGallery_) {
      ownedGallery_.release();
    }
    galleryPtr_ = &ownedGallery_;
    usingExternalGallery_ = false;
    if (customGray_ && freeFn_) {
      freeFn_(customGray_);
    }
    customGray_ = nullptr;
    width_ = 0;
    height_ = 0;
    valid_ = false;
  }

  bool valid() const { return valid_ && galleryPtr_ && galleryPtr_->valid(); }
  int width() const { return width_; }
  int height() const { return height_; }
  size_t sceneCount() const { return catalog::kSceneCount; }
  size_t sceneIndex() const { return sceneIdx_; }
  dither_gallery::AlgorithmId algorithm() const { return algo_; }
  size_t algorithmIndex() const { return size_t(algo_); }
  bool isPlaying() const { return isPlaying_; }
  uint32_t frameCounter() const { return frameCounter_; }
  uint32_t contentEpoch() const {
    return isGalleryScene() ? galleryPtr_->effects().contentEpoch() : customContentEpoch_;
  }
  uint32_t ditherRenderCount() const {
    return galleryPtr_->ditherRenderCount() + customDitherCount_;
  }

  const float* grayBuffer() const {
    if (!valid()) return nullptr;
    return isGalleryScene() ? galleryPtr_->effects().gray() : customGray_;
  }

  void selectScene(size_t idx, bool resetParamsToDefault = true, bool runInit = true) {
    if (!valid()) return;
    const size_t clamped = (idx < catalog::kSceneCount) ? idx : 0u;
    const bool wasGallery = isGalleryScene();
    sceneIdx_ = clamped;
    const bool nowGallery = isGalleryScene();

    if (wasGallery != nowGallery) {
      galleryPtr_->invalidateBinaryCache();
      customBinaryDirty_ = true;
    }

    if (nowGallery) {
      const auto effId = dither_gallery::EffectId(clamped);
      galleryPtr_->selectEffect(effId, resetParamsToDefault, runInit);
      galleryPtr_->selectAlgorithm(algo_);
      if (isPlaying_) galleryPtr_->play();
      else galleryPtr_->pause();
    } else {
      if (resetParamsToDefault) {
        resetParams();
      }
      if (runInit) {
        initCustomSceneState();
      }
      customBinaryDirty_ = true;
    }
  }

  void cycleScene(int delta) {
    const int n = int(catalog::kSceneCount);
    const int next = (int(sceneIdx_) + delta % n + n) % n;
    selectScene(size_t(next), true, true);
  }

  void selectAlgorithm(dither_gallery::AlgorithmId algo) {
    const int idx =
        (int(algo) >= 0 && int(algo) < int(dither_gallery::AlgorithmId::Count)) ? int(algo) : 0;
    const auto next = dither_gallery::AlgorithmId(idx);
    if (algo_ != next) {
      algo_ = next;
      galleryPtr_->selectAlgorithm(algo_);
      customBinaryDirty_ = true;
    }
  }

  void cycleAlgorithm(int delta) {
    const int n = int(dither_gallery::AlgorithmId::Count);
    const int next = (int(algo_) + delta % n + n) % n;
    selectAlgorithm(dither_gallery::AlgorithmId(next));
  }

  uint8_t paramCount() const { return catalog::sceneMeta(sceneIdx_).paramCount; }

  int getParam(uint8_t idx) const {
    if (isGalleryScene()) {
      return galleryPtr_->getParam(idx);
    }
    const auto& meta = catalog::sceneMeta(sceneIdx_);
    if (idx >= meta.paramCount) return 0;
    return customParams_[idx];
  }

  void setParam(uint8_t idx, int value) {
    const auto& meta = catalog::sceneMeta(sceneIdx_);
    if (idx >= meta.paramCount) return;
    const auto& pd = meta.params[idx];
    const int clamped = std::max(pd.minVal, std::min(pd.maxVal, value));
    if (isGalleryScene()) {
      const bool changed = (galleryPtr_->getParam(idx) != clamped);
      galleryPtr_->setParam(idx, clamped);
      if (changed && !isPlaying_ &&
          (galleryPtr_->effect() == dither_gallery::EffectId::Ocean ||
           galleryPtr_->effect() == dither_gallery::EffectId::Plasma ||
           galleryPtr_->effect() == dither_gallery::EffectId::Spiral)) {
        galleryPtr_->effects().stepExact(0);
      }
    } else if (customParams_[idx] != clamped) {
      customParams_[idx] = clamped;
      evaluateCustomScene(0.0);
      customBinaryDirty_ = true;
    }
  }

  void adjustParam(uint8_t idx, int delta) { setParam(idx, getParam(idx) + delta); }

  void resetParams() {
    if (isGalleryScene()) {
      galleryPtr_->resetParams();
      return;
    }
    const auto& meta = catalog::sceneMeta(sceneIdx_);
    for (uint8_t i = 0; i < 3; ++i) {
      customParams_[i] = (i < meta.paramCount) ? meta.params[i].defaultVal : 0;
    }
    initCustomSceneState();
    customBinaryDirty_ = true;
  }

  void randomize() {
    if (!valid()) return;
    if (isGalleryScene()) {
      galleryPtr_->randomize();
      isPlaying_ = galleryPtr_->isPlaying();
      return;
    }
    const auto& meta = catalog::sceneMeta(sceneIdx_);
    for (uint8_t i = 0; i < meta.paramCount; ++i) {
      const auto& pd = meta.params[i];
      const int range = pd.maxVal - pd.minVal;
      const int v = pd.minVal + int(std::floor(dither_gallery::nextRand01(customRng_) * double(range + 1)));
      customParams_[i] = std::max(pd.minVal, std::min(pd.maxVal, v));
    }
    isPlaying_ = true;
    initCustomSceneState();
    customBinaryDirty_ = true;
  }

  void play() {
    isPlaying_ = true;
    galleryPtr_->play();
  }

  void pause() {
    isPlaying_ = false;
    galleryPtr_->pause();
  }

  void togglePlay() {
    if (isPlaying_) pause();
    else play();
  }

  void step(uint32_t dtMs) {
    if (!valid() || !isPlaying_) return;
    const uint32_t clamped = std::min<uint32_t>(dtMs, dither_gallery::kMaxStepMs);
    if (isGalleryScene()) {
      galleryPtr_->step(clamped);
    } else {
      evaluateCustomScene(double(clamped));
    }
    ++frameCounter_;
  }

  void renderBinary(uint8_t* out01) {
    if (!valid() || !out01) return;
    if (isGalleryScene()) {
      galleryPtr_->renderBinary(out01);
      return;
    }
    uint8_t* scratch = galleryPtr_->binaryScratch();
    if (!scratch) return;
    const bool needsReDither =
        customBinaryDirty_ || (customRenderedEpoch_ != customContentEpoch_) ||
        (customRenderedAlgo_ != algo_);
    if (needsReDither) {
      const bool parityExact = (width_ == 128 && height_ == 64);
      dither_gallery::applyAlgorithm(algo_,
                                     customGray_,
                                     scratch,
                                     width_,
                                     height_,
                                     customRng_,
                                     galleryPtr_->effects().errScratch(),
                                     parityExact,
                                     yieldFn_,
                                     yieldCtx_);
      customBinaryDirty_ = false;
      customRenderedEpoch_ = customContentEpoch_;
      customRenderedAlgo_ = algo_;
      ++customDitherCount_;
      galleryPtr_->invalidateBinaryCache();
    }
    if (out01 != scratch) {
      std::memcpy(out01, scratch, size_t(width_) * size_t(height_));
    }
  }

  dither_gallery::DitherEngine& galleryEngine() { return *galleryPtr_; }
  const dither_gallery::DitherEngine& galleryEngine() const { return *galleryPtr_; }
  bool usingExternalGallery() const { return usingExternalGallery_; }

 private:
  bool isGalleryScene() const { return sceneIdx_ < kGallerySceneCount; }

  void maybeYieldRow(int y) const {
    if (yieldFn_ && ((y & 63) == 63)) {
      yieldFn_(yieldCtx_);
    }
  }

  void initCustomSceneState() {
    customPhase_ = 0.0;
    evaluateCustomScene(0.0);
  }

  void plotSoftDisk(int cx, int cy, float radius, float brightness) {
    const int r = int(std::ceil(radius));
    const int y0 = std::max(0, cy - r);
    const int y1 = std::min(height_ - 1, cy + r);
    const int x0 = std::max(0, cx - r);
    const int x1 = std::min(width_ - 1, cx + r);
    const float r2 = radius * radius;
    for (int y = y0; y <= y1; ++y) {
      const float dy = float(y - cy);
      float* row = customGray_ + size_t(y) * size_t(width_);
      for (int x = x0; x <= x1; ++x) {
        const float dx = float(x - cx);
        const float d2 = dx * dx + dy * dy;
        if (d2 <= r2) {
          const float w = 1.0f - (std::sqrt(d2) / std::max(0.5f, radius));
          const float v = std::min(255.0f, brightness * (0.45f + 0.55f * w));
          if (v > row[x]) row[x] = v;
        }
      }
    }
  }

  void drawSegment(float x0, float y0, float x1, float y1, float thickness, float brightness) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float dist = std::sqrt(dx * dx + dy * dy);
    const int steps = std::max(1, int(std::ceil(dist)));
    for (int s = 0; s <= steps; ++s) {
      const float u = float(s) / float(steps);
      plotSoftDisk(int(std::lround(x0 + dx * u)), int(std::lround(y0 + dy * u)), thickness, brightness);
    }
  }

  // Evaluates conceptual View A or View B grayscale artwork at normalized pixel coords.
  static float sampleLenticularViewA(float nx, float ny) {
    // View A: Left-pointing bold chevron + diagonal hatch field
    const float dx = nx - 0.5f;
    const float dy = ny - 0.5f;
    const bool arrowShaft = (std::fabs(dy) < 0.08f && dx > -0.10f && dx < 0.30f);
    const bool arrowHead = (dx <= -0.02f && dx >= -0.32f && std::fabs(dy) <= (dx + 0.32f) * 0.95f);
    if (arrowShaft || arrowHead) return 245.0f;
    const float stripe = std::fmod((nx + ny) * 14.0f, 1.0f);
    return (stripe < 0.45f) ? 90.0f : 28.0f;
  }

  static float sampleLenticularViewB(float nx, float ny) {
    // View B: Right-pointing chevron + ring target + counter-diagonal hatch
    const float dx = nx - 0.5f;
    const float dy = ny - 0.5f;
    const bool arrowShaft = (std::fabs(dy) < 0.08f && dx > -0.30f && dx < 0.10f);
    const bool arrowHead = (dx >= 0.02f && dx <= 0.32f && std::fabs(dy) <= (0.32f - dx) * 0.95f);
    const float rad = std::sqrt(dx * dx + dy * dy);
    const bool ring = (rad > 0.34f && rad < 0.41f);
    if (arrowShaft || arrowHead || ring) return 245.0f;
    const float stripe = std::fmod((nx - ny + 2.0f) * 14.0f, 1.0f);
    return (stripe < 0.45f) ? 105.0f : 22.0f;
  }

  void evaluateCustomScene(double dtMs) {
    if (!valid_ || !customGray_) return;
    constexpr double kTwoPi = 6.28318530717958647692;
    constexpr double kWrapCycle = kTwoPi * 32.0;
    const int W = width_;
    const int H = height_;
    const float* lut = sinLut_ ? sinLut_ : dither_gallery::sinLut1024();

    switch (sceneIdx_) {
      case kMoireIndex: {
        const float pitch = float(std::max(4, customParams_[0]));
        const float angleDeg = float(customParams_[1]);
        const float speed = float(customParams_[2]);
        customPhase_ = std::fmod(customPhase_ + (double(speed) * 0.0022) * dtMs, kWrapCycle);

        const float rad = angleDeg * (3.14159265f / 180.0f);
        const float ca = std::cos(rad);
        const float sa = std::sin(rad);
        const float scaleIso = 300.0f / float(std::max(1, H));
        const float k1 = float(kTwoPi) / (pitch * scaleIso);
        const float k2 = float(kTwoPi) / ((pitch + 0.65f) * scaleIso);
        const float phase = float(customPhase_);
        const float cx = float(W) * 0.5f;
        const float cy = float(H) * 0.5f;

        for (int y = 0; y < H; ++y) {
          const float dy = float(y) - cy;
          float* row = customGray_ + size_t(y) * size_t(W);
          for (int x = 0; x < W; ++x) {
            const float dx = float(x) - cx;
            const float g1 = 0.5f + 0.5f * dither_gallery::fastSinRadWithLut(lut, dx * k1);
            const float rot = dx * ca + dy * sa;
            const float g2 = 0.5f + 0.5f * dither_gallery::fastSinRadWithLut(lut, rot * k2 + phase);
            const float prod = g1 * g2;
            row[x] = prod * 255.0f;
          }
          maybeYieldRow(y);
        }
        break;
      }

      case kWaveInterfIndex: {
        const float freq = float(customParams_[0]) * 0.042f;
        const float sep = float(customParams_[1]) * (float(W) / 400.0f);
        const float speed = float(customParams_[2]);
        customPhase_ = std::fmod(customPhase_ + (double(speed) * 0.004) * dtMs, kWrapCycle);

        const float cx1 = float(W) * 0.5f - sep * 0.5f;
        const float cx2 = float(W) * 0.5f + sep * 0.5f;
        const float cy = float(H) * 0.5f;
        const float iso = 300.0f / float(std::max(1, H));
        const float phase = float(customPhase_);

        for (int y = 0; y < H; ++y) {
          const float dy = (float(y) - cy) * iso;
          const float dy2 = dy * dy;
          float* row = customGray_ + size_t(y) * size_t(W);
          for (int x = 0; x < W; ++x) {
            const float dx1 = (float(x) - cx1) * iso;
            const float dx2 = (float(x) - cx2) * iso;
            const float d1 = std::sqrt(dx1 * dx1 + dy2);
            const float d2 = std::sqrt(dx2 * dx2 + dy2);
            const float v1 = dither_gallery::fastSinRadWithLut(lut, d1 * freq - phase);
            const float v2 = dither_gallery::fastSinRadWithLut(lut, d2 * freq - phase);
            row[x] = ((v1 + v2) * 0.25f + 0.5f) * 255.0f;
          }
          maybeYieldRow(y);
        }
        break;
      }

      case kLissajousIndex: {
        const float fx = float(customParams_[0]);
        const float fy = float(customParams_[1]);
        const float damp = float(customParams_[2]) * 0.0035f;
        customPhase_ = std::fmod(customPhase_ + 0.0014 * dtMs, kWrapCycle);

        std::memset(customGray_, 0, size_t(W) * size_t(H) * sizeof(float));
        const float cx = float(W) * 0.5f;
        const float cy = float(H) * 0.5f;
        const float rx = float(W) * 0.40f;
        const float ry = float(H) * 0.39f;
        const float thickness = std::max(1.2f, float(std::min(W, H)) / 120.0f);
        const float phase = float(customPhase_);

        constexpr int kSegments = 480;
        const float maxS = 8.0f * float(kTwoPi);
        float prevX = 0.0f;
        float prevY = 0.0f;
        for (int i = 0; i <= kSegments; ++i) {
          const float s = (float(i) / float(kSegments)) * maxS;
          const float env = std::exp(-damp * s);
          const float px = cx + dither_gallery::fastSinRadWithLut(lut, fx * s + phase) * rx * env;
          const float py = cy + dither_gallery::fastSinRadWithLut(lut, fy * s) * ry * env;
          if (i > 0) {
            drawSegment(prevX, prevY, px, py, thickness, 250.0f);
          }
          prevX = px;
          prevY = py;
        }
        break;
      }

      case kLenticularIndex:
      default: {
        const int mixPct = customParams_[0];
        const int pitchPx = std::max(2, customParams_[1]);
        const int mode = customParams_[2];
        // Advance phase when playing (dtMs > 0) so Mode 0 and Mode 2 visibly scan views
        // around the user-controlled mixPct base, while pausing freezes customPhase_.
        customPhase_ = std::fmod(customPhase_ + 0.0018 * dtMs, kWrapCycle);
        const float* lut = sinLut_ ? sinLut_ : dither_gallery::sinLut1024();
        const float scanOffset =
            0.38f * dither_gallery::fastSinRadWithLut(lut, float(customPhase_));
        const float effectiveMix = std::max(
            0.0f, std::min(1.0f, (float(mixPct) / 100.0f) + scanOffset));
        const float invW = 1.0f / float(std::max(1, W));
        const float invH = 1.0f / float(std::max(1, H));

        for (int y = 0; y < H; ++y) {
          const float ny = float(y) * invH;
          float* row = customGray_ + size_t(y) * size_t(W);
          for (int x = 0; x < W; ++x) {
            const float nx = float(x) * invW;
            const float aVal = sampleLenticularViewA(nx, ny);
            const float bVal = sampleLenticularViewB(nx, ny);
            float outVal = 0.0f;

            if (mode == 0) {
              // Mode 0: Conceptual Normalized View Selector (NOT optical lens-sheet refraction).
              if (effectiveMix < 0.42f) {
                outVal = aVal;
              } else if (effectiveMix > 0.58f) {
                outVal = bVal;
              } else {
                const float blend = (effectiveMix - 0.42f) / 0.16f;
                outVal = aVal * (1.0f - blend) + bVal * blend;
              }
            } else if (mode == 1) {
              // Mode 1: Interlaced Print Prep using exact midpoint split so even/odd pitches
              // maintain exact integer period pitchPx (no floor(pitch/2) period shrinkage).
              const int phaseX = x % pitchPx;
              const bool isViewA = (phaseX * 2) < pitchPx;
              outVal = isViewA ? aVal : bVal;
            } else {
              // Mode 2: Opaque Slit / Parallax Barrier Grid (occlusion rather than refraction).
              const int shift = int(std::lround(effectiveMix * float(pitchPx)));
              const int cellX = (x + shift) % pitchPx;
              const int slitW = std::max(1, pitchPx / 3);
              if (cellX < slitW) {
                const int phaseX = x % pitchPx;
                const bool isViewA = (phaseX * 2) < pitchPx;
                outVal = isViewA ? aVal : bVal;
              } else {
                outVal = 10.0f;  // Opaque black barrier strip
              }
            }
            row[x] = outVal;
          }
          maybeYieldRow(y);
        }
        break;
      }
    }

    ++customContentEpoch_;
  }

  dither_gallery::DitherEngine ownedGallery_{};
  dither_gallery::DitherEngine* galleryPtr_ = &ownedGallery_;
  bool usingExternalGallery_ = false;
  AllocFn allocFn_ = dither_gallery::DitherEffectEngine::defaultAlloc;
  FreeFn freeFn_ = dither_gallery::DitherEffectEngine::defaultFree;
  YieldFn yieldFn_ = nullptr;
  void* yieldCtx_ = nullptr;
  const float* sinLut_ = nullptr;

  float* customGray_ = nullptr;
  int width_ = 0;
  int height_ = 0;
  bool valid_ = false;
  bool isPlaying_ = true;

  size_t sceneIdx_ = 0;
  dither_gallery::AlgorithmId algo_ = dither_gallery::AlgorithmId::Bayer4;
  int customParams_[3] = {0, 0, 0};
  double customPhase_ = 0.0;

  uint32_t seed_ = 0x561B3501u;
  uint32_t customRng_ = 0x561B3501u;
  uint32_t frameCounter_ = 0;
  uint32_t customContentEpoch_ = 1;
  uint32_t customRenderedEpoch_ = 0;
  dither_gallery::AlgorithmId customRenderedAlgo_ = dither_gallery::AlgorithmId::Bayer4;
  bool customBinaryDirty_ = true;
  uint32_t customDitherCount_ = 0;
};

}  // namespace vibes_app
