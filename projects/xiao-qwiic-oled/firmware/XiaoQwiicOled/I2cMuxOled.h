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
constexpr uint8_t kSsd1306ColOffset = 0;
constexpr size_t kMaxCandidates = 16;
constexpr uint8_t kMaxDisplays = 7;
constexpr uint8_t kMouth1Channel = 4;
constexpr uint8_t kMouth2Channel = 2;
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
  virtual bool read(uint8_t addr, uint8_t* data, size_t len) = 0;
  virtual void delayMs(uint32_t ms) = 0;
  virtual void delayUs(uint32_t us) = 0;
};

struct OledCandidate {
  uint8_t muxAddr = 0;
  uint8_t channel = 0;
  uint8_t oledAddr = 0;
};

enum class EyeSide : uint8_t {
  WholeFace = 0,
  Left = 1,
  Right = 2,
  Third = 3,
  Fourth = 4,
  Fifth = 5,
  Mouth1 = 6,
  Mouth2 = 7,
};

inline constexpr bool isMouthRole(EyeSide side) {
  return side == EyeSide::Mouth1 || side == EyeSide::Mouth2;
}

inline const char* eyeSideName(EyeSide side) {
  switch (side) {
    case EyeSide::WholeFace: return "whole";
    case EyeSide::Left: return "left";
    case EyeSide::Right: return "right";
    case EyeSide::Third: return "third";
    case EyeSide::Fourth: return "fourth";
    case EyeSide::Fifth: return "fifth";
    case EyeSide::Mouth1: return "mouth1";
    case EyeSide::Mouth2: return "mouth2";
  }
  return "unknown";
}

enum class DisplayDriver : uint8_t {
  Sh1106 = 0,
  Ssd1306 = 1,
};

inline const char* displayDriverName(DisplayDriver d) {
  return d == DisplayDriver::Ssd1306 ? "ssd1306" : "sh1106";
}

inline const char* displayDriverShort(DisplayDriver d) {
  return d == DisplayDriver::Ssd1306 ? "ssd" : "sh";
}

struct DisplaySpec {
  EyeSide role = EyeSide::WholeFace;
  DisplayDriver driver = DisplayDriver::Sh1106;
  uint16_t width = kWidth;
  uint16_t height = kHeight;
  uint8_t pages = 8;
  size_t bytes = kMonoBytes;
  uint8_t colOffset = kSh1106ColOffset;
};

enum class DiscoveryStatus : uint8_t {
  NotScanned = 0,
  NoMux = 1,
  NoOled = 2,
  UniqueOled = 3,
  DualOled = 4,
  AmbiguousOled = 5,
  BusError = 6,
  TripleOled = 7,
  QuadOled = 8,
  PentaOled = 9,
  HexaOled = 10,
  HeptaOled = 11,
};

