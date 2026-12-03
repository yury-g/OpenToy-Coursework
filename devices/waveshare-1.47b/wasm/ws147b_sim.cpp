// SPDX-License-Identifier: MIT
// Host/WASM simulation bridge for the canonical Waveshare ESP32-S3-LCD-1.47B
// OpenToy C++ firmware UI (Scene.h, AppMenu.h, ButtonInput.h, Qmi8658Adapter.h,
// Metadata.h). Browser simulation only; does not emulate ESP32-S3 hardware,
// SPI/I2C buses, ROM bootloader, or physical panel characteristics.

#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>

namespace {

using namespace ws147b;

const char* menuPageKey(opentoy_tiny_ui::MenuPage p) {
  using opentoy_tiny_ui::MenuPage;
  switch (p) {
    case MenuPage::Play: return "PLAY";
    case MenuPage::Root: return "ROOT";
    case MenuPage::Apps: return "APPS";
    case MenuPage::Personality: return "PERSONALITY";
    case MenuPage::Sound: return "SOUND";
    case MenuPage::Display: return "DISPLAY";
    case MenuPage::Controls: return "CONTROLS";
    case MenuPage::About: return "ABOUT";
  }
  return "PLAY";
}

struct SimRuntime {
  Scene scene{AppId::Eyes1, 1};
  Qmi8658Adapter imu{};
  ButtonDebouncer bootButton{};
  ButtonDebouncer::DiagInjector diagInjector{};
  DiagnosticsSnapshot diag{};

  uint32_t nowMs = 0;
  uint32_t lastInputSampleMs = 0;
  uint32_t lastImuSampleMs = 0;

  bool rawBootPressed = false;
  bool wasDebouncedHeld = false;
  uint32_t heldStartMs = 0;
  bool holdFiredThisPress = false;

  bool simImuOnline = true;
  float tiltX = 0.0f;
  float tiltY = 0.0f;
  uint32_t shakeUntilMs = 0;
  uint32_t shakePhase = 0;

  uint16_t fb565[kPixelCount]{};
  uint8_t fbRgba[kPixelCount * 4]{};
  char stateJson[2048]{};
  char catalogJson[4096]{};
  bool catalogReady = false;

  void syncDiag() {
    diag.lcdConfigured = true;
    diag.spiClockHz = kSpiClockHz;
    diag.heapFree = 312000;
    diag.psramFree = 8388608;
    diag.buttonShort = bootButton.shortCount;
    diag.buttonLong = bootButton.longCount;
    diag.buttonDiagInj = bootButton.diagInjectedCount;
    diag.buttonHeld = bootButton.isHeld();
    diag.buttonBootIgnored = bootButton.isBootIgnored();
  }

  void applyPendingMenuHardwareHooks() {
    if (scene.menu.orientationChanged) {
      scene.menu.orientationChanged = false;
      imu.setDisplayOrientation(scene.menu.orientation);
    }
    if (scene.menu.imuAxisCycleRequested) {
      scene.menu.imuAxisCycleRequested = false;
      imu.cycleAxisRotation();
    }
  }

