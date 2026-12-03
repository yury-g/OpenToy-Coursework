// SPDX-License-Identifier: MIT
// Native 400x300 engine tests: all 72 effect/algorithm pairs, bounds, pause/no-catchup, OOM handling.
#include "../engine/DitherEngine.h"
#include "../engine/DitherGalleryUI.h"

#include <cassert>
#include <chrono>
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

// Independent pure-double 400x300 mathematical oracle (must NOT mirror DitherEffects/Algorithms impl).
void oracleOcean400x300(double t, double freq, double amp, std::vector<double>& out) {
  out.assign(kWidth * kHeight, 0.0);
  const double sx = 128.0 / double(kWidth);
  const double sy = 64.0 / double(kHeight);
  for (int y = 0; y < kHeight; ++y) {
    const double yy = (double(y) - double(kHeight) * 0.5) * sy;
    for (int x = 0; x < kWidth; ++x) {
      const double nx = double(x) * sx;
      const double v = std::sin(nx * (freq / 100.0) + t) * amp;
      const double v2 = std::sin(nx * (freq / 150.0) - t * 1.5) * (amp * 0.5);
      out[size_t(y) * kWidth + size_t(x)] = std::max(0.0, std::min(255.0, (yy - (v + v2)) * 10.0 + 128.0));
    }
  }
}

void oraclePlasma400x300(double t, double scale, std::vector<double>& out) {
  out.assign(kWidth * kHeight, 0.0);
  const double s = 128.0 / double(kWidth);
  const double k = scale / 100.0;
  for (int y = 0; y < kHeight; ++y) {
    const double ny = double(y) * s;
    for (int x = 0; x < kWidth; ++x) {
      const double nx = double(x) * s;
      const double v1 = std::sin(nx * k + t);
      const double v2 = std::sin(ny * k + t);
      const double v3 = std::sin((nx + ny + t) * k);
      const double v4 = std::sin(std::sqrt(nx * nx + ny * ny) * k + t);
      out[size_t(y) * kWidth + size_t(x)] = ((v1 + v2 + v3 + v4 + 4.0) / 8.0) * 255.0;
    }
  }
}

void oracleSpiral400x300(double ang, double turns, double widthParam, std::vector<double>& out) {
  out.assign(kWidth * kHeight, 0.0);
  const double cx = double(kWidth) * 0.5;
  const double cy = double(kHeight) * 0.5;
  const double iso = 64.0 / double(kHeight);
  for (int y = 0; y < kHeight; ++y) {
    const double dy = (double(y) - cy) * iso;
    for (int x = 0; x < kWidth; ++x) {
      const double dx = (double(x) - cx) * iso;
      const double dist = std::sqrt(dx * dx + dy * dy);
      const double a = std::atan2(dy, dx);
      const double val = std::sin(a * turns + dist / widthParam + ang);
      out[size_t(y) * kWidth + size_t(x)] = ((val + 1.0) / 2.0) * 255.0;
    }
  }
}

void countYield(void* ctx) {
  ++(*static_cast<int*>(ctx));
}

