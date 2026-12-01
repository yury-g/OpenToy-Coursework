// SPDX-License-Identifier: MIT
#pragma once
#include "I2cMuxOled.h"
#include "Metadata.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace xiao_qwiic {

// Adafruit LSM6DS3TR-C 6-DoF IMU (#4503) protocol:
// - Addresses: 0x6A (default), 0x6B (SDO/SA0 pulled high)
// - WHO_AM_I (0x0F): 0x6A for LSM6DS3TR-C / LSM6DSL (distinct from 0x69 on original LSM6DS3)
// - Config: CTRL1_XL (0x10) = 0x48 (104 Hz, +/-4 g), CTRL2_G (0x11) = 0x44 (104 Hz, +/-500 dps),
//           CTRL3_C (0x12) = 0x44 (BDU=1, IF_INC=1)
// - Burst read: STATUS_REG (0x1E) XLDA|GDA (0x03), then 12 bytes from OUTX_L_G (0x22..0x2D)
//   (gx, gy, gz, ax, ay, az little-endian int16_t)
// - Scales: 0.000122 g/LSB (+/-4 g), 0.0175 dps/LSB (+/-500 dps)
constexpr uint8_t kImuAddrPrimary = 0x6A;
constexpr uint8_t kImuAddrSecondary = 0x6B;
constexpr uint8_t kLsm6ds3trcWhoAmI = 0x6A;

constexpr uint8_t kLsm6dsRegWhoAmI = 0x0F;
constexpr uint8_t kLsm6dsRegCtrl1Xl = 0x10;
constexpr uint8_t kLsm6dsRegCtrl2G = 0x11;
constexpr uint8_t kLsm6dsRegCtrl3C = 0x12;
constexpr uint8_t kLsm6dsRegStatus = 0x1E;
constexpr uint8_t kLsm6dsRegOutXG = 0x22;

constexpr uint8_t kCtrl1Xl4g104Hz = 0x48;
constexpr uint8_t kCtrl2G500Dps104Hz = 0x44;
constexpr uint8_t kCtrl3CBduIfInc = 0x44;
constexpr uint8_t kCtrl3CSwReset = 0x01;

constexpr float kAccelScale4gPerLsb = 0.000122f;
constexpr float kGyroScale500DpsPerLsb = 0.0175f;
constexpr float kMaxValidAccelG = 4.10f;
constexpr float kMaxValidGyroDps = 580.0f;

constexpr uint32_t kImuRetryMs = 1000;
constexpr uint32_t kImuStaleMs = 250;
constexpr uint32_t kImuPollIntervalMs = 20;
constexpr uint8_t kImuResetMaxPolls = 50;

enum class ImuAxisRotation : uint8_t {
  Deg0 = 0,
  Deg90 = 1,
  Deg180 = 2,
  Deg270 = 3,
};

inline const char* imuAxisRotationName(ImuAxisRotation r) {
  switch (r) {
    case ImuAxisRotation::Deg0: return "0 DEG";
    case ImuAxisRotation::Deg90: return "90 DEG";
    case ImuAxisRotation::Deg180: return "180 DEG";
    case ImuAxisRotation::Deg270: return "270 DEG";
  }
  return "0 DEG";
}

inline int imuAxisRotationDegrees(ImuAxisRotation r) {
  return int(uint8_t(r) & 3u) * 90;
}

enum class ImuLocation : uint8_t {
  None = 0,
  Root = 1,
  MuxChannel = 2,
};

enum class ImuDiscoveryStatus : uint8_t {
  NotScanned = 0,
  NoImu = 1,
  UniqueImu = 2,
  AmbiguousImu = 3,
  WrongChip = 4,
  BusError = 5,
};

inline const char* imuStatusName(ImuDiscoveryStatus s) {
  switch (s) {
    case ImuDiscoveryStatus::NotScanned: return "not_scanned";
    case ImuDiscoveryStatus::NoImu: return "no_imu";
    case ImuDiscoveryStatus::UniqueImu: return "unique_imu";
    case ImuDiscoveryStatus::AmbiguousImu: return "ambiguous_imu";
    case ImuDiscoveryStatus::WrongChip: return "wrong_chip";
    case ImuDiscoveryStatus::BusError: return "bus_error";
  }
  return "unknown";
}

struct ImuCandidate {
  ImuLocation location = ImuLocation::None;
  uint8_t muxAddr = 0;
  uint8_t channel = 0xFF;
  uint8_t addr = kImuAddrPrimary;
  uint8_t whoAmI = 0;
};

