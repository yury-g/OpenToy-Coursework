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
  std::vector<uint8_t> lastFrame[8][8][2];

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
      int activeM = -1;
      int activeCh = -1;
      for (int m = 0; m < 8; ++m) {
        if (!muxPresent[m]) continue;
        for (int ch = 0; ch < 8; ++ch) {
          if ((muxMask[m] & (1u << ch)) && oledPresent[m][ch][idx]) {
            ack = true;
            activeM = m;
            activeCh = ch;
          }
        }
      }
      if (ack) {
        if (failOledWriteAfter >= 0 && oledWritesDone >= failOledWriteAfter) {
          ack = false;
        } else {
          ++oledWritesDone;
          if (activeM >= 0 && activeCh >= 0 && len > 1 && data[0] == 0x40) {
            lastFrame[activeM][activeCh][idx].insert(
                lastFrame[activeM][activeCh][idx].end(), data + 1, data + len);
          }
        }
      }
    }
    ops.push_back({BusOp::Write, addr, currentClockHz, copy, ack});
    return ack;
  }

  bool read(uint8_t, uint8_t*, size_t) override { return false; }
  void delayUs(uint32_t) override {}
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
  assert(ctrl.discovery.displayCount == 0);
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
  assert(ctrl.discovery.displayCount == 1);
  assert(ctrl.discovery.hasSelected);
  assert(ctrl.discovery.selected.muxAddr == 0x70);
  assert(ctrl.discovery.selected.channel == 3);
  assert(ctrl.discovery.selected.oledAddr == 0x3D);
  assert(ctrl.sideForDisplay(0) == EyeSide::WholeFace);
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
  assert(ctrl.discovery.displayCount == 0);
  assert(!ctrl.discovery.hasSelected);
  assert(!ctrl.stats.initialized);
  // All channels must be left disabled after failed scan.
  assert(bus.muxMask[2] == 0x00);
}

void testDualEqualAddressDisplaysMapDeterministicLeftRightAndIsolateTransfers() {
  // Two 0x3C displays on distinct channels (ch 2 and ch 5): deterministic ascending order.
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;         // 0x70
    bus.oledPresent[0][5][0] = true;  // ch5 0x3C (existing)
    bus.oledPresent[0][2][0] = true;  // ch2 0x3C (lower channel -> Left)

    Sh1106MuxController ctrl;
    assert(ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::DualOled);
    assert(ctrl.discovery.totalCandidates == 2);
    assert(ctrl.discovery.displayCount == 2);
    assert(ctrl.discovery.displays[0].muxAddr == 0x70);
    assert(ctrl.discovery.displays[0].channel == 2);
    assert(ctrl.discovery.displays[0].oledAddr == 0x3C);
    assert(ctrl.discovery.displays[1].muxAddr == 0x70);
    assert(ctrl.discovery.displays[1].channel == 5);
    assert(ctrl.discovery.displays[1].oledAddr == 0x3C);
    assert(ctrl.sideForDisplay(0) == EyeSide::Left);
    assert(ctrl.sideForDisplay(1) == EyeSide::Right);
    assert(ctrl.isDisplayReady(0));
    assert(ctrl.isDisplayReady(1));

    uint8_t leftBuf[1024] = {};
    uint8_t rightBuf[1024] = {};
    std::fill(leftBuf, leftBuf + 1024, uint8_t(0xAA));
    std::fill(rightBuf, rightBuf + 1024, uint8_t(0x55));

    assert(ctrl.pushFrame(bus, 0, leftBuf));
    assert(bus.muxMask[0] == (1u << 2));
    assert(ctrl.pushFrame(bus, 1, rightBuf));
    assert(bus.muxMask[0] == (1u << 5));

    assert(bus.lastFrame[0][2][0].size() == 1024);
    assert(bus.lastFrame[0][5][0].size() == 1024);
    assert(bus.lastFrame[0][2][0][0] == 0xAA && bus.lastFrame[0][2][0][1023] == 0xAA);
    assert(bus.lastFrame[0][5][0][0] == 0x55 && bus.lastFrame[0][5][0][1023] == 0x55);
    assert(ctrl.displayStats[0].framesOk == 1);
    assert(ctrl.displayStats[1].framesOk == 1);
  }

  // Case B: Two addresses (0x3C, 0x3D) on same channel -> ascending addr maps Left/Right.
  {
    FakeI2cBus bus;
    bus.muxPresent[1] = true;         // 0x71
    bus.oledPresent[1][2][0] = true;  // ch2 0x3C
    bus.oledPresent[1][2][1] = true;  // ch2 0x3D
    Sh1106MuxController ctrl;
    assert(ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::DualOled);
    assert(ctrl.discovery.displayCount == 2);
    assert(ctrl.discovery.displays[0].oledAddr == 0x3C);
    assert(ctrl.discovery.displays[1].oledAddr == 0x3D);
    assert(ctrl.sideForDisplay(0) == EyeSide::Left);
    assert(ctrl.sideForDisplay(1) == EyeSide::Right);
  }

  // Case C: Two muxes, one OLED on each; non-active mux stays isolated during transfers.
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;         // 0x70
    bus.muxPresent[4] = true;         // 0x74
    bus.oledPresent[0][1][0] = true;
    bus.oledPresent[4][6][1] = true;
    Sh1106MuxController ctrl;
    assert(ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::DualOled);
    assert(ctrl.discovery.displayCount == 2);
    assert(ctrl.discovery.displays[0].muxAddr == 0x70);
    assert(ctrl.discovery.displays[1].muxAddr == 0x74);

    uint8_t frame[1024] = {};
    assert(ctrl.pushFrame(bus, 0, frame));
    assert(bus.muxMask[0] == (1u << 1));
    assert(bus.muxMask[4] == 0x00);
    assert(ctrl.pushFrame(bus, 1, frame));
    assert(bus.muxMask[0] == 0x00);
    assert(bus.muxMask[4] == (1u << 6));
  }
}

