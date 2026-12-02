// SPDX-License-Identifier: MIT
#pragma once
#include "AppMenu.h"
#include "BoardAxes.h"
#include "ButtonInput.h"
#include "Companion.h"
#include "Metadata.h"
#include "Qmi8658Adapter.h"
#include "Renderers.h"
#include "TinyFont3x5.h"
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
#include "deps/water/NessoPixels.h"

namespace orange_face_canon {
#include "deps/orange/Orientation.h"
#include "deps/orange/Reactions.h"
}  // namespace orange_face_canon

namespace nesso_face_canon {
#include "deps/nesso/Orientation.h"
#include "deps/nesso/Reactions.h"
}  // namespace nesso_face_canon

namespace ws147b {

struct DiagnosticsSnapshot {
  uint32_t frames = 0;
  uint32_t heapFree = 0;
  uint32_t psramFree = 0;
  bool lcdConfigured = false;
  uint32_t spiClockHz = kSpiClockHz;
  uint32_t buttonShort = 0;
  uint32_t buttonLong = 0;
  uint32_t buttonDiagInj = 0;
  bool buttonHeld = false;
  bool buttonBootIgnored = false;
};

class Scene {
 public:
  AppMenuController menu;
  feather_face::Companion companion{1};
  unsigned activePersona_ = 1;
  feather_face::CompanionPose lastPose_{};

  // Eyes 2 (Doodle).
  DoodleAnimator eyes2Anim;
  FaceState lastEyes2Face = restingDoodle();

  // Gravity Water (320x172 native full-screen, 400 beads).
  static constexpr int kWaterParticles = 400;
  gravity_water::Particles<kWidth, kHeight, kWaterParticles> waterParticles;
  gravity_water::Gravity waterGravity;
  gravity_water::Motion waterMotion;
  uint32_t waterLastStepMs_ = 0;
  uint32_t waterAccumMs_ = 0;
  uint32_t waterLastImuMs_ = 0;
  uint32_t waterLastShakeSeq_ = 0;
  bool waterImuActive_ = false;
  uint32_t waterSteps_ = 0;

  // Orange Face & Nesso Face (distinct canonical reaction namespaces).
  orange_face_canon::Reactions orangeReactions;
  orange_face_canon::Orientation orangeOrientation;
  DoodleAnimator orangeAnim;
  nesso_face_canon::Reactions nessoReactions;
  nesso_face_canon::Orientation nessoOrientation;
  DoodleAnimator nessoAnim;

  uint32_t pokeUntilMs_ = 0;
  unsigned pokeMask_ = 0;
  uint16_t pendingTicklePads_ = 0;
  uint32_t tickleUntilMs_ = 0;
  AppId lastRenderedApp_ = AppId::Eyes1;

  explicit Scene(AppId initialApp = AppId::Eyes1, unsigned initialPersona = 1)
      : menu(initialApp, initialPersona),
        companion(initialPersona),
        activePersona_(initialPersona < 4 ? initialPersona : 1),
        lastRenderedApp_(initialApp) {}

  void triggerPoke(unsigned mask, uint32_t nowMs) {
    pokeMask_ = mask & 3u;
    pokeUntilMs_ = nowMs + 180u;
  }

  void triggerTickle(uint16_t pads, uint32_t nowMs) {
    pendingTicklePads_ = pads;
    tickleUntilMs_ = nowMs + 500u;
  }

