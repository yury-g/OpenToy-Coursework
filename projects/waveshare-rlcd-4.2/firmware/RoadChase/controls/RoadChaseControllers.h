// SPDX-License-Identifier: MIT
#pragma once

#include "../Metadata.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace road_chase {

struct I2cBus {
  virtual ~I2cBus() = default;
  virtual bool write(uint8_t addr, const uint8_t* data, size_t len) = 0;
  virtual bool writeRead(uint8_t addr,
                         const uint8_t* tx,
                         size_t txLen,
                         uint8_t* rx,
                         size_t rxLen,
                         uint32_t delayUs) = 0;
  virtual void delayUs(uint32_t us) = 0;
};

struct StickSample {
  bool online = false;
  bool justConnected = false;
  bool buttonDown = false;
  bool clickEdge = false;
  uint16_t rawX = 512;
  uint16_t rawY = 512;
  uint8_t fwMajor = 0;
  uint8_t fwMinor = 0;
  float vx = 0.0f;
  float vy = 0.0f;
};

struct PadEvents {
  bool online = false;
  bool justConnected = false;
  bool a = false;
  bool b = false;
  bool x = false;
  bool y = false;
  bool select = false;
  bool start = false;
  uint32_t downMask = 0;
  uint16_t rawX = 512;
  uint16_t rawY = 512;
  float vx = 0.0f;
  float vy = 0.0f;
};

struct ControllerDiagnostics {
  bool stickOnline = false;
  uint8_t stickFwMajor = 0;
  uint8_t stickFwMinor = 0;
  uint16_t stickRawX = 512;
  uint16_t stickRawY = 512;
  bool stickButtonDown = false;
  uint32_t stickErrors = 0;
  bool padOnline = false;
  uint16_t padProduct = 0;
  uint16_t padRawX = 512;
  uint16_t padRawY = 512;
  uint32_t padErrors = 0;
};

// Dual-I2C controller adapter for SparkFun Qwiic Joystick (0x20, FW 2.6) and
// Adafruit Mini I2C Gamepad with seesaw (#5743, 0x50).
class RoadChaseControllers {
 public:
  static constexpr uint32_t kPollIntervalMs = 10;
  static constexpr uint32_t kPadDebounceMs = 25;
  static constexpr uint32_t kRetryIntervalMs = 1000;
  static constexpr uint32_t kSeesawReadDelayUs = 250;
  static constexpr uint32_t kSeesawAdcDelayUs = 500;
  static constexpr int kDeadzone = 72;

  static float decodeAxis(uint16_t raw) {
    const int clamped = std::max(0, std::min(1023, int(raw)));
    const int delta = clamped - 512;
    if (std::abs(delta) <= kDeadzone) {
      return 0.0f;
    }
    const float scaled = float(delta - (delta > 0 ? kDeadzone : -kDeadzone)) / 439.0f;
    return std::max(-1.0f, std::min(1.0f, scaled));
  }

  bool poll(uint32_t nowMs, I2cBus& bus, StickSample& stickOut, PadEvents& padOut) {
    padOut = PadEvents{};
    if (hasPolled_ && uint32_t(nowMs - lastPollMs_) < kPollIntervalMs) {
      stickOut = lastStick_;
      stickOut.justConnected = false;
      stickOut.clickEdge = false;
      padOut = lastPad_;
      padOut.justConnected = false;
      padOut.a = padOut.b = padOut.x = padOut.y = padOut.select = padOut.start = false;
      return false;
    }
    hasPolled_ = true;
    lastPollMs_ = nowMs;

    if (padOnline_ || !padAttempted_ || uint32_t(nowMs - lastPadAttemptMs_) >= kRetryIntervalMs) {
      padAttempted_ = true;
      lastPadAttemptMs_ = nowMs;
      pollPad(nowMs, bus, padOut);
    } else {
      padOut = lastPad_;
      padOut.justConnected = false;
      padOut.a = padOut.b = padOut.x = padOut.y = padOut.select = padOut.start = false;
    }

    if (stickOnline_ || !stickAttempted_ || uint32_t(nowMs - lastStickAttemptMs_) >= kRetryIntervalMs) {
      stickAttempted_ = true;
      lastStickAttemptMs_ = nowMs;
      pollStick(bus, stickOut);
    } else {
      stickOut = lastStick_;
      stickOut.justConnected = false;
      stickOut.clickEdge = false;
    }
    return true;
  }