struct ImuDiscoveryResult {
  ImuDiscoveryStatus status = ImuDiscoveryStatus::NotScanned;
  uint8_t muxCount = 0;
  uint8_t muxAddrs[kMaxMuxes] = {};
  uint8_t candidateCount = 0;
  uint16_t totalCandidates = 0;
  ImuCandidate candidates[kMaxCandidates] = {};
  bool hasSelected = false;
  ImuCandidate selected{};
  uint16_t wrongChipCount = 0;
  uint8_t seenWhoAmI = 0;
  uint8_t seenAddr = 0;
  uint32_t probeErrors = 0;
};

struct ImuSample {
  int16_t rawAx = 0;
  int16_t rawAy = 0;
  int16_t rawAz = 0;
  int16_t rawGx = 0;
  int16_t rawGy = 0;
  int16_t rawGz = 0;
  float ax = 0.0f;
  float ay = 0.0f;
  float az = 0.0f;
  float gx = 0.0f;
  float gy = 0.0f;
  float gz = 0.0f;
  float spin = 0.0f;
  bool valid = false;
  uint32_t lastSampleMs = 0;
};

struct ImuStats {
  uint32_t samples = 0;
  uint32_t errors = 0;
  uint32_t staleTimeouts = 0;
  bool connected = false;
  bool discoveryTried = false;
  uint32_t lastAttemptMs = 0;
  uint32_t connectedAtMs = 0;
  bool hasObservedRanges = false;
  float axMin = 0.0f, axMax = 0.0f;
  float ayMin = 0.0f, ayMax = 0.0f;
  float azMin = 0.0f, azMax = 0.0f;
  float gxMaxAbs = 0.0f;
  float gyMaxAbs = 0.0f;
  float gzMaxAbs = 0.0f;
  float spinMax = 0.0f;
};

inline bool readImuRegs(I2cBus& bus, uint8_t addr, uint8_t reg, uint8_t* data, size_t len) {
  if (len == 0 || !data) return false;
  if (!bus.write(addr, &reg, 1)) return false;
  return bus.read(addr, data, len);
}

inline bool writeImuReg(I2cBus& bus, uint8_t addr, uint8_t reg, uint8_t value) {
  const uint8_t buf[2] = {reg, value};
  return bus.write(addr, buf, sizeof(buf));
}

inline bool writeAndVerifyImuReg(I2cBus& bus,
                                 uint8_t addr,
                                 uint8_t reg,
                                 uint8_t value,
                                 uint8_t verifyMask = 0xFF) {
  if (!writeImuReg(bus, addr, reg, value)) return false;
  uint8_t readback = 0;
  if (!readImuRegs(bus, addr, reg, &readback, 1)) return false;
  return (readback & verifyMask) == (value & verifyMask);
}