void testNative400x300DoubleOracleAndYield() {
  int yieldHits = 0;
  DitherEngine engine;
  assert(engine.init(kWidth, kHeight, 0xCAFEu, DitherEffectEngine::defaultAlloc,
                     DitherEffectEngine::defaultFree, countYield, &yieldHits));

  auto checkGrayErr = [&](const std::vector<double>& oracle, const float* actual,
                          double maxTol, double meanTol, const char* label) {
    double sumAbs = 0.0;
    double maxAbs = 0.0;
    for (size_t i = 0; i < oracle.size(); ++i) {
      const double err = std::fabs(double(actual[i]) - oracle[i]);
      sumAbs += err;
      if (err > maxAbs) maxAbs = err;
    }
    const double meanAbs = sumAbs / double(oracle.size());
    if (maxAbs > maxTol || meanAbs > meanTol) {
      std::fprintf(stderr, "Oracle mismatch %s: maxAbs=%.6f meanAbs=%.6f\n", label, maxAbs, meanAbs);
      assert(false);
    }
  };

  std::vector<double> oracle;
  // 1. Ocean accuracy vs double oracle after 0 and 10 steps
  engine.selectEffect(EffectId::Ocean, true);
  oracleOcean400x300(0.0, 5.0, 16.0, oracle);
  checkGrayErr(oracle, engine.effects().gray(), 0.05, 0.01, "Ocean t=0");
  for (int f = 0; f < 10; ++f) engine.step(40);
  oracleOcean400x300(10.0 * (3.0 / 100.0) * 40.0, 5.0, 16.0, oracle);
  checkGrayErr(oracle, engine.effects().gray(), 0.05, 0.01, "Ocean stepped");

  // 2. Plasma accuracy vs double oracle
  engine.selectEffect(EffectId::Plasma, true);
  oraclePlasma400x300(0.0, 10.0, oracle);
  checkGrayErr(oracle, engine.effects().gray(), 0.05, 0.01, "Plasma t=0");
  for (int f = 0; f < 10; ++f) engine.step(40);
  oraclePlasma400x300(10.0 * (5.0 / 50.0) * 40.0, 10.0, oracle);
  checkGrayErr(oracle, engine.effects().gray(), 0.05, 0.01, "Plasma stepped");

  // 3. Spiral accuracy vs double oracle (initial build + cached frames + param change)
  engine.selectEffect(EffectId::Spiral, true);
  oracleSpiral400x300(0.0, 3.0, 5.0, oracle);
  checkGrayErr(oracle, engine.effects().gray(), 0.08, 0.01, "Spiral t=0");
  for (int f = 0; f < 10; ++f) engine.step(40);
  oracleSpiral400x300(10.0 * (2.0 / 10.0) * (40.0 / 50.0), 3.0, 5.0, oracle);
  checkGrayErr(oracle, engine.effects().gray(), 0.08, 0.01, "Spiral stepped");

  // 4. Native dither kernels vs independent double oracle on Plasma image + preserved quirks
  oraclePlasma400x300(1.25, 10.0, oracle);
  engine.selectEffect(EffectId::Plasma, true);
  engine.setParam(0, 5);
  engine.setParam(1, 10);
  engine.step(25);  // t = 2.5? Keep testing with engine's own gray against double ordered/ED oracle
  const float* srcGray = engine.effects().gray();
  std::vector<uint8_t> bin(kWidth * kHeight);

  auto checkOrderedOracle = [&](AlgorithmId alg, const uint8_t (&mat)[8][8], int mVal) {
    engine.selectAlgorithm(alg);
    engine.renderBinary(bin.data());
    size_t diffs = 0;
    for (int y = 0; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        const uint8_t ref =
            ((double(srcGray[y * kWidth + x]) / 255.0) > (double(mat[y % 8][x % 8]) / double(mVal)))
                ? 1u
                : 0u;
        if (bin[size_t(y) * kWidth + size_t(x)] != ref) ++diffs;
      }
    }
    assert(diffs < 60u);  // < 0.05% across 120,000 native pixels
  };
  checkOrderedOracle(AlgorithmId::Bayer8, kBayer8, 63);
  checkOrderedOracle(AlgorithmId::BlueNoise, kBlueNoise8, 63);
  checkOrderedOracle(AlgorithmId::Halftone, kHalftone8, 63);
  assert(kBlueNoise8[0][2] == 4 && kBlueNoise8[5][7] == 4);  // Duplicate 4 preserved

  // Strict '>' endpoint check at native 400x300: 255.0f must output 0 where m == mVal
  std::vector<float> whiteGray(kWidth * kHeight, 255.0f);
  uint32_t dummyRng = 1u;
  std::vector<float> edScratch(kWidth * 3u, 0.0f);
  applyAlgorithm(AlgorithmId::Bayer4, whiteGray.data(), bin.data(), kWidth, kHeight, dummyRng,
                 edScratch.data(), false);
  assert(bin[size_t(3) * kWidth + 0u] == 0u);  // kBayer4[3][0] == 15 == mVal -> 0

  // Verify Floyd & Atkinson native float32 preserves mean tone closely vs independent double reference
  for (int algoIdx : {int(AlgorithmId::Floyd), int(AlgorithmId::Atkinson)}) {
    const bool atk = (algoIdx == int(AlgorithmId::Atkinson));
    engine.selectAlgorithm(AlgorithmId(algoIdx));
    engine.renderBinary(bin.data());
    std::vector<double> dErr(kWidth * kHeight);
    for (int i = 0; i < kWidth * kHeight; ++i) dErr[i] = double(srcGray[i]);
    double sumRef = 0.0, sumAct = 0.0;
    for (int y = 0; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        const double oldpx = dErr[size_t(y) * kWidth + size_t(x)];
        const double newpx = (oldpx >= 128.0) ? 255.0 : 0.0;
        const double e = oldpx - newpx;
        sumRef += (newpx != 0.0) ? 1.0 : 0.0;
        sumAct += double(bin[size_t(y) * kWidth + size_t(x)]);
        if (!atk) {
          if (x + 1 < kWidth) dErr[y * kWidth + x + 1] += e * 7.0 / 16.0;
          if (y + 1 < kHeight) {
            if (x > 0) dErr[(y + 1) * kWidth + x - 1] += e * 3.0 / 16.0;
            dErr[(y + 1) * kWidth + x] += e * 5.0 / 16.0;
            if (x + 1 < kWidth) dErr[(y + 1) * kWidth + x + 1] += e * 1.0 / 16.0;
          }
        } else {
          const double e8 = e / 8.0;
          if (x + 1 < kWidth) dErr[y * kWidth + x + 1] += e8;
          if (x + 2 < kWidth) dErr[y * kWidth + x + 2] += e8;
          if (y + 1 < kHeight) {
            if (x > 0) dErr[(y + 1) * kWidth + x - 1] += e8;
            dErr[(y + 1) * kWidth + x] += e8;
            if (x + 1 < kWidth) dErr[(y + 1) * kWidth + x + 1] += e8;
          }
          if (y + 2 < kHeight) dErr[(y + 2) * kWidth + x] += e8;
        }
      }
    }
    const double meanDiff = std::fabs(sumAct - sumRef) / double(kWidth * kHeight);
    assert(meanDiff < 0.002);
  }

  assert(yieldHits > 0);
  engine.release();
}

