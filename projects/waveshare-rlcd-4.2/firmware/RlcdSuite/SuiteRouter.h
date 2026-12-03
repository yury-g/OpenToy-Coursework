// SPDX-License-Identifier: MIT
#pragma once

#include "DitherSuiteAdapter.h"
#include "EyesAdapter.h"
#include "RoadChaseAdapter.h"
#include "SuiteAccessories.h"
#include "SuiteBattery.h"
#include "SuiteMetadata.h"
#include "SuiteRenderScratch.h"
#include "SuiteSerialCmd.h"
#include "VibesSuiteAdapter.h"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace rlcd_suite {

enum SuiteRoute : uint8_t {
  ROUTE_MENU = 0,
  ROUTE_ROADCHASE = 1,
  ROUTE_EYES1 = 2,
  ROUTE_DITHER = 3,
  ROUTE_VIBES = 4,
};

struct SuiteSnapshot {
  SuiteRoute route = ROUTE_MENU;
  AppSlot selected = APP_ROADCHASE;
  AppSlot lastApp = APP_ROADCHASE;
  bool hasReturnApp = false;
  bool overlayVisible = true;
  bool chordHolding = false;
  float chordProgress = 0.0f;
  bool stickOnline = false;
  bool padOnline = false;
  uint32_t fps = 0;
  uint32_t lastRenderMs = 0;
  uint8_t contentFps = 0;
  dither_gallery::ContentActivityState contentState = dither_gallery::ContentActivityState::Idle;
  uint8_t diagMode = DIAG_OFF;
  bool diagResend = false;
  uint32_t diagMotionPhase = 0u;
  uint32_t sessionGen = 0u;
  bool sensorsModal = false;
  uint8_t sensorsPage = 0u;
  uint8_t sensorsCursor = 0u;
  AccessorySnapshot accessories{};
  char batteryText[12]{};

  road_chase::RoadChaseSnapshot roadChase{};
  feather_face::CompanionPose eyesPose{};
  uint32_t eyesVirtualMs = 0;
  dither_gallery::GallerySnapshot dither{};
  uint32_t ditherVirtualMs = 0;
  vibes_app::VibesSnapshot vibes{};
  uint32_t vibesVirtualMs = 0;
};

struct SuitePerfSnapshot {
  uint32_t grayUs = 0;
  uint32_t zoomUs = 0;
  uint32_t ditherUs = 0;
  uint32_t rasterPackUs = 0;
  uint32_t spiSendUs = 0;
  uint32_t yields = 0;
  uint32_t maxYieldGapUs = 0;
  uint32_t yieldSleepUs = 0;

  uint32_t maxGrayUs = 0;
  uint32_t maxZoomUs = 0;
  uint32_t maxDitherUs = 0;
  uint32_t maxRasterPackUs = 0;
  uint32_t maxSpiSendUs = 0;
  uint32_t maxYieldGapUsPeak = 0;
  uint32_t maxYieldSleepUsPeak = 0;

  uint32_t inputPolls = 0;
  uint32_t lastInputGapMs = 0;
  uint32_t maxInputGapMs = 0;
  uint32_t lastInputAtMs = 0;
  bool hasInput = false;
};

// Portable single-device RLCD suite router, navigation, chord gate, audio muting, and renderer.
class SuiteRouter {
 public:
  static constexpr uint32_t kKeyHoldMs = 800;
  static constexpr uint32_t kKeyDebounceMs = 30;
  static constexpr size_t kReplyCapacity = 640u;
  static constexpr size_t kTelemetryCapacity = 3584u;

  void reset(uint32_t nowMs, uint32_t seed = 0x1234567u) {
    route_ = ROUTE_MENU;
    audioGeneration_ = 0;
    sessionGen_ = 1u;
    selected_ = APP_ROADCHASE;
    lastApp_ = APP_ROADCHASE;
    hasReturnApp_ = false;
    overlayVisible_ = true;

    cadence_.reset(nowMs, road_chase::kDisplayPeriodMs);
    contentFps_.reset(nowMs);
    diagMode_ = DIAG_OFF;
    diagResend_ = false;
    diagMotionPhase_ = 0u;
    lastDisplayCycleMs_ = nowMs;
    hasDisplayCycle_ = false;
    lastTransferMs_ = nowMs;
    hasTransfer_ = false;
    fpsWindowStartMs_ = nowMs;
    fpsWindowTransfers_ = 0;
    fps_ = 0;
    lastRenderMs_ = 0;
    maxRenderMs_ = 0;
    transfers_ = 0;
    skipped_ = 0;
    frames_ = 0;
    lastRenderUs_ = 0;
    maxRenderUs_ = 0;
    lastPackSendUs_ = 0;
    maxPackSendUs_ = 0;
    completedRoute_ = ROUTE_MENU;
    completedDitherEff_ = dither_gallery::EffectId::Plasma;
    completedDitherAlg_ = dither_gallery::AlgorithmId::Bayer4;
    completedDitherEffEp_ = 0;
    completedDitherStateEp_ = 0;
    completedVibesScene_ = 0;
    completedVibesAlg_ = size_t(dither_gallery::AlgorithmId::Bayer4);
    completedVibesSceneEp_ = 0;
    completedVibesStateEp_ = 0;
    perf_ = SuitePerfSnapshot{};

    latchedPadMask_ = road_chase::kPadMask;  // Wait for clean release if anything pressed on reset/boot.
    latchedStickClick_ = true;
    prevPadDown_ = 0u;
    prevStickClick_ = false;
    chordArming_ = false;
    chordTriggered_ = false;
    chordBlocked_ = false;
    chordStartMs_ = 0u;
    pendingSoloBit_ = 0u;
    pendingSoloStartMs_ = 0u;
    menuAxisRepeatAtMs_ = 0u;
    menuAxisDir_ = 0;

    keyRawLast_ = false;
    keyStable_ = false;
    keyDebounceAtMs_ = nowMs;
    keyPressedAtMs_ = nowMs;
    keyHoldFired_ = false;
    keyLatched_ = true;

    stickOnline_ = false;
    padOnline_ = false;
    battery_ = BatteryReading{};
    sensorsModal_ = false;
    sensorsPage_ = 0u;
    sensorsCursor_ = 0u;
    sensorsAxisXDir_ = 0;
    sensorsAxisXRepeatMs_ = 0u;
    sensorsAxisYDir_ = 0;
    sensorsAxisYRepeatMs_ = 0u;
    tiltEnabled_ = false;
    tiltOrientation_ = TiltOrientation::Deg0;
    tiltRecenterSeq_ = 0u;
    appliedRecenterSeq_ = 0u;
    hapticMode_ = HapticMode::Off;
    hapticStopSeq_ = 1u;
    appliedStopSeq_ = 0u;
    hapticTestPending_ = false;
    hapticTestDrive_ = SuiteDa7280Haptic::kFeedbackDriveLow;
    hapticTestMs_ = SuiteDa7280Haptic::kDefaultTestMs;
    sparseHapticPending_ = false;
    sparseHapticDrive_ = SuiteDa7280Haptic::kFeedbackDriveLow;
    sparseHapticMs_ = SuiteDa7280Haptic::kDefaultFeedbackMs;
    accSnap_ = AccessorySnapshot{};
    lastRoadChaseAudioSeq_ = 0u;

    roadChase_.reset(nowMs, seed);
    roadChase_.suspend(nowMs);
    eyes_.reset(nowMs, seed ^ 0x51A7E1E5u);
    eyes_.suspend(nowMs);
    dither_.reset(nowMs, seed ^ 0xD174E201u);
    dither_.suspend(nowMs);
    vibes_.reset(nowMs, seed ^ 0x561B3501u);
    vibes_.suspend(nowMs);
  }

  void toggleOverlay() { setOverlayVisible(!overlayVisible_); }

  void setOverlayVisible(bool visible) {
    overlayVisible_ = visible;
    roadChase_.setOverlayVisible(visible);
    dither_.setOverlayVisible(visible);
    vibes_.setOverlayVisible(visible);
  }

  bool overlayVisible() const { return overlayVisible_; }
  void setBatteryReading(const BatteryReading& reading) { battery_ = reading; }
  const BatteryReading& batteryReading() const { return battery_; }
  void setAccessorySnapshot(const AccessorySnapshot& snap) { accSnap_ = snap; }
  const AccessorySnapshot& accessorySnapshot() const { return accSnap_; }
  bool sensorsModalOpen() const { return route_ == ROUTE_MENU && sensorsModal_; }
  uint8_t sensorsModalPage() const { return sensorsPage_; }
  uint8_t sensorsModalCursor() const { return sensorsCursor_; }
  bool tiltEnabled() const { return tiltEnabled_; }
  TiltOrientation tiltOrientation() const { return tiltOrientation_; }
  HapticMode hapticMode() const { return hapticMode_; }

  struct AccessoryDispatch {
    bool tiltEnabled = false;
    TiltOrientation tiltOrientation = TiltOrientation::Deg0;
    uint32_t recenterSeq = 0u;
    HapticMode hapticMode = HapticMode::Off;
    uint32_t stopSeq = 0u;
    bool runTest = false;
    uint8_t testDrive = 0u;
    uint32_t testMs = 0u;
    bool runSparse = false;
    uint8_t sparseDrive = 0u;
    uint32_t sparseMs = 0u;
  };

  AccessoryDispatch takeAccessoryDispatch() {
    AccessoryDispatch d{};
    d.tiltEnabled = tiltEnabled_;
    d.tiltOrientation = tiltOrientation_;
    d.recenterSeq = tiltRecenterSeq_;
    d.hapticMode = hapticMode_;
    d.stopSeq = hapticStopSeq_;
    d.runTest = hapticTestPending_;
    d.testDrive = hapticTestDrive_;
    d.testMs = hapticTestMs_;
    d.runSparse = sparseHapticPending_;
    d.sparseDrive = sparseHapticDrive_;
    d.sparseMs = sparseHapticMs_;
    hapticTestPending_ = false;
    sparseHapticPending_ = false;
    return d;
  }

  // Applies pending accessory intents strictly on the serialized I2C task (outside stateMutex if threaded).
  static void applyAccessoryPrePoll(const AccessoryDispatch& d,
                                    uint32_t nowMs,
                                    AccessoryManager& mgr,
                                    road_chase::I2cBus* bus,
                                    uint32_t& appliedRecenterSeq,
                                    uint32_t& appliedStopSeq) {
    mgr.tilt().setEnabled(d.tiltEnabled);
    mgr.tilt().setOrientation(d.tiltOrientation);
    if (d.recenterSeq != appliedRecenterSeq) {
      appliedRecenterSeq = d.recenterSeq;
      mgr.tilt().requestRecenter();
    }
    mgr.haptic().setMode(d.hapticMode, nowMs, bus);
    if (d.stopSeq != appliedStopSeq) {
      appliedStopSeq = d.stopSeq;
      mgr.stopHaptics(nowMs, bus);
    }
  }

  static void applyAccessoryPostPoll(const AccessoryDispatch& d,
                                     uint32_t nowMs,
                                     AccessoryManager& mgr,
                                     road_chase::I2cBus* bus) {
    if (!bus) return;
    if (d.runTest) {
      mgr.triggerSparseFeedback(nowMs, bus, d.testDrive, d.testMs);
    } else if (d.runSparse) {
      mgr.triggerSparseFeedback(nowMs, bus, d.sparseDrive, d.sparseMs);
    }
  }

  // Single-threaded host helper running pre-poll + bus poll + input + post-poll cleanly.
  void stepWithAccessories(uint32_t nowMs,
                           const road_chase::StickSample& rawStick,
                           const road_chase::PadEvents& rawPad,
                           bool keyPhysicalDown,
                           AccessoryManager& mgr,
                           road_chase::I2cBus& bus) {
    const AccessoryDispatch pre = takeAccessoryDispatch();
    applyAccessoryPrePoll(pre, nowMs, mgr, &bus, appliedRecenterSeq_, appliedStopSeq_);
    mgr.poll(nowMs, bus);
    if (pre.runTest) {
      applyAccessoryPostPoll(pre, nowMs, mgr, &bus);
    }
    accSnap_ = mgr.snapshot(nowMs);
    onInputPollWithAccessories(nowMs, rawStick, rawPad, keyPhysicalDown, &mgr);
    const AccessoryDispatch post = takeAccessoryDispatch();
    applyAccessoryPrePoll(post, nowMs, mgr, &bus, appliedRecenterSeq_, appliedStopSeq_);
    applyAccessoryPostPoll(post, nowMs, mgr, &bus);
    accSnap_ = mgr.snapshot(nowMs);
  }
  SuiteRoute route() const { return route_; }
  AppSlot selectedSlot() const { return selected_; }
  int selectedIndex() const { return int(selected_); }
  bool hasReturnApp() const { return hasReturnApp_; }
  AppSlot lastApp() const { return lastApp_; }
  RoadChaseAdapter& roadChase() { return roadChase_; }
  const RoadChaseAdapter& roadChase() const { return roadChase_; }
  EyesAdapter& eyes() { return eyes_; }
  const EyesAdapter& eyes() const { return eyes_; }
  DitherSuiteAdapter& dither() { return dither_; }
  const DitherSuiteAdapter& dither() const { return dither_; }
  VibesSuiteAdapter& vibes() { return vibes_; }
  const VibesSuiteAdapter& vibes() const { return vibes_; }

