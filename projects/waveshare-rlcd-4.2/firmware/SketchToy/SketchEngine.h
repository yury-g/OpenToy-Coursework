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
};

inline const char* toolModeName(ToolMode mode) {
  return mode == ToolMode::Erase ? "ERASE" : "DRAW";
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

    if (!stick.online) {
      stickFrozen = true;
      hasStepTime_ = false;
      mode = ToolMode::Draw;
      return;
    }

    stickFrozen = false;
    mode = stick.buttonDown ? ToolMode::Erase : ToolMode::Draw;

    uint32_t dtMs = 0;
    if (hasStepTime_ && !stick.justConnected) {
      dtMs = nowMs - lastStepMs_;
      if (dtMs > kMaxStepMs) {
        dtMs = kMaxStepMs;
      }
    }
    hasStepTime_ = true;
    lastStepMs_ = nowMs;

    // Suppress motion and painting on reconnect transition frame to avoid scribble.
    if (stick.justConnected) {
      return;
    }

    const int oldX = cursorX();
    const int oldY = cursorY();
    const bool hasVelocity = (stick.vx != 0.0f) || (stick.vy != 0.0f);

    if (dtMs > 0 && hasVelocity) {
      const float dtSec = float(dtMs) * 0.001f;
      posX = std::max(0.0f, std::min(float(kWidth - 1), posX + stick.vx * kMaxSpeedPxPerSec * dtSec));
      posY = std::max(0.0f, std::min(float(kHeight - 1), posY + stick.vy * kMaxSpeedPxPerSec * dtSec));
    }

    const int newX = cursorX();
    const int newY = cursorY();
    const bool moved = (newX != oldX) || (newY != oldY);

    if (mode == ToolMode::Erase) {
      if (moved) {
        strokeBrush(canvas, oldX, oldY, newX, newY, brushSize, brushShape, false);
      } else {
        stampBrush(canvas, newX, newY, brushSize, brushShape, false);
      }
    } else if (dtMs > 0 && (moved || hasVelocity)) {
      strokeBrush(canvas, oldX, oldY, newX, newY, brushSize, brushShape, true);
    }
  }

 private:
  bool hasStepTime_ = false;
  uint32_t lastStepMs_ = 0;
};

}  // namespace sketch_toy