  void refreshImuSample() {
    if (!simImuOnline) {
      imu.state.present = false;
      imu.state.hasSample = false;
      return;
    }
    imu.state.present = true;
    imu.state.hasSample = true;
    imu.state.address = 0x6b;
    imu.state.whoAmI = 0x05;
    imu.state.revision = 0x7c;
    imu.state.lastSampleMs = nowMs;

    float tx = std::max(-1.0f, std::min(1.0f, tiltX));
    float ty = std::max(-1.0f, std::min(1.0f, tiltY));
    const float mag2 = tx * tx + ty * ty;
    if (mag2 > 1.0f) {
      const float inv = 1.0f / std::sqrt(mag2);
      tx *= inv;
      ty *= inv;
    }
    float az = -std::sqrt(std::max(0.0f, 1.0f - (tx * tx + ty * ty)));
    float gx = 0.0f;
    float gy = 0.0f;
    float gz = 0.0f;

    if (int32_t(shakeUntilMs - nowMs) > 0) {
      ++shakePhase;
      const float sign = (shakePhase & 1u) ? 1.0f : -1.0f;
      tx += 0.68f * sign;
      ty -= 0.48f * sign;
      az = -1.25f;
      gx = 285.0f * sign;
      gy = -190.0f * sign;
      gz = 120.0f * sign;
    }

    // BoardAxes.h base Rot1 screen-down projection is {rawAy, -rawAx}.
    imu.state.ax = -ty;
    imu.state.ay = tx;
    imu.state.az = az;
    imu.state.gx = gx;
    imu.state.gy = gy;
    imu.state.gz = gz;
    ++imu.state.samples;
  }

  void convert565ToRgba() {
    for (size_t i = 0; i < kPixelCount; ++i) {
      const uint16_t c = fb565[i];
      const size_t o = i * 4u;
      fbRgba[o + 0u] = uint8_t(((c >> 11) & 31u) * 255u / 31u);
      fbRgba[o + 1u] = uint8_t(((c >> 5) & 63u) * 255u / 63u);
      fbRgba[o + 2u] = uint8_t((c & 31u) * 255u / 31u);
      fbRgba[o + 3u] = 255u;
    }
  }

  void renderCurrentFrame(bool countFrame) {
    syncDiag();
    scene.stepAndRender(fb565, imu, diag, nowMs);
    if (countFrame) {
      ++diag.frames;
    }
    convert565ToRgba();
  }

  void resetBootState(bool bootHeldAtReset, bool keepSensorSettings) {
    const bool prevImuOnline = keepSensorSettings ? simImuOnline : true;
    const float prevTiltX = keepSensorSettings ? tiltX : 0.0f;
    const float prevTiltY = keepSensorSettings ? tiltY : 0.0f;

    scene.~Scene();
    new (&scene) Scene(AppId::Eyes1, 1);

    imu = Qmi8658Adapter{};
    bootButton.reset();
    bootButton.shortCount = 0;
    bootButton.longCount = 0;
    bootButton.diagInjectedCount = 0;
    diagInjector = ButtonDebouncer::DiagInjector{};
    diag = DiagnosticsSnapshot{};

    nowMs = 0;
    lastInputSampleMs = 0;
    lastImuSampleMs = 0;
    rawBootPressed = bootHeldAtReset;
    wasDebouncedHeld = false;
    heldStartMs = 0;
    holdFiredThisPress = false;

    simImuOnline = prevImuOnline;
    tiltX = prevTiltX;
    tiltY = prevTiltY;
    shakeUntilMs = 0;
    shakePhase = 0;

    // Match Waveshare147b.ino setup(): sample BOOT pin at boot so held GPIO0 is
    // gated until a clean debounced release.
    bootButton.sample(rawBootPressed, 0);
    imu.setDisplayOrientation(scene.menu.orientation);
    refreshImuSample();
    renderCurrentFrame(true);
  }