  void onInputPoll(uint32_t nowMs,
                   const road_chase::StickSample& rawStick,
                   const road_chase::PadEvents& rawPad,
                   bool keyPhysicalDown = false) {
    onInputPollWithAccessories(nowMs, rawStick, rawPad, keyPhysicalDown, nullptr);
  }

  void onInputPollWithAccessories(uint32_t nowMs,
                                  const road_chase::StickSample& rawStick,
                                  const road_chase::PadEvents& rawPad,
                                  bool keyPhysicalDown,
                                  AccessoryManager* mgr) {
    ++perf_.inputPolls;
    if (perf_.hasInput) {
      const uint32_t gap = uint32_t(nowMs - perf_.lastInputAtMs);
      perf_.lastInputGapMs = gap;
      if (gap > perf_.maxInputGapMs) perf_.maxInputGapMs = gap;
    }
    perf_.lastInputAtMs = nowMs;
    perf_.hasInput = true;

    const bool connectionChanged = rawStick.online != stickOnline_ ||
                                   rawPad.online != padOnline_ || rawStick.justConnected ||
                                   rawPad.justConnected;
    stickOnline_ = rawStick.online;
    padOnline_ = rawPad.online;

    if (!rawPad.online || rawPad.justConnected) {
      chordArming_ = false;
      chordTriggered_ = false;
      chordBlocked_ = false;
      pendingSoloBit_ = 0u;
      if (!rawPad.online) {
        prevPadDown_ = 0u;
        latchedPadMask_ = 0u;
      } else {
        latchedPadMask_ |= rawPad.downMask;
      }
    }
    if (!rawStick.online || rawStick.justConnected) {
      if (!rawStick.online) {
        prevStickClick_ = false;
        latchedStickClick_ = false;
      } else if (rawStick.buttonDown) {
        latchedStickClick_ = true;
      }
    }

    if (connectionChanged) {
      if (mgr) mgr->clearArbiters();
      chordArming_ = chordTriggered_ = chordBlocked_ = false;
      pendingSoloBit_ = 0;
      latchedPadMask_ |= rawPad.downMask & ((1u << road_chase::kPinSelect) |
                                            (1u << road_chase::kPinStart));
    }
    const uint32_t rawDown = rawPad.online ? rawPad.downMask : 0u;
    latchedPadMask_ &= rawDown;
    const uint32_t effDown = rawDown & ~latchedPadMask_;

    const bool rawStickDown = rawStick.online && rawStick.buttonDown;
    if (!rawStickDown) {
      latchedStickClick_ = false;
    }
    const bool effStickDown = rawStickDown && !latchedStickClick_;

    const uint32_t pressed = effDown & ~prevPadDown_;
    const bool clickEdge = effStickDown && !prevStickClick_;
    prevPadDown_ = effDown;
    prevStickClick_ = effStickDown;

    bool keyShortEdge = false;
    bool keyHoldEdge = false;
    stepKeyButton(nowMs, keyPhysicalDown, keyShortEdge, keyHoldEdge);

    // Global HUD toggle works cleanly across all routes without mutating app physics/state.
    if (pressed & (1u << road_chase::kPinY)) {
      toggleOverlay();
    }

    if (route_ == ROUTE_MENU) {
      if (mgr) {
        mgr->arbiterX().reset();
        mgr->arbiterY().reset();
        mgr->setActiveMapDesc(sensorsModal_ ? "SENSORS MODAL (LOCKED)" : "MENU (TILT LOCKED)");
      }
      if (sensorsModal_) {
        stepSensorsModalInput(nowMs, rawStick, rawPad, pressed, clickEdge, keyShortEdge, keyHoldEdge);
      } else {
        stepMenuInput(nowMs, rawStick, rawPad, pressed, clickEdge, keyShortEdge, keyHoldEdge);
      }
      if (mgr) accSnap_ = mgr->snapshot(nowMs);
      return;
    }

    // Active app path: KEY 0.8 s hold or centered-stick SELECT+START ~0.8 s hold chord opens Suite Menu.
    if (keyHoldEdge) {
      openMenuFromApp(nowMs, rawDown, rawStickDown);
      if (mgr) accSnap_ = mgr->snapshot(nowMs);
      return;
    }

    constexpr uint32_t kSelectBit = (1u << road_chase::kPinSelect);
    constexpr uint32_t kStartBit = (1u << road_chase::kPinStart);
    constexpr uint32_t kChordBits = kSelectBit | kStartBit;

    const bool stickDeflected =
        (rawStick.online && (std::fabs(rawStick.vx) > kCenterStickThreshold ||
                             std::fabs(rawStick.vy) > kCenterStickThreshold)) ||
        (rawPad.online && (std::fabs(rawPad.vx) > kCenterStickThreshold ||
                           std::fabs(rawPad.vy) > kCenterStickThreshold));

    const bool bothHeld = rawPad.online && ((effDown & kChordBits) == kChordBits);

    if (!bothHeld) {
      chordArming_ = false;
      chordTriggered_ = false;
      chordBlocked_ = false;
    } else {
      pendingSoloBit_ = 0u;  // Consumed by chord!
      if (!chordTriggered_) {
        if (stickDeflected) {
          chordArming_ = false;
          chordBlocked_ = true;
        } else if (!chordArming_ && !chordBlocked_) {
          chordArming_ = true;
          chordStartMs_ = nowMs;
        } else if (chordArming_ && uint32_t(nowMs - chordStartMs_) >= kMenuChordHoldMs) {
          chordTriggered_ = true;
          chordArming_ = false;
          openMenuFromApp(nowMs, rawDown, rawStickDown);
          if (mgr) accSnap_ = mgr->snapshot(nowMs);
          return;
        }
      }
    }

    // Build sanitized controller inputs for the active app, suppressing HUD Y & chord-held edges.
    road_chase::StickSample appStick = rawStick;
    appStick.buttonDown = effStickDown;
    appStick.clickEdge = clickEdge;

    road_chase::PadEvents appPad = rawPad;
    appPad.downMask = effDown & ~(1u << road_chase::kPinY);
    appPad.a = (pressed & (1u << road_chase::kPinA)) != 0u;
    appPad.b = (pressed & (1u << road_chase::kPinB)) != 0u;
    appPad.x = (pressed & (1u << road_chase::kPinX)) != 0u;
    appPad.y = false;
    appPad.select = false;
    appPad.start = false;

    if (bothHeld || chordTriggered_) {
      appPad.downMask &= ~kChordBits;
    } else if (rawPad.online) {
      disambiguateSoloChordEdges(nowMs, effDown, pressed, stickDeflected, appPad);
    }

    if (route_ == ROUTE_ROADCHASE) {
      if (mgr) {
        const auto& rcGame = roadChase_.game();
        const bool rcCanSteerTilt =
            !bothHeld && (rcGame.state == road_chase::ST_PLAY) && (rcGame.mode == road_chase::MODE_CREATIVE);
        const float rawPadX = appPad.online ? appPad.vx : 0.0f;
        const float rawStkX = appStick.online ? appStick.vx : 0.0f;
        const float effSteerX = mgr->arbiterX().arbitrate(
            nowMs, rawPadX, rawStkX, appPad.online, appStick.online,
            rcCanSteerTilt && mgr->tilt().enabled(), mgr->tilt().rawTiltX(), 0.02f);
        mgr->arbiterY().arbitrate(
            nowMs, appPad.online ? appPad.vy : 0.0f, appStick.online ? appStick.vy : 0.0f,
            appPad.online, appStick.online, false, 0.0f, 0.02f);
        mgr->setActiveMapDesc("RC STEER-X / Y:STK");
        if (mgr->arbiterX().owner == AxisOwner::Tilt) {
          appPad.online = true;
          appPad.vx = effSteerX;
        }
      }
      roadChase_.onInputPoll(nowMs, appStick, appPad);
      checkRoadChaseSparseHaptic();
    } else if (route_ == ROUTE_EYES1) {
      if (mgr) {
        const bool eyesTiltOk = !bothHeld && mgr->tilt().enabled();
        const float effVx = mgr->arbiterX().arbitrateAbsolute(
            nowMs, appPad.online ? appPad.vx : 0.0f, appStick.online ? appStick.vx : 0.0f,
            appPad.online, appStick.online, eyesTiltOk, mgr->tilt().rawTiltX(), 0.02f);
        const float effVy = mgr->arbiterY().arbitrateAbsolute(
            nowMs, appPad.online ? appPad.vy : 0.0f, appStick.online ? appStick.vy : 0.0f,
            appPad.online, appStick.online, eyesTiltOk, mgr->tilt().rawTiltY(), 0.02f);
        mgr->setActiveMapDesc("EYES GAZE X+Y");
        const AxisOwner ownX = mgr->arbiterX().owner;
        if (ownX == AxisOwner::Tilt || ownX == AxisOwner::Hold ||
            (ownX == AxisOwner::None && std::fabs(effVx) > 0.0f)) {
          appPad.vx = 0.0f;
          appStick.online = true;
          appStick.vx = effVx;
        }
        const AxisOwner ownY = mgr->arbiterY().owner;
        if (ownY == AxisOwner::Tilt || ownY == AxisOwner::Hold ||
            (ownY == AxisOwner::None && std::fabs(effVy) > 0.0f)) {
          appPad.vy = 0.0f;
          appStick.online = true;
          appStick.vy = effVy;
        }
      }
      eyes_.onInputPoll(nowMs, appStick, appPad);
      if ((appPad.online && appPad.b) || clickEdge) {
        queueSparseFeedback(SuiteDa7280Haptic::kFeedbackDriveLow,
                            SuiteDa7280Haptic::kDefaultFeedbackMs);
      }
    } else if (route_ == ROUTE_DITHER) {
      if (mgr) {
        const bool dgPlayActive = !bothHeld && !dither_.app().menuOpen();
        const bool dgAdv = dither_.app().advancedParamMode();
        const float padX = appPad.online ? appPad.vx : 0.0f;
        const float stkX = appStick.online ? appStick.vx : 0.0f;
        const float stkY = appStick.online ? appStick.vy : 0.0f;
        const bool dgPhySelectPoll =
            dgAdv && appStick.online &&
            (std::fabs(stkY) > dither_gallery::DitherGalleryApp::kAxisThreshold);
        const bool dgPhySceneOrModePoll =
            appPad.online && (std::fabs(padX) > dither_gallery::DitherGalleryApp::kAxisThreshold ||
                              appPad.start || appPad.select);
        const bool allowTiltX =
            dgPlayActive && !dgPhySelectPoll && !dgPhySceneOrModePoll && mgr->tilt().enabled();
        const bool allowTiltY = dgPlayActive && !dgAdv &&
                                !(appPad.online && (appPad.start || appPad.select)) &&
                                mgr->tilt().enabled();
        const float effX = mgr->arbiterX().arbitrate(
            nowMs, 0.0f, stkX, false, appStick.online, allowTiltX,
            mgr->tilt().rawTiltX(), dither_gallery::DitherGalleryApp::kAxisThreshold);
        const float effY = mgr->arbiterY().arbitrate(
            nowMs, 0.0f, stkY, false, appStick.online, allowTiltY,
            mgr->tilt().rawTiltY(), dither_gallery::DitherGalleryApp::kAxisThreshold);
        (void)effX;
        (void)effY;
        mgr->setActiveMapDesc(dgAdv ? "DITHER PARAM-X Y:LOCK" : "DITHER SPD-X ZOOM-Y");
        if (mgr->arbiterX().owner == AxisOwner::Tilt) {
          appStick.online = true;
          appStick.vx = mgr->tilt().sampleDiscreteStepX(nowMs);
        }
        if (mgr->arbiterY().owner == AxisOwner::Tilt) {
          appStick.online = true;
          appStick.vy = mgr->tilt().sampleDiscreteStepY(nowMs);
        }
      }
      int switchSlot = -1;
      const bool switchRequested =
          dither_.onInputPoll(nowMs, appStick, appPad, keyShortEdge, switchSlot);
      if (dither_.app().overlayVisible() != overlayVisible_) {
        setOverlayVisible(dither_.app().overlayVisible());
      }
      if (!switchRequested && !dither_.app().menuOpen() &&
          ((appPad.online && (appPad.a || appPad.b)) || clickEdge)) {
        queueSparseFeedback(SuiteDa7280Haptic::kFeedbackDriveLow,
                            SuiteDa7280Haptic::kDefaultFeedbackMs);
      }
      if (switchRequested && switchSlot >= 0 && switchSlot < int(kAppCount)) {
        enterApp(AppSlot(switchSlot), nowMs, rawDown, rawStickDown);
      }
    } else if (route_ == ROUTE_VIBES) {
      if (mgr) {
        const auto& vb = vibes_.app();
        const bool vbLive = !bothHeld && !vb.menuOpen() &&
                            (vb.mode() == vibes_app::VibesMode::Live ||
                             vb.mode() == vibes_app::VibesMode::Parameter);
        const bool contParam = AccessoryManager::vibesParamContinuous(vb.sceneIndex(), vb.selectedParam());
        const float padX = appPad.online ? appPad.vx : 0.0f;
        const float stkX = appStick.online ? appStick.vx : 0.0f;
        const float stkY = appStick.online ? appStick.vy : 0.0f;
        const bool phyParamSelectPoll =
            appStick.online && (std::fabs(stkY) > vibes_app::VibesApp::kAxisThreshold);
        const bool phySceneOrModePoll =
            appPad.online && (std::fabs(padX) > vibes_app::VibesApp::kAxisThreshold ||
                              appPad.b || appPad.x || appPad.start || appPad.select);
        const bool allowTiltX =
            vbLive && contParam && !phyParamSelectPoll && !phySceneOrModePoll &&
            mgr->tilt().enabled();
        const float effX = mgr->arbiterX().arbitrate(
            nowMs, 0.0f, stkX, false, appStick.online, allowTiltX,
            mgr->tilt().rawTiltX(), vibes_app::VibesApp::kAxisThreshold);
        (void)effX;
        mgr->arbiterY().arbitrate(
            nowMs, 0.0f, stkY, false, appStick.online, false, 0.0f, vibes_app::VibesApp::kAxisThreshold);
        if (!vbLive) {
          mgr->setActiveMapDesc("VIBES BROWSE/INFO LOCK");
        } else if (!contParam) {
          mgr->setActiveMapDesc("VIBES PEND:DISC PARAM");
        } else {
          mgr->setActiveMapDesc("VIBES PARAM-X Y:LOCK");
        }
        if (mgr->arbiterX().owner == AxisOwner::Tilt) {
          appStick.online = true;
          appStick.vx = mgr->tilt().sampleDiscreteStepX(nowMs);
        }
      }
      int switchSlot = -1;
      const bool switchRequested =
          vibes_.onInputPoll(nowMs, appStick, appPad, keyShortEdge, switchSlot);
      if (vibes_.app().overlayVisible() != overlayVisible_) {
        setOverlayVisible(vibes_.app().overlayVisible());
      }
      if (!switchRequested && !vibes_.app().menuOpen() &&
          (vibes_.app().mode() == vibes_app::VibesMode::Live ||
           vibes_.app().mode() == vibes_app::VibesMode::Parameter) &&
          ((appPad.online && appPad.a) || clickEdge)) {
        queueSparseFeedback(SuiteDa7280Haptic::kFeedbackDriveLow,
                            SuiteDa7280Haptic::kDefaultFeedbackMs);
      }
      if (switchRequested && switchSlot >= 0 && switchSlot < int(kAppCount)) {
        enterApp(AppSlot(switchSlot), nowMs, rawDown, rawStickDown);
      }
    }
    if (mgr) accSnap_ = mgr->snapshot(nowMs);
  }

