// SPDX-License-Identifier: MIT
#include "../firmware/SketchToy/Metadata.h"
#include "../firmware/SketchToy/SketchBrush.h"
#include "../firmware/SketchToy/SketchCanvas.h"
#include "../firmware/SketchToy/SketchControllers.h"
#include "../firmware/SketchToy/SketchEngine.h"
#include "../firmware/SketchToy/SketchRenderer.h"
#include "../firmware/SketchToy/SketchScheduler.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
using namespace sketch_toy;

class SimI2cBus final : public I2cBus {
 public:
  bool stickOnline = true;
  uint16_t rawX = 512;
  uint16_t rawY = 512;
  bool clickDown = false;

  bool padOnline = true;
  uint32_t padDownMask = 0;
  uint16_t padRawX = 512;
  uint16_t padRawY = 512;

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    (void)data;
    (void)len;
    return addr == kPadAddr && padOnline;
  }

  bool writeRead(uint8_t addr,
                 const uint8_t* tx,
                 size_t txLen,
                 uint8_t* rx,
                 size_t rxLen,
                 uint32_t) override {
    if (addr == kStickAddr && stickOnline && txLen == 1 && tx[0] == 0x00 && rxLen == 8) {
      rx[0] = kStickExpectedId;
      rx[1] = 2;
      rx[2] = 6;
      rx[3] = uint8_t((rawX << 6) >> 8);
      rx[4] = uint8_t((rawX << 6) & 0xC0);
      rx[5] = uint8_t((rawY << 6) >> 8);
      rx[6] = uint8_t((rawY << 6) & 0xC0);
      rx[7] = clickDown ? 0x00 : 0x01;
      return true;
    }
    if (addr == kPadAddr && padOnline && txLen == 2) {
      if (tx[0] == 0x00 && tx[1] == 0x02 && rxLen == 4) {
        rx[0] = uint8_t(kPadExpectedProduct >> 8);
        rx[1] = uint8_t(kPadExpectedProduct & 0xFF);
        rx[2] = 0x20;
        rx[3] = 0x26;
        return true;
      }
      if (tx[0] == 0x01 && tx[1] == 0x04 && rxLen == 4) {
        const uint32_t levels = ~padDownMask;
        rx[0] = uint8_t((levels >> 24) & 0xFF);
        rx[1] = uint8_t((levels >> 16) & 0xFF);
        rx[2] = uint8_t((levels >> 8) & 0xFF);
        rx[3] = uint8_t(levels & 0xFF);
        return true;
      }
      if (tx[0] == kSeesawAdcBase && tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinX) && rxLen == 2) {
        rx[0] = uint8_t(padRawX >> 8);
        rx[1] = uint8_t(padRawX & 0xFF);
        return true;
      }
      if (tx[0] == kSeesawAdcBase && tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinY) && rxLen == 2) {
        rx[0] = uint8_t(padRawY >> 8);
        rx[1] = uint8_t(padRawY & 0xFF);
        return true;
      }
    }
    return false;
  }

  void delayUs(uint32_t) override {}
};

constexpr uint8_t kBridgePadPins[6] = {
    kPinA, kPinB, kPinX, kPinY, kPinSelect, kPinStart,
};
constexpr uint32_t kVirtualMinPressMs = 40;

struct SketchSimulator {
  SimI2cBus bus;
  SketchControllers controllers;
  SketchScheduler scheduler;
  SketchSnapshot activeSnap;
  SketchSnapshot presentedSnap;
  DisplayFrame renderedFrame;
  DisplayFrame presentedFrame;

  uint32_t nowMs = 0;
  uint32_t lastPresentedHash = 0;
  bool havePresented = false;

  bool transferInFlight = false;
  uint32_t transferStartMs = 0;
  uint32_t transferBusyUntilMs = 0;
  uint32_t pendingTransferDurationMs = 0;
  uint32_t simFrameIndex = 0;

  int baseTransferMs = 27;
  int stallTransferMs = 100;
  int stallEveryN = 5;

  bool demoActive = false;
  uint32_t demoElapsedMs = 0;

  // User-supplied external controls (used when !demoActive).
  uint16_t userRawX = 512;
  uint16_t userRawY = 512;
  bool userClick = false;
  bool userStickOnline = true;
  uint32_t userPadMask = 0;
  uint16_t userPadRawX = 512;
  uint16_t userPadRawY = 512;
  uint32_t padPulseRemainingMs[6]{};
  bool userPadOnline = true;