inline const char* discoveryStatusName(DiscoveryStatus s) {
  switch (s) {
    case DiscoveryStatus::NotScanned: return "not_scanned";
    case DiscoveryStatus::NoMux: return "no_mux";
    case DiscoveryStatus::NoOled: return "no_oled";
    case DiscoveryStatus::UniqueOled: return "unique_oled";
    case DiscoveryStatus::DualOled: return "dual_oled";
    case DiscoveryStatus::AmbiguousOled: return "ambiguous_oled";
    case DiscoveryStatus::BusError: return "bus_error";
    case DiscoveryStatus::TripleOled: return "triple_oled";
    case DiscoveryStatus::QuadOled: return "quad_oled";
    case DiscoveryStatus::PentaOled: return "penta_oled";
    case DiscoveryStatus::HexaOled: return "hexa_oled";
    case DiscoveryStatus::HeptaOled: return "hepta_oled";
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
  uint8_t displayCount = 0;
  OledCandidate displays[kMaxDisplays] = {};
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

  // Scan downstream channels 0..7 in deterministic ascending (mux, channel, oledAddr) order
  // with all other channels disabled.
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
    // An incomplete/isolation-failed scan cannot establish valid screen mapping.
    res.status = DiscoveryStatus::BusError;
  } else if (res.totalCandidates == 0) {
    res.status = DiscoveryStatus::NoOled;
  } else if (res.totalCandidates == 1) {
    res.status = DiscoveryStatus::UniqueOled;
    res.displayCount = 1;
    res.displays[0] = res.candidates[0];
    res.hasSelected = true;
    res.selected = res.candidates[0];
  } else if (res.totalCandidates == 2) {
    res.status = DiscoveryStatus::DualOled;
    res.displayCount = 2;
    res.displays[0] = res.candidates[0];
    res.displays[1] = res.candidates[1];
    res.hasSelected = true;
    res.selected = res.candidates[0];
  } else if (res.totalCandidates == 3) {
    res.status = DiscoveryStatus::TripleOled;
    res.displayCount = 3;
    res.displays[0] = res.candidates[0];
    res.displays[1] = res.candidates[1];
    res.displays[2] = res.candidates[2];
    res.hasSelected = true;
    res.selected = res.candidates[0];
  } else if ((res.totalCandidates >= 4 && res.totalCandidates <= 7) &&
             res.muxCount == 1 && res.muxAddrs[0] == kMuxAddrMin &&
             res.candidateCount == res.totalCandidates) {
    // Only recognize known mux 0x70 layouts (all 0x3C):
    // - 4 OLEDs (QuadOled): ch0, ch5, ch7, ch1
    // - 5 OLEDs (PentaOled): ch0, ch5, ch7, ch1 + one extra in {2, 3, 4, 6}
    // - 6 OLEDs (HexaOled): fixed five eyes {0, 5, 7, 1, 6} + either ch4 (Mouth1) or ch2 (Mouth2)
    // - 7 OLEDs (HeptaOled): fixed five eyes {0, 5, 7, 1, 6} + ch4 (Mouth1) + ch2 (Mouth2)
    int idxByCh[kMaxChannels] = {-1, -1, -1, -1, -1, -1, -1, -1};
    bool validSet = true;
    int extraIdx = -1;
    for (uint8_t i = 0; i < res.candidateCount; ++i) {
      const auto& c = res.candidates[i];
      if (c.muxAddr != kMuxAddrMin || c.oledAddr != kOledAddrPrimary ||
          c.channel >= kMaxChannels || idxByCh[c.channel] >= 0) {
        validSet = false;
        break;
      }
      idxByCh[c.channel] = int(i);
      if (c.channel != 0 && c.channel != 1 && c.channel != 5 && c.channel != 7) {
        if (extraIdx < 0) extraIdx = int(i);
      }
    }

    const bool hasBase4 = validSet && idxByCh[0] >= 0 && idxByCh[1] >= 0 &&
                          idxByCh[5] >= 0 && idxByCh[7] >= 0;
    if (hasBase4 && res.totalCandidates == 4 && extraIdx < 0) {
      res.displays[0] = res.candidates[idxByCh[0]];
      res.displays[1] = res.candidates[idxByCh[5]];
      res.displays[2] = res.candidates[idxByCh[7]];
      res.displays[3] = res.candidates[idxByCh[1]];
      res.status = DiscoveryStatus::QuadOled;
      res.displayCount = 4;
      res.hasSelected = true;
      res.selected = res.displays[0];
    } else if (hasBase4 && res.totalCandidates == 5 && extraIdx >= 0) {
      res.displays[0] = res.candidates[idxByCh[0]];
      res.displays[1] = res.candidates[idxByCh[5]];
      res.displays[2] = res.candidates[idxByCh[7]];
      res.displays[3] = res.candidates[idxByCh[1]];
      res.displays[4] = res.candidates[extraIdx];
      res.status = DiscoveryStatus::PentaOled;
      res.displayCount = 5;
      res.hasSelected = true;
      res.selected = res.displays[0];
    } else if (hasBase4 && idxByCh[6] >= 0 && idxByCh[3] < 0 &&
               res.totalCandidates == 6 &&
               ((idxByCh[kMouth1Channel] >= 0) != (idxByCh[kMouth2Channel] >= 0))) {
      res.displays[0] = res.candidates[idxByCh[0]];
      res.displays[1] = res.candidates[idxByCh[5]];
      res.displays[2] = res.candidates[idxByCh[7]];
      res.displays[3] = res.candidates[idxByCh[1]];
      res.displays[4] = res.candidates[idxByCh[6]];
      res.displays[5] = res.candidates[idxByCh[kMouth1Channel] >= 0 ? idxByCh[kMouth1Channel]
                                                                    : idxByCh[kMouth2Channel]];
      res.status = DiscoveryStatus::HexaOled;
      res.displayCount = 6;
      res.hasSelected = true;
      res.selected = res.displays[0];
    } else if (hasBase4 && idxByCh[6] >= 0 && idxByCh[3] < 0 &&
               res.totalCandidates == 7 &&
               idxByCh[kMouth1Channel] >= 0 && idxByCh[kMouth2Channel] >= 0) {
      res.displays[0] = res.candidates[idxByCh[0]];
      res.displays[1] = res.candidates[idxByCh[5]];
      res.displays[2] = res.candidates[idxByCh[7]];
      res.displays[3] = res.candidates[idxByCh[1]];
      res.displays[4] = res.candidates[idxByCh[6]];
      res.displays[5] = res.candidates[idxByCh[kMouth1Channel]];
      res.displays[6] = res.candidates[idxByCh[kMouth2Channel]];
      res.status = DiscoveryStatus::HeptaOled;
      res.displayCount = 7;
      res.hasSelected = true;
      res.selected = res.displays[0];
    } else {
      res.status = DiscoveryStatus::AmbiguousOled;
      res.displayCount = 0;
      res.hasSelected = false;
    }
  } else {
    // Unsupported 4..7 or >= 8 OLED endpoints are ambiguous; refuse arbitrary selection.
    res.status = DiscoveryStatus::AmbiguousOled;
    res.displayCount = 0;
    res.hasSelected = false;
  }
  return res;
}

