// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>
#include <cstdint>

namespace xiao_qwiic {

constexpr const char* version = "0.6.0";
constexpr const char* buildId = "xiao-qwiic-oled-0.6.0";
constexpr const char* created = "2026-12-05";
constexpr const char* board = "xiao-esp32s3-qwiic-oled";
constexpr const char* batteryText = "BAT --";
constexpr const char* controllerStatus = "SH1106 configured, not detected";
constexpr const char* multiControllerStatus = "SH1106+SSD1306 configured, not detected";

// XIAO ESP32-S3 Qwiic / I2C wiring: D4=GPIO5 (SDA, BLUE), D5=GPIO6 (SCL, YELLOW).
constexpr uint8_t kSdaPin = 5;
constexpr uint8_t kSclPin = 6;
constexpr uint32_t kProbeClockHz = 100000;
// Adafruit SH1106G uses 400 kHz for frame writes; discovery/gamepad/IMU remain 100 kHz.
constexpr uint32_t kTransferClockHz = 400000;
constexpr uint16_t kI2cTimeoutMs = 20;

constexpr int kWidth = 128;
constexpr int kHeight = 64;
constexpr size_t kMonoBytes = 1024;

// Vendor-qualified Hosyond 0.91" white OLED (LCDWiki SKU:MC091GW, SSD1306 128x32).
constexpr int kMouthWidth = 128;
constexpr int kMouthHeight = 32;
constexpr uint8_t kMouthPages = 4;
constexpr size_t kMouthMonoBytes = 512;

enum class AppId : uint8_t {
  Eyes1 = 0,
  Eyes2 = 1,
  Water = 2,
  Orange = 3,
  Nesso = 4,
  Hello = 5,
};

constexpr size_t kRunnableAppCount = 6;

// Compatibility alias for existing build mode flag (0=Hello, 1=Curious/AppSystem).
enum class AppMode : uint8_t {
  Hello = 0,
  Curious = 1,
};

inline constexpr AppId appIdFromMode(AppMode mode) {
  return mode == AppMode::Hello ? AppId::Hello : AppId::Eyes1;
}

inline const char* appShortName(AppId id) {
  switch (id) {
    case AppId::Eyes1: return "EYES1";
    case AppId::Eyes2: return "EYES2";
    case AppId::Water: return "WATER";
    case AppId::Orange: return "ORANGE";
    case AppId::Nesso: return "NESSO";
    case AppId::Hello: return "HELLO";
  }
  return "EYES1";
}

inline const char* appShortName(AppMode mode) {
  return appShortName(appIdFromMode(mode));
}

inline const char* appCanonicalId(AppId id) {
  switch (id) {
    case AppId::Eyes1: return "animatronic-eyes-1";
    case AppId::Eyes2: return "animatronic-eyes-2";
    case AppId::Water: return "gravity-water";
    case AppId::Orange: return "orange-face";
    case AppId::Nesso: return "nesso-face";
    case AppId::Hello: return "xiao-qwiic-hello";
  }
  return "animatronic-eyes-1";
}

inline const char* appCanonicalId(AppMode mode) {
  return appCanonicalId(appIdFromMode(mode));
}

inline const char* appSlug(AppId id) {
  switch (id) {
    case AppId::Eyes1: return "eyes1";
    case AppId::Eyes2: return "eyes2";
    case AppId::Water: return "water";
    case AppId::Orange: return "orange";
    case AppId::Nesso: return "nesso";
    case AppId::Hello: return "hello";
  }
  return "eyes1";
}

inline const char* modeName(AppMode mode) {
  return mode == AppMode::Curious ? "curious" : "hello";
}

inline const char* appMenuLabel(AppId id) {
  switch (id) {
    case AppId::Eyes1: return "EYES 1";
    case AppId::Eyes2: return "EYES 2 DOODLE";
    case AppId::Water: return "GRAVITY WATER";
    case AppId::Orange: return "ORANGE FACE";
    case AppId::Nesso: return "NESSO FACE";
    case AppId::Hello: return "HELLO / DIAG";
  }
  return "EYES 1";
}

struct UnavailableAppEntry {
  const char* id;
  const char* menuLabel;
  const char* reasonShort;
  const char* reasonLine1;
  const char* reasonLine2;
};

constexpr size_t kUnavailableAppCount = 4;

inline const UnavailableAppEntry& unavailableApp(size_t idx) {
  static constexpr UnavailableAppEntry kEntries[kUnavailableAppCount] = {
      {"nearby-buddy", "NEARBY BUDDY N/A", "peer-radio", "NO BLE PEER OR", "RADIO ENABLED"},
      {"battery-faces", "BATTERY FACES N/A", "gauge-radio", "NO BATTERY GAUGE", "OR PEER RADIO"},
      {"copy-face", "COPY-FACE N/A", "camera-model", "NO CAMERA OR", "FACE MODEL"},
      {"camera-eye", "CAMERA EYE N/A", "camera", "NO CAMERA MODULE", "ATTACHED"},
  };
  return kEntries[idx < kUnavailableAppCount ? idx : 0];
}

}  // namespace xiao_qwiic