  void reset() {
    controllers = SketchControllers{};
    nowMs = 0;
    scheduler.reset(0);
    lastPresentedHash = 0;
    havePresented = false;
    transferInFlight = false;
    transferStartMs = 0;
    transferBusyUntilMs = 0;
    pendingTransferDurationMs = 0;
    simFrameIndex = 0;
    demoActive = false;
    demoElapsedMs = 0;

    userRawX = 512;
    userRawY = 512;
    userClick = false;
    userStickOnline = true;
    userPadMask = 0;
    userPadRawX = 512;
    userPadRawY = 512;
    for (int i = 0; i < 6; ++i) {
      padPulseRemainingMs[i] = 0;
    }
    userPadOnline = true;

    // Initial poll & first frame render so startup HUD is immediately populated.
    applyBusInputs();
    StickSample s;
    PadEvents p;
    controllers.poll(nowMs, bus, s, p);
    scheduler.onInputPoll(nowMs, s, p);
    scheduler.takeSnapshot(nowMs, presentedSnap);
    renderDisplayFrame(presentedSnap, presentedFrame);
    lastPresentedHash = presentedFrame.fnv1aHash();
    havePresented = true;
    scheduler.completeDisplayFrame(nowMs, 0, true, presentedSnap);
  }

  void setUserPad(uint32_t downMask, bool online) {
    const uint32_t masked = downMask & kPadMask;
    if (!online) {
      for (int i = 0; i < 6; ++i) {
        padPulseRemainingMs[i] = 0;
      }
    } else {
      for (int i = 0; i < 6; ++i) {
        const uint32_t bit = 1u << kBridgePadPins[i];
        const bool rising = ((masked & bit) != 0u) && ((userPadMask & bit) == 0u);
        if (rising) {
          padPulseRemainingMs[i] = kVirtualMinPressMs;
          // Keep rapid alternating SELECT / START taps from falsely overlapping.
          if (kBridgePadPins[i] == kPinSelect && ((masked & (1u << kPinStart)) == 0u)) {
            padPulseRemainingMs[5] = 0;
          } else if (kBridgePadPins[i] == kPinStart && ((masked & (1u << kPinSelect)) == 0u)) {
            padPulseRemainingMs[4] = 0;
          }
        }
      }
    }
    userPadMask = masked;
    userPadOnline = online;
  }

  void applyBusInputs() {
    if (!demoActive) {
      uint32_t pulseMask = 0;
      for (int i = 0; i < 6; ++i) {
        if (padPulseRemainingMs[i] > 0) {
          pulseMask |= (1u << kBridgePadPins[i]);
        }
      }
      bus.stickOnline = userStickOnline;
      bus.rawX = userRawX;
      bus.rawY = userRawY;
      bus.clickDown = userClick;
      bus.padOnline = userPadOnline;
      bus.padRawX = userPadRawX;
      bus.padRawY = userPadRawY;
      bus.padDownMask = userPadOnline ? ((userPadMask | pulseMask) & kPadMask) : 0u;
      return;
    }

    bus.stickOnline = true;
    bus.padOnline = true;
    bus.rawX = 512;
    bus.rawY = 512;
    bus.clickDown = false;
    bus.padRawX = 512;
    bus.padRawY = 512;
    bus.padDownMask = 0;

    // Demo trace exercises right stick DRAW, right stick click BOLD, left gamepad stick ERASE,
    // shapes/sizes, Y HUD toggle, and 100 ms stalls.
    const uint32_t t = demoElapsedMs;
    if (t >= 80 && t < 560) {
      bus.rawX = 200;
      bus.rawY = 120;  // Right stick DRAW up-right
    } else if (t >= 600 && t < 660) {
      bus.padDownMask = (1u << kPinB) | (1u << kPinStart);  // Square + size 4
    } else if (t >= 700 && t < 760) {
      bus.padDownMask = (1u << kPinStart);  // size 5
    } else if (t >= 800 && t < 860) {
      bus.padDownMask = (1u << kPinStart);  // size 6
    } else if (t >= 900 && t < 1500) {
      bus.rawX = 512;
      bus.rawY = 940;  // Right stick DRAW left bar
    } else if (t >= 1560 && t < 1620) {
      bus.padDownMask = (1u << kPinX) | (1u << kPinStart);  // Diamond + size 7
    } else if (t >= 1660 && t < 1720) {
      bus.padDownMask = (1u << kPinStart);  // size 8
    } else if (t >= 1760 && t < 2260) {
      bus.rawX = 880;
      bus.rawY = 160;
      bus.clickDown = true;  // Right stick click BOLD down-right (16px)!
    } else if (t >= 2320 && t < 2380) {
      bus.padDownMask = (1u << kPinA);  // Round (base size 8 preserved!)
    } else if (t >= 2420 && t < 2920) {
      bus.padRawX = 920;
      bus.padRawY = 120;  // Left gamepad stick ERASE up-left across stroke!
    } else if (t >= 2960 && t < 3320) {
      bus.rawX = 900;
      bus.rawY = 512;  // Left centered -> right stick immediately resumes DRAW down!
      bus.clickDown = false;
    } else if (t >= 3400 && t < 3460) {
      bus.padDownMask = (1u << kPinY);  // Hide HUD
    } else if (t >= 3900 && t < 3960) {
      bus.padDownMask = (1u << kPinY);  // Restore HUD
    } else if (t >= 4020 && t < 4080) {
      bus.padDownMask = (1u << kPinStart);  // Tap START (recent-press highlight)
    } else if (t >= 4120 && t < 4480) {
      bus.padDownMask = (1u << kPinA);  // Hold A while START pulse still visible
    } else if (t >= 4500) {
      demoActive = false;
    }
  }

