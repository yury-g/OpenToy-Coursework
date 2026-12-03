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
  using ClockUsFn = dither_gallery::ClockUsFn;

  static constexpr size_t kGallerySceneCount = size_t(dither_gallery::EffectId::Count);
  static constexpr size_t kMoireIndex = 8;
  static constexpr size_t kWaveInterfIndex = 9;
  static constexpr size_t kLissajousIndex = 10;
  static constexpr size_t kLenticularIndex = 11;

  static bool sceneUsesLenticularMode1(size_t sceneIndex, const int* params) {
    return (sceneIndex == kLenticularIndex) && (params != nullptr) && (params[2] == 1);
  }

  ~VibesEngine() { release(); }

  bool init(int width,
            int height,
            uint32_t seed = 0x561B3501u,
            AllocFn allocFn = dither_gallery::DitherEffectEngine::defaultAlloc,
            FreeFn freeFn = dither_gallery::DitherEffectEngine::defaultFree,
            YieldFn yieldFn = nullptr,
            void* yieldCtx = nullptr,
            dither_gallery::DitherEngine* externalGallery = nullptr,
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
      if (!ownedGallery_.init(width, height, seed_, allocFn, freeFn, yieldFn, yieldCtx, smallAllocFn, smallFreeFn)) {
        return false;
      }
    }

    const size_t pxCount = size_t(width) * size_t(height);
    customGray_ = static_cast<float*>(allocFn(pxCount * sizeof(float)));
    rowScratch_ = static_cast<float*>(sAlloc(size_t(width) * sizeof(float)));
    colScratch_ = static_cast<uint8_t*>(sAlloc(size_t(width)));
    lenticularCache_ = static_cast<uint8_t*>(allocFn(pxCount));
    const size_t waveHalfCount = size_t(width + 1) * size_t(height / 2 + 1);
    waveHalfPhase_ = static_cast<uint16_t*>(allocFn(waveHalfCount * sizeof(uint16_t)));
    if (!customGray_ || !rowScratch_ || !colScratch_ || !lenticularCache_ || !waveHalfPhase_) {
      if (customGray_) freeFn(customGray_);
      if (rowScratch_) smallFreeFn_(rowScratch_);
      if (colScratch_) smallFreeFn_(colScratch_);
      if (lenticularCache_) freeFn(lenticularCache_);
      if (waveHalfPhase_) freeFn(waveHalfPhase_);
      customGray_ = nullptr;
      rowScratch_ = nullptr;
      colScratch_ = nullptr;
      lenticularCache_ = nullptr;
      waveHalfPhase_ = nullptr;
      if (!usingExternalGallery_) {
        ownedGallery_.release();
      }
      galleryPtr_ = &ownedGallery_;
      usingExternalGallery_ = false;
      return false;
    }
    std::memset(customGray_, 0, pxCount * sizeof(float));
    lenticularCachedW_ = 0;
    lenticularCachedH_ = 0;
    waveCachedW_ = 0;
    waveCachedH_ = 0;
    waveCachedSep_ = -1;
    waveCachedFreq_ = -1;
    lissCache_.valid = false;
    customGrayStaticValid_ = false;
    lastTimings_ = dither_gallery::RenderPhaseTimingsUs{};

    const float* effLut = galleryPtr_->effects().sinLutPtr();
    sinLut_ = effLut ? effLut : dither_gallery::sinLut1024();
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
    if (customGray_ && freeFn_) freeFn_(customGray_);
    const FreeFn sFree = smallFreeFn_ ? smallFreeFn_ : freeFn_;
    if (rowScratch_ && sFree) sFree(rowScratch_);
    if (colScratch_ && sFree) sFree(colScratch_);
    if (lenticularCache_ && freeFn_) freeFn_(lenticularCache_);
    if (waveHalfPhase_ && freeFn_) freeFn_(waveHalfPhase_);
    customGray_ = nullptr;
    rowScratch_ = nullptr;
    colScratch_ = nullptr;
    lenticularCache_ = nullptr;
    waveHalfPhase_ = nullptr;
    lenticularCachedW_ = 0;
    lenticularCachedH_ = 0;
    waveCachedW_ = 0;
    waveCachedH_ = 0;
    waveCachedSep_ = -1;
    waveCachedFreq_ = -1;
    lissCache_.valid = false;
    customGrayStaticValid_ = false;
    sinLut_ = nullptr;
    lastTimings_ = dither_gallery::RenderPhaseTimingsUs{};
    width_ = 0;
    height_ = 0;
    valid_ = false;
  }

  void setYieldCallback(YieldFn yieldFn, void* yieldCtx = nullptr) {
    yieldFn_ = yieldFn;
    yieldCtx_ = yieldCtx;
    if (galleryPtr_) {
      galleryPtr_->setYieldCallback(yieldFn, yieldCtx);
    }
  }

  void setClockCallback(ClockUsFn clockFn, void* clockCtx = nullptr) {
    clockFn_ = clockFn;
    clockCtx_ = clockCtx;
    if (galleryPtr_) {
      galleryPtr_->setClockCallback(clockFn, clockCtx);
    }
  }

  void beginFrameTimings() {
    lastTimings_ = dither_gallery::RenderPhaseTimingsUs{};
    if (galleryPtr_) {
      galleryPtr_->beginFrameTimings();
    }
  }

  dither_gallery::RenderPhaseTimingsUs lastTimingsUs() const {
    return isGalleryScene() ? galleryPtr_->lastTimingsUs() : lastTimings_;
  }

  bool valid() const { return valid_ && galleryPtr_ && galleryPtr_->valid(); }
  int width() const { return width_; }
  int height() const { return height_; }
  size_t sceneCount() const { return catalog::kSceneCount; }
  size_t sceneIndex() const { return sceneIdx_; }
  dither_gallery::AlgorithmId algorithm() const { return algo_; }
  size_t algorithmIndex() const { return size_t(algo_); }
  bool isPlaying() const { return isPlaying_; }
  bool isStaticStudyActive() const {
    return !isGalleryScene() && sceneIdx_ == kLenticularIndex && customParams_[2] == 1;
  }
  const float* rowScratchPtr() const { return rowScratch_; }
  const uint8_t* colScratchPtr() const { return colScratch_; }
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
      customGrayStaticValid_ = false;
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
      customGrayStaticValid_ = false;
      evaluateCustomScene(0.0);
      customBinaryDirty_ = true;
    }
  }

  void adjustParam(uint8_t idx, int delta) { setParam(idx, getParam(idx) + delta); }

  // Batched parameter/scene synchronization: updates all parameters cleanly and evaluates
  // at most ONCE (or defers evaluation when step() will immediately follow).
  bool applySyncBatch(size_t targetScene,
                      const int* targetParams,
                      uint8_t targetParamCount,
                      dither_gallery::AlgorithmId targetAlgo,
                      bool targetPlaying,
                      bool sceneOrReinitChanged,
                      bool deferStepEvaluate) {
    if (!valid()) return false;
    const size_t clampedScene = (targetScene < catalog::kSceneCount) ? targetScene : 0u;
    const bool switchedScene = (sceneIdx_ != clampedScene);
    const bool wasGallery = isGalleryScene();
    sceneIdx_ = clampedScene;
    const bool nowGallery = isGalleryScene();
    if (wasGallery != nowGallery) {
      galleryPtr_->invalidateBinaryCache();
      customBinaryDirty_ = true;
    }

    if (nowGallery) {
      const auto effId = dither_gallery::EffectId(clampedScene);
      if (switchedScene || sceneOrReinitChanged) {
        galleryPtr_->selectEffect(effId, false, false);
      }
      const uint8_t pCount = std::min<uint8_t>(targetParamCount, catalog::sceneMeta(clampedScene).paramCount);
      bool paramChanged = false;
      for (uint8_t i = 0; i < pCount; ++i) {
        if (galleryPtr_->getParam(i) != targetParams[i]) {
          galleryPtr_->setParam(i, targetParams[i]);
          paramChanged = true;
        }
      }
      if (switchedScene || sceneOrReinitChanged) {
        galleryPtr_->effects().initEffectState();
      } else if (paramChanged && !targetPlaying && !deferStepEvaluate &&
                 (effId == dither_gallery::EffectId::Ocean ||
                  effId == dither_gallery::EffectId::Plasma ||
                  effId == dither_gallery::EffectId::Spiral)) {
        galleryPtr_->effects().stepExact(0);
      }
      algo_ = targetAlgo;
      galleryPtr_->selectAlgorithm(targetAlgo);
      isPlaying_ = targetPlaying;
      if (isPlaying_) galleryPtr_->play();
      else galleryPtr_->pause();
      return switchedScene || sceneOrReinitChanged || paramChanged;
    }

    const auto& meta = catalog::sceneMeta(clampedScene);
    const uint8_t pCount = std::min<uint8_t>(targetParamCount, meta.paramCount);
    bool paramChanged = false;
    for (uint8_t i = 0; i < pCount; ++i) {
      const auto& pd = meta.params[i];
      const int clamped = std::max(pd.minVal, std::min(pd.maxVal, targetParams[i]));
      if (customParams_[i] != clamped) {
        customParams_[i] = clamped;
        paramChanged = true;
      }
    }
    if (switchedScene || sceneOrReinitChanged) {
      customPhase_ = 0.0;
      customBinaryDirty_ = true;
    }
    if (switchedScene || sceneOrReinitChanged || paramChanged) {
      customGrayStaticValid_ = false;
      if (!deferStepEvaluate) {
        evaluateCustomScene(0.0);
      }
      customBinaryDirty_ = true;
    }
    selectAlgorithm(targetAlgo);
    if (targetPlaying) play();
    else pause();
    return switchedScene || sceneOrReinitChanged || paramChanged;
  }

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
    customGrayStaticValid_ = false;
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
      const uint32_t td0 = clockFn_ ? clockFn_(clockCtx_) : 0u;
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
      if (clockFn_) {
        lastTimings_.ditherUs = uint32_t(clockFn_(clockCtx_) - td0);
      }
      customBinaryDirty_ = false;
      customRenderedEpoch_ = customContentEpoch_;
      customRenderedAlgo_ = algo_;
      ++customDitherCount_;
      galleryPtr_->invalidateBinaryCache();
    } else {
      lastTimings_.ditherUs = 0u;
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
    customGrayStaticValid_ = false;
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

  DITHER_FORCEINLINE static float lutSinFromCyc(const float* lut, float cyc) {
    const int32_t q = int32_t(cyc);
    const float frac = cyc - ((cyc < float(q)) ? float(q - 1) : float(q));
    const float pos = frac * 1024.0f;
    const int idx = int(pos) & 1023;
    return lut[idx] + (pos - float(idx)) * (lut[idx + 1] - lut[idx]);
  }

  void ensureWavePhaseCache(int freqParam, int sepParam) {
    const int W = width_;
    const int H = height_;
    if (waveCachedW_ == W && waveCachedH_ == H &&
        waveCachedSep_ == sepParam && waveCachedFreq_ == freqParam) {
      return;
    }
    constexpr double kInvTwoPiD = 0.1591549430918953358;
    const double freqCyc = (double(freqParam) * 0.042) * kInvTwoPiD;
    const float sep = float(sepParam) * (float(W) / 400.0f);
    const float cx1 = float(W) * 0.5f - sep * 0.5f;
    const float cy = float(H) * 0.5f;
    const float iso = 300.0f / float(std::max(1, H));
    const int cacheW = W + 1;
    const int halfH = H / 2;
    for (int y = 0; y <= halfH; ++y) {
      const float dy = (float(y) - cy) * iso;
      const float dy2 = dy * dy;
      uint16_t* pRow = waveHalfPhase_ + size_t(y) * size_t(cacheW);
      for (int x = 0; x <= W; ++x) {
        const float dx1 = (float(x) - cx1) * iso;
        const double cyc = double(std::sqrt(dx1 * dx1 + dy2)) * freqCyc;
        const double frac = cyc - std::floor(cyc);
        pRow[x] = uint16_t(int32_t(frac * 65536.0) & 0xFFFF);
      }
      maybeYieldRow(y);
    }
    waveCachedW_ = W;
    waveCachedH_ = H;
    waveCachedSep_ = sepParam;
    waveCachedFreq_ = freqParam;
  }

  void ensureLissajousDiskCache(float thickness, int strideW) {
    const int r = int(std::ceil(thickness));
    if (lissCache_.valid && lissCache_.r == r && lissCache_.strideW == strideW &&
        std::fabs(lissCache_.thickness - thickness) < 1e-5f) {
      return;
    }
    if (r > LissajousCache::kMaxDiskR) {
      lissCache_.valid = false;
      return;
    }
    float disk[LissajousCache::kMaxSpan][LissajousCache::kMaxSpan]{};
    const float r2 = thickness * thickness;
    const float invR = 1.0f / std::max(0.5f, thickness);
    int fullCount = 0;
    for (int dy = -r; dy <= r; ++dy) {
      for (int dx = -r; dx <= r; ++dx) {
        const float d2 = float(dx * dx + dy * dy);
        if (d2 <= r2) {
          const float w = 1.0f - std::sqrt(d2) * invR;
          const float v = std::min(255.0f, 250.0f * (0.45f + 0.55f * w));
          disk[dy + r][dx + r] = v;
          lissCache_.fullTaps[fullCount++] = {int8_t(dx), int8_t(dy), int32_t(dy) * strideW + dx, v};
        }
      }
    }
    lissCache_.fullCount = uint8_t(fullCount);
    for (int sy = -1; sy <= 1; ++sy) {
      for (int sx = -1; sx <= 1; ++sx) {
        const int dIdx = (sy + 1) * 3 + (sx + 1);
        if (sx == 0 && sy == 0) {
          lissCache_.crescCounts[dIdx] = 0;
          continue;
        }
        int cnt = 0;
        for (int k = 0; k < fullCount; ++k) {
          const int ndx = int(lissCache_.fullTaps[k].dx) + sx;
          const int ndy = int(lissCache_.fullTaps[k].dy) + sy;
          float prevV = 0.0f;
          if (ndx >= -r && ndx <= r && ndy >= -r && ndy <= r) {
            prevV = disk[ndy + r][ndx + r];
          }
          if (lissCache_.fullTaps[k].val > prevV) {
            if (cnt >= LissajousCache::kMaxSpan * LissajousCache::kMaxSpan) {
              lissCache_.valid = false;
              return;
            }
            lissCache_.crescTaps[dIdx][cnt++] = lissCache_.fullTaps[k];
          }
        }
        lissCache_.crescCounts[dIdx] = uint8_t(cnt);
      }
    }
    lissCache_.thickness = thickness;
    lissCache_.r = int8_t(r);
    lissCache_.strideW = strideW;
    lissCache_.valid = true;
  }

  void ensureLenticularCache() {
    const int W = width_;
    const int H = height_;
    if (lenticularCachedW_ == W && lenticularCachedH_ == H) {
      return;
    }
    const float invW = 1.0f / float(std::max(1, W));
    const float invH = 1.0f / float(std::max(1, H));
    for (int y = 0; y < H; ++y) {
      const float ny = float(y) * invH;
      uint8_t* cRow = lenticularCache_ + size_t(y) * size_t(W);
      for (int x = 0; x < W; ++x) {
        const float nx = float(x) * invW;
        const float a = sampleLenticularViewA(nx, ny);
        const float b = sampleLenticularViewB(nx, ny);
        const uint8_t aCode = (a > 200.0f) ? 2u : ((a > 60.0f) ? 1u : 0u);
        const uint8_t bCode = (b > 200.0f) ? 2u : ((b > 60.0f) ? 1u : 0u);
        cRow[x] = uint8_t(aCode | (bCode << 2));
      }
      maybeYieldRow(y);
    }
    lenticularCachedW_ = W;
    lenticularCachedH_ = H;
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
    if (dtMs >= 0.0 && customGrayStaticValid_ &&
        sceneIdx_ == kLenticularIndex && customParams_[2] == 1 &&
        staticValidScene_ == sceneIdx_ &&
        staticValidParams_[0] == customParams_[0] &&
        staticValidParams_[1] == customParams_[1] &&
        staticValidParams_[2] == customParams_[2]) {
      return;
    }
    const uint32_t tg0 = clockFn_ ? clockFn_(clockCtx_) : 0u;
    constexpr double kTwoPi = 6.28318530717958647692;
    constexpr double kWrapCycle = kTwoPi * 32.0;
    constexpr double kInvTwoPiD = 0.1591549430918953358;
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
        const float cx = float(W) * 0.5f;
        const float cy = float(H) * 0.5f;

        // Precompute X-only grating factor once (eliminates 119,600 redundant LUT lookups/frame).
        float* g1Scaled = rowScratch_;
        for (int x = 0; x < W; ++x) {
          const float g1 = 0.5f + 0.5f * dither_gallery::fastSinRadWithLut(lut, (float(x) - cx) * k1);
          g1Scaled[x] = g1 * 255.0f;
        }

        // Fixed-point 10.22-bit phase stepping per row (eliminates per-pixel isfinite/floor/wrap).
        const double dCycX = (double(ca) * double(k2)) * kInvTwoPiD;
        const double dCycY = (double(sa) * double(k2)) * kInvTwoPiD;
        const double baseCyc0 =
            ((double(-cx) * double(ca) + double(-cy) * double(sa)) * double(k2) + customPhase_) *
            kInvTwoPiD;
        const double stepFrac = dCycX - std::floor(dCycX);
        const uint32_t pStepX = uint32_t(std::llround(stepFrac * 4294967296.0));

        for (int y = 0; y < H; ++y) {
          const double rCyc = baseCyc0 + double(y) * dCycY;
          const double rFrac = rCyc - std::floor(rCyc);
          uint32_t p = uint32_t(rFrac * 4294967296.0);
          float* row = customGray_ + size_t(y) * size_t(W);
          for (int x = 0; x < W; ++x) {
            const uint32_t idx = p >> 22;
            const float f = float(int32_t(p & 0x3FFFFFu)) * (1.0f / 4194304.0f);
            const float s = lut[idx] + f * (lut[idx + 1] - lut[idx]);
            row[x] = g1Scaled[x] * (0.5f + 0.5f * s);
            p += pStepX;
          }
          maybeYieldRow(y);
        }
        break;
      }

      case kWaveInterfIndex: {
        const int freqParam = customParams_[0];
        const int sepParam = customParams_[1];
        const float speed = float(customParams_[2]);
        customPhase_ = std::fmod(customPhase_ + (double(speed) * 0.004) * dtMs, kWrapCycle);

        // Cache half-height 10.6 fixed-point radial phases by (W, H, sep, freq).
        // Per-pixel lookup reduces to 16-bit integer subtract + LUT interp (0 sqrt / 0 float->int casts).
        ensureWavePhaseCache(freqParam, sepParam);
        const int cacheW = W + 1;
        const int halfH = H / 2;
        const double pCyc = customPhase_ * kInvTwoPiD;
        const double pFrac = pCyc - std::floor(pCyc);
        const uint16_t phase16 = uint16_t(int32_t(pFrac * 65536.0) & 0xFFFF);

        for (int y = 0; y < H; ++y) {
          const int rowY = (y <= halfH) ? y : (H - y);
          const uint16_t* pRow = waveHalfPhase_ + size_t(rowY) * size_t(cacheW);
          float* row = customGray_ + size_t(y) * size_t(W);
          for (int x = 0; x < W; ++x) {
            const uint16_t p1 = uint16_t(pRow[x] - phase16);
            const uint16_t p2 = uint16_t(pRow[W - x] - phase16);
            const uint32_t i1 = uint32_t(p1) >> 6;
            const uint32_t i2 = uint32_t(p2) >> 6;
            const float f1 = float(int32_t(p1 & 63u)) * (1.0f / 64.0f);
            const float f2 = float(int32_t(p2 & 63u)) * (1.0f / 64.0f);
            const float v1 = lut[i1] + f1 * (lut[i1 + 1] - lut[i1]);
            const float v2 = lut[i2] + f2 * (lut[i2 + 1] - lut[i2]);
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
        const int r = int(std::ceil(thickness));

        constexpr int kSegments = 480;
        const float maxS = 8.0f * float(kTwoPi);

        // Precompute exact disk & directional crescent tables ONCE in member cache (0 heap/stack bloat).
        ensureLissajousDiskCache(thickness, W);
        if (lissCache_.valid) {
          int lastCx = -10000;
          int lastCy = -10000;
          auto stampPoint = [&](int scx, int scy) {
            const int sdx = scx - lastCx;
            const int sdy = scy - lastCy;
            if (sdx == 0 && sdy == 0) return;
            const bool adj = (sdx >= -1 && sdx <= 1 && sdy >= -1 && sdy <= 1);
            const int dIdx = (sdy + 1) * 3 + (sdx + 1);
            const DiskTap* taps = adj ? lissCache_.crescTaps[dIdx] : lissCache_.fullTaps;
            const int nTaps = adj ? int(lissCache_.crescCounts[dIdx]) : int(lissCache_.fullCount);
            if (scx >= r && scx < W - r && scy >= r && scy < H - r) {
              float* base = customGray_ + size_t(scy) * size_t(W) + scx;
              for (int k = 0; k < nTaps; ++k) {
                float& dst = base[taps[k].off];
                if (taps[k].val > dst) dst = taps[k].val;
              }
            } else {
              for (int k = 0; k < nTaps; ++k) {
                const int py = scy + int(taps[k].dy);
                const int px = scx + int(taps[k].dx);
                if (px >= 0 && px < W && py >= 0 && py < H) {
                  float& dst = customGray_[size_t(py) * size_t(W) + size_t(px)];
                  if (taps[k].val > dst) dst = taps[k].val;
                }
              }
            }
            lastCx = scx;
            lastCy = scy;
          };

          const float phase = float(customPhase_);
          const int segLimit = kSegments;
          float prevX = 0.0f;
          float prevY = 0.0f;
          for (int i = 0; i <= segLimit; ++i) {
            const float s = (float(i) / float(kSegments)) * maxS;
            const float env = (customParams_[2] == 0) ? 1.0f : std::exp(-damp * s);
            const float px = cx + dither_gallery::fastSinRadWithLut(lut, fx * s + phase) * rx * env;
            const float py = cy + dither_gallery::fastSinRadWithLut(lut, fy * s) * ry * env;
            if (i > 0) {
              const float ddx = px - prevX;
              const float ddy = py - prevY;
              const float dist = std::sqrt(ddx * ddx + ddy * ddy);
              const int steps = std::max(1, int(std::ceil(dist)));
              const float invSteps = 1.0f / float(steps);
              for (int st = 0; st <= steps; ++st) {
                const float u = float(st) * invSteps;
                const float sx = prevX + ddx * u;
                const float sy = prevY + ddy * u;
                const int ix = (sx >= 0.0f) ? int(sx + 0.5f) : int(std::lround(sx));
                const int iy = (sy >= 0.0f) ? int(sy + 0.5f) : int(std::lround(sy));
                stampPoint(ix, iy);
              }
            }
            prevX = px;
            prevY = py;
            if ((i & 31) == 31) {
              maybeYieldRow(63);
            }
          }
        } else {
          const float phase = float(customPhase_);
          float prevX = 0.0f;
          float prevY = 0.0f;
          for (int i = 0; i <= kSegments; ++i) {
            const float s = (float(i) / float(kSegments)) * maxS;
            const float env = std::exp(-damp * s);
            const float px = cx + dither_gallery::fastSinRadWithLut(lut, fx * s + phase) * rx * env;
            const float py = cy + dither_gallery::fastSinRadWithLut(lut, fy * s) * ry * env;
            if (i > 0) {
              const float ddx = px - prevX;
              const float ddy = py - prevY;
              const float dist = std::sqrt(ddx * ddx + ddy * ddy);
              const int steps = std::max(1, int(std::ceil(dist)));
              for (int st = 0; st <= steps; ++st) {
                const float u = float(st) / float(steps);
                plotSoftDisk(int(std::lround(prevX + ddx * u)),
                             int(std::lround(prevY + ddy * u)), thickness, 250.0f);
              }
            }
            prevX = px;
            prevY = py;
            if ((i & 31) == 31) maybeYieldRow(63);
          }
        }
        break;
      }

      case kLenticularIndex:
      default: {
        const int mixPct = customParams_[0];
        const int pitchPx = std::max(2, customParams_[1]);
        const int mode = customParams_[2];
        if (mode != 1) {
          customPhase_ = std::fmod(customPhase_ + 0.0018 * dtMs, kWrapCycle);
        }
        const float scanOffset =
            0.38f * dither_gallery::fastSinRadWithLut(lut, float(customPhase_));
        const float effectiveMix = std::max(
            0.0f, std::min(1.0f, (float(mixPct) / 100.0f) + scanOffset));

        // Build compact 2-bit-per-view static cache once per resolution (0 fmod/sqrt per frame).
        ensureLenticularCache();
        static constexpr float kViewALut[4] = {28.0f, 90.0f, 245.0f, 245.0f};
        static constexpr float kViewBLut[4] = {22.0f, 105.0f, 245.0f, 245.0f};

        if (mode == 0) {
          float mode0Lut[16]{};
          for (uint8_t c = 0; c < 16u; ++c) {
            const float aVal = kViewALut[c & 3u];
            const float bVal = kViewBLut[(c >> 2) & 3u];
            if (effectiveMix < 0.42f) mode0Lut[c] = aVal;
            else if (effectiveMix > 0.58f) mode0Lut[c] = bVal;
            else {
              const float blend = (effectiveMix - 0.42f) / 0.16f;
              mode0Lut[c] = aVal * (1.0f - blend) + bVal * blend;
            }
          }
          for (int y = 0; y < H; ++y) {
            const uint8_t* cRow = lenticularCache_ + size_t(y) * size_t(W);
            float* row = customGray_ + size_t(y) * size_t(W);
            for (int x = 0; x < W; ++x) {
              row[x] = mode0Lut[cRow[x]];
            }
            maybeYieldRow(y);
          }
        } else {
          // Mode 1 (interlaced) & Mode 2 (barrier slit): pattern depends ONLY on x!
          uint8_t* colType = colScratch_;
          if (mode == 1) {
            for (int x = 0; x < W; ++x) {
              colType[x] = (((x % pitchPx) * 2) < pitchPx) ? 1u : 2u;
            }
          } else {
            const int shift = int(std::lround(effectiveMix * float(pitchPx)));
            const int slitW = std::max(1, pitchPx / 3);
            for (int x = 0; x < W; ++x) {
              if (((x + shift) % pitchPx) < slitW) {
                colType[x] = (((x % pitchPx) * 2) < pitchPx) ? 1u : 2u;
              } else {
                colType[x] = 0u;  // Opaque black barrier strip
              }
            }
          }
          alignas(16) float typeLut[3][16]{};
          for (uint8_t c = 0; c < 16u; ++c) {
            typeLut[0][c] = 10.0f;
            typeLut[1][c] = kViewALut[c & 3u];
            typeLut[2][c] = kViewBLut[(c >> 2) & 3u];
          }
          for (int y = 0; y < H; ++y) {
            const uint8_t* cRow = lenticularCache_ + size_t(y) * size_t(W);
            float* row = customGray_ + size_t(y) * size_t(W);
            for (int x = 0; x < W; ++x) {
              row[x] = typeLut[colType[x]][cRow[x]];
            }
            maybeYieldRow(y);
          }
        }
        break;
      }
    }

    if (sceneIdx_ == kLenticularIndex && customParams_[2] == 1) {
      customGrayStaticValid_ = true;
      staticValidScene_ = sceneIdx_;
      staticValidParams_[0] = customParams_[0];
      staticValidParams_[1] = customParams_[1];
      staticValidParams_[2] = customParams_[2];
    } else {
      customGrayStaticValid_ = false;
    }
    if (clockFn_) {
      lastTimings_.grayUs += uint32_t(clockFn_(clockCtx_) - tg0);
    }
    ++customContentEpoch_;
  }

  dither_gallery::DitherEngine ownedGallery_{};
  dither_gallery::DitherEngine* galleryPtr_ = &ownedGallery_;
  bool usingExternalGallery_ = false;
  AllocFn allocFn_ = dither_gallery::DitherEffectEngine::defaultAlloc;
  FreeFn freeFn_ = dither_gallery::DitherEffectEngine::defaultFree;
  FreeFn smallFreeFn_ = dither_gallery::DitherEffectEngine::defaultFree;
  YieldFn yieldFn_ = nullptr;
  void* yieldCtx_ = nullptr;
  ClockUsFn clockFn_ = nullptr;
  void* clockCtx_ = nullptr;
  dither_gallery::RenderPhaseTimingsUs lastTimings_{};
  const float* sinLut_ = nullptr;

  struct DiskTap {
    int8_t dx;
    int8_t dy;
    int32_t off;
    float val;
  };
  struct LissajousCache {
    static constexpr int kMaxDiskR = 4;  // Supports thickness <= 4.0 (r <= 4, W*H up to ~480x480)
    static constexpr int kMaxSpan = 2 * kMaxDiskR + 1;
    DiskTap fullTaps[kMaxSpan * kMaxSpan]{};
    DiskTap crescTaps[9][kMaxSpan * kMaxSpan]{};
    uint8_t crescCounts[9]{};
    uint8_t fullCount = 0;
    int8_t r = 0;
    int strideW = 0;
    float thickness = 0.0f;
    bool valid = false;
  };

  float* customGray_ = nullptr;
  float* rowScratch_ = nullptr;
  uint8_t* colScratch_ = nullptr;
  uint8_t* lenticularCache_ = nullptr;
  uint16_t* waveHalfPhase_ = nullptr;
  LissajousCache lissCache_{};
  int lenticularCachedW_ = 0;
  int lenticularCachedH_ = 0;
  int waveCachedW_ = 0;
  int waveCachedH_ = 0;
  int waveCachedSep_ = -1;
  int waveCachedFreq_ = -1;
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
  bool customGrayStaticValid_ = false;
  size_t staticValidScene_ = 0;
  int staticValidParams_[3]{};
  uint32_t customDitherCount_ = 0;
};

}  // namespace vibes_app