void testTripleEqualAddressDisplaysAndSwapThirdStable() {
  FakeI2cBus bus;
  bus.muxPresent[0] = true;         // 0x70
  bus.oledPresent[0][7][0] = true;  // ch7 0x3C (Third)
  bus.oledPresent[0][0][0] = true;  // ch0 0x3C (Left)
  bus.oledPresent[0][5][0] = true;  // ch5 0x3C (Right)

  Sh1106MuxController ctrl;
  assert(ctrl.ensureReady(bus, 10));
  assert(ctrl.discovery.status == DiscoveryStatus::TripleOled);
  assert(ctrl.discovery.totalCandidates == 3);
  assert(ctrl.discovery.displayCount == 3);
  assert(ctrl.discovery.displays[0].channel == 0);
  assert(ctrl.discovery.displays[1].channel == 5);
  assert(ctrl.discovery.displays[2].channel == 7);
  assert(ctrl.sideForDisplay(0) == EyeSide::Left);
  assert(ctrl.sideForDisplay(1) == EyeSide::Right);
  assert(ctrl.sideForDisplay(2) == EyeSide::Third);
  assert(ctrl.eyeIndexForDisplay(0) == 0);
  assert(ctrl.eyeIndexForDisplay(1) == 1);
  assert(ctrl.eyeIndexForDisplay(2) == 2);
  assert(ctrl.readyCount() == 3);
  assert(ctrl.readyMask() == 0x07);

  // Swap exchanges Left/Right only; Third remains stable at index 2.
  ctrl.toggleSwap();
  assert(ctrl.sideForDisplay(0) == EyeSide::Right);
  assert(ctrl.sideForDisplay(1) == EyeSide::Left);
  assert(ctrl.sideForDisplay(2) == EyeSide::Third);
  assert(ctrl.eyeIndexForDisplay(0) == 1);
  assert(ctrl.eyeIndexForDisplay(1) == 0);
  assert(ctrl.eyeIndexForDisplay(2) == 2);

  uint8_t buf0[1024] = {};
  uint8_t buf1[1024] = {};
  uint8_t buf2[1024] = {};
  std::fill(buf0, buf0 + 1024, uint8_t(0x11));
  std::fill(buf1, buf1 + 1024, uint8_t(0x22));
  std::fill(buf2, buf2 + 1024, uint8_t(0x33));

  assert(ctrl.pushFrame(bus, 0, buf0));
  assert(bus.muxMask[0] == (1u << 0));
  assert(ctrl.pushFrame(bus, 1, buf1));
  assert(bus.muxMask[0] == (1u << 5));
  assert(ctrl.pushFrame(bus, 2, buf2));
  assert(bus.muxMask[0] == (1u << 7));

  assert(bus.lastFrame[0][0][0][0] == 0x11);
  assert(bus.lastFrame[0][5][0][0] == 0x22);
  assert(bus.lastFrame[0][7][0][0] == 0x33);
  assert(ctrl.displayStats[0].framesOk == 1);
  assert(ctrl.displayStats[1].framesOk == 1);
  assert(ctrl.displayStats[2].framesOk == 1);
}

