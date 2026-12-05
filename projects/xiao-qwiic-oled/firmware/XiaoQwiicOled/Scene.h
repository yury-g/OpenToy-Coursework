// SPDX-License-Identifier: MIT
#pragma once
#include "AppMenu.h"
#include "Companion.h"
#include "DoodlePixels.h"
#include "DoodleProtocol.h"
#include "I2cMuxOled.h"
#include "Lsm6ds3trcImu.h"
#include "Metadata.h"
#include "MonoCanvas.h"
#include "Mouth.h"
#include "SeesawGamepad.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Stage canonical Gravity Water and Orange/Nesso Face dependencies in isolated
// namespaces without modifying the historical originals.
#include "deps/fluid/Gravity.h"
#include "deps/fluid/Motion.h"
#include "deps/fluid/Particles.h"
#include "deps/water/GamepadCursor.h"

namespace orange_face_canon {
#include "deps/orange/Orientation.h"
#include "deps/orange/Reactions.h"
}  // namespace orange_face_canon

namespace nesso_face_canon {
#include "deps/nesso/Orientation.h"
#include "deps/nesso/Reactions.h"
}  // namespace nesso_face_canon

namespace xiao_qwiic {

struct XiaoQwiicApp {
  AppMenuController menu;
  feather_face::Companion companion{1};  // Curious = personality 1.
  unsigned activePersona_ = 1;
  feather_face::CompanionPose lastPose_{};

  // Independent autonomous third/fourth/fifth eyes; zero gamepad control leakage.
  feather_face::Companion thirdCompanion{2};   // Dreamy
  feather_face::CompanionPose lastThirdPose_{};
  bool thirdInited_ = false;
  feather_face::Companion fourthCompanion{3};  // Cheeky
  feather_face::CompanionPose lastFourthPose_{};
  bool fourthInited_ = false;
  feather_face::Companion fifthCompanion{0};   // Classic
  feather_face::CompanionPose lastFifthPose_{};
  bool fifthInited_ = false;

  // Independent autonomous 128x32 mouths (same 9s Smile->Frown->Confused loop, +3100ms phase offset).
  MouthAnimator mouth1{0};
  MouthAnimator mouth2{kMouth2PhaseOffsetMs};
  MouthPose lastMouth1Pose_{};
  MouthPose lastMouth2Pose_{};

  // Animatronic Eyes 2 (Doodle).
  feather_face::Controls controls2{2};
  DoodleAnimator eyes2Anim;
  FaceState lastEyes2Face = restingDoodle();

  // Gravity Water (128x64, 100 particles).
  static constexpr int kWaterParticles = 100;
  gravity_water::Particles<kWidth, kHeight, kWaterParticles> waterParticles;
  gravity_water::Gravity waterGravity;
  gravity_water::Motion waterMotion;
  uint32_t waterLastStepMs_ = 0;
  uint32_t waterAccumUs_ = 0;
  uint32_t waterLastImuMs_ = 0;
  uint32_t waterLastPadMs_ = 0;
  uint32_t waterLastShakeSeq_ = 0;
  uint32_t waterPrevButtons_ = 0;
  float waterCursorX_ = 64.0f;
  float waterCursorY_ = 32.0f;
  bool waterImuActive_ = false;
  uint32_t waterSteps_ = 0;

  // Orange Face & Nesso Face (monochrome doodle adaptations).
  orange_face_canon::Reactions orangeReactions;
  orange_face_canon::Orientation orangeOrientation;
  DoodleAnimator orangeAnim;
  nesso_face_canon::Reactions nessoReactions;
  nesso_face_canon::Orientation nessoOrientation;
  DoodleAnimator nessoAnim;

  uint32_t lastDisconnectGen_ = 0;
  AppId lastRenderedApp_ = AppId::Eyes1;

  // Backward-compatible accessors for existing tests/callers.
  bool headerVisible = true;
  AppMode mode = AppMode::Curious;

  explicit XiaoQwiicApp(AppId initialApp = AppId::Eyes1, unsigned initialPersona = 1)
      : menu(initialApp, initialPersona),
        companion(initialPersona),
        activePersona_(initialPersona < 4 ? initialPersona : 1),
        lastRenderedApp_(initialApp),
        headerVisible(true),
        mode(initialApp == AppId::Hello ? AppMode::Hello : AppMode::Curious) {}

  explicit XiaoQwiicApp(AppMode initialMode)
      : XiaoQwiicApp(appIdFromMode(initialMode), 1) {}

  void syncMirrorFields() {
    headerVisible = menu.headerVisible;
    mode = (menu.activeApp == AppId::Hello) ? AppMode::Hello : AppMode::Curious;
  }

  void togglePerformance() {
    menu.headerVisible = !menu.headerVisible;
    if (menu.headerVisible) {
      ++menu.epoch;
    } else if (!menu.playing()) {
      menu.enterPerformance();
    }
    syncMirrorFields();
  }

  void setMode(AppMode nextMode) {
    menu.selectApp(appIdFromMode(nextMode));
    syncMirrorFields();
  }

  void setApp(AppId nextApp) {
    menu.selectApp(nextApp);
    syncMirrorFields();
  }

