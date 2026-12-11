// SPDX-License-Identifier: MIT
#pragma once

#include "Ws7MultiTouch.h"
#include "Ws7SuiteMetadata.h"

#if __has_include("rlcd_suite/DitherSuiteAdapter.h")
#include "rlcd_suite/DitherSuiteAdapter.h"
#include "rlcd_suite/EyesAdapter.h"
#include "rlcd_suite/RoadChaseAdapter.h"
#include "rlcd_suite/SuiteRenderScratch.h"
#include "rlcd_suite/VibesSuiteAdapter.h"
#elif __has_include("../../../../waveshare-rlcd-4.2/firmware/RlcdSuite/RoadChaseAdapter.h")
#include "../../../../waveshare-rlcd-4.2/firmware/RlcdSuite/DitherSuiteAdapter.h"
#include "../../../../waveshare-rlcd-4.2/firmware/RlcdSuite/EyesAdapter.h"
#include "../../../../waveshare-rlcd-4.2/firmware/RlcdSuite/RoadChaseAdapter.h"
#include "../../../../waveshare-rlcd-4.2/firmware/RlcdSuite/SuiteRenderScratch.h"
#include "../../../../waveshare-rlcd-4.2/firmware/RlcdSuite/VibesSuiteAdapter.h"
#endif

#if __has_include("ws7_delsarte/Ws7DelsarteLogic.h")
#include "ws7_delsarte/Ws7DelsarteLogic.h"
#include "ws7_delsarte/ws7_delsarte_pack.h"
#elif __has_include("../../../delsarte-loop/firmware/Waveshare7DelsarteLoop/Ws7DelsarteLogic.h")
#include "../../../delsarte-loop/firmware/Waveshare7DelsarteLoop/Ws7DelsarteLogic.h"
#include "../../../delsarte-loop/firmware/Waveshare7DelsarteLoop/ws7_delsarte_pack.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ws7_suite {

struct Ws7RailHighlight {
  bool apps = false;
  bool pause = false;
  bool steerPad = false;
  bool steerLeft = false;
  bool steerRight = false;
  bool hud = false;
  bool mode = false;
  bool autoFire = false;
  bool wpn = false;
  bool special = false;
  bool fire = false;
  bool restart = false;
};

enum class FrameWriteResult : uint8_t {
  SkippedUnchanged = 0,
  Updated,
  WriteFailed,
};

struct Ws7SuiteTelemetry {
  uint32_t framesAttempted = 0U;
  uint32_t fbUpdatesCompleted = 0U;
  uint32_t fbUpdatesSkippedUnchanged = 0U;
  uint32_t fbWriteFailures = 0U;
  uint32_t fbUpdateFps = 0U;
  uint32_t lastComposeUs = 0U;
  uint32_t maxComposeUs = 0U;
  uint32_t lastDrawBitmapUs = 0U;
  uint32_t maxDrawBitmapUs = 0U;
  uint32_t lastInputToFbUpdateMs = 0U;
  uint32_t maxInputToFbUpdateMs = 0U;
  uint32_t touchSamples = 0U;
  uint32_t touchContacts = 0U;
  uint32_t staleClears = 0U;
};