void testMoreThanThreeCandidatesRejectedVisibly() {
  // Case A: Four channels on same mux -> AmbiguousOled, refuses arbitrary selection.
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;         // 0x70
    bus.oledPresent[0][0][0] = true;  // ch0 0x3C
    bus.oledPresent[0][2][0] = true;  // ch2 0x3C
    bus.oledPresent[0][5][0] = true;  // ch5 0x3C
    bus.oledPresent[0][7][0] = true;  // ch7 0x3C
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
    assert(ctrl.discovery.totalCandidates == 4);
    assert(ctrl.discovery.displayCount == 0);
    assert(!ctrl.discovery.hasSelected);
    assert(!ctrl.stats.initialized);
    uint8_t mono[1024] = {};
    assert(!ctrl.pushFrame(bus, 0, mono));
    assert(!ctrl.pushFrame(bus, 1, mono));
    assert(!ctrl.pushFrame(bus, 2, mono));
    assert(ctrl.stats.frameAttempts == 0);
  }

  // Case B: Both 0x3C and 0x3D on ch2 plus ch5 and ch7 -> 4 candidates -> refused.
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    bus.oledPresent[0][2][0] = true;
    bus.oledPresent[0][2][1] = true;
    bus.oledPresent[0][5][0] = true;
    bus.oledPresent[0][7][0] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
    assert(ctrl.discovery.totalCandidates == 4);
    assert(ctrl.discovery.displayCount == 0);
    assert(!ctrl.stats.initialized);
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

void testDualOledSingleEndpointFailureDoesNotChangeSurvivingEyeAndRecovers() {
  FakeI2cBus bus;
  bus.muxPresent[0] = true;
  bus.oledPresent[0][1][0] = true;  // Display 0 (Left)
  bus.oledPresent[0][5][0] = true;  // Display 1 (Right)

  Sh1106MuxController ctrl;
  assert(ctrl.ensureReady(bus, 100));
  assert(ctrl.discovery.status == DiscoveryStatus::DualOled);
  assert(ctrl.isDisplayReady(0) && ctrl.isDisplayReady(1));

  uint8_t leftBuf[1024] = {};
  uint8_t rightBuf[1024] = {};
  assert(ctrl.pushFrame(bus, 0, leftBuf));
  assert(ctrl.pushFrame(bus, 1, rightBuf));
  assert(ctrl.displayStats[0].framesOk == 1);
  assert(ctrl.displayStats[1].framesOk == 1);

  // Unplug display 1 only: after kMaxConsecutiveFrameErrors, display 1 marks uninitialized,
  // while display 0 MUST stay initialized and keep Left side (NOT switch to WholeFace or Right).
  bus.oledPresent[0][5][0] = false;
  for (int i = 0; i < kMaxConsecutiveFrameErrors; ++i) {
    assert(!ctrl.pushFrame(bus, 1, rightBuf));
    assert(ctrl.pushFrame(bus, 0, leftBuf));
  }
  assert(ctrl.discovery.status == DiscoveryStatus::DualOled);
  assert(ctrl.discovery.displayCount == 2);
  assert(ctrl.isDisplayReady(0));
  assert(!ctrl.isDisplayReady(1));
  assert(ctrl.sideForDisplay(0) == EyeSide::Left);
  assert(ctrl.sideForDisplay(1) == EyeSide::Right);
  assert(ctrl.displayStats[0].framesOk == 1 + kMaxConsecutiveFrameErrors);
  assert(ctrl.displayStats[0].i2cErrors == 0);
  assert(ctrl.displayStats[1].framesOk == 1);
  assert(ctrl.displayStats[1].i2cErrors >= kMaxConsecutiveFrameErrors);

  // Bounded retry: immediate ensureReady does not hammer failed endpoint 1, keeps endpoint 0 ready.
  const size_t opsBefore = bus.ops.size();
  assert(ctrl.ensureReady(bus, 200));
  assert(bus.ops.size() == opsBefore);

  // Advance past retry interval while display 1 is still unplugged -> bounded single init retry.
  assert(ctrl.ensureReady(bus, 100 + kDisplayRetryMs));
  assert(ctrl.isDisplayReady(0));
  assert(!ctrl.isDisplayReady(1));
  assert(ctrl.sideForDisplay(0) == EyeSide::Left);

  // Reconnect display 1 and advance past retry interval -> recovers cleanly.
  bus.oledPresent[0][5][0] = true;
  assert(ctrl.ensureReady(bus, 100 + 2 * kDisplayRetryMs));
  assert(ctrl.isDisplayReady(0) && ctrl.isDisplayReady(1));
  assert(ctrl.displayStats[1].consecutiveErrors == 0);
  assert(ctrl.pushFrame(bus, 1, rightBuf));
  assert(ctrl.displayStats[1].framesOk == 2);
}

