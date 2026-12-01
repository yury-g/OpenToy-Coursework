// SPDX-License-Identifier: MIT
#include "I2cMuxOled.h"
#include "Lsm6ds3trcImu.h"
#include "SeesawGamepad.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xiao_qwiic;

namespace {

struct FakeLsm6dsDevice {
  bool present = false;
  uint8_t whoAmI = kLsm6ds3trcWhoAmI;  // 0x6A
  uint8_t regs[256] = {};
  uint32_t writes = 0;
  uint32_t resetWrites = 0;
  bool stuckInReset = false;
  uint8_t resetPollsLeft = 0;
  bool corruptCtrlReadback = false;
  uint8_t corruptReg = 0;
  uint8_t statusReg = 0x03;  // XLDA | GDA
  int16_t rawGx = 0, rawGy = 0, rawGz = 0;
  int16_t rawAx = 0, rawAy = 0, rawAz = 8197;  // ~1.000g at 0.000122
  bool failNextStatusRead = false;
  bool failNextBurstRead = false;
};

class FakeImuBus : public I2cBus {
 public:
  bool muxPresent[8] = {};
  uint8_t muxMask[8] = {};
  bool oledPresent[8][8][2] = {};
  bool nackOnMuxWrite[8] = {};

  FakeLsm6dsDevice rootImu[2];       // [0]=0x6A, [1]=0x6B
  FakeLsm6dsDevice chanImu[8][8][2]; // [m][ch][0=0x6A, 1=0x6B]

  uint8_t pendingReg = 0;
  uint8_t pendingAddr = 0;
  bool hasPendingReg = false;
  uint32_t currentClockHz = 0;
  uint32_t totalDelayMs = 0;
  int probeCountAt6A = 0;
  int probeCountAt6B = 0;

  bool setClock(uint32_t hz) override {
    currentClockHz = hz;
    return true;
  }

  void delayMs(uint32_t ms) override { totalDelayMs += ms; }
  void delayUs(uint32_t) override {}

  FakeLsm6dsDevice* activeImu(uint8_t addr, bool* collision = nullptr) {
    if (collision) *collision = false;
    if (addr != 0x6A && addr != 0x6B) return nullptr;
    const int idx = (addr == 0x6A) ? 0 : 1;
    FakeLsm6dsDevice* found = nullptr;
    if (rootImu[idx].present) {
      found = &rootImu[idx];
    }
    for (int m = 0; m < 8; ++m) {
      if (!muxPresent[m]) continue;
      for (int ch = 0; ch < 8; ++ch) {
        if ((muxMask[m] & (1u << ch)) && chanImu[m][ch][idx].present) {
          if (found != nullptr && found != &chanImu[m][ch][idx]) {
            if (collision) *collision = true;
          }
          found = &chanImu[m][ch][idx];
        }
      }
    }
    return found;
  }

  bool oledAckActive(uint8_t addr) const {
    if (addr != 0x3C && addr != 0x3D) return false;
    const int idx = (addr == 0x3C) ? 0 : 1;
    for (int m = 0; m < 8; ++m) {
      if (!muxPresent[m]) continue;
      for (int ch = 0; ch < 8; ++ch) {
        if ((muxMask[m] & (1u << ch)) && oledPresent[m][ch][idx]) return true;
      }
    }
    return false;
  }

