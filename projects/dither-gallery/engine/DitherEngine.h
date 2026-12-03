// SPDX-License-Identifier: MIT
#pragma once

#include "DitherAlgorithms.h"
#include "DitherEffects.h"
#include "DitherMetadata.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace dither_gallery {

// High-level portable Dither Gallery engine combining procedural effect generation,
// native 1-px dithering, play/pause, randomization, and zero per-frame allocations.
// Caches the dithered 0/1 buffer cleanly so redundant paused/menu/overlay redraws
// do NOT advance Stochastic RNG grain until a new step or deliberate config change.
class DitherEngine {
 public:
  bool init(int width,
            int height,
            uint32_t seed = 0xD174E201u,
            DitherEffectEngine::AllocFn allocFn = DitherEffectEngine::defaultAlloc,
            DitherEffectEngine::FreeFn freeFn = DitherEffectEngine::defaultFree,
            YieldFn yieldFn = nullptr,
            void* yieldCtx = nullptr) {
    release();
    rng_ = (seed != 0u) ? seed : 0xD174E201u;
    isPlaying_ = true;
    frameCounter_ = 0;
    ditherRenderCount_ = 0;
    algo_ = AlgorithmId::Bayer4;
    zoom_ = kZoomDefault;
    renderedZoom_ = kZoomDefault;
    if (!effects_.init(width, height, rng_, allocFn, freeFn, yieldFn, yieldCtx)) {
      return false;
    }
    freeFn_ = freeFn;
    binaryBuf_ = static_cast<uint8_t*>(allocFn(size_t(width) * size_t(height)));
    if (!binaryBuf_) {
      effects_.release();
      return false;
    }
    zoomGray_ = static_cast<float*>(allocFn(size_t(width) * size_t(height) * sizeof(float)));
    if (!zoomGray_) {
      if (freeFn_) {
        freeFn_(binaryBuf_);
      }
      binaryBuf_ = nullptr;
      effects_.release();
      return false;
    }
    binaryDirty_ = true;
    renderedContentEpoch_ = 0;
    renderedAlgo_ = algo_;
    lastTimings_ = RenderPhaseTimingsUs{};
    return true;
  }

  void release() {
    effects_.release();
    if (zoomGray_ && freeFn_) {
      freeFn_(zoomGray_);
    }
    zoomGray_ = nullptr;
    if (binaryBuf_ && freeFn_) {
      freeFn_(binaryBuf_);
    }
    binaryBuf_ = nullptr;
    binaryDirty_ = true;
    renderedContentEpoch_ = 0;
    renderedZoom_ = kZoomDefault;
    lastTimings_ = RenderPhaseTimingsUs{};
  }

  void setYieldCallback(YieldFn yieldFn, void* yieldCtx = nullptr) {
    effects_.setYieldCallback(yieldFn, yieldCtx);
  }

  void setClockCallback(ClockUsFn clockFn, void* clockCtx = nullptr) {
    clockFn_ = clockFn;
    clockCtx_ = clockCtx;
  }
  void beginFrameTimings() { lastTimings_ = RenderPhaseTimingsUs{}; }
  const RenderPhaseTimingsUs& lastTimingsUs() const { return lastTimings_; }

  const uint8_t* binaryScratch() const { return binaryBuf_; }
  uint8_t* binaryScratch() { return binaryBuf_; }
  const float* zoomGrayScratch() const { return zoomGray_; }

  bool valid() const { return effects_.valid() && binaryBuf_ != nullptr && zoomGray_ != nullptr; }
  int width() const { return effects_.width(); }
  int height() const { return effects_.height(); }

  EffectId effect() const { return effects_.effect(); }
  AlgorithmId algorithm() const { return algo_; }
  bool isPlaying() const { return isPlaying_; }
  uint32_t frameCounter() const { return frameCounter_; }
  uint32_t ditherRenderCount() const { return ditherRenderCount_; }

  DitherEffectEngine& effects() { return effects_; }
  const DitherEffectEngine& effects() const { return effects_; }

  void selectEffect(EffectId eff, bool resetParams = true, bool runInit = true) {
    effects_.selectEffect(eff, resetParams, runInit);
    binaryDirty_ = true;
  }
  void cycleEffect(int delta) {
    const int n = int(EffectId::Count);
    const int next = (int(effects_.effect()) + delta % n + n) % n;
    selectEffect(EffectId(next), true);
  }

  void selectAlgorithm(AlgorithmId algo) {
    const int idx = (int(algo) >= 0 && int(algo) < int(AlgorithmId::Count)) ? int(algo) : 0;
    const AlgorithmId next = AlgorithmId(idx);
    if (algo_ != next) {
      algo_ = next;
      binaryDirty_ = true;
    }
  }
  void cycleAlgorithm(int delta) {
    const int n = int(AlgorithmId::Count);
    const int next = (int(algo_) + delta % n + n) % n;
    selectAlgorithm(AlgorithmId(next));
  }

