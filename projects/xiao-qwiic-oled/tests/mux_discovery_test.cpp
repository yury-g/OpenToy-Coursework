// SPDX-License-Identifier: MIT
#include "I2cMuxOled.h"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace xiao_qwiic;

namespace {

struct BusOp {
  enum Kind { SetClock, Probe, Write } kind;
  uint8_t addr = 0;
  uint32_t clockHz = 0;
  std::vector<uint8_t> data;
  bool ok = true;
};

class FakeI2cBus : public I2cBus {
 public:
  // Muxes at 0x70..0x77.
  bool muxPresent[8] = {};
  uint8_t muxMask[8] = {};
  // Downstream OLED presence: [muxIdx][channel][0=0x3C, 1=0x3D].
  bool oledPresent[8][8][2] = {};
  // Optional direct/phantom device on MAIN (should only be probed at 0x70..0x77).
  bool nackOnWriteToAddr[128] = {};
  int failOledWriteAfter = -1;  // -1 = never fail; >=0 = fail after N OLED writes
  int oledWritesDone = 0;
  uint32_t currentClockHz = 0;
  std::vector<BusOp> ops;

  bool setClock(uint32_t hz) override {
    currentClockHz = hz;
    ops.push_back({BusOp::SetClock, 0, hz, {}, true});
    return true;
  }

  void delayMs(uint32_t) override {}

  bool probe(uint8_t addr) override {
    bool ack = false;
    if (addr >= 0x70 && addr <= 0x77) {
      ack = muxPresent[addr - 0x70];
    } else if (addr == 0x3C || addr == 0x3D) {
      const int idx = (addr == 0x3C) ? 0 : 1;
      for (int m = 0; m < 8; ++m) {
        if (!muxPresent[m]) continue;
        for (int ch = 0; ch < 8; ++ch) {
          if ((muxMask[m] & (1u << ch)) && oledPresent[m][ch][idx]) {
            ack = true;
          }
        }
      }
    }
    ops.push_back({BusOp::Probe, addr, currentClockHz, {}, ack});
    return ack;
  }

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    std::vector<uint8_t> copy(data, data + len);
    bool ack = false;
    if (addr < 128 && nackOnWriteToAddr[addr]) {
      ack = false;
    } else if (addr >= 0x70 && addr <= 0x77) {
      if (muxPresent[addr - 0x70] && len == 1) {
        muxMask[addr - 0x70] = data[0];
        ack = true;
      }
    } else if (addr == 0x3C || addr == 0x3D) {
      const int idx = (addr == 0x3C) ? 0 : 1;
      for (int m = 0; m < 8; ++m) {
        if (!muxPresent[m]) continue;
        for (int ch = 0; ch < 8; ++ch) {
          if ((muxMask[m] & (1u << ch)) && oledPresent[m][ch][idx]) {
            ack = true;
          }
        }
      }
      if (ack) {
        if (failOledWriteAfter >= 0 && oledWritesDone >= failOledWriteAfter) {
          ack = false;
        } else {
          ++oledWritesDone;
        }
      }
    }
    ops.push_back({BusOp::Write, addr, currentClockHz, copy, ack});
    return ack;
  }
};

void testInvalidChannelCannotShiftUB() {
  FakeI2cBus bus;
  bus.muxPresent[0] = true;
  assert(channelMask(0) == 0x01);
  assert(channelMask(7) == 0x80);
  // Out-of-range channels including >= 32 must return 0 / false without UB shift.
  assert(channelMask(8) == 0);
  assert(channelMask(31) == 0);
  assert(channelMask(32) == 0);
  assert(channelMask(255) == 0);

  assert(!selectMuxChannel(bus, 0x70, 8));
  assert(!selectMuxChannel(bus, 0x70, 32));
  assert(!selectMuxChannel(bus, 0x70, 255));
  assert(!selectMuxChannel(bus, 0x6F, 0));
  assert(!selectMuxChannel(bus, 0x78, 0));
  assert(bus.ops.empty());
}

void testNoMuxPresent() {
  FakeI2cBus bus;
  Sh1106MuxController ctrl;
  assert(!ctrl.ensureReady(bus, 100));
  assert(ctrl.discovery.status == DiscoveryStatus::NoMux);
  assert(ctrl.discovery.muxCount == 0);
  assert(!ctrl.discovery.hasSelected);
  assert(!ctrl.stats.initialized);

  // Verify ONLY standard mux addresses 0x70..0x77 were probed at 100 kHz.
  assert(bus.currentClockHz == kProbeClockHz);
  for (const auto& op : bus.ops) {
    if (op.kind == BusOp::Probe) {
      assert(op.addr >= 0x70 && op.addr <= 0x77);
    }
  }

  // Bounded retry: must not re-scan before kDiscoveryRetryMs.
  const size_t opsBefore = bus.ops.size();
  assert(!ctrl.ensureReady(bus, 500));
  assert(bus.ops.size() == opsBefore);
  // After cooldown, re-scans cleanly.
  assert(!ctrl.ensureReady(bus, 100 + kDiscoveryRetryMs));
  assert(bus.ops.size() > opsBefore);
}