inline ImuDiscoveryResult discoverImu(I2cBus& bus) {
  ImuDiscoveryResult res;
  if (!bus.setClock(kProbeClockHz)) {
    res.status = ImuDiscoveryStatus::BusError;
    res.probeErrors = 1;
    return res;
  }

  for (uint8_t addr = kMuxAddrMin; addr <= kMuxAddrMax; ++addr) {
    if (bus.probe(addr)) {
      if (res.muxCount < kMaxMuxes) {
        res.muxAddrs[res.muxCount++] = addr;
      }
      if (!disableAllMuxChannels(bus, addr)) {
        ++res.probeErrors;
      }
    }
  }
  if (res.probeErrors > 0) {
    res.status = ImuDiscoveryStatus::BusError;
    return res;
  }

  static constexpr uint8_t kImuAddrs[2] = {kImuAddrPrimary, kImuAddrSecondary};
  bool rootAcked[2] = {false, false};

  // Probe root bus first with all mux channels disabled to deduplicate root-wired sensors.
  // Never issue any register writes before WHO_AM_I == 0x6A passes.
  for (size_t a = 0; a < 2; ++a) {
    const uint8_t addr = kImuAddrs[a];
    if (!bus.probe(addr)) continue;
    rootAcked[a] = true;
    uint8_t who = 0;
    if (!readImuRegs(bus, addr, kLsm6dsRegWhoAmI, &who, 1)) {
      ++res.probeErrors;
    } else if (who == kLsm6ds3trcWhoAmI) {
      ++res.totalCandidates;
      if (res.candidateCount < kMaxCandidates) {
        res.candidates[res.candidateCount++] = ImuCandidate{ImuLocation::Root, 0, 0xFF, addr, who};
      }
    } else {
      ++res.wrongChipCount;
      res.seenWhoAmI = who;
      res.seenAddr = addr;
    }
  }

  if (res.probeErrors > 0) {
    res.status = ImuDiscoveryStatus::BusError;
    return res;
  }

  if (res.totalCandidates == 1) {
    res.status = ImuDiscoveryStatus::UniqueImu;
    res.hasSelected = true;
    res.selected = res.candidates[0];
    return res;
  }
  if (res.totalCandidates > 1) {
    res.status = ImuDiscoveryStatus::AmbiguousImu;
    return res;
  }

  // Otherwise scan each mux channel isolated (skipping any address already occupied on root).
  for (uint8_t m = 0; m < res.muxCount; ++m) {
    const uint8_t muxAddr = res.muxAddrs[m];
    for (uint8_t ch = 0; ch < kMaxChannels; ++ch) {
      if (!selectMuxChannel(bus, muxAddr, ch)) {
        ++res.probeErrors;
        continue;
      }
      for (size_t a = 0; a < 2; ++a) {
        if (rootAcked[a]) continue;
        const uint8_t addr = kImuAddrs[a];
        if (!bus.probe(addr)) continue;
        uint8_t who = 0;
        if (!readImuRegs(bus, addr, kLsm6dsRegWhoAmI, &who, 1)) {
          ++res.probeErrors;
        } else if (who == kLsm6ds3trcWhoAmI) {
          ++res.totalCandidates;
          if (res.candidateCount < kMaxCandidates) {
            res.candidates[res.candidateCount++] =
                ImuCandidate{ImuLocation::MuxChannel, muxAddr, ch, addr, who};
          }
        } else {
          ++res.wrongChipCount;
          res.seenWhoAmI = who;
          res.seenAddr = addr;
        }
      }
    }
    if (!disableAllMuxChannels(bus, muxAddr)) {
      ++res.probeErrors;
    }
  }

  if (res.probeErrors > 0) {
    res.status = ImuDiscoveryStatus::BusError;
  } else if (res.totalCandidates == 1) {
    res.status = ImuDiscoveryStatus::UniqueImu;
    res.hasSelected = true;
    res.selected = res.candidates[0];
  } else if (res.totalCandidates > 1) {
    res.status = ImuDiscoveryStatus::AmbiguousImu;
  } else if (res.wrongChipCount > 0) {
    res.status = ImuDiscoveryStatus::WrongChip;
  } else {
    res.status = ImuDiscoveryStatus::NoImu;
  }
  return res;
}

class Lsm6ds3trcImuController {
 public:
  ImuDiscoveryResult discovery;
  ImuSample sample;
  ImuStats stats;
  ImuAxisRotation axisRotation = ImuAxisRotation::Deg0;

  void requestRescan() {
    discovery = ImuDiscoveryResult{};
    stats.discoveryTried = false;
    stats.connected = false;
    clearSample();
  }

  void cycleAxisRotation() {
    axisRotation = ImuAxisRotation((uint8_t(axisRotation) + 1u) & 3u);
  }

  void setAxisRotation(ImuAxisRotation r) {
    axisRotation = ImuAxisRotation(uint8_t(r) & 3u);
  }

  bool selectActiveLocation(I2cBus& bus) const {
    if (!discovery.hasSelected) return false;
    if (!bus.setClock(kProbeClockHz)) return false;
    if (discovery.selected.location == ImuLocation::Root) {
      for (uint8_t m = 0; m < discovery.muxCount; ++m) {
        if (!disableAllMuxChannels(bus, discovery.muxAddrs[m])) return false;
      }
      return true;
    }
    if (discovery.selected.location == ImuLocation::MuxChannel) {
      for (uint8_t m = 0; m < discovery.muxCount; ++m) {
        if (discovery.muxAddrs[m] != discovery.selected.muxAddr) {
          if (!disableAllMuxChannels(bus, discovery.muxAddrs[m])) return false;
        }
      }
      return selectMuxChannel(bus, discovery.selected.muxAddr, discovery.selected.channel);
    }
    return false;
  }

  bool ensureReady(I2cBus& bus, uint32_t nowMs) {
    if (stats.connected && discovery.hasSelected) return true;
    if (stats.discoveryTried && uint32_t(nowMs - stats.lastAttemptMs) < kImuRetryMs) {
      return false;
    }
    stats.discoveryTried = true;
    stats.lastAttemptMs = nowMs;

    discovery = discoverImu(bus);
    if (!discovery.hasSelected || discovery.selected.whoAmI != kLsm6ds3trcWhoAmI) {
      if (discovery.status == ImuDiscoveryStatus::BusError) {
        ++stats.errors;
      }
      stats.connected = false;
      return false;
    }

    if (!configureSensor(bus)) {
      ++stats.errors;
      discovery.hasSelected = false;
      stats.connected = false;
      return false;
    }

    stats.connected = true;
    stats.connectedAtMs = nowMs;
    clearSample();
    return true;
  }

