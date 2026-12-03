// SPDX-License-Identifier: MIT
#pragma once

#include "SuiteMetadata.h"
#include "SuiteRenderScratch.h"

#if __has_include("rc/controls/RoadChaseControllers.h")
#include "rc/controls/RoadChaseControllers.h"
#include "rc/renderer/RoadChaseRenderer.h"
#else
#include "../RoadChase/controls/RoadChaseControllers.h"
#include "../RoadChase/renderer/RoadChaseRenderer.h"
#endif

#if __has_include("vibes/VibesApp.h")
#include "vibes/VibesApp.h"
#else
#include "../../../vibes/engine/VibesApp.h"
#endif

#include <cstdint>
#include <cstring>

namespace rlcd_suite {

// Suite adapter hosting portable VibesApp state under stateMutex, while rendering
// into display-task-owned SuiteRenderScratch sharing the single DitherEngine PSRAM pool.
class VibesSuiteAdapter {
 public:
  void reset(uint32_t nowMs, uint32_t seed = 0x561B3501u) {
    static const char* const kSuiteAppLabels[4] = {"ROADCHASE", "EYES 1", "DITHER", "VIBES"};
    app_.reset(nowMs, seed);
    app_.setSuiteHosted(true);
    app_.setSuiteApps(kSuiteAppLabels, 4, 3);
    suspended_ = false;
    suspendStartMs_ = nowMs;
    suspendedOffsetMs_ = 0;
  }

  void enter(uint32_t nowMs, bool overlayVisible) {
    if (suspended_) {
      suspendedOffsetMs_ += uint32_t(nowMs - suspendStartMs_);
      suspended_ = false;
    }
    app_.onSuiteEnter(virtualNow(nowMs), overlayVisible);
  }

  void suspend(uint32_t nowMs) {
    if (suspended_) return;
    app_.onSuiteSuspend();
    suspendStartMs_ = nowMs;
    suspended_ = true;
  }

  void setOverlayVisible(bool visible) { app_.setOverlayVisible(visible); }

  bool onInputPoll(uint32_t nowMs,
                   const road_chase::StickSample& stick,
                   const road_chase::PadEvents& pad,
                   bool keyShortEdge,
                   int& outSwitchSlot) {
    outSwitchSlot = -1;
    if (suspended_) return false;

    dither_gallery::StickSample vbStick{};
    vbStick.online = stick.online;
    vbStick.justConnected = stick.justConnected;
    vbStick.buttonDown = stick.buttonDown;
    vbStick.clickEdge = stick.clickEdge;
    vbStick.rawX = stick.rawX;
    vbStick.rawY = stick.rawY;
    vbStick.fwMajor = stick.fwMajor;
    vbStick.fwMinor = stick.fwMinor;
    vbStick.vx = stick.vx;
    vbStick.vy = stick.vy;

    dither_gallery::PadEvents vbPad{};
    vbPad.online = pad.online;
    vbPad.justConnected = pad.justConnected;
    vbPad.a = pad.a;
    vbPad.b = pad.b;
    vbPad.x = pad.x;
    vbPad.y = pad.y;
    vbPad.select = pad.select;
    vbPad.start = pad.start;
    vbPad.downMask = pad.downMask;
    vbPad.rawX = pad.rawX;
    vbPad.rawY = pad.rawY;
    vbPad.vx = pad.vx;
    vbPad.vy = pad.vy;

    app_.onInputPoll(virtualNow(nowMs), vbStick, vbPad, false);
    if (keyShortEdge) {
      app_.onKeyNext();
    }
    return app_.consumeSuiteAppSwitch(outSwitchSlot);
  }

  void takeSnapshot(uint32_t snapNowMs,
                    bool suiteOverlayVisible,
                    vibes_app::VibesSnapshot& out,
                    uint32_t& outVirtualMs) {
    const uint32_t vNow = virtualNow(suspended_ ? suspendStartMs_ : snapNowMs);
    app_.takeSnapshot(vNow, out);
    out.overlayVisible = suiteOverlayVisible;
    outVirtualMs = vNow;
  }

  uint32_t virtualNow(uint32_t nowMs) const { return uint32_t(nowMs - suspendedOffsetMs_); }
  bool isSuspended() const { return suspended_; }
  vibes_app::VibesApp& app() { return app_; }
  const vibes_app::VibesApp& app() const { return app_; }

  static void renderToDisplayFrame(const vibes_app::VibesSnapshot& snap,
                                   uint32_t virtualMs,
                                   road_chase::DisplayFrame& out,
                                   SuiteRenderScratch& scratch,
                                   uint32_t* outContentHash = nullptr) {
    scratch.ensureVibesInitialized();
    scratch.lastFrameTimings = dither_gallery::RenderPhaseTimingsUs{};
    if (scratch.vibesEngine.valid()) {
      scratch.vibesEngine.beginFrameTimings();
      if (scratch.lastActiveRenderer != 2u) {
        scratch.vibesLastSceneEpoch = 0u;
        scratch.vibesLastReinitEpoch = 0u;
        scratch.vibesLastVirtualMs = virtualMs;
        scratch.ditherEngine.resetZoom();  // Gallery viewport is app-local; Vibes starts at native scale.
        scratch.ditherEngine.invalidateBinaryCache();
        scratch.lastActiveRenderer = 2u;
      }
      const uint32_t dt = uint32_t(virtualMs - scratch.vibesLastVirtualMs);
      scratch.vibesLastVirtualMs = virtualMs;
      const bool willStep =
          (!snap.menuOpen && snap.mode != vibes_app::VibesMode::Browse &&
           snap.mode != vibes_app::VibesMode::Info && snap.isPlaying && dt > 0);
      vibes_app::VibesApp::syncEngine(
          snap, scratch.vibesEngine, &scratch.vibesLastSceneEpoch, &scratch.vibesLastReinitEpoch, willStep);
      if (willStep) {
        scratch.vibesEngine.step(dt);
      }
    }
    vibes_app::renderVibesFrame(snap,
                                scratch.vibesEngine,
                                scratch.ditherFrame,
                                scratch.ditherEngine.binaryScratch(),
                                outContentHash,
                                nullptr);
    if (scratch.vibesEngine.valid()) {
      scratch.lastFrameTimings = scratch.vibesEngine.lastTimingsUs();
    }
    static_assert(sizeof(out.bytes) == sizeof(scratch.ditherFrame.bytes),
                  "400x300 1-bit DisplayFrame layout mismatch");
    std::memcpy(out.bytes, scratch.ditherFrame.bytes, sizeof(out.bytes));
  }

 private:
  vibes_app::VibesApp app_{};
  uint32_t suspendStartMs_ = 0;
  uint32_t suspendedOffsetMs_ = 0;
  bool suspended_ = false;
};

}  // namespace rlcd_suite