class Sh1106MuxController {
 public:
  DiscoveryResult discovery;
  TransferStats displayStats[kMaxDisplays];
  TransferStats stats;
  bool swapped = false;
  bool discoveryTried = false;
  uint32_t lastDiscoveryMs = 0;
  uint32_t transferClockHz = kTransferClockHz;

  void toggleSwap() { swapped = !swapped; }
  void setSwapped(bool nextSwapped) { swapped = nextSwapped; }

  EyeSide sideForDisplay(uint8_t idx) const {
    if (discovery.displayCount <= 1 || idx >= discovery.displayCount || idx >= kMaxDisplays) {
      return EyeSide::WholeFace;
    }
    if (idx == 2) return EyeSide::Third;
    if (idx == 3) return EyeSide::Fourth;
    if (idx == 4) return EyeSide::Fifth;
    if (idx >= 5) {
      return (discovery.displays[idx].channel == kMouth2Channel) ? EyeSide::Mouth2 : EyeSide::Mouth1;
    }
    const bool isLeft = (idx == 0) ? !swapped : swapped;
    return isLeft ? EyeSide::Left : EyeSide::Right;
  }

  unsigned eyeIndexForDisplay(uint8_t idx) const {
    const EyeSide side = sideForDisplay(idx);
    if (side == EyeSide::Right) return 1u;
    if (side == EyeSide::Third) return 2u;
    if (side == EyeSide::Fourth) return 3u;
    if (side == EyeSide::Fifth) return 4u;
    return 0u;
  }