  void stepOne10ms() {
    nowMs += kInputPeriodMs;
    if (demoActive) {
      demoElapsedMs += kInputPeriodMs;
    }
    applyBusInputs();

    StickSample stick;
    PadEvents pad;
    if (controllers.poll(nowMs, bus, stick, pad)) {
      scheduler.onInputPoll(nowMs, stick, pad);
    }
    if (!demoActive) {
      for (int i = 0; i < 6; ++i) {
        if (padPulseRemainingMs[i] > kInputPeriodMs) {
          padPulseRemainingMs[i] -= kInputPeriodMs;
        } else {
          padPulseRemainingMs[i] = 0;
        }
      }
    }

    if (transferInFlight && int32_t(nowMs - transferBusyUntilMs) >= 0) {
      presentedFrame = renderedFrame;
      presentedSnap = activeSnap;
      lastPresentedHash = presentedFrame.fnv1aHash();
      havePresented = true;
      scheduler.completeDisplayFrame(nowMs, pendingTransferDurationMs, true, activeSnap);
      transferInFlight = false;
    }

    if (!transferInFlight && scheduler.shouldRunDisplay(nowMs)) {
      scheduler.takeSnapshot(nowMs, activeSnap);
      renderDisplayFrame(activeSnap, renderedFrame);
      const uint32_t hash = renderedFrame.fnv1aHash();
      if (!havePresented || hash != lastPresentedHash) {
        ++simFrameIndex;
        const bool isStall = (stallEveryN > 0) && ((simFrameIndex % uint32_t(stallEveryN)) == 0);
        const int xferMs = isStall ? stallTransferMs : baseTransferMs;
        if (xferMs <= 0) {
          presentedFrame = renderedFrame;
          presentedSnap = activeSnap;
          lastPresentedHash = hash;
          havePresented = true;
          scheduler.completeDisplayFrame(nowMs, 0, true, activeSnap);
        } else {
          transferInFlight = true;
          transferStartMs = nowMs;
          pendingTransferDurationMs = uint32_t(xferMs);
          transferBusyUntilMs = nowMs + pendingTransferDurationMs;
        }
      } else {
        scheduler.completeDisplayFrame(nowMs, 0, false, activeSnap);
      }
    }
  }

  void tick(uint32_t dtMs) {
    const uint32_t capped = std::min<uint32_t>(dtMs, 500u);
    const uint32_t steps = std::max<uint32_t>(1u, (capped + kInputPeriodMs - 1u) / kInputPeriodMs);
    for (uint32_t i = 0; i < steps; ++i) {
      stepOne10ms();
    }
  }
};

}  // namespace

extern "C" {

void* sketch_sim_create() {
  auto* sim = new SketchSimulator();
  sim->reset();
  return sim;
}

void sketch_sim_destroy(void* ptr) {
  delete static_cast<SketchSimulator*>(ptr);
}

void sketch_sim_reset(void* ptr) {
  if (!ptr) return;
  static_cast<SketchSimulator*>(ptr)->reset();
}

void sketch_sim_set_stick(void* ptr, int rawX, int rawY, int clickDown, int online) {
  if (!ptr) return;
  auto* sim = static_cast<SketchSimulator*>(ptr);
  sim->userRawX = uint16_t(std::max(0, std::min(1023, rawX)));
  sim->userRawY = uint16_t(std::max(0, std::min(1023, rawY)));
  sim->userClick = (clickDown != 0);
  sim->userStickOnline = (online != 0);
}

void sketch_sim_set_pad(void* ptr, uint32_t downMask, int online) {
  if (!ptr) return;
  static_cast<SketchSimulator*>(ptr)->setUserPad(downMask, online != 0);
}

void sketch_sim_set_pad_stick(void* ptr, int rawX, int rawY) {
  if (!ptr) return;
  auto* sim = static_cast<SketchSimulator*>(ptr);
  sim->userPadRawX = uint16_t(std::max(0, std::min(1023, rawX)));
  sim->userPadRawY = uint16_t(std::max(0, std::min(1023, rawY)));
}

void sketch_sim_set_timing(void* ptr, int baseMs, int stallMs, int stallEveryN) {
  if (!ptr) return;
  auto* sim = static_cast<SketchSimulator*>(ptr);
  sim->baseTransferMs = std::max(0, std::min(250, baseMs));
  sim->stallTransferMs = std::max(0, std::min(500, stallMs));
  sim->stallEveryN = std::max(0, std::min(50, stallEveryN));
}

void sketch_sim_start_demo(void* ptr) {
  if (!ptr) return;
  auto* sim = static_cast<SketchSimulator*>(ptr);
  sim->reset();
  sim->demoActive = true;
  sim->demoElapsedMs = 0;
}

void sketch_sim_tick(void* ptr, uint32_t dtMs) {
  if (!ptr) return;
  static_cast<SketchSimulator*>(ptr)->tick(dtMs);
}

int sketch_sim_copy_pixels(void* ptr, uint8_t* out400x300, int len) {
  if (!ptr || !out400x300 || len < kWidth * kHeight) return 0;
  const auto* sim = static_cast<const SketchSimulator*>(ptr);
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      out400x300[y * kWidth + x] = sim->presentedFrame.isWhite(x, y) ? 245 : 18;
    }
  }
  return kWidth * kHeight;
}

