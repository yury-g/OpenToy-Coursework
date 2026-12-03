// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

#if __has_include("BuildRevision.h")
#include "BuildRevision.h"
#endif

#ifndef OPENTOY_BUILD_REV
#define OPENTOY_BUILD_REV "local"
#endif

namespace road_chase {

constexpr char appId[] = "road-chase";
constexpr char appName[] = "ROADCHASE";
constexpr char version[] = "0.2.1";
constexpr char created[] = "2026-12-03";
constexpr char target[] = "waveshare-esp32-s3-rlcd-4.2";
constexpr char batteryText[] = "BAT --";
constexpr char batterySource[] = "unqualified";
constexpr char revision[] = OPENTOY_BUILD_REV;

// Upstream gameplay core attribution (MIT License, Copyright (c) 2026 William Morgan).
constexpr char upstreamRepo[] = "https://github.com/williammorgansgrokbot/agent-run";
constexpr char upstreamCommit[] = "13a8ee1011f79fd86026bbe8818a5b3eee9a68ae";
constexpr char upstreamLicense[] = "MIT";

constexpr int kWidth = 400;
constexpr int kHeight = 300;
constexpr int kSt7305TileWidth = 38;
constexpr int kSt7305TileHeight = 50;
constexpr int kSt7305RowStride = kSt7305TileWidth * 8;                    // 304 bytes
constexpr int kSt7305BufferBytes = kSt7305RowStride * kSt7305TileHeight;  // 15,200 bytes

constexpr int kLcdSckPin = 11;
constexpr int kLcdMosiPin = 12;
constexpr int kLcdDcPin = 5;
constexpr int kLcdCsPin = 40;
constexpr int kLcdRstPin = 41;
constexpr int kSpeakerPaPin = 46;  // LOW until ES8311 DAC + I2S init succeeds.

constexpr int kI2cSdaPin = 13;
constexpr int kI2cSclPin = 14;
constexpr uint32_t kI2cClockHz = 100000;
constexpr uint16_t kI2cTimeoutMs = 4;

constexpr uint8_t kStickAddr = 0x20;
constexpr uint8_t kStickExpectedId = 0x20;
constexpr uint8_t kPadAddr = 0x50;
constexpr uint16_t kPadExpectedProduct = 5743;

constexpr uint8_t kSeesawAdcBase = 0x09;
constexpr uint8_t kSeesawAdcChannelOffset = 0x07;
constexpr uint8_t kSeesawAdcPinX = 14;
constexpr uint8_t kSeesawAdcPinY = 15;
constexpr uint16_t kSeesawMaxAdc = 1023;

constexpr uint8_t kPinSelect = 0;
constexpr uint8_t kPinB = 1;
constexpr uint8_t kPinY = 2;
constexpr uint8_t kPinA = 5;
constexpr uint8_t kPinX = 6;
constexpr uint8_t kPinStart = 16;

constexpr uint32_t kPadMask = (1u << kPinSelect) | (1u << kPinB) | (1u << kPinY) |
                              (1u << kPinA) | (1u << kPinX) | (1u << kPinStart);

constexpr uint32_t kInputPeriodMs = 10;
constexpr uint32_t kDisplayPeriodMs = 40;
constexpr uint32_t kMaxStepMs = 100;

// Explicit portable seam for future RLCD multi-app suite hosting without a speculative launcher.
struct AppSuiteDescriptor {
  const char* app_id;
  const char* display_name_short;
  const char* firmware_version;
  const char* version_created;
  const char* hardware_target;
  const char* battery_source;
  int canvas_width;
  int canvas_height;
};

constexpr AppSuiteDescriptor kAppDescriptor = {
    appId, appName, version, created, target, batterySource, kWidth, kHeight,
};

}  // namespace road_chase
