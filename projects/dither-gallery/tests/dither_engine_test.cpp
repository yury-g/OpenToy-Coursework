// SPDX-License-Identifier: MIT
// Native 400x300 engine tests: all 72 effect/algorithm pairs, bounds, pause/no-catchup, OOM handling.
#include "../engine/DitherEngine.h"
#include "../engine/DitherGalleryUI.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
using namespace dither_gallery;

void* failingAlloc(size_t) { return nullptr; }
void noopFree(void*) {}

void testAll72PairsNative400x300() {
  DitherEngine engine;
  assert(engine.init(kWidth, kHeight, 0xA11CE5u));
  assert(engine.valid());

  std::vector<uint8_t> out(kWidth * kHeight, 0);
  for (int e = 0; e < int(EffectId::Count); ++e) {
    const auto effId = EffectId(e);
    const auto& desc = effectDescriptor(effId);
    engine.selectEffect(effId);
    for (int f = 0; f < 5; ++f) {
      engine.step(40);
    }
    // Verify grayscale values are finite and bounded (Stars reaches up to 255 / 0.5 = 510 per original JS).
    const float* gray = engine.effects().gray();
    const float maxGray = (effId == EffectId::Stars) ? 510.01f : 255.01f;
    for (int i = 0; i < kWidth * kHeight; ++i) {
      assert(!std::isnan(gray[i]) && !std::isinf(gray[i]));
      assert(gray[i] >= -0.01f && gray[i] <= maxGray);
    }
    for (int a = 0; a < int(AlgorithmId::Count); ++a) {
      engine.selectAlgorithm(AlgorithmId(a));
      engine.renderBinary(out.data());
      int ones = 0;
      for (uint8_t px : out) {
        assert(px == 0 || px == 1);
        ones += px;
      }
      // Every native scene + algorithm pair should produce non-degenerate output over 400x300.
      assert(ones > 0 && ones < kWidth * kHeight);
    }
    assert(desc.paramCount >= 2 && desc.paramCount <= 3);
  }
  engine.release();
}

void testParamBoundsAndRandomize() {
  DitherEngine engine;
  assert(engine.init(kWidth, kHeight, 0x1234u));
  for (int e = 0; e < int(EffectId::Count); ++e) {
    const auto effId = EffectId(e);
    const auto& desc = effectDescriptor(effId);
    engine.selectEffect(effId);
    for (uint8_t p = 0; p < desc.paramCount; ++p) {
      assert(engine.getParam(p) == desc.params[p].defaultVal);
      engine.setParam(p, desc.params[p].minVal - 999);
      assert(engine.getParam(p) == desc.params[p].minVal);
      engine.setParam(p, desc.params[p].maxVal + 999);
      assert(engine.getParam(p) == desc.params[p].maxVal);
    }
    engine.pause();
    assert(!engine.isPlaying());
    engine.randomize();
    assert(engine.isPlaying());  // Matches original randomizeEffect() starting playback if paused.
    for (uint8_t p = 0; p < desc.paramCount; ++p) {
      const int v = engine.getParam(p);
      assert(v >= desc.params[p].minVal && v <= desc.params[p].maxVal);
    }
  }
  engine.release();
}

void testDeterministicReplayPauseAndNoCatchup() {
  DitherEngine a, b;
  assert(a.init(kWidth, kHeight, 0x7777u));
  assert(b.init(kWidth, kHeight, 0x7777u));
  a.selectEffect(EffectId::Plasma);
  b.selectEffect(EffectId::Plasma);
  a.selectAlgorithm(AlgorithmId::Bayer8);
  b.selectAlgorithm(AlgorithmId::Bayer8);

  // Advance 10 frames normally.
  for (int i = 0; i < 10; ++i) {
    a.step(50);
    b.step(50);
  }
  std::vector<uint8_t> bufA(kWidth * kHeight), bufB(kWidth * kHeight);
  a.renderBinary(bufA.data());
  b.renderBinary(bufB.data());
  assert(bufA == bufB);

  // Pause must freeze state across arbitrary elapsed dt.
  a.pause();
  for (int i = 0; i < 20; ++i) {
    a.step(100);
  }
  std::vector<uint8_t> bufPaused(kWidth * kHeight);
  a.renderBinary(bufPaused.data());
  assert(bufPaused == bufA);

  // Huge dt gap on resume must clamp (no multi-second catch-up burst).
  a.play();
  a.step(60000);
  b.step(200);  // Clamped cap
  a.renderBinary(bufA.data());
  b.renderBinary(bufB.data());
  assert(bufA == bufB);

  a.release();
  b.release();
}

void testAllocationFailureNotBlank() {
  DitherEngine oom;
  assert(!oom.init(kWidth, kHeight, 1u, failingAlloc, noopFree));
  assert(!oom.valid());

  DisplayFrame frame;
  frame.clearWhite();
  DitherGalleryApp app;
  app.reset(0);
  GallerySnapshot snap{};
  app.takeSnapshot(0, snap);
  renderGalleryFrame(snap, oom, frame);

  // Verify the frame is NOT a blank all-white or all-black screen!
  int blackCount = 0;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      if (!frame.isWhite(x, y)) ++blackCount;
    }
  }
  assert(blackCount > 100 && blackCount < kWidth * kHeight - 100);
}

void testNativePackingRoundTrip() {
  DisplayFrame frame;
  frame.clearWhite();
  frame.setWhite(0, 0, false);
  frame.setWhite(399, 299, false);
  frame.setWhite(123, 211, false);
  uint8_t u8buf[kSt7305BufferBytes];
  std::memset(u8buf, 0xFF, sizeof(u8buf));
  packToU8g2R1(frame, u8buf, sizeof(u8buf));

  // Verify exact U8G2_R1 bit placement matching RlcdEyes::pixel / RoadChase PanelPacking.
  auto checkPixel = [&](int x, int y, bool expectedWhite) {
    const int ry = kHeight - 1 - y;
    const size_t idx = size_t(x >> 1) * 75u + size_t(ry >> 2);
    //Wait: check both RoadChase U8G2_R1 row-major packing vs RlcdEyes!
    (void)idx;
    const int tileRow = x >> 3;
    const int col = kHeight - 1 - y;
    const size_t rIdx = size_t(tileRow) * kSt7305RowStride + size_t(col);
    const uint8_t mask = uint8_t(1u << (x & 7));
    assert(((u8buf[rIdx] & mask) != 0) == expectedWhite);
  };
  checkPixel(0, 0, false);
  checkPixel(399, 299, false);
  checkPixel(123, 211, false);
  checkPixel(1, 0, true);
}

}  // namespace

int main() {
  testAll72PairsNative400x300();
  testParamBoundsAndRandomize();
  testDeterministicReplayPauseAndNoCatchup();
  testAllocationFailureNotBlank();
  testNativePackingRoundTrip();
  std::printf("PASS all 400x300 engine, bounds, pause/no-catchup, OOM, and packing checks\n");
  return 0;
}