int sketch_sim_get_stats(void* ptr, char* buf, int maxLen) {
  if (!ptr || !buf || maxLen <= 0) return 0;
  const auto* sim = static_cast<const SketchSimulator*>(ptr);
  const auto& t = sim->scheduler.telemetry();
  const auto& eng = sim->scheduler.engine;
  const auto& ps = sim->presentedSnap;
  return std::snprintf(
      buf, size_t(maxLen),
      "{\"simTimeMs\":%lu,\"demoActive\":%s,\"fps\":%lu,\"lastRenderMs\":%lu,"
      "\"maxRenderMs\":%lu,\"displayLastGapMs\":%lu,\"displayMaxGapMs\":%lu,"
      "\"hasTransferGap\":%s,\"transferLastGapMs\":%lu,\"transferMaxGapMs\":%lu,"
      "\"inputMaxGapMs\":%lu,\"hasLatency\":%s,\"lastOldestLatencyMs\":%lu,"
      "\"lastLatestLatencyMs\":%lu,\"maxInputLatencyMs\":%lu,\"transfers\":%lu,"
      "\"skipped\":%lu,\"coalescedInputs\":%lu,\"cursorX\":%d,\"cursorY\":%d,"
      "\"brushSize\":%d,\"effectiveBrushSize\":%d,\"brushShape\":\"%s\",\"mode\":\"%s\",\"overlayVisible\":%s,"
      "\"stickOnline\":%s,\"rawX\":%u,\"rawY\":%u,\"clickDown\":%s,"
      "\"padOnline\":%s,\"padRawX\":%u,\"padRawY\":%u,\"padDownMask\":%u,\"markedPixels\":%lu,"
      "\"baseTransferMs\":%d,\"stallTransferMs\":%d,\"stallEveryN\":%d}",
      static_cast<unsigned long>(sim->nowMs),
      sim->demoActive ? "true" : "false",
      static_cast<unsigned long>(t.fps),
      static_cast<unsigned long>(t.lastRenderMs),
      static_cast<unsigned long>(t.maxRenderMs),
      static_cast<unsigned long>(t.displayLastGapMs),
      static_cast<unsigned long>(t.displayMaxGapMs),
      t.hasTransferGap ? "true" : "false",
      static_cast<unsigned long>(t.transferLastGapMs),
      static_cast<unsigned long>(t.transferMaxGapMs),
      static_cast<unsigned long>(t.inputMaxGapMs),
      t.hasLatency ? "true" : "false",
      static_cast<unsigned long>(t.lastOldestLatencyMs),
      static_cast<unsigned long>(t.lastLatestLatencyMs),
      static_cast<unsigned long>(t.maxInputLatencyMs),
      static_cast<unsigned long>(t.transfers),
      static_cast<unsigned long>(t.skipped),
      static_cast<unsigned long>(t.coalescedInputs),
      ps.cursorX, ps.cursorY, ps.brushSize, ps.effectiveBrushSize,
      brushShapeName(ps.brushShape), toolModeName(ps.mode),
      ps.overlayVisible ? "true" : "false",
      ps.stickOnline ? "true" : "false",
      unsigned(ps.stickRawX), unsigned(ps.stickRawY),
      ps.stickButtonDown ? "true" : "false",
      ps.padOnline ? "true" : "false",
      unsigned(ps.padRawX), unsigned(ps.padRawY),
      unsigned(ps.padDownMask),
      static_cast<unsigned long>(eng.canvas.markedCount()),
      sim->baseTransferMs, sim->stallTransferMs, sim->stallEveryN);
}

}  // extern "C"