class Ws7SuiteRouter {
 public:
  void reset(uint32_t nowMs, uint32_t seed = 0x70570101u) {
    activeApp_ = WS7_APP_ROADCHASE;
    pickerOpen_ = false;
    overlayVisible_ = false;
    autoFireAssist_ = true;
    hasSynSteer_ = false;
    synSteerVx_ = 0.0f;
    synSteerVy_ = 0.0f;
    synFireHold_ = false;

    roadChase_.reset(nowMs, seed);
    // Start RoadChase immediately in playable CREATIVE mode for instant touch-first action.
    roadChase_.game().newGame(road_chase::MODE_CREATIVE);
    roadChase_.enter(nowMs, false);

    eyes_.reset(nowMs, seed ^ 0x51A7u);
    dither_.reset(nowMs, seed ^ 0xD174u);
    vibes_.reset(nowMs, seed ^ 0x561Bu);
    delsarte_ = ws7_delsarte::Controller(ws7_pack::ANCHOR_X16, ws7_pack::ANCHOR_Y16, nowMs);

    touchState_.clear();
    railHighlight_ = Ws7RailHighlight{};
    lastTouchDown_ = false;
    prevTouchX_ = -1;
    prevTouchY_ = -1;
    prevRailActionBits_ = 0U;
    eyesDragActive_ = false;
    eyesDownX_ = -1;
    eyesDownY_ = -1;

    telemetry_ = Ws7SuiteTelemetry{};
    fpsWindowStartMs_ = nowMs;
    fpsWindowCompleted_ = 0U;
    pendingInputTimestampMs_ = 0U;
    hasPendingInputLatency_ = false;
    lastSourceHash_ = 0U;
    hasSourceHash_ = false;
    lastCommittedFbHash_ = 0U;
    hasCommittedFbHash_ = false;
    retryPendingWrite_ = false;
    dirty_ = true;
  }

  void setActiveApp(Ws7AppId nextApp, uint32_t nowMs) {
    if (uint8_t(nextApp) >= kWs7AppCount) nextApp = WS7_APP_ROADCHASE;
    if (activeApp_ == nextApp && !pickerOpen_) return;

    if (activeApp_ == WS7_APP_ROADCHASE && nextApp != WS7_APP_ROADCHASE) {
      roadChase_.suspend(nowMs);
    } else if (activeApp_ == WS7_APP_EYES1) {
      eyes_.suspend(nowMs);
    } else if (activeApp_ == WS7_APP_DITHER) {
      dither_.suspend(nowMs);
    } else if (activeApp_ == WS7_APP_VIBES) {
      vibes_.suspend(nowMs);
    }

    activeApp_ = nextApp;
    pickerOpen_ = false;

    if (activeApp_ == WS7_APP_ROADCHASE) {
      roadChase_.enter(nowMs, false);
    } else if (activeApp_ == WS7_APP_EYES1) {
      eyes_.enter(nowMs);
    } else if (activeApp_ == WS7_APP_DITHER) {
      dither_.enter(nowMs, false);
    } else if (activeApp_ == WS7_APP_VIBES) {
      vibes_.enter(nowMs, false);
      if (vibes_.app().mode() == vibes_app::VibesMode::Browse) {
        road_chase::StickSample st{};
        road_chase::PadEvents pd{};
        pd.online = true;
        int dummy = -1;
        // Clear any enter-latched pad mask first, then press A to jump straight into Live art.
        vibes_.onInputPoll(nowMs, st, pd, false, dummy);
        pd.a = true;
        pd.downMask = (1u << road_chase::kPinA);
        vibes_.onInputPoll(nowMs + 1U, st, pd, false, dummy);
        pd.a = false;
        pd.downMask = 0U;
        vibes_.onInputPoll(nowMs + 2U, st, pd, false, dummy);
      }
    } else if (activeApp_ == WS7_APP_DELSARTE) {
      delsarte_.onTouch(false, -1, -1, nowMs);
    }
    invalidateFrameHashes();
  }

  void openPicker(uint32_t nowMs) {
    if (!pickerOpen_) {
      if (activeApp_ == WS7_APP_ROADCHASE) {
        roadChase_.suspend(nowMs);
      } else if (activeApp_ == WS7_APP_EYES1) {
        eyes_.suspend(nowMs);
      } else if (activeApp_ == WS7_APP_DITHER) {
        dither_.suspend(nowMs);
      } else if (activeApp_ == WS7_APP_VIBES) {
        vibes_.suspend(nowMs);
      }
      pickerOpen_ = true;
      invalidateFrameHashes();
    }
  }