void testChannelIsolationAndDirtyMuxReset() {
  FakeI2cBus bus;
  bus.muxPresent[0] = true;      // 0x70
  bus.muxMask[0] = 0xFF;         // Simulate stale open channels left from prior session.
  bus.oledPresent[0][3][1] = true;  // Channel 3, 0x3D

  Sh1106MuxController ctrl;
  assert(ctrl.ensureReady(bus, 50));
  assert(ctrl.discovery.status == DiscoveryStatus::UniqueOled);
  assert(ctrl.discovery.muxCount == 1);
  assert(ctrl.discovery.muxAddrs[0] == 0x70);
  assert(ctrl.discovery.totalCandidates == 1);
  assert(ctrl.discovery.hasSelected);
  assert(ctrl.discovery.selected.muxAddr == 0x70);
  assert(ctrl.discovery.selected.channel == 3);
  assert(ctrl.discovery.selected.oledAddr == 0x3D);
  assert(ctrl.stats.initialized);

  // Verify every downstream probe had ONLY one bit set in muxMask, and mux was cleared first.
  uint8_t simulatedMask = 0xFF;
  bool clearedBeforeChannelScan = false;
  for (const auto& op : bus.ops) {
    if (op.kind == BusOp::Write && op.addr == 0x70 && op.data.size() == 1) {
      simulatedMask = op.data[0];
      if (simulatedMask == 0x00) clearedBeforeChannelScan = true;
    }
    if (op.kind == BusOp::Probe && (op.addr == 0x3C || op.addr == 0x3D)) {
      assert(clearedBeforeChannelScan);
      // Exactly one bit must be set during downstream channel probe.
      assert(simulatedMask != 0 && (simulatedMask & (simulatedMask - 1)) == 0);
    }
  }
}

void testMuxPresentNoOled() {
  FakeI2cBus bus;
  bus.muxPresent[2] = true;  // 0x72
  Sh1106MuxController ctrl;
  assert(!ctrl.ensureReady(bus, 10));
  assert(ctrl.discovery.status == DiscoveryStatus::NoOled);
  assert(ctrl.discovery.muxCount == 1);
  assert(ctrl.discovery.muxAddrs[0] == 0x72);
  assert(ctrl.discovery.totalCandidates == 0);
  assert(!ctrl.discovery.hasSelected);
  assert(!ctrl.stats.initialized);
  // All channels must be left disabled after failed scan.
  assert(bus.muxMask[2] == 0x00);
}

void testAmbiguousCandidatesFailVisibly() {
  // Case A: Two channels on same mux both have OLEDs.
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;         // 0x70
    bus.oledPresent[0][0][0] = true;  // ch0 0x3C
    bus.oledPresent[0][5][0] = true;  // ch5 0x3C
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
    assert(ctrl.discovery.totalCandidates == 2);
    assert(ctrl.discovery.candidateCount == 2);
    assert(ctrl.discovery.candidates[0].channel == 0);
    assert(ctrl.discovery.candidates[0].oledAddr == 0x3C);
    assert(ctrl.discovery.candidates[1].channel == 5);
    assert(ctrl.discovery.candidates[1].oledAddr == 0x3C);
    assert(!ctrl.discovery.hasSelected);
    assert(!ctrl.stats.initialized);
    // Must not silently select either screen or push frames.
    uint8_t mono[1024] = {};
    assert(!ctrl.pushFrame(bus, mono));
    assert(ctrl.stats.frameAttempts == 0);
  }

  // Case B: Both 0x3C and 0x3D respond on the same channel.
  {
    FakeI2cBus bus;
    bus.muxPresent[1] = true;         // 0x71
    bus.oledPresent[1][2][0] = true;  // ch2 0x3C
    bus.oledPresent[1][2][1] = true;  // ch2 0x3D
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
    assert(ctrl.discovery.totalCandidates == 2);
    assert(!ctrl.discovery.hasSelected);
    assert(!ctrl.stats.initialized);
  }

  // Case C: Two muxes, one OLED on each; non-active mux must stay isolated.
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;         // 0x70
    bus.muxPresent[4] = true;         // 0x74
    bus.oledPresent[0][1][0] = true;
    bus.oledPresent[4][6][1] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
    assert(ctrl.discovery.muxCount == 2);
    assert(ctrl.discovery.totalCandidates == 2);
    assert(!ctrl.discovery.hasSelected);
    assert(bus.muxMask[0] == 0x00);
    assert(bus.muxMask[4] == 0x00);
  }
}

