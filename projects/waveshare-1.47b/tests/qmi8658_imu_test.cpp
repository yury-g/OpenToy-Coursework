// SPDX-License-Identifier: MIT
#include "BoardAxes.h"
#include "Qmi8658Adapter.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

using namespace ws147b;

namespace {

struct FakeBus {
  struct Device {
    bool present = false;
    std::map<uint8_t, uint8_t> regs;
    bool resetSeen = false;
    int resetPolls = 0;
    bool corruptCtrl2 = false;
  };
  std::map<uint8_t, Device> devs;
  std::vector<std::pair<uint8_t, uint8_t>> writes;
  bool failReads = false;

  void delayMs(uint32_t) {}

  bool readReg(uint8_t addr, uint8_t reg, uint8_t* out, size_t n) {
    if (failReads) return false;
    auto it = devs.find(addr);
    if (it == devs.end() || !it->second.present) return false;
    auto& d = it->second;
    for (size_t i = 0; i < n; ++i) {
      const uint8_t r = uint8_t(reg + i);
      if (r == touch169::qmi8658::kRegRstResult && d.resetSeen) {
        ++d.resetPolls;
        out[i] = touch169::qmi8658::kRstResultDone;
      } else {
        auto rit = d.regs.find(r);
        out[i] = (rit != d.regs.end()) ? rit->second : 0x00;
      }
    }
    return true;
  }

  bool writeReg(uint8_t addr, uint8_t reg, uint8_t val) {
    auto it = devs.find(addr);
    if (it == devs.end() || !it->second.present) return false;
    writes.push_back({reg, val});
    auto& d = it->second;
    if (reg == touch169::qmi8658::kRegReset && val == touch169::qmi8658::kResetCmd) {
      d.resetSeen = true;
      return true;
    }
    d.regs[reg] = (d.corruptCtrl2 && reg == touch169::qmi8658::kRegCtrl2) ? 0x00 : val;
    return true;
  }
};

void putLe16(uint8_t* dst, int16_t v) {
  const uint16_t u = static_cast<uint16_t>(v);
  dst[0] = uint8_t(u & 0xffu);
  dst[1] = uint8_t((u >> 8) & 0xffu);
}

bool near(float a, float b, float eps = 1e-4f) {
  return std::fabs(a - b) <= eps;
}

void testWrongIdZeroWriteAndFallbackProbe() {
  FakeBus bus;
  bus.devs[0x6b].present = true;
  bus.devs[0x6b].regs[touch169::qmi8658::kRegWhoAmI] = 0x6A;  // Wrong chip ID (e.g. LSM6DS3TR-C).
  bus.devs[0x6a].present = false;

  Qmi8658Adapter imu;
  assert(!imu.probe(bus, 100));
  assert(!imu.state.present);
  assert(imu.wrongChipSeen && imu.seenAddr == 0x6b && imu.seenWhoAmI == 0x6a);
  assert(bus.writes.empty());  // Zero writes to wrong-ID device!

  // Now put valid QMI8658 (WHO_AM_I=0x05) at 0x6a.
  bus.devs[0x6a].present = true;
  bus.devs[0x6a].regs[touch169::qmi8658::kRegWhoAmI] = touch169::qmi8658::kExpectedWhoAmI;
  bus.devs[0x6a].regs[touch169::qmi8658::kRegRevision] = 0x7c;
  assert(imu.probe(bus, 2500));
  assert(imu.state.present && imu.state.address == 0x6a);
  assert(!imu.wrongChipSeen);
}

void testStaleErrorDisconnectAndRetry() {
  FakeBus bus;
  bus.devs[0x6b].present = true;
  bus.devs[0x6b].regs[touch169::qmi8658::kRegWhoAmI] = touch169::qmi8658::kExpectedWhoAmI;
  Qmi8658Adapter imu;
  assert(imu.probe(bus, 100));
  assert(!imu.isMotionValid(100));

  // Publish coherent sample.
  bus.devs[0x6b].regs[touch169::qmi8658::kRegStatus0] = 0x03;
  uint8_t pkt[12] = {};
  putLe16(pkt + 0, 8192);    // +1.0 g
  putLe16(pkt + 2, -4096);   // -0.5 g
  putLe16(pkt + 4, 0);
  putLe16(pkt + 6, 3200);    // +50 dps
  putLe16(pkt + 8, -3200);   // -50 dps
  putLe16(pkt + 10, 0);
  for (int i = 0; i < 12; ++i) {
    bus.devs[0x6b].regs[uint8_t(touch169::qmi8658::kRegAxL + i)] = pkt[i];
  }
  assert(imu.poll(bus, 120));
  assert(imu.isMotionValid(120));
  assert(imu.hasObservedRanges && near(imu.axMax, 1.0f));

  // Become stale after 200 ms without new data-ready sample.
  bus.devs[0x6b].regs[touch169::qmi8658::kRegStatus0] = 0x00;
  assert(!imu.poll(bus, 320));
  assert(!imu.isMotionValid(320));
  assert(imu.staleTimeouts == 1);

  // Repeated read errors disconnect after threshold and recover when device returns.
  bus.failReads = true;
  for (unsigned i = 0; i < touch169::qmi8658::kMaxConsecutiveErrors; ++i) {
    assert(!imu.poll(bus, 400 + i * 20));
  }
  assert(!imu.state.present);
  assert(imu.state.errors == touch169::qmi8658::kMaxConsecutiveErrors);

  bus.failReads = false;
  // Retry bounded by kRetryIntervalMs (2000 ms from lastProbeMs=100 -> >=2100).
  assert(!imu.poll(bus, 2500));  // Re-probes and configures at 2500 (probe returns false from poll, sets present=true).
  assert(imu.state.present);
}

void testLandscapeAxesAndOrientationFlip() {
  float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0;
  // Rot1 + Deg0: mapped = (rawAy, -rawAx)
  board_axes::mapLandscapeMotion(-1.0f, 0.25f, 0.0f, 10.0f, 20.0f, 0.0f,
                                 ImuAxisRotation::Deg0, DisplayOrientation::Rot1,
                                 ax, ay, az, gx, gy, gz);
  assert(near(ax, 0.25f) && near(ay, 1.0f));

  // Rot1 + Deg90: (-y, x) -> (-1.0, 0.25)
  board_axes::mapLandscapeMotion(-1.0f, 0.25f, 0.0f, 10.0f, 20.0f, 0.0f,
                                 ImuAxisRotation::Deg90, DisplayOrientation::Rot1,
                                 ax, ay, az, gx, gy, gz);
  assert(near(ax, -1.0f) && near(ay, 0.25f));

  // Rot3 flips 180 degrees relative to Rot1 so water falls toward physical down.
  board_axes::mapLandscapeMotion(-1.0f, 0.25f, 0.0f, 10.0f, 20.0f, 0.0f,
                                 ImuAxisRotation::Deg0, DisplayOrientation::Rot3,
                                 ax, ay, az, gx, gy, gz);
  assert(near(ax, -0.25f) && near(ay, -1.0f));
}

}  // namespace

int main() {
  testWrongIdZeroWriteAndFallbackProbe();
  testStaleErrorDisconnectAndRetry();
  testLandscapeAxesAndOrientationFlip();
  std::puts("PASS waveshare-1.47b QMI8658 adapter, wrong-ID zero-write, stale/disconnect recovery, and landscape axis rotations");
  return 0;
}