  void closePicker(uint32_t nowMs) {
    if (!pickerOpen_) return;
    pickerOpen_ = false;
    if (activeApp_ == WS7_APP_ROADCHASE) {
      roadChase_.enter(nowMs, false);
    } else if (activeApp_ == WS7_APP_EYES1) {
      eyes_.enter(nowMs);
    } else if (activeApp_ == WS7_APP_DITHER) {
      dither_.enter(nowMs, false);
    } else if (activeApp_ == WS7_APP_VIBES) {
      vibes_.enter(nowMs, false);
    }
    invalidateFrameHashes();
  }

  void toggleOverlay() {
    overlayVisible_ = !overlayVisible_;
    invalidateFrameHashes();
  }

  void toggleAutoFireAssist() {
    autoFireAssist_ = !autoFireAssist_;
    invalidateFrameHashes();
  }

  void cycleRoadChaseMode(uint32_t nowMs) {
    auto& g = roadChase_.game();
    if (g.mode == road_chase::MODE_CREATIVE) {
      g.newGame(road_chase::MODE_NORMAL);
    } else if (g.mode == road_chase::MODE_NORMAL) {
      g.newGame(road_chase::MODE_AUTO);
    } else {
      g.newGame(road_chase::MODE_CREATIVE);
    }
    roadChase_.enter(nowMs, false);
    invalidateFrameHashes();
  }

  void toggleRoadChasePause(uint32_t nowMs) {
    if (activeApp_ != WS7_APP_ROADCHASE) return;
    if (pickerOpen_) {
      closePicker(nowMs);
      return;
    }
    road_chase::StickSample st{};
    st.online = true;
    road_chase::PadEvents pd{};
    pd.online = true;
    pd.start = true;
    pd.downMask = (1u << road_chase::kPinStart);
    roadChase_.onInputPoll(nowMs, st, pd);
    invalidateFrameHashes();
  }

  void setSyntheticControl(float vx, float vy, bool fireHold) {
    hasSynSteer_ = (std::fabs(vx) > 0.01f || std::fabs(vy) > 0.01f || fireHold);
    synSteerVx_ = std::max(-1.0f, std::min(1.0f, vx));
    synSteerVy_ = std::max(-1.0f, std::min(1.0f, vy));
    synFireHold_ = fireHold;
    invalidateFrameHashes();
  }

  void stepTouchAndLogic(uint32_t nowMs, const MultiTouchFrame& touchFrame, bool touchSampled) {
    if (touchSampled) {
      telemetry_.touchSamples++;
      if (touchFrame.status == MultiTouchStatus::Contact) {
        telemetry_.touchContacts += touchFrame.count;
      }
      touchState_.applyFrame(touchFrame, nowMs);
    } else {
      touchState_.expireIfStale(nowMs);
    }
    telemetry_.staleClears = touchState_.staleClearedCount;

    const bool anyDown = touchState_.anyDown && touchState_.count > 0U;
    const int p0x = anyDown ? touchState_.points[0].x : -1;
    const int p0y = anyDown ? touchState_.points[0].y : -1;
    const bool newTap = anyDown && !lastTouchDown_;

    if (newTap || anyDown) {
      if (!hasPendingInputLatency_) {
        pendingInputTimestampMs_ = nowMs;
        hasPendingInputLatency_ = true;
      }
    }

    if (pickerOpen_) {
      railHighlight_ = Ws7RailHighlight{};
      if (newTap) {
        handlePickerTap(p0x, p0y, nowMs);
      }
      lastTouchDown_ = anyDown;
      prevTouchX_ = p0x;
      prevTouchY_ = p0y;
      return;
    }

    if (activeApp_ == WS7_APP_ROADCHASE) {
      stepRoadChaseTouch(nowMs, anyDown, newTap);
    } else if (activeApp_ == WS7_APP_DELSARTE) {
      stepDelsarteTouch(nowMs, anyDown, newTap, p0x, p0y);
    } else {
      stepRlcPortedTouch(nowMs, anyDown, newTap, p0x, p0y);
    }

    lastTouchDown_ = anyDown;
    prevTouchX_ = p0x;
    prevTouchY_ = p0y;
  }