  int getParam(uint8_t idx) const { return effects_.getParam(idx); }
  void setParam(uint8_t idx, int value) { effects_.setParam(idx, value); }
  void adjustParam(uint8_t idx, int delta) { effects_.adjustParam(idx, delta); }
  void resetParams() {
    effects_.resetParams();
    effects_.initEffectState();
    zoom_ = kZoomDefault;
    binaryDirty_ = true;
  }

  float zoom() const { return zoom_; }
  bool setZoom(float z) {
    if (!std::isfinite(z)) return false;
    const float clamped = std::max(kZoomMin, std::min(kZoomMax, z));
    if (std::fabs(clamped - zoom_) > 1e-5f) {
      zoom_ = clamped;
      binaryDirty_ = true;
    }
    return true;
  }
  void resetZoom() { (void)setZoom(kZoomDefault); }

  void play() { isPlaying_ = true; }
  void pause() { isPlaying_ = false; }
  void togglePlay() { isPlaying_ = !isPlaying_; }

  void randomize() {
    effects_.randomize(rng_);
    // Match original randomizeEffect(): starts playback if paused.
    if (!isPlaying_) isPlaying_ = true;
    binaryDirty_ = true;
  }

  void step(uint32_t dtMs) {
    if (!effects_.valid() || !isPlaying_) return;
    const uint32_t t0 = clockFn_ ? clockFn_(clockCtx_) : 0u;
    effects_.stepClamped(dtMs);
    if (clockFn_) {
      lastTimings_.grayUs += uint32_t(clockFn_(clockCtx_) - t0);
    }
    ++frameCounter_;
  }

  void invalidateBinaryCache() { binaryDirty_ = true; }

  void renderBinary(uint8_t* out01) {
    if (!effects_.valid() || !out01 || !binaryBuf_) return;
    const uint32_t ce = effects_.contentEpoch();
    const bool zoomActive = (zoom_ > 1.0001f) && (zoomGray_ != nullptr);
    const float effZoom = zoomActive ? zoom_ : kZoomDefault;
    const bool needsReDither =
        binaryDirty_ || (renderedContentEpoch_ != ce) || (renderedAlgo_ != algo_) ||
        (std::fabs(renderedZoom_ - effZoom) > 1e-5f);
    if (needsReDither) {
      const bool parityExact = (effects_.width() == 128 && effects_.height() == 64);
      const float* srcGray = effects_.gray();
      if (zoomActive) {
        const uint32_t tz0 = clockFn_ ? clockFn_(clockCtx_) : 0u;
        sampleCenteredViewport(effects_.gray(),
                               zoomGray_,
                               effects_.width(),
                               effects_.height(),
                               effZoom,
                               effects_.yieldCallback(),
                               effects_.yieldContext());
        if (clockFn_) {
          lastTimings_.zoomUs = uint32_t(clockFn_(clockCtx_) - tz0);
        }
        srcGray = zoomGray_;
      } else {
        lastTimings_.zoomUs = 0u;
      }
      const uint32_t td0 = clockFn_ ? clockFn_(clockCtx_) : 0u;
      applyAlgorithm(algo_,
                     srcGray,
                     binaryBuf_,
                     effects_.width(),
                     effects_.height(),
                     rng_,
                     effects_.errScratch(),
                     parityExact,
                     effects_.yieldCallback(),
                     effects_.yieldContext());
      if (clockFn_) {
        lastTimings_.ditherUs = uint32_t(clockFn_(clockCtx_) - td0);
      }
      binaryDirty_ = false;
      renderedContentEpoch_ = ce;
      renderedAlgo_ = algo_;
      renderedZoom_ = effZoom;
      ++ditherRenderCount_;
    }
    if (out01 != binaryBuf_) {
      std::memcpy(out01, binaryBuf_, size_t(effects_.width()) * size_t(effects_.height()));
    }
  }

