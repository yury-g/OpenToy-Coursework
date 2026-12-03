// SPDX-License-Identifier: MIT AND BSD-3-Clause
//
// OpenToy wrapper code is MIT-licensed.
// Floating-point NVM calibration scaling and temperature/pressure compensation
// equations below (`QuantizedCalib`, `parseCalibration`, `compensateTemperatureC`,
// `compensatePressurePa`) are adapted from Bosch Sensortec BMP3_SensorAPI tag `bmp3_v2.0.6`
// (`bmp3.c`, commit `db4cf8e4140c593b8c3d85f8c6c07335c7ffa9dc`):
//   https://github.com/BoschSensortec/BMP3_SensorAPI/blob/db4cf8e4140c593b8c3d85f8c6c07335c7ffa9dc/bmp3.c
//
// Upstream Bosch Sensortec notice (BSD-3-Clause):
// Copyright (c) 2022 Bosch Sensortec GmbH. All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright
//    notice, this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright
//    notice, this list of conditions and the following disclaimer in the
//    documentation and/or other materials provided with the distribution.
//
// 3. Neither the name of the copyright holder nor the names of its
//    contributors may be used to endorse or promote products derived from
//    this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
// FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
// INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
// (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
// SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
// HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
// STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING
// IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
// POSSIBILITY OF SUCH DAMAGE.
//
// Primary sensor datasheets:
// - Bosch BMP390 (CHIP_ID 0x60, BST-BMP390-DS002):
//   https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp390-ds002.pdf
// - Bosch BMP388 (CHIP_ID 0x50, BST-BMP388-DS001):
//   https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp388-ds001.pdf
#pragma once

#if __has_include("rc/controls/RoadChaseControllers.h")
#include "rc/controls/RoadChaseControllers.h"
#else
#include "../RoadChase/controls/RoadChaseControllers.h"
#endif

#include "SuiteLsm6dsImu.h"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace rlcd_suite {

enum class BaroModel : uint8_t {
  Unknown = 0,
  Bmp388 = 1,  // CHIP_ID 0x50 (BST-BMP388-DS001)
  Bmp390 = 2,  // CHIP_ID 0x60 (BST-BMP390-DS002)
};

inline const char* baroModelLabel(BaroModel m) {
  switch (m) {
    case BaroModel::Bmp388: return "BMP388";
    case BaroModel::Bmp390: return "BMP390";
    case BaroModel::Unknown:
    default: return "UNKNOWN";
  }
}

// Safe non-blocking driver for candidate Bosch BMP390 / BMP388 pressure sensor
// ("MP BPM 3090" label unverified against hardware until live I2C CHIP_ID discovery).
// - Probes ONLY documented 0x77 then 0x76 register 0x00 (CHIP_ID).
// - Unknown CHIP_ID (!= 0x50 && != 0x60) stays unconfigured with ZERO writes.
// - Reports sensor pressure (hPa) and sensor die temperature (C); no altitude or ambient claim.
class SuiteBoschBmp3 {
 public:
  static constexpr uint8_t kAddrPrimary = 0x77;    // SDO high / Adafruit default
  static constexpr uint8_t kAddrSecondary = 0x76;  // SDO low
  static constexpr uint8_t kChipIdBmp388 = 0x50;
  static constexpr uint8_t kChipIdBmp390 = 0x60;

  static constexpr uint8_t kRegChipId = 0x00;
  static constexpr uint8_t kRegErr = 0x02;
  static constexpr uint8_t kRegStatus = 0x03;
  static constexpr uint8_t kRegData0 = 0x04;     // 6 bytes: P(3) + T(3)
  static constexpr uint8_t kRegPwrCtrl = 0x1B;
  static constexpr uint8_t kRegOsr = 0x1C;
  static constexpr uint8_t kRegOdr = 0x1D;
  static constexpr uint8_t kRegConfig = 0x1F;
  static constexpr uint8_t kRegCalibData = 0x31; // 21 bytes (0x31..0x45)
  static constexpr uint8_t kRegCmd = 0x7E;