  AppId activeApp() const { return menu.activeApp; }

  static void drawStatusOverlay(uint8_t* mono,
                                AppId activeApp,
                                const char* rightNote = nullptr) {
    char row1Left[24];
    std::snprintf(row1Left, sizeof(row1Left), "%s V%s", appShortName(activeApp), version);
    drawMonoText3x5Halo(mono, 2, 2, row1Left, 1);

    const int batX = kWidth - 2 - opentoy_tiny_ui::textWidth3x5(batteryText, 1);
    drawMonoText3x5Halo(mono, batX, 2, batteryText, 1);

    drawMonoText3x5Halo(mono, 2, 10, created, 1);

    const char* note = rightNote ? rightNote : "";
    if (note[0] != '\0') {
      const int noteX = kWidth - 2 - opentoy_tiny_ui::textWidth3x5(note, 1);
      drawMonoText3x5Halo(mono, noteX, 10, note, 1);
    }
  }

  static const char* eyeSideOverlayLabel(EyeSide side) {
    switch (side) {
      case EyeSide::Left: return "LEFT";
      case EyeSide::Right: return "RIGHT";
      case EyeSide::Third: return "THIRD";
      case EyeSide::Fourth: return "FOURTH";
      case EyeSide::Fifth: return "FIFTH";
      case EyeSide::Mouth1: return "MOUTH1";
      case EyeSide::Mouth2: return "MOUTH2";
      case EyeSide::WholeFace: return nullptr;
    }
    return nullptr;
  }

  static void renderMouthSlot(uint8_t* mono512,
                              size_t bufBytes,
                              const DiscoveryResult& disc,
                              uint8_t endpointIdx,
                              EyeSide side,
                              AppId activeApp,
                              bool menuOpen,
                              bool headerVisible,
                              const MouthPose& pose,
                              uint32_t nowMs) {
    if (!mono512 || bufBytes < kMouthMonoBytes) return;
    if (activeApp == AppId::Hello && !menuOpen) {
      renderMouthHello(mono512, bufBytes, disc, endpointIdx, side, nowMs);
      if (headerVisible) {
        drawMouthStatusOverlay(mono512, bufBytes, AppId::Hello,
                               side == EyeSide::Mouth2 ? "MOUTH2" : "MOUTH1");
      }
      return;
    }
    renderMouthScene(mono512, bufBytes, pose);
    if (headerVisible) {
      char note[16] = {};
      if (menuOpen) {
        std::snprintf(note, sizeof(note), "%s MENU", side == EyeSide::Mouth2 ? "M2" : "M1");
      } else {
        std::snprintf(note, sizeof(note), "%s %s", side == EyeSide::Mouth2 ? "M2" : "M1",
                      mouthExprOverlayTag(pose.primary));
      }
      drawMouthStatusOverlay(mono512, bufBytes, activeApp, note);
    }
  }

  static void drawStatusOverlay(uint8_t* mono,
                                AppMode activeMode,
                                EyeSide side = EyeSide::WholeFace) {
    const char* note = activeMode == AppMode::Curious ? "CURIOUS" : "SH1106";
    if (const char* sideNote = eyeSideOverlayLabel(side)) {
      note = sideNote;
    }
    drawStatusOverlay(mono, appIdFromMode(activeMode), note);
  }