void testTripleOledSingleEndpointFailurePreservesAllRolesAndRecovers() {
  FakeI2cBus bus;
  bus.muxPresent[0] = true;
  bus.oledPresent[0][0][0] = true;  // Display 0 (Left)
  bus.oledPresent[0][5][0] = true;  // Display 1 (Right)
  bus.oledPresent[0][7][0] = true;  // Display 2 (Third)

  Sh1106MuxController ctrl;
  assert(ctrl.ensureReady(bus, 100));
  assert(ctrl.discovery.status == DiscoveryStatus::TripleOled);
  assert(ctrl.readyMask() == 0x07);

  uint8_t frame[1024] = {};
  assert(ctrl.pushFrame(bus, 0, frame));
  assert(ctrl.pushFrame(bus, 1, frame));
  assert(ctrl.pushFrame(bus, 2, frame));

  // Unplug display 2 (ch7): displays 0 and 1 keep Left/Right, displayCount remains 3.
  bus.oledPresent[0][7][0] = false;
  for (int i = 0; i < kMaxConsecutiveFrameErrors; ++i) {
    assert(!ctrl.pushFrame(bus, 2, frame));
    assert(ctrl.pushFrame(bus, 0, frame));
    assert(ctrl.pushFrame(bus, 1, frame));
  }
  assert(ctrl.discovery.displayCount == 3);
  assert(ctrl.isDisplayReady(0) && ctrl.isDisplayReady(1) && !ctrl.isDisplayReady(2));
  assert(ctrl.readyCount() == 2);
  assert(ctrl.readyMask() == 0x03);
  assert(ctrl.sideForDisplay(0) == EyeSide::Left);
  assert(ctrl.sideForDisplay(1) == EyeSide::Right);
  assert(ctrl.sideForDisplay(2) == EyeSide::Third);
  assert(ctrl.displayStats[0].i2cErrors == 0);
  assert(ctrl.displayStats[1].i2cErrors == 0);

  // Reconnect display 2 and advance past retry interval -> recovers cleanly.
  bus.oledPresent[0][7][0] = true;
  assert(ctrl.ensureReady(bus, 100 + kDisplayRetryMs));
  assert(ctrl.readyMask() == 0x07);
  assert(ctrl.pushFrame(bus, 2, frame));
  assert(ctrl.displayStats[2].framesOk == 2);

  // Unplug display 0 (Left): displays 1 and 2 retain Right and Third roles.
  bus.oledPresent[0][0][0] = false;
  for (int i = 0; i < kMaxConsecutiveFrameErrors; ++i) {
    assert(!ctrl.pushFrame(bus, 0, frame));
  }
  assert(!ctrl.isDisplayReady(0) && ctrl.isDisplayReady(1) && ctrl.isDisplayReady(2));
  assert(ctrl.readyMask() == 0x06);
  assert(ctrl.sideForDisplay(1) == EyeSide::Right);
  assert(ctrl.sideForDisplay(2) == EyeSide::Third);
}

