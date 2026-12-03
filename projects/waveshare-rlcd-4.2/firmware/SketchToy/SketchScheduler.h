// SPDX-License-Identifier: MIT
#pragma once

#include "Metadata.h"
#include "SketchControllers.h"
#include "SketchEngine.h"
#include <algorithm>
#include <cstdint>

namespace sketch_toy {

constexpr uint32_t kInputPeriodMs = 10;
constexpr uint32_t kDisplayPeriodMs = 40;
constexpr uint32_t kButtonPulseHoldMs = 350;

struct TelemetrySnapshot {
  uint32_t fps = 0;
  uint32_t lastRenderMs = 0;
  uint32_t maxRenderMs = 0;
  uint32_t displayLastGapMs = 0;   // Display cycle gap (all 40 ms evaluations incl. skipped frames)
  uint32_t displayMaxGapMs = 0;    // Max display cycle gap
  uint32_t transferLastGapMs = 0;  // Completed transfer gap (incl. idle/coalesced skips)
  uint32_t transferMaxGapMs = 0;   // Max completed transfer gap
  uint32_t inputMaxGapMs = 0;
  uint32_t lastOldestLatencyMs = 0;
  uint32_t lastLatestLatencyMs = 0;
  uint32_t maxInputLatencyMs = 0;
  uint32_t transfers = 0;
  uint32_t skipped = 0;
  uint32_t inputSamples = 0;
  uint32_t coalescedInputs = 0;
  bool hasLatency = false;
  bool hasTransferGap = false;
};

struct SketchSnapshot {
  SketchCanvas canvas;
  int cursorX = kWidth / 2;
  int cursorY = kHeight / 2;
  int brushSize = kDefaultBrushSize;
  int effectiveBrushSize = kDefaultBrushSize;
  BrushShape brushShape = BrushShape::Round;
  ToolMode mode = ToolMode::Draw;
  bool overlayVisible = true;
  bool stickFrozen = true;
  bool stickOnline = false;
  bool stickButtonDown = false;
  uint16_t stickRawX = 512;
  uint16_t stickRawY = 512;
  bool padOnline = false;
  bool padStickMoving = false;
  uint16_t padRawX = 512;
  uint16_t padRawY = 512;
  uint32_t padDownMask = 0;
  uint32_t padRecentMask = 0;
  uint32_t snapshotTimeMs = 0;
  bool hasPendingMeaningful = false;
  uint32_t oldestMeaningfulMs = 0;
  uint32_t latestMeaningfulMs = 0;
  TelemetrySnapshot telemetry;
};

// Coordinates independent 10 ms input sampling + ordered SketchEngine execution
// with periodic 40 ms display deadlines, snapshot coalescing, and honest
// sample-to-transfer-completion latency accounting (uint32_t rollover-safe).
class SketchScheduler {
 public:
  SketchEngine engine;

  void reset(uint32_t startMs = 0) {
    engine.reset();
    lastInputPollMs_ = startMs;
    hasInputPoll_ = false;
    nextDisplayDeadlineMs_ = startMs;
    lastDisplayCycleMs_ = startMs;
    hasDisplayCycle_ = false;
    lastTransferMs_ = startMs;
    hasTransfer_ = false;
    fpsWindowStartMs_ = startMs;
    fpsWindowTransfers_ = 0;

    stickOnline_ = false;
    stickButtonDown_ = false;
    stickRawX_ = 512;
    stickRawY_ = 512;
    padOnline_ = false;
    padStickMoving_ = false;
    padRawX_ = 512;
    padRawY_ = 512;
    padDownMask_ = 0;
    for (int i = 0; i < 6; ++i) {
      buttonPulseActive_[i] = false;
      buttonLastPressMs_[i] = 0;
    }

    pendingHasMeaningful_ = false;
    oldestMeaningfulMs_ = 0;
    latestMeaningfulMs_ = 0;
    pendingVisualChange_ = true;
    telemetry_ = TelemetrySnapshot{};
  }

