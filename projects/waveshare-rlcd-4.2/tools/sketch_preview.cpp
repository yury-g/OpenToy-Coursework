// SPDX-License-Identifier: MIT
#include "../firmware/SketchToy/SketchEngine.h"
#include "../firmware/SketchToy/SketchRenderer.h"

#include <cstdio>
#include <filesystem>
#include <string>

namespace {
using namespace sketch_toy;

void writePgm(const std::string& path, const DisplayFrame& frame) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) {
    std::fprintf(stderr, "Failed to open %s\n", path.c_str());
    return;
  }
  std::fprintf(f, "P5\n%d %d\n255\n", kWidth, kHeight);
  for (int y = 0; y < kHeight; ++y) {
    uint8_t row[kWidth];
    for (int x = 0; x < kWidth; ++x) {
      row[x] = frame.isWhite(x, y) ? 245 : 18;
    }
    std::fwrite(row, 1, kWidth, f);
  }
  std::fclose(f);
}

void drawSimulatedStickMove(SketchEngine& eng,
                            uint32_t& nowMs,
                            float vx,
                            float vy,
                            uint32_t steps,
                            bool erase = false) {
  for (uint32_t i = 0; i < steps; ++i) {
    nowMs += 25;
    StickSample stick;
    stick.online = true;
    PadEvents pad;
    pad.online = true;
    if (erase) {
      pad.vx = vx;
      pad.vy = vy;
    } else {
      stick.vx = vx;
      stick.vy = vy;
    }
    eng.step(nowMs, stick, pad);
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "Usage: %s <out-dir>\n", argv[0]);
    return 1;
  }
  const std::string outDir = argv[1];
  DisplayFrame frame;

  // 1. Continuous strokes scene with status overlay ON.
  {
    SketchEngine eng;
    eng.reset();
    uint32_t nowMs = 0;
    StickSample bootStick;
    bootStick.online = true;
    bootStick.justConnected = true;
    eng.step(nowMs, bootStick, {true});

    // Diagonal + horizontal + vertical fast strokes with default Round 3px.
    drawSimulatedStickMove(eng, nowMs, 1.0f, -0.6f, 22);
    drawSimulatedStickMove(eng, nowMs, -1.0f, 0.0f, 35);
    drawSimulatedStickMove(eng, nowMs, 0.35f, 1.0f, 20);

    // Switch to size 9 Square without spurious jump.
    for (int i = 0; i < 6; ++i) {
      nowMs += 25;
      PadEvents p;
      p.online = true;
      p.start = true;
      if (i == 0) p.b = true;
      eng.step(nowMs, {true}, p);
    }
    drawSimulatedStickMove(eng, nowMs, 0.8f, -0.4f, 18);

    // Switch to size 12 Round and rest at center-right.
    for (int i = 0; i < 3; ++i) {
      nowMs += 25;
      PadEvents p;
      p.online = true;
      p.start = true;
      if (i == 0) p.a = true;
      eng.step(nowMs, {true}, p);
    }
    nowMs += 25;
    eng.step(nowMs, {true}, {true});

    renderDisplayFrame(eng, frame);
    writePgm(outDir + "/sketchtoy_strokes.pgm", frame);

    // 3. Same scene with Y overlay toggled OFF.
    nowMs += 25;
    PadEvents toggleY;
    toggleY.online = true;
    toggleY.y = true;
    eng.step(nowMs, {true}, toggleY);
    renderDisplayFrame(eng, frame);
    writePgm(outDir + "/sketchtoy_overlay_off.pgm", frame);
  }

  // 2. Brush gallery (odd/even sizes, Round/Square/Diamond), corners, halo over ink, and ERASE mode.
  {
    SketchEngine eng;
    eng.reset();
    const int sizes[] = {1, 2, 3, 4, 5, 6, 12, 21, 31};
    const BrushShape shapes[] = {BrushShape::Round, BrushShape::Square, BrushShape::Diamond};
    for (int r = 0; r < 3; ++r) {
      const int y = 78 + r * 62;
      for (int c = 0; c < 9; ++c) {
        const int x = 28 + c * 42;
        stampBrush(eng.canvas, x, y, sizes[c], shapes[r], true);
      }
    }
    // Corner stamps + dark swatch behind haloed status text to demonstrate halo legibility.
    stampBrush(eng.canvas, 0, 0, 15, BrushShape::Square, true);
    stampBrush(eng.canvas, 399, 0, 15, BrushShape::Square, true);
    stampBrush(eng.canvas, 0, 299, 15, BrushShape::Square, true);
    stampBrush(eng.canvas, 399, 299, 15, BrushShape::Square, true);
    strokeBrush(eng.canvas, 60, 10, 340, 26, 20, BrushShape::Square, true);

    // Solid bar erased cleanly in the middle, leaving cursor in ERASE mode.
    strokeBrush(eng.canvas, 90, 255, 310, 255, 25, BrushShape::Square, true);
    eng.posX = 140.0f;
    eng.posY = 255.0f;
    eng.brushSize = 15;
    eng.brushShape = BrushShape::Round;
    uint32_t nowMs = 100;
    eng.step(nowMs, {true, true, false, 512, 512, 2, 6, 0.0f, 0.0f}, {true});
    drawSimulatedStickMove(eng, nowMs, 0.7f, 0.0f, 20, true);

    renderDisplayFrame(eng, frame);
    writePgm(outDir + "/sketchtoy_brushes_erase.pgm", frame);
  }

  return 0;
}