  ControllerDiagnostics diagnostics() const {
    ControllerDiagnostics d;
    d.stickOnline = stickOnline_;
    d.stickFwMajor = stickFwMajor_;
    d.stickFwMinor = stickFwMinor_;
    d.stickRawX = stickOnline_ ? lastStick_.rawX : 512;
    d.stickRawY = stickOnline_ ? lastStick_.rawY : 512;
    d.stickButtonDown = stickOnline_ && lastStick_.buttonDown;
    d.stickErrors = stickErrors_;
    d.padOnline = padOnline_;
    d.padProduct = padProduct_;
    d.padRawX = padOnline_ ? lastPad_.rawX : 512;
    d.padRawY = padOnline_ ? lastPad_.rawY : 512;
    d.padErrors = padErrors_;
    return d;
  }

 private:
  bool hasPolled_ = false;
  bool padAttempted_ = false;
  bool stickAttempted_ = false;
  uint32_t lastPollMs_ = 0;
  uint32_t lastPadAttemptMs_ = 0;
  uint32_t lastStickAttemptMs_ = 0;

  bool padOnline_ = false;
  uint32_t candidate_ = 0;
  uint32_t candidateSinceMs_ = 0;
  uint32_t stable_ = 0;
  uint32_t padBootHeldMask_ = 0;
  uint16_t padProduct_ = 0;
  uint32_t padErrors_ = 0;
  PadEvents lastPad_{};

  bool stickOnline_ = false;
  bool stickClickLatched_ = false;
  bool prevStickEffectiveDown_ = false;
  uint8_t stickFwMajor_ = 0;
  uint8_t stickFwMinor_ = 0;
  uint32_t stickErrors_ = 0;
  StickSample lastStick_{};

  bool configurePad(I2cBus& bus) {
    const uint8_t versionReg[2] = {0x00, 0x02};
    uint8_t version[4] = {};
    if (!bus.writeRead(kPadAddr, versionReg, sizeof(versionReg),
                       version, sizeof(version), kSeesawReadDelayUs)) {
      return false;
    }
    const uint16_t product = uint16_t(uint16_t(version[0]) << 8 | version[1]);
    if (product != kPadExpectedProduct) {
      return false;
    }
    padProduct_ = product;

    const uint8_t regs[3] = {0x03, 0x0B, 0x05};
    for (uint8_t reg : regs) {
      const uint8_t cmd[6] = {
          0x01,
          reg,
          uint8_t(kPadMask >> 24),
          uint8_t(kPadMask >> 16),
          uint8_t(kPadMask >> 8),
          uint8_t(kPadMask),
      };
      if (!bus.write(kPadAddr, cmd, sizeof(cmd))) {
        return false;
      }
    }
    return true;
  }

  void resetPadState(uint32_t nowMs, PadEvents& out) {
    padOnline_ = false;
    candidate_ = 0;
    candidateSinceMs_ = nowMs;
    stable_ = 0;
    padBootHeldMask_ = 0;
    lastPad_ = PadEvents{};
    out = PadEvents{};
  }