  // Executes validated serial developer commands under stateMutex (never touches display buffers).
  bool applySerialCommand(uint32_t nowMs,
                          const SuiteSerialCommand& cmd,
                          char* reply,
                          size_t replyCap,
                          bool& wantStatus) {
    wantStatus = false;
    if (reply && replyCap > 0) reply[0] = '\0';

    switch (cmd.kind) {
      case CMD_NONE:
        return true;
      case CMD_STATUS:
        wantStatus = true;
        return true;
      case CMD_OVERLAY_TOGGLE:
        toggleOverlay();
        std::snprintf(reply, replyCap, "ACK overlay=%d\n", overlayVisible_ ? 1 : 0);
        return true;
      case CMD_OVERLAY_SET:
        setOverlayVisible(cmd.boolArg);
        std::snprintf(reply, replyCap, "ACK overlay=%d\n", overlayVisible_ ? 1 : 0);
        return true;
      case CMD_MENU:
        openMenuFromApp(nowMs, 0u, false);
        std::snprintf(reply, replyCap, "ACK route=MENU\n");
        return true;
      case CMD_APP: {
        enterApp(cmd.appSlot, nowMs, 0u, false);
        selected_ = cmd.appSlot;
        std::snprintf(reply, replyCap, "ACK app=%s route=%s\n",
                      kAppRegistry[size_t(cmd.appSlot)].appId,
                      routeLabel(route_));
        return true;
      }
      case CMD_DITHER_EFFECT:
        if (!dither_.app().setEffectIndex(cmd.intArg0)) {
          std::snprintf(reply, replyCap, "ERR bad_effect\n");
          return false;
        }
        std::snprintf(reply, replyCap, "ACK effect=%s idx=%d\n",
                      dither_gallery::effectDescriptor(dither_.app().effect()).idStr,
                      cmd.intArg0);
        return true;
      case CMD_DITHER_ALGO:
        if (!dither_.app().setAlgorithmIndex(cmd.intArg0)) {
          std::snprintf(reply, replyCap, "ERR bad_algo\n");
          return false;
        }
        std::snprintf(reply, replyCap, "ACK algo=%s idx=%d\n",
                      dither_gallery::algorithmDescriptor(dither_.app().algorithm()).idStr,
                      cmd.intArg0);
        return true;
      case CMD_DITHER_PARAM:
        if (!dither_.app().setParamValue(cmd.intArg0, cmd.intArg1)) {
          std::snprintf(reply, replyCap, "ERR bad_param\n");
          return false;
        }
        std::snprintf(reply, replyCap, "ACK param=%d val=%d\n", cmd.intArg0, cmd.intArg1);
        return true;
      case CMD_DITHER_PLAY:
        dither_.app().setPlaying(cmd.boolArg);
        std::snprintf(reply, replyCap, "ACK playing=%d\n", cmd.boolArg ? 1 : 0);
        return true;
      case CMD_DITHER_RANDOMIZE:
        dither_.app().randomizeNow();
        std::snprintf(reply, replyCap, "ACK randomize=1\n");
        return true;
      case CMD_DITHER_AUTOPLAY:
        dither_.app().setAutoplay(cmd.boolArg);
        std::snprintf(reply, replyCap, "ACK autoplay=%d\n", cmd.boolArg ? 1 : 0);
        return true;
      case CMD_DITHER_ZOOM:
        if (!dither_.app().setZoom(cmd.floatArg)) {
          std::snprintf(reply, replyCap, "ERR bad_zoom\n");
          return false;
        }
        std::snprintf(reply, replyCap, "ACK zoom=%.2f\n", double(dither_.app().zoom()));
        return true;
      case CMD_DITHER_STATUS: {
        dither_gallery::GallerySnapshot dg{};
        uint32_t vms = 0;
        dither_.takeSnapshot(nowMs, overlayVisible_, dg, vms);
        std::snprintf(reply, replyCap,
                      "DITHER effect=%s algo=%s playing=%d autoplay=%d zoom=%.2f adv=%d p0=%d p1=%d p2=%d ep=%lu,%lu done_ep=%lu,%lu vms=%lu\n",
                      dither_gallery::effectDescriptor(dg.effect).idStr,
                      dither_gallery::algorithmDescriptor(dg.algorithm).idStr,
                      dg.isPlaying ? 1 : 0, dg.autoplay ? 1 : 0,
                      double(dg.zoom), dg.advancedParamMode ? 1 : 0,
                      dg.params[0], dg.params[1], dg.params[2],
                      static_cast<unsigned long>(dg.effectEpoch),
                      static_cast<unsigned long>(dg.stateEpoch),
                      static_cast<unsigned long>(completedDitherEffEp_),
                      static_cast<unsigned long>(completedDitherStateEp_),
                      static_cast<unsigned long>(vms));
        return true;
      }
      case CMD_VIBES_SCENE:
        if (!vibes_.app().selectSceneIndex(size_t(cmd.intArg0))) {
          std::snprintf(reply, replyCap, "ERR bad_scene\n");
          return false;
        }
        std::snprintf(reply, replyCap, "ACK vibes_scene=%s idx=%d\n",
                      vibes_app::catalog::sceneMeta(vibes_.app().sceneIndex()).id,
                      cmd.intArg0);
        return true;
      case CMD_VIBES_ALGO:
        if (!vibes_.app().selectAlgorithmIndex(size_t(cmd.intArg0))) {
          std::snprintf(reply, replyCap, "ERR bad_algo\n");
          return false;
        }
        std::snprintf(reply, replyCap, "ACK vibes_algo=%s idx=%d\n",
                      dither_gallery::algorithmDescriptor(
                          dither_gallery::AlgorithmId(vibes_.app().algorithmIndex())).idStr,
                      cmd.intArg0);
        return true;
      case CMD_VIBES_PARAM: {
        const auto& meta = vibes_app::catalog::sceneMeta(vibes_.app().sceneIndex());
        if (cmd.intArg0 < 0 || cmd.intArg0 >= int(meta.paramCount)) {
          std::snprintf(reply, replyCap, "ERR bad_param\n");
          return false;
        }
        const auto& pd = meta.params[cmd.intArg0];
        if (cmd.intArg1 < pd.minVal || cmd.intArg1 > pd.maxVal) {
          std::snprintf(reply, replyCap, "ERR range\n");
          return false;
        }
        vibes_.app().setParamValue(cmd.intArg0, cmd.intArg1);
        std::snprintf(reply, replyCap, "ACK vibes_param=%d val=%d\n", cmd.intArg0, cmd.intArg1);
        return true;
      }
      case CMD_VIBES_PLAY:
        vibes_.app().setPlaying(cmd.boolArg);
        std::snprintf(reply, replyCap, "ACK vibes_playing=%d\n", cmd.boolArg ? 1 : 0);
        return true;
      case CMD_VIBES_MODE:
        if (cmd.intArg0 == 0) vibes_.app().enterBrowseMode();
        else if (cmd.intArg0 == 1) vibes_.app().enterLiveMode();
        else if (cmd.intArg0 == 2) vibes_.app().enterParameterMode();
        else vibes_.app().openInfo();
        ++sessionGen_;
        contentFps_.beginSession(nowMs);
        std::snprintf(reply, replyCap, "ACK vibes_mode=%s\n",
                      vibes_app::VibesApp::modeLabel(vibes_.app().mode()));
        return true;
      case CMD_VIBES_INFO_PAGE:
        if (cmd.intArg0 > 0) {
          vibes_.app().nextInfoPage();
        } else if (cmd.intArg0 < 0) {
          vibes_.app().prevInfoPage();
        } else if (!vibes_.app().setInfoPageIndex(cmd.intArg1)) {
          std::snprintf(reply, replyCap, "ERR bad_infopage\n");
          return false;
        }
        std::snprintf(reply, replyCap, "ACK vibes_infopage=%u/%u\n",
                      unsigned(vibes_.app().infoPage() + 1),
                      unsigned(vibes_.app().infoPageCount()));
        return true;
      case CMD_VIBES_RETURN:
        vibes_.app().returnBack();
        std::snprintf(reply, replyCap, "ACK vibes_mode=%s\n",
                      vibes_app::VibesApp::modeLabel(vibes_.app().mode()));
        return true;
      case CMD_VIBES_STATUS: {
        vibes_app::VibesSnapshot vs{};
        uint32_t vms = 0;
        vibes_.takeSnapshot(nowMs, overlayVisible_, vs, vms);
        std::snprintf(reply, replyCap,
                      "VIBES scene=%s algo=%s mode=%s page=%u/%u play=%d ov=%d p=%d,%d,%d ep=%lu,%lu done=%lu,%lu,%lu vms=%lu\n",
                      vibes_app::catalog::sceneMeta(vs.sceneIndex).id,
                      dither_gallery::algorithmDescriptor(
                          dither_gallery::AlgorithmId(vs.algoIndex)).idStr,
                      vibes_app::VibesApp::modeLabel(vs.mode),
                      unsigned(vs.infoPage + 1), unsigned(vs.infoPageCount),
                      vs.isPlaying ? 1 : 0, vs.overlayVisible ? 1 : 0,
                      vs.params[0], vs.params[1], vs.params[2],
                      static_cast<unsigned long>(vs.sceneEpoch),
                      static_cast<unsigned long>(vs.stateEpoch),
                      static_cast<unsigned long>(completedVibesScene_),
                      static_cast<unsigned long>(completedVibesSceneEp_),
                      static_cast<unsigned long>(completedVibesStateEp_),
                      static_cast<unsigned long>(vms));
        return true;
      }
      case CMD_PERF_STATUS:
        formatPerfLine(reply, replyCap);
        return true;
      case CMD_PERF_RESET:
        resetPerfWindow();
        std::snprintf(reply, replyCap, "ACK perf_reset=1\n");
        return true;
      case CMD_DIAG_MODE:
        diagMode_ = uint8_t(cmd.intArg0);
        diagMotionPhase_ = 0u;
        if (diagMode_ == DIAG_OFF) {
          diagResend_ = false;
        }
        ++sessionGen_;
        contentFps_.beginSession(nowMs);
        std::snprintf(reply, replyCap, "ACK diag=%s resend=%d\n",
                      diagModeName(diagMode_), diagResend_ ? 1 : 0);
        return true;
      case CMD_DIAG_RESEND:
        diagResend_ = cmd.boolArg;
        std::snprintf(reply, replyCap, "ACK diag=%s resend=%d\n",
                      diagModeName(diagMode_), diagResend_ ? 1 : 0);
        return true;
      case CMD_SENSORS_STATUS:
        formatSensorsLine(reply, replyCap);
        return true;
      case CMD_TILT_ENABLE:
        tiltEnabled_ = cmd.boolArg;
        ++tiltRecenterSeq_;
        std::snprintf(reply, replyCap, "ACK tilt=%d orient=%s\n",
                      tiltEnabled_ ? 1 : 0, tiltOrientationLabel(tiltOrientation_));
        return true;
      case CMD_TILT_ORIENT:
        tiltOrientation_ = TiltOrientation(uint8_t(cmd.intArg0) & 3u);
        ++tiltRecenterSeq_;
        std::snprintf(reply, replyCap, "ACK tilt_orient=%s\n",
                      tiltOrientationLabel(tiltOrientation_));
        return true;
      case CMD_TILT_RECENTER:
        ++tiltRecenterSeq_;
        std::snprintf(reply, replyCap, "ACK tilt_recenter=1\n");
        return true;
      case CMD_HAPTIC_MODE:
        hapticMode_ = cmd.boolArg ? HapticMode::Low : HapticMode::Off;
        if (hapticMode_ == HapticMode::Off) {
          ++hapticStopSeq_;
        }
        std::snprintf(reply, replyCap, "ACK haptic_mode=%s\n", hapticModeLabel(hapticMode_));
        return true;
      case CMD_HAPTIC_STOP:
        ++hapticStopSeq_;
        std::snprintf(reply, replyCap, "ACK haptic_stop=1\n");
        return true;
      case CMD_HAPTIC_TEST: {
        if (cmd.intArg0 < 1 || cmd.intArg0 > int(SuiteDa7280Haptic::kMaxSafeDrive) ||
            cmd.intArg1 < int(SuiteDa7280Haptic::kMinPulseMs) ||
            cmd.intArg1 > int(SuiteDa7280Haptic::kMaxPulseMs)) {
          std::snprintf(reply, replyCap, "ERR range\n");
          return false;
        }
        if (hapticMode_ == HapticMode::Off) {
          std::snprintf(reply, replyCap, "ERR haptic_off\n");
          return false;
        }
        if (!accSnap_.haptic.idVerified || !accSnap_.haptic.configured || accSnap_.haptic.faulted) {
          std::snprintf(reply, replyCap, "ERR haptic_unqualified\n");
          return false;
        }
        if (accSnap_.haptic.pulseActive || accSnap_.haptic.stopPending) {
          std::snprintf(reply, replyCap, "ERR haptic_busy\n");
          return false;
        }
        hapticTestPending_ = true;
        hapticTestDrive_ = uint8_t(cmd.intArg0);
        hapticTestMs_ = uint32_t(cmd.intArg1);
        std::snprintf(reply, replyCap, "ACK haptic_test drv=%d ms=%d\n",
                      cmd.intArg0, cmd.intArg1);
        return true;
      }
      case CMD_MODAL_SENSORS:
        if (cmd.boolArg) {
          if (route_ != ROUTE_MENU) {
            openMenuFromApp(nowMs, 0u, false);
          }
          sensorsModal_ = true;
          sensorsPage_ = uint8_t(cmd.intArg0 % 3);
          sensorsCursor_ = 0u;
        } else {
          sensorsModal_ = false;
        }
        ++sessionGen_;
        contentFps_.beginSession(nowMs);
        std::snprintf(reply, replyCap, "ACK modal_sensors=%d page=%u\n",
                      sensorsModal_ ? 1 : 0, unsigned(sensorsPage_));
        return true;
      case CMD_ERR_OVERFLOW:
      case CMD_ERR_MALFORMED:
      default:
        std::snprintf(reply, replyCap, "ERR %s\n", cmd.errCode ? cmd.errCode : "bad_cmd");
        return false;
    }
  }