  static void renderHelloWorld(uint8_t* mono,
                               const DiscoveryResult& disc,
                               uint8_t endpointIdx,
                               EyeSide side,
                               uint32_t nowMs,
                               const SeesawGamepadController* gamepad = nullptr,
                               const Lsm6ds3trcImuController* imu = nullptr) {
    std::fill(mono, mono + kMonoBytes, uint8_t(0));
    // Full 128x64 edge-to-edge frame border + bottom orientation markers.
    drawMonoRect(mono, 0, 0, kWidth, kHeight, true);
    fillMonoRect(mono, kWidth - 5, kHeight - 5, 3, 3, true);
    fillMonoRect(mono, 2, kHeight - 5, 3, 3, true);

    const bool multi = disc.displayCount >= 2 && endpointIdx < disc.displayCount &&
                       endpointIdx < kMaxDisplays && side != EyeSide::WholeFace;
    const char* headline = multi
        ? (side == EyeSide::Left ? "LEFT EYE"
           : side == EyeSide::Right ? "RIGHT EYE"
           : side == EyeSide::Third ? "THIRD EYE"
           : side == EyeSide::Fourth ? "FOURTH EYE"
                                     : "FIFTH EYE")
        : "HELLO OPENTOY";
    const int headY = 18;
    const int headX = (kWidth - opentoy_tiny_ui::textWidth3x5(headline, 2)) / 2;
    drawMonoText3x5(mono, headX, headY, headline, true, 2);

    char busLine[36];
    if (multi) {
      const auto& ep = disc.displays[endpointIdx];
      const char* tag = (endpointIdx >= 3 && (disc.status == DiscoveryStatus::QuadOled ||
                                              disc.status == DiscoveryStatus::PentaOled ||
                                              disc.status == DiscoveryStatus::HexaOled ||
                                              disc.status == DiscoveryStatus::HeptaOled))
          ? "1306"
          : "OLED";
      std::snprintf(busLine, sizeof(busLine), "D%u %02X CH%u %s %02X",
                    unsigned(endpointIdx), ep.muxAddr, unsigned(ep.channel), tag, ep.oledAddr);
    } else if (disc.displayCount >= 1) {
      const auto& ep = disc.displays[0];
      std::snprintf(busLine, sizeof(busLine), "MUX %02X CH%u OLED %02X",
                    ep.muxAddr, unsigned(ep.channel), ep.oledAddr);
    } else {
      std::snprintf(busLine, sizeof(busLine), "BUS: %s",
                    discoveryStatusName(disc.status));
    }
    const int busX = (kWidth - opentoy_tiny_ui::textWidth3x5(busLine, 1)) / 2;
    drawMonoText3x5(mono, busX, 32, busLine, true, 1);

    char hwLine[36];
    const bool padOk = gamepad && gamepad->stats.connected;
    const bool imuOk = imu && imu->isMotionValid(nowMs);
    if (imuOk) {
      float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
      imu->mappedMotion(ax, ay, az, gx, gy, gz, spin);
      std::snprintf(hwLine, sizeof(hwLine), "PAD:%s IMU:% .1f % .1f % .1f",
                    padOk ? "OK" : "NO", ax, ay, az);
    } else {
      std::snprintf(hwLine, sizeof(hwLine), "PAD:%s IMU:%s",
                    padOk ? "OK" : "NO",
                    imu ? imuStatusName(imu->discovery.status) : "NO");
    }
    const int hwX = (kWidth - opentoy_tiny_ui::textWidth3x5(hwLine, 1)) / 2;
    drawMonoText3x5(mono, std::max(2, hwX), 41, hwLine, true, 1, kWidth - 2);

    const char* hint = "HOLD SEL-START 0.8S: MENU";
    const int hintX = (kWidth - opentoy_tiny_ui::textWidth3x5(hint, 1)) / 2;
    drawMonoText3x5(mono, std::max(2, hintX), 49, hint, true, 1, kWidth - 2);

    const int dotX = 8 + int((nowMs / 100) % 112);
    fillMonoRect(mono, dotX, 57, 3, 2, true);
  }

  static void renderHelloWorld(uint8_t* mono,
                               const DiscoveryResult& disc,
                               const TransferStats& stats,
                               uint32_t nowMs) {
    (void)stats;
    renderHelloWorld(mono, disc, 0,
                     disc.displayCount == 2 ? EyeSide::Left : EyeSide::WholeFace,
                     nowMs);
  }

  // Project one canonical Companion eye (0=left, 1=right) centered and scaled into
  // 128x64 with preserved aspect ratio, motion-envelope fit, and fixed geometry.
  static void drawSingleEye(const feather_face::CompanionPose& pose,
                            unsigned eye,
                            uint32_t nowMs,
                            uint8_t* mono) {
    if (!mono) return;
    std::fill(mono, mono + kMonoBytes, uint8_t(0));
    if (eye > 1) return;

    const auto& face = pose.eye[eye];
    const int mood = pose.mood[eye];
    const auto shake = nesso_eyes::jitter(nowMs, mood, eye);
    const auto& pers = feather_face::personality(pose.personality);
    const int shift = eyeWhiteY(face) - 16;
    const int offsetY = pers.eyeOffset[eye];

    const float envelopeH = 36.0f + 2.0f * float(std::abs(shift)) + 2.0f * float(std::abs(offsetY));
    const float scale = std::max(1.0f, float(kHeight) / envelopeH);
    const float invScale = 1.0f / scale;

    const float centerX = 14.0f - float(shake.x);
    const float centerY = 16.0f - float(shift + shake.y + offsetY);

    for (int py = 0; py < kHeight; ++py) {
      const int ly = int(std::floor(centerY + (float(py) + 0.5f - float(kHeight) * 0.5f) * invScale));
      if (ly < 0 || ly >= 32) continue;
      for (int px = 0; px < kWidth; ++px) {
        const int lx = int(std::floor(centerX + (float(px) + 0.5f - float(kWidth) * 0.5f) * invScale));
        if (lx < 0 || lx >= 28) continue;
        if (feather_face::companionPixel(face, mood, pose.originalShape, eye, lx, ly, pose.personality)) {
          setMonoPixel(mono, px, py, true);
        }
      }
    }
  }

  feather_face::CompanionPose advancePose(const SeesawGamepadController& gamepad, uint32_t nowMs) {
    const bool valid = gamepad.isInputValid(nowMs);
    const int gx = valid ? gamepad.input.x : 512;
    const int gy = valid ? gamepad.input.y : 512;
    const uint32_t rawBtn = valid ? gamepad.input.buttons : 0;
    const uint32_t filteredBtn =
        menu.update(gx, gy, rawBtn, valid, gamepad.input.disconnectGen, nowMs);
    syncMirrorFields();
    const bool playValid = valid && menu.acceptsPlayInput();
    return advanceEyes1WithButtons(playValid ? gx : 512, playValid ? gy : 512,
                                  filteredBtn, playValid, gamepad.input.disconnectGen, nowMs);
  }