  void stepAndRender(uint16_t* fb,
                     const Qmi8658Adapter& imu,
                     const DiagnosticsSnapshot& diag,
                     uint32_t nowMs) {
    if (!fb) return;

    if (menu.pokeRequestMask != 0) {
      triggerPoke(menu.pokeRequestMask, nowMs);
      menu.pokeRequestMask = 0;
    }
    syncPersonality();

    if (menu.activeApp != lastRenderedApp_) {
      onAppActivated(menu.activeApp, nowMs);
      lastRenderedApp_ = menu.activeApp;
    }

    if (!menu.playing()) {
      renderMenuScreen(fb, imu, diag, nowMs);
      if (menu.headerVisible) {
        drawStatusOverlay(fb, menu.activeApp, "MENU");
      }
      return;
    }

    const char* note = "";
    switch (menu.activeApp) {
      case AppId::Eyes1: {
        const unsigned poke = (int32_t(pokeUntilMs_ - nowMs) > 0) ? pokeMask_ : 0u;
        lastPose_ = companion.update(512, 512, 0, true, nowMs, poke);
        drawEyes1Native320x172(fb, lastPose_, nowMs);
        note = feather_face::personality(activePersona_).name;
        break;
      }
      case AppId::Eyes2: {
        stepAndDrawEyes2(nowMs, fb);
        note = "DOODLE";
        break;
      }
      case AppId::Water: {
        stepAndDrawWater(imu, nowMs, fb);
        note = waterImuActive_ ? "TILT" : (imu.state.present ? "IMU --" : "NO IMU");
        break;
      }
      case AppId::Orange: {
        stepAndDrawOrange(imu, nowMs, fb);
        note = imu.isMotionValid(nowMs) ? "IMU" : "NO IMU";
        break;
      }
      case AppId::Nesso: {
        stepAndDrawNesso(imu, nowMs, fb);
        note = imu.isMotionValid(nowMs) ? "IMU" : "NO IMU";
        break;
      }
      case AppId::Hello: {
        renderHelloDiag(fb, imu, diag, nowMs);
        note = "ST7789";
        break;
      }
    }

    if (menu.headerVisible) {
      drawStatusOverlay(fb, menu.activeApp, note);
    }
  }