  static constexpr uint8_t kCmdSoftReset = 0xB6;
  static constexpr uint8_t kStatusCmdRdy = 0x10;
  static constexpr uint8_t kStatusDrdyPress = 0x20;
  static constexpr uint8_t kStatusDrdyTemp = 0x40;

  // Normal mode (0b11 << 4) + temp_en (1<<1) + press_en (1<<0) = 0x33
  static constexpr uint8_t kCfgPwrNormalBoth = 0x33;
  // osr_p = 8x (0b011 = 3), osr_t = 1x (0b000 = 0)
  static constexpr uint8_t kCfgOsr8xPress1xTemp = 0x03;
  // ODR_SEL = 0x03 (25 Hz, 40 ms period)
  static constexpr uint8_t kCfgOdr25Hz = 0x03;
  // IIR filter coeff = 1 (bits[3:1] = 0b001 -> 0x02)
  static constexpr uint8_t kCfgIirCoeff1 = 0x02;

  static constexpr uint32_t kPollIntervalMs = 200;
  static constexpr uint32_t kRetryBackoffMs = 1000;
  static constexpr uint32_t kResetSettleMs = 10;
  static constexpr uint32_t kStaleMs = 2000;

  static constexpr float kMinValidHpa = 300.0f;
  static constexpr float kMaxValidHpa = 1250.0f;
  static constexpr float kMinValidTempC = -40.0f;
  static constexpr float kMaxValidTempC = 85.0f;

  // Official Bosch Sensortec BMP3_SensorAPI v2.0.6 floating-point calibration structure.
  struct QuantizedCalib {
    double parT1 = 0.0;
    double parT2 = 0.0;
    double parT3 = 0.0;
    double parP1 = 0.0;
    double parP2 = 0.0;
    double parP3 = 0.0;
    double parP4 = 0.0;
    double parP5 = 0.0;
    double parP6 = 0.0;
    double parP7 = 0.0;
    double parP8 = 0.0;
    double parP9 = 0.0;
    double parP10 = 0.0;
    double parP11 = 0.0;
    double tLin = 0.0;
  };

  struct Sample {
    bool valid = false;
    float pressureHpa = 0.0f;
    float tempC = 0.0f;
    uint32_t sampleMs = 0;
  };

  struct Status {
    AccessoryState state = AccessoryState::Uninitialized;
    BaroModel model = BaroModel::Unknown;
    uint8_t addr = 0;
    uint8_t seenId = 0;
    uint32_t samples = 0;
    uint32_t errors = 0;
    uint32_t staleTimeouts = 0;
    bool configured = false;
    bool hasSample = false;
    uint32_t lastSampleMs = 0;
  };

  static void parseCalibration(const uint8_t regData[21], QuantizedCalib& q) {
    auto u16 = [](uint8_t msb, uint8_t lsb) -> uint16_t {
      return uint16_t((uint16_t(msb) << 8) | lsb);
    };
    const uint16_t t1 = u16(regData[1], regData[0]);
    const uint16_t t2 = u16(regData[3], regData[2]);
    const int8_t t3 = int8_t(regData[4]);
    const int16_t p1 = int16_t(u16(regData[6], regData[5]));
    const int16_t p2 = int16_t(u16(regData[8], regData[7]));
    const int8_t p3 = int8_t(regData[9]);
    const int8_t p4 = int8_t(regData[10]);
    const uint16_t p5 = u16(regData[12], regData[11]);
    const uint16_t p6 = u16(regData[14], regData[13]);
    const int8_t p7 = int8_t(regData[15]);
    const int8_t p8 = int8_t(regData[16]);
    const int16_t p9 = int16_t(u16(regData[18], regData[17]));
    const int8_t p10 = int8_t(regData[19]);
    const int8_t p11 = int8_t(regData[20]);

    q.parT1 = double(t1) / 0.00390625;
    q.parT2 = double(t2) / 1073741824.0;
    q.parT3 = double(t3) / 281474976710656.0;
    q.parP1 = double(p1 - 16384) / 1048576.0;
    q.parP2 = double(p2 - 16384) / 536870912.0;
    q.parP3 = double(p3) / 4294967296.0;
    q.parP4 = double(p4) / 137438953472.0;
    q.parP5 = double(p5) / 0.125;
    q.parP6 = double(p6) / 64.0;
    q.parP7 = double(p7) / 256.0;
    q.parP8 = double(p8) / 32768.0;
    q.parP9 = double(p9) / 281474976710656.0;
    q.parP10 = double(p10) / 281474976710656.0;
    q.parP11 = double(p11) / 36893488147419103232.0;
    q.tLin = 0.0;
  }