  DisplayDriver driverForDisplay(uint8_t idx) const {
    if (idx >= 3 && (discovery.status == DiscoveryStatus::QuadOled ||
                     discovery.status == DiscoveryStatus::PentaOled ||
                     discovery.status == DiscoveryStatus::HexaOled ||
                     discovery.status == DiscoveryStatus::HeptaOled)) {
      return DisplayDriver::Ssd1306;
    }
    return DisplayDriver::Sh1106;
  }

  DisplaySpec specForDisplay(uint8_t idx) const {
    const EyeSide role = sideForDisplay(idx);
    const DisplayDriver drv = driverForDisplay(idx);
    if (isMouthRole(role)) {
      return DisplaySpec{role, DisplayDriver::Ssd1306, kMouthWidth, kMouthHeight, kMouthPages,
                         kMouthMonoBytes, kSsd1306ColOffset};
    }
    return DisplaySpec{role, drv, kWidth, kHeight, 8, kMonoBytes,
                       drv == DisplayDriver::Ssd1306 ? kSsd1306ColOffset : kSh1106ColOffset};
  }

  uint16_t widthForDisplay(uint8_t idx) const { return specForDisplay(idx).width; }
  uint16_t heightForDisplay(uint8_t idx) const { return specForDisplay(idx).height; }
  uint8_t pagesForDisplay(uint8_t idx) const { return specForDisplay(idx).pages; }
  size_t bytesForDisplay(uint8_t idx) const { return specForDisplay(idx).bytes; }
  uint8_t colOffsetForDisplay(uint8_t idx) const { return specForDisplay(idx).colOffset; }

  bool isDisplayReady(uint8_t idx) const {
    return idx < discovery.displayCount && displayStats[idx].initialized;
  }

  uint8_t readyCount() const {
    uint8_t count = 0;
    for (uint8_t i = 0; i < discovery.displayCount && i < kMaxDisplays; ++i) {
      if (displayStats[i].initialized) ++count;
    }
    return count;
  }

  uint8_t readyMask() const {
    uint8_t mask = 0;
    for (uint8_t i = 0; i < discovery.displayCount && i < kMaxDisplays; ++i) {
      if (displayStats[i].initialized) mask |= uint8_t(1u << i);
    }
    return mask;
  }

  void requestRescan() {
    discovery = DiscoveryResult{};
    for (uint8_t i = 0; i < kMaxDisplays; ++i) {
      displayStats[i] = TransferStats{};
    }
    discoveryTried = false;
    lastDiscoveryMs = 0;
    syncAggregateStats();
  }

  bool selectDisplayChannel(I2cBus& bus, uint8_t idx) const {
    if (idx >= discovery.displayCount || idx >= kMaxDisplays) return false;
    const OledCandidate& target = discovery.displays[idx];
    for (uint8_t m = 0; m < discovery.muxCount; ++m) {
      if (discovery.muxAddrs[m] != target.muxAddr) {
        if (!disableAllMuxChannels(bus, discovery.muxAddrs[m])) return false;
      }
    }
    return selectMuxChannel(bus, target.muxAddr, target.channel);
  }

  bool selectActiveChannel(I2cBus& bus) const { return selectDisplayChannel(bus, 0); }