  static const char* routeLabel(SuiteRoute r) {
    switch (r) {
      case ROUTE_MENU: return "MENU";
      case ROUTE_ROADCHASE: return "ROADCHASE";
      case ROUTE_EYES1: return "EYES1";
      case ROUTE_DITHER: return "DITHER";
      case ROUTE_VIBES: return "VIBES";
      default: return "UNKNOWN";
    }
  }

  bool shouldRunDisplay(uint32_t nowMs) const {
    return cadence_.isDue(nowMs);
  }

  uint32_t nextDisplayDeadlineMs() const { return cadence_.nextDeadlineMs; }

  static dither_gallery::ContentActivityState snapshotActivity(const SuiteSnapshot& s) {
    if (s.diagMode != DIAG_OFF) {
      return (s.diagMode == DIAG_MOTION_BINARY || s.diagMode == DIAG_MOTION_GRADIENT)
                 ? dither_gallery::ContentActivityState::Active
                 : dither_gallery::ContentActivityState::Static;
    }
    switch (s.route) {
      case ROUTE_ROADCHASE:
        if (s.roadChase.state == road_chase::ST_PLAY) {
          return dither_gallery::ContentActivityState::Active;
        }
        if (s.roadChase.state == road_chase::ST_PAUSE) {
          return dither_gallery::ContentActivityState::Paused;
        }
        return dither_gallery::ContentActivityState::Idle;
      case ROUTE_EYES1:
        return dither_gallery::ContentActivityState::Active;
      case ROUTE_DITHER:
        if (s.dither.menuOpen) return dither_gallery::ContentActivityState::Idle;
        return s.dither.isPlaying ? dither_gallery::ContentActivityState::Active
                                  : dither_gallery::ContentActivityState::Paused;
      case ROUTE_VIBES:
        if (s.vibes.menuOpen || s.vibes.mode == vibes_app::VibesMode::Browse ||
            s.vibes.mode == vibes_app::VibesMode::Info) {
          return dither_gallery::ContentActivityState::Idle;
        }
        if (vibes_app::VibesEngine::sceneUsesLenticularMode1(s.vibes.sceneIndex, s.vibes.params)) {
          return dither_gallery::ContentActivityState::Static;
        }
        return s.vibes.isPlaying ? dither_gallery::ContentActivityState::Active
                                 : dither_gallery::ContentActivityState::Paused;
      case ROUTE_MENU:
      default:
        return dither_gallery::ContentActivityState::Idle;
    }
  }

  static bool snapshotIsHoldCapable(const SuiteSnapshot& s) {
    return (s.diagMode == DIAG_OFF) && (s.route == ROUTE_VIBES) &&
           !s.vibes.menuOpen &&
           (s.vibes.mode == vibes_app::VibesMode::Live ||
            s.vibes.mode == vibes_app::VibesMode::Parameter) &&
           s.vibes.isPlaying &&
           (s.vibes.sceneIndex == vibes_app::VibesEngine::kLenticularIndex) &&
           (s.vibes.params[2] == 0 || s.vibes.params[2] == 2);
  }

  void takeSnapshot(uint32_t snapNowMs, SuiteSnapshot& out) {
    out.route = route_;
    out.selected = selected_;
    out.lastApp = lastApp_;
    out.hasReturnApp = hasReturnApp_;
    out.overlayVisible = overlayVisible_;
    out.chordHolding = chordArming_;
    out.chordProgress = chordArming_
                            ? std::min(1.0f, float(uint32_t(snapNowMs - chordStartMs_)) /
                                                 float(kMenuChordHoldMs))
                            : 0.0f;
    out.stickOnline = stickOnline_;
    out.padOnline = padOnline_;
    out.sensorsModal = sensorsModal_;
    out.sensorsPage = sensorsPage_;
    out.sensorsCursor = sensorsCursor_;
    out.accessories = accSnap_;
    out.fps = fps_;
    out.lastRenderMs = lastRenderMs_;
    formatBatteryVoltage(battery_, snapNowMs, out.batteryText, sizeof(out.batteryText));

    if (route_ == ROUTE_ROADCHASE) {
      roadChase_.takeSnapshot(snapNowMs, out.roadChase);
      out.roadChase.overlayVisible = overlayVisible_;
      std::snprintf(out.roadChase.batteryOverride,
                    sizeof(out.roadChase.batteryOverride),
                    "%s",
                    out.batteryText);
    } else if (route_ == ROUTE_EYES1) {
      out.eyesPose = eyes_.pose();
      out.eyesVirtualMs = eyes_.virtualNow(snapNowMs);
    } else if (route_ == ROUTE_DITHER) {
      dither_.takeSnapshot(snapNowMs, overlayVisible_, out.dither, out.ditherVirtualMs);
      std::snprintf(out.dither.batteryVoltageText,
                    sizeof(out.dither.batteryVoltageText),
                    "%s",
                    out.batteryText);
    } else if (route_ == ROUTE_VIBES) {
      vibes_.takeSnapshot(snapNowMs, overlayVisible_, out.vibes, out.vibesVirtualMs);
      std::snprintf(out.vibes.batteryVoltageText,
                    sizeof(out.vibes.batteryVoltageText),
                    "%s",
                    out.batteryText);
    }

    out.diagMode = diagMode_;
    out.diagResend = diagResend_;
    out.diagMotionPhase =
        (diagMode_ == DIAG_MOTION_BINARY || diagMode_ == DIAG_MOTION_GRADIENT)
            ? (diagMotionPhase_ = (diagMotionPhase_ + 1u) & 255u)
            : 0u;
    out.sessionGen = sessionGen_;

    const dither_gallery::ContentActivityState baseAct = snapshotActivity(out);
    const dither_gallery::ContentActivityState dispAct =
        (baseAct == dither_gallery::ContentActivityState::Active &&
         snapshotIsHoldCapable(out) &&
         contentFps_.displayState == dither_gallery::ContentActivityState::Hold)
            ? dither_gallery::ContentActivityState::Hold
            : baseAct;
    contentFps_.refreshDisplay(snapNowMs, dispAct);
    out.contentFps = contentFps_.displayFps;
    out.contentState = contentFps_.displayState;

    cadence_.beginFrame(snapNowMs);
  }

