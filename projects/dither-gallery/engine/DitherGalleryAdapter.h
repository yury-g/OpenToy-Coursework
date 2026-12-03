// SPDX-License-Identifier: MIT
#pragma once

#include "DitherEngine.h"
#include "DitherGalleryUI.h"
#include "DitherMetadata.h"
#include <cstdint>

namespace dither_gallery {

// Suite-ready adapter hook matching the RlcdSuite adapter contract (reset/enter/suspend/
// onInputPoll/setOverlayVisible/renderToDisplayFrame) without bundling unreviewed RlcdSuite sources.
class DitherGalleryAdapter {
 public:
  ~DitherGalleryAdapter() { release(); }

  bool reset(uint32_t nowMs,
             uint32_t seed = 0xD174E201u,
             DitherEffectEngine::AllocFn allocFn = DitherEffectEngine::defaultAlloc,
             DitherEffectEngine::FreeFn freeFn = DitherEffectEngine::defaultFree) {
    const bool ok = engine_.init(kWidth, kHeight, seed, allocFn, freeFn);
    app_.reset(nowMs, seed);
    lastStepMs_ = nowMs;
    suspended_ = false;
    lastEffectEpoch_ = 0;
    lastReinitEpoch_ = 0;
    return ok;
  }

  void release() { engine_.release(); }

  void enter(uint32_t nowMs) {
    if (suspended_) {
      lastStepMs_ = nowMs;
      suspended_ = false;
    }
  }

  void suspend(uint32_t) { suspended_ = true; }

  void setOverlayVisible(bool visible) { app_.setOverlayVisible(visible); }

  void onInputPoll(uint32_t nowMs, const StickSample& stick, const PadEvents& pad) {
    if (suspended_) return;
    app_.onInputPoll(nowMs, stick, pad, false);
  }

  void renderToDisplayFrame(uint32_t nowMs, bool overlayVisible, DisplayFrame& out) {
    GallerySnapshot snap;
    app_.takeSnapshot(nowMs, snap);
    snap.overlayVisible = overlayVisible;
    DitherGalleryApp::syncEngine(snap, engine_, &lastEffectEpoch_, &lastReinitEpoch_);
    if (!suspended_) {
      const uint32_t dt = uint32_t(nowMs - lastStepMs_);
      lastStepMs_ = nowMs;
      engine_.step(dt);
    }
    renderGalleryFrame(snap, engine_, out);
  }

  const DitherGalleryApp& app() const { return app_; }
  const DitherEngine& engine() const { return engine_; }

 private:
  DitherGalleryApp app_{};
  DitherEngine engine_{};
  uint32_t lastStepMs_ = 0;
  uint32_t lastEffectEpoch_ = 0;
  uint32_t lastReinitEpoch_ = 0;
  bool suspended_ = false;
};

}  // namespace dither_gallery