void testMuxChannelSelectedBeforeInitAndTransferAndBoundedRecovery() {
  FakeI2cBus bus;
  bus.muxPresent[0] = true;         // 0x70
  bus.oledPresent[0][4][0] = true;  // ch4 0x3C

  Sh1106MuxController ctrl;
  assert(ctrl.ensureReady(bus, 100));
  assert(ctrl.stats.initialized);

  uint8_t mono[1024] = {};
  mono[0] = 0xAA;
  // Simulate mux channel accidentally changed externally before pushFrame.
  bus.muxMask[0] = 0x00;
  // Verify mux channel selection and SH1106 page commands (column offset 2) during pushFrame.
  const size_t opsBeforePush = bus.ops.size();
  assert(ctrl.pushFrame(bus, mono));
  assert(ctrl.stats.frameAttempts == 1);
  assert(ctrl.stats.framesOk == 1);
  assert(ctrl.stats.i2cErrors == 0);
  assert(bus.muxMask[0] == (1u << 4));

  int pagesCmdSeen = 0;
  size_t payloadBytesSeen = 0;
  for (size_t i = opsBeforePush; i < bus.ops.size(); ++i) {
    const auto& op = bus.ops[i];
    if (op.kind == BusOp::Write && op.addr == 0x3C && !op.data.empty()) {
      if (op.data[0] == 0x00 && op.data.size() == 4 && op.data[2] == 0x10 && op.data[3] == 0x02) {
        assert(op.data[1] == uint8_t(0xB0 + pagesCmdSeen));
        ++pagesCmdSeen;
      } else if (op.data[0] == 0x40) {
        payloadBytesSeen += op.data.size() - 1;
      }
    }
  }
  assert(pagesCmdSeen == 8);
  assert(payloadBytesSeen == 1024);

  // Unplug OLED mid-run: frameAttempts must increment, framesOk must NOT, errors must increment.
  bus.oledPresent[0][4][0] = false;
  for (int i = 0; i < kMaxConsecutiveFrameErrors; ++i) {
    assert(!ctrl.pushFrame(bus, mono));
  }
  assert(ctrl.stats.frameAttempts == 1 + kMaxConsecutiveFrameErrors);
  assert(ctrl.stats.framesOk == 1);
  assert(ctrl.stats.i2cErrors >= kMaxConsecutiveFrameErrors);
  assert(!ctrl.stats.initialized);

  // Bounded retry: immediate ensureReady before cooldown should NOT hammer bus.
  assert(!ctrl.ensureReady(bus, 150));
  // Plug OLED back in and advance past cooldown: should recover cleanly.
  bus.oledPresent[0][4][0] = true;
  assert(ctrl.ensureReady(bus, 100 + kDisplayRetryMs + 50));
  assert(ctrl.stats.initialized);
  assert(ctrl.pushFrame(bus, mono));
  assert(ctrl.stats.framesOk == 2);
}

}  // namespace

void testFailedMuxIsolationRejectsOtherwiseUniqueCandidate() {
  FakeI2cBus bus;
  bus.muxPresent[0] = true;
  bus.muxPresent[1] = true;
  bus.oledPresent[0][5][0] = true;
  // A second acknowledged mux cannot be isolated or scanned reliably.
  // Its missing responses must not turn an incomplete scan into a unique result.
  bus.nackOnWriteToAddr[0x71] = true;
  const auto result = discoverMuxAndOled(bus);
  assert(result.probeErrors > 0);
  assert(!result.hasSelected);
  assert(result.status != DiscoveryStatus::UniqueOled);
}

int main() {
  testFailedMuxIsolationRejectsOtherwiseUniqueCandidate();
  testInvalidChannelCannotShiftUB();
  testNoMuxPresent();
  testChannelIsolationAndDirtyMuxReset();
  testMuxPresentNoOled();
  testAmbiguousCandidatesFailVisibly();
  testMuxChannelSelectedBeforeInitAndTransferAndBoundedRecovery();
  std::puts("PASS mux discovery, channel isolation, ambiguity, UB shift guard, and bounded recovery");
  return 0;
}