 private:
  static void sampleCenteredViewport(const float* src,
                                     float* dst,
                                     int width,
                                     int height,
                                     float zoom,
                                     YieldFn yieldFn,
                                     void* yieldCtx) {
    if (!src || !dst || width <= 0 || height <= 0) return;
    const float invZoom = 1.0f / std::max(kZoomMin, std::min(kZoomMax, zoom));
    const float cx = 0.5f * float(width - 1);
    const float cy = 0.5f * float(height - 1);
    const float xOrigin = cx * (1.0f - invZoom);
    const float yOrigin = cy * (1.0f - invZoom);
    const int xMax = width - 1;
    const int yMax = height - 1;
    if (width <= 512) {
      int16_t x0Tbl[512];
      float fxTbl[512];
      for (int x = 0; x < width; ++x) {
        const float sx = xOrigin + float(x) * invZoom;
        int x0 = (xMax > 0) ? int(sx) : 0;
        if (x0 < 0) x0 = 0;
        if (xMax > 0 && x0 >= xMax) x0 = xMax - 1;
        x0Tbl[x] = int16_t(x0);
        fxTbl[x] = (xMax > 0) ? std::max(0.0f, std::min(1.0f, sx - float(x0))) : 0.0f;
      }
      for (int y = 0; y < height; ++y) {
        const float sy = yOrigin + float(y) * invZoom;
        int y0 = (yMax > 0) ? int(sy) : 0;
        if (y0 < 0) y0 = 0;
        if (yMax > 0 && y0 >= yMax) y0 = yMax - 1;
        const int y1 = (yMax > 0) ? (y0 + 1) : 0;
        const float fy = (yMax > 0) ? std::max(0.0f, std::min(1.0f, sy - float(y0))) : 0.0f;

        const float* row0 = src + size_t(y0) * size_t(width);
        const float* row1 = src + size_t(y1) * size_t(width);
        float* outRow = dst + size_t(y) * size_t(width);

        if (xMax > 0) {
          for (int x = 0; x < width; ++x) {
            const int x0 = x0Tbl[x];
            const float fx = fxTbl[x];
            const float a = row0[x0];
            const float b = row0[x0 + 1];
            const float c = row1[x0];
            const float d = row1[x0 + 1];
            const float top = a + (b - a) * fx;
            const float bot = c + (d - c) * fx;
            outRow[x] = top + (bot - top) * fy;
          }
        } else {
          for (int x = 0; x < width; ++x) {
            const float a = row0[0];
            const float c = row1[0];
            outRow[x] = a + (c - a) * fy;
          }
        }
        if (yieldFn && (y & 31) == 31) {
          yieldFn(yieldCtx);
        }
      }
      return;
    }

    for (int y = 0; y < height; ++y) {
      const float sy = yOrigin + float(y) * invZoom;
      int y0 = (yMax > 0) ? int(sy) : 0;
      if (y0 < 0) y0 = 0;
      if (yMax > 0 && y0 >= yMax) y0 = yMax - 1;
      const int y1 = (yMax > 0) ? (y0 + 1) : 0;
      const float fy = (yMax > 0) ? std::max(0.0f, std::min(1.0f, sy - float(y0))) : 0.0f;

      const float* row0 = src + size_t(y0) * size_t(width);
      const float* row1 = src + size_t(y1) * size_t(width);
      float* outRow = dst + size_t(y) * size_t(width);

      for (int x = 0; x < width; ++x) {
        const float sx = xOrigin + float(x) * invZoom;
        int x0 = (xMax > 0) ? int(sx) : 0;
        if (x0 < 0) x0 = 0;
        if (xMax > 0 && x0 >= xMax) x0 = xMax - 1;
        const int x1 = (xMax > 0) ? (x0 + 1) : 0;
        const float fx = (xMax > 0) ? std::max(0.0f, std::min(1.0f, sx - float(x0))) : 0.0f;

        const float a = row0[x0];
        const float b = row0[x1];
        const float c = row1[x0];
        const float d = row1[x1];
        const float top = a + (b - a) * fx;
        const float bot = c + (d - c) * fx;
        outRow[x] = top + (bot - top) * fy;
      }
      if (yieldFn && (y & 31) == 31) {
        yieldFn(yieldCtx);
      }
    }
  }

  DitherEffectEngine effects_{};
  uint8_t* binaryBuf_ = nullptr;
  float* zoomGray_ = nullptr;
  DitherEffectEngine::FreeFn freeFn_ = DitherEffectEngine::defaultFree;
  ClockUsFn clockFn_ = nullptr;
  void* clockCtx_ = nullptr;
  RenderPhaseTimingsUs lastTimings_{};
  AlgorithmId algo_ = AlgorithmId::Bayer4;
  float zoom_ = kZoomDefault;
  bool isPlaying_ = true;
  bool binaryDirty_ = true;
  uint32_t renderedContentEpoch_ = 0;
  AlgorithmId renderedAlgo_ = AlgorithmId::Bayer4;
  float renderedZoom_ = kZoomDefault;
  uint32_t rng_ = 0xD174E201u;
  uint32_t frameCounter_ = 0;
  uint32_t ditherRenderCount_ = 0;
};

}  // namespace dither_gallery