  void renderDisplays(uint8_t monoOut[kMaxDisplays][kMonoBytes],
                      Sh1106MuxController& ctrl,
                      const SeesawGamepadController& gamepad,
                      Lsm6ds3trcImuController* imu,
                      uint32_t nowMs) {
    const bool valid = gamepad.isInputValid(nowMs);
    const int gx = valid ? gamepad.input.x : 512;
    const int gy = valid ? gamepad.input.y : 512;
    const uint32_t rawBtn = valid ? gamepad.input.buttons : 0;

    const uint32_t filteredBtn =
        menu.update(gx, gy, rawBtn, valid, gamepad.input.disconnectGen, nowMs);

    if (menu.swapRequested) {
      menu.swapRequested = false;
      ctrl.toggleSwap();
    }
    if (menu.imuAxisCycleRequested) {
      menu.imuAxisCycleRequested = false;
      if (imu) imu->cycleAxisRotation();
    }
    syncPersonality();
    syncMirrorFields();

    const bool appChanged = (menu.activeApp != lastRenderedApp_);
    if (appChanged) {
      onAppActivated(menu.activeApp, nowMs);
      lastRenderedApp_ = menu.activeApp;
    }

    const auto& disc = ctrl.discovery;
    const bool playPadValid = valid && menu.acceptsPlayInput();
    const int playX = playPadValid ? gx : 512;
    const int playY = playPadValid ? gy : 512;
    const uint32_t playBtn = menu.playing() ? filteredBtn : 0;

    // Step mouth timeline once per frame regardless of active app, menu, or gamepad.
    lastMouth1Pose_ = mouth1.update(nowMs);
    lastMouth2Pose_ = mouth2.update(nowMs);
    auto poseForMouth = [&](EyeSide side) -> const MouthPose& {
      return side == EyeSide::Mouth2 ? lastMouth2Pose_ : lastMouth1Pose_;
    };

    if (!menu.playing()) {
      MenuRenderContext ctx{&ctrl, &gamepad, imu, nowMs};
      std::fill(monoOut[0], monoOut[0] + kMonoBytes, uint8_t(0));
      drawStatusOverlay(monoOut[0], menu.activeApp, "MENU");
      renderMonoMenuOverlay(monoOut[0], menu, ctx);
      for (uint8_t i = 1; i < disc.displayCount && i < kMaxDisplays; ++i) {
        const EyeSide side = ctrl.sideForDisplay(i);
        if (isMouthRole(side)) {
          renderMouthSlot(monoOut[i], kMouthMonoBytes, disc, i, side, menu.activeApp, true,
                          menu.headerVisible, poseForMouth(side), nowMs);
        } else {
          std::memcpy(monoOut[i], monoOut[0], kMonoBytes);
        }
      }
      return;
    }

    // Play state: step active app simulation ONCE per frame.
    if (menu.activeApp == AppId::Hello) {
      if (disc.displayCount >= 2) {
        for (uint8_t i = 0; i < disc.displayCount && i < kMaxDisplays; ++i) {
          const EyeSide side = ctrl.sideForDisplay(i);
          if (isMouthRole(side)) {
            renderMouthSlot(monoOut[i], kMouthMonoBytes, disc, i, side, AppId::Hello, false,
                            menu.headerVisible, poseForMouth(side), nowMs);
          } else {
            renderHelloWorld(monoOut[i], disc, i, side, nowMs, &gamepad, imu);
            if (menu.headerVisible) {
              drawStatusOverlay(monoOut[i], AppId::Hello, eyeSideOverlayLabel(side));
            }
          }
        }
      } else {
        renderHelloWorld(monoOut[0], disc, 0, EyeSide::WholeFace, nowMs, &gamepad, imu);
        if (menu.headerVisible) {
          drawStatusOverlay(monoOut[0], AppId::Hello, "SH1106");
        }
      }
      return;
    }

    if (menu.activeApp == AppId::Eyes1) {
      const auto pose = advanceEyes1WithButtons(
          playX, playY, playBtn, playPadValid, gamepad.input.disconnectGen, nowMs);
      if (disc.displayCount >= 2) {
        const auto thirdPose = (disc.displayCount >= 3) ? advanceThirdEye(nowMs) : lastThirdPose_;
        const auto fourthPose = (disc.displayCount >= 4) ? advanceFourthEye(nowMs) : lastFourthPose_;
        const auto fifthPose = (disc.displayCount >= 5) ? advanceFifthEye(nowMs) : lastFifthPose_;
        for (uint8_t i = 0; i < disc.displayCount && i < kMaxDisplays; ++i) {
          const EyeSide side = ctrl.sideForDisplay(i);
          if (isMouthRole(side)) {
            renderMouthSlot(monoOut[i], kMouthMonoBytes, disc, i, side, AppId::Eyes1, false,
                            menu.headerVisible, poseForMouth(side), nowMs);
          } else if (side == EyeSide::Third || side == EyeSide::Fourth || side == EyeSide::Fifth) {
            const auto& extraPose = (side == EyeSide::Third) ? thirdPose
                : (side == EyeSide::Fourth) ? fourthPose
                                            : fifthPose;
            const char* extraNote = (side == EyeSide::Third) ? "DREAMY"
                : (side == EyeSide::Fourth) ? "CHEEKY"
                                            : "CLASSIC";
            drawSingleEye(extraPose, 0, nowMs, monoOut[i]);
            if (menu.headerVisible) {
              drawStatusOverlay(monoOut[i], AppId::Eyes1, extraNote);
            }
          } else {
            const unsigned eyeIdx = (side == EyeSide::Right) ? 1u : 0u;
            drawSingleEye(pose, eyeIdx, nowMs, monoOut[i]);
            if (menu.headerVisible) {
              drawStatusOverlay(monoOut[i], AppId::Eyes1,
                                side == EyeSide::Left ? "LEFT" : "RIGHT");
            }
          }
        }
      } else {
        feather_face::drawCompanion(pose, nowMs, monoOut[0]);
        if (menu.headerVisible) {
          drawStatusOverlay(monoOut[0], AppId::Eyes1,
                            feather_face::personality(activePersona_).name);
        }
      }
      return;
    }

    // Complete 128x64 scenes (Eyes2, Water, Orange, Nesso): step & render once, mirror across eye OLEDs.
    // Native 128x32 mouth displays continue their autonomous loop independently without cropping.
    const char* note = "";
    if (menu.activeApp == AppId::Eyes2) {
      stepAndDrawEyes2(playX, playY, playBtn, playPadValid, nowMs, monoOut[0]);
      note = "DOODLE";
    } else if (menu.activeApp == AppId::Water) {
      stepAndDrawWater(playX, playY, playBtn, playPadValid, imu, nowMs, monoOut[0]);
      note = waterImuActive_ ? "TILT/PAD" : "NO IMU";
    } else if (menu.activeApp == AppId::Orange) {
      stepAndDrawOrange(playBtn, playPadValid, imu, nowMs, monoOut[0]);
      note = "MONO";
    } else if (menu.activeApp == AppId::Nesso) {
      stepAndDrawNesso(playBtn, playPadValid, imu, nowMs, monoOut[0]);
      note = "MONO";
    }

    const uint8_t drawCount = std::max<uint8_t>(1u, std::min<uint8_t>(disc.displayCount, kMaxDisplays));
    for (uint8_t i = 1; i < drawCount; ++i) {
      const EyeSide side = ctrl.sideForDisplay(i);
      if (isMouthRole(side)) {
        renderMouthSlot(monoOut[i], kMouthMonoBytes, disc, i, side, menu.activeApp, false,
                        menu.headerVisible, poseForMouth(side), nowMs);
      } else {
        std::memcpy(monoOut[i], monoOut[0], kMonoBytes);
      }
    }
    for (uint8_t i = 0; i < drawCount; ++i) {
      if (menu.headerVisible && !isMouthRole(ctrl.sideForDisplay(i))) {
        drawStatusOverlay(monoOut[i], menu.activeApp, note);
      }
    }
  }

