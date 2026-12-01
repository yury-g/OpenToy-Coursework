// SPDX-License-Identifier: MIT
#pragma once
#include "Controls.h"
#include "I2cMuxOled.h"
#include "Metadata.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace xiao_qwiic {

// Protocol verified against installed Adafruit seesaw Library v1.7.9
// (Adafruit_seesaw.h, Adafruit_seesaw.cpp, examples/Mini_I2C_Gamepad_QT/Mini_I2C_Gamepad_QT.ino)
// and projects/animatronic-eyes/firmware/AnimatronicEyes/{Feather.cpp,Controls.h}:
// - Address 0x50, product ID (VERSION >> 16) == 5743
// - Status regs: HW_ID (0x00, 0x01, 1B, 250us), VERSION (0x00, 0x02, 4B BE, 250us)
// - GPIO regs: DIRCLR_BULK (0x01, 0x03), BULK (0x01, 0x04, 4B BE, 250us),
//              BULK_SET (0x01, 0x05), PULLENSET (0x01, 0x0B)
// - ADC regs: X = pin 14 (0x09, 0x07+14, 2B BE, 500us), Y = pin 15 (0x09, 0x07+15, 2B BE, 500us)
// - Active-low buttons masked by feather_face::buttonsMask (A=5, B=1, X=6, Y=2, SELECT=0, START=16).
constexpr uint8_t kGamepadAddr = 0x50;
constexpr uint16_t kGamepadProduct = 5743;
constexpr uint32_t kGamepadRetryMs = 1000;
// Accept <200ms age because one 100kHz 128x64 SH1106 full frame takes ~95-100ms on the shared I2C bus.
constexpr uint32_t kGamepadStaleMs = 200;
constexpr uint32_t kGamepadPollIntervalMs = 25;
constexpr int kGamepadMaxAdc = 1023;

constexpr uint8_t kSeesawStatusBase = 0x00;
constexpr uint8_t kSeesawStatusHwId = 0x01;
constexpr uint8_t kSeesawStatusVersion = 0x02;

constexpr uint8_t kSeesawGpioBase = 0x01;
constexpr uint8_t kSeesawGpioDirClrBulk = 0x03;
constexpr uint8_t kSeesawGpioBulk = 0x04;
constexpr uint8_t kSeesawGpioBulkSet = 0x05;
constexpr uint8_t kSeesawGpioPullEnSet = 0x0B;

constexpr uint8_t kSeesawAdcBase = 0x09;
constexpr uint8_t kSeesawAdcChannelOffset = 0x07;
constexpr uint8_t kSeesawAdcPinX = 14;
constexpr uint8_t kSeesawAdcPinY = 15;

constexpr uint32_t kSeesawStatusDelayUs = 250;
constexpr uint32_t kSeesawAdcDelayUs = 500;
constexpr uint32_t kSeesawGpioDelayUs = 250;

inline constexpr bool isValidSeesawHwId(uint8_t hwId) {
  return hwId == 0x55 || (hwId >= 0x84 && hwId <= 0x89);
}

inline bool writeSeesawReg(I2cBus& bus,
                           uint8_t addr,
                           uint8_t regHigh,
                           uint8_t regLow,
                           const uint8_t* data,
                           size_t len) {
  if (len > 8 || (len > 0 && !data)) return false;
  uint8_t buf[10] = {regHigh, regLow};
  for (size_t i = 0; i < len; ++i) {
    buf[2 + i] = data[i];
  }
  return bus.write(addr, buf, 2 + len);
}

inline bool readSeesawReg(I2cBus& bus,
                          uint8_t addr,
                          uint8_t regHigh,
                          uint8_t regLow,
                          uint8_t* data,
                          size_t len,
                          uint32_t delayUs) {
  if (len == 0 || !data) return false;
  const uint8_t prefix[2] = {regHigh, regLow};
  if (!bus.write(addr, prefix, sizeof(prefix))) return false;
  if (delayUs > 0) bus.delayUs(delayUs);
  return bus.read(addr, data, len);
}

enum class GamepadLocation : uint8_t {
  None = 0,
  Root = 1,
  MuxChannel = 2,
};

enum class GamepadDiscoveryStatus : uint8_t {
  NotScanned = 0,
  NoGamepad = 1,
  UniqueGamepad = 2,
  AmbiguousGamepad = 3,
  WrongProduct = 4,
  BusError = 5,
};

