// SPDX-License-Identifier: MIT
#include "I2cMuxOled.h"
#include "Scene.h"
#include "SeesawGamepad.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xiao_qwiic;

namespace {

struct BusOp {
  enum Kind { SetClock, Probe, Write, Read } kind;
  uint8_t addr = 0;
  uint32_t clockHz = 0;
  std::vector<uint8_t> data;
  bool ok = true;
};

struct FakeSeesawDevice {
  bool present = false;
  uint8_t hwId = 0x88;  // ATtiny1616 seesaw
  uint32_t version = (uint32_t(5743) << 16) | 0x2026u;
  uint16_t rawX = 512;
  uint16_t rawY = 512;
  uint32_t pressedButtons = 0;  // Active-high logical pressed bits (converted to active-low in GPIO_BULK).
  uint32_t dirClrWrites = 0;
  uint32_t pullEnWrites = 0;
  uint32_t bulkSetWrites = 0;
  uint32_t swResetWrites = 0;
  uint32_t lastPullupMask = 0;
  bool failNextHwIdRead = false;
  bool failNextVersionRead = false;
  bool failNextConfigWrite = false;
  bool failNextAdcXRead = false;
  bool failNextAdcYRead = false;
  bool failNextGpioRead = false;
  bool shortNextRead = false;
};

class FakeSharedBus : public I2cBus {
 public:
  bool muxPresent[8] = {};
  uint8_t muxMask[8] = {};
  bool oledPresent[8][8][2] = {};
  bool nackOnMuxWrite[8] = {};

  // Root gamepad (at 0x50 on MAIN, visible regardless of muxMask if rootDevice.present is true).
  FakeSeesawDevice rootPad;
  // Downstream devices at 0x50 behind mux [m][ch].
  FakeSeesawDevice chanPad[8][8];

  uint8_t pendingAddr = 0;
  uint8_t pendingRegHigh = 0;
  uint8_t pendingRegLow = 0;
  bool hasPendingReg = false;
  uint32_t currentClockHz = 0;
  uint32_t totalDelayUs = 0;
  std::vector<BusOp> ops;

  bool setClock(uint32_t hz) override {
    currentClockHz = hz;
    ops.push_back({BusOp::SetClock, 0, hz, {}, true});
    return true;
  }

  void delayMs(uint32_t) override {}
  void delayUs(uint32_t us) override { totalDelayUs += us; }

  FakeSeesawDevice* active0x50Device(bool* collision = nullptr) {
    if (collision) *collision = false;
    FakeSeesawDevice* found = nullptr;
    if (rootPad.present) {
      found = &rootPad;
    }
    for (int m = 0; m < 8; ++m) {
      if (!muxPresent[m]) continue;
      for (int ch = 0; ch < 8; ++ch) {
        if ((muxMask[m] & (1u << ch)) && chanPad[m][ch].present) {
          if (found != nullptr && found != &chanPad[m][ch]) {
            if (collision) *collision = true;
          }
          found = &chanPad[m][ch];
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
        if ((muxMask[m] & (1u << ch)) && oledPresent[m][ch][idx]) {
          return true;
        }
      }
    }
    return false;
  }

  bool probe(uint8_t addr) override {
    bool ack = false;
    if (addr >= 0x70 && addr <= 0x77) {
      ack = muxPresent[addr - 0x70];
    } else if (addr == 0x3C || addr == 0x3D) {
      ack = oledAckActive(addr);
    } else if (addr == kGamepadAddr) {
      ack = active0x50Device() != nullptr;
    }
    ops.push_back({BusOp::Probe, addr, currentClockHz, {}, ack});
    return ack;
  }

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    std::vector<uint8_t> copy(data, data + len);
    bool ack = false;
    if (addr >= 0x70 && addr <= 0x77) {
      const int idx = addr - 0x70;
      if (muxPresent[idx] && !nackOnMuxWrite[idx] && len == 1) {
        muxMask[idx] = data[0];
        ack = true;
      }
    } else if (addr == 0x3C || addr == 0x3D) {
      ack = oledAckActive(addr);
    } else if (addr == kGamepadAddr) {
      bool collision = false;
      FakeSeesawDevice* dev = active0x50Device(&collision);
      if (dev && !collision && len >= 2) {
        if (len == 2) {
          pendingAddr = addr;
          pendingRegHigh = data[0];
          pendingRegLow = data[1];
          hasPendingReg = true;
          ack = true;
        } else {
          hasPendingReg = false;
          const uint8_t regHigh = data[0];
          const uint8_t regLow = data[1];
          if (regHigh == kSeesawStatusBase && regLow == 0x7F) {
            ++dev->swResetWrites;
            ack = true;
          } else if (regHigh == kSeesawGpioBase && len == 6) {
            if (dev->failNextConfigWrite) {
              dev->failNextConfigWrite = false;
              ack = false;
            } else {
              const uint32_t mask = (uint32_t(data[2]) << 24) | (uint32_t(data[3]) << 16) |
                                    (uint32_t(data[4]) << 8) | uint32_t(data[5]);
              dev->lastPullupMask = mask;
              if (regLow == kSeesawGpioDirClrBulk) ++dev->dirClrWrites;
              else if (regLow == kSeesawGpioPullEnSet) ++dev->pullEnWrites;
              else if (regLow == kSeesawGpioBulkSet) ++dev->bulkSetWrites;
              ack = true;
            }
          }
        }
      }
    }
    ops.push_back({BusOp::Write, addr, currentClockHz, copy, ack});
    return ack;
  }