void testKnownQuadAndPentaMux0x70LayoutsAndSsd1306Transport() {
  // 1. Known 4-endpoint mux 0x70 layout: ch0, ch1, ch5, ch7 (all 0x3C) -> deterministic 0/5/7/1 order.
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    bus.oledPresent[0][0][0] = true;  // ch0 0x3C -> Left (idx 0)
    bus.oledPresent[0][1][0] = true;  // ch1 0x3C -> Fourth (idx 3, SSD1306)
    bus.oledPresent[0][5][0] = true;  // ch5 0x3C -> Right (idx 1)
    bus.oledPresent[0][7][0] = true;  // ch7 0x3C -> Third (idx 2)

    Sh1106MuxController ctrl;
    assert(ctrl.ensureReady(bus, 100));
    assert(ctrl.discovery.status == DiscoveryStatus::QuadOled);
    assert(ctrl.discovery.displayCount == 4);
    assert(ctrl.discovery.displays[0].channel == 0);
    assert(ctrl.discovery.displays[1].channel == 5);
    assert(ctrl.discovery.displays[2].channel == 7);
    assert(ctrl.discovery.displays[3].channel == 1);
    assert(ctrl.sideForDisplay(0) == EyeSide::Left);
    assert(ctrl.sideForDisplay(1) == EyeSide::Right);
    assert(ctrl.sideForDisplay(2) == EyeSide::Third);
    assert(ctrl.sideForDisplay(3) == EyeSide::Fourth);
    assert(ctrl.driverForDisplay(0) == DisplayDriver::Sh1106);
    assert(ctrl.driverForDisplay(1) == DisplayDriver::Sh1106);
    assert(ctrl.driverForDisplay(2) == DisplayDriver::Sh1106);
    assert(ctrl.driverForDisplay(3) == DisplayDriver::Ssd1306);
    assert(ctrl.colOffsetForDisplay(0) == 2);
    assert(ctrl.colOffsetForDisplay(3) == 0);
    assert(ctrl.readyCount() == 4);
    assert(ctrl.readyMask() == 0x0F);

    // Verify SSD1306 init command (0x8D, 0x14 charge pump; 0x20, 0x02 page mode) ran on ch1 (idx 3).
    bool sawSsd1306InitOnCh1 = false;
    bool sawSh1106InitOnCh0 = false;
    uint8_t curMask = 0;
    for (const auto& op : bus.ops) {
      if (op.kind == BusOp::Write && op.addr == 0x70 && op.data.size() == 1) {
        curMask = op.data[0];
      } else if (op.kind == BusOp::Write && op.addr == 0x3C && op.data.size() > 10 && op.data[0] == 0x00) {
        if (curMask == (1u << 1)) {
          for (size_t k = 1; k + 1 < op.data.size(); ++k) {
            if (op.data[k] == 0x8D && op.data[k + 1] == 0x14) sawSsd1306InitOnCh1 = true;
          }
        }
        if (curMask == (1u << 0)) {
          for (size_t k = 1; k + 1 < op.data.size(); ++k) {
            if (op.data[k] == 0xAD && op.data[k + 1] == 0x8B) sawSh1106InitOnCh0 = true;
          }
        }
      }
    }
    assert(sawSsd1306InitOnCh1);
    assert(sawSh1106InitOnCh0);

    // Swap keeps Third (idx 2) and Fourth (idx 3) untouched while swapping Left/Right (idx 0/1).
    ctrl.toggleSwap();
    assert(ctrl.sideForDisplay(0) == EyeSide::Right);
    assert(ctrl.sideForDisplay(1) == EyeSide::Left);
    assert(ctrl.sideForDisplay(2) == EyeSide::Third);
    assert(ctrl.sideForDisplay(3) == EyeSide::Fourth);
    ctrl.setSwapped(false);

    // Verify pushFrame colOffset=0 for ch1 (idx 3) vs colOffset=2 for ch7 (idx 2).
    uint8_t frame[1024] = {};
    std::fill(frame, frame + 1024, uint8_t(0x5A));
    const size_t opsBeforeCh1 = bus.ops.size();
    assert(ctrl.pushFrame(bus, 3, frame));
    int ch1Pages = 0;
    size_t ch1Bytes = 0;
    for (size_t i = opsBeforeCh1; i < bus.ops.size(); ++i) {
      const auto& op = bus.ops[i];
      if (op.kind == BusOp::Write && op.addr == 0x3C && !op.data.empty()) {
        if (op.data[0] == 0x00 && op.data.size() == 4) {
          assert(op.data[2] == 0x10 && op.data[3] == 0x00);  // colOffset=0!
          ++ch1Pages;
        } else if (op.data[0] == 0x40) {
          ch1Bytes += op.data.size() - 1;
        }
      }
    }
    assert(ch1Pages == 8 && ch1Bytes == 1024);
    assert(bus.lastFrame[0][1][0].size() == 1024);

    // Per-display failure on ch1 (idx 3) must NOT affect ch7 (Third) or ch0/ch5, and recovers independently.
    assert(ctrl.pushFrame(bus, 2, frame));
    bus.oledPresent[0][1][0] = false;
    for (int i = 0; i < kMaxConsecutiveFrameErrors; ++i) {
      assert(!ctrl.pushFrame(bus, 3, frame));
      assert(ctrl.pushFrame(bus, 2, frame));
    }
    assert(ctrl.discovery.displayCount == 4);
    assert(ctrl.isDisplayReady(0) && ctrl.isDisplayReady(1) && ctrl.isDisplayReady(2) && !ctrl.isDisplayReady(3));
    assert(ctrl.readyMask() == 0x07);
    assert(ctrl.displayStats[2].i2cErrors == 0);
    assert(ctrl.displayStats[2].framesOk == 1 + kMaxConsecutiveFrameErrors);

    bus.oledPresent[0][1][0] = true;
    assert(ctrl.ensureReady(bus, 100 + kDisplayRetryMs));
    assert(ctrl.readyMask() == 0x0F);
    assert(ctrl.pushFrame(bus, 3, frame));
    assert(ctrl.displayStats[3].framesOk == 2);
  }

  // 2. Known 5-endpoint mux 0x70 layout: ch0, ch1, ch5, ch7 + one free channel (e.g. ch2 or ch6).
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    bus.oledPresent[0][0][0] = true;  // ch0 -> Left (0)
    bus.oledPresent[0][1][0] = true;  // ch1 -> Fourth (3)
    bus.oledPresent[0][5][0] = true;  // ch5 -> Right (1)
    bus.oledPresent[0][6][0] = true;  // ch6 -> Fifth (4)
    bus.oledPresent[0][7][0] = true;  // ch7 -> Third (2)

    Sh1106MuxController ctrl;
    assert(ctrl.ensureReady(bus, 200));
    assert(ctrl.discovery.status == DiscoveryStatus::PentaOled);
    assert(ctrl.discovery.displayCount == 5);
    assert(ctrl.discovery.displays[0].channel == 0);
    assert(ctrl.discovery.displays[1].channel == 5);
    assert(ctrl.discovery.displays[2].channel == 7);
    assert(ctrl.discovery.displays[3].channel == 1);
    assert(ctrl.discovery.displays[4].channel == 6);
    assert(ctrl.sideForDisplay(4) == EyeSide::Fifth);
    assert(ctrl.driverForDisplay(2) == DisplayDriver::Sh1106);
    assert(ctrl.driverForDisplay(3) == DisplayDriver::Ssd1306);
    assert(ctrl.driverForDisplay(4) == DisplayDriver::Ssd1306);
    assert(ctrl.readyMask() == 0x1F);

    ctrl.toggleSwap();
    assert(ctrl.sideForDisplay(0) == EyeSide::Right);
    assert(ctrl.sideForDisplay(1) == EyeSide::Left);
    assert(ctrl.sideForDisplay(2) == EyeSide::Third);
    assert(ctrl.sideForDisplay(3) == EyeSide::Fourth);
    assert(ctrl.sideForDisplay(4) == EyeSide::Fifth);
  }

  // 3. Unsupported 4/5/6 topologies MUST still be refused as AmbiguousOled.
  {
    // Missing ch1 in 5-endpoint scan.
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    bus.oledPresent[0][0][0] = true;
    bus.oledPresent[0][2][0] = true;
    bus.oledPresent[0][4][0] = true;
    bus.oledPresent[0][5][0] = true;
    bus.oledPresent[0][7][0] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
    assert(ctrl.discovery.displayCount == 0);
  }
  {
    // 0x3D on ch1 in 4-endpoint scan.
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    bus.oledPresent[0][0][0] = true;
    bus.oledPresent[0][1][1] = true;  // 0x3D
    bus.oledPresent[0][5][0] = true;
    bus.oledPresent[0][7][0] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
  }
  {
    // Non-0x70 mux with ch0, ch1, ch5, ch7.
    FakeI2cBus bus;
    bus.muxPresent[1] = true;  // 0x71
    bus.oledPresent[1][0][0] = true;
    bus.oledPresent[1][1][0] = true;
    bus.oledPresent[1][5][0] = true;
    bus.oledPresent[1][7][0] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
  }
  {
    // 6 candidates refused.
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    bus.oledPresent[0][0][0] = true;
    bus.oledPresent[0][1][0] = true;
    bus.oledPresent[0][2][0] = true;
    bus.oledPresent[0][4][0] = true;
    bus.oledPresent[0][5][0] = true;
    bus.oledPresent[0][7][0] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
    assert(ctrl.discovery.totalCandidates == 6);
  }
}