  // Backward-compatible 4-argument overload (without IMU / non-mutating ctrl).
  void renderDisplays(uint8_t monoOut[kMaxDisplays][kMonoBytes],
                      const Sh1106MuxController& ctrl,
                      const SeesawGamepadController& gamepad,
                      uint32_t nowMs) {
    Sh1106MuxController tmpCtrl = ctrl;
    renderDisplays(monoOut, tmpCtrl, gamepad, nullptr, nowMs);
  }

  void render(uint8_t* mono,
              const DiscoveryResult& disc,
              const TransferStats& stats,
              const SeesawGamepadController& gamepad,
              uint32_t nowMs) {
    if (!mono) return;
    Sh1106MuxController tmpCtrl;
    tmpCtrl.discovery = disc;
    tmpCtrl.displayStats[0] = stats;
    tmpCtrl.stats = stats;
    uint8_t tmpOut[kMaxDisplays][kMonoBytes] = {};
    renderDisplays(tmpOut, tmpCtrl, gamepad, nullptr, nowMs);
    std::memcpy(mono, tmpOut[0], kMonoBytes);
  }

  void render(uint8_t* mono,
              const DiscoveryResult& disc,
              const TransferStats& stats,
              uint32_t nowMs) {
    const SeesawGamepadController disconnected;
    render(mono, disc, stats, disconnected, nowMs);
  }

 private:
  void syncPersonality() {
    if (menu.persona != activePersona_) {
      activePersona_ = menu.persona;
      companion = feather_face::Companion(activePersona_);
    }
  }

  void onAppActivated(AppId app, uint32_t nowMs) {
    if (app == AppId::Eyes2) {
      controls2 = feather_face::Controls(2);
      eyes2Anim.reset(restingDoodle(), nowMs);
    } else if (app == AppId::Water) {
      waterLastStepMs_ = nowMs;
      waterAccumUs_ = 0;
      waterLastPadMs_ = nowMs;
      waterPrevButtons_ = 0;
    } else if (app == AppId::Orange) {
      orangeReactions = orange_face_canon::Reactions{};
      orangeOrientation = orange_face_canon::Orientation{};
      orangeAnim.reset(restingDoodle(), nowMs);
    } else if (app == AppId::Nesso) {
      nessoReactions = nesso_face_canon::Reactions{};
      nessoOrientation = nesso_face_canon::Orientation{};
      nessoAnim.reset(restingDoodle(), nowMs);
    }
  }