  bool renderFrame(uint32_t nowMs,
                   rlcd_suite::SuiteRenderScratch& scratch,
                   road_chase::DisplayFrame& outRlcdFrame,
                   uint32_t* outSourceHash = nullptr) {
    const bool forceCompose = dirty_ || retryPendingWrite_ || !hasCommittedFbHash_;
    if (pickerOpen_) {
      if (!forceCompose) {
        if (outSourceHash) *outSourceHash = lastSourceHash_;
        return false;
      }
      outRlcdFrame.clearWhite();
      lastSourceHash_ = 0U;
      hasSourceHash_ = false;
      if (outSourceHash) *outSourceHash = 0U;
      return true;
    }
    if (activeApp_ == WS7_APP_ROADCHASE) {
      road_chase::RoadChaseSnapshot snap{};
      roadChase_.takeSnapshot(nowMs, snap);
      snap.overlayVisible = false; // Full 640x480 playfield without RLCD mini-bar clutter.
      uint32_t h = 0U;
      road_chase::renderDisplayFrameWithContentHash(snap, outRlcdFrame, &h);
      const bool srcChanged = !hasSourceHash_ || (h != lastSourceHash_);
      lastSourceHash_ = h;
      hasSourceHash_ = true;
      if (outSourceHash) *outSourceHash = h;
      return srcChanged || forceCompose;
    }
    if (activeApp_ == WS7_APP_EYES1) {
      eyes_.renderToDisplayFrame(eyes_.pose(), eyes_.virtualNow(nowMs), false, outRlcdFrame, scratch);
      const uint32_t h = hashRlcdBytes32(outRlcdFrame.bytes, sizeof(outRlcdFrame.bytes));
      const bool srcChanged = !hasSourceHash_ || (h != lastSourceHash_);
      lastSourceHash_ = h;
      hasSourceHash_ = true;
      if (outSourceHash) *outSourceHash = h;
      return srcChanged || forceCompose;
    }
    if (activeApp_ == WS7_APP_DITHER) {
      dither_gallery::GallerySnapshot snap{};
      uint32_t vms = 0U;
      dither_.takeSnapshot(nowMs, false, snap, vms);
      uint32_t h = 0U;
      dither_.renderToDisplayFrame(snap, vms, outRlcdFrame, scratch, &h);
      const bool srcChanged = !hasSourceHash_ || (h != lastSourceHash_);
      lastSourceHash_ = h;
      hasSourceHash_ = true;
      if (outSourceHash) *outSourceHash = h;
      return srcChanged || forceCompose;
    }
    if (activeApp_ == WS7_APP_VIBES) {
      vibes_app::VibesSnapshot snap{};
      uint32_t vms = 0U;
      vibes_.takeSnapshot(nowMs, false, snap, vms);
      uint32_t h = 0U;
      vibes_.renderToDisplayFrame(snap, vms, outRlcdFrame, scratch, &h);
      const bool srcChanged = !hasSourceHash_ || (h != lastSourceHash_);
      lastSourceHash_ = h;
      hasSourceHash_ = true;
      if (outSourceHash) *outSourceHash = h;
      return srcChanged || forceCompose;
    }
    // DELSARTE renders directly from ws7_pack in Ws7SuiteCompositor.
    if (outSourceHash) *outSourceHash = 0U;
    return forceCompose || delsarte_.isAnimating();
  }

  bool shouldWriteFramebuffer(uint32_t composedFbHash, bool forceDraw) const {
    return forceDraw || retryPendingWrite_ || !hasCommittedFbHash_ ||
           (composedFbHash != lastCommittedFbHash_);
  }