  static void drawStatusOverlay(uint16_t* fb, AppId app, const char* rightNote) {
    char row1Left[24];
    std::snprintf(row1Left, sizeof(row1Left), "%s V%s", appShortName(app), version);
    opentoy_tiny_ui::drawText3x5Shadow(fb, kWidth, kHeight, 6, 4, row1Left,
                                       colors::kCyan, colors::kBlack, 2, kWidth);

    const int batX = kWidth - 6 - opentoy_tiny_ui::textWidth3x5(batteryText, 2);
    opentoy_tiny_ui::drawText3x5Shadow(fb, kWidth, kHeight, batX, 4, batteryText,
                                       colors::kInk, colors::kBlack, 2, kWidth);

    opentoy_tiny_ui::drawText3x5Shadow(fb, kWidth, kHeight, 6, 17, created,
                                       colors::kInk, colors::kBlack, 2, kWidth);

    if (rightNote && rightNote[0] != '\0') {
      const uint16_t noteColor =
          (std::strcmp(rightNote, "NO IMU") == 0 || std::strcmp(rightNote, "IMU --") == 0)
              ? colors::kWarn
              : colors::kInk;
      const int noteX = kWidth - 6 - opentoy_tiny_ui::textWidth3x5(rightNote, 2);
      opentoy_tiny_ui::drawText3x5Shadow(fb, kWidth, kHeight, noteX, 17, rightNote,
                                         noteColor, colors::kBlack, 2, kWidth);
    }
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
      eyes2Anim.reset(restingDoodle(), nowMs);
    } else if (app == AppId::Water) {
      waterLastStepMs_ = nowMs;
      waterAccumMs_ = 0;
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

  void stepAndDrawEyes2(uint32_t nowMs, uint16_t* fb) {
    FaceState pose = restingDoodle();
    // Autonomous gentle idle motion on single-button board (no gamepad required).
    const uint32_t phase = nowMs % 7200u;
    if (phase >= 1400u && phase < 3200u) {
      pose.expression = HAPPY;
      pose.mouthBend = 28;
      pose.browBend = 14;
    } else if (phase >= 4400u && phase < 5600u) {
      pose.expression = SURPRISED;
      pose.jaw = 38;
    }
    if ((nowMs % 3100u) < 170u) {
      pose.left = pose.right = 100;
    }
    lastEyes2Face = pose;
    eyes2Anim.tick(pose, nowMs, true);
    drawDoodleNative320x172(fb, eyes2Anim.current, pose.expression,
                            eyes2Anim.wiggle(0, nowMs), eyes2Anim.wiggle(1, nowMs),
                            eyes2Anim.wiggle(2, nowMs), 0.0f, 0.0f,
                            colors::kBlack, colors::kDoodleInk);
  }

  void stepAndDrawWater(const Qmi8658Adapter& imu, uint32_t nowMs, uint16_t* fb) {
    const uint32_t elapsedMs = std::min<uint32_t>(50u, uint32_t(nowMs - waterLastStepMs_));
    waterLastStepMs_ = nowMs;
    waterAccumMs_ = std::min<uint32_t>(50u, waterAccumMs_ + elapsedMs);

    const bool imuOk = imu.isMotionValid(nowMs);
    waterImuActive_ = imuOk;
    int gravX = 0;
    int gravY = 0;
    bool moving = false;

    if (imuOk) {
      float downX = 0.0f, downY = 0.0f;
      imu.screenDown(downX, downY);
      float ax = 0.0f, ay = 0.0f, az = 0.0f, gx = 0.0f, gy = 0.0f, gz = 0.0f, spin = 0.0f;
      imu.mappedMotion(ax, ay, az, gx, gy, gz, spin);

      if (imu.state.lastSampleMs != waterLastImuMs_) {
        const uint32_t imuDtMs =
            waterLastImuMs_ ? uint32_t(imu.state.lastSampleMs - waterLastImuMs_) : 20u;
        const float dt = std::max(0.001f, std::min(0.05f, float(imuDtMs) * 0.001f));
        waterLastImuMs_ = imu.state.lastSampleMs;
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

    // Step at ~60 Hz (16 ms ticks).
    while (waterAccumMs_ >= 16u) {
      waterParticles.step(gravX, gravY, false, moving);
      waterAccumMs_ -= 16u;
      ++waterSteps_;
    }

    nesso_water::drawParticles(fb, kWidth, kHeight, 0, waterParticles);
    // NessoPixels emits byte-swapped RGB565; convert to native RGB565 for Adafruit_ST7789.
    for (size_t i = 0; i < kPixelCount; ++i) {
      const uint16_t c = fb[i];
      fb[i] = uint16_t((c >> 8) | (c << 8));
    }
  }

  void stepAndDrawOrange(const Qmi8658Adapter& imu, uint32_t nowMs, uint16_t* fb) {
    const uint16_t pads = (int32_t(tickleUntilMs_ - nowMs) > 0) ? pendingTicklePads_ : 0u;
    orange_face_canon::MotionSample ms{};
    const orange_face_canon::MotionSample* msPtr = nullptr;
    if (imu.isMotionValid(nowMs)) {
      float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
      imu.mappedMotion(ax, ay, az, gx, gy, gz, spin);
      ms = {-ay, ax, az, spin, -gy, gx, gz};
      msPtr = &ms;
      orangeOrientation.sample(nowMs, ms.x, ms.y, ms.z, ms.spin);
    }
    orangeReactions.sample(nowMs, pads, msPtr);

    FaceState pose = restingDoodle();
    pose.mouthBend = 22;
    float shiftX = float(std::max(-11, std::min(11, orangeReactions.gazeX())));
    float shiftY = float(std::max(-9, std::min(9, orangeReactions.gazeY())));
    const float wobble = std::sin(float(nowMs % 600u) * 0.010472f);

    using orange_face_canon::Mood;
    using orange_face_canon::Tickle;
    const Mood mood = orangeReactions.mood(nowMs);
    switch (mood) {
      case Mood::Idle:
        pose.browBend = std::abs(int(shiftX)) * 2;
        if (nowMs % 3600u < 210u) pose.left = pose.right = 100;
        break;
      case Mood::Smile:
      case Mood::Giggle: {
        const bool extra = (mood == Mood::Giggle);
        const float laugh = std::sin(float(nowMs % 410u) * 0.015325f);
        pose.expression = HAPPY;
        pose.jaw = unsigned(60 + laugh * 27.0f);
        shiftY = std::max(-9.0f, std::min(9.0f, shiftY + laugh * (extra ? 7.0f : 4.0f)));
        switch (orangeReactions.tickle()) {
          case Tickle::Left:
            pose.left = 95;
            pose.browBend = 32;
            pose.mouthSkew = -44 + int(laugh * 12.0f);
            shiftX = std::max(-11.0f, shiftX - 5.0f);
            break;
          case Tickle::Middle:
            pose.left = pose.right = unsigned(48 + laugh * 36.0f);
            pose.eyeBend = -22;
            pose.browBend = -31;
            pose.jaw = unsigned(70 + laugh * 28.0f);
            break;
          case Tickle::Right:
            pose.right = 95;
            pose.browBend = 32;
            pose.mouthSkew = 44 + int(laugh * 12.0f);
            shiftX = std::min(11.0f, shiftX + 5.0f);
            break;
          case Tickle::AllOver:
            pose.left = unsigned(50 + laugh * 48.0f);
            pose.right = unsigned(50 - laugh * 48.0f);
            pose.mouthSkew = int(laugh * 62.0f);
            shiftX = std::max(-11.0f, std::min(11.0f, shiftX + laugh * 7.0f));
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
        pose.mouthSkew = int(wobble * 55.0f);
        pose.left = 42;
        shiftX = wobble * 10.0f;
        shiftY = wobble * 5.0f;
        break;
    }

    orangeAnim.tick(pose, nowMs, true);
    drawDoodleNative320x172(fb, orangeAnim.current, pose.expression,
                            orangeAnim.wiggle(0, nowMs), orangeAnim.wiggle(1, nowMs),
                            orangeAnim.wiggle(2, nowMs), shiftX, shiftY,
                            colors::kOrangeBg, colors::kOrangeInk);
  }

  void stepAndDrawNesso(const Qmi8658Adapter& imu, uint32_t nowMs, uint16_t* fb) {
    const uint16_t pads = (int32_t(tickleUntilMs_ - nowMs) > 0) ? pendingTicklePads_ : 0u;
    nesso_face_canon::MotionSample ms{};
    const nesso_face_canon::MotionSample* msPtr = nullptr;
    if (imu.isMotionValid(nowMs)) {
      float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
      imu.mappedMotion(ax, ay, az, gx, gy, gz, spin);
      ms = {-ay, ax, az, spin, -gy, gx, gz};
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
        if (nowMs % 3600u < 170u) pose.left = pose.right = 100;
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
        pose.mouthSkew = int(55.0f * std::sin(float(nowMs % 600u) * 0.010472f));
        pose.left = 40;
        break;
    }

    nessoAnim.tick(pose, nowMs, true);
    drawDoodleNative320x172(fb, nessoAnim.current, pose.expression,
                            nessoAnim.wiggle(0, nowMs), nessoAnim.wiggle(1, nowMs),
                            nessoAnim.wiggle(2, nowMs), 0.0f, 0.0f,
                            colors::kOrangeBg, colors::kNessoInk);
  }

  void renderHelloDiag(uint16_t* fb,
                       const Qmi8658Adapter& imu,
                       const DiagnosticsSnapshot& diag,
                       uint32_t nowMs) const {
    std::fill(fb, fb + kPixelCount, colors::kBlack);
    // Edge-to-edge 320x172 border and corner ticks to confirm 34 col / 0 row offsets.
    opentoy_tiny_ui::drawRectBuf(fb, kWidth, kHeight, 0, 0, kWidth, kHeight, colors::kCyan);
    opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, 2, 2, 4, 4, colors::kInk);
    opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, kWidth - 6, 2, 4, 4, colors::kInk);
    opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, 2, kHeight - 6, 4, 4, colors::kInk);
    opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, kWidth - 6, kHeight - 6, 4, 4, colors::kInk);

    // 8-swatch color verification bar (R, G, B, C, M, Y, W, K).
    static constexpr uint16_t kSwatches[8] = {
        rgb565(255, 0, 0),   rgb565(0, 255, 0),   rgb565(0, 0, 255),   rgb565(0, 255, 255),
        rgb565(255, 0, 255), rgb565(255, 255, 0), rgb565(255, 255, 255), rgb565(24, 24, 24),
    };
    for (int i = 0; i < 8; ++i) {
      opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, 12 + i * 37, 34, 34, 14, kSwatches[i]);
    }

    opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 12, 54, "WAVESHARE 1.47B 320X172",
                                 colors::kInk, 2, kWidth - 8);
    char line[48];
    std::snprintf(line, sizeof(line), "ST7789 %s %s OFF34-0 %luM",
                  diag.lcdConfigured ? "CFG" : "UNINIT",
                  orientationLabel(menu.orientation),
                  (unsigned long)(diag.spiClockHz / 1000000u));
    opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 12, 72, line, colors::kCyan, 2, kWidth - 8);

