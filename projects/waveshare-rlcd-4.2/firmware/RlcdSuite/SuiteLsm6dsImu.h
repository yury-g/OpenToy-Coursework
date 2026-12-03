// SPDX-License-Identifier: MIT
#pragma once

#if __has_include("rc/controls/RoadChaseControllers.h")
#include "rc/controls/RoadChaseControllers.h"
#else
#include "../RoadChase/controls/RoadChaseControllers.h"
#endif

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace rlcd_suite {

enum class AccessoryState : uint8_t {
  Uninitialized = 0,
  Absent = 1,
  WrongChip = 2,
  Discovered = 3,
  Configuring = 4,
  Configured = 5,
  Live = 6,
  Stale = 7,
  Error = 8,
};

inline const char* accessoryStateLabel(AccessoryState s) {
  switch (s) {
    case AccessoryState::Absent: return "absent";
    case AccessoryState::WrongChip: return "wrong_id";
    case AccessoryState::Discovered: return "id_ok";
    case AccessoryState::Configuring: return "cfg_wait";
    case AccessoryState::Configured: return "cfg_ok";
    case AccessoryState::Live: return "live";
    case AccessoryState::Stale: return "stale";
    case AccessoryState::Error: return "err";
    case AccessoryState::Uninitialized:
    default: return "init";
  }
}

// Adafruit #4503 / ST LSM6DS3TR-C 6-DoF IMU
// Primary datasheet: ST DS11735 / DocID030071 Rev 3
//   https://www.st.com/resource/en/datasheet/lsm6ds3tr-c.pdf
// - Probed addresses: 0x6A, 0x6B (zero writes before WHO_AM_I 0x0F == 0x6A passes).
// - Explicitly distinguishes 0x69 (original LSM6DS3) as WrongChip without writes.
// - Coherent burst read under BDU=1 / IF_INC=1: OUT_TEMP_L..OUTZ_H_XL (0x20..0x2D, 14 bytes).
class SuiteLsm6dsImu {
 public:
  static constexpr uint8_t kAddrPrimary = 0x6A;
  static constexpr uint8_t kAddrSecondary = 0x6B;
  static constexpr uint8_t kExpectedWhoAmI = 0x6A;

  static constexpr uint8_t kRegWhoAmI = 0x0F;
  static constexpr uint8_t kRegCtrl1Xl = 0x10;
  static constexpr uint8_t kRegCtrl2G = 0x11;
  static constexpr uint8_t kRegCtrl3C = 0x12;
  static constexpr uint8_t kRegStatus = 0x1E;
  static constexpr uint8_t kRegOutTempL = 0x20;  // 0x20..0x2D = Temp(2) + Gyro(6) + Accel(6)

  static constexpr uint8_t kCtrl1Xl4g104Hz = 0x48;     // ODR_XL=104Hz (0100), FS_XL=+-4g (10)
  static constexpr uint8_t kCtrl2G500Dps104Hz = 0x44;  // ODR_G=104Hz (0100), FS_G=+-500dps (01)
  static constexpr uint8_t kCtrl3CBduIfInc = 0x44;     // BDU=1, IF_INC=1
  static constexpr uint8_t kCtrl3CSwReset = 0x01;

  static constexpr float kAccelScale4gPerLsb = 0.000122f;   // 0.122 mg/LSB -> g/LSB
  static constexpr float kGyroScale500DpsPerLsb = 0.0175f;  // 17.50 mdps/LSB -> dps/LSB
  static constexpr float kTempSensitivityLsbPerC = 256.0f;
  static constexpr float kTempOffsetC = 25.0f;

  static constexpr float kMaxValidAccelG = 4.10f;
  static constexpr float kMaxValidGyroDps = 580.0f;

  static constexpr uint32_t kPollIntervalMs = 20;
  static constexpr uint32_t kRetryBackoffMs = 1000;
  static constexpr uint32_t kStaleMs = 250;
  static constexpr uint32_t kResetTimeoutMs = 100;

  struct Sample {
    bool valid = false;
    bool tempValid = false;
    float axG = 0.0f;
    float ayG = 0.0f;
    float azG = 0.0f;
    float gxDps = 0.0f;
    float gyDps = 0.0f;
    float gzDps = 0.0f;
    float tempC = 0.0f;
    uint32_t sampleMs = 0;
  };

  struct Status {
    AccessoryState state = AccessoryState::Uninitialized;
    uint8_t addr = 0;
    uint8_t seenId = 0;
    uint32_t samples = 0;
    uint32_t errors = 0;
    uint32_t staleTimeouts = 0;
    bool configured = false;
    bool hasSample = false;
    uint32_t lastSampleMs = 0;
  };

  void reset() {
    phase_ = Phase::Idle;
    addr_ = 0;
    seenId_ = 0;
    configured_ = false;
    lastAttemptMs_ = 0;
    hasAttempted_ = false;
    lastPollMs_ = 0;
    hasPolled_ = false;
    resetStartMs_ = 0;
    connectedAtMs_ = 0;
    state_ = AccessoryState::Uninitialized;
    sample_ = Sample{};
    samples_ = 0;
    errors_ = 0;
    staleTimeouts_ = 0;
  }

  // Called solely on the serialized input task (never concurrently with display/audio).
  void poll(uint32_t nowMs, road_chase::I2cBus& bus) {
    if (sample_.valid && uint32_t(nowMs - sample_.sampleMs) >= kStaleMs) {
      sample_.valid = false;
      sample_.tempValid = false;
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
      stepResetAndConfigure(nowMs, bus);
      return;
    }

    // Phase::Ready
    if (hasPolled_ && uint32_t(nowMs - lastPollMs_) < kPollIntervalMs) {
      return;
    }
    hasPolled_ = true;
    lastPollMs_ = nowMs;
    readBurstSample(nowMs, bus);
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
  uint8_t addr_ = 0;
  uint8_t seenId_ = 0;
  bool configured_ = false;
  bool hasAttempted_ = false;
  uint32_t lastAttemptMs_ = 0;
  bool hasPolled_ = false;
  uint32_t lastPollMs_ = 0;
  uint32_t resetStartMs_ = 0;
  uint32_t connectedAtMs_ = 0;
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

  void probeAndStartReset(uint32_t nowMs, road_chase::I2cBus& bus) {
    static constexpr uint8_t kAddrs[2] = {kAddrPrimary, kAddrSecondary};
    configured_ = false;
    sample_ = Sample{};
    uint8_t wrongAddr = 0;
    uint8_t wrongId = 0;
    for (uint8_t addr : kAddrs) {
      uint8_t who = 0;
      if (!readRegs(bus, addr, kRegWhoAmI, &who, 1)) {
        continue;
      }
      if (who == kExpectedWhoAmI) {
        addr_ = addr;
        seenId_ = who;
        state_ = AccessoryState::Discovered;
        // Confirmed WHO_AM_I == 0x6A before issuing SW reset.
        if (!writeReg(bus, addr_, kRegCtrl3C, kCtrl3CSwReset)) {
          markFault(nowMs, AccessoryState::Error);
          return;
        }
        resetStartMs_ = nowMs;
        phase_ = Phase::WaitReset;
        state_ = AccessoryState::Configuring;
        return;
      }
      wrongAddr = addr;
      wrongId = who;
    }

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

  void stepResetAndConfigure(uint32_t nowMs, road_chase::I2cBus& bus) {
    uint8_t ctrl3 = 0;
    if (!readRegs(bus, addr_, kRegCtrl3C, &ctrl3, 1)) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }
    if ((ctrl3 & kCtrl3CSwReset) != 0u) {
      if (uint32_t(nowMs - resetStartMs_) >= kResetTimeoutMs) {
        markFault(nowMs, AccessoryState::Error);
      }
      return;
    }

    uint8_t who = 0;
    if (!readRegs(bus, addr_, kRegWhoAmI, &who, 1) || who != kExpectedWhoAmI) {
      seenId_ = who;
      markFault(nowMs, (who != 0) ? AccessoryState::WrongChip : AccessoryState::Error);
      return;
    }

    if (!writeVerify(bus, addr_, kRegCtrl3C, kCtrl3CBduIfInc, 0x45u) ||
        !writeVerify(bus, addr_, kRegCtrl1Xl, kCtrl1Xl4g104Hz, 0xFCu) ||
        !writeVerify(bus, addr_, kRegCtrl2G, kCtrl2G500Dps104Hz, 0xFEu)) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }

    configured_ = true;
    connectedAtMs_ = nowMs;
    hasPolled_ = false;
    phase_ = Phase::Ready;
    state_ = AccessoryState::Configured;
  }

  void readBurstSample(uint32_t nowMs, road_chase::I2cBus& bus) {
    uint8_t st = 0;
    if (!readRegs(bus, addr_, kRegStatus, &st, 1) || (st & 0xF8u) != 0u) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }
    if ((st & 0x03u) != 0x03u) {
      const uint32_t refMs = (sample_.valid || samples_ > 0) ? sample_.sampleMs : connectedAtMs_;
      if (uint32_t(nowMs - refMs) >= kStaleMs) {
        ++staleTimeouts_;
        markFault(nowMs, AccessoryState::Stale);
      }
      return;
    }

    uint8_t buf[14] = {};
    if (!readRegs(bus, addr_, kRegOutTempL, buf, sizeof(buf))) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }

    const int16_t rawT = int16_t(uint16_t(buf[0]) | (uint16_t(buf[1]) << 8));
    const int16_t rgx = int16_t(uint16_t(buf[2]) | (uint16_t(buf[3]) << 8));
    const int16_t rgy = int16_t(uint16_t(buf[4]) | (uint16_t(buf[5]) << 8));
    const int16_t rgz = int16_t(uint16_t(buf[6]) | (uint16_t(buf[7]) << 8));
    const int16_t rax = int16_t(uint16_t(buf[8]) | (uint16_t(buf[9]) << 8));
    const int16_t ray = int16_t(uint16_t(buf[10]) | (uint16_t(buf[11]) << 8));
    const int16_t raz = int16_t(uint16_t(buf[12]) | (uint16_t(buf[13]) << 8));

    const float gx = float(rgx) * kGyroScale500DpsPerLsb;
    const float gy = float(rgy) * kGyroScale500DpsPerLsb;
    const float gz = float(rgz) * kGyroScale500DpsPerLsb;
    const float ax = float(rax) * kAccelScale4gPerLsb;
    const float ay = float(ray) * kAccelScale4gPerLsb;
    const float az = float(raz) * kAccelScale4gPerLsb;
    const float tempC = kTempOffsetC + float(rawT) / kTempSensitivityLsbPerC;

    if (!std::isfinite(ax) || !std::isfinite(ay) || !std::isfinite(az) ||
        !std::isfinite(gx) || !std::isfinite(gy) || !std::isfinite(gz) ||
        std::fabs(ax) > kMaxValidAccelG || std::fabs(ay) > kMaxValidAccelG ||
        std::fabs(az) > kMaxValidAccelG ||
        std::fabs(gx) > kMaxValidGyroDps || std::fabs(gy) > kMaxValidGyroDps ||
        std::fabs(gz) > kMaxValidGyroDps) {
      markFault(nowMs, AccessoryState::Error);
      return;
    }

    sample_.axG = ax;
    sample_.ayG = ay;
    sample_.azG = az;
    sample_.gxDps = gx;
    sample_.gyDps = gy;
    sample_.gzDps = gz;
    sample_.tempValid = ((st & 0x04u) != 0u) && std::isfinite(tempC) &&
                        tempC >= -40.0f && tempC <= 125.0f;
    sample_.tempC = sample_.tempValid ? tempC : 0.0f;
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
    sample_.tempValid = false;
    state_ = nextState;
  }
};

}  // namespace rlcd_suite