  int stepBy(uint32_t deltaMs) {
    const uint32_t clamped = std::min<uint32_t>(deltaMs, 5000u);
    const uint32_t targetMs = nowMs + clamped;
    int eventMask = 0;

    while (uint32_t(targetMs - nowMs) > 0u) {
      const uint32_t step = std::min<uint32_t>(5u, uint32_t(targetMs - nowMs));
      nowMs += step;

      if (uint32_t(nowMs - lastInputSampleMs) >= 5u) {
        lastInputSampleMs = nowMs;
        const bool synth = diagInjector.active() && diagInjector.sampleSyntheticPressed(nowMs);
        const bool effectivePressed = rawBootPressed || synth;
        const ButtonEvent ev = bootButton.sample(effectivePressed, nowMs);

        const bool nowHeld = bootButton.isHeld();
        if (nowHeld && !wasDebouncedHeld) {
          heldStartMs = nowMs;
          holdFiredThisPress = false;
        } else if (!nowHeld) {
          heldStartMs = 0;
          holdFiredThisPress = false;
        }
        wasDebouncedHeld = nowHeld;

        if (ev != ButtonEvent::None) {
          if (ev == ButtonEvent::ShortPress) eventMask |= 1;
          if (ev == ButtonEvent::LongHold) {
            eventMask |= 2;
            holdFiredThisPress = true;
          }
          scene.menu.handleButtonEvent(ev);
          applyPendingMenuHardwareHooks();
        }
      }

      if (uint32_t(nowMs - lastImuSampleMs) >= 20u) {
        lastImuSampleMs = nowMs;
        refreshImuSample();
      }
    }

    renderCurrentFrame(true);
    return eventMask;
  }

  const char* buildStateJson() {
    syncDiag();
    float ax = 0.0f, ay = 0.0f, az = 0.0f, gx = 0.0f, gy = 0.0f, gz = 0.0f, spin = 0.0f;
    if (imu.isMotionValid(nowMs)) {
      imu.mappedMotion(ax, ay, az, gx, gy, gz, spin);
    }
    const uint32_t holdElapsed =
        bootButton.isHeld() ? uint32_t(nowMs - heldStartMs) : 0u;
    const char* unavailId = "";
    const char* unavailReason1 = "";
    const char* unavailReason2 = "";
    if (scene.menu.page == opentoy_tiny_ui::MenuPage::Apps &&
        scene.menu.detailCatalogIdx >= 0 &&
        size_t(scene.menu.detailCatalogIdx) < kUnavailableAppCount) {
      const auto& u = unavailableApp(size_t(scene.menu.detailCatalogIdx));
      unavailId = u.id;
      unavailReason1 = u.reasonLine1;
      unavailReason2 = u.reasonLine2;
    }

    std::snprintf(
        stateJson,
        sizeof(stateJson),
        "{"
        "\"nowMs\":%lu,"
        "\"frames\":%lu,"
        "\"playing\":%s,"
        "\"menuPage\":\"%s\","
        "\"focus\":%u,"
        "\"scroll\":%u,"
        "\"itemCount\":%u,"
        "\"detailCatalogIdx\":%d,"
        "\"unavailableId\":\"%s\","
        "\"unavailableReason1\":\"%s\","
        "\"unavailableReason2\":\"%s\","
        "\"activeApp\":%u,"
        "\"appSlug\":\"%s\","
        "\"appShort\":\"%s\","
        "\"appLabel\":\"%s\","
        "\"persona\":%u,"
        "\"personaName\":\"%s\","
        "\"headerVisible\":%s,"
        "\"performanceMode\":%s,"
        "\"orientation\":\"%s\","
        "\"imuAxisDeg\":%d,"
        "\"imuOnline\":%s,"
        "\"imuStatus\":\"%s\","
        "\"mappedAx\":%.3f,"
        "\"mappedAy\":%.3f,"
        "\"mappedAz\":%.3f,"
        "\"spinDps\":%.1f,"
        "\"buttonShort\":%lu,"
        "\"buttonLong\":%lu,"
        "\"buttonDiagInj\":%lu,"
        "\"rawBootPressed\":%s,"
        "\"buttonHeld\":%s,"
        "\"buttonBootIgnored\":%s,"
        "\"holdElapsedMs\":%lu,"
        "\"holdFired\":%s,"
        "\"version\":\"%s\","
        "\"created\":\"%s\","
        "\"batteryText\":\"%s\""
        "}",
        (unsigned long)nowMs,
        (unsigned long)diag.frames,
        scene.menu.playing() ? "true" : "false",
        menuPageKey(scene.menu.page),
        scene.menu.focus,
        scene.menu.scroll,
        scene.menu.itemCount(),
        scene.menu.detailCatalogIdx,
        unavailId,
        unavailReason1,
        unavailReason2,
        unsigned(scene.menu.activeApp),
        appSlug(scene.menu.activeApp),
        appShortName(scene.menu.activeApp),
        appMenuLabel(scene.menu.activeApp),
        scene.menu.persona,
        feather_face::personality(scene.menu.persona).name,
        scene.menu.headerVisible ? "true" : "false",
        (!scene.menu.headerVisible && scene.menu.playing()) ? "true" : "false",
        orientationLabel(scene.menu.orientation),
        imuAxisRotationDegrees(imu.axisRotation),
        simImuOnline ? "true" : "false",
        imu.statusName(nowMs),
        double(ax),
        double(ay),
        double(az),
        double(spin),
        (unsigned long)diag.buttonShort,
        (unsigned long)diag.buttonLong,
        (unsigned long)diag.buttonDiagInj,
        rawBootPressed ? "true" : "false",
        diag.buttonHeld ? "true" : "false",
        diag.buttonBootIgnored ? "true" : "false",
        (unsigned long)holdElapsed,
        holdFiredThisPress ? "true" : "false",
        version,
        created,
        batteryText);
    return stateJson;
  }