  static double compensateTemperatureC(uint32_t uncompTemp, QuantizedCalib& q) {
    const double partial1 = double(uncompTemp) - q.parT1;
    const double partial2 = partial1 * q.parT2;
    q.tLin = partial2 + (partial1 * partial1) * q.parT3;
    if (q.tLin < -40.0) q.tLin = -40.0;
    if (q.tLin > 85.0) q.tLin = 85.0;
    return q.tLin;
  }

  static double compensatePressurePa(uint32_t uncompPress, const QuantizedCalib& q) {
    const double t = q.tLin;
    const double t2 = t * t;
    const double t3 = t2 * t;
    const double p = double(uncompPress);
    const double p2 = p * p;
    const double p3 = p2 * p;

    const double out1 = q.parP5 + q.parP6 * t + q.parP7 * t2 + q.parP8 * t3;
    const double out2 = p * (q.parP1 + q.parP2 * t + q.parP3 * t2 + q.parP4 * t3);
    const double out3 = p2 * (q.parP9 + q.parP10 * t) + p3 * q.parP11;
    double pa = out1 + out2 + out3;
    if (pa < 30000.0) pa = 30000.0;
    if (pa > 125000.0) pa = 125000.0;
    return pa;
  }

  void reset() {
    phase_ = Phase::Idle;
    state_ = AccessoryState::Uninitialized;
    model_ = BaroModel::Unknown;
    addr_ = 0;
    seenId_ = 0;
    configured_ = false;
    hasAttempted_ = false;
    lastAttemptMs_ = 0;
    hasPolled_ = false;
    lastPollMs_ = 0;
    resetIssuedMs_ = 0;
    connectedAtMs_ = 0;
    calib_ = QuantizedCalib{};
    sample_ = Sample{};
    samples_ = 0;
    errors_ = 0;
    staleTimeouts_ = 0;
  }

  void poll(uint32_t nowMs, road_chase::I2cBus& bus) {
    if (sample_.valid && uint32_t(nowMs - sample_.sampleMs) >= kStaleMs) {
      sample_.valid = false;
      ++staleTimeouts_;
      state_ = AccessoryState::Stale;
    }

    if (phase_ == Phase::Idle) {
      if (hasAttempted_ && uint32_t(nowMs - lastAttemptMs_) < kRetryBackoffMs) {
        return;
      }
      hasAttempted_ = true;
      lastAttemptMs_ = nowMs;
      probeAndStartReset(nowMs, bus);
      return;
    }

    if (phase_ == Phase::WaitReset) {
      stepFinishConfig(nowMs, bus);
      return;
    }

    if (hasPolled_ && uint32_t(nowMs - lastPollMs_) < kPollIntervalMs) {
      return;
    }
    hasPolled_ = true;
    lastPollMs_ = nowMs;
    readSample(nowMs, bus);
  }

  bool isFresh(uint32_t nowMs) const {
    return configured_ && sample_.valid && uint32_t(nowMs - sample_.sampleMs) < kStaleMs;
  }

  int32_t sampleAgeMs(uint32_t nowMs) const {
    if (!sample_.valid && samples_ == 0) return -1;
    const uint32_t age = uint32_t(nowMs - sample_.sampleMs);
    return (age > 0x7FFFFFFFu) ? 0x7FFFFFFF : int32_t(age);
  }