  bool readSample(I2cBus& bus, uint32_t nowMs) {
    if (!stats.connected || !discovery.hasSelected) return false;
    if (!selectActiveLocation(bus)) {
      markFault(nowMs);
      return false;
    }

    const uint8_t addr = discovery.selected.addr;
    uint8_t statusReg = 0;
    if (!readImuRegs(bus, addr, kLsm6dsRegStatus, &statusReg, 1) || (statusReg & 0xF8u) != 0) {
      markFault(nowMs);
      return false;
    }

    if ((statusReg & 0x03u) != 0x03u) {
      const uint32_t refMs = sample.valid ? sample.lastSampleMs : stats.connectedAtMs;
      if (uint32_t(nowMs - refMs) >= kImuStaleMs) {
        ++stats.staleTimeouts;
        markFault(nowMs);
      }
      return false;
    }

    uint8_t buf[12] = {};
    if (!readImuRegs(bus, addr, kLsm6dsRegOutXG, buf, sizeof(buf))) {
      markFault(nowMs);
      return false;
    }

    const int16_t rgx = int16_t(uint16_t(buf[0]) | (uint16_t(buf[1]) << 8));
    const int16_t rgy = int16_t(uint16_t(buf[2]) | (uint16_t(buf[3]) << 8));
    const int16_t rgz = int16_t(uint16_t(buf[4]) | (uint16_t(buf[5]) << 8));
    const int16_t rax = int16_t(uint16_t(buf[6]) | (uint16_t(buf[7]) << 8));
    const int16_t ray = int16_t(uint16_t(buf[8]) | (uint16_t(buf[9]) << 8));
    const int16_t raz = int16_t(uint16_t(buf[10]) | (uint16_t(buf[11]) << 8));

    const float gx = float(rgx) * kGyroScale500DpsPerLsb;
    const float gy = float(rgy) * kGyroScale500DpsPerLsb;
    const float gz = float(rgz) * kGyroScale500DpsPerLsb;
    const float ax = float(rax) * kAccelScale4gPerLsb;
    const float ay = float(ray) * kAccelScale4gPerLsb;
    const float az = float(raz) * kAccelScale4gPerLsb;
    const float spin = std::sqrt(gx * gx + gy * gy + gz * gz);

    if (!std::isfinite(ax) || !std::isfinite(ay) || !std::isfinite(az) ||
        !std::isfinite(gx) || !std::isfinite(gy) || !std::isfinite(gz) ||
        !std::isfinite(spin) ||
        std::fabs(ax) > kMaxValidAccelG || std::fabs(ay) > kMaxValidAccelG ||
        std::fabs(az) > kMaxValidAccelG ||
        std::fabs(gx) > kMaxValidGyroDps || std::fabs(gy) > kMaxValidGyroDps ||
        std::fabs(gz) > kMaxValidGyroDps) {
      markFault(nowMs);
      return false;
    }

    sample.rawAx = rax;
    sample.rawAy = ray;
    sample.rawAz = raz;
    sample.rawGx = rgx;
    sample.rawGy = rgy;
    sample.rawGz = rgz;
    sample.ax = ax;
    sample.ay = ay;
    sample.az = az;
    sample.gx = gx;
    sample.gy = gy;
    sample.gz = gz;
    sample.spin = spin;
    sample.valid = true;
    sample.lastSampleMs = nowMs;

    ++stats.samples;
    if (!stats.hasObservedRanges) {
      stats.hasObservedRanges = true;
      stats.axMin = stats.axMax = ax;
      stats.ayMin = stats.ayMax = ay;
      stats.azMin = stats.azMax = az;
      stats.gxMaxAbs = std::fabs(gx);
      stats.gyMaxAbs = std::fabs(gy);
      stats.gzMaxAbs = std::fabs(gz);
      stats.spinMax = spin;
    } else {
      stats.axMin = std::min(stats.axMin, ax);
      stats.axMax = std::max(stats.axMax, ax);
      stats.ayMin = std::min(stats.ayMin, ay);
      stats.ayMax = std::max(stats.ayMax, ay);
      stats.azMin = std::min(stats.azMin, az);
      stats.azMax = std::max(stats.azMax, az);
      stats.gxMaxAbs = std::max(stats.gxMaxAbs, std::fabs(gx));
      stats.gyMaxAbs = std::max(stats.gyMaxAbs, std::fabs(gy));
      stats.gzMaxAbs = std::max(stats.gzMaxAbs, std::fabs(gz));
      stats.spinMax = std::max(stats.spinMax, spin);
    }
    return true;
  }