  const char* buildCatalogJson() {
    if (catalogReady) return catalogJson;
    size_t pos = 0;
    auto append = [&](const char* fmt, auto... args) {
      if (pos >= sizeof(catalogJson)) return;
      const int n = std::snprintf(catalogJson + pos, sizeof(catalogJson) - pos, fmt, args...);
      if (n > 0) pos = std::min(sizeof(catalogJson) - 1u, pos + size_t(n));
    };

    append("{\"version\":\"%s\",\"buildId\":\"%s\",\"created\":\"%s\",\"board\":\"%s\","
           "\"batteryText\":\"%s\",\"width\":%d,\"height\":%d,\"nativeWidth\":%d,"
           "\"nativeHeight\":%d,\"debounceMs\":%u,\"holdMs\":%u,\"apps\":[",
           version, buildId, created, board, batteryText, kWidth, kHeight,
           kNativeWidth, kNativeHeight, unsigned(ButtonDebouncer::kDebounceMs),
           unsigned(ButtonDebouncer::kHoldMs));

    for (size_t i = 0; i < kRunnableAppCount; ++i) {
      const AppId id = AppId(i);
      append("%s{\"id\":%u,\"slug\":\"%s\",\"canonicalId\":\"%s\",\"shortName\":\"%s\",\"menuLabel\":\"%s\"}",
             i ? "," : "", unsigned(i), appSlug(id), appCanonicalId(id), appShortName(id), appMenuLabel(id));
    }

    append("%s", "],\"unavailableApps\":[");
    for (size_t i = 0; i < kUnavailableAppCount; ++i) {
      const auto& u = unavailableApp(i);
      append("%s{\"index\":%u,\"id\":\"%s\",\"menuLabel\":\"%s\",\"reasonShort\":\"%s\","
             "\"reasonLine1\":\"%s\",\"reasonLine2\":\"%s\"}",
             i ? "," : "", unsigned(i), u.id, u.menuLabel, u.reasonShort, u.reasonLine1, u.reasonLine2);
    }

    append("%s", "],\"personalities\":[");
    static constexpr unsigned kOrder[4] = {1u, 2u, 3u, 0u};
    for (size_t i = 0; i < 4u; ++i) {
      const unsigned pid = kOrder[i];
      append("%s{\"id\":%u,\"name\":\"%s\"}", i ? "," : "", pid, feather_face::personality(pid).name);
    }

    append("%s", "],\"rootMenu\":[");
    for (unsigned i = 0; i < 7u; ++i) {
      append("%s\"%s\"", i ? "," : "", opentoy_tiny_ui::rootEntryLabel(i));
    }
    append("%s", "]}");

    catalogReady = true;
    return catalogJson;
  }
};

SimRuntime& runtime() {
  static SimRuntime rt;
  return rt;
}

}  // namespace

