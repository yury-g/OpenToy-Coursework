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

#if __has_include("dg/DitherGalleryUI.h")
#include "dg/DitherGalleryUI.h"
#else
#include "../../../dither-gallery/engine/DitherGalleryUI.h"
#endif

#include <cstdint>
#include <cstring>

namespace rlcd_suite {

// Non-invasive suite adapter hosting portable DitherGalleryApp state under stateMutex,
// while rendering occurs in display-task-owned SuiteRenderScratch outside stateMutex.
class DitherSuiteAdapter {
 public:
  void reset(uint32_t nowMs, uint32_t seed = 0xD174E201u) {
    static const char* const kSuiteAppLabels[4] = {"ROADCHASE", "EYES 1", "DITHER", "VIBES"};
    app_.reset(nowMs, seed);
    app_.setSuiteHosted(true);
    app_.setSuiteApps(kSuiteAppLabels, 4, 2);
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

  // Translates RoadChase/Suite controller structs into DitherGallery controller structs.
  // Returns true if user selected another suite app via Dither's in-app Apps menu (`outAppSlot`).
  bool onInputPoll(uint32_t nowMs,
                   const road_chase::StickSample& stick,
                   const road_chase::PadEvents& pad,
                   bool keyShortEdge,
                   int& outSwitchSlot) {
    outSwitchSlot = -1;
    if (suspended_) return false;

    dither_gallery::StickSample dgStick{};
    dgStick.online = stick.online;
    dgStick.justConnected = stick.justConnected;
    dgStick.buttonDown = stick.buttonDown;
    dgStick.clickEdge = stick.clickEdge;
    dgStick.rawX = stick.rawX;
    dgStick.rawY = stick.rawY;
    dgStick.fwMajor = stick.fwMajor;
    dgStick.fwMinor = stick.fwMinor;
    dgStick.vx = stick.vx;
    dgStick.vy = stick.vy;

    dither_gallery::PadEvents dgPad{};
    dgPad.online = pad.online;
    dgPad.justConnected = pad.justConnected;
    dgPad.a = pad.a;
    dgPad.b = pad.b;
    dgPad.x = pad.x;
    dgPad.y = pad.y;
    dgPad.select = pad.select;
    dgPad.start = pad.start;
    dgPad.downMask = pad.downMask;
    dgPad.rawX = pad.rawX;
    dgPad.rawY = pad.rawY;
    dgPad.vx = pad.vx;
    dgPad.vy = pad.vy;

    app_.onInputPoll(virtualNow(nowMs), dgStick, dgPad, false);
    if (keyShortEdge) {
      app_.onKeyNextEffect();
    }
    return app_.consumeSuiteAppSwitch(outSwitchSlot);
  }

  void takeSnapshot(uint32_t snapNowMs,
                    bool suiteOverlayVisible,
                    dither_gallery::GallerySnapshot& out,
                    uint32_t& outVirtualMs) {
    const uint32_t vNow = virtualNow(suspended_ ? suspendStartMs_ : snapNowMs);
    app_.takeSnapshot(vNow, out);
    out.overlayVisible = suiteOverlayVisible;
    outVirtualMs = vNow;
  }

  uint32_t virtualNow(uint32_t nowMs) const { return uint32_t(nowMs - suspendedOffsetMs_); }
  bool isSuspended() const { return suspended_; }
  dither_gallery::DitherGalleryApp& app() { return app_; }
  const dither_gallery::DitherGalleryApp& app() const { return app_; }

  static void renderToDisplayFrame(const dither_gallery::GallerySnapshot& snap,
                                   uint32_t virtualMs,
                                   road_chase::DisplayFrame& out,
                                   SuiteRenderScratch& scratch,
                                   uint32_t* outContentHash = nullptr) {
    scratch.ensureDitherInitialized();
    scratch.lastFrameTimings = dither_gallery::RenderPhaseTimingsUs{};
    if (scratch.ditherEngine.valid()) {
      scratch.ditherEngine.beginFrameTimings();
      if (scratch.lastActiveRenderer != 1u) {
        scratch.ditherLastEffectEpoch = 0u;
        scratch.ditherLastReinitEpoch = 0u;
        scratch.ditherLastVirtualMs = virtualMs;
        scratch.ditherEngine.invalidateBinaryCache();
        scratch.lastActiveRenderer = 1u;
      }
      dither_gallery::DitherGalleryApp::syncEngine(
          snap, scratch.ditherEngine, &scratch.ditherLastEffectEpoch, &scratch.ditherLastReinitEpoch);
      const uint32_t dt = uint32_t(virtualMs - scratch.ditherLastVirtualMs);
      scratch.ditherLastVirtualMs = virtualMs;
      if (!snap.menuOpen && snap.isPlaying && dt > 0) {
        scratch.ditherEngine.step(dt);
      }
    }
    dither_gallery::renderGalleryFrame(
        snap, scratch.ditherEngine, scratch.ditherFrame, nullptr, outContentHash, nullptr);
    if (scratch.ditherEngine.valid()) {
      scratch.lastFrameTimings = scratch.ditherEngine.lastTimingsUs();
    }
    static_assert(sizeof(out.bytes) == sizeof(scratch.ditherFrame.bytes),
                  "400x300 1-bit DisplayFrame layout mismatch");
    std::memcpy(out.bytes, scratch.ditherFrame.bytes, sizeof(out.bytes));
  }

 private:
  dither_gallery::DitherGalleryApp app_{};
  uint32_t suspendStartMs_ = 0;
  uint32_t suspendedOffsetMs_ = 0;
  bool suspended_ = false;
};

}  // namespace rlcd_suite