  bool probe(uint8_t addr) override {
    if (addr == 0x6A) ++probeCountAt6A;
    if (addr == 0x6B) ++probeCountAt6B;
    if (addr >= 0x70 && addr <= 0x77) return muxPresent[addr - 0x70];
    if (addr == 0x3C || addr == 0x3D) return oledAckActive(addr);
    if (addr == 0x6A || addr == 0x6B) return activeImu(addr) != nullptr;
    return false;
  }

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    if (addr >= 0x70 && addr <= 0x77) {
      const int idx = addr - 0x70;
      if (muxPresent[idx] && !nackOnMuxWrite[idx] && len == 1) {
        muxMask[idx] = data[0];
        return true;
      }
      return false;
    }
    if (addr == 0x3C || addr == 0x3D) return oledAckActive(addr);
    if (addr == 0x6A || addr == 0x6B) {
      bool collision = false;
      FakeLsm6dsDevice* dev = activeImu(addr, &collision);
      if (!dev || collision || len == 0) return false;
      if (len == 1) {
        pendingAddr = addr;
        pendingReg = data[0];
        hasPendingReg = true;
        return true;
      }
      hasPendingReg = false;
      const uint8_t reg = data[0];
      for (size_t i = 1; i < len; ++i) {
        const uint8_t r = uint8_t(reg + i - 1);
        const uint8_t val = data[i];
        ++dev->writes;
        if (r == kLsm6dsRegCtrl3C && (val & kCtrl3CSwReset)) {
          ++dev->resetWrites;
          std::memset(dev->regs, 0, sizeof(dev->regs));
          dev->regs[kLsm6dsRegCtrl3C] = 0x04;  // IF_INC default
          if (dev->stuckInReset) {
            dev->regs[kLsm6dsRegCtrl3C] |= kCtrl3CSwReset;
          } else if (dev->resetPollsLeft > 0) {
            dev->regs[kLsm6dsRegCtrl3C] |= kCtrl3CSwReset;
          }
        } else if (dev->corruptCtrlReadback && r == dev->corruptReg) {
          dev->regs[r] = uint8_t(val ^ 0xFFu);
        } else {
          dev->regs[r] = val;
        }
      }
      return true;
    }
    return false;
  }

  bool read(uint8_t addr, uint8_t* data, size_t len) override {
    if (!hasPendingReg || pendingAddr != addr || !data || len == 0) return false;
    hasPendingReg = false;
    bool collision = false;
    FakeLsm6dsDevice* dev = activeImu(addr, &collision);
    if (!dev || collision) return false;

    const bool autoInc = (dev->regs[kLsm6dsRegCtrl3C] & 0x04u) != 0;
    if (pendingReg == kLsm6dsRegWhoAmI && len == 1) {
      data[0] = dev->whoAmI;
      return true;
    }
    if (pendingReg == kLsm6dsRegCtrl3C && len == 1) {
      if (dev->resetPollsLeft > 0 && !dev->stuckInReset) {
        --dev->resetPollsLeft;
        if (dev->resetPollsLeft == 0) {
          dev->regs[kLsm6dsRegCtrl3C] &= uint8_t(~kCtrl3CSwReset);
        }
      }
      data[0] = dev->regs[kLsm6dsRegCtrl3C];
      return true;
    }
    if (pendingReg == kLsm6dsRegStatus && len == 1) {
      if (dev->failNextStatusRead) {
        dev->failNextStatusRead = false;
        return false;
      }
      data[0] = dev->statusReg;
      return true;
    }
    if (pendingReg == kLsm6dsRegOutXG && len == 12) {
      if (dev->failNextBurstRead) {
        dev->failNextBurstRead = false;
        return false;
      }
      if (!autoInc) {
        std::memset(data, 0, len);
        return true;
      }
      const int16_t vals[6] = {dev->rawGx, dev->rawGy, dev->rawGz,
                               dev->rawAx, dev->rawAy, dev->rawAz};
      for (int i = 0; i < 6; ++i) {
        data[i * 2] = uint8_t(uint16_t(vals[i]) & 0xFFu);
        data[i * 2 + 1] = uint8_t(uint16_t(vals[i]) >> 8);
      }
      return true;
    }
    for (size_t i = 0; i < len; ++i) {
      const uint8_t r = autoInc ? uint8_t(pendingReg + i) : pendingReg;
      data[i] = dev->regs[r];
    }
    return true;
  }
};