  void recordFramebufferResult(uint32_t doneMs,
                               uint32_t composeUs,
                               uint32_t drawBitmapUs,
                               uint32_t composedFbHash,
                               FrameWriteResult result) {
    telemetry_.framesAttempted++;
    if (result == FrameWriteResult::Updated) {
      telemetry_.fbUpdatesCompleted++;
      fpsWindowCompleted_++;
      lastCommittedFbHash_ = composedFbHash;
      hasCommittedFbHash_ = true;
      dirty_ = false;
      retryPendingWrite_ = false;
      if (hasPendingInputLatency_) {
        const uint32_t latMs = static_cast<uint32_t>(doneMs - pendingInputTimestampMs_);
        telemetry_.lastInputToFbUpdateMs = latMs;
        if (latMs > telemetry_.maxInputToFbUpdateMs) telemetry_.maxInputToFbUpdateMs = latMs;
        hasPendingInputLatency_ = false;
      }
    } else if (result == FrameWriteResult::WriteFailed) {
      telemetry_.fbWriteFailures++;
      retryPendingWrite_ = true;
      dirty_ = true;
    } else {
      telemetry_.fbUpdatesSkippedUnchanged++;
      if (!retryPendingWrite_) {
        dirty_ = false;
      }
    }
    telemetry_.lastComposeUs = composeUs;
    if (composeUs > telemetry_.maxComposeUs) telemetry_.maxComposeUs = composeUs;
    telemetry_.lastDrawBitmapUs = drawBitmapUs;
    if (drawBitmapUs > telemetry_.maxDrawBitmapUs) telemetry_.maxDrawBitmapUs = drawBitmapUs;

    const uint32_t elapsed = static_cast<uint32_t>(doneMs - fpsWindowStartMs_);
    if (elapsed >= 1000U) {
      telemetry_.fbUpdateFps = (fpsWindowCompleted_ * 1000U + elapsed / 2U) / elapsed;
      fpsWindowStartMs_ = doneMs;
      fpsWindowCompleted_ = 0U;
    } else if (telemetry_.fbUpdatesCompleted > 0U && telemetry_.fbUpdateFps == 0U && elapsed >= 250U) {
      telemetry_.fbUpdateFps = (fpsWindowCompleted_ * 1000U + elapsed / 2U) / elapsed;
    }

    if (activeApp_ == WS7_APP_ROADCHASE && !pickerOpen_) {
      road_chase::RoadChaseSnapshot snap{};
      roadChase_.takeSnapshot(doneMs, snap);
      roadChase_.completeDisplayFrame(doneMs, (composeUs + drawBitmapUs) / 1000U,
                                      result == FrameWriteResult::Updated, snap);
    }
  }

  Ws7AppId activeApp() const { return activeApp_; }
  bool pickerOpen() const { return pickerOpen_; }
  bool overlayVisible() const { return overlayVisible_; }
  bool autoFireAssist() const { return autoFireAssist_; }
  const Ws7RailHighlight& railHighlight() const { return railHighlight_; }
  const Ws7SuiteTelemetry& telemetry() const { return telemetry_; }
  const rlcd_suite::RoadChaseAdapter& roadChase() const { return roadChase_; }
  rlcd_suite::RoadChaseAdapter& roadChase() { return roadChase_; }
  const rlcd_suite::EyesAdapter& eyes() const { return eyes_; }
  const rlcd_suite::DitherSuiteAdapter& dither() const { return dither_; }
  const rlcd_suite::VibesSuiteAdapter& vibes() const { return vibes_; }
  const ws7_delsarte::Controller& delsarte() const { return delsarte_; }
  ws7_delsarte::Controller& delsarte() { return delsarte_; }
  bool hasPendingDirty() const { return dirty_; }
  void markDirty() { dirty_ = true; }