extern "C" {

void sim_init(int bootHeldAtReset) {
  runtime().resetBootState(bootHeldAtReset != 0, false);
}

void sim_reset_hardware(int bootHeldAtReset) {
  runtime().resetBootState(bootHeldAtReset != 0, true);
}

void sim_set_boot_pressed(int pressed) {
  runtime().rawBootPressed = (pressed != 0);
}

void sim_inject_tap() {
  auto& rt = runtime();
  rt.diagInjector.startTap(rt.nowMs);
  ++rt.bootButton.diagInjectedCount;
}

void sim_inject_hold() {
  auto& rt = runtime();
  rt.diagInjector.startHold(rt.nowMs);
  ++rt.bootButton.diagInjectedCount;
}

int sim_step(uint32_t deltaMs) {
  return runtime().stepBy(deltaMs);
}

void sim_render_now() {
  runtime().renderCurrentFrame(false);
}

void sim_set_imu(int online, float tiltX, float tiltY) {
  auto& rt = runtime();
  rt.simImuOnline = (online != 0);
  rt.tiltX = tiltX;
  rt.tiltY = tiltY;
  rt.refreshImuSample();
  rt.renderCurrentFrame(false);
}

void sim_trigger_shake() {
  auto& rt = runtime();
  rt.shakeUntilMs = rt.nowMs + 180u;
  rt.refreshImuSample();
}

void sim_shortcut_app(int appId) {
  auto& rt = runtime();
  if (appId >= 0 && size_t(appId) < ws147b::kRunnableAppCount) {
    rt.scene.menu.selectApp(ws147b::AppId(appId));
    rt.renderCurrentFrame(false);
  }
}

void sim_shortcut_persona(int personaId) {
  auto& rt = runtime();
  if (personaId >= 0 && personaId < 4) {
    rt.scene.menu.setPersona(unsigned(personaId));
    rt.scene.menu.selectApp(ws147b::AppId::Eyes1);
    rt.renderCurrentFrame(false);
  }
}

void sim_shortcut_action(int actionId) {
  auto& rt = runtime();
  switch (actionId) {
    case 0:
      rt.scene.menu.openMenu();
      break;
    case 1:
      if (!rt.scene.menu.playing()) rt.scene.menu.nextItem();
      break;
    case 2:
      if (!rt.scene.menu.playing()) rt.scene.menu.prevItem();
      break;
    case 3:
      if (!rt.scene.menu.playing()) {
        rt.scene.menu.selectFocused();
        rt.applyPendingMenuHardwareHooks();
      }
      break;
    case 4:
      if (!rt.scene.menu.playing()) rt.scene.menu.back();
      break;
    case 5:
      rt.scene.menu.togglePerformance();
      break;
    case 6:
      rt.scene.menu.toggleOrientation();
      rt.applyPendingMenuHardwareHooks();
      break;
    case 7:
      rt.imu.cycleAxisRotation();
      break;
    case 8:
      rt.scene.triggerPoke(3u, rt.nowMs);
      break;
    case 9:
      rt.scene.triggerTickle(0x010u, rt.nowMs);
      break;
    case 10:
      rt.scene.menu.closeToPlay();
      break;
    default:
      break;
  }
  rt.renderCurrentFrame(false);
}

const uint8_t* sim_rgba_ptr() {
  return runtime().fbRgba;
}

const uint16_t* sim_rgb565_ptr() {
  return runtime().fb565;
}

int sim_width() {
  return ws147b::kWidth;
}

int sim_height() {
  return ws147b::kHeight;
}

const char* sim_state_json() {
  return runtime().buildStateJson();
}

const char* sim_catalog_json() {
  return runtime().buildCatalogJson();
}

}  // extern "C"
