// SPDX-License-Identifier: MIT
#pragma once

#include "DitherAlgorithms.h"
#include "DitherEffects.h"
#include "DitherMetadata.h"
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
    if (!effects_.init(width, height, rng_, allocFn, freeFn, yieldFn, yieldCtx)) {
      return false;
    }
    freeFn_ = freeFn;
    binaryBuf_ = static_cast<uint8_t*>(allocFn(size_t(width) * size_t(height)));
    if (!binaryBuf_) {
      effects_.release();
      return false;
    }
    binaryDirty_ = true;
    renderedContentEpoch_ = 0;
    renderedAlgo_ = algo_;
    return true;
  }

  void release() {
    effects_.release();
    if (binaryBuf_ && freeFn_) {
      freeFn_(binaryBuf_);
    }
    binaryBuf_ = nullptr;
    binaryDirty_ = true;
    renderedContentEpoch_ = 0;
  }

  void setYieldCallback(YieldFn yieldFn, void* yieldCtx = nullptr) {
    effects_.setYieldCallback(yieldFn, yieldCtx);
  }

  const uint8_t* binaryScratch() const { return binaryBuf_; }
  uint8_t* binaryScratch() { return binaryBuf_; }

  bool valid() const { return effects_.valid(); }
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
    binaryDirty_ = true;
  }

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
    effects_.stepClamped(dtMs);
    ++frameCounter_;
  }

  void invalidateBinaryCache() { binaryDirty_ = true; }

  void renderBinary(uint8_t* out01) {
    if (!effects_.valid() || !out01 || !binaryBuf_) return;
    const uint32_t ce = effects_.contentEpoch();
    const bool needsReDither =
        binaryDirty_ || (renderedContentEpoch_ != ce) || (renderedAlgo_ != algo_);
    if (needsReDither) {
      const bool parityExact = (effects_.width() == 128 && effects_.height() == 64);
      applyAlgorithm(algo_,
                     effects_.gray(),
                     binaryBuf_,
                     effects_.width(),
                     effects_.height(),
                     rng_,
                     effects_.errScratch(),
                     parityExact,
                     effects_.yieldCallback(),
                     effects_.yieldContext());
      binaryDirty_ = false;
      renderedContentEpoch_ = ce;
      renderedAlgo_ = algo_;
      ++ditherRenderCount_;
    }
    if (out01 != binaryBuf_) {
      std::memcpy(out01, binaryBuf_, size_t(effects_.width()) * size_t(effects_.height()));
    }
  }

 private:
  DitherEffectEngine effects_{};
  uint8_t* binaryBuf_ = nullptr;
  DitherEffectEngine::FreeFn freeFn_ = DitherEffectEngine::defaultFree;
  AlgorithmId algo_ = AlgorithmId::Bayer4;
  bool isPlaying_ = true;
  bool binaryDirty_ = true;
  uint32_t renderedContentEpoch_ = 0;
  AlgorithmId renderedAlgo_ = AlgorithmId::Bayer4;
  uint32_t rng_ = 0xD174E201u;
  uint32_t frameCounter_ = 0;
  uint32_t ditherRenderCount_ = 0;
};

}  // namespace dither_gallery