inline const char* gamepadStatusName(GamepadDiscoveryStatus s) {
  switch (s) {
    case GamepadDiscoveryStatus::NotScanned: return "not_scanned";
    case GamepadDiscoveryStatus::NoGamepad: return "no_gamepad";
    case GamepadDiscoveryStatus::UniqueGamepad: return "unique_gamepad";
    case GamepadDiscoveryStatus::AmbiguousGamepad: return "ambiguous_gamepad";
    case GamepadDiscoveryStatus::WrongProduct: return "wrong_product";
    case GamepadDiscoveryStatus::BusError: return "bus_error";
  }
  return "unknown";
}

struct GamepadCandidate {
  GamepadLocation location = GamepadLocation::None;
  uint8_t muxAddr = 0;
  uint8_t channel = 0xFF;
  uint8_t addr = kGamepadAddr;
  uint16_t product = 0;
  uint8_t hwId = 0;
};

struct GamepadDiscoveryResult {
  GamepadDiscoveryStatus status = GamepadDiscoveryStatus::NotScanned;
  uint8_t muxCount = 0;
  uint8_t muxAddrs[kMaxMuxes] = {};
  uint8_t candidateCount = 0;
  uint16_t totalCandidates = 0;
  GamepadCandidate candidates[kMaxCandidates] = {};
  bool hasSelected = false;
  GamepadCandidate selected{};
  uint16_t wrongProductCount = 0;
  uint16_t seenProduct = 0;
  uint8_t seenHwId = 0;
  uint32_t probeErrors = 0;
};

struct GamepadInputState {
  int x = 512;
  int y = 512;
  uint32_t buttons = 0;
  bool sampleOk = false;
  uint32_t lastSampleMs = 0;
  uint32_t disconnectGen = 0;
};

struct GamepadStats {
  uint32_t samples = 0;
  uint32_t errors = 0;
  bool connected = false;
  bool discoveryTried = false;
  uint32_t lastAttemptMs = 0;
  bool hasObservedAxes = false;
  int xMin = kGamepadMaxAdc;
  int xMax = 0;
  int yMin = kGamepadMaxAdc;
  int yMax = 0;
  uint32_t buttonsSeen = 0;
};

inline bool qualifySeesaw5743(I2cBus& bus,
                              uint8_t addr,
                              uint8_t& outHwId,
                              uint16_t& outProduct,
                              bool& outReadError) {
  outHwId = 0;
  outProduct = 0;
  outReadError = false;

  uint8_t hwId = 0;
  if (!readSeesawReg(bus, addr, kSeesawStatusBase, kSeesawStatusHwId, &hwId, 1, kSeesawStatusDelayUs)) {
    outReadError = true;
    return false;
  }
  outHwId = hwId;
  if (!isValidSeesawHwId(hwId)) {
    return false;
  }

  uint8_t verBuf[4] = {};
  if (!readSeesawReg(bus, addr, kSeesawStatusBase, kSeesawStatusVersion, verBuf, 4, kSeesawStatusDelayUs)) {
    outReadError = true;
    return false;
  }
  const uint32_t ver = (uint32_t(verBuf[0]) << 24) | (uint32_t(verBuf[1]) << 16) |
                       (uint32_t(verBuf[2]) << 8) | uint32_t(verBuf[3]);
  outProduct = uint16_t(ver >> 16);
  return outProduct == kGamepadProduct;
}