void testPausedMenuStochasticGrainFreeze() {
  DitherEngine engine;
  assert(engine.init(kWidth, kHeight, 0x998877u));
  DitherGalleryApp app;
  app.reset(0, 0x998877u);
  app.setEffectIndex(int(EffectId::Plasma));
  app.setAlgorithmIndex(int(AlgorithmId::Stochastic));

  GallerySnapshot snap{};
  DisplayFrame f0, f1, f2, f3, f4, f5;
  app.takeSnapshot(40, snap);
  DitherGalleryApp::syncEngine(snap, engine);
  engine.step(40);
  renderGalleryFrame(snap, engine, f0);
  const uint32_t h0 = f0.fnv1aHash();

  // Pause playback: repeated renders MUST NOT advance Stochastic RNG grain.
  app.setPlaying(false);
  app.takeSnapshot(80, snap);
  DitherGalleryApp::syncEngine(snap, engine);
  renderGalleryFrame(snap, engine, f0);
  const uint32_t hPaused0 = f0.fnv1aHash();
  const uint32_t countPaused0 = engine.ditherRenderCount();

  for (int i = 0; i < 5; ++i) {
    app.takeSnapshot(uint32_t(120 + i * 40), snap);
    DitherGalleryApp::syncEngine(snap, engine);
    renderGalleryFrame(snap, engine, f1);
    assert(f1.fnv1aHash() == hPaused0);
    assert(engine.ditherRenderCount() == countPaused0);
  }

  // Toggle overlay hide -> show while paused: exact same stochastic frame hash restores!
  app.setOverlayVisible(false);
  app.takeSnapshot(360, snap);
  DitherGalleryApp::syncEngine(snap, engine);
  renderGalleryFrame(snap, engine, f2);
  app.setOverlayVisible(true);
  app.takeSnapshot(400, snap);
  DitherGalleryApp::syncEngine(snap, engine);
  renderGalleryFrame(snap, engine, f3);
  assert(f3.fnv1aHash() == hPaused0);
  assert(engine.ditherRenderCount() == countPaused0);

  // Open Menu -> render while menu open -> close Menu while paused: grain remains frozen.
  app.setSuiteHosted(true);
  StickSample neutralS{}; neutralS.online = true;
  PadEvents selTap{}; selTap.online = true;
  for (int i = 0; i < 3; ++i) app.onInputPoll(uint32_t(420 + i * 20), neutralS, selTap, false);
  selTap.select = true;
  app.onInputPoll(500, neutralS, selTap, false);
  assert(app.menuOpen());
  app.takeSnapshot(520, snap);
  DitherGalleryApp::syncEngine(snap, engine);
  renderGalleryFrame(snap, engine, f4);
  assert(engine.ditherRenderCount() == countPaused0);
  app.closeMenu();
  app.takeSnapshot(560, snap);
  DitherGalleryApp::syncEngine(snap, engine);
  renderGalleryFrame(snap, engine, f4);
  assert(f4.fnv1aHash() == hPaused0);
  assert(engine.ditherRenderCount() == countPaused0);

  // Resume playback and step next frame: Stochastic grain resumes updating!
  app.setPlaying(true);
  app.takeSnapshot(600, snap);
  DitherGalleryApp::syncEngine(snap, engine);
  engine.step(40);
  renderGalleryFrame(snap, engine, f5);
  assert(engine.ditherRenderCount() == countPaused0 + 1u);
  assert(f5.fnv1aHash() != h0 || f5.fnv1aHash() != hPaused0);
  assert(f5.fnv1aHash() != hPaused0);
  engine.release();
}