  feather_face::CompanionPose advanceEyes1WithButtons(int gx,
                                                      int gy,
                                                      uint32_t btn,
                                                      bool valid,
                                                      uint32_t disconnectGen,
                                                      uint32_t nowMs) {
    if (disconnectGen != lastDisconnectGen_) {
      lastDisconnectGen_ = disconnectGen;
      companion.update(512, 512, 0, false, nowMs);
    }
    lastPose_ = companion.update(gx, gy, btn, valid, nowMs);
    if (int32_t(menu.blinkPulseUntilMs - nowMs) > 0) {
      lastPose_.eye[0].left = lastPose_.eye[0].right = 100;
      lastPose_.eye[1].left = lastPose_.eye[1].right = 100;
    }
    return lastPose_;
  }

  static feather_face::CompanionPose advanceAutonomousCompanion(
      feather_face::Companion& comp,
      bool& inited,
      uint32_t leadSteps,
      bool passValid,
      uint32_t nowMs) {
    if (!inited) {
      inited = true;
      // Deterministic rollover-safe phase lead so autonomous eyes never lock in sync
      // with the main pair or with each other.
      constexpr uint32_t kStepMs = 50u;
      const uint32_t startMs = uint32_t(nowMs - leadSteps * kStepMs);
      for (uint32_t s = 0; s < leadSteps; ++s) {
        comp.update(512, 512, 0, passValid, uint32_t(startMs + s * kStepMs));
      }
    }
    return comp.update(512, 512, 0, passValid, nowMs);
  }

  feather_face::CompanionPose advanceThirdEye(uint32_t nowMs) {
    lastThirdPose_ = advanceAutonomousCompanion(thirdCompanion, thirdInited_, 31u, false, nowMs);
    return lastThirdPose_;
  }

  feather_face::CompanionPose advanceFourthEye(uint32_t nowMs) {
    lastFourthPose_ = advanceAutonomousCompanion(fourthCompanion, fourthInited_, 47u, false, nowMs);
    return lastFourthPose_;
  }

  feather_face::CompanionPose advanceFifthEye(uint32_t nowMs) {
    // Classic (personality 0) resets idle when valid=false; pass neutral valid=true.
    lastFifthPose_ = advanceAutonomousCompanion(fifthCompanion, fifthInited_, 63u, true, nowMs);
    return lastFifthPose_;
  }

  void stepAndDrawEyes2(int gx,
                        int gy,
                        uint32_t btn,
                        bool valid,
                        uint32_t nowMs,
                        uint8_t* mono) {
    lastEyes2Face = controls2.update(gx, gy, btn, valid);
    if (int32_t(menu.blinkPulseUntilMs - nowMs) > 0) {
      lastEyes2Face.left = lastEyes2Face.right = 100;
    }
    eyes2Anim.tick(lastEyes2Face, nowMs, true);
    drawDoodle(eyes2Anim.current, lastEyes2Face.expression, mono,
               eyes2Anim.wiggle(0, nowMs), eyes2Anim.wiggle(1, nowMs),
               eyes2Anim.wiggle(2, nowMs));
  }