  void onInputPoll(uint32_t nowMs, const StickSample& stick, const PadEvents& pad) {
    ++telemetry_.inputSamples;
    if (hasInputPoll_) {
      const uint32_t gap = uint32_t(nowMs - lastInputPollMs_);
      if (gap > telemetry_.inputMaxGapMs) {
        telemetry_.inputMaxGapMs = gap;
      }
    }
    hasInputPoll_ = true;
    lastInputPollMs_ = nowMs;

    const bool stickChanged = (stick.online != stickOnline_) ||
                              (stick.buttonDown != stickButtonDown_);
    const bool stickMoved = stick.online && !stick.justConnected &&
                            ((stick.vx != 0.0f) || (stick.vy != 0.0f));
    const bool stickRawChanged =
        stick.online && ((stick.rawX != stickRawX_) || (stick.rawY != stickRawY_));
    const bool padPressed = pad.online && (pad.a || pad.b || pad.x || pad.y || pad.select || pad.start);
    const bool padChanged = (pad.online != padOnline_) || (pad.downMask != padDownMask_);
    const bool padMoved = pad.online && !pad.justConnected &&
                          ((pad.vx != 0.0f) || (pad.vy != 0.0f));
    const bool padRawChanged =
        pad.online && ((pad.rawX != padRawX_) || (pad.rawY != padRawY_));

    stickOnline_ = stick.online;
    stickButtonDown_ = stick.online && stick.buttonDown;
    if (stick.online) {
      stickRawX_ = stick.rawX;
      stickRawY_ = stick.rawY;
    } else {
      stickRawX_ = 512;
      stickRawY_ = 512;
    }
    padOnline_ = pad.online;
    padStickMoving_ = padMoved;
    if (pad.online) {
      padRawX_ = pad.rawX;
      padRawY_ = pad.rawY;
    } else {
      padRawX_ = 512;
      padRawY_ = 512;
    }
    padDownMask_ = pad.online ? pad.downMask : 0u;

    const bool pressedFlags[6] = {pad.a, pad.b, pad.x, pad.y, pad.select, pad.start};
    for (int i = 0; i < 6; ++i) {
      if (pressedFlags[i]) {
        buttonPulseActive_[i] = true;
        buttonLastPressMs_[i] = nowMs;
      }
    }

    const int prevSize = engine.brushSize;
    const int prevEffSize = engine.effectiveBrushSize();
    const BrushShape prevShape = engine.brushShape;
    const ToolMode prevMode = engine.mode;
    const bool prevOverlay = engine.overlayVisible;
    const int prevCursorX = engine.cursorX();
    const int prevCursorY = engine.cursorY();

    engine.step(nowMs, stick, pad);

    const bool engineChanged = (engine.brushSize != prevSize) ||
                               (engine.effectiveBrushSize() != prevEffSize) ||
                               (engine.brushShape != prevShape) ||
                               (engine.mode != prevMode) ||
                               (engine.overlayVisible != prevOverlay) ||
                               (engine.cursorX() != prevCursorX) ||
                               (engine.cursorY() != prevCursorY);
    const bool hudInputChanged =
        engine.overlayVisible &&
        (stickChanged || stickRawChanged || padPressed || padChanged || padRawChanged);
    const bool meaningful =
        engineChanged || stickChanged || stickMoved || padMoved || hudInputChanged;

    if (meaningful) {
      if (!pendingHasMeaningful_) {
        pendingHasMeaningful_ = true;
        oldestMeaningfulMs_ = nowMs;
      } else {
        ++telemetry_.coalescedInputs;
      }
      latestMeaningfulMs_ = nowMs;
      pendingVisualChange_ = true;
    }
  }

  bool shouldRunDisplay(uint32_t nowMs) const {
    return int32_t(nowMs - nextDisplayDeadlineMs_) >= 0;
  }

  uint32_t nextDisplayDeadlineMs() const { return nextDisplayDeadlineMs_; }

  bool hasPendingVisualChange(uint32_t nowMs) const {
    if (pendingVisualChange_) return true;
    return computeRecentMask(nowMs) != 0u;
  }

  void takeSnapshot(uint32_t snapNowMs, SketchSnapshot& out) {
    out.canvas = engine.canvas;
    out.cursorX = engine.cursorX();
    out.cursorY = engine.cursorY();
    out.brushSize = engine.brushSize;
    out.effectiveBrushSize = engine.effectiveBrushSize();
    out.brushShape = engine.brushShape;
    out.mode = engine.mode;
    out.overlayVisible = engine.overlayVisible;
    out.stickFrozen = engine.stickFrozen;
    out.stickOnline = stickOnline_;
    out.stickButtonDown = stickButtonDown_;
    out.stickRawX = stickRawX_;
    out.stickRawY = stickRawY_;
    out.padOnline = padOnline_;
    out.padStickMoving = padStickMoving_;
    out.padRawX = padRawX_;
    out.padRawY = padRawY_;
    out.padDownMask = padDownMask_;
    out.padRecentMask = computeRecentMask(snapNowMs) & ~padDownMask_;
    out.snapshotTimeMs = snapNowMs;
    out.hasPendingMeaningful = pendingHasMeaningful_;
    out.oldestMeaningfulMs = oldestMeaningfulMs_;
    out.latestMeaningfulMs = latestMeaningfulMs_;
    out.telemetry = telemetry_;

    // Reset pending meaningful window for the next frame while catching up deadline without burst.
    pendingHasMeaningful_ = false;
    pendingVisualChange_ = false;

    const uint32_t behind = uint32_t(snapNowMs - nextDisplayDeadlineMs_);
    if (int32_t(behind) >= 0) {
      if (behind > 1000u) {
        nextDisplayDeadlineMs_ = snapNowMs + kDisplayPeriodMs;
      } else {
        while (int32_t(snapNowMs - nextDisplayDeadlineMs_) >= 0) {
          nextDisplayDeadlineMs_ += kDisplayPeriodMs;
        }
      }
    }
  }