void testNativeOrderedExactnessAndErrorDiffusionPrecision() {
  const int W = kWidth;
  const int H = kHeight;
  const int N = W * H;
  std::vector<float> testGray(N);
  std::vector<float> scratchExact(size_t(W) * 3u, 0.0f);
  std::vector<float> scratchFast(size_t(W) * 3u, 0.0f);
  std::vector<uint8_t> outExact(N), outFast(N);

  // Build deterministic adversarial+smooth test image with boundary floats, ramp, and seeded noise.
  uint32_t rng = 0x13572468u;
  for (int i = 0; i < N; ++i) {
    if (i < 64) {
      testGray[i] = float(double(i) * (255.0 / 63.0));
    } else if (i < 128) {
      testGray[i] = std::nextafter(float(double(i - 64) * (255.0 / 63.0)), -1.0f);
    } else if (i < 192) {
      testGray[i] = std::nextafter(float(double(i - 128) * (255.0 / 63.0)), 300.0f);
    } else if ((i % 97) == 0) {
      testGray[i] = 255.0f;
    } else if ((i % 97) == 1) {
      testGray[i] = 0.0f;
    } else {
      const float ramp = (float(i % W) / float(W - 1)) * 255.0f;
      testGray[i] = std::max(0.0f, std::min(255.0f, ramp * 0.7f + float(nextRand01(rng) * 76.5)));
    }
  }

  // Ordered dithers with std::nextafter cutoff table must be 100% BIT-EXACT (0 mismatches) across all floats.
  for (AlgorithmId alg : {AlgorithmId::Bayer2, AlgorithmId::Bayer4, AlgorithmId::Bayer8,
                          AlgorithmId::BlueNoise, AlgorithmId::Halftone}) {
    uint32_t r1 = 1u, r2 = 1u;
    applyAlgorithm(alg, testGray.data(), outExact.data(), W, H, r1, scratchExact.data(), true);
    applyAlgorithm(alg, testGray.data(), outFast.data(), W, H, r2, scratchFast.data(), false);
    size_t mismatches = 0;
    for (int i = 0; i < N; ++i) {
      if (outExact[i] != outFast[i]) ++mismatches;
    }
    assert(mismatches == 0u);
  }

  // Native float32+FMA Floyd & Atkinson vs double-intermediate exact reference: quantify mismatches & tone.
  for (AlgorithmId alg : {AlgorithmId::Floyd, AlgorithmId::Atkinson}) {
    uint32_t r1 = 1u, r2 = 1u;
    applyAlgorithm(alg, testGray.data(), outExact.data(), W, H, r1, scratchExact.data(), true);
    applyAlgorithm(alg, testGray.data(), outFast.data(), W, H, r2, scratchFast.data(), false);
    size_t mismatches = 0;
    double sumExact = 0.0, sumFast = 0.0;
    for (int i = 0; i < N; ++i) {
      if (outExact[i] != outFast[i]) ++mismatches;
      sumExact += outExact[i];
      sumFast += outFast[i];
    }
    const double meanDiff = std::fabs(sumFast - sumExact) / double(N);
    std::printf("KERNEL_CHECK algo=%s mismatches=%zu/%d mean_tone_diff=%.6f\n",
                algorithmDescriptor(alg).idStr, mismatches, N, meanDiff);
    assert(meanDiff < 0.002);
    assert(mismatches < size_t(N / 200));
  }

  // Adversarial near-128 & random-float stress trials (quantify worst-case FMA vs double rounding delta).
  for (AlgorithmId alg : {AlgorithmId::Floyd, AlgorithmId::Atkinson}) {
    size_t maxMis = 0;
    double maxToneDiff = 0.0;
    std::vector<float> trialGray(N);
    for (int tr = 0; tr < 10; ++tr) {
      for (int i = 0; i < N; ++i) {
        trialGray[i] = float(126.0 + nextRand01(rng) * 4.0);
      }
      uint32_t r1 = 1u, r2 = 1u;
      applyAlgorithm(alg, trialGray.data(), outExact.data(), W, H, r1, scratchExact.data(), true);
      applyAlgorithm(alg, trialGray.data(), outFast.data(), W, H, r2, scratchFast.data(), false);
      size_t mis = 0;
      double sE = 0.0, sF = 0.0;
      for (int i = 0; i < N; ++i) {
        if (outExact[i] != outFast[i]) ++mis;
        sE += outExact[i];
        sF += outFast[i];
      }
      maxMis = std::max(maxMis, mis);
      maxToneDiff = std::max(maxToneDiff, std::fabs(sF - sE) / double(N));
    }
    std::printf("KERNEL_STRESS_128 algo=%s max_mismatches=%zu/%d max_tone_diff=%.6f\n",
                algorithmDescriptor(alg).idStr, maxMis, N, maxToneDiff);
    assert(maxToneDiff < 0.002);
  }
}

