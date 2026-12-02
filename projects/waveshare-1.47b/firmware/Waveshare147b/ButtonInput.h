// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>

namespace ws147b {

enum class ButtonEvent : uint8_t {
  None = 0,
  ShortPress = 1,
  LongHold = 2,
};

// Debounced single-button processor for BOOT (GPIO 0, active LOW; owner exception
// for Waveshare ESP32-S3-LCD-1.47B only).
// - 30 ms debounce
// - Ignores button held at boot until full debounced release
// - ShortPress emits ONLY on debounced release if < 800 ms and no hold fired
// - LongHold emits ONCE at >= 800 ms, then requires full release before re-arming
class ButtonDebouncer {
 public:
  static constexpr uint32_t kDebounceMs = 30;
  static constexpr uint32_t kHoldMs = 800;

  uint32_t shortCount = 0;
  uint32_t longCount = 0;
  uint32_t diagInjectedCount = 0;

  void reset() {
    inited_ = false;
    rawPressed_ = false;
    stablePressed_ = false;
    ignoreUntilRelease_ = false;
    holdFired_ = false;
    lastRawChangeMs_ = 0;
    pressStartMs_ = 0;
  }

  bool isHeld() const { return stablePressed_ && !ignoreUntilRelease_; }
  bool isRawHeld() const { return stablePressed_; }
  bool isBootIgnored() const { return ignoreUntilRelease_; }

  // Feed physical active-LOW pin level (true = pressed / GPIO0 LOW).
  ButtonEvent sample(bool pressed, uint32_t nowMs) {
    if (!inited_) {
      inited_ = true;
      rawPressed_ = pressed;
      stablePressed_ = pressed;
      ignoreUntilRelease_ = pressed;
      holdFired_ = false;
      lastRawChangeMs_ = nowMs;
      pressStartMs_ = nowMs;
      return ButtonEvent::None;
    }

    if (pressed != rawPressed_) {
      rawPressed_ = pressed;
      lastRawChangeMs_ = nowMs;
    }

    ButtonEvent out = ButtonEvent::None;

    if (stablePressed_ != rawPressed_ &&
        uint32_t(nowMs - lastRawChangeMs_) >= kDebounceMs) {
      stablePressed_ = rawPressed_;
      if (stablePressed_) {
        if (!ignoreUntilRelease_) {
          pressStartMs_ = nowMs;
          holdFired_ = false;
        }
      } else {
        if (ignoreUntilRelease_) {
          ignoreUntilRelease_ = false;
        } else if (!holdFired_) {
          ++shortCount;
          out = ButtonEvent::ShortPress;
        }
        holdFired_ = false;
        pressStartMs_ = 0;
      }
    }

    if (stablePressed_ && !ignoreUntilRelease_ && !holdFired_ &&
        uint32_t(nowMs - pressStartMs_) >= kHoldMs) {
      holdFired_ = true;
      ++longCount;
      out = ButtonEvent::LongHold;
    }

    return out;
  }

  // Diagnostic-only synthetic button injector: feeds simulated press/release
  // strictly through the normal debouncer rather than bypassing it.
  // Tracks diagInjectedCount separately so physical hardware acceptance is never faked.
  struct DiagInjector {
    enum class Mode : uint8_t { Idle = 0, Tap = 1, Hold = 2 };
    Mode mode = Mode::Idle;
    uint32_t startMs = 0;
    uint32_t releaseAfterMs = 0;

    void startTap(uint32_t nowMs) {
      mode = Mode::Tap;
      startMs = nowMs;
      releaseAfterMs = 80;  // > 30 ms debounce, < 800 ms hold
    }

    void startHold(uint32_t nowMs) {
      mode = Mode::Hold;
      startMs = nowMs;
      releaseAfterMs = 860;  // > 800 ms + 30 ms debounce
    }

    bool active() const { return mode != Mode::Idle; }

    bool sampleSyntheticPressed(uint32_t nowMs) {
      if (mode == Mode::Idle) return false;
      const uint32_t elapsed = uint32_t(nowMs - startMs);
      if (elapsed < releaseAfterMs) return true;
      if (elapsed < releaseAfterMs + ButtonDebouncer::kDebounceMs + 10) return false;
      mode = Mode::Idle;
      return false;
    }
  };

 private:
  bool inited_ = false;
  bool rawPressed_ = false;
  bool stablePressed_ = false;
  bool ignoreUntilRelease_ = false;
  bool holdFired_ = false;
  uint32_t lastRawChangeMs_ = 0;
  uint32_t pressStartMs_ = 0;
};

}  // namespace ws147b