  const Sample& sample() const { return sample_; }

  Status status(uint32_t nowMs) const {
    Status s{};
    s.state = state_;
    if (configured_ && !isFresh(nowMs) && state_ == AccessoryState::Live) {
      s.state = AccessoryState::Stale;
    }
    s.model = model_;
    s.addr = addr_;
    s.seenId = seenId_;
    s.samples = samples_;
    s.errors = errors_;
    s.staleTimeouts = staleTimeouts_;
    s.configured = configured_;
    s.hasSample = isFresh(nowMs);
    s.lastSampleMs = sample_.sampleMs;
    return s;
  }

 private:
  enum class Phase : uint8_t { Idle = 0, WaitReset = 1, Ready = 2 };

  Phase phase_ = Phase::Idle;
  AccessoryState state_ = AccessoryState::Uninitialized;
  BaroModel model_ = BaroModel::Unknown;
  uint8_t addr_ = 0;
  uint8_t seenId_ = 0;
  bool configured_ = false;
  bool hasAttempted_ = false;
  uint32_t lastAttemptMs_ = 0;
  bool hasPolled_ = false;
  uint32_t lastPollMs_ = 0;
  uint32_t resetIssuedMs_ = 0;
  uint32_t connectedAtMs_ = 0;
  QuantizedCalib calib_{};
  Sample sample_{};
  uint32_t samples_ = 0;
  uint32_t errors_ = 0;
  uint32_t staleTimeouts_ = 0;

  static bool readRegs(road_chase::I2cBus& bus, uint8_t addr, uint8_t reg, uint8_t* rx, size_t len) {
    if (!rx || len == 0) return false;
    return bus.writeRead(addr, &reg, 1, rx, len, 0);
  }

  static bool writeReg(road_chase::I2cBus& bus, uint8_t addr, uint8_t reg, uint8_t val) {
    const uint8_t buf[2] = {reg, val};
    return bus.write(addr, buf, sizeof(buf));
  }

  static bool writeVerify(road_chase::I2cBus& bus,
                          uint8_t addr,
                          uint8_t reg,
                          uint8_t val,
                          uint8_t mask) {
    if (!writeReg(bus, addr, reg, val)) return false;
    uint8_t rb = 0;
    if (!readRegs(bus, addr, reg, &rb, 1)) return false;
    return (rb & mask) == (val & mask);
  }

  static BaroModel decodeChipModel(uint8_t chipId) {
    if (chipId == kChipIdBmp390) return BaroModel::Bmp390;
    if (chipId == kChipIdBmp388) return BaroModel::Bmp388;
    return BaroModel::Unknown;
  }

  void probeAndStartReset(uint32_t nowMs, road_chase::I2cBus& bus) {
    static constexpr uint8_t kAddrs[2] = {kAddrPrimary, kAddrSecondary};
    configured_ = false;
    sample_ = Sample{};
    uint8_t wrongAddr = 0;
    uint8_t wrongId = 0;
    for (uint8_t addr : kAddrs) {
      uint8_t chipId = 0;
      if (!readRegs(bus, addr, kRegChipId, &chipId, 1)) {
        continue;
      }
      const BaroModel detected = decodeChipModel(chipId);
      if (detected != BaroModel::Unknown) {
        addr_ = addr;
        seenId_ = chipId;
        model_ = detected;
        state_ = AccessoryState::Discovered;

        uint8_t st = 0;
        if (!readRegs(bus, addr_, kRegStatus, &st, 1) || (st & kStatusCmdRdy) == 0u ||
            !writeReg(bus, addr_, kRegCmd, kCmdSoftReset)) {
          markFault(nowMs, AccessoryState::Error);
          return;
        }
        resetIssuedMs_ = nowMs;
        phase_ = Phase::WaitReset;
        state_ = AccessoryState::Configuring;
        return;
      }
      wrongAddr = addr;
      wrongId = chipId;
    }

    model_ = BaroModel::Unknown;
    if (wrongAddr != 0) {
      addr_ = wrongAddr;
      seenId_ = wrongId;
      state_ = AccessoryState::WrongChip;
    } else {
      addr_ = 0;
      seenId_ = 0;
      state_ = AccessoryState::Absent;
    }
  }