  bool initDisplay(I2cBus& bus, uint8_t idx) {
    if (idx >= discovery.displayCount || idx >= kMaxDisplays) return false;
    if (!bus.setClock(kProbeClockHz)) {
      recordError(idx);
      return false;
    }
    if (!selectDisplayChannel(bus, idx)) {
      recordError(idx);
      return false;
    }

    const uint8_t addr = discovery.displays[idx].oledAddr;
    const DisplaySpec spec = specForDisplay(idx);
    if (spec.driver == DisplayDriver::Ssd1306) {
      if (spec.height == kMouthHeight) {
        // Native 128x32 SSD1306 init (Hosyond / LCDWiki SKU:MC091GW: A8=0x1F, DA=0x02,
        // internal charge pump 0x8D 0x14, page mode 0x20 0x02, col offset 0).
        static constexpr uint8_t kSsd1306_128x32InitCmds[] = {
            0x00,        // Co=0, D/C#=0 command stream
            0xAE,        // Display OFF
            0xD5, 0x80,  // Display clock divide
            0xA8, 0x1F,  // Multiplex 32
            0xD3, 0x00,  // Display offset 0
            0x40,        // Start line 0
            0x8D, 0x14,  // Internal charge pump enable
            0x20, 0x02,  // Page addressing mode
            0xA1,        // Segment remap
            0xC8,        // COM scan dec
            0xDA, 0x02,  // COM pins (sequential 128x32)
            0x81, 0xCF,  // Contrast
            0xD9, 0xF1,  // Precharge
            0xDB, 0x40,  // VCOM detect
            0xA4,        // Resume RAM display
            0xA6,        // Normal display
            0x2E,        // Deactivate scroll
        };
        if (!bus.write(addr, kSsd1306_128x32InitCmds, sizeof(kSsd1306_128x32InitCmds))) {
          recordError(idx);
          return false;
        }
      } else {
        // Full 128x64 SSD1306 init (GME12864-11: internal charge pump, page mode, col offset 0).
        static constexpr uint8_t kSsd1306InitCmds[] = {
            0x00,        // Co=0, D/C#=0 command stream
            0xAE,        // Display OFF
            0xD5, 0x80,  // Display clock divide
            0xA8, 0x3F,  // Multiplex 64
            0xD3, 0x00,  // Display offset 0
            0x40,        // Start line 0
            0x8D, 0x14,  // Internal charge pump enable
            0x20, 0x02,  // Page addressing mode
            0xA1,        // Segment remap
            0xC8,        // COM scan dec
            0xDA, 0x12,  // COM pins
            0x81, 0xCF,  // Contrast
            0xD9, 0xF1,  // Precharge
            0xDB, 0x40,  // VCOM detect
            0xA4,        // Resume RAM display
            0xA6,        // Normal display
            0x2E,        // Deactivate scroll
        };
        if (!bus.write(addr, kSsd1306InitCmds, sizeof(kSsd1306InitCmds))) {
          recordError(idx);
          return false;
        }
      }
    } else {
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
      if (!bus.write(addr, kInitCmds, sizeof(kInitCmds))) {
        recordError(idx);
        return false;
      }
    }
    bus.delayMs(100);
    static constexpr uint8_t kDisplayOn[] = {0x00, 0xAF};
    if (!bus.write(addr, kDisplayOn, sizeof(kDisplayOn))) {
      recordError(idx);
      return false;
    }

    displayStats[idx].initialized = true;
    displayStats[idx].consecutiveErrors = 0;
    syncAggregateStats();
    return true;
  }

  bool initSelectedDisplay(I2cBus& bus) { return initDisplay(bus, 0); }

  bool pushFrame(I2cBus& bus, uint8_t idx, const uint8_t* monoBuf, size_t bufBytes) {
    if (idx >= discovery.displayCount || idx >= kMaxDisplays || !displayStats[idx].initialized || !monoBuf) {
      return false;
    }
    const DisplaySpec spec = specForDisplay(idx);
    if (bufBytes < spec.bytes) {
      return false;
    }
    ++displayStats[idx].frameAttempts;

    if (!bus.setClock(transferClockHz)) {
      recordError(idx);
      return false;
    }
    if (!selectDisplayChannel(bus, idx)) {
      recordError(idx);
      return false;
    }

    const uint8_t addr = discovery.displays[idx].oledAddr;
    const uint8_t colOffset = spec.colOffset;
    uint8_t packet[1 + kSh1106ChunkBytes] = {};
    packet[0] = 0x40;  // Co=0, D/C#=1 data stream

    for (uint8_t page = 0; page < spec.pages; ++page) {
      const uint8_t pageCmd[4] = {
          0x00,
          uint8_t(0xB0u + page),
          uint8_t(0x10u + (colOffset >> 4)),
          uint8_t(colOffset & 0x0Fu),
      };
      if (!bus.write(addr, pageCmd, sizeof(pageCmd))) {
        recordError(idx);
        return false;
      }
      const uint8_t* src = monoBuf + size_t(page) * spec.width;
      for (size_t offset = 0; offset < spec.width; offset += kSh1106ChunkBytes) {
        const size_t chunk = (spec.width - offset) < kSh1106ChunkBytes ? (spec.width - offset) : kSh1106ChunkBytes;
        for (size_t i = 0; i < chunk; ++i) {
          packet[1 + i] = src[offset + i];
        }
        if (!bus.write(addr, packet, 1 + chunk)) {
          recordError(idx);
          return false;
        }
      }
    }

    ++displayStats[idx].framesOk;
    displayStats[idx].consecutiveErrors = 0;
    syncAggregateStats();
    return true;
  }

