// SPDX-License-Identifier: MIT
#pragma once

#include "DitherAlgorithms.h"
#include "DitherEffects.h"
#include "DitherMetadata.h"
#include <cstdint>

namespace dither_gallery {

// High-level portable Dither Gallery engine combining procedural effect generation,
// native 1-px dithering, play/pause, randomization, and zero per-frame allocations.
class DitherEngine {
 public:
  bool init(int width,
            int height,
            uint32_t seed = 0xD174E201u,
            DitherEffectEngine::AllocFn allocFn = DitherEffectEngine::defaultAlloc,
            DitherEffectEngine::FreeFn freeFn = DitherEffectEngine::defaultFree) {
    release();
    rng_ = (seed != 0u) ? seed : 0xD174E201u;
    isPlaying_ = true;
    frameCounter_ = 0;
    algo_ = AlgorithmId::Bayer4;
    if (!effects_.init(width, height, rng_, allocFn, freeFn)) {
      return false;
    }
    freeFn_ = freeFn;
    binaryBuf_ = static_cast<uint8_t*>(allocFn(size_t(width) * size_t(height)));
    if (!binaryBuf_) {
      effects_.release();
      return false;
    }
    return true;
  }

  void release() {
    effects_.release();
    if (binaryBuf_ && freeFn_) {
      freeFn_(binaryBuf_);
    }
    binaryBuf_ = nullptr;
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

  DitherEffectEngine& effects() { return effects_; }
  const DitherEffectEngine& effects() const { return effects_; }

  void selectEffect(EffectId eff, bool resetParams = true) { effects_.selectEffect(eff, resetParams); }
  void cycleEffect(int delta) {
    const int n = int(EffectId::Count);
    const int next = (int(effects_.effect()) + delta % n + n) % n;
    selectEffect(EffectId(next), true);
  }

  void selectAlgorithm(AlgorithmId algo) {
    const int idx = (int(algo) >= 0 && int(algo) < int(AlgorithmId::Count)) ? int(algo) : 0;
    algo_ = AlgorithmId(idx);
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
  }

  void play() { isPlaying_ = true; }
  void pause() { isPlaying_ = false; }
  void togglePlay() { isPlaying_ = !isPlaying_; }

  void randomize() {
    effects_.randomize(rng_);
    // Match original randomizeEffect(): starts playback if paused.
    if (!isPlaying_) isPlaying_ = true;
  }

  void step(uint32_t dtMs) {
    if (!effects_.valid() || !isPlaying_) return;
    effects_.stepClamped(dtMs);
    ++frameCounter_;
  }

  void renderBinary(uint8_t* out01) {
    if (!effects_.valid() || !out01) return;
    applyAlgorithm(algo_,
                   effects_.gray(),
                   out01,
                   effects_.width(),
                   effects_.height(),
                   rng_,
                   effects_.errScratch());
  }

 private:
  DitherEffectEngine effects_{};
  uint8_t* binaryBuf_ = nullptr;
  DitherEffectEngine::FreeFn freeFn_ = DitherEffectEngine::defaultFree;
  AlgorithmId algo_ = AlgorithmId::Bayer4;
  bool isPlaying_ = true;
  uint32_t rng_ = 0xD174E201u;
  uint32_t frameCounter_ = 0;
};

}  // namespace dither_gallery