inline GamepadDiscoveryResult discoverGamepad(I2cBus& bus) {
  GamepadDiscoveryResult res;
  if (!bus.setClock(kProbeClockHz)) {
    res.status = GamepadDiscoveryStatus::BusError;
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
    res.status = GamepadDiscoveryStatus::BusError;
    return res;
  }

  // Probe root bus first with all mux channels disabled to deduplicate root devices.
  if (bus.probe(kGamepadAddr)) {
    uint8_t hwId = 0;
    uint16_t product = 0;
    bool readErr = false;
    if (qualifySeesaw5743(bus, kGamepadAddr, hwId, product, readErr)) {
      res.status = GamepadDiscoveryStatus::UniqueGamepad;
      res.totalCandidates = 1;
      res.candidateCount = 1;
      res.candidates[0] = GamepadCandidate{GamepadLocation::Root, 0, 0xFF, kGamepadAddr, product, hwId};
      res.hasSelected = true;
      res.selected = res.candidates[0];
    } else if (readErr) {
      res.status = GamepadDiscoveryStatus::BusError;
      res.probeErrors = 1;
    } else {
      res.status = GamepadDiscoveryStatus::WrongProduct;
      res.wrongProductCount = 1;
      res.seenProduct = product;
      res.seenHwId = hwId;
    }
    return res;
  }

  if (res.muxCount == 0) {
    res.status = GamepadDiscoveryStatus::NoGamepad;
    return res;
  }

  // Otherwise scan each mux channel isolated.
  for (uint8_t m = 0; m < res.muxCount; ++m) {
    const uint8_t muxAddr = res.muxAddrs[m];
    for (uint8_t ch = 0; ch < kMaxChannels; ++ch) {
      if (!selectMuxChannel(bus, muxAddr, ch)) {
        ++res.probeErrors;
        continue;
      }
      if (bus.probe(kGamepadAddr)) {
        uint8_t hwId = 0;
        uint16_t product = 0;
        bool readErr = false;
        if (qualifySeesaw5743(bus, kGamepadAddr, hwId, product, readErr)) {
          ++res.totalCandidates;
          if (res.candidateCount < kMaxCandidates) {
            res.candidates[res.candidateCount++] =
                GamepadCandidate{GamepadLocation::MuxChannel, muxAddr, ch, kGamepadAddr, product, hwId};
          }
        } else if (readErr) {
          ++res.probeErrors;
        } else {
          ++res.wrongProductCount;
          res.seenProduct = product;
          res.seenHwId = hwId;
        }
      }
    }
    if (!disableAllMuxChannels(bus, muxAddr)) {
      ++res.probeErrors;
    }
  }

  if (res.probeErrors > 0) {
    res.status = GamepadDiscoveryStatus::BusError;
  } else if (res.totalCandidates == 1) {
    res.status = GamepadDiscoveryStatus::UniqueGamepad;
    res.hasSelected = true;
    res.selected = res.candidates[0];
  } else if (res.totalCandidates > 1) {
    res.status = GamepadDiscoveryStatus::AmbiguousGamepad;
  } else if (res.wrongProductCount > 0) {
    res.status = GamepadDiscoveryStatus::WrongProduct;
  } else {
    res.status = GamepadDiscoveryStatus::NoGamepad;
  }
  return res;
}

class SeesawGamepadController {
 public:
  GamepadDiscoveryResult discovery;
  GamepadInputState input;
  GamepadStats stats;

  void requestRescan() {
    discovery = GamepadDiscoveryResult{};
    stats.discoveryTried = false;
    stats.connected = false;
    clearInputOnDisconnect();
  }