 private:
  void handlePickerTap(int x, int y, uint32_t nowMs) {
    // Resume button or outside cards returns cleanly to current app.
    if (x >= 260 && x < 540 && y >= 404 && y < 454) {
      closePicker(nowMs);
      return;
    }
    if (x >= 600 && x < 760 && y >= 404 && y < 454) {
      toggleOverlay();
      return;
    }
    for (size_t i = 0; i < kWs7AppCount; ++i) {
      const int row = int(i) / 3;
      const int col = int(i) % 3;
      const int cx = 44 + col * 244;
      const int cy = 88 + row * 144;
      if (x >= cx && x < cx + 224 && y >= cy && y < cy + 124) {
        setActiveApp(Ws7AppId(i), nowMs);
        return;
      }
    }
  }

  void stepRoadChaseTouch(uint32_t nowMs, bool anyDown, bool newTap) {
    Ws7RailHighlight hl{};
    road_chase::StickSample stick{};
    road_chase::PadEvents pad{};
    stick.online = true;
    pad.online = true;

    float steerX = 0.0f;
    float speedY = 0.0f;
    bool fireHeld = (autoFireAssist_ && roadChase_.game().state == road_chase::ST_PLAY &&
                     roadChase_.game().mode != road_chase::MODE_AUTO);
    bool wpnHeld = false;
    bool specHeld = false;
    bool pauseHeld = false;
    bool appsTapped = false;
    bool hudTapped = false;
    bool modeTapped = false;
    bool afTapped = false;
    bool playfieldTapped = false;
    bool restartHeld = false;

    for (uint8_t i = 0; i < touchState_.count && i < GT911_MAX_POINTS; ++i) {
      const int x = touchState_.points[i].x;
      const int y = touchState_.points[i].y;

      if (x < RAIL_W) {
        if (y < 64) {
          hl.apps = true;
          appsTapped = true;
        } else if (y < 132) {
          hl.pause = true;
          pauseHeld = true;
        } else if (y < 328) {
          hl.steerPad = true;
          const float normX = std::max(-1.0f, std::min(1.0f, (float(x) - 40.0f) / 32.0f));
          const float normY = std::max(-1.0f, std::min(1.0f, (232.0f - float(y)) / 84.0f));
          steerX = (std::fabs(normX) < 0.12f) ? 0.0f : normX;
          speedY = (std::fabs(normY) < 0.15f) ? 0.0f : normY;
        } else if (y < 404) {
          hl.steerLeft = true;
          steerX = -1.0f;
        } else {
          hl.steerRight = true;
          steerX = 1.0f;
        }
      } else if (x >= (SCREEN_W - RAIL_W)) {
        if (y < 64) {
          hl.hud = true;
          hudTapped = true;
        } else if (y < 136) {
          hl.mode = true;
          modeTapped = true;
        } else if (y < 208) {
          hl.autoFire = true;
          afTapped = true;
        } else if (y < 280) {
          hl.wpn = true;
          wpnHeld = true;
        } else if (y < 376) {
          hl.special = true;
          specHeld = true;
        } else {
          hl.fire = true;
          fireHeld = true;
        }
      } else {
        playfieldTapped = true;
        if (roadChase_.game().state == road_chase::ST_PLAY) {
          const float frac = std::max(0.0f, std::min(1.0f, float(x - VIEWPORT_X0) / float(VIEWPORT_W)));
          const float targetB = road_chase::RoadChaseGame::ROAD_L +
                                frac * (road_chase::RoadChaseGame::ROAD_R - road_chase::RoadChaseGame::ROAD_L);
          steerX = std::max(-1.0f, std::min(1.0f, (targetB - roadChase_.game().pl.b) * 1.4f));
          const float yDelta = (300.0f - float(y)) / 180.0f;
          if (std::fabs(yDelta) > 0.25f) {
            speedY = std::max(-1.0f, std::min(1.0f, yDelta));
          }
        }
      }
    }

    if (hasSynSteer_) {
      if (std::fabs(steerX) < 0.01f) steerX = synSteerVx_;
      if (std::fabs(speedY) < 0.01f) speedY = synSteerVy_;
      if (synFireHold_) fireHeld = true;
    }

    if (std::memcmp(&hl, &railHighlight_, sizeof(hl)) != 0) {
      dirty_ = true;
    }
    railHighlight_ = hl;

    const uint32_t actionBits =
        (appsTapped ? 1u : 0u) | (hudTapped ? 2u : 0u) | (modeTapped ? 4u : 0u) |
        (afTapped ? 8u : 0u) | (pauseHeld ? 16u : 0u) | (wpnHeld ? 32u : 0u) |
        (specHeld ? 64u : 0u) | (playfieldTapped ? 128u : 0u) | (restartHeld ? 256u : 0u);
    const uint32_t rising = actionBits & ~prevRailActionBits_;
    prevRailActionBits_ = actionBits;

    if ((rising & 1u) != 0u) {
      openPicker(nowMs);
      return;
    }
    if ((rising & 2u) != 0u) {
      toggleOverlay();
    }
    if ((rising & 4u) != 0u) {
      cycleRoadChaseMode(nowMs);
    }
    if ((rising & 8u) != 0u) {
      toggleAutoFireAssist();
    }

    const auto stNow = roadChase_.game().state;
    if ((rising & 16u) != 0u || ((rising & 128u) != 0u && stNow != road_chase::ST_PLAY)) {
      pad.start = true;
      pad.downMask |= (1u << road_chase::kPinStart);
      if (stNow == road_chase::ST_TITLE || stNow == road_chase::ST_OVER || stNow == road_chase::ST_HELP) {
        pad.a = true;
        pad.downMask |= (1u << road_chase::kPinA);
      }
    }
    if ((rising & 32u) != 0u) {
      pad.select = true;
      pad.downMask |= (1u << road_chase::kPinSelect);
    }
    if ((rising & 64u) != 0u) {
      pad.x = true;
      pad.downMask |= (1u << road_chase::kPinX);
    }
    if (fireHeld) {
      pad.a = true;
      pad.downMask |= (1u << road_chase::kPinA);
    }
    if (speedY < -0.55f) {
      pad.downMask |= (1u << road_chase::kPinB);
    }
    stick.vx = steerX;
    stick.vy = speedY;

    roadChase_.onInputPoll(nowMs, stick, pad);
    if (anyDown || newTap || roadChase_.game().state == road_chase::ST_PLAY) {
      dirty_ = true;
    }
  }