  void completeDisplayFrame(uint32_t doneMs,
                            uint32_t renderDurationMs,
                            bool transferred,
                            const SuiteSnapshot& snap,
                            uint32_t renderUs = 0,
                            uint32_t packSendUs = 0,
                            const dither_gallery::RenderPhaseTimingsUs* phases = nullptr,
                            uint32_t contentHash = 0u,
                            bool hasContentHash = false) {
    if (route_ == ROUTE_ROADCHASE && snap.route == ROUTE_ROADCHASE) {
      roadChase_.completeDisplayFrame(doneMs, renderDurationMs, transferred, snap.roadChase);
    }
    if (hasDisplayCycle_) {
      (void)lastDisplayCycleMs_;
    }
    hasDisplayCycle_ = true;
    lastDisplayCycleMs_ = doneMs;

    cadence_.completeFrame(doneMs);

    const bool sameSession = (snap.sessionGen == 0u || snap.sessionGen == sessionGen_);
    if (hasContentHash && sameSession) {
      dither_gallery::ContentActivityState act = snapshotActivity(snap);
      if (act == dither_gallery::ContentActivityState::Active &&
          snapshotIsHoldCapable(snap) &&
          contentFps_.hasContentHash &&
          (contentHash == contentFps_.lastContentHash)) {
        act = dither_gallery::ContentActivityState::Hold;
      }
      contentFps_.recordCompleted(doneMs, contentHash, transferred, act);
    } else {
      contentFps_.refreshDisplay(doneMs, currentRouterActivity());
    }

    ++frames_;
    lastRenderUs_ = renderUs;
    if (renderUs > maxRenderUs_) maxRenderUs_ = renderUs;
    lastPackSendUs_ = packSendUs;
    if (packSendUs > maxPackSendUs_) maxPackSendUs_ = packSendUs;
    if (phases) {
      perf_.grayUs = phases->grayUs;
      perf_.zoomUs = phases->zoomUs;
      perf_.ditherUs = phases->ditherUs;
      perf_.rasterPackUs = phases->rasterPackUs;
      perf_.spiSendUs = phases->spiSendUs;
      perf_.yields = phases->yields;
      perf_.maxYieldGapUs = phases->maxYieldGapUs;
      perf_.yieldSleepUs = phases->yieldSleepUs;
      if (phases->grayUs > perf_.maxGrayUs) perf_.maxGrayUs = phases->grayUs;
      if (phases->zoomUs > perf_.maxZoomUs) perf_.maxZoomUs = phases->zoomUs;
      if (phases->ditherUs > perf_.maxDitherUs) perf_.maxDitherUs = phases->ditherUs;
      if (phases->rasterPackUs > perf_.maxRasterPackUs) perf_.maxRasterPackUs = phases->rasterPackUs;
      if (phases->spiSendUs > perf_.maxSpiSendUs) perf_.maxSpiSendUs = phases->spiSendUs;
      if (phases->maxYieldGapUs > perf_.maxYieldGapUsPeak) {
        perf_.maxYieldGapUsPeak = phases->maxYieldGapUs;
      }
      if (phases->yieldSleepUs > perf_.maxYieldSleepUsPeak) {
        perf_.maxYieldSleepUsPeak = phases->yieldSleepUs;
      }
    }
    completedRoute_ = snap.route;
    if (snap.route == ROUTE_DITHER) {
      completedDitherEff_ = snap.dither.effect;
      completedDitherAlg_ = snap.dither.algorithm;
      completedDitherEffEp_ = snap.dither.effectEpoch;
      completedDitherStateEp_ = snap.dither.stateEpoch;
    } else if (snap.route == ROUTE_VIBES) {
      completedVibesScene_ = snap.vibes.sceneIndex;
      completedVibesAlg_ = snap.vibes.algoIndex;
      completedVibesSceneEp_ = snap.vibes.sceneEpoch;
      completedVibesStateEp_ = snap.vibes.stateEpoch;
    }

    if (transferred) {
      ++transfers_;
      ++fpsWindowTransfers_;
      lastRenderMs_ = renderDurationMs;
      if (renderDurationMs > maxRenderMs_) maxRenderMs_ = renderDurationMs;
      hasTransfer_ = true;
      lastTransferMs_ = doneMs;
    } else {
      ++skipped_;
    }

    const uint32_t fpsElapsed = uint32_t(doneMs - fpsWindowStartMs_);
    if (fpsElapsed >= 1000u) {
      fps_ = (fpsWindowTransfers_ * 1000u + fpsElapsed / 2u) / fpsElapsed;
      fpsWindowStartMs_ = doneMs;
      fpsWindowTransfers_ = 0;
    } else if (transfers_ > 0 && fps_ == 0 && fpsElapsed >= 200u) {
      fps_ = (fpsWindowTransfers_ * 1000u + fpsElapsed / 2u) / fpsElapsed;
    }
  }

  // Always drains RoadChase's audio event ring cleanly; mutes & suppresses events outside RoadChase.
  void fillAudioSync(uint32_t& lastSeq, road_chase::AudioSyncSnapshot& out) const {
    roadChase_.fillAudioSync(lastSeq, out);
    if (route_ != ROUTE_ROADCHASE) {
      out.settings.muted = true;
      out.musicShouldPlay = false;
      out.engineShouldPlay = false;
      out.engineSpeedNorm = 0.0f;
      out.newEventCount = 0u;
    }
  }

  uint32_t audioGeneration() const { return audioGeneration_; }

  void setAudioStats(const road_chase::AudioStats& s) { roadChase_.setAudioStats(s); }
  uint32_t transfers() const { return transfers_; }
  uint32_t skipped() const { return skipped_; }
  uint32_t frames() const { return frames_; }
  uint32_t fps() const { return fps_; }
  uint32_t lastRenderUs() const { return lastRenderUs_; }
  uint32_t maxRenderUs() const { return maxRenderUs_; }
  uint32_t lastPackSendUs() const { return lastPackSendUs_; }
  uint32_t maxPackSendUs() const { return maxPackSendUs_; }
  SuiteRoute completedRoute() const { return completedRoute_; }
  dither_gallery::EffectId completedDitherEffect() const { return completedDitherEff_; }
  dither_gallery::AlgorithmId completedDitherAlgorithm() const { return completedDitherAlg_; }
  uint32_t completedDitherEffectEpoch() const { return completedDitherEffEp_; }
  uint32_t completedDitherStateEpoch() const { return completedDitherStateEp_; }
  size_t completedVibesScene() const { return completedVibesScene_; }
  size_t completedVibesAlgorithm() const { return completedVibesAlg_; }
  uint32_t completedVibesSceneEpoch() const { return completedVibesSceneEp_; }
  uint32_t completedVibesStateEpoch() const { return completedVibesStateEp_; }
  const SuitePerfSnapshot& perf() const { return perf_; }

  void resetPerfWindow() {
    maxRenderMs_ = 0;
    maxRenderUs_ = 0;
    maxPackSendUs_ = 0;
    perf_.maxGrayUs = 0;
    perf_.maxZoomUs = 0;
    perf_.maxDitherUs = 0;
    perf_.maxRasterPackUs = 0;
    perf_.maxSpiSendUs = 0;
    perf_.maxYieldGapUsPeak = 0;
    perf_.maxYieldSleepUsPeak = 0;
    perf_.maxInputGapMs = 0;
  }

  void formatPerfLine(char* buf, size_t cap) const {
    if (!buf || cap == 0) return;
    uint32_t ep0 = 0;
    uint32_t ep1 = 0;
    if (completedRoute_ == ROUTE_DITHER) {
      ep0 = completedDitherEffEp_;
      ep1 = completedDitherStateEp_;
    } else if (completedRoute_ == ROUTE_VIBES) {
      ep0 = completedVibesSceneEp_;
      ep1 = completedVibesStateEp_;
    }
    std::snprintf(
        buf, cap,
        "PERF rt=%s ep=%lu,%lu gray_us=%lu zoom_us=%lu dither_us=%lu pack_us=%lu spi_us=%lu ren_us=%lu max_ren_us=%lu max_gray=%lu max_dith=%lu max_spi=%lu yields=%lu ygap_us=%lu max_ygap=%lu yslp_us=%lu max_yslp=%lu in_polls=%lu in_max_ms=%lu done_ms=%lu tx_ms=%lu frames=%lu xfers=%lu c_fps=%u c_cnt=%lu c_int_ms=%lu c_st=%s\n",
        routeLabel(completedRoute_),
        static_cast<unsigned long>(ep0),
        static_cast<unsigned long>(ep1),
        static_cast<unsigned long>(perf_.grayUs),
        static_cast<unsigned long>(perf_.zoomUs),
        static_cast<unsigned long>(perf_.ditherUs),
        static_cast<unsigned long>(perf_.rasterPackUs),
        static_cast<unsigned long>(perf_.spiSendUs),
        static_cast<unsigned long>(lastRenderUs_),
        static_cast<unsigned long>(maxRenderUs_),
        static_cast<unsigned long>(perf_.maxGrayUs),
        static_cast<unsigned long>(perf_.maxDitherUs),
        static_cast<unsigned long>(perf_.maxSpiSendUs),
        static_cast<unsigned long>(perf_.yields),
        static_cast<unsigned long>(perf_.maxYieldGapUs),
        static_cast<unsigned long>(perf_.maxYieldGapUsPeak),
        static_cast<unsigned long>(perf_.yieldSleepUs),
        static_cast<unsigned long>(perf_.maxYieldSleepUsPeak),
        static_cast<unsigned long>(perf_.inputPolls),
        static_cast<unsigned long>(perf_.maxInputGapMs),
        static_cast<unsigned long>(lastDisplayCycleMs_),
        static_cast<unsigned long>(lastTransferMs_),
        static_cast<unsigned long>(frames_),
        static_cast<unsigned long>(transfers_),
        unsigned(contentFps_.displayFps),
        static_cast<unsigned long>(contentFps_.changedContentCount),
        static_cast<unsigned long>(contentFps_.lastIntervalMs),
        dither_gallery::contentStateLabel(contentFps_.displayState));
  }

  const dither_gallery::ContentFpsTracker& contentFpsTracker() const { return contentFps_; }
  uint8_t diagMode() const { return diagMode_; }
  bool diagResend() const { return diagResend_; }

  void formatSensorsLine(char* buf, size_t cap) const {
    if (!buf || cap == 0u) return;
    const auto& s = accSnap_;
    const bool imuTempOk = s.imu.hasSample && s.imuSample.tempValid;

    char imuVals[72];
    if (s.imu.hasSample) {
      if (imuTempOk) {
        std::snprintf(imuVals, sizeof(imuVals), "a=%.2f,%.2f,%.2f,g=%.1f,%.1f,%.1f,t=%.1f",
                      double(s.imuSample.axG), double(s.imuSample.ayG), double(s.imuSample.azG),
                      double(s.imuSample.gxDps), double(s.imuSample.gyDps), double(s.imuSample.gzDps),
                      double(s.imuSample.tempC));
      } else {
        std::snprintf(imuVals, sizeof(imuVals), "a=%.2f,%.2f,%.2f,g=%.1f,%.1f,%.1f,t=na",
                      double(s.imuSample.axG), double(s.imuSample.ayG), double(s.imuSample.azG),
                      double(s.imuSample.gxDps), double(s.imuSample.gyDps), double(s.imuSample.gzDps));
      }
    } else {
      std::snprintf(imuVals, sizeof(imuVals), "a=na,g=na,t=na");
    }

    char baroVals[32];
    if (s.baro.hasSample) {
      std::snprintf(baroVals, sizeof(baroVals), "p=%.1f,t=%.1f",
                    double(s.baroSample.pressureHpa), double(s.baroSample.tempC));
    } else {
      std::snprintf(baroVals, sizeof(baroVals), "p=na,t=na");
    }

    char haptDiag[24];
    if (s.haptic.statusValid) {
      std::snprintf(haptDiag, sizeof(haptDiag), "ev=%02x,wd=%02x,sd=%02x",
                    unsigned(s.haptic.events), unsigned(s.haptic.warnDiag),
                    unsigned(s.haptic.seqDiag));
    } else {
      std::snprintf(haptDiag, sizeof(haptDiag), "ev=na,wd=na,sd=na");
    }

    std::snprintf(
        buf, cap,
        "SENSORS imu=%s@%02x(id=%02x,cfg=%d,v=%d,tv=%d,age=%ld,n=%lu,err=%lu,%s) baro=%s:%s@%02x(id=%02x,cfg=%d,v=%d,age=%ld,n=%lu,err=%lu,%s) hapt=%s@%02x(id=%02x,sv=%d,m=%s,cfg=%d,act=%d,sp=%d,flt=%d,%s,p=%lu,err=%lu,fk=%s,fs=%s,fr=%02x,fe=%02x,fm=%02x,fa=%02x) tilt=%d(ori=%s,ref=%d,vm=%d,v=%.2f,%.2f,own=%s/%s)\n",
        accessoryStateLabel(s.imu.state), unsigned(s.imu.addr), unsigned(s.imu.seenId),
        s.imu.configured ? 1 : 0, s.imu.hasSample ? 1 : 0, imuTempOk ? 1 : 0,
        long(s.imuAgeMs),
        static_cast<unsigned long>(s.imu.samples),
        static_cast<unsigned long>(s.imu.errors),
        imuVals,
        accessoryStateLabel(s.baro.state), baroModelLabel(s.baro.model), unsigned(s.baro.addr),
        unsigned(s.baro.seenId), s.baro.configured ? 1 : 0, s.baro.hasSample ? 1 : 0,
        long(s.baroAgeMs),
        static_cast<unsigned long>(s.baro.samples),
        static_cast<unsigned long>(s.baro.errors),
        baroVals,
        accessoryStateLabel(s.haptic.state), unsigned(s.haptic.addr), unsigned(s.haptic.seenId),
        s.haptic.statusValid ? 1 : 0, hapticModeLabel(s.haptic.mode),
        s.haptic.configured ? 1 : 0, s.haptic.pulseActive ? 1 : 0,
        s.haptic.stopPending ? 1 : 0, s.haptic.faulted ? 1 : 0,
        haptDiag,
        static_cast<unsigned long>(s.haptic.pulses),
        static_cast<unsigned long>(s.haptic.errors),
        hapticFailKindLabel(s.haptic.failKind),
        hapticFailStageLabel(s.haptic.failStage),
        unsigned(s.haptic.failReg),
        unsigned(s.haptic.failExpected),
        unsigned(s.haptic.failMask),
        unsigned(s.haptic.failActual),
        s.tiltEnabled ? 1 : 0, tiltOrientationLabel(s.tiltOrientation),
        s.tiltRefReady ? 1 : 0, s.tiltVibMasked ? 1 : 0,
        double(s.tiltX), double(s.tiltY),
        axisOwnerLabel(s.ownerX), axisOwnerLabel(s.ownerY));
  }