void testKnownHexaAndHeptaMouthLayoutsSsd1306_32Init512BTransferAndFaultIsolation() {
  // 1. Known 7-endpoint mux 0x70 layout: ch0,1,2,4,5,6,7 all 0x3C -> HeptaOled (0/5/7/1/6 + 4/2).
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    for (uint8_t ch : {0, 1, 2, 4, 5, 6, 7}) {
      bus.oledPresent[0][ch][0] = true;
    }

    Sh1106MuxController ctrl;
    assert(ctrl.ensureReady(bus, 100));
    assert(ctrl.discovery.status == DiscoveryStatus::HeptaOled);
    assert(ctrl.discovery.displayCount == 7);
    assert(ctrl.discovery.displays[0].channel == 0);
    assert(ctrl.discovery.displays[1].channel == 5);
    assert(ctrl.discovery.displays[2].channel == 7);
    assert(ctrl.discovery.displays[3].channel == 1);
    assert(ctrl.discovery.displays[4].channel == 6);
    assert(ctrl.discovery.displays[5].channel == 4);
    assert(ctrl.discovery.displays[6].channel == 2);

    assert(ctrl.sideForDisplay(5) == EyeSide::Mouth1);
    assert(ctrl.sideForDisplay(6) == EyeSide::Mouth2);
    assert(ctrl.driverForDisplay(5) == DisplayDriver::Ssd1306);
    assert(ctrl.driverForDisplay(6) == DisplayDriver::Ssd1306);
    assert(ctrl.widthForDisplay(5) == 128 && ctrl.heightForDisplay(5) == 32);
    assert(ctrl.pagesForDisplay(5) == 4 && ctrl.bytesForDisplay(5) == 512);
    assert(ctrl.colOffsetForDisplay(5) == 0);
    assert(ctrl.widthForDisplay(6) == 128 && ctrl.heightForDisplay(6) == 32);
    assert(ctrl.pagesForDisplay(6) == 4 && ctrl.bytesForDisplay(6) == 512);
    assert(ctrl.colOffsetForDisplay(6) == 0);
    assert(ctrl.widthForDisplay(4) == 128 && ctrl.heightForDisplay(4) == 64);
    assert(ctrl.pagesForDisplay(4) == 8 && ctrl.bytesForDisplay(4) == 1024);
    assert(ctrl.readyCount() == 7);
    assert(ctrl.readyMask() == 0x7F);

    // Verify exact init sequences: SH1106 (ch0), SSD1306-64 (ch1: A8 3F, DA 12),
    // and SSD1306-32 (ch4/ch2: A8 1F, DA 02).
    bool sawCh0Sh1106 = false;
    bool sawCh1Ssd64 = false;
    bool sawCh4Ssd32 = false;
    bool sawCh2Ssd32 = false;
    uint8_t curMask = 0;
    auto hasPair = [](const std::vector<uint8_t>& v, uint8_t a, uint8_t b) {
      for (size_t i = 1; i + 1 < v.size(); ++i) {
        if (v[i] == a && v[i + 1] == b) return true;
      }
      return false;
    };
    for (const auto& op : bus.ops) {
      if (op.kind == BusOp::Write && op.addr == 0x70 && op.data.size() == 1) {
        curMask = op.data[0];
      } else if (op.kind == BusOp::Write && op.addr == 0x3C && op.data.size() > 15 && op.data[0] == 0x00) {
        if (curMask == (1u << 0)) {
          sawCh0Sh1106 = hasPair(op.data, 0xAD, 0x8B) && hasPair(op.data, 0xA8, 0x3F);
        } else if (curMask == (1u << 1)) {
          sawCh1Ssd64 = hasPair(op.data, 0x8D, 0x14) && hasPair(op.data, 0xA8, 0x3F) &&
                        hasPair(op.data, 0xDA, 0x12);
        } else if (curMask == (1u << 4)) {
          sawCh4Ssd32 = hasPair(op.data, 0x8D, 0x14) && hasPair(op.data, 0xA8, 0x1F) &&
                        hasPair(op.data, 0xDA, 0x02);
        } else if (curMask == (1u << 2)) {
          sawCh2Ssd32 = hasPair(op.data, 0x8D, 0x14) && hasPair(op.data, 0xA8, 0x1F) &&
                        hasPair(op.data, 0xDA, 0x02);
        }
      }
    }
    assert(sawCh0Sh1106 && sawCh1Ssd64 && sawCh4Ssd32 && sawCh2Ssd32);

    // Guarded 512-byte mouth transfer sends ONLY 4 pages (512 bytes) at col=0; <512B buffer rejected.
    std::vector<uint8_t> tooSmall(511, 0xAA);
    assert(!ctrl.pushFrame(bus, 5, tooSmall.data(), tooSmall.size()));

    std::vector<uint8_t> mouth512(512, 0x3C);
    const size_t opsBeforeMouth = bus.ops.size();
    assert(ctrl.pushFrame(bus, 5, mouth512.data(), mouth512.size()));
    int pages = 0;
    size_t sentBytes = 0;
    for (size_t i = opsBeforeMouth; i < bus.ops.size(); ++i) {
      const auto& op = bus.ops[i];
      if (op.kind == BusOp::Write && op.addr == 0x3C && !op.data.empty()) {
        if (op.data[0] == 0x00 && op.data.size() == 4) {
          assert(op.data[1] == uint8_t(0xB0 + pages));
          assert(op.data[2] == 0x10 && op.data[3] == 0x00);
          ++pages;
        } else if (op.data[0] == 0x40) {
          sentBytes += op.data.size() - 1;
        }
      }
    }
    assert(pages == 4 && sentBytes == 512);
    assert(bus.lastFrame[0][4][0].size() == 512);

    // Also verify 3-arg pushFrame on Mouth2 uses native 512-byte bounds safely.
    assert(ctrl.pushFrame(bus, 6, mouth512.data()));
    assert(bus.lastFrame[0][2][0].size() == 512);

    // Swap exchanges 0/1 only; slots 2..6 remain unchanged.
    ctrl.toggleSwap();
    assert(ctrl.sideForDisplay(0) == EyeSide::Right);
    assert(ctrl.sideForDisplay(1) == EyeSide::Left);
    assert(ctrl.sideForDisplay(5) == EyeSide::Mouth1);
    assert(ctrl.sideForDisplay(6) == EyeSide::Mouth2);
    ctrl.setSwapped(false);

    // Per-slot fault isolation: unplugging Mouth1 (ch4) leaves Mouth2 (ch2) & eyes 0..4 healthy.
    uint8_t eye1024[1024] = {};
    bus.oledPresent[0][4][0] = false;
    for (int i = 0; i < kMaxConsecutiveFrameErrors; ++i) {
      assert(!ctrl.pushFrame(bus, 5, mouth512.data(), mouth512.size()));
      assert(ctrl.pushFrame(bus, 6, mouth512.data(), mouth512.size()));
      assert(ctrl.pushFrame(bus, 0, eye1024, sizeof(eye1024)));
    }
    assert(!ctrl.isDisplayReady(5));
    assert(ctrl.isDisplayReady(6));
    assert(ctrl.isDisplayReady(0));
    assert(ctrl.readyMask() == 0x5F);
    assert(ctrl.displayStats[6].i2cErrors == 0);
    assert(ctrl.displayStats[0].i2cErrors == 0);

    // Reconnect Mouth1 -> recovers after retry cooldown.
    bus.oledPresent[0][4][0] = true;
    assert(ctrl.ensureReady(bus, 100 + kDisplayRetryMs));
    assert(ctrl.isDisplayReady(5));
    assert(ctrl.readyMask() == 0x7F);
  }

  // 2. Five + ch4 only (HexaOled): slot 5 is Mouth1 (ch4, 128x32).
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    for (uint8_t ch : {0, 1, 4, 5, 6, 7}) bus.oledPresent[0][ch][0] = true;
    Sh1106MuxController ctrl;
    assert(ctrl.ensureReady(bus, 50));
    assert(ctrl.discovery.status == DiscoveryStatus::HexaOled);
    assert(ctrl.discovery.displayCount == 6);
    assert(ctrl.discovery.displays[5].channel == 4);
    assert(ctrl.sideForDisplay(5) == EyeSide::Mouth1);
    assert(ctrl.bytesForDisplay(5) == 512);
    assert(ctrl.readyMask() == 0x3F);
  }

  // 3. Five + ch2 only (HexaOled): slot 5 preserves Mouth2 role (ch2, 128x32) when Mouth1 absent!
  {
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    for (uint8_t ch : {0, 1, 2, 5, 6, 7}) bus.oledPresent[0][ch][0] = true;
    Sh1106MuxController ctrl;
    assert(ctrl.ensureReady(bus, 50));
    assert(ctrl.discovery.status == DiscoveryStatus::HexaOled);
    assert(ctrl.discovery.displayCount == 6);
    assert(ctrl.discovery.displays[5].channel == 2);
    assert(ctrl.sideForDisplay(5) == EyeSide::Mouth2);
    assert(ctrl.bytesForDisplay(5) == 512);
  }

  // 4. Invalid 6/7/8+ layouts MUST be refused as AmbiguousOled.
  {
    // Unknown 6-OLED layout with ch3 instead of ch4/ch2.
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    for (uint8_t ch : {0, 1, 3, 5, 6, 7}) bus.oledPresent[0][ch][0] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
  }
  {
    // Unknown 7-OLED layout with ch3 instead of ch4.
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    for (uint8_t ch : {0, 1, 2, 3, 5, 6, 7}) bus.oledPresent[0][ch][0] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
  }
  {
    // 7-OLED layout with 0x3D on Mouth2.
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    for (uint8_t ch : {0, 1, 4, 5, 6, 7}) bus.oledPresent[0][ch][0] = true;
    bus.oledPresent[0][2][1] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
  }
  {
    // 8-OLED layout refused.
    FakeI2cBus bus;
    bus.muxPresent[0] = true;
    for (uint8_t ch = 0; ch < 8; ++ch) bus.oledPresent[0][ch][0] = true;
    Sh1106MuxController ctrl;
    assert(!ctrl.ensureReady(bus, 10));
    assert(ctrl.discovery.status == DiscoveryStatus::AmbiguousOled);
    assert(ctrl.discovery.totalCandidates == 8);
  }
}

