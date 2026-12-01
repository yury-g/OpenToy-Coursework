// SPDX-License-Identifier: MIT
#pragma once
#include "Metadata.h"
#include <cstddef>
#include <cstdint>

namespace xiao_qwiic {

constexpr uint8_t kMuxAddrMin = 0x70;
constexpr uint8_t kMuxAddrMax = 0x77;
constexpr uint8_t kMaxMuxes = 8;
constexpr uint8_t kMaxChannels = 8;
constexpr uint8_t kOledAddrPrimary = 0x3C;
constexpr uint8_t kOledAddrSecondary = 0x3D;
constexpr uint8_t kSh1106ColOffset = 2;
constexpr size_t kMaxCandidates = 16;
constexpr size_t kSh1106ChunkBytes = 64;

constexpr uint32_t kDiscoveryRetryMs = 1000;
constexpr uint32_t kDisplayRetryMs = 1000;
constexpr uint8_t kMaxConsecutiveFrameErrors = 3;

class I2cBus {
 public:
  virtual ~I2cBus() = default;
  virtual bool setClock(uint32_t hz) = 0;
  virtual bool probe(uint8_t addr) = 0;
  virtual bool write(uint8_t addr, const uint8_t* data, size_t len) = 0;
  virtual void delayMs(uint32_t ms) = 0;
};

struct OledCandidate {
  uint8_t muxAddr = 0;
  uint8_t channel = 0;
  uint8_t oledAddr = 0;
};

enum class DiscoveryStatus : uint8_t {
  NotScanned = 0,
  NoMux = 1,
  NoOled = 2,
  UniqueOled = 3,
  AmbiguousOled = 4,
  BusError = 5,
};

inline const char* discoveryStatusName(DiscoveryStatus s) {
  switch (s) {
    case DiscoveryStatus::NotScanned: return "not_scanned";
    case DiscoveryStatus::NoMux: return "no_mux";
    case DiscoveryStatus::NoOled: return "no_oled";
    case DiscoveryStatus::UniqueOled: return "unique_oled";
    case DiscoveryStatus::AmbiguousOled: return "ambiguous_oled";
    case DiscoveryStatus::BusError: return "bus_error";
  }
  return "unknown";
}

struct DiscoveryResult {
  DiscoveryStatus status = DiscoveryStatus::NotScanned;
  uint8_t muxCount = 0;
  uint8_t muxAddrs[kMaxMuxes] = {};
  uint8_t candidateCount = 0;
  uint16_t totalCandidates = 0;
  OledCandidate candidates[kMaxCandidates] = {};
  bool hasSelected = false;
  OledCandidate selected{};
  uint32_t probeErrors = 0;
};

struct TransferStats {
  uint32_t frameAttempts = 0;
  uint32_t framesOk = 0;
  uint32_t i2cErrors = 0;
  uint8_t consecutiveErrors = 0;
  bool initialized = false;
  bool discoveryTried = false;
  bool initTried = false;
  uint32_t lastDiscoveryMs = 0;
  uint32_t lastInitAttemptMs = 0;
};

inline constexpr bool isValidMuxAddr(uint8_t addr) {
  return addr >= kMuxAddrMin && addr <= kMuxAddrMax;
}

inline constexpr bool isValidChannel(uint8_t ch) {
  return ch < kMaxChannels;
}

inline constexpr uint8_t channelMask(uint8_t ch) {
  return isValidChannel(ch) ? uint8_t(1u << ch) : 0;
}

inline bool disableAllMuxChannels(I2cBus& bus, uint8_t muxAddr) {
  if (!isValidMuxAddr(muxAddr)) return false;
  const uint8_t zero = 0x00;
  return bus.write(muxAddr, &zero, 1);
}

inline bool selectMuxChannel(I2cBus& bus, uint8_t muxAddr, uint8_t ch) {
  if (!isValidMuxAddr(muxAddr) || !isValidChannel(ch)) return false;
  const uint8_t mask = channelMask(ch);
  return bus.write(muxAddr, &mask, 1);
}

inline DiscoveryResult discoverMuxAndOled(I2cBus& bus) {
  DiscoveryResult res;
  if (!bus.setClock(kProbeClockHz)) {
    res.status = DiscoveryStatus::BusError;
    res.probeErrors = 1;
    return res;
  }

  // Scan ONLY standard TCA9548A mux addresses 0x70..0x77 and clear stale channel masks.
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

  if (res.muxCount == 0) {
    res.status = DiscoveryStatus::NoMux;
    return res;
  }

  // Scan downstream channels 0..7 separately with all other channels disabled.
  static constexpr uint8_t kOledCandidates[2] = {kOledAddrPrimary, kOledAddrSecondary};
  for (uint8_t m = 0; m < res.muxCount; ++m) {
    const uint8_t muxAddr = res.muxAddrs[m];
    for (uint8_t ch = 0; ch < kMaxChannels; ++ch) {
      if (!selectMuxChannel(bus, muxAddr, ch)) {
        ++res.probeErrors;
        continue;
      }
      for (uint8_t oledAddr : kOledCandidates) {
        if (bus.probe(oledAddr)) {
          ++res.totalCandidates;
          if (res.candidateCount < kMaxCandidates) {
            res.candidates[res.candidateCount++] = OledCandidate{muxAddr, ch, oledAddr};
          }
        }
      }
    }
    if (!disableAllMuxChannels(bus, muxAddr)) {
      ++res.probeErrors;
    }
  }

  if (res.probeErrors > 0) {
    // An incomplete/isolation-failed scan cannot establish uniqueness.
    res.status = DiscoveryStatus::BusError;
  } else if (res.totalCandidates == 0) {
    res.status = DiscoveryStatus::NoOled;
  } else if (res.totalCandidates == 1) {
    res.status = DiscoveryStatus::UniqueOled;
    res.hasSelected = true;
    res.selected = res.candidates[0];
  } else {
    res.status = DiscoveryStatus::AmbiguousOled;
    res.hasSelected = false;
  }
  return res;
}

class Sh1106MuxController {
 public:
  DiscoveryResult discovery;
  TransferStats stats;
  uint32_t transferClockHz = kTransferClockHz;