 private:
  RoadChaseAdapter roadChase_{};
  EyesAdapter eyes_{};
  DitherSuiteAdapter dither_{};
  VibesSuiteAdapter vibes_{};

  uint32_t audioGeneration_ = 0;
  uint32_t sessionGen_ = 1u;
  SuiteRoute route_ = ROUTE_MENU;

  dither_gallery::ContentActivityState currentRouterActivity() const {
    if (diagMode_ != DIAG_OFF) {
      return (diagMode_ == DIAG_MOTION_BINARY || diagMode_ == DIAG_MOTION_GRADIENT)
                 ? dither_gallery::ContentActivityState::Active
                 : dither_gallery::ContentActivityState::Static;
    }
    switch (route_) {
      case ROUTE_ROADCHASE:
        if (roadChase_.game().state == road_chase::ST_PLAY) {
          return dither_gallery::ContentActivityState::Active;
        }
        if (roadChase_.game().state == road_chase::ST_PAUSE) {
          return dither_gallery::ContentActivityState::Paused;
        }
        return dither_gallery::ContentActivityState::Idle;
      case ROUTE_EYES1:
        return dither_gallery::ContentActivityState::Active;
      case ROUTE_DITHER:
        if (dither_.app().menuOpen()) return dither_gallery::ContentActivityState::Idle;
        return dither_.app().isPlaying() ? dither_gallery::ContentActivityState::Active
                                         : dither_gallery::ContentActivityState::Paused;
      case ROUTE_VIBES:
        if (vibes_.app().menuOpen() ||
            vibes_.app().mode() == vibes_app::VibesMode::Browse ||
            vibes_.app().mode() == vibes_app::VibesMode::Info) {
          return dither_gallery::ContentActivityState::Idle;
        }
        if (vibes_app::VibesEngine::sceneUsesLenticularMode1(
                vibes_.app().sceneIndex(), vibes_.app().params())) {
          return dither_gallery::ContentActivityState::Static;
        }
        return vibes_.app().isPlaying() ? dither_gallery::ContentActivityState::Active
                                        : dither_gallery::ContentActivityState::Paused;
      case ROUTE_MENU:
      default:
        return dither_gallery::ContentActivityState::Idle;
    }
  }
  AppSlot selected_ = APP_ROADCHASE;
  AppSlot lastApp_ = APP_ROADCHASE;
  bool hasReturnApp_ = false;
  bool overlayVisible_ = true;

  uint32_t latchedPadMask_ = 0;
  bool latchedStickClick_ = false;
  uint32_t prevPadDown_ = 0;
  bool prevStickClick_ = false;

  bool chordArming_ = false;
  bool chordTriggered_ = false;
  bool chordBlocked_ = false;
  uint32_t chordStartMs_ = 0;

  uint32_t pendingSoloBit_ = 0;
  uint32_t pendingSoloStartMs_ = 0;

  uint32_t menuAxisRepeatAtMs_ = 0;
  int menuAxisDir_ = 0;

  bool keyRawLast_ = false;
  bool keyStable_ = false;
  uint32_t keyDebounceAtMs_ = 0;
  uint32_t keyPressedAtMs_ = 0;
  bool keyHoldFired_ = false;
  bool keyLatched_ = false;

  bool stickOnline_ = false;
  bool padOnline_ = false;
  BatteryReading battery_{};

  bool sensorsModal_ = false;
  uint8_t sensorsPage_ = 0u;
  uint8_t sensorsCursor_ = 0u;
  int sensorsAxisXDir_ = 0;
  uint32_t sensorsAxisXRepeatMs_ = 0u;
  int sensorsAxisYDir_ = 0;
  uint32_t sensorsAxisYRepeatMs_ = 0u;

  bool tiltEnabled_ = false;
  TiltOrientation tiltOrientation_ = TiltOrientation::Deg0;
  uint32_t tiltRecenterSeq_ = 0u;
  uint32_t appliedRecenterSeq_ = 0u;
  HapticMode hapticMode_ = HapticMode::Off;
  uint32_t hapticStopSeq_ = 0u;
  uint32_t appliedStopSeq_ = 0u;
  bool hapticTestPending_ = false;
  uint8_t hapticTestDrive_ = SuiteDa7280Haptic::kFeedbackDriveLow;
  uint32_t hapticTestMs_ = SuiteDa7280Haptic::kDefaultTestMs;
  bool sparseHapticPending_ = false;
  uint8_t sparseHapticDrive_ = SuiteDa7280Haptic::kFeedbackDriveLow;
  uint32_t sparseHapticMs_ = SuiteDa7280Haptic::kDefaultFeedbackMs;
  AccessorySnapshot accSnap_{};
  uint32_t lastRoadChaseAudioSeq_ = 0u;

  void queueSparseFeedback(uint8_t drive, uint32_t ms) {
    if (hapticMode_ != HapticMode::Low) return;
    if (!accSnap_.haptic.idVerified || !accSnap_.haptic.configured || accSnap_.haptic.faulted) {
      return;
    }
    sparseHapticPending_ = true;
    sparseHapticDrive_ = drive;
    sparseHapticMs_ = ms;
  }