  void completeDisplayFrame(uint32_t doneMs,
                            uint32_t renderDurationMs,
                            bool transferred,
                            const SketchSnapshot& snap) {
    if (hasDisplayCycle_) {
      const uint32_t gap = uint32_t(doneMs - lastDisplayCycleMs_);
      telemetry_.displayLastGapMs = gap;
      if (gap > telemetry_.displayMaxGapMs) {
        telemetry_.displayMaxGapMs = gap;
      }
    }
    hasDisplayCycle_ = true;
    lastDisplayCycleMs_ = doneMs;

    // Catch up deadline if transfer pushed doneMs past nextDisplayDeadlineMs_ (no burst).
    const uint32_t behind = uint32_t(doneMs - nextDisplayDeadlineMs_);
    if (int32_t(behind) >= 0) {
      if (behind > 1000u) {
        nextDisplayDeadlineMs_ = doneMs + kDisplayPeriodMs;
      } else {
        while (int32_t(doneMs - nextDisplayDeadlineMs_) >= 0) {
          nextDisplayDeadlineMs_ += kDisplayPeriodMs;
        }
      }
    }

    if (transferred) {
      if (hasTransfer_) {
        const uint32_t xferGap = uint32_t(doneMs - lastTransferMs_);
        telemetry_.transferLastGapMs = xferGap;
        if (xferGap > telemetry_.transferMaxGapMs) {
          telemetry_.transferMaxGapMs = xferGap;
        }
        telemetry_.hasTransferGap = true;
      }
      hasTransfer_ = true;
      lastTransferMs_ = doneMs;
      ++telemetry_.transfers;
      ++fpsWindowTransfers_;
      telemetry_.lastRenderMs = renderDurationMs;
      if (renderDurationMs > telemetry_.maxRenderMs) {
        telemetry_.maxRenderMs = renderDurationMs;
      }
      if (snap.hasPendingMeaningful) {
        const uint32_t oldestAge = uint32_t(doneMs - snap.oldestMeaningfulMs);
        const uint32_t latestAge = uint32_t(doneMs - snap.latestMeaningfulMs);
        telemetry_.lastOldestLatencyMs = oldestAge;
        telemetry_.lastLatestLatencyMs = latestAge;
        if (oldestAge > telemetry_.maxInputLatencyMs) {
          telemetry_.maxInputLatencyMs = oldestAge;
        }
        telemetry_.hasLatency = true;
      }
    } else {
      ++telemetry_.skipped;
    }

    const uint32_t fpsElapsed = uint32_t(doneMs - fpsWindowStartMs_);
    if (fpsElapsed >= 1000u) {
      telemetry_.fps = (fpsWindowTransfers_ * 1000u + fpsElapsed / 2u) / fpsElapsed;
      fpsWindowStartMs_ = doneMs;
      fpsWindowTransfers_ = 0;
    } else if (telemetry_.transfers > 0 && telemetry_.fps == 0 && fpsElapsed >= 200u) {
      telemetry_.fps = (fpsWindowTransfers_ * 1000u + fpsElapsed / 2u) / fpsElapsed;
    }
  }

  const TelemetrySnapshot& telemetry() const { return telemetry_; }

 private:
  uint32_t computeRecentMask(uint32_t nowMs) const {
    const uint8_t pins[6] = {
        kPinA, kPinB, kPinX, kPinY, kPinSelect, kPinStart,
    };
    uint32_t mask = 0;
    for (int i = 0; i < 6; ++i) {
      if (!buttonPulseActive_[i]) continue;
      if (uint32_t(nowMs - buttonLastPressMs_[i]) < kButtonPulseHoldMs) {
        mask |= (1u << pins[i]);
      }
    }
    return mask;
  }

  uint32_t lastInputPollMs_ = 0;
  bool hasInputPoll_ = false;
  uint32_t nextDisplayDeadlineMs_ = 0;
  uint32_t lastDisplayCycleMs_ = 0;
  bool hasDisplayCycle_ = false;
  uint32_t lastTransferMs_ = 0;
  bool hasTransfer_ = false;
  uint32_t fpsWindowStartMs_ = 0;
  uint32_t fpsWindowTransfers_ = 0;

  bool stickOnline_ = false;
  bool stickButtonDown_ = false;
  uint16_t stickRawX_ = 512;
  uint16_t stickRawY_ = 512;
  bool padOnline_ = false;
  bool padStickMoving_ = false;
  uint16_t padRawX_ = 512;
  uint16_t padRawY_ = 512;
  uint32_t padDownMask_ = 0;
  bool buttonPulseActive_[6]{};
  uint32_t buttonLastPressMs_[6]{};

  bool pendingHasMeaningful_ = false;
  uint32_t oldestMeaningfulMs_ = 0;
  uint32_t latestMeaningfulMs_ = 0;
  bool pendingVisualChange_ = true;
  TelemetrySnapshot telemetry_{};
};

}  // namespace sketch_toy