void testWrongWhoAmIRejectedWithZeroWrites() {
  // Original LSM6DS3 has WHO_AM_I = 0x69 (NOT 0x6A LSM6DS3TR-C). Must reject without reset/config writes!
  {
    FakeImuBus bus;
    bus.muxPresent[0] = true;
    bus.rootImu[0].present = true;
    bus.rootImu[0].whoAmI = 0x69;

    Lsm6ds3trcImuController imu;
    assert(!imu.poll(bus, 100));
    assert(imu.discovery.status == ImuDiscoveryStatus::WrongChip);
    assert(imu.discovery.seenWhoAmI == 0x69);
    assert(imu.discovery.seenAddr == 0x6A);
    assert(!imu.stats.connected);
    assert(!imu.isMotionValid(100));
    assert(bus.rootImu[0].writes == 0);
    assert(bus.rootImu[0].resetWrites == 0);
  }

  // Wrong chip on mux channel at 0x6B (e.g., 0x6C LSM6DSO) also gets zero writes.
  {
    FakeImuBus bus;
    bus.muxPresent[0] = true;
    bus.chanImu[0][4][1].present = true;
    bus.chanImu[0][4][1].whoAmI = 0x6C;

    Lsm6ds3trcImuController imu;
    assert(!imu.poll(bus, 100));
    assert(imu.discovery.status == ImuDiscoveryStatus::WrongChip);
    assert(imu.discovery.seenWhoAmI == 0x6C);
    assert(imu.discovery.seenAddr == 0x6B);
    assert(bus.chanImu[0][4][1].writes == 0);
    assert(bus.chanImu[0][4][1].resetWrites == 0);
  }
}

void testRootDeduplicationAndMuxChannelDiscovery() {
  // Root IMU at 0x6A with stale open mux channels: cleared before probe, probed once at 0x6A.
  {
    FakeImuBus bus;
    bus.muxPresent[0] = true;
    bus.muxMask[0] = 0xFF;
    bus.rootImu[0].present = true;
    bus.rootImu[0].resetPollsLeft = 2;

    Lsm6ds3trcImuController imu;
    assert(imu.poll(bus, 100));
    assert(imu.discovery.status == ImuDiscoveryStatus::UniqueImu);
    assert(imu.discovery.selected.location == ImuLocation::Root);
    assert(imu.discovery.selected.addr == 0x6A);
    assert(imu.discovery.selected.whoAmI == 0x6A);
    assert(imu.stats.connected);
    assert(imu.isMotionValid(100));
    assert(bus.probeCountAt6A == 1);
    assert(bus.probeCountAt6B == 1);
    assert(bus.rootImu[0].resetWrites == 1);
    assert(bus.rootImu[0].regs[kLsm6dsRegCtrl3C] == 0x44);
    assert(bus.rootImu[0].regs[kLsm6dsRegCtrl1Xl] == 0x48);
    assert(bus.rootImu[0].regs[kLsm6dsRegCtrl2G] == 0x44);
  }

  // Mux channel 6 IMU at 0x6B: isolated scan selects channel 6 cleanly.
  {
    FakeImuBus bus;
    bus.muxPresent[0] = true;
    bus.chanImu[0][6][1].present = true;

    Lsm6ds3trcImuController imu;
    assert(imu.poll(bus, 200));
    assert(imu.discovery.status == ImuDiscoveryStatus::UniqueImu);
    assert(imu.discovery.selected.location == ImuLocation::MuxChannel);
    assert(imu.discovery.selected.muxAddr == 0x70);
    assert(imu.discovery.selected.channel == 6);
    assert(imu.discovery.selected.addr == 0x6B);
    assert(bus.muxMask[0] == (1u << 6));
  }
}