  void stepAndDrawWater(int gx,
                        int gy,
                        uint32_t btn,
                        bool padValid,
                        const Lsm6ds3trcImuController* imu,
                        uint32_t nowMs,
                        uint8_t* mono) {
    const uint32_t elapsedMs = std::min<uint32_t>(50u, uint32_t(nowMs - waterLastStepMs_));
    waterLastStepMs_ = nowMs;
    waterAccumUs_ = std::min<uint32_t>(49998u, waterAccumUs_ + elapsedMs * 1000u);

    const bool imuOk = imu && imu->isMotionValid(nowMs);
    waterImuActive_ = imuOk;
    int gravX = 0;
    int gravY = 0;
    bool moving = false;

    if (imuOk) {
      float downX = 0.0f, downY = 0.0f;
      imu->screenDown(downX, downY);
      float ax = 0.0f, ay = 0.0f, az = 0.0f, rGx = 0.0f, rGy = 0.0f, rGz = 0.0f, spin = 0.0f;
      imu->mappedMotion(ax, ay, az, rGx, rGy, rGz, spin);

      if (imu->sample.lastSampleMs != waterLastImuMs_) {
        const uint32_t imuDtMs = waterLastImuMs_ ? uint32_t(imu->sample.lastSampleMs - waterLastImuMs_) : 20u;
        const float dt = std::max(0.001f, std::min(0.05f, float(imuDtMs) * 0.001f));
        waterLastImuMs_ = imu->sample.lastSampleMs;
        waterGravity.sample(downX, downY, dt);
        waterMotion.sample(downX, downY, az, spin, dt);
      }
      if (waterMotion.sequence != waterLastShakeSeq_) {
        waterLastShakeSeq_ = waterMotion.sequence;
        waterParticles.burst(waterMotion.kickX, waterMotion.kickY, waterMotion.power);
      }
      const auto d = waterGravity.down();
      const float str = waterGravity.strength();
      gravX = int(d.x * str * 256.0f);
      gravY = int(d.y * str * 256.0f);
      moving = waterMotion.moving;
    }

    const float padDt = std::max(0.0f, std::min(0.05f, float(uint32_t(nowMs - waterLastPadMs_)) * 0.001f));
    waterLastPadMs_ = nowMs;
    bool cursorTouch = false;
    bool heating = false;

    if (padValid) {
      const uint32_t pressed = btn & ~waterPrevButtons_;
      waterPrevButtons_ = btn;
      if (pressed & feather_face::Y) {
        waterCursorX_ = 64.0f;
        waterCursorY_ = 32.0f;
      }
      const float dx = feather_water::GamepadCursor::axis(1023 - gx);
      const float dy = feather_water::GamepadCursor::axis(gy);
      waterCursorX_ = std::max(4.0f, std::min(float(kWidth - 5), waterCursorX_ + dx * 96.0f * padDt));
      waterCursorY_ = std::max(4.0f, std::min(float(kHeight - 5), waterCursorY_ + dy * 64.0f * padDt));

      cursorTouch = (btn & feather_face::A) != 0;
      heating = (btn & feather_face::B) != 0;
      if (pressed & feather_face::X) {
        waterParticles.burst(0, -600, 200);
      }
      if (cursorTouch) {
        waterParticles.repel(int(waterCursorX_ + 0.5f), int(waterCursorY_ + 0.5f));
      }
    } else {
      waterPrevButtons_ = 0;
    }

    while (waterAccumUs_ >= 16666u) {
      waterParticles.step(gravX, gravY, heating, moving || cursorTouch);
      waterAccumUs_ -= 16666u;
      ++waterSteps_;
    }

    std::fill(mono, mono + kMonoBytes, uint8_t(0));
    for (int i = 0; i < waterParticles.count(); ++i) {
      const auto& p = waterParticles.particle(i);
      const int px = (p.x + 128) / 256;
      const int py = (p.y + 128) / 256;
      // Draw 3x3 cross bead (or 3x3 solid square for high-energy heated/shaken droplets).
      setMonoPixel(mono, px, py, true);
      setMonoPixel(mono, px - 1, py, true);
      setMonoPixel(mono, px + 1, py, true);
      setMonoPixel(mono, px, py - 1, true);
      setMonoPixel(mono, px, py + 1, true);
      if (p.energy > 120) {
        setMonoPixel(mono, px - 1, py - 1, true);
        setMonoPixel(mono, px + 1, py - 1, true);
        setMonoPixel(mono, px - 1, py + 1, true);
        setMonoPixel(mono, px + 1, py + 1, true);
      }
    }

    if (padValid) {
      const int cx = int(waterCursorX_ + 0.5f);
      const int cy = int(waterCursorY_ + 0.5f);
      for (int d = -3; d <= 3; ++d) {
        if (d == 0 && !cursorTouch) continue;
        setMonoPixel(mono, cx + d, cy, true);
        setMonoPixel(mono, cx, cy + d, true);
      }
      if (cursorTouch) {
        drawMonoRect(mono, cx - 3, cy - 3, 7, 7, true);
      }
    }
  }

  static uint16_t gamepadTicklePads(uint32_t btn, bool valid) {
    if (!valid) return 0;
    uint16_t pads = 0;
    if (btn & feather_face::X) pads |= 0x001u;  // Left zone
    if (btn & feather_face::A) pads |= 0x010u;  // Middle zone
    if (btn & feather_face::Y) pads |= 0x100u;  // Right zone
    if (btn & feather_face::B) pads |= 0x111u;  // All-over tickle
    return pads;
  }

  static void shiftMonoBuffer(const uint8_t* src, int dx, int dy, uint8_t* dst) {
    if (dx == 0 && dy == 0) {
      std::memcpy(dst, src, kMonoBytes);
      return;
    }
    std::fill(dst, dst + kMonoBytes, uint8_t(0));
    for (int y = 0; y < kHeight; ++y) {
      const int ny = y + dy;
      if (ny < 0 || ny >= kHeight) continue;
      for (int x = 0; x < kWidth; ++x) {
        const int nx = x + dx;
        if (nx < 0 || nx >= kWidth) continue;
        if (src[(y / 8) * kWidth + x] & uint8_t(1u << (y & 7))) {
          setMonoPixel(dst, nx, ny, true);
        }
      }
    }
  }