  void stepDelsarteTouch(uint32_t nowMs, bool anyDown, bool newTap, int p0x, int p0y) {
    if (newTap && p0x < 80 && p0y < 40) {
      openPicker(nowMs);
      return;
    }
    if (overlayVisible_ && newTap && p0x >= 704 && p0y < 52) {
      toggleOverlay();
      return;
    }
    if (delsarte_.onTouch(anyDown, p0x, p0y, nowMs)) {
      dirty_ = true;
    }
    if (delsarte_.tick(nowMs)) {
      dirty_ = true;
    }
  }

  void stepRlcPortedTouch(uint32_t nowMs, bool anyDown, bool newTap, int p0x, int p0y) {
    if (newTap && p0x < 80 && p0y < 52) {
      openPicker(nowMs);
      return;
    }
    if (overlayVisible_ && newTap && p0x >= 704 && p0y < 52) {
      toggleOverlay();
      return;
    }

    road_chase::StickSample stick{};
    road_chase::PadEvents pad{};
    stick.online = anyDown || (activeApp_ == WS7_APP_EYES1 && eyesDragActive_);
    pad.online = true;
    bool keyNextEdge = false;

    if (activeApp_ == WS7_APP_EYES1) {
      if (newTap && p0x >= 680 && p0y >= 420) {
        pad.select = true;
        pad.downMask |= (1u << road_chase::kPinSelect);
      } else if (anyDown) {
        if (newTap) {
          eyesDragActive_ = true;
          eyesDownX_ = p0x;
          eyesDownY_ = p0y;
        }
        const float relX = std::max(-1.0f, std::min(1.0f, (float(p0x) - 400.0f) / 300.0f));
        const float relY = std::max(-1.0f, std::min(1.0f, (240.0f - float(p0y)) / 220.0f));
        pad.vx = relX;
        pad.vy = relY;
        if (newTap && p0x >= VIEWPORT_X0 && p0x < VIEWPORT_X0 + VIEWPORT_W) {
          stick.clickEdge = true;
        }
      } else {
        eyesDragActive_ = false;
      }
      eyes_.onInputPoll(nowMs, stick, pad);
      if (anyDown || newTap) {
        dirty_ = true;
      }
    } else {
      // DITHER / VIBES touch zones: right rail cycles next scene/effect, left rail cycles algo/style, center toggles play/pause.
      if (newTap) {
        if (p0x >= 704 && p0y >= 96) {
          keyNextEdge = true;
        } else if (p0x < 96 && p0y >= 96) {
          pad.b = true;
          pad.downMask |= (1u << road_chase::kPinB);
        } else if (p0x >= VIEWPORT_X0 && p0x < VIEWPORT_X0 + VIEWPORT_W) {
          pad.a = true;
          pad.downMask |= (1u << road_chase::kPinA);
        }
        dirty_ = true;
      }
      int dummySlot = -1;
      if (activeApp_ == WS7_APP_DITHER) {
        dither_.onInputPoll(nowMs, stick, pad, keyNextEdge, dummySlot);
      } else {
        vibes_.onInputPoll(nowMs, stick, pad, keyNextEdge, dummySlot);
      }
    }
  }

