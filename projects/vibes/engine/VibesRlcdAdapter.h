// SPDX-License-Identifier: MIT
#pragma once

#include "VibesApp.h"
#include "VibesEngine.h"
#include "VibesMetadata.h"
#include <cstdint>

namespace vibes_app {

// RlcdSuite-compatible adapter hook (reset/enter/suspend/onInputPoll/
// setOverlayVisible/renderToDisplayFrame) allowing RlcdSuite coordinator to
// integrate Vibes alongside RoadChase, Eyes 1, and Dither Gallery without
// duplicating gallery sources.
class VibesRlcdAdapter {
 public:
  ~VibesRlcdAdapter() { release(); }

  bool reset(uint32_t nowMs,
             uint32_t seed = 0x561B3501u,
             VibesEngine::AllocFn allocFn = dither_gallery::DitherEffectEngine::defaultAlloc,
             VibesEngine::FreeFn freeFn = dither_gallery::DitherEffectEngine::defaultFree,
             VibesEngine::YieldFn yieldFn = nullptr,
             void* yieldCtx = nullptr) {
    const bool ok =
        engine_.init(dither_gallery::kWidth, dither_gallery::kHeight, seed, allocFn, freeFn, yieldFn, yieldCtx);
    app_.reset(nowMs, seed);
    lastStepMs_ = nowMs;
    suspended_ = false;
    lastSceneEpoch_ = 0;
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

  void onInputPoll(uint32_t nowMs,
                   const dither_gallery::StickSample& stick,
                   const dither_gallery::PadEvents& pad,
                   bool keyDown = false) {
    if (suspended_) return;
    app_.onInputPoll(nowMs, stick, pad, keyDown);
  }

  void renderToDisplayFrame(uint32_t nowMs, bool overlayVisible, dither_gallery::DisplayFrame& out) {
    VibesSnapshot snap;
    app_.takeSnapshot(nowMs, snap);
    snap.overlayVisible = overlayVisible;
    const bool willStep =
        (!suspended_ && !snap.menuOpen && snap.mode != VibesMode::Info && snap.isPlaying);
    const uint32_t dt = willStep ? uint32_t(nowMs - lastStepMs_) : 0u;
    lastStepMs_ = nowMs;
    VibesApp::syncEngine(
        snap, engine_, &lastSceneEpoch_, &lastReinitEpoch_, willStep && dt > 0);
    if (willStep && dt > 0) {
      engine_.step(dt);
    }
    renderVibesFrame(snap, engine_, out);
  }

  VibesApp& app() { return app_; }
  const VibesApp& app() const { return app_; }
  VibesEngine& engine() { return engine_; }
  const VibesEngine& engine() const { return engine_; }

 private:
  VibesApp app_{};
  VibesEngine engine_{};
  uint32_t lastStepMs_ = 0;
  uint32_t lastSceneEpoch_ = 0;
  uint32_t lastReinitEpoch_ = 0;
  bool suspended_ = false;
};

}  // namespace vibes_app