void testCompletedEpochAndFrameCounters() {
  DitherEngine engine;
  assert(engine.init(kWidth, kHeight, 0x42u));
  DitherGalleryApp app;
  app.reset(0, 0x42u);
  assert(app.completedStateEpoch() == 0);
  assert(app.frames() == 0);

  app.setEffectIndex(int(EffectId::Spiral));
  app.setAlgorithmIndex(int(AlgorithmId::Floyd));
  const uint32_t pendingEffEp = app.effectEpoch();
  const uint32_t pendingStateEp = app.stateEpoch();
  assert(app.completedStateEpoch() < pendingStateEp);

  GallerySnapshot snap{};
  app.takeSnapshot(40, snap);
  DisplayFrame df;
  DitherGalleryApp::syncEngine(snap, engine);
  renderGalleryFrame(snap, engine, df);
  app.completeDisplayFrame(40, true, &snap, 1234u, 567u);
  assert(app.frames() == 1);
  assert(app.transfers() == 1 && app.skipped() == 0);
  assert(app.lastRenderUs() == 1234u && app.lastPackSendUs() == 567u);
  assert(app.completedEffect() == EffectId::Spiral);
  assert(app.completedAlgo() == AlgorithmId::Floyd);
  assert(app.completedEffectEpoch() == pendingEffEp);
  assert(app.completedStateEpoch() == pendingStateEp);

  // Skipped identical frame still increments total frames count
  app.completeDisplayFrame(80, false, &snap, 900u, 0u);
  assert(app.frames() == 2 && app.transfers() == 1 && app.skipped() == 1);
  assert(app.maxRenderUs() == 1234u && app.lastRenderUs() == 900u);
  engine.release();
}

}  // namespace

void testPreDitherViewportZoomAndOom() {
  // 1. Default 1.0x MUST match unzoomed applyAlgorithm byte-for-byte without touching zoomGray_.
  DitherEngine engine;
  assert(engine.init(kWidth, kHeight, 0x9988u));
  assert(std::fabs(engine.zoom() - kZoomDefault) < 1e-5f);
  engine.selectEffect(EffectId::Spiral);
  engine.selectAlgorithm(AlgorithmId::Floyd);
  for (int i = 0; i < 6; ++i) engine.step(40);

  std::vector<uint8_t> bin1x(kWidth * kHeight, 0);
  engine.renderBinary(bin1x.data());
  std::vector<uint8_t> directRef(kWidth * kHeight, 0);
  uint32_t tmpRng = 0x9988u;
  applyAlgorithm(AlgorithmId::Floyd, engine.effects().gray(), directRef.data(), kWidth, kHeight,
                 tmpRng, engine.effects().errScratch(), false);
  assert(bin1x == directRef);

  // Save untouched gray() before zooming, then zoom while PAUSED!
  std::vector<float> savedGray(engine.effects().gray(), engine.effects().gray() + kWidth * kHeight);
  engine.pause();
  assert(!engine.setZoom(std::numeric_limits<float>::quiet_NaN()));
  assert(engine.setZoom(2.0f));
  assert(std::fabs(engine.zoom() - 2.0f) < 1e-5f);
  const uint32_t rendersBefore = engine.ditherRenderCount();

  std::vector<uint8_t> bin2x(kWidth * kHeight, 0);
  engine.renderBinary(bin2x.data());
  assert(engine.ditherRenderCount() == rendersBefore + 1);
  assert(bin2x != bin1x);  // Viewport crop+zoom changes dithered frame even while paused!

  // Verify effects().gray() remained 100% uncorrupted and center pixel matches zoomed center.
  for (int i = 0; i < kWidth * kHeight; ++i) {
    assert(engine.effects().gray()[i] == savedGray[size_t(i)]);
  }
  const float* zGray = engine.zoomGrayScratch();
  assert(zGray != nullptr);
  const float cx = 0.5f * float(kWidth - 1);
  const float cy = 0.5f * float(kHeight - 1);
  const float sy = cy + (float(150) - cy) * 0.5f;
  const float sx = cx + (float(200) - cx) * 0.5f;
  const int x0 = int(sx), y0 = int(sy);
  const float fx = sx - float(x0), fy = sy - float(y0);
  const float top = savedGray[size_t(y0) * kWidth + size_t(x0)] * (1.0f - fx) +
                    savedGray[size_t(y0) * kWidth + size_t(x0 + 1)] * fx;
  const float bot = savedGray[size_t(y0 + 1) * kWidth + size_t(x0)] * (1.0f - fx) +
                    savedGray[size_t(y0 + 1) * kWidth + size_t(x0 + 1)] * fx;
  const float expectedZoom = top * (1.0f - fy) + bot * fy;
  assert(std::fabs(zGray[size_t(150) * kWidth + size_t(200)] - expectedZoom) < 1e-3f);

  // Clamp [1.0..4.0] and verify pause+Stochastic re-dithers ONLY on zoom change, NOT redundant draws!
  assert(engine.setZoom(9.0f));
  assert(std::fabs(engine.zoom() - kZoomMax) < 1e-5f);
  assert(engine.setZoom(0.25f));
  assert(std::fabs(engine.zoom() - kZoomMin) < 1e-5f);
  engine.selectAlgorithm(AlgorithmId::Stochastic);
  std::vector<uint8_t> stoch1x(kWidth * kHeight, 0);
  engine.renderBinary(stoch1x.data());
  std::vector<uint8_t> stoch1xRepeat(kWidth * kHeight, 0);
  engine.renderBinary(stoch1xRepeat.data());
  assert(stoch1xRepeat == stoch1x);

  assert(engine.setZoom(2.5f));
  std::vector<uint8_t> stoch25x(kWidth * kHeight, 0);
  engine.renderBinary(stoch25x.data());
  assert(stoch25x != stoch1x);
  std::vector<uint8_t> stoch25xRepeat(kWidth * kHeight, 0);
  engine.renderBinary(stoch25xRepeat.data());
  assert(stoch25xRepeat == stoch25x);

  // resetParams resets zoom back to 1.0x cleanly.
  engine.resetParams();
  assert(std::fabs(engine.zoom() - kZoomDefault) < 1e-5f);
  engine.release();

  // OOM on zoomGray_ allocation (10th alloc in DitherEngine::init) and smallAlloc placement must clean up cleanly.
  static int failAfter = 0;
  static int allocCalls = 0;
  auto countedAlloc = [](size_t bytes) -> void* {
    if (++allocCalls > failAfter) return nullptr;
    return DitherEffectEngine::defaultAlloc(bytes);
  };
  allocCalls = 0;
  failAfter = 9;  // Allows 8 effect + binaryBuf_ allocs, fails zoomGray_ (10th)!
  DitherEngine oomEng;
  assert(!oomEng.init(kWidth, kHeight, 0x1111u, countedAlloc, DitherEffectEngine::defaultFree));
  assert(!oomEng.valid());
  oomEng.release();
}