void testAmbiguityAndMuxIsolationFailureRejected() {
  // Two valid 0x6A IMUs on different mux channels -> AmbiguousImu, zero config writes.
  {
    FakeImuBus bus;
    bus.muxPresent[0] = true;
    bus.chanImu[0][1][0].present = true;
    bus.chanImu[0][4][0].present = true;

    Lsm6ds3trcImuController imu;
    assert(!imu.poll(bus, 100));
    assert(imu.discovery.status == ImuDiscoveryStatus::AmbiguousImu);
    assert(imu.discovery.totalCandidates == 2);
    assert(!imu.stats.connected);
    assert(bus.chanImu[0][1][0].writes == 0);
    assert(bus.chanImu[0][4][0].writes == 0);
  }

  // Second mux NACKs isolation -> BusError even if first mux had a valid IMU.
  {
    FakeImuBus bus;
    bus.muxPresent[0] = true;
    bus.muxPresent[1] = true;
    bus.nackOnMuxWrite[1] = true;
    bus.chanImu[0][2][0].present = true;

    Lsm6ds3trcImuController imu;
    assert(!imu.poll(bus, 100));
    assert(imu.discovery.status == ImuDiscoveryStatus::BusError);
    assert(!imu.stats.connected);
    assert(bus.chanImu[0][2][0].writes == 0);
  }
}

void testResetTimeoutAndRegisterReadbackCheck() {
  // Stuck reset poll must terminate in <= kImuResetMaxPolls ms and refuse connection.
  {
    FakeImuBus bus;
    bus.muxPresent[0] = true;
    bus.chanImu[0][2][0].present = true;
    bus.chanImu[0][2][0].stuckInReset = true;

    Lsm6ds3trcImuController imu;
    assert(!imu.poll(bus, 100));
    assert(!imu.stats.connected);
    assert(imu.stats.errors == 1);
    assert(bus.totalDelayMs == kImuResetMaxPolls);
  }

  // Register readback mismatch on CTRL1_XL must reject configuration.
  {
    FakeImuBus bus;
    bus.muxPresent[0] = true;
    bus.chanImu[0][2][0].present = true;
    bus.chanImu[0][2][0].corruptCtrlReadback = true;
    bus.chanImu[0][2][0].corruptReg = kLsm6dsRegCtrl1Xl;

    Lsm6ds3trcImuController imu;
    assert(!imu.poll(bus, 100));
    assert(!imu.stats.connected);
    assert(imu.stats.errors == 1);
  }
}

void testCoherentUnitsDataReadyStaleTimeoutFaultAndRecovery() {
  FakeImuBus bus;
  bus.muxPresent[0] = true;
  bus.chanImu[0][2][0].present = true;
  bus.chanImu[0][2][0].rawGx = 1000;   // 17.50 dps
  bus.chanImu[0][2][0].rawGy = -2000;  // -35.00 dps
  bus.chanImu[0][2][0].rawGz = 4000;   // 70.00 dps
  bus.chanImu[0][2][0].rawAx = -4098;  // -0.499956 g
  bus.chanImu[0][2][0].rawAy = 8197;   // 1.000034 g
  bus.chanImu[0][2][0].rawAz = 0;

  Lsm6ds3trcImuController imu;
  assert(imu.poll(bus, 1000));
  assert(imu.stats.samples == 1);
  assert(imu.isMotionValid(1000));
  assert(std::fabs(imu.sample.gx - 17.50f) < 0.01f);
  assert(std::fabs(imu.sample.gy + 35.00f) < 0.01f);
  assert(std::fabs(imu.sample.gz - 70.00f) < 0.01f);
  assert(std::fabs(imu.sample.ax + 0.50f) < 0.002f);
  assert(std::fabs(imu.sample.ay - 1.00f) < 0.002f);
  assert(imu.stats.hasObservedRanges);

  // Status not ready before stale limit -> preserves previous fresh sample until 250ms.
  bus.chanImu[0][2][0].statusReg = 0x01;  // Gyro not ready
  assert(!imu.poll(bus, 1150));
  assert(imu.stats.connected);
  assert(imu.isMotionValid(1150));
  assert(imu.ageMs(1150) == 150);

  // >= 250ms with sensor stuck (DRDY never asserted) -> invalidates motion, marks fault, triggers 1s cooldown!
  assert(!imu.poll(bus, 1250));
  assert(!imu.stats.connected);
  assert(!imu.isMotionValid(1250));
  assert(imu.stats.staleTimeouts == 1);
  assert(imu.stats.errors == 1);

  // Within 1s retry cooldown, must NOT re-probe.
  const int probesBefore = bus.probeCountAt6A;
  assert(!imu.poll(bus, 1500));
  assert(bus.probeCountAt6A == probesBefore);

  // Restore DRDY and advance past 1s retry -> recovers cleanly!
  bus.chanImu[0][2][0].statusReg = 0x03;
  assert(imu.poll(bus, 2300));
  assert(imu.stats.connected);
  assert(imu.isMotionValid(2300));
  assert(imu.stats.samples == 2);

  // Floating 0xFF status register -> rejected as bus fault, clears sample.
  bus.chanImu[0][2][0].statusReg = 0xFF;
  assert(!imu.poll(bus, 2350));
  assert(!imu.stats.connected);
  assert(!imu.isMotionValid(2350));
  bus.chanImu[0][2][0].statusReg = 0x03;
  assert(imu.poll(bus, 3400));

  // Out-of-range raw accel (> 4.1g impossible for int16 * 0.000122 = 3.997, so test burst read fault instead).
  bus.chanImu[0][2][0].failNextBurstRead = true;
  assert(!imu.poll(bus, 3450));
  assert(!imu.stats.connected);
  assert(!imu.isMotionValid(3450));
  assert(imu.poll(bus, 4500));
  assert(imu.stats.connected);
}