  void requestRescan() {
    discovery = DiscoveryResult{};
    stats.discoveryTried = false;
    stats.initTried = false;
    stats.initialized = false;
    stats.consecutiveErrors = 0;
  }

  bool selectActiveChannel(I2cBus& bus) const {
    if (!discovery.hasSelected) return false;
    for (uint8_t m = 0; m < discovery.muxCount; ++m) {
      if (discovery.muxAddrs[m] != discovery.selected.muxAddr) {
        if (!disableAllMuxChannels(bus, discovery.muxAddrs[m])) return false;
      }
    }
    return selectMuxChannel(bus, discovery.selected.muxAddr, discovery.selected.channel);
  }

  bool initSelectedDisplay(I2cBus& bus) {
    if (!discovery.hasSelected) return false;
    if (!bus.setClock(kProbeClockHz)) {
      recordError();
      return false;
    }
    if (!selectActiveChannel(bus)) {
      recordError();
      return false;
    }

    // SH1106G init command sequence matching Adafruit_SH1106G (page mode, col offset 2).
    static constexpr uint8_t kInitCmds[] = {
        0x00,        // Co=0, D/C#=0 command stream
        0xAE,        // Display OFF
        0xD5, 0x80,  // Display clock divide
        0xA8, 0x3F,  // Multiplex 64
        0xD3, 0x00,  // Display offset 0
        0x40,        // Start line 0
        0xAD, 0x8B,  // Internal DC/DC enable
        0xA1,        // Segment remap
        0xC8,        // COM scan dec
        0xDA, 0x12,  // COM pins
        0x81, 0xFF,  // Contrast
        0xD9, 0x1F,  // Precharge
        0xDB, 0x40,  // VCOM detect
        0x33,        // VPP 9V
        0xA6,        // Normal display
        0x20, 0x10,  // Page addressing mode
        0xA4,        // Resume RAM display
    };
    if (!bus.write(discovery.selected.oledAddr, kInitCmds, sizeof(kInitCmds))) {
      recordError();
      return false;
    }
    bus.delayMs(100);
    static constexpr uint8_t kDisplayOn[] = {0x00, 0xAF};
    if (!bus.write(discovery.selected.oledAddr, kDisplayOn, sizeof(kDisplayOn))) {
      recordError();
      return false;
    }

    stats.initialized = true;
    stats.consecutiveErrors = 0;
    return true;
  }

  bool pushFrame(I2cBus& bus, const uint8_t* mono1024) {
    if (!discovery.hasSelected || !stats.initialized || !mono1024) return false;
    ++stats.frameAttempts;

    if (!bus.setClock(transferClockHz)) {
      recordError();
      return false;
    }
    if (!selectActiveChannel(bus)) {
      recordError();
      return false;
    }

    const uint8_t addr = discovery.selected.oledAddr;
    uint8_t packet[1 + kSh1106ChunkBytes] = {};
    packet[0] = 0x40;  // Co=0, D/C#=1 data stream

    for (uint8_t page = 0; page < 8; ++page) {
      const uint8_t pageCmd[4] = {
          0x00,
          uint8_t(0xB0u + page),
          uint8_t(0x10u + (kSh1106ColOffset >> 4)),
          uint8_t(kSh1106ColOffset & 0x0Fu),
      };
      if (!bus.write(addr, pageCmd, sizeof(pageCmd))) {
        recordError();
        return false;
      }
      const uint8_t* src = mono1024 + size_t(page) * kWidth;
      for (size_t offset = 0; offset < kWidth; offset += kSh1106ChunkBytes) {
        const size_t chunk = (kWidth - offset) < kSh1106ChunkBytes ? (kWidth - offset) : kSh1106ChunkBytes;
        for (size_t i = 0; i < chunk; ++i) {
          packet[1 + i] = src[offset + i];
        }
        if (!bus.write(addr, packet, 1 + chunk)) {
          recordError();
          return false;
        }
      }
    }

    ++stats.framesOk;
    stats.consecutiveErrors = 0;
    return true;
  }

  bool ensureReady(I2cBus& bus, uint32_t nowMs) {
    if (!discovery.hasSelected) {
      if (!stats.discoveryTried || uint32_t(nowMs - stats.lastDiscoveryMs) >= kDiscoveryRetryMs) {
        stats.discoveryTried = true;
        stats.lastDiscoveryMs = nowMs;
        discovery = discoverMuxAndOled(bus);
        stats.initTried = false;
        stats.initialized = false;
      }
      if (!discovery.hasSelected) return false;
    }

    if (!stats.initialized) {
      if (!stats.initTried || uint32_t(nowMs - stats.lastInitAttemptMs) >= kDisplayRetryMs) {
        stats.initTried = true;
        stats.lastInitAttemptMs = nowMs;
        if (!initSelectedDisplay(bus) && stats.consecutiveErrors >= kMaxConsecutiveFrameErrors) {
          // Force full mux re-discovery on repeated init failure in case wiring moved.
          discovery.hasSelected = false;
        }
      }
    }
    return stats.initialized;
  }

 private:
  void recordError() {
    ++stats.i2cErrors;
    if (stats.consecutiveErrors < 255) ++stats.consecutiveErrors;
    if (stats.consecutiveErrors >= kMaxConsecutiveFrameErrors) {
      stats.initialized = false;
    }
  }
};

}  // namespace xiao_qwiic
