// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>
#include <cstdint>

namespace ws147b {

constexpr const char* version = "0.1.0";
constexpr const char* buildId = "waveshare-1.47b-0.1.0";
constexpr const char* created = "2026-12-02";
constexpr const char* board = "waveshare-esp32s3-lcd-1.47b";
constexpr const char* batteryText = "BAT --";
constexpr const char* lcdStatusText = "ST7789 configured (write-only SPI)";

// Verified manufacturer pins for Waveshare ESP32-S3-LCD-1.47B (B variant ONLY).
constexpr int kLcdSclkPin = 40;
constexpr int kLcdMosiPin = 45;
constexpr int kLcdMisoPin = -1;  // Write-only SPI display bus.
constexpr int kLcdCsPin = 42;
constexpr int kLcdDcPin = 41;
constexpr int kLcdRstPin = 39;
constexpr int kLcdBlPin = 46;    // Active HIGH backlight gate.

constexpr int kNativeWidth = 172;
constexpr int kNativeHeight = 320;
constexpr int kWidth = 320;      // Landscape rotation 1 (or flipped rotation 3).
constexpr int kHeight = 172;
constexpr size_t kPixelCount = size_t(kWidth) * size_t(kHeight);
constexpr size_t kFrameBytes = kPixelCount * sizeof(uint16_t);
constexpr int kColOffset = 34;   // (240 - 172) / 2
constexpr int kRowOffset = 0;    // (320 - 320) / 2
constexpr uint32_t kSpiClockHz = 40000000;  // Bounded within 12-40 MHz.

constexpr uint8_t kI2cSdaPin = 48;
constexpr uint8_t kI2cSclPin = 47;
constexpr uint32_t kI2cClockHz = 400000;
constexpr uint16_t kI2cTimeoutMs = 15;

// Owner-specific hardware exception for ESP32-S3-LCD-1.47B ONLY:
// BOOT (GPIO 0, active LOW) is used as the single app button because no other
// user button or touchscreen exists on this board. RESET (CHIP_PU) stays hardware-only,
// and holding BOOT during reset still enters the ESP32-S3 ROM bootloader.
constexpr int kBootButtonPin = 0;
constexpr int kRgbLedPin = 38;   // WS2812B-0807; kept OFF in OpenToy firmware.
constexpr int kBatAdcPin = 1;    // 3:1 divider exists on PCB; BAT -- until qualified.

enum class AppId : uint8_t {
  Eyes1 = 0,
  Eyes2 = 1,
  Water = 2,
  Orange = 3,
  Nesso = 4,
  Hello = 5,
};

constexpr size_t kRunnableAppCount = 6;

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

inline const char* appCanonicalId(AppId id) {
  switch (id) {
    case AppId::Eyes1: return "animatronic-eyes-1";
    case AppId::Eyes2: return "animatronic-eyes-2";
    case AppId::Water: return "gravity-water";
    case AppId::Orange: return "orange-face";
    case AppId::Nesso: return "nesso-face";
    case AppId::Hello: return "waveshare-1.47b-hello";
  }
  return "animatronic-eyes-1";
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

}  // namespace ws147b