  void stepAndDrawOrange(uint32_t btn,
                         bool padValid,
                         const Lsm6ds3trcImuController* imu,
                         uint32_t nowMs,
                         uint8_t* mono) {
    const uint16_t pads = gamepadTicklePads(btn, padValid);
    orange_face_canon::MotionSample ms{};
    const orange_face_canon::MotionSample* msPtr = nullptr;
    if (imu && imu->isMotionValid(nowMs)) {
      float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
      imu->mappedMotion(ax, ay, az, gx, gy, gz, spin);
      ms = {ay, -ax, az, spin, gy, -gx, gz};
      msPtr = &ms;
      orangeOrientation.sample(nowMs, ms.x, ms.y, ms.z, ms.spin);
    }
    orangeReactions.sample(nowMs, pads, msPtr);

    FaceState pose = restingDoodle();
    pose.mouthBend = 22;
    int shiftX = std::max(-11, std::min(11, orangeReactions.gazeX()));
    int shiftY = std::max(-9, std::min(9, orangeReactions.gazeY()));
    const float wobble = std::sin(float(nowMs % 600) * 0.010472f);

    using orange_face_canon::Mood;
    using orange_face_canon::Tickle;
    const Mood mood = orangeReactions.mood(nowMs);
    switch (mood) {
      case Mood::Idle:
        pose.browBend = std::abs(shiftX) * 2;
        if (nowMs % 3600 < 210) pose.left = pose.right = 100;
        break;
      case Mood::Smile:
      case Mood::Giggle: {
        const bool extra = (mood == Mood::Giggle);
        const float laugh = std::sin(float(nowMs % 410) * 0.015325f);
        pose.expression = HAPPY;
        pose.jaw = unsigned(60 + laugh * 27);
        shiftY = std::max(-9, std::min(9, shiftY + int(laugh * (extra ? 7 : 4))));
        switch (orangeReactions.tickle()) {
          case Tickle::Left:
            pose.left = 95;
            pose.browBend = 32;
            pose.mouthSkew = -44 + int(laugh * 12);
            shiftX = std::max(-11, shiftX - 5);
            break;
          case Tickle::Middle:
            pose.left = pose.right = unsigned(48 + laugh * 36);
            pose.eyeBend = -22;
            pose.browBend = -31;
            pose.jaw = unsigned(70 + laugh * 28);
            break;
          case Tickle::Right:
            pose.right = 95;
            pose.browBend = 32;
            pose.mouthSkew = 44 + int(laugh * 12);
            shiftX = std::min(11, shiftX + 5);
            break;
          case Tickle::AllOver:
            pose.left = unsigned(50 + laugh * 48);
            pose.right = unsigned(50 - laugh * 48);
            pose.mouthSkew = int(laugh * 62);
            shiftX = std::max(-11, std::min(11, shiftX + int(laugh * 7)));
            break;
        }
        break;
      }
      case Mood::Startled:
        pose.expression = SURPRISED;
        pose.browBend = -20;
        pose.jaw = 90;
        break;
      case Mood::Dizzy:
        pose.expression = NERVOUS;
        pose.mouthSkew = int(wobble * 55);
        pose.left = 42;
        shiftX = int(wobble * 10);
        shiftY = int(wobble * 5);
        break;
    }

    if (int32_t(menu.blinkPulseUntilMs - nowMs) > 0) {
      pose.left = pose.right = 100;
    }
    orangeAnim.tick(pose, nowMs, true);
    uint8_t rawDoodle[kMonoBytes];
    drawDoodle(orangeAnim.current, pose.expression, rawDoodle,
               orangeAnim.wiggle(0, nowMs), orangeAnim.wiggle(1, nowMs),
               orangeAnim.wiggle(2, nowMs));
    shiftMonoBuffer(rawDoodle, shiftX, shiftY, mono);
  }

  void stepAndDrawNesso(uint32_t btn,
                        bool padValid,
                        const Lsm6ds3trcImuController* imu,
                        uint32_t nowMs,
                        uint8_t* mono) {
    const uint16_t pads = gamepadTicklePads(btn, padValid);
    nesso_face_canon::MotionSample ms{};
    const nesso_face_canon::MotionSample* msPtr = nullptr;
    if (imu && imu->isMotionValid(nowMs)) {
      float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
      imu->mappedMotion(ax, ay, az, gx, gy, gz, spin);
      ms = {ay, -ax, az, spin, gy, -gx, gz};
      msPtr = &ms;
      nessoOrientation.sample(nowMs, ms.x, ms.y, ms.z, ms.spin);
    }
    nessoReactions.sample(nowMs, pads, msPtr);

    FaceState pose = restingDoodle();
    pose.mouthBend = 20;
    using nesso_face_canon::Mood;
    using nesso_face_canon::Tickle;
    const Mood mood = nessoReactions.mood(nowMs);
    switch (mood) {
      case Mood::Idle:
        if (nowMs % 3600 < 170) pose.left = pose.right = 100;
        break;
      case Mood::Smile:
      case Mood::Giggle:
        pose.expression = HAPPY;
        pose.jaw = (mood == Mood::Giggle) ? 88 : 60;
        if (nessoReactions.tickle() == Tickle::Left) pose.left = 94;
        else if (nessoReactions.tickle() == Tickle::Right) pose.right = 94;
        else pose.left = pose.right = 45;
        break;
      case Mood::Startled:
        pose.expression = SURPRISED;
        pose.jaw = 90;
        break;
      case Mood::Dizzy:
        pose.expression = NERVOUS;
        pose.mouthSkew = int(55.0f * std::sin(float(nowMs % 600) * 0.010472f));
        pose.left = 40;
        break;
    }

    if (int32_t(menu.blinkPulseUntilMs - nowMs) > 0) {
      pose.left = pose.right = 100;
    }
    nessoAnim.tick(pose, nowMs, true);
    drawDoodle(nessoAnim.current, pose.expression, mono,
               nessoAnim.wiggle(0, nowMs), nessoAnim.wiggle(1, nowMs),
               nessoAnim.wiggle(2, nowMs));
  }
};

}  // namespace xiao_qwiic