  bool poll(I2cBus& bus, uint32_t nowMs) {
    if (!stats.connected) {
      if (!ensureReady(bus, nowMs)) return false;
    }
    return readSample(bus, nowMs);
  }

  bool isMotionValid(uint32_t nowMs) const {
    return stats.connected && sample.valid &&
           uint32_t(nowMs - sample.lastSampleMs) < kImuStaleMs;
  }

  int32_t ageMs(uint32_t nowMs) const {
    if (stats.samples == 0) return -1;
    const uint32_t age = uint32_t(nowMs - sample.lastSampleMs);
    return age > 0x7FFFFFFFu ? 0x7FFFFFFF : int32_t(age);
  }

  // Rotate raw IMU planar axes (ax, ay) / (gx, gy) by axisRotation (0/90/180/270 deg)
  // so loose STEMMA QT breakout mounting matches the dual/single OLED orientation.
  void rotatedPlanar(float x, float y, float& outX, float& outY) const {
    switch (axisRotation) {
      case ImuAxisRotation::Deg0: outX = x; outY = y; break;
      case ImuAxisRotation::Deg90: outX = -y; outY = x; break;
      case ImuAxisRotation::Deg180: outX = -x; outY = -y; break;
      case ImuAxisRotation::Deg270: outX = y; outY = -x; break;
    }
  }

  // Screen-space gravity down vector for GravityWater (screen +X right, +Y down).
  // Default Deg0 assumes Adafruit #4503 upright: +X right, +Y up, +Z toward viewer.
  void screenDown(float& outGx, float& outGy) const {
    float mx = 0.0f, my = 0.0f;
    rotatedPlanar(sample.ax, sample.ay, mx, my);
    outGx = -mx;
    outGy = my;
  }

  void mappedMotion(float& outAx,
                    float& outAy,
                    float& outAz,
                    float& outGx,
                    float& outGy,
                    float& outGz,
                    float& outSpin) const {
    rotatedPlanar(sample.ax, sample.ay, outAx, outAy);
    outAz = sample.az;
    rotatedPlanar(sample.gx, sample.gy, outGx, outGy);
    outGz = sample.gz;
    outSpin = sample.spin;
  }

 private:
  bool configureSensor(I2cBus& bus) const {
    if (!discovery.hasSelected || discovery.selected.whoAmI != kLsm6ds3trcWhoAmI) return false;
    if (!selectActiveLocation(bus)) return false;

    const uint8_t addr = discovery.selected.addr;
    uint8_t who = 0;
    if (!readImuRegs(bus, addr, kLsm6dsRegWhoAmI, &who, 1) || who != kLsm6ds3trcWhoAmI) {
      return false;
    }

    if (!writeImuReg(bus, addr, kLsm6dsRegCtrl3C, kCtrl3CSwReset)) return false;
    bool resetDone = false;
    for (uint8_t pollIdx = 0; pollIdx < kImuResetMaxPolls; ++pollIdx) {
      bus.delayMs(1);
      uint8_t ctrl3 = 0;
      if (!readImuRegs(bus, addr, kLsm6dsRegCtrl3C, &ctrl3, 1)) return false;
      if ((ctrl3 & kCtrl3CSwReset) == 0) {
        resetDone = true;
        break;
      }
    }
    if (!resetDone) return false;

    if (!readImuRegs(bus, addr, kLsm6dsRegWhoAmI, &who, 1) || who != kLsm6ds3trcWhoAmI) {
      return false;
    }

    return writeAndVerifyImuReg(bus, addr, kLsm6dsRegCtrl3C, kCtrl3CBduIfInc, 0x45) &&
           writeAndVerifyImuReg(bus, addr, kLsm6dsRegCtrl1Xl, kCtrl1Xl4g104Hz, 0xFC) &&
           writeAndVerifyImuReg(bus, addr, kLsm6dsRegCtrl2G, kCtrl2G500Dps104Hz, 0xFE);
  }

  void clearSample() {
    sample = ImuSample{};
  }

  void markFault(uint32_t nowMs) {
    ++stats.errors;
    stats.connected = false;
    stats.lastAttemptMs = nowMs;
    discovery.hasSelected = false;
    clearSample();
  }
};

}  // namespace xiao_qwiic