  void stepFinishConfig(uint32_t nowMs, road_chase::I2cBus& bus) {
    if (uint32_t(nowMs - resetIssuedMs_) < kResetSettleMs) {
      return;
    }
    uint8_t chipId = 0;
    uint8_t errReg = 0;
    if (!readRegs(bus, addr_, kRegChipId, &chipId, 1) ||
        decodeChipModel(chipId) == BaroModel::Unknown ||
        !readRegs(bus, addr_, kRegErr, &errReg, 1) || (errReg & 0x07u) != 0u) {
      seenId_ = chipId;
      markFault(nowMs, (decodeChipModel(chipId) == BaroModel::Unknown && chipId != 0)
                           ? AccessoryState::WrongChip
                           : AccessoryState::Error);
      return;
    }

    uint8_t rawCalib[21] = {};
    if (!readRegs(bus, addr_, kRegCalibData, rawCalib, sizeof(rawCalib))) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }
    parseCalibration(rawCalib, calib_);

    if (!writeVerify(bus, addr_, kRegOsr, kCfgOsr8xPress1xTemp, 0x3Fu) ||
        !writeVerify(bus, addr_, kRegOdr, kCfgOdr25Hz, 0x1Fu) ||
        !writeVerify(bus, addr_, kRegConfig, kCfgIirCoeff1, 0x0Eu) ||
        !writeVerify(bus, addr_, kRegPwrCtrl, kCfgPwrNormalBoth, 0x33u)) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }

    configured_ = true;
    connectedAtMs_ = nowMs;
    hasPolled_ = false;
    phase_ = Phase::Ready;
    state_ = AccessoryState::Configured;
  }

  void readSample(uint32_t nowMs, road_chase::I2cBus& bus) {
    uint8_t errAndStatus[2] = {};
    if (!readRegs(bus, addr_, kRegErr, errAndStatus, sizeof(errAndStatus)) ||
        (errAndStatus[0] & 0x07u) != 0u) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }
    const uint8_t st = errAndStatus[1];
    if ((st & (kStatusDrdyPress | kStatusDrdyTemp)) != (kStatusDrdyPress | kStatusDrdyTemp)) {
      const uint32_t refMs = (sample_.valid || samples_ > 0) ? sample_.sampleMs : connectedAtMs_;
      if (uint32_t(nowMs - refMs) >= kStaleMs) {
        ++staleTimeouts_;
        markFault(nowMs, AccessoryState::Stale);
      }
      return;
    }

    uint8_t data[6] = {};
    if (!readRegs(bus, addr_, kRegData0, data, sizeof(data))) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }

    const uint32_t rawPress =
        uint32_t(data[0]) | (uint32_t(data[1]) << 8) | (uint32_t(data[2]) << 16);
    const uint32_t rawTemp =
        uint32_t(data[3]) | (uint32_t(data[4]) << 8) | (uint32_t(data[5]) << 16);

    const float tempC = float(compensateTemperatureC(rawTemp, calib_));
    const float pressHpa = float(compensatePressurePa(rawPress, calib_) * 0.01);

    if (!std::isfinite(tempC) || !std::isfinite(pressHpa) ||
        pressHpa < kMinValidHpa || pressHpa > kMaxValidHpa ||
        tempC < kMinValidTempC || tempC > kMaxValidTempC) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }

    sample_.tempC = tempC;
    sample_.pressureHpa = pressHpa;
    sample_.valid = true;
    sample_.sampleMs = nowMs;
    ++samples_;
    state_ = AccessoryState::Live;
  }

  void markFault(uint32_t nowMs, AccessoryState nextState) {
    ++errors_;
    configured_ = false;
    phase_ = Phase::Idle;
    lastAttemptMs_ = nowMs;
    sample_.valid = false;
    state_ = nextState;
  }
};

}  // namespace rlcd_suite