void testFailedMuxIsolationRejectsThreeValidOleds() {
  FakeI2cBus bus;
  bus.muxPresent[0] = true;
  bus.muxPresent[1] = true;
  bus.oledPresent[0][0][0] = true;
  bus.oledPresent[0][5][0] = true;
  bus.oledPresent[0][7][0] = true;
  // A second acknowledged mux cannot be isolated or scanned reliably.
  // Its missing responses must not turn an incomplete scan into TripleOled/DualOled/UniqueOled.
  bus.nackOnWriteToAddr[0x71] = true;
  const auto result = discoverMuxAndOled(bus);
  assert(result.probeErrors > 0);
  assert(result.status == DiscoveryStatus::BusError);
  assert(result.displayCount == 0);
  assert(!result.hasSelected);
}

}  // namespace

int main() {
  testFailedMuxIsolationRejectsThreeValidOleds();
  testInvalidChannelCannotShiftUB();
  testNoMuxPresent();
  testChannelIsolationAndDirtyMuxReset();
  testMuxPresentNoOled();
  testDualEqualAddressDisplaysMapDeterministicLeftRightAndIsolateTransfers();
  testTripleEqualAddressDisplaysAndSwapThirdStable();
  testMoreThanThreeCandidatesRejectedVisibly();
  testMuxChannelSelectedBeforeInitAndTransferAndBoundedRecovery();
  testDualOledSingleEndpointFailureDoesNotChangeSurvivingEyeAndRecovers();
  testTripleOledSingleEndpointFailurePreservesAllRolesAndRecovers();
  testKnownQuadAndPentaMux0x70LayoutsAndSsd1306Transport();
  testKnownHexaAndHeptaMouthLayoutsSsd1306_32Init512BTransferAndFaultIsolation();
  std::puts("PASS hepta/hexa/penta/quad/triple/dual/single mux discovery, channel isolation, ambiguity, SSD1306-32/64 & SH1106 transport, 512B bounds, error recovery, and UB shift guard");
  return 0;
}