  bool selectActiveLocation(I2cBus& bus) const {
    if (!discovery.hasSelected) return false;
    if (!bus.setClock(kProbeClockHz)) return false;
    if (discovery.selected.location == GamepadLocation::Root) {
      for (uint8_t m = 0; m < discovery.muxCount; ++m) {
        if (!disableAllMuxChannels(bus, discovery.muxAddrs[m])) return false;
      }
      return true;
    }
    if (discovery.selected.location == GamepadLocation::MuxChannel) {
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
    if (stats.discoveryTried && uint32_t(nowMs - stats.lastAttemptMs) < kGamepadRetryMs) {
      return false;
    }
    stats.discoveryTried = true;
    stats.lastAttemptMs = nowMs;

    discovery = discoverGamepad(bus);
    if (!discovery.hasSelected || discovery.selected.product != kGamepadProduct) {
      if (discovery.status == GamepadDiscoveryStatus::BusError) {
        ++stats.errors;
      }
      stats.connected = false;
      return false;
    }

    if (!configureButtons(bus)) {
      ++stats.errors;
      discovery.hasSelected = false;
      stats.connected = false;
      return false;
    }
    stats.connected = true;
    return true;
  }

  bool sample(I2cBus& bus, uint32_t nowMs) {
    if (!stats.connected || !discovery.hasSelected) return false;
    if (!selectActiveLocation(bus)) {
      markSampleFailure(nowMs);
      return false;
    }

    uint8_t adcXBuf[2] = {};
    uint8_t adcYBuf[2] = {};
    uint8_t gpioBuf[4] = {};
    const uint8_t addr = discovery.selected.addr;
    if (!readSeesawReg(bus, addr, kSeesawAdcBase, kSeesawAdcChannelOffset + kSeesawAdcPinX,
                       adcXBuf, sizeof(adcXBuf), kSeesawAdcDelayUs) ||
        !readSeesawReg(bus, addr, kSeesawAdcBase, kSeesawAdcChannelOffset + kSeesawAdcPinY,
                       adcYBuf, sizeof(adcYBuf), kSeesawAdcDelayUs) ||
        !readSeesawReg(bus, addr, kSeesawGpioBase, kSeesawGpioBulk,
                       gpioBuf, sizeof(gpioBuf), kSeesawGpioDelayUs)) {
      markSampleFailure(nowMs);
      return false;
    }

    const int rawX = (int(adcXBuf[0]) << 8) | int(adcXBuf[1]);
    const int rawY = (int(adcYBuf[0]) << 8) | int(adcYBuf[1]);
    if (rawX > kGamepadMaxAdc || rawY > kGamepadMaxAdc) {
      markSampleFailure(nowMs);
      return false;
    }

    const uint32_t rawGpio = (uint32_t(gpioBuf[0]) << 24) | (uint32_t(gpioBuf[1]) << 16) |
                             (uint32_t(gpioBuf[2]) << 8) | uint32_t(gpioBuf[3]);
    const uint32_t buttons = (~rawGpio) & feather_face::buttonsMask;

    input.x = rawX;
    input.y = rawY;
    input.buttons = buttons;
    input.sampleOk = true;
    input.lastSampleMs = nowMs;

    ++stats.samples;
    if (!stats.hasObservedAxes) {
      stats.hasObservedAxes = true;
      stats.xMin = stats.xMax = rawX;
      stats.yMin = stats.yMax = rawY;
    } else {
      stats.xMin = std::min(stats.xMin, rawX);
      stats.xMax = std::max(stats.xMax, rawX);
      stats.yMin = std::min(stats.yMin, rawY);
      stats.yMax = std::max(stats.yMax, rawY);
    }
    stats.buttonsSeen |= buttons;
    return true;
  }

  bool poll(I2cBus& bus, uint32_t nowMs) {
    if (!stats.connected) {
      if (!ensureReady(bus, nowMs)) return false;
    }
    return sample(bus, nowMs);
  }

  bool isInputValid(uint32_t nowMs) const {
    return stats.connected && input.sampleOk &&
           uint32_t(nowMs - input.lastSampleMs) < kGamepadStaleMs;
  }

  int32_t ageMs(uint32_t nowMs) const {
    if (stats.samples == 0) return -1;
    const uint32_t age = uint32_t(nowMs - input.lastSampleMs);
    return age > 0x7FFFFFFFu ? 0x7FFFFFFF : int32_t(age);
  }

 private:
  bool configureButtons(I2cBus& bus) const {
    if (!discovery.hasSelected || discovery.selected.product != kGamepadProduct) return false;
    if (!selectActiveLocation(bus)) return false;
    const uint8_t maskBytes[4] = {
        uint8_t(feather_face::buttonsMask >> 24),
        uint8_t(feather_face::buttonsMask >> 16),
        uint8_t(feather_face::buttonsMask >> 8),
        uint8_t(feather_face::buttonsMask),
    };
    const uint8_t addr = discovery.selected.addr;
    return writeSeesawReg(bus, addr, kSeesawGpioBase, kSeesawGpioDirClrBulk, maskBytes, 4) &&
           writeSeesawReg(bus, addr, kSeesawGpioBase, kSeesawGpioPullEnSet, maskBytes, 4) &&
           writeSeesawReg(bus, addr, kSeesawGpioBase, kSeesawGpioBulkSet, maskBytes, 4);
  }

  void clearInputOnDisconnect() {
    input.x = 512;
    input.y = 512;
    input.buttons = 0;
    input.sampleOk = false;
    ++input.disconnectGen;
  }

  void markSampleFailure(uint32_t nowMs) {
    ++stats.errors;
    stats.connected = false;
    stats.lastAttemptMs = nowMs;
    discovery.hasSelected = false;
    clearInputOnDisconnect();
  }
};

}  // namespace xiao_qwiic