  void pollPad(uint32_t nowMs, I2cBus& bus, PadEvents& out) {
    const bool wasOnline = padOnline_;
    if (!wasOnline && !configurePad(bus)) {
      ++padErrors_;
      resetPadState(nowMs, out);
      return;
    }

    const uint8_t gpioReg[2] = {0x01, 0x04};
    const uint8_t adcXReg[2] = {kSeesawAdcBase, uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinX)};
    const uint8_t adcYReg[2] = {kSeesawAdcBase, uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinY)};
    uint8_t bytes[4] = {};
    uint8_t adcXBytes[2] = {};
    uint8_t adcYBytes[2] = {};
    if (!bus.writeRead(kPadAddr, gpioReg, sizeof(gpioReg),
                       bytes, sizeof(bytes), kSeesawReadDelayUs) ||
        !bus.writeRead(kPadAddr, adcXReg, sizeof(adcXReg),
                       adcXBytes, sizeof(adcXBytes), kSeesawAdcDelayUs) ||
        !bus.writeRead(kPadAddr, adcYReg, sizeof(adcYReg),
                       adcYBytes, sizeof(adcYBytes), kSeesawAdcDelayUs)) {
      ++padErrors_;
      resetPadState(nowMs, out);
      return;
    }

    const uint16_t padRawX = uint16_t((uint16_t(adcXBytes[0]) << 8) | adcXBytes[1]);
    const uint16_t padRawY = uint16_t((uint16_t(adcYBytes[0]) << 8) | adcYBytes[1]);
    if (padRawX > kSeesawMaxAdc || padRawY > kSeesawMaxAdc) {
      ++padErrors_;
      resetPadState(nowMs, out);
      return;
    }

    const uint32_t levels = (uint32_t(bytes[0]) << 24) |
                            (uint32_t(bytes[1]) << 16) |
                            (uint32_t(bytes[2]) << 8) |
                            uint32_t(bytes[3]);
    const uint32_t rawDown = (~levels) & kPadMask;

    out.online = true;
    out.justConnected = !wasOnline;
    out.rawX = padRawX;
    out.rawY = padRawY;
    // Canonical Gamepad QT (#5743): vx = -decodeAxis(raw14), vy = +decodeAxis(raw15).
    out.vx = -decodeAxis(padRawX);
    out.vy = decodeAxis(padRawY);

    // Buttons already held on boot/reconnect stay masked out until physically released.
    if (!wasOnline) {
      padBootHeldMask_ = rawDown;
      stable_ = candidate_ = 0u;
      candidateSinceMs_ = nowMs;
      padOnline_ = true;
      out.downMask = 0u;
      lastPad_ = out;
      return;
    }

    padBootHeldMask_ &= rawDown;
    const uint32_t down = rawDown & ~padBootHeldMask_;

    if (down != candidate_) {
      candidate_ = down;
      candidateSinceMs_ = nowMs;
      out.downMask = stable_;
      lastPad_ = out;
      return;
    }
    if (uint32_t(nowMs - candidateSinceMs_) < kPadDebounceMs) {
      out.downMask = stable_;
      lastPad_ = out;
      return;
    }

    const uint32_t pressed = down & ~stable_;
    stable_ = down;
    out.downMask = stable_;

    out.a = (pressed & (1u << kPinA)) != 0;
    out.b = (pressed & (1u << kPinB)) != 0;
    out.x = (pressed & (1u << kPinX)) != 0;
    out.y = (pressed & (1u << kPinY)) != 0;

    // Simultaneous SELECT + START suppresses individual start/select triggers.
    constexpr uint32_t kChordMask = (1u << kPinSelect) | (1u << kPinStart);
    if ((pressed & kChordMask) && ((down & kChordMask) != kChordMask)) {
      out.select = (pressed & (1u << kPinSelect)) != 0;
      out.start = (pressed & (1u << kPinStart)) != 0;
    }
    lastPad_ = out;
  }

  void pollStick(I2cBus& bus, StickSample& out) {
    // SparkFun v2.6 sequential read 0x00..0x07 (never reads sticky 0x08).
    const uint8_t startReg = 0x00;
    uint8_t data[8] = {};
    const bool ok = bus.writeRead(kStickAddr, &startReg, 1, data, sizeof(data), 0);
    if (!ok || data[0] != kStickExpectedId) {
      ++stickErrors_;
      stickOnline_ = false;
      stickClickLatched_ = false;
      prevStickEffectiveDown_ = false;
      lastStick_ = StickSample{};
      out = StickSample{};
      return;
    }

    const bool wasOnline = stickOnline_;
    stickOnline_ = true;
    stickFwMajor_ = data[1];
    stickFwMinor_ = data[2];

    const uint16_t rawX = uint16_t((uint16_t(data[3]) << 8 | data[4]) >> 6);
    const uint16_t rawY = uint16_t((uint16_t(data[5]) << 8 | data[6]) >> 6);
    const bool rawDown = (data[7] & 0x01u) == 0u;

    if (!wasOnline) {
      stickClickLatched_ = rawDown;
      prevStickEffectiveDown_ = false;
    } else if (!rawDown) {
      stickClickLatched_ = false;
    }
    const bool effectiveDown = rawDown && !stickClickLatched_;
    const bool edge = effectiveDown && !prevStickEffectiveDown_;
    prevStickEffectiveDown_ = effectiveDown;

    out.online = true;
    out.justConnected = !wasOnline;
    out.buttonDown = effectiveDown;
    out.clickEdge = edge;
    out.rawX = rawX;
    out.rawY = rawY;
    out.fwMajor = data[1];
    out.fwMinor = data[2];
    // SparkFun right joystick orientation: vx = -decodeAxis(rawY), vy = +decodeAxis(rawX).
    out.vx = -decodeAxis(rawY);
    out.vy = decodeAxis(rawX);
    lastStick_ = out;
  }
};

}  // namespace road_chase