    if (imu.isMotionValid(nowMs)) {
      float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
      imu.mappedMotion(ax, ay, az, gx, gy, gz, spin);
      std::snprintf(line, sizeof(line), "QMI8658 %02X A:% .1f % .1f % .1f",
                    imu.state.address, ax, ay, az);
      opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 12, 90, line, colors::kInk, 2, kWidth - 8);
    } else if (imu.state.present) {
      std::snprintf(line, sizeof(line), "QMI8658 %02X STALE", imu.state.address);
      opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 12, 90, line, colors::kWarn, 2, kWidth - 8);
    } else if (imu.wrongChipSeen) {
      std::snprintf(line, sizeof(line), "IMU WRONG ID %02X AT %02X", imu.seenWhoAmI, imu.seenAddr);
      opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 12, 90, line, colors::kWarn, 2, kWidth - 8);
    } else {
      opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 12, 90, "QMI8658 OFFLINE",
                                   colors::kWarn, 2, kWidth - 8);
    }

    std::snprintf(line, sizeof(line), "FRM:%lu IMUERR:%lu",
                  (unsigned long)diag.frames, (unsigned long)imu.state.errors);
    opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 12, 108, line, colors::kMuted, 2, kWidth - 8);

    opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 12, 126, "BOOT GPIO0: TAP APP / HOLD MENU",
                                 colors::kInk, 2, kWidth - 8);
    opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 12, 144, "USB STATUS-IMU-HW  NO TOUCH",
                                 colors::kMuted, 2, kWidth - 8);

    const int sweepX = 12 + int((nowMs / 40u) % 290u);
    opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, sweepX, kHeight - 7, 8, 3, colors::kCyan);
  }

  void renderMenuScreen(uint16_t* fb,
                        const Qmi8658Adapter& imu,
                        const DiagnosticsSnapshot& diag,
                        uint32_t nowMs) const {
    using opentoy_tiny_ui::MenuPage;
    std::fill(fb, fb + kPixelCount, colors::kMenuBg);
    opentoy_tiny_ui::drawRectBuf(fb, kWidth, kHeight, 0, 32, kWidth, kHeight - 32, colors::kMenuEdge);

    auto drawHeaderBar = [&](const char* title, unsigned cur, unsigned total) {
      opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 8, 36, title, colors::kCyan, 2, 210);
      if (total > 0) {
        char countBuf[24];
        std::snprintf(countBuf, sizeof(countBuf), "%u/%u  TAP:NEXT HOLD:OK", cur, total);
        const int cw = opentoy_tiny_ui::textWidth3x5(countBuf, 1);
        opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, kWidth - 8 - cw, 38, countBuf,
                                     colors::kMuted, 1, kWidth - 4);
      }
      opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, 2, 49, kWidth - 4, 1, colors::kMenuEdge);
    };

    auto drawRow = [&](unsigned slot, const char* label, bool focused, bool activeMark) {
      const int ry = 54 + int(slot) * 28;
      const int rw = kWidth - 18;
      if (focused) {
        opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, 6, ry, rw, 24, colors::kMenuFocusBg);
        opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 10, ry + 7, ">", colors::kBlack, 2, 24);
        if (activeMark) {
          opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, 20, ry + 8, 6, 8, colors::kBlack);
        }
        opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, activeMark ? 30 : 22, ry + 7, label,
                                     colors::kBlack, 2, rw);
      } else {
        opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, 6, ry, rw, 24, colors::kMenuRowBg);
        if (activeMark) {
          opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, 20, ry + 8, 6, 8, colors::kCyan);
        }
        opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, activeMark ? 30 : 22, ry + 7, label,
                                     colors::kInk, 2, rw);
      }
    };

    if (menu.page == MenuPage::Apps && menu.detailCatalogIdx >= 0) {
      const auto& entry = unavailableApp(size_t(menu.detailCatalogIdx));
      drawHeaderBar("UNAVAILABLE", 0, 0);
      opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 10, 56, entry.menuLabel, colors::kWarn, 2, kWidth - 12);
      opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 10, 76, entry.reasonLine1, colors::kInk, 2, kWidth - 12);
      opentoy_tiny_ui::drawText3x5(fb, kWidth, kHeight, 10, 96, entry.reasonLine2, colors::kInk, 2, kWidth - 12);
      drawRow(3, "BACK", true, false);
      return;
    }

    const char* title = "MENU";
    switch (menu.page) {
      case MenuPage::Root: title = "MENU"; break;
      case MenuPage::Apps: title = "APPS"; break;
      case MenuPage::Personality: title = "PERSONALITY"; break;
      case MenuPage::Sound: title = "SOUND"; break;
      case MenuPage::Display: title = "DISPLAY"; break;
      case MenuPage::Controls: title = "CONTROLS"; break;
      case MenuPage::About: title = "ABOUT"; break;
      case MenuPage::Play: break;
    }
    const unsigned total = menu.itemCount();
    drawHeaderBar(title, menu.focus + 1u, total);

    char lineBuf[48] = {};
    for (unsigned slot = 0; slot < AppMenuController::kVisibleRows; ++slot) {
      const unsigned idx = menu.scroll + slot;
      if (idx >= total) break;
      const bool focused = (idx == menu.focus);
      bool activeMark = false;
      const char* label = "";

      if (menu.page == MenuPage::Root) {
        label = opentoy_tiny_ui::rootEntryLabel(idx);
      } else if (menu.page == MenuPage::Apps) {
        if (idx < kRunnableAppCount) {
          const AppId id = AppId(idx);
          label = appMenuLabel(id);
          activeMark = (menu.activeApp == id);
        } else if (idx < kRunnableAppCount + kUnavailableAppCount) {
          label = unavailableApp(idx - kRunnableAppCount).menuLabel;
        } else {
          label = "BACK";
        }
      } else if (menu.page == MenuPage::Personality) {
        if (menu.activeApp == AppId::Eyes1) {
          static constexpr unsigned kPersonaMap[4] = {1u, 2u, 3u, 0u};
          if (idx < 4u) {
            const unsigned pid = kPersonaMap[idx];
            label = feather_face::personality(pid).name;
            activeMark = (menu.persona == pid);
          } else if (idx == 4u) {
            label = "POKE / REACT";
          } else {
            label = "BACK";
          }
        } else {
          if (idx == 0u) label = "EYES 1 ONLY";
          else if (idx == 1u) label = "OPEN EYES 1";
          else label = "BACK";
        }
      } else if (menu.page == MenuPage::Sound) {
        if (idx == 0u) label = "NO SPEAKER OR MIC";
        else if (idx == 1u) label = "NO AUDIO HARDWARE";
        else label = "BACK";
      } else if (menu.page == MenuPage::Display) {
        if (idx == 0u) {
          label = "PERFORMANCE MODE";
        } else if (idx == 1u) {
          std::snprintf(lineBuf, sizeof(lineBuf), "ORIENTATION: %s",
                        orientationLabel(menu.orientation));
          label = lineBuf;
          activeMark = (menu.orientation == DisplayOrientation::Rot3);
        } else if (idx == 2u) {
          std::snprintf(lineBuf, sizeof(lineBuf), "IMU AXIS: %s",
                        imuAxisRotationName(imu.axisRotation));
          label = lineBuf;
        } else {
          label = "BACK";
        }
      } else if (menu.page == MenuPage::Controls) {
        static constexpr const char* kControlLines[9] = {
            "PLAY TAP: NEXT APP",
            "PLAY HOLD 0.8S: MENU",
            "MENU TAP: NEXT ITEM",
            "MENU HOLD 0.8S: SELECT",
            "PERF HOLD 0.8S: RESTORE",
            "BOOT GPIO0: OWNER EXCEP",
            "HOLD BOOT+RST: ROM LOAD",
            "RESET CHIP_PU: HW ONLY",
            "BACK",
        };
        label = kControlLines[idx];
      } else if (menu.page == MenuPage::About) {
        switch (idx) {
          case 0:
            std::snprintf(lineBuf, sizeof(lineBuf), "%s V%s %s",
                          appShortName(menu.activeApp), version, created);
            label = lineBuf;
            break;
          case 1:
            label = "WAVESHARE 1.47B ST7789";
            break;
          case 2:
            label = "BAT --  ADC UNQUALIFIED";
            break;
          case 3:
            std::snprintf(lineBuf, sizeof(lineBuf), "LCD 320X172 %s",
                          orientationLabel(menu.orientation));
            label = lineBuf;
            break;
          case 4:
            if (imu.isMotionValid(nowMs)) {
              std::snprintf(lineBuf, sizeof(lineBuf), "QMI8658 OK %02X ID:%02X",
                            imu.state.address, imu.state.whoAmI);
            } else {
              std::snprintf(lineBuf, sizeof(lineBuf), "QMI8658: %s", imu.statusName(nowMs));
            }
            label = lineBuf;
            break;
          case 5:
            if (imu.isMotionValid(nowMs)) {
              float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
              imu.mappedMotion(ax, ay, az, gx, gy, gz, spin);
              std::snprintf(lineBuf, sizeof(lineBuf), "A % .1f % .1f % .1fG", ax, ay, az);
            } else {
              std::snprintf(lineBuf, sizeof(lineBuf), "ACCEL: OFFLINE");
            }
            label = lineBuf;
            break;
          case 6:
            if (imu.isMotionValid(nowMs)) {
              float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
              imu.mappedMotion(ax, ay, az, gx, gy, gz, spin);
              std::snprintf(lineBuf, sizeof(lineBuf), "G % .0f % .0f % .0f", gx, gy, gz);
            } else {
              std::snprintf(lineBuf, sizeof(lineBuf), "GYRO: OFFLINE");
            }
            label = lineBuf;
            break;
          case 7:
            std::snprintf(lineBuf, sizeof(lineBuf), "BTN S:%lu L:%lu FRM:%lu",
                          (unsigned long)diag.buttonShort,
                          (unsigned long)diag.buttonLong,
                          (unsigned long)diag.frames);
            label = lineBuf;
            break;
          case 8:
            label = "LAUNCH HELLO DIAG";
            break;
          default:
            label = "BACK";
            break;
        }
      }
      drawRow(slot, label, focused, activeMark);
    }

    if (total > AppMenuController::kVisibleRows) {
      const int tx = kWidth - 8;
      const int ty = 54;
      const int th = 110;
      opentoy_tiny_ui::drawRectBuf(fb, kWidth, kHeight, tx, ty, 4, th, colors::kMenuEdge);
      const int thumbH =
          std::max(10, (th - 2) * int(AppMenuController::kVisibleRows) / int(total));
      const unsigned maxScroll = total - AppMenuController::kVisibleRows;
      const int thumbY = ty + 1 + ((th - 2 - thumbH) * int(menu.scroll)) / int(maxScroll);
      opentoy_tiny_ui::fillRectBuf(fb, kWidth, kHeight, tx + 1, thumbY, 2, thumbH, colors::kCyan);
    }
  }
};

}  // namespace ws147b