  bool pushFrame(I2cBus& bus, uint8_t idx, const uint8_t* monoBuf) {
    return pushFrame(bus, idx, monoBuf, bytesForDisplay(idx));
  }

  bool pushFrame(I2cBus& bus, const uint8_t* mono1024) { return pushFrame(bus, 0, mono1024); }

  bool ensureReady(I2cBus& bus, uint32_t nowMs) {
    if (discovery.displayCount == 0) {
      if (!discoveryTried || uint32_t(nowMs - lastDiscoveryMs) >= kDiscoveryRetryMs) {
        discoveryTried = true;
        lastDiscoveryMs = nowMs;
        discovery = discoverMuxAndOled(bus);
        for (uint8_t i = 0; i < kMaxDisplays; ++i) {
          displayStats[i] = TransferStats{};
        }
        syncAggregateStats();
      }
      if (discovery.displayCount == 0) return false;
    }

    for (uint8_t i = 0; i < discovery.displayCount && i < kMaxDisplays; ++i) {
      if (!displayStats[i].initialized) {
        if (!displayStats[i].initTried || uint32_t(nowMs - displayStats[i].lastInitAttemptMs) >= kDisplayRetryMs) {
          displayStats[i].initTried = true;
          displayStats[i].lastInitAttemptMs = nowMs;
          if (!initDisplay(bus, i) && discovery.displayCount == 1 &&
              displayStats[i].consecutiveErrors >= kMaxConsecutiveFrameErrors) {
            // In single-display mode, re-scan after repeated init failures in case wiring moved.
            // In dual-display mode, preserve endpoint assignments so one unplugged screen never
            // silently turns the surviving screen into whole-face or the opposite eye.
            discovery.displayCount = 0;
            discovery.hasSelected = false;
            break;
          }
        }
      }
    }
    syncAggregateStats();
    return readyCount() > 0;
  }

 private:
  void recordError(uint8_t idx) {
    if (idx >= kMaxDisplays) return;
    ++displayStats[idx].i2cErrors;
    if (displayStats[idx].consecutiveErrors < 255) ++displayStats[idx].consecutiveErrors;
    if (displayStats[idx].consecutiveErrors >= kMaxConsecutiveFrameErrors) {
      displayStats[idx].initialized = false;
    }
    syncAggregateStats();
  }

  void syncAggregateStats() {
    TransferStats agg;
    agg.discoveryTried = discoveryTried;
    agg.lastDiscoveryMs = lastDiscoveryMs;
    for (uint8_t i = 0; i < kMaxDisplays; ++i) {
      agg.frameAttempts += displayStats[i].frameAttempts;
      agg.framesOk += displayStats[i].framesOk;
      agg.i2cErrors += displayStats[i].i2cErrors;
      if (displayStats[i].consecutiveErrors > agg.consecutiveErrors) {
        agg.consecutiveErrors = displayStats[i].consecutiveErrors;
      }
      if (i < discovery.displayCount && displayStats[i].initialized) {
        agg.initialized = true;
      }
      if (displayStats[i].initTried) agg.initTried = true;
    }
    stats = agg;
  }
};

}  // namespace xiao_qwiic