  void checkRoadChaseSparseHaptic() {
    const auto& ev = roadChase_.game().audioEvents;
    const uint32_t cur = ev.writeSeq;
    const uint32_t delta = uint32_t(cur - lastRoadChaseAudioSeq_);
    if (delta == 0u) return;
    const uint32_t count = std::min<uint32_t>(delta, uint32_t(road_chase::kAudioRingCap));
    const uint32_t first = uint32_t(cur - count + 1u);
    bool wantPulse = false;
    uint32_t pulseMs = SuiteDa7280Haptic::kDefaultFeedbackMs;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t s = uint32_t(first + i);
      const auto& slot = ev.slots[s % road_chase::kAudioRingCap];
      if (slot.seq != s) continue;
      if (slot.sfx == road_chase::SFX_HIT || slot.sfx == road_chase::SFX_EXPLOSION ||
          slot.sfx == road_chase::SFX_SCENE_CHIME || slot.sfx == road_chase::SFX_GAME_OVER) {
        wantPulse = true;
        if (slot.sfx == road_chase::SFX_EXPLOSION || slot.sfx == road_chase::SFX_GAME_OVER) {
          pulseMs = 70u;
        }
      }
    }
    lastRoadChaseAudioSeq_ = cur;
    if (wantPulse && roadChase_.game().state == road_chase::ST_PLAY) {
      queueSparseFeedback(SuiteDa7280Haptic::kFeedbackDriveLow, pulseMs);
    }
  }

  dither_gallery::DisplayCadenceTracker cadence_{};
  dither_gallery::ContentFpsTracker contentFps_{};
  uint8_t diagMode_ = DIAG_OFF;
  bool diagResend_ = false;
  uint32_t diagMotionPhase_ = 0u;
  uint32_t lastDisplayCycleMs_ = 0;
  bool hasDisplayCycle_ = false;
  uint32_t lastTransferMs_ = 0;
  bool hasTransfer_ = false;
  uint32_t fpsWindowStartMs_ = 0;
  uint32_t fpsWindowTransfers_ = 0;
  uint32_t fps_ = 0;
  uint32_t lastRenderMs_ = 0;
  uint32_t maxRenderMs_ = 0;
  uint32_t transfers_ = 0;
  uint32_t skipped_ = 0;
  uint32_t frames_ = 0;
  uint32_t lastRenderUs_ = 0;
  uint32_t maxRenderUs_ = 0;
  uint32_t lastPackSendUs_ = 0;
  uint32_t maxPackSendUs_ = 0;
  SuiteRoute completedRoute_ = ROUTE_MENU;
  dither_gallery::EffectId completedDitherEff_ = dither_gallery::EffectId::Plasma;
  dither_gallery::AlgorithmId completedDitherAlg_ = dither_gallery::AlgorithmId::Bayer4;
  uint32_t completedDitherEffEp_ = 0;
  uint32_t completedDitherStateEp_ = 0;
  size_t completedVibesScene_ = 0;
  size_t completedVibesAlg_ = size_t(dither_gallery::AlgorithmId::Bayer4);
  uint32_t completedVibesSceneEp_ = 0;
  uint32_t completedVibesStateEp_ = 0;
  SuitePerfSnapshot perf_{};

  void stepKeyButton(uint32_t nowMs, bool rawDown, bool& shortOut, bool& holdOut) {
    shortOut = false;
    holdOut = false;
    if (rawDown != keyRawLast_) {
      keyRawLast_ = rawDown;
      keyDebounceAtMs_ = nowMs;
    }
    if (uint32_t(nowMs - keyDebounceAtMs_) < kKeyDebounceMs) {
      return;
    }
    if (rawDown != keyStable_) {
      keyStable_ = rawDown;
      if (keyStable_) {
        if (!keyLatched_) {
          keyPressedAtMs_ = nowMs;
          keyHoldFired_ = false;
        }
      } else {
        if (!keyLatched_ && !keyHoldFired_) {
          shortOut = true;
        }
        keyLatched_ = false;
        keyHoldFired_ = false;
      }
    } else if (!keyStable_) {
      keyLatched_ = false;
    } else if (keyStable_ && !keyLatched_ && !keyHoldFired_) {
      if (uint32_t(nowMs - keyPressedAtMs_) >= kKeyHoldMs) {
        keyHoldFired_ = true;
        holdOut = true;
      }
    }
  }

  void enterApp(AppSlot target, uint32_t nowMs, uint32_t rawDown, bool rawStickDown) {
    latchedPadMask_ |= rawDown;
    latchedStickClick_ |= rawStickDown;
    chordArming_ = false;
    chordTriggered_ = false;
    chordBlocked_ = false;
    pendingSoloBit_ = 0u;

    if (target == APP_ROADCHASE) {
      eyes_.suspend(nowMs);
      dither_.suspend(nowMs);
      vibes_.suspend(nowMs);
      roadChase_.enter(nowMs, overlayVisible_);
      route_ = ROUTE_ROADCHASE;
    } else if (target == APP_EYES1) {
      roadChase_.suspend(nowMs);
      dither_.suspend(nowMs);
      vibes_.suspend(nowMs);
      eyes_.enter(nowMs);
      route_ = ROUTE_EYES1;
    } else if (target == APP_DITHER) {
      roadChase_.suspend(nowMs);
      eyes_.suspend(nowMs);
      vibes_.suspend(nowMs);
      dither_.enter(nowMs, overlayVisible_);
      route_ = ROUTE_DITHER;
    } else {
      roadChase_.suspend(nowMs);
      eyes_.suspend(nowMs);
      dither_.suspend(nowMs);
      vibes_.enter(nowMs, overlayVisible_);
      route_ = ROUTE_VIBES;
    }
    ++audioGeneration_;
    ++sessionGen_;
    ++hapticStopSeq_;
    hapticTestPending_ = false;
    sparseHapticPending_ = false;
    sensorsModal_ = false;
    lastRoadChaseAudioSeq_ = roadChase_.game().audioEvents.writeSeq;
    diagMode_ = DIAG_OFF;
    diagResend_ = false;
    diagMotionPhase_ = 0u;
    contentFps_.beginSession(nowMs);
    lastApp_ = target;
    hasReturnApp_ = true;
  }

  void openMenuFromApp(uint32_t nowMs, uint32_t rawDown, bool rawStickDown) {
    latchedPadMask_ |= rawDown;
    latchedStickClick_ |= rawStickDown;
    if (route_ == ROUTE_ROADCHASE) {
      roadChase_.suspend(nowMs);
    } else if (route_ == ROUTE_EYES1) {
      eyes_.suspend(nowMs);
    } else if (route_ == ROUTE_DITHER) {
      dither_.suspend(nowMs);
    } else if (route_ == ROUTE_VIBES) {
      vibes_.suspend(nowMs);
    }
    ++audioGeneration_;
    ++sessionGen_;
    ++hapticStopSeq_;
    hapticTestPending_ = false;
    sparseHapticPending_ = false;
    sensorsModal_ = false;
    lastRoadChaseAudioSeq_ = roadChase_.game().audioEvents.writeSeq;
    diagMode_ = DIAG_OFF;
    diagResend_ = false;
    diagMotionPhase_ = 0u;
    contentFps_.beginSession(nowMs);
    selected_ = lastApp_;
    menuAxisDir_ = 0;
    route_ = ROUTE_MENU;
  }

  void stepMenuInput(uint32_t nowMs,
                     const road_chase::StickSample& rawStick,
                     const road_chase::PadEvents& rawPad,
                     uint32_t pressed,
                     bool clickEdge,
                     bool keyShortEdge,
                     bool keyHoldEdge) {
    if (pressed & (1u << road_chase::kPinX)) {
      sensorsModal_ = true;
      sensorsPage_ = 0u;
      sensorsCursor_ = 0u;
      sensorsAxisXDir_ = 0;
      sensorsAxisYDir_ = 0;
      ++sessionGen_;
      contentFps_.beginSession(nowMs);
      return;
    }

    float vy = 0.0f;
    if (rawPad.online && std::fabs(rawPad.vy) > std::fabs(vy)) vy = rawPad.vy;
    if (rawStick.online && std::fabs(rawStick.vy) > std::fabs(vy)) vy = rawStick.vy;

    const int dir = (vy > kMenuAxisThreshold) ? -1 : ((vy < -kMenuAxisThreshold) ? 1 : 0);
    if (dir == 0) {
      menuAxisDir_ = 0;
    } else if (dir != menuAxisDir_ || int32_t(nowMs - menuAxisRepeatAtMs_) >= 0) {
      const size_t idx =
          (size_t(selected_) + size_t(kAppCount) + size_t(dir > 0 ? 1 : kAppCount - 1)) % kAppCount;
      selected_ = AppSlot(idx);
      menuAxisDir_ = dir;
      menuAxisRepeatAtMs_ = nowMs + kMenuRepeatMs;
      queueSparseFeedback(SuiteDa7280Haptic::kFeedbackDriveLow,
                          SuiteDa7280Haptic::kDefaultFeedbackMs);
    }

    if (keyShortEdge) {
      selected_ = AppSlot((size_t(selected_) + 1u) % kAppCount);
      queueSparseFeedback(SuiteDa7280Haptic::kFeedbackDriveLow,
                          SuiteDa7280Haptic::kDefaultFeedbackMs);
    }

    const uint32_t rawDown = rawPad.online ? rawPad.downMask : 0u;
    const bool rawClick = rawStick.online && rawStick.buttonDown;
    if ((pressed & ((1u << road_chase::kPinA) | (1u << road_chase::kPinStart))) || clickEdge ||
        keyHoldEdge) {
      enterApp(selected_, nowMs, rawDown, rawClick);
      return;
    }
    if ((pressed & (1u << road_chase::kPinB)) && hasReturnApp_) {
      enterApp(lastApp_, nowMs, rawDown, rawClick);
    }
  }

  void stepSensorsModalInput(uint32_t nowMs,
                             const road_chase::StickSample& rawStick,
                             const road_chase::PadEvents& rawPad,
                             uint32_t pressed,
                             bool clickEdge,
                             bool keyShortEdge,
                             bool keyHoldEdge) {
    if ((pressed & ((1u << road_chase::kPinB) | (1u << road_chase::kPinX))) || keyHoldEdge) {
      sensorsModal_ = false;
      ++sessionGen_;
      contentFps_.beginSession(nowMs);
      return;
    }

    float vx = 0.0f;
    if (rawPad.online && std::fabs(rawPad.vx) > std::fabs(vx)) vx = rawPad.vx;
    if (rawStick.online && std::fabs(rawStick.vx) > std::fabs(vx)) vx = rawStick.vx;
    const int dirX = (vx > kMenuAxisThreshold) ? 1 : ((vx < -kMenuAxisThreshold) ? -1 : 0);
    if (dirX == 0) {
      sensorsAxisXDir_ = 0;
    } else if (dirX != sensorsAxisXDir_ || int32_t(nowMs - sensorsAxisXRepeatMs_) >= 0) {
      sensorsPage_ = uint8_t((int(sensorsPage_) + dirX + 3) % 3);
      if (sensorsCursor_ >= 5u) sensorsCursor_ = 0u;
      sensorsAxisXDir_ = dirX;
      sensorsAxisXRepeatMs_ = nowMs + kMenuRepeatMs;
    }

    float vy = 0.0f;
    if (rawPad.online && std::fabs(rawPad.vy) > std::fabs(vy)) vy = rawPad.vy;
    if (rawStick.online && std::fabs(rawStick.vy) > std::fabs(vy)) vy = rawStick.vy;
    const int dirY = (vy > kMenuAxisThreshold) ? -1 : ((vy < -kMenuAxisThreshold) ? 1 : 0);
    if (dirY == 0) {
      sensorsAxisYDir_ = 0;
    } else if (dirY != sensorsAxisYDir_ || int32_t(nowMs - sensorsAxisYRepeatMs_) >= 0) {
      if (sensorsPage_ == 1u) {
        sensorsCursor_ = uint8_t((int(sensorsCursor_) + dirY + 5) % 5);
      }
      sensorsAxisYDir_ = dirY;
      sensorsAxisYRepeatMs_ = nowMs + kMenuRepeatMs;
    }

    if (keyShortEdge) {
      if (sensorsPage_ == 1u) {
        sensorsCursor_ = uint8_t((sensorsCursor_ + 1u) % 5u);
      } else {
        sensorsPage_ = uint8_t((sensorsPage_ + 1u) % 3u);
      }
    }

    if ((pressed & ((1u << road_chase::kPinA) | (1u << road_chase::kPinStart))) || clickEdge) {
      if (sensorsPage_ == 1u) {
        switch (sensorsCursor_) {
          case 0:
            tiltEnabled_ = !tiltEnabled_;
            ++tiltRecenterSeq_;
            break;
          case 1:
            tiltOrientation_ = TiltOrientation((uint8_t(tiltOrientation_) + 1u) & 3u);
            ++tiltRecenterSeq_;
            break;
          case 2:
            ++tiltRecenterSeq_;
            break;
          case 3:
            hapticMode_ = (hapticMode_ == HapticMode::Off) ? HapticMode::Low : HapticMode::Off;
            if (hapticMode_ == HapticMode::Off) {
              ++hapticStopSeq_;
            }
            break;
          case 4:
          default:
            if (hapticMode_ == HapticMode::Low && accSnap_.haptic.idVerified &&
                accSnap_.haptic.configured && !accSnap_.haptic.faulted) {
              hapticTestPending_ = true;
              hapticTestDrive_ = SuiteDa7280Haptic::kFeedbackDriveLow;
              hapticTestMs_ = SuiteDa7280Haptic::kDefaultTestMs;
            }
            break;
        }
      }
    }
  }

  void disambiguateSoloChordEdges(uint32_t nowMs,
                                  uint32_t effDown,
                                  uint32_t pressed,
                                  bool stickDeflected,
                                  road_chase::PadEvents& appPad) {
    constexpr uint32_t kSelectBit = (1u << road_chase::kPinSelect);
    constexpr uint32_t kStartBit = (1u << road_chase::kPinStart);
    constexpr uint32_t kNonChordBits = (1u << road_chase::kPinA) | (1u << road_chase::kPinB) |
                                       (1u << road_chase::kPinX);

    const bool selPressed = (pressed & kSelectBit) != 0u;
    const bool strPressed = (pressed & kStartBit) != 0u;

    if (selPressed && !strPressed) {
      if (stickDeflected || (effDown & kNonChordBits)) {
        appPad.select = true;
        pendingSoloBit_ = 0u;
      } else {
        pendingSoloBit_ = kSelectBit;
        pendingSoloStartMs_ = nowMs;
      }
    } else if (strPressed && !selPressed) {
      if (stickDeflected || (effDown & kNonChordBits)) {
        appPad.start = true;
        pendingSoloBit_ = 0u;
      } else {
        pendingSoloBit_ = kStartBit;
        pendingSoloStartMs_ = nowMs;
      }
    } else if (pendingSoloBit_ != 0u) {
      const bool stillHeld = (effDown & pendingSoloBit_) != 0u;
      const bool timedOut = uint32_t(nowMs - pendingSoloStartMs_) >= kChordDisambigWindowMs;
      const bool otherActed = (pressed & kNonChordBits) != 0u;
      if (!stillHeld || timedOut || otherActed) {
        if (pendingSoloBit_ == kSelectBit) appPad.select = true;
        else if (pendingSoloBit_ == kStartBit) appPad.start = true;
        pendingSoloBit_ = 0u;
      }
    }

    // While disambiguating a solo SELECT/START press, mask its down bit until emitted.
    appPad.downMask &= ~pendingSoloBit_;
  }
};

// Renders the readable 3-page Sensors / Controls / About modal (scale 3 body, scale 4 title).
inline void renderSensorsModalWithContentHash(const SuiteSnapshot& snap,
                                               road_chase::DisplayFrame& out,
                                               uint32_t* outContentHash = nullptr) {
  out.clearWhite();
  using namespace road_chase::render_detail;
  namespace sp = road_chase::sprites;

  const auto& acc = snap.accessories;
  const char* titles[3] = {"SENSORS 1/3", "CONTROLS 2/3", "ABOUT 3/3"};
  drawCenteredHaloText(out, 22, titles[snap.sensorsPage % 3u], 4);

  char line[48];
  const uint8_t pg = snap.sensorsPage % 3u;
  if (pg == 0u) {
    if (acc.imu.hasSample) {
      std::snprintf(line, sizeof(line), "IMU %02X:LIVE A:%ld E:%lu",
                    unsigned(acc.imu.addr), long(acc.imuAgeMs),
                    static_cast<unsigned long>(acc.imu.errors));
      drawHaloText(out, 12, 48, line, 3);
      if (acc.imuSample.tempValid) {
        std::snprintf(line, sizeof(line), "A:%.2f,%.2f,%.2fG %.1fC",
                      double(acc.imuSample.axG), double(acc.imuSample.ayG),
                      double(acc.imuSample.azG), double(acc.imuSample.tempC));
      } else {
        std::snprintf(line, sizeof(line), "A:%.2f,%.2f,%.2fG T:--",
                      double(acc.imuSample.axG), double(acc.imuSample.ayG),
                      double(acc.imuSample.azG));
      }
      drawHaloText(out, 12, 70, line, 3);
      std::snprintf(line, sizeof(line), "G:%.0f,%.0f,%.0f DPS",
                    double(acc.imuSample.gxDps), double(acc.imuSample.gyDps),
                    double(acc.imuSample.gzDps));
      drawHaloText(out, 12, 92, line, 3);
    } else if (acc.imu.state == AccessoryState::WrongChip) {
      std::snprintf(line, sizeof(line), "IMU %02X:WRONG ID:%02X (0-WR)",
                    unsigned(acc.imu.addr), unsigned(acc.imu.seenId));
      drawHaloText(out, 12, 48, line, 3);
      drawHaloText(out, 12, 70, "A:--  G:--  T:--", 3);
      drawHaloText(out, 12, 92, "EXPECT LSM6DS3TR-C 6A", 3);
    } else {
      std::snprintf(line, sizeof(line), "IMU --:%s A:%ld E:%lu",
                    accessoryStateLabel(acc.imu.state),
                    long(acc.imuAgeMs),
                    static_cast<unsigned long>(acc.imu.errors));
      drawHaloText(out, 12, 48, line, 3);
      drawHaloText(out, 12, 70, "A:--  G:--  T:--", 3);
      drawHaloText(out, 12, 92, "G:-- DPS", 3);
    }

    if (acc.baro.state == AccessoryState::WrongChip) {
      std::snprintf(line, sizeof(line), "BARO %02X:UNK ID:%02X (0-WR)",
                    unsigned(acc.baro.addr), unsigned(acc.baro.seenId));
      drawHaloText(out, 12, 114, line, 3);
      std::snprintf(line, sizeof(line), "P:-- HPA  E:%lu",
                    static_cast<unsigned long>(acc.baro.errors));
      drawHaloText(out, 12, 136, line, 3);
    } else {
      std::snprintf(line, sizeof(line), "B%02X:%s %s A:%ld E:%lu",
                    unsigned(acc.baro.addr), baroModelLabel(acc.baro.model),
                    accessoryStateLabel(acc.baro.state),
                    long(acc.baroAgeMs),
                    static_cast<unsigned long>(acc.baro.errors));
      drawHaloText(out, 12, 114, line, 3);
      if (acc.baro.hasSample) {
        std::snprintf(line, sizeof(line), "P:%.1fHPA  T:%.1fC",
                      double(acc.baroSample.pressureHpa), double(acc.baroSample.tempC));
      } else {
        std::snprintf(line, sizeof(line), "P:-- HPA  T:-- C");
      }
      drawHaloText(out, 12, 136, line, 3);
    }

    std::snprintf(line, sizeof(line), "HAPT %02X:%s %s S:%d E:%lu",
                  unsigned(acc.haptic.addr),
                  acc.haptic.idVerified ? "BA" : "--",
                  hapticModeLabel(acc.haptic.mode),
                  acc.haptic.statusValid ? 1 : 0,
                  static_cast<unsigned long>(acc.haptic.errors));
    drawHaloText(out, 12, 158, line, 3);

    std::snprintf(line, sizeof(line), "TILT:%s %s %s/%s",
                  acc.tiltEnabled ? tiltOrientationLabel(acc.tiltOrientation) : "OFF",
                  acc.tiltRefReady ? "REF" : "---",
                  axisOwnerLabel(acc.ownerX), axisOwnerLabel(acc.ownerY));
    drawHaloText(out, 12, 180, line, 3);
    if (acc.haptic.failKind != HapticFailKind::None) {
      std::snprintf(line, sizeof(line), "FAIL:%s %s R%02X %02X/%02X>%02X",
                    hapticFailKindLabel(acc.haptic.failKind),
                    hapticFailStageLabel(acc.haptic.failStage),
                    unsigned(acc.haptic.failReg),
                    unsigned(acc.haptic.failExpected),
                    unsigned(acc.haptic.failMask),
                    unsigned(acc.haptic.failActual));
      for (char* p = line; *p; ++p) {
        if (*p >= 'a' && *p <= 'z') *p = char(*p - 'a' + 'A');
      }
      drawHaloText(out, 12, 202, line, 3);
    }
  } else if (pg == 1u) {
    char items[5][34];
    std::snprintf(items[0], sizeof(items[0]), "TILT: %s (%s)",
                  acc.tiltEnabled ? "ON" : "OFF",
                  acc.tiltRefReady ? "REF OK" : (acc.tiltEnabled ? "WAIT" : "--"));
    std::snprintf(items[1], sizeof(items[1]), "ORIENT: %s DEG",
                  tiltOrientationLabel(acc.tiltOrientation));
    std::snprintf(items[2], sizeof(items[2]), "RECENTER GRAVITY (%s)",
                  acc.imu.hasSample ? "IMU OK" : "NO IMU");
    std::snprintf(items[3], sizeof(items[3]), "HAPTICS: %s (ID:%s CFG:%d)",
                  hapticModeLabel(acc.haptic.mode),
                  acc.haptic.idVerified ? "BA" : "--",
                  acc.haptic.configured ? 1 : 0);
    const bool testOk = (acc.haptic.mode == HapticMode::Low) && acc.haptic.idVerified &&
                        acc.haptic.configured && !acc.haptic.faulted;
    std::snprintf(items[4], sizeof(items[4]), "TEST PULSE: %s",
                  testOk ? "120MS LOW" : "LOCKED");

    for (uint8_t i = 0; i < 5u; ++i) {
      const int rowY = 50 + int(i) * 31;
      const bool sel = (i == snap.sensorsCursor);
      if (sel) {
        sp::fillRect(out, 12, rowY, 376, 27, false);
        sp::drawRectOutline(out, 14, rowY + 2, 372, 23, true, 1);
        drawTextRaw(out, 20, rowY + 6, ">", true, 3);
        drawTextRaw(out, 36, rowY + 6, items[i], true, 3);
      } else {
        drawCardBox(out, 12, rowY, 376, 27);
        drawTextRaw(out, 36, rowY + 6, items[i], false, 3);
      }
    }
  } else {
    std::snprintf(line, sizeof(line), "%s V%s %s", suiteName, suiteVersion, suiteCreated);
    drawHaloText(out, 12, 52, line, 3);
    std::snprintf(line, sizeof(line), "RC%s E%s DG%s VB%s",
                  road_chase::version, rlcd_eyes::version,
                  dither_gallery::version, vibes_app::version);
    drawHaloText(out, 12, 79, line, 3);
    drawHaloText(out, 12, 106, "TILT:GRAV DB65MG IDLE<250MS", 3);
    drawHaloText(out, 12, 133, "ALT:OFF TEMP:SENSOR DIE ONLY", 3);
    drawHaloText(out, 12, 160, "BAT:GPIO4 VOLTS SOC/CHG:UNK", 3);
    drawHaloText(out, 12, 187, "HAPT:RTWM <=2.1VRMS/2.25VPK", 3);
  }

  drawCenteredHaloText(out, 224, "L/R:PAGE  U/D:ITEM  A:SET", 3);
  drawCenteredHaloText(out, 247, "B/X:BACK TO APP MENU", 3);

  if (outContentHash) {
    *outContentHash = hashDisplayFrame(out);
  }

  if (snap.overlayVisible) {
    char topLeft[48];
    std::snprintf(topLeft, sizeof(topLeft), "%s V%s %s", suiteName, suiteVersion, suiteCreated);
    drawHaloText(out, 8, 6, topLeft, 2);
    drawBatteryUnknownBadge(
        out, road_chase::kWidth - 8, 4, snap.batteryText[0] ? snap.batteryText : "--", 3, false);
  }
}