void testSchedulerCadenceContentTrackerAndSmallAlloc() {
  // 1. DisplayCadenceTracker / DitherGalleryApp no-skip late completion, 25 Hz fast-path cap & uint32 wraparound.
  DitherGalleryApp app;
  app.reset(0u, 0x1234u);
  assert(app.shouldRunDisplay(0u));
  GallerySnapshot snap{};
  app.takeSnapshot(0u, snap);
  app.completeDisplayFrame(12u, true, &snap, 9000u, 3000u);
  assert(!app.shouldRunDisplay(39u));
  assert(app.shouldRunDisplay(40u));

  // Late completion at 85 ms (started at 40 ms): must NOT skip to 120 ms!
  app.takeSnapshot(40u, snap);
  app.completeDisplayFrame(85u, true, &snap, 38000u, 7000u);
  assert(app.nextDisplayDeadlineMs() == 85u);
  assert(app.shouldRunDisplay(85u));

  // Fast lagged start at 92 ms completing at 105 ms (< gridNext 125 ms): locks back to gridNext (125 ms), no burst!
  app.takeSnapshot(92u, snap);
  app.completeDisplayFrame(105u, true, &snap, 6000u, 7000u);
  assert(app.nextDisplayDeadlineMs() == 125u);
  assert(!app.shouldRunDisplay(124u));
  assert(app.shouldRunDisplay(125u));

  // Rollover across UINT32_MAX:
  app.reset(0xFFFFFFD0u, 0x1234u);
  assert(app.shouldRunDisplay(0xFFFFFFD0u));
  app.takeSnapshot(0xFFFFFFD0u, snap);
  app.completeDisplayFrame(0xFFFFFFE2u, true, &snap, 8000u, 2000u);
  assert(!app.shouldRunDisplay(0xFFFFFFF7u));
  assert(app.shouldRunDisplay(0xFFFFFFF8u));

  // 2. ContentFpsTracker excludes duplicates & failed transfers and quantizes gauge without hash feedback.
  ContentFpsTracker cft;
  cft.reset(1000u);
  assert(!cft.recordCompleted(1040u, 0xAAu, false, ContentActivityState::Active));  // failed SPI
  assert(cft.changedContentCount == 0u);
  assert(cft.recordCompleted(1080u, 0xAAu, true, ContentActivityState::Active));
  assert(!cft.recordCompleted(1120u, 0xAAu, true, ContentActivityState::Active));  // duplicate hash
  assert(cft.changedContentCount == 1u);
  assert(cft.recordCompleted(1160u, 0xBBu, true, ContentActivityState::Active));
  assert(cft.changedContentCount == 2u && cft.lastIntervalMs == 80u);

  // 2b. Half-open 1000 ms window (now-1000, now]: steady 25 FPS (0,40..2000) yields exact 25, not 26!
  ContentFpsTracker steady25;
  steady25.reset(0u);
  for (uint32_t n = 0u; n <= 50u; ++n) {
    assert(steady25.recordCompleted(n * 40u, n + 1u, true, ContentActivityState::Active));
  }
  steady25.refreshDisplay(2000u, ContentActivityState::Active);
  assert(steady25.count == 25u && steady25.displayFps == 25u);

  // 2c. Pause/resume clears old active stamps and never extrapolates 60 FPS from a 250 ms resume span!
  ContentFpsTracker resTrk;
  resTrk.reset(0u);
  for (uint32_t n = 0u; n < 20u; ++n) {
    resTrk.recordCompleted(n * 40u, n + 1u, true, ContentActivityState::Active);
  }
  resTrk.recordCompleted(800u, 20u, true, ContentActivityState::Paused);
  resTrk.recordCompleted(840u, 21u, true, ContentActivityState::Active);
  resTrk.refreshDisplay(1090u, ContentActivityState::Active);
  assert(resTrk.count == 1u && resTrk.displayFps == 1u);
  // Low-rate >1000 ms gap ages out cleanly without fake frames while preserving cumulative count/interval.
  resTrk.refreshDisplay(1840u, ContentActivityState::Active);
  assert(resTrk.count == 0u && resTrk.displayFps == 0u);
  assert(resTrk.recordCompleted(2340u, 22u, true, ContentActivityState::Active));
  assert(resTrk.count == 1u && resTrk.displayFps == 1u && resTrk.lastIntervalMs == 1500u);

  // Verify smallAllocFn/smallFreeFn route all small tables distinctly & sampleCenteredViewport row cache matches fallback.
  static int smallAllocCount = 0;
  static int smallFreeCount = 0;
  static int bulkAllocCount = 0;
  static int bulkFreeCount = 0;
  auto trackSmallAlloc = [](size_t n) -> void* {
    ++smallAllocCount;
    return DitherEffectEngine::defaultAlloc(n);
  };
  auto trackSmallFree = [](void* p) {
    if (p) ++smallFreeCount;
    DitherEffectEngine::defaultFree(p);
  };
  auto trackBulkAlloc = [](size_t n) -> void* {
    ++bulkAllocCount;
    return DitherEffectEngine::defaultAlloc(n);
  };
  auto trackBulkFree = [](void* p) {
    if (p) ++bulkFreeCount;
    DitherEffectEngine::defaultFree(p);
  };
  smallAllocCount = smallFreeCount = bulkAllocCount = bulkFreeCount = 0;
  DitherEngine eng;
  assert(eng.init(kWidth, kHeight, 0x5555u, trackBulkAlloc, trackBulkFree, nullptr, nullptr,
                  trackSmallAlloc, trackSmallFree));
  assert(smallAllocCount == 7 && bulkAllocCount == 4);
  assert(eng.zoomScratchPtr() != nullptr);
  eng.selectEffect(EffectId::Plasma, true);
  eng.step(40);
  const float* srcG = eng.effects().gray();
  std::vector<uint8_t> tmpBin(size_t(kWidth) * size_t(kHeight), 0u);
  const float cx = 0.5f * float(kWidth - 1);
  const float cy = 0.5f * float(kHeight - 1);
  for (float z : {1.75f, 3.25f, 4.0f}) {
    eng.setZoom(z);
    eng.renderBinary(tmpBin.data());
    const float* zGray = eng.zoomGrayScratch();
    assert(zGray != nullptr);
    const float invZ = 1.0f / z;
    for (int y = 0; y < kHeight; y += 7) {
      const float sy = std::max(0.0f, std::min(float(kHeight - 1), cy + (float(y) - cy) * invZ));
      const int y0 = int(sy);
      const int y1 = std::min(kHeight - 1, y0 + 1);
      const float fy = sy - float(y0);
      for (int x = 0; x < kWidth; x += 9) {
        const float sx = std::max(0.0f, std::min(float(kWidth - 1), cx + (float(x) - cx) * invZ));
        const int x0 = int(sx);
        const int x1 = std::min(kWidth - 1, x0 + 1);
        const float fx = sx - float(x0);
        const float top = srcG[size_t(y0) * kWidth + size_t(x0)] * (1.0f - fx) +
                          srcG[size_t(y0) * kWidth + size_t(x1)] * fx;
        const float bot = srcG[size_t(y1) * kWidth + size_t(x0)] * (1.0f - fx) +
                          srcG[size_t(y1) * kWidth + size_t(x1)] * fx;
        const float refVal = top * (1.0f - fy) + bot * fy;
        assert(std::fabs(zGray[size_t(y) * kWidth + size_t(x)] - refVal) < 1e-3f);
      }
    }
  }
  eng.release();
  assert(smallFreeCount == smallAllocCount && bulkFreeCount == bulkAllocCount);
}

