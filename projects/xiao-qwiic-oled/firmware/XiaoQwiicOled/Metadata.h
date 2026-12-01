// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>
#include <cstdint>

namespace xiao_qwiic {

constexpr const char* version = "0.2.0";
constexpr const char* buildId = "xiao-qwiic-oled-0.2.0";
constexpr const char* created = "2026-12-01";
constexpr const char* board = "xiao-esp32s3-qwiic-sh1106";
constexpr const char* batteryText = "BAT --";
constexpr const char* controllerStatus = "SH1106 configured, not detected";

// XIAO ESP32-S3 Qwiic / I2C wiring: D4=GPIO5 (SDA, BLUE), D5=GPIO6 (SCL, YELLOW).
constexpr uint8_t kSdaPin = 5;
constexpr uint8_t kSclPin = 6;
constexpr uint32_t kProbeClockHz = 100000;
// Adafruit SH1106G uses 400 kHz for frame writes; discovery/gamepad remain 100 kHz.
constexpr uint32_t kTransferClockHz = 400000;
constexpr uint16_t kI2cTimeoutMs = 20;

constexpr int kWidth = 128;
constexpr int kHeight = 64;
constexpr size_t kMonoBytes = 1024;

enum class AppMode : uint8_t {
  Hello = 0,
  Curious = 1,
};

inline const char* appShortName(AppMode mode) {
  return mode == AppMode::Curious ? "EYES1" : "HELLO";
}

inline const char* appCanonicalId(AppMode mode) {
  return mode == AppMode::Curious ? "animatronic-eyes-1" : "xiao-qwiic-hello";
}

inline const char* modeName(AppMode mode) {
  return mode == AppMode::Curious ? "curious" : "hello";
}

}  // namespace xiao_qwiic