// Renders the active route full-bleed across the 400x300 1-bit DisplayFrame.
inline void renderSuiteMenuWithContentHash(const SuiteSnapshot& snap,
                                           road_chase::DisplayFrame& out,
                                           uint32_t* outContentHash = nullptr) {
  if (snap.sensorsModal) {
    renderSensorsModalWithContentHash(snap, out, outContentHash);
    return;
  }
  out.clearWhite();
  using namespace road_chase::render_detail;
  namespace sp = road_chase::sprites;

  drawCenteredHaloText(out, 22, "SELECT RLCD APP", 4);

  for (size_t i = 0; i < kAppCount; ++i) {
    const auto& entry = kAppRegistry[i];
    const int cardY = 46 + int(i) * 43;
    const bool isSel = (int(i) == int(snap.selected));
    const bool isResumeTarget = (snap.hasReturnApp && entry.slot == snap.lastApp);

    char verLine[32];
    std::snprintf(verLine, sizeof(verLine), "V%s%s",
                  entry.version, isResumeTarget ? " ACTIVE" : "");
    const int verW = textWidth(verLine, 2);

    if (isSel) {
      sp::fillRect(out, 12, cardY, 376, 41, false);
      sp::drawRectOutline(out, 15, cardY + 2, 370, 37, true, 1);
      drawTextRaw(out, 22, cardY + 4, ">", true, 3);
      drawTextRaw(out, 40, cardY + 4, entry.displayName, true, 3);
      drawTextRaw(out, 378 - verW, cardY + 7, verLine, true, 2);
      drawTextRaw(out, 40, cardY + 22, entry.subtitle, true, 3);
    } else {
      drawCardBox(out, 12, cardY, 376, 41);
      drawTextRaw(out, 40, cardY + 4, entry.displayName, false, 3);
      drawTextRaw(out, 378 - verW, cardY + 7, verLine, false, 2);
      drawTextRaw(out, 40, cardY + 22, entry.subtitle, false, 3);
    }
  }

  drawCenteredHaloText(out, 224, "A:OPEN  X:SENSORS  Y:HUD", 3);
  if (snap.hasReturnApp) {
    drawCenteredHaloText(out, 247, "B:RESUME  KEY:NEXT", 3);
  } else {
    drawCenteredHaloText(out, 247, "SEL+STR/KEY 0.8S:MENU", 3);
  }

  if (outContentHash) {
    *outContentHash = hashDisplayFrame(out);
  }

  if (snap.overlayVisible) {
    char topLeft[48];
    std::snprintf(topLeft, sizeof(topLeft), "%s V%s %s", suiteName, suiteVersion, suiteCreated);
    drawHaloText(out, 8, 6, topLeft, 2);
    drawBatteryUnknownBadge(
        out, road_chase::kWidth - 8, 4, snap.batteryText[0] ? snap.batteryText : "--", 3, false);
  }
}

inline void renderSuiteMenu(const SuiteSnapshot& snap, road_chase::DisplayFrame& out) {
  renderSuiteMenuWithContentHash(snap, out, nullptr);
}

namespace detail {
inline void renderDiagPattern(uint8_t mode, uint32_t phase, road_chase::DisplayFrame& out) {
  static constexpr uint8_t kBayer4[4][4] = {
      {0, 8, 2, 10},
      {12, 4, 14, 6},
      {3, 11, 1, 9},
      {15, 7, 13, 5},
  };
  if (mode == DIAG_STATIC_BLACK) {
    std::memset(out.bytes, 0x00, sizeof(out.bytes));
    return;
  }
  if (mode == DIAG_STATIC_WHITE) {
    out.clearWhite();
    return;
  }
  out.clearWhite();
  for (int y = 0; y < road_chase::kHeight; ++y) {
    for (int x = 0; x < road_chase::kWidth; ++x) {
      bool white = true;
      if (mode == DIAG_STATIC_RAMP) {
        const uint8_t v = uint8_t((x * 255) / (road_chase::kWidth - 1));
        white = (v > kBayer4[y & 3][x & 3] * 16u);
      } else if (mode == DIAG_STATIC_CHECKER) {
        white = (((x >> 3) + (y >> 3)) & 1) == 0;
      } else if (mode == DIAG_MOTION_BINARY || mode == DIAG_MOTION_GRADIENT) {
        // Matched diagonal 64-px triangle wave field (4 px/step): differs ONLY in threshold vs Bayer4 gradient!
        const uint32_t shift = ((phase & 255u) * 4u) & 63u;
        const uint32_t u = (uint32_t(x) + uint32_t(y) + shift) & 63u;
        const uint8_t field = uint8_t((u < 32u) ? ((u * 255u) / 31u) : (((63u - u) * 255u) / 31u));
        white = (mode == DIAG_MOTION_BINARY)
                    ? (field >= 128u)
                    : (field > kBayer4[y & 3][x & 3] * 16u);
      }
      if (!white) out.setWhite(x, y, false);
    }
  }
}
}  // namespace detail

inline void renderSuiteFrameWithContentHash(const SuiteSnapshot& snap,
                                            road_chase::DisplayFrame& out,
                                            SuiteRenderScratch& scratch,
                                            uint32_t* outContentHash = nullptr) {
  // Non-dither apps must not inherit the previous renderer's phase measurements.
  scratch.lastFrameTimings = dither_gallery::RenderPhaseTimingsUs{};
  if (snap.diagMode != DIAG_OFF) {
    detail::renderDiagPattern(snap.diagMode, snap.diagMotionPhase, out);
    if (outContentHash) {
      *outContentHash = road_chase::render_detail::hashDisplayFrame(out);
    }
    if (snap.overlayVisible) {
      char topLeft[48];
      std::snprintf(topLeft, sizeof(topLeft), "DIAG:%s R%d",
                    diagModeName(snap.diagMode), snap.diagResend ? 1 : 0);
      if (snap.diagMode == DIAG_STATIC_BLACK) {
        EyesAdapter::drawDarkHaloWhiteText(out, 8, 6, topLeft, 2);
      } else {
        road_chase::render_detail::drawHaloText(out, 8, 6, topLeft, 2);
      }
    }
    dither_gallery::ui_detail::PersistentFpsGauge gauge{
        snap.contentFps, snap.contentState, true};
    dither_gallery::ui_detail::drawPersistentFpsGauge(
        out, gauge, snap.diagMode == DIAG_STATIC_BLACK);
    return;
  }

  if (snap.route == ROUTE_ROADCHASE) {
    road_chase::renderDisplayFrameWithContentHash(snap.roadChase, out, outContentHash);
  } else if (snap.route == ROUTE_EYES1) {
    EyesAdapter::renderToDisplayFrame(
        snap.eyesPose, snap.eyesVirtualMs, snap.overlayVisible, out, scratch,
        snap.batteryText[0] ? snap.batteryText : "--", outContentHash);
  } else if (snap.route == ROUTE_DITHER) {
    DitherSuiteAdapter::renderToDisplayFrame(
        snap.dither, snap.ditherVirtualMs, out, scratch, outContentHash);
  } else if (snap.route == ROUTE_VIBES) {
    VibesSuiteAdapter::renderToDisplayFrame(
        snap.vibes, snap.vibesVirtualMs, out, scratch, outContentHash);
  } else {
    renderSuiteMenuWithContentHash(snap, out, outContentHash);
  }

  // Subtle top-center chord hold gauge when SELECT+START is actively counting down.
  if (snap.chordHolding && snap.chordProgress > 0.0f) {
    const int barW = 120;
    const int bx = (road_chase::kWidth - barW) / 2;
    const int fillW = std::max(4, std::min(barW - 4, int(float(barW - 4) * snap.chordProgress)));
    const bool whiteFg = (snap.route == ROUTE_EYES1);
    road_chase::sprites::fillRect(out, bx - 2, 22, barW + 4, 16, !whiteFg);
    road_chase::sprites::drawRectOutline(out, bx, 24, barW, 12, whiteFg, 1);
    road_chase::sprites::fillRect(out, bx + 2, 26, fillW, 8, whiteFg);
  }

  const dither_gallery::ui_detail::PersistentFpsGauge gauge{
      snap.contentFps, snap.contentState, true};
  dither_gallery::ui_detail::drawPersistentFpsGauge(
      out, gauge, snap.route == ROUTE_EYES1);
}

inline void renderSuiteFrame(const SuiteSnapshot& snap,
                             road_chase::DisplayFrame& out,
                             SuiteRenderScratch& scratch) {
  renderSuiteFrameWithContentHash(snap, out, scratch, nullptr);
}

}  // namespace rlcd_suite
