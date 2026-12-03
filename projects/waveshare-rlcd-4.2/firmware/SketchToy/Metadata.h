// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

#if __has_include("BuildRevision.h")
#include "BuildRevision.h"
#endif

#ifndef OPENTOY_BUILD_REV
#define OPENTOY_BUILD_REV "local"
#endif

namespace sketch_toy {

constexpr char appId[] = "sketch-toy";
constexpr char appName[] = "SKETCHTOY";
constexpr char version[] = "0.1.2";
constexpr char created[] = "2026-12-02";
constexpr char target[] = "waveshare-esp32-s3-rlcd-4.2";
constexpr char batteryText[] = "BAT --";
constexpr char batterySource[] = "unqualified";
constexpr char revision[] = OPENTOY_BUILD_REV;

constexpr int kWidth = 400;
constexpr int kHeight = 300;
constexpr int kSt7305TileWidth = 38;
constexpr int kSt7305TileHeight = 50;
constexpr int kSt7305RowStride = kSt7305TileWidth * 8;  // 304 bytes (300 active + 4 padding)
constexpr int kSt7305BufferBytes = kSt7305RowStride * kSt7305TileHeight;  // 15,200 bytes

// Verified hardware pins for Waveshare ESP32-S3-RLCD-4.2 (reference HarmonicsViz).
constexpr int kLcdSckPin = 11;
constexpr int kLcdMosiPin = 12;
constexpr int kLcdDcPin = 5;
constexpr int kLcdCsPin = 40;
constexpr int kLcdRstPin = 41;
constexpr int kSpeakerPaPin = 46;  // Kept LOW (audio off).

constexpr int kI2cSdaPin = 13;
constexpr int kI2cSclPin = 14;
constexpr uint32_t kI2cClockHz = 100000;
constexpr uint16_t kI2cTimeoutMs = 4;

// Controller addresses & Seesaw GPIO pins (reference MusicControls.h).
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

// Brush & motion bounds.
constexpr int kMinBrushSize = 1;
constexpr int kMaxBrushSize = 31;
constexpr int kDefaultBrushSize = 3;
constexpr float kMaxSpeedPxPerSec = 160.0f;
constexpr uint32_t kMaxStepMs = 100;

}  // namespace sketch_toy