  static inline uint32_t hashRlcdBytes32(const uint8_t* data, size_t len) {
    uint32_t h = 2166136261u;
    for (size_t i = 0U; i < len; ++i) {
      h ^= data[i];
      h *= 16777619u;
    }
    return h ? h : 1u;
  }

  void invalidateFrameHashes() {
    hasSourceHash_ = false;
    dirty_ = true;
  }

  Ws7AppId activeApp_ = WS7_APP_ROADCHASE;
  bool pickerOpen_ = false;
  bool overlayVisible_ = false;
  bool autoFireAssist_ = true;
  bool hasSynSteer_ = false;
  float synSteerVx_ = 0.0f;
  float synSteerVy_ = 0.0f;
  bool synFireHold_ = false;

  rlcd_suite::RoadChaseAdapter roadChase_{};
  rlcd_suite::EyesAdapter eyes_{};
  rlcd_suite::DitherSuiteAdapter dither_{};
  rlcd_suite::VibesSuiteAdapter vibes_{};
  ws7_delsarte::Controller delsarte_{ws7_pack::ANCHOR_X16, ws7_pack::ANCHOR_Y16, 0U};

  TouchTrackerState touchState_{};
  Ws7RailHighlight railHighlight_{};
  bool lastTouchDown_ = false;
  int prevTouchX_ = -1;
  int prevTouchY_ = -1;
  uint32_t prevRailActionBits_ = 0U;
  bool eyesDragActive_ = false;
  int eyesDownX_ = -1;
  int eyesDownY_ = -1;

  Ws7SuiteTelemetry telemetry_{};
  uint32_t fpsWindowStartMs_ = 0U;
  uint32_t fpsWindowCompleted_ = 0U;
  uint32_t pendingInputTimestampMs_ = 0U;
  bool hasPendingInputLatency_ = false;
  uint32_t lastSourceHash_ = 0U;
  bool hasSourceHash_ = false;
  uint32_t lastCommittedFbHash_ = 0U;
  bool hasCommittedFbHash_ = false;
  bool retryPendingWrite_ = false;
  bool dirty_ = true;
};

}  // namespace ws7_suite