  bool read(uint8_t addr, uint8_t* data, size_t len) override {
    std::vector<uint8_t> out(len, 0);
    bool ok = false;
    if (addr == kGamepadAddr && hasPendingReg && pendingAddr == addr) {
      hasPendingReg = false;
      bool collision = false;
      FakeSeesawDevice* dev = active0x50Device(&collision);
      if (dev && !collision) {
        if (dev->shortNextRead) {
          dev->shortNextRead = false;
          ok = false;
        } else if (pendingRegHigh == kSeesawStatusBase && pendingRegLow == kSeesawStatusHwId && len == 1) {
          if (dev->failNextHwIdRead) {
            dev->failNextHwIdRead = false;
          } else {
            out[0] = dev->hwId;
            ok = true;
          }
        } else if (pendingRegHigh == kSeesawStatusBase && pendingRegLow == kSeesawStatusVersion && len == 4) {
          if (dev->failNextVersionRead) {
            dev->failNextVersionRead = false;
          } else {
            out[0] = uint8_t(dev->version >> 24);
            out[1] = uint8_t(dev->version >> 16);
            out[2] = uint8_t(dev->version >> 8);
            out[3] = uint8_t(dev->version);
            ok = true;
          }
        } else if (pendingRegHigh == kSeesawAdcBase &&
                   pendingRegLow == (kSeesawAdcChannelOffset + kSeesawAdcPinX) && len == 2) {
          if (dev->failNextAdcXRead) {
            dev->failNextAdcXRead = false;
          } else {
            out[0] = uint8_t(dev->rawX >> 8);
            out[1] = uint8_t(dev->rawX);
            ok = true;
          }
        } else if (pendingRegHigh == kSeesawAdcBase &&
                   pendingRegLow == (kSeesawAdcChannelOffset + kSeesawAdcPinY) && len == 2) {
          if (dev->failNextAdcYRead) {
            dev->failNextAdcYRead = false;
          } else {
            out[0] = uint8_t(dev->rawY >> 8);
            out[1] = uint8_t(dev->rawY);
            ok = true;
          }
        } else if (pendingRegHigh == kSeesawGpioBase && pendingRegLow == kSeesawGpioBulk && len == 4) {
          if (dev->failNextGpioRead) {
            dev->failNextGpioRead = false;
          } else {
            // Active-low hardware buttons: unpressed bits are 1, pressed bits are 0.
            const uint32_t gpioBulk = ~dev->pressedButtons;
            out[0] = uint8_t(gpioBulk >> 24);
            out[1] = uint8_t(gpioBulk >> 16);
            out[2] = uint8_t(gpioBulk >> 8);
            out[3] = uint8_t(gpioBulk);
            ok = true;
          }
        }
      }
    }
    if (ok && data && len > 0) {
      std::memcpy(data, out.data(), len);
    }
    ops.push_back({BusOp::Read, addr, currentClockHz, out, ok});
    return ok;
  }
};

void testRootGamepadDeduplicatedAndNoSwReset() {
  FakeSharedBus bus;
  bus.muxPresent[0] = true;
  bus.muxMask[0] = 0xFF;  // Stale open channels before discovery.
  bus.oledPresent[0][5][0] = true;
  bus.rootPad.present = true;  // Root device at 0x50 would appear on ALL channels if channels weren't cleared first.

  SeesawGamepadController pad;
  assert(pad.poll(bus, 100));
  assert(pad.discovery.status == GamepadDiscoveryStatus::UniqueGamepad);
  assert(pad.discovery.hasSelected);
  assert(pad.discovery.selected.location == GamepadLocation::Root);
  assert(pad.discovery.selected.addr == 0x50);
  assert(pad.discovery.selected.product == 5743);
  assert(pad.discovery.totalCandidates == 1);
  assert(pad.stats.connected);
  assert(pad.stats.samples == 1);
  assert(pad.isInputValid(100));

  // Verify mux channels were disabled before root probe, SWReset was never sent,
  // and pullups were configured with feather_face::buttonsMask.
  assert(bus.rootPad.swResetWrites == 0);
  assert(bus.rootPad.dirClrWrites == 1);
  assert(bus.rootPad.pullEnWrites == 1);
  assert(bus.rootPad.bulkSetWrites == 1);
  assert(bus.rootPad.lastPullupMask == feather_face::buttonsMask);

  // Verify 0x50 was probed ONLY ONCE (root), not 8 times across mux channels!
  int probesAt50 = 0;
  for (const auto& op : bus.ops) {
    if (op.kind == BusOp::Probe && op.addr == 0x50) ++probesAt50;
  }
  assert(probesAt50 == 1);
}

void testWrongProductAndNonSeesawRefusedWithoutButtonWrites() {
  // Case A: Seesaw device with wrong product ID (not 5743).
  {
    FakeSharedBus bus;
    bus.muxPresent[0] = true;
    bus.chanPad[0][2].present = true;
    bus.chanPad[0][2].hwId = 0x88;
    bus.chanPad[0][2].version = (uint32_t(5295) << 16) | 1u;

    SeesawGamepadController pad;
    assert(!pad.poll(bus, 100));
    assert(pad.discovery.status == GamepadDiscoveryStatus::WrongProduct);
    assert(pad.discovery.seenProduct == 5295);
    assert(!pad.discovery.hasSelected);
    assert(!pad.stats.connected);
    assert(!pad.isInputValid(100));
    assert(bus.chanPad[0][2].dirClrWrites == 0);
    assert(bus.chanPad[0][2].pullEnWrites == 0);
    assert(bus.chanPad[0][2].bulkSetWrites == 0);
    assert(bus.chanPad[0][2].swResetWrites == 0);
  }

  // Case B: Non-seesaw device at 0x50 on root (invalid HW_ID).
  {
    FakeSharedBus bus;
    bus.muxPresent[0] = true;
    bus.rootPad.present = true;
    bus.rootPad.hwId = 0x42;  // Not a seesaw HW ID.
    bus.rootPad.version = (uint32_t(5743) << 16);

    SeesawGamepadController pad;
    assert(!pad.poll(bus, 100));
    assert(pad.discovery.status == GamepadDiscoveryStatus::WrongProduct);
    assert(!pad.discovery.hasSelected);
    assert(!pad.stats.connected);
    assert(bus.rootPad.dirClrWrites == 0);
    assert(bus.rootPad.swResetWrites == 0);
  }
}

void testAmbiguityAndMuxIsolationFailureRejected() {
  // Case A: Two 5743 gamepads on different channels -> AmbiguousGamepad.
  {
    FakeSharedBus bus;
    bus.muxPresent[0] = true;
    bus.chanPad[0][1].present = true;
    bus.chanPad[0][4].present = true;

    SeesawGamepadController pad;
    assert(!pad.poll(bus, 100));
    assert(pad.discovery.status == GamepadDiscoveryStatus::AmbiguousGamepad);
    assert(pad.discovery.totalCandidates == 2);
    assert(!pad.discovery.hasSelected);
    assert(!pad.stats.connected);
    assert(bus.chanPad[0][1].dirClrWrites == 0);
    assert(bus.chanPad[0][4].dirClrWrites == 0);
  }

  // Case B: Second mux NACKs isolation -> BusError even if first mux had a 5743 gamepad.
  {
    FakeSharedBus bus;
    bus.muxPresent[0] = true;
    bus.muxPresent[1] = true;
    bus.nackOnMuxWrite[1] = true;
    bus.chanPad[0][2].present = true;

    SeesawGamepadController pad;
    assert(!pad.poll(bus, 100));
    assert(pad.discovery.status == GamepadDiscoveryStatus::BusError);
    assert(!pad.discovery.hasSelected);
    assert(!pad.stats.connected);
    assert(bus.chanPad[0][2].dirClrWrites == 0);
  }
}

void testDisplayVsGamepadMuxSwitchingAndOledAutonomy() {
  FakeSharedBus bus;
  bus.muxPresent[0] = true;
  bus.oledPresent[0][5][0] = true;       // OLED on mux 0x70 ch 5
  bus.chanPad[0][2].present = true;      // Gamepad on mux 0x70 ch 2
  bus.chanPad[0][2].rawX = 900;
  bus.chanPad[0][2].rawY = 120;
  bus.chanPad[0][2].pressedButtons = feather_face::A | feather_face::START;

  Sh1106MuxController oled;
  SeesawGamepadController pad;
  XiaoQwiicApp app(AppMode::Curious);
  uint8_t mono[kMonoBytes] = {};

  assert(oled.ensureReady(bus, 100));
  assert(pad.poll(bus, 100));
  assert(pad.discovery.selected.location == GamepadLocation::MuxChannel);
  assert(pad.discovery.selected.muxAddr == 0x70);
  assert(pad.discovery.selected.channel == 2);
  assert(pad.input.x == 900);
  assert(pad.input.y == 120);
  assert(pad.input.buttons == (feather_face::A | feather_face::START));

  // OLED render + pushFrame switches mux to channel 5.
  app.render(mono, oled.discovery, oled.stats, pad, 100);
  assert(oled.pushFrame(bus, mono));
  assert(bus.muxMask[0] == (1u << 5));

  // Next gamepad poll switches mux back to channel 2, reads, then OLED switches back to 5.
  bus.chanPad[0][2].rawX = 512;
  bus.chanPad[0][2].rawY = 512;
  bus.chanPad[0][2].pressedButtons = feather_face::B;
  assert(pad.poll(bus, 200));
  assert(bus.muxMask[0] == (1u << 2));
  assert(pad.input.buttons == feather_face::B);
  assert(oled.pushFrame(bus, mono));
  assert(bus.muxMask[0] == (1u << 5));

  // Verify all individual active-low buttons map accurately.
  const uint32_t allButtons[6] = {
      feather_face::A, feather_face::B,     feather_face::X,
      feather_face::Y, feather_face::START, feather_face::SELECT,
  };
  for (int i = 0; i < 6; ++i) {
    bus.chanPad[0][2].pressedButtons = allButtons[i];
    assert(pad.poll(bus, uint32_t(300 + i * 50)));
    assert(pad.input.buttons == allButtons[i]);
  }
  assert(pad.stats.buttonsSeen == feather_face::buttonsMask);

  // Now simulate gamepad unplugging: OLED must continue initializing/pushing and Curious must keep animating.
  bus.chanPad[0][2].present = false;
  assert(!pad.poll(bus, 600));
  assert(!pad.stats.connected);
  assert(!pad.isInputValid(600));
  assert(pad.input.buttons == 0);
  assert(pad.input.x == 512 && pad.input.y == 512);

  for (uint32_t t = 700; t <= 4000; t += 100) {
    pad.poll(bus, t);
    app.render(mono, oled.discovery, oled.stats, pad, t);
    assert(oled.pushFrame(bus, mono));
  }
  assert(oled.stats.framesOk >= 30);
  assert(app.companion.idle.blinks[0] > 0 || app.companion.idle.blinks[1] > 0);
}

void testReadFailuresRangeCheckStaleAgeBoundedRetryAndNoLatchReconnect() {
  FakeSharedBus bus;
  bus.muxPresent[0] = true;
  bus.oledPresent[0][5][0] = true;
  bus.chanPad[0][5].present = true;  // Same chain as OLED (channel 5).

  SeesawGamepadController pad;
  XiaoQwiicApp app(AppMode::Curious);
  uint8_t mono[kMonoBytes] = {};

  assert(pad.poll(bus, 1000));
  assert(pad.stats.connected);
  assert(pad.stats.hasObservedAxes);
  assert(pad.stats.xMin == 512 && pad.stats.xMax == 512);

  // Stale threshold check: 150ms old (<200ms) is accepted for 100kHz ~100ms OLED frames.
  assert(pad.isInputValid(1150));
  assert(pad.ageMs(1150) == 150);
  // >=200ms old becomes stale/invalid.
  assert(!pad.isInputValid(1200));

  // Refresh sample with button B held and non-neutral stick.
  bus.chanPad[0][5].rawX = 50;
  bus.chanPad[0][5].rawY = 980;
  bus.chanPad[0][5].pressedButtons = feather_face::B;
  assert(pad.poll(bus, 1250));
  assert(pad.isInputValid(1250));
  assert(pad.stats.xMin == 50 && pad.stats.xMax == 512);
  assert(pad.stats.yMin == 512 && pad.stats.yMax == 980);
  assert(pad.stats.buttonsSeen == feather_face::B);

  Sh1106MuxController oled;
  assert(oled.ensureReady(bus, 1250));
  app.render(mono, oled.discovery, oled.stats, pad, 1250);
  // B pressed -> poke both eyes -> mood drops negative.
  const auto poseHeld = app.companion.update(pad.input.x, pad.input.y, pad.input.buttons, true, 1250);
  assert(poseHeld.pokeMask == 3);
  assert(poseHeld.mood[0] < 0);

  // Out-of-range ADC (>1023) must reject sample, increment error, clear buttons, and disconnect.
  bus.chanPad[0][5].rawX = 1024;
  assert(!pad.poll(bus, 1300));
  assert(!pad.stats.connected);
  assert(!pad.isInputValid(1300));
  assert(pad.input.buttons == 0);
  assert(pad.input.x == 512 && pad.input.y == 512);
  assert(pad.stats.errors == 1);
  // Out-of-range sample must NOT pollute observed min/max!
  assert(pad.stats.xMax == 512);

  // Bounded 1s retry: immediate poll before 1300+1000 must NOT probe bus.
  bus.chanPad[0][5].rawX = 512;
  bus.chanPad[0][5].rawY = 512;
  bus.chanPad[0][5].pressedButtons = 0;
  const size_t opsBeforeCooldown = bus.ops.size();
  assert(!pad.poll(bus, 2000));
  assert(bus.ops.size() == opsBeforeCooldown);

  // Reconnect after 1s cooldown with buttons released -> NO held-button latch in Companion!
  assert(pad.poll(bus, 2300));
  assert(pad.stats.connected);
  assert(pad.input.buttons == 0);
  app.render(mono, oled.discovery, oled.stats, pad, 2300);
  // Verify Companion did NOT carry over B/angry latch or non-zero buttons.
  const auto poseReconnected = app.companion.update(512, 512, 0, true, 2310);
  assert(poseReconnected.pokeMask == 0);

  // Test read failures on ADC X, ADC Y, GPIO bulk, and short read.
  bus.chanPad[0][5].failNextAdcXRead = true;
  assert(!pad.poll(bus, 2400));
  assert(!pad.stats.connected);
  assert(pad.poll(bus, 3400));

  bus.chanPad[0][5].failNextAdcYRead = true;
  assert(!pad.poll(bus, 3500));
  assert(!pad.stats.connected);
  assert(pad.poll(bus, 4500));

  bus.chanPad[0][5].failNextGpioRead = true;
  assert(!pad.poll(bus, 4600));
  assert(!pad.stats.connected);
  assert(pad.poll(bus, 5600));

  bus.chanPad[0][5].shortNextRead = true;
  assert(!pad.poll(bus, 5700));
  assert(!pad.stats.connected);
  assert(pad.stats.errors == 5);

  // Test failed button config write during ensureReady -> refuses connection and retries cleanly after 1s.
  bus.chanPad[0][5].failNextConfigWrite = true;
  assert(!pad.poll(bus, 6700));
  assert(!pad.stats.connected);
  assert(!pad.discovery.hasSelected);
  assert(pad.stats.errors == 6);
  assert(pad.poll(bus, 7700));
  assert(pad.stats.connected);
}

void testRootGamepadVsMuxedOledSwitching() {
  FakeSharedBus bus;
  bus.muxPresent[0] = true;
  bus.oledPresent[0][5][0] = true;
  bus.rootPad.present = true;
  bus.rootPad.rawX = 300;
  bus.rootPad.rawY = 700;

  Sh1106MuxController oled;
  SeesawGamepadController pad;
  uint8_t mono[kMonoBytes] = {};

  assert(oled.ensureReady(bus, 100));
  assert(pad.poll(bus, 100));
  assert(pad.discovery.selected.location == GamepadLocation::Root);
  assert(bus.muxMask[0] == 0x00);

  assert(oled.pushFrame(bus, mono));
  assert(bus.muxMask[0] == (1u << 5));

  assert(pad.poll(bus, 200));
  assert(bus.muxMask[0] == 0x00);
  assert(pad.input.x == 300 && pad.input.y == 700);
}

void testDualOledAndGamepadMuxSwitching() {
  FakeSharedBus bus;
  bus.muxPresent[0] = true;
  bus.oledPresent[0][2][0] = true;   // Left OLED on ch 2 (0x3C)
  bus.oledPresent[0][5][0] = true;   // Right OLED on ch 5 (0x3C)
  bus.chanPad[0][1].present = true;  // Gamepad on ch 1 (0x50)
  bus.chanPad[0][1].rawX = 850;
  bus.chanPad[0][1].rawY = 200;
  bus.chanPad[0][1].pressedButtons = feather_face::SELECT | feather_face::X;

  Sh1106MuxController oled;
  SeesawGamepadController pad;
  XiaoQwiicApp app(AppMode::Curious);
  uint8_t mono[kMaxDisplays][kMonoBytes] = {};

  assert(oled.ensureReady(bus, 100));
  assert(oled.discovery.status == DiscoveryStatus::DualOled);
  assert(oled.isDisplayReady(0) && oled.isDisplayReady(1));

  assert(pad.poll(bus, 100));
  assert(pad.discovery.selected.channel == 1);
  assert(bus.muxMask[0] == (1u << 1));

  app.renderDisplays(mono, oled, pad, 100);
  assert(oled.pushFrame(bus, 0, mono[0]));
  assert(bus.muxMask[0] == (1u << 2));
  assert(oled.pushFrame(bus, 1, mono[1]));
  assert(bus.muxMask[0] == (1u << 5));
  assert(oled.displayStats[0].framesOk == 1);
  assert(oled.displayStats[1].framesOk == 1);
  assert(oled.displayStats[0].i2cErrors == 0);
  assert(oled.displayStats[1].i2cErrors == 0);
}

}  // namespace

int main() {
  testRootGamepadDeduplicatedAndNoSwReset();
  testWrongProductAndNonSeesawRefusedWithoutButtonWrites();
  testAmbiguityAndMuxIsolationFailureRejected();
  testDisplayVsGamepadMuxSwitchingAndOledAutonomy();
  testReadFailuresRangeCheckStaleAgeBoundedRetryAndNoLatchReconnect();
  testRootGamepadVsMuxedOledSwitching();
  testDualOledAndGamepadMuxSwitching();
  std::puts("PASS seesaw gamepad discovery, root/channel dedup, mux switching, fault clearing, and no-latch reconnect");
  return 0;
}
