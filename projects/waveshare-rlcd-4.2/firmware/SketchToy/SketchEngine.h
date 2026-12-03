// SPDX-License-Identifier: MIT
#pragma once

#include "Metadata.h"
#include "SketchBrush.h"
#include "SketchCanvas.h"
#include "SketchControllers.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace sketch_toy {

enum class ToolMode : uint8_t {
  Draw = 0,
  Erase = 1,
  Bold = 2,
};

inline const char* toolModeName(ToolMode mode) {
  switch (mode) {
    case ToolMode::Erase: return "ERASE";
    case ToolMode::Bold: return "BOLD";
    case ToolMode::Draw:
    default: return "DRAW";
  }
}

class SketchEngine {
 public:
  SketchCanvas canvas;
  float posX = float(kWidth / 2);
  float posY = float(kHeight / 2);
  int brushSize = kDefaultBrushSize;
  BrushShape brushShape = BrushShape::Round;
  ToolMode mode = ToolMode::Draw;
  bool overlayVisible = true;
  bool stickFrozen = true;

  void reset() {
    canvas.clear();
    posX = float(kWidth / 2);
    posY = float(kHeight / 2);
    brushSize = kDefaultBrushSize;
    brushShape = BrushShape::Round;
    mode = ToolMode::Draw;
    overlayVisible = true;
    stickFrozen = true;
    hasStepTime_ = false;
    lastStepMs_ = 0;
  }

  int cursorX() const {
    return std::max(0, std::min(kWidth - 1, int(std::lround(posX))));
  }

  int cursorY() const {
    return std::max(0, std::min(kHeight - 1, int(std::lround(posY))));
  }

  int effectiveBrushSize() const {
    if (mode == ToolMode::Bold) {
      return std::min(kMaxBrushSize, brushSize * 2);
    }
    return brushSize;
  }

  void toggleOverlay() { overlayVisible = !overlayVisible; }

  void step(uint32_t nowMs, const StickSample& stick, const PadEvents& pad) {
    // Gamepad updates apply at current position without spurious connecting strokes.
    if (pad.online) {
      if (pad.a) {
        brushShape = BrushShape::Round;
      } else if (pad.b) {
        brushShape = BrushShape::Square;
      } else if (pad.x) {
        brushShape = BrushShape::Diamond;
      }
      if (pad.y) {
        toggleOverlay();
      }
      if (pad.select && !pad.start && brushSize > kMinBrushSize) {
        --brushSize;
      } else if (pad.start && !pad.select && brushSize < kMaxBrushSize) {
        ++brushSize;
      }
    }

    if (!stick.online && !pad.online) {
      stickFrozen = true;
      hasStepTime_ = false;
      mode = ToolMode::Draw;
      return;
    }

    stickFrozen = !stick.online;

    uint32_t dtMs = 0;
    if (hasStepTime_) {
      dtMs = uint32_t(nowMs - lastStepMs_);
      if (dtMs > kMaxStepMs) {
        dtMs = kMaxStepMs;
      }
    }
    hasStepTime_ = true;
    lastStepMs_ = nowMs;

    const bool rightValid = stick.online && !stick.justConnected;
    const bool leftValid = pad.online && !pad.justConnected;
    const bool rightMoving = rightValid && ((stick.vx != 0.0f) || (stick.vy != 0.0f));
    const bool leftMoving = leftValid && ((pad.vx != 0.0f) || (pad.vy != 0.0f));
    const bool boldHeld = stick.online && stick.buttonDown;

    // Left stick motion always selects ERASE and wins predictably when both move.
    // Centered left lets right stick DRAW (or BOLD when right click is held).
    // Both centered paints nothing (no stationary phantom dots).
    if (!leftMoving && !rightMoving) {
      mode = boldHeld ? ToolMode::Bold : ToolMode::Draw;
      return;
    }

    const float vx = leftMoving ? pad.vx : stick.vx;
    const float vy = leftMoving ? pad.vy : stick.vy;
    mode = leftMoving ? ToolMode::Erase : (boldHeld ? ToolMode::Bold : ToolMode::Draw);

    const int oldX = cursorX();
    const int oldY = cursorY();
    if (dtMs > 0) {
      const float dtSec = float(dtMs) * 0.001f;
      posX = std::max(0.0f, std::min(float(kWidth - 1), posX + vx * kMaxSpeedPxPerSec * dtSec));
      posY = std::max(0.0f, std::min(float(kHeight - 1), posY + vy * kMaxSpeedPxPerSec * dtSec));
    }

    const int newX = cursorX();
    const int newY = cursorY();
    if (dtMs > 0) {
      const bool markInk = (mode != ToolMode::Erase);
      const int strokeSize = effectiveBrushSize();
      strokeBrush(canvas, oldX, oldY, newX, newY, strokeSize, brushShape, markInk);
    }
  }

 private:
  bool hasStepTime_ = false;
  uint32_t lastStepMs_ = 0;
};

}  // namespace sketch_toy