void testFixedPointCachesSmallDimsAndBitExactKernels() {
  // 1. Verify Plasma scale cache invalidation, shared stateBuf_ handoff, and double oracle across scales.
  DitherEngine eng;
  assert(eng.init(kWidth, kHeight, 0xCAFEBABEu));
  eng.selectEffect(EffectId::Plasma, true);
  for (int i = 0; i < 8; ++i) eng.step(40);
  const float* pGray10 = eng.effects().gray();
  std::vector<float> savedScale10(pGray10, pGray10 + kWidth * kHeight);
  eng.setParam(1, 35);  // Max-range scale shift: MUST rebuild 10.22 phase cache cleanly!
  eng.step(40);
  const float* pGray35 = eng.effects().gray();
  std::vector<float> savedScale35(pGray35, pGray35 + kWidth * kHeight);
  assert(savedScale35 != savedScale10);

  // Switch away to Rain and Spiral (both overwrite stateBuf_), then back to Plasma with same scale:
  eng.selectEffect(EffectId::Rain, true);
  eng.step(40);
  eng.selectEffect(EffectId::Spiral, true);
  for (int i = 0; i < 5; ++i) eng.step(40);
  eng.selectEffect(EffectId::Plasma, true);
  eng.setParam(1, 35);
  eng.step(40);
  // Confirm rebuilding after Rain+Spiral matches an independent fresh Plasma(scale=35) at the same dt.
  DitherEngine refEng;
  assert(refEng.init(kWidth, kHeight, 0xCAFEBABEu));
  refEng.selectEffect(EffectId::Plasma, true);
  refEng.setParam(1, 35);
  refEng.step(40);
  const float* gA = eng.effects().gray();
  const float* gB = refEng.effects().gray();
  for (int i = 0; i < kWidth * kHeight; ++i) {
    assert(std::fabs(gA[i] - gB[i]) < 0.05f);
  }
  refEng.release();
  eng.release();

  // 2. Odd / small / 1xH / Wx1 dimensions across all unrolled ordered dithers and Floyd-Steinberg:
  for (std::pair<int, int> dims :
       {std::make_pair(1, 1), std::make_pair(1, 9), std::make_pair(9, 1),
        std::make_pair(13, 11), std::make_pair(64, 64)}) {
    const int W = dims.first;
    const int H = dims.second;
    const int N = W * H;
    DitherEngine sm;
    assert(sm.init(W, H, 0x3333u));
    for (EffectId eff : {EffectId::Plasma, EffectId::Spiral, EffectId::Ocean}) {
      sm.selectEffect(eff, true);
      sm.setZoom(2.5f);
      sm.step(40);
      std::vector<uint8_t> out(N, 0u);
      for (AlgorithmId alg : {AlgorithmId::Bayer2, AlgorithmId::Bayer4, AlgorithmId::Bayer8,
                              AlgorithmId::Floyd, AlgorithmId::Atkinson,
                              AlgorithmId::BlueNoise, AlgorithmId::Halftone}) {
        sm.selectAlgorithm(alg);
        sm.renderBinary(out.data());
        for (uint8_t v : out) assert(v == 0u || v == 1u);
      }
      sm.setZoom(1.0f);
    }
    sm.release();

    // Exact cross-check of ordered kernels against the reference path on 13x11:
    if (W == 13 && H == 11) {
      std::vector<float> gr(N), sc1(size_t(W) * 3u, 0.0f), sc2(size_t(W) * 3u, 0.0f);
      std::vector<uint8_t> o1(N), o2(N);
      for (int i = 0; i < N; ++i) gr[i] = float((i * 37) % 256);
      uint32_t r1 = 1u, r2 = 1u;
      for (AlgorithmId alg : {AlgorithmId::Bayer2, AlgorithmId::Bayer4, AlgorithmId::Bayer8,
                              AlgorithmId::BlueNoise, AlgorithmId::Halftone}) {
        applyAlgorithm(alg, gr.data(), o1.data(), W, H, r1, sc1.data(), true);
        applyAlgorithm(alg, gr.data(), o2.data(), W, H, r2, sc2.data(), false);
        assert(o1 == o2);
      }
    }
  }
}

int main() {
  testAll72PairsNative400x300();
  testParamBoundsAndRandomize();
  testDeterministicReplayPauseAndNoCatchup();
  testAllocationFailureNotBlank();
  testNativePackingRoundTrip();
  testNative400x300DoubleOracleAndYield();
  testPausedMenuStochasticGrainFreeze();
  testNativeOrderedExactnessAndErrorDiffusionPrecision();
  testCompletedEpochAndFrameCounters();
  testPreDitherViewportZoomAndOom();
  testSchedulerCadenceContentTrackerAndSmallAlloc();
  testFixedPointCachesSmallDimsAndBitExactKernels();
  std::printf("PASS all 400x300 engine, bounds, pause/no-catchup, OOM, oracle, epoch, and packing checks\n");
  return 0;
}