void testAxisRotations0_90_180_270() {
  Lsm6ds3trcImuController imu;
  imu.sample.ax = 0.25f;
  imu.sample.ay = 0.75f;
  imu.sample.az = 0.50f;
  imu.sample.gx = 10.0f;
  imu.sample.gy = 20.0f;
  imu.sample.gz = 30.0f;
  imu.sample.spin = 37.4f;

  float dx = 0, dy = 0;
  imu.setAxisRotation(ImuAxisRotation::Deg0);
  imu.screenDown(dx, dy);
  assert(std::fabs(dx - (-0.25f)) < 1e-5f && std::fabs(dy - 0.75f) < 1e-5f);

  imu.setAxisRotation(ImuAxisRotation::Deg90);
  imu.screenDown(dx, dy);
  // mx = -ay = -0.75, my = ax = 0.25 => down = (-mx, my) = (0.75, 0.25)
  assert(std::fabs(dx - 0.75f) < 1e-5f && std::fabs(dy - 0.25f) < 1e-5f);

  imu.setAxisRotation(ImuAxisRotation::Deg180);
  imu.screenDown(dx, dy);
  // mx = -ax = -0.25, my = -ay = -0.75 => down = (0.25, -0.75)
  assert(std::fabs(dx - 0.25f) < 1e-5f && std::fabs(dy - (-0.75f)) < 1e-5f);

  imu.setAxisRotation(ImuAxisRotation::Deg270);
  imu.screenDown(dx, dy);
  // mx = ay = 0.75, my = -ax = -0.25 => down = (-0.75, -0.25)
  assert(std::fabs(dx - (-0.75f)) < 1e-5f && std::fabs(dy - (-0.25f)) < 1e-5f);
}

}  // namespace

int main() {
  testWrongWhoAmIRejectedWithZeroWrites();
  testRootDeduplicationAndMuxChannelDiscovery();
  testAmbiguityAndMuxIsolationFailureRejected();
  testResetTimeoutAndRegisterReadbackCheck();
  testCoherentUnitsDataReadyStaleTimeoutFaultAndRecovery();
  testAxisRotations0_90_180_270();
  std::puts("PASS LSM6DS3TR-C WHO_AM_I 0x6A qualification, zero-write wrong-chip rejection, root/mux discovery, readback, data-ready/stale timeout, recovery, and axis rotations");
  return 0;
}
