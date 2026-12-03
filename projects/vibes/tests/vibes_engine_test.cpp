// SPDX-License-Identifier: MIT
// Host unit tests & CPU render benchmark for portable VibesEngine (ASan/UBSan clean).
#include "../../../projects/vibes/engine/VibesEngine.h"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace vibes_app;
using namespace dither_gallery;

static uint32_t hashBuf(const uint8_t* buf, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i) {
    h ^= buf[i];
    h *= 16777619u;
  }
  return h;
}

static void* failingAlloc(size_t) { return nullptr; }

int main() {
  // 1. OOM safety: failing allocator must cleanly fail init without leaks.
  {
    VibesEngine oom;
    assert(!oom.init(400, 300, 1u, failingAlloc, DitherEffectEngine::defaultFree));
    assert(!oom.valid());
  }

  // 2. Deterministic seeding, parameter clamping, all 12 scenes & 9 algorithms at 400x300.
  VibesEngine e1;
  VibesEngine e2;
  assert(e1.init(400, 300, 0x12345678u));
  assert(e2.init(400, 300, 0x12345678u));
  assert(e1.sceneCount() == 12);
  assert(catalog::kKernelCount == 9);

  std::vector<uint8_t> b1(400 * 300);
  std::vector<uint8_t> b2(400 * 300);

  for (size_t s = 0; s < e1.sceneCount(); ++s) {
    e1.selectScene(s, true);
    e2.selectScene(s, true);

    // Parameter clamping on every param
    for (uint8_t p = 0; p < e1.paramCount(); ++p) {
      const auto& pm = catalog::sceneMeta(s).params[p];
      e1.setParam(p, pm.minVal - 999);
      assert(e1.getParam(p) == pm.minVal);
      e1.setParam(p, pm.maxVal + 999);
      assert(e1.getParam(p) == pm.maxVal);
      e1.setParam(p, pm.defaultVal);
      assert(e1.getParam(p) == pm.defaultVal);
    }

    e1.step(40);
    e2.step(40);
    e1.renderBinary(b1.data());
    e2.renderBinary(b2.data());
    assert(std::memcmp(b1.data(), b2.data(), b1.size()) == 0);

    // Verify outputs are valid binary 0/1 and non-trivial (not all identical for standard scenes).
    size_t ones = 0;
    for (uint8_t v : b1) {
      assert(v == 0 || v == 1);
      ones += v;
    }
    assert(ones > 0 && ones < b1.size());
  }

  // 3. Pause / resume must not jump time or change Stochastic grain on redraw.
  e1.selectScene(1, true);  // Plasma
  e1.selectAlgorithm(AlgorithmId::Stochastic);
  e1.step(40);
  e1.pause();
  e1.renderBinary(b1.data());
  const uint32_t pausedHash1 = hashBuf(b1.data(), b1.size());
  e1.step(10000);  // must be ignored while paused
  e1.renderBinary(b2.data());
  const uint32_t pausedHash2 = hashBuf(b2.data(), b2.size());
  assert(pausedHash1 == pausedHash2);

  // Also test pause/resume no-jump on custom Vibes scene (Moire = index 8)
  e1.selectScene(8, true);
  e1.selectAlgorithm(AlgorithmId::Stochastic);
  e1.step(40);
  e1.pause();
  e1.renderBinary(b1.data());
  const uint32_t mHash1 = hashBuf(b1.data(), b1.size());
  e1.step(10000);
  e1.renderBinary(b2.data());
  assert(mHash1 == hashBuf(b2.data(), b2.size()));
  e1.play();
  e1.step(40);
  e1.renderBinary(b2.data());
  assert(mHash1 != hashBuf(b2.data(), b2.size()));

  // 4. Lenticular modes, playback view scan vs pause freeze, and odd-pitch exact repeat period.
  e1.selectScene(11, true);  // Lenticular
  e1.selectAlgorithm(AlgorithmId::Threshold);
  e1.setParam(2, 0);  // conceptual selector
  e1.setParam(0, 10); // View A base
  e1.renderBinary(b1.data());
  e1.setParam(0, 90); // View B base
  e1.renderBinary(b2.data());
  assert(std::memcmp(b1.data(), b2.data(), b1.size()) != 0);

  // Playback scans view position dynamically around controlled base, and pause freezes it.
  e1.selectScene(11, true);  // default mix=25, customPhase_=0
  e1.setParam(2, 0);
  e1.play();
  e1.renderBinary(b1.data());
  for (int i = 0; i < 6; ++i) e1.step(180);  // ~1.08 rad -> +0.38 sin scans into View B
  e1.renderBinary(b2.data());
  assert(std::memcmp(b1.data(), b2.data(), b1.size()) != 0);
  e1.pause();
  const uint32_t lentPaused = hashBuf(b2.data(), b2.size());
  e1.step(200);
  e1.renderBinary(b2.data());
  assert(hashBuf(b2.data(), b2.size()) == lentPaused);

  // Interlaced prep mode with odd pitch=9 must repeat strictly at period 9 (not floor(9/2)*2=8).
  e1.setParam(2, 1);  // interlaced prep mode
  e1.setParam(1, 9);  // odd pitch 9
  const float* lentGray = e1.grayBuffer();
  assert(lentGray != nullptr);
  const int midY = e1.height() / 2;
  // Center row x=190..199 is blank background? Compare alternating stripes over arrow shaft y = midY:
  // Actually check period transitions across the left View A / View B stripes by verifying gray values
  // repeat at period 9 rather than period 8 where aVal != bVal:
  {
    int transitions = 0;
    for (int x = 1; x < 90; ++x) {
      const float gPrev = lentGray[size_t(midY) * size_t(e1.width()) + size_t(x - 1)];
      const float gCurr = lentGray[size_t(midY) * size_t(e1.width()) + size_t(x)];
      if (std::fabs(gCurr - gPrev) > 5.0f && (x % 9) == 0) ++transitions;
    }
    assert(transitions >= 5);
  }
  e1.renderBinary(b2.data());
  assert(std::memcmp(b1.data(), b2.data(), b1.size()) != 0);

  e1.setParam(2, 2);  // barrier grid mode
  e1.renderBinary(b1.data());
  assert(std::memcmp(b1.data(), b2.data(), b1.size()) != 0);

  // 5. Safe time wrap / huge dt clamp stability.
  for (size_t s = 8; s < 12; ++s) {
    e1.selectScene(s, true);
    for (int i = 0; i < 200; ++i) {
      e1.step(200);
    }
    e1.renderBinary(b1.data());
  }

  // 6. All 9 dither algorithms produce distinct valid outputs on Plasma.
  e1.selectScene(1, true);
  uint32_t algoHashes[9]{};
  for (size_t a = 0; a < 9; ++a) {
    e1.selectAlgorithm(AlgorithmId(a));
    e1.renderBinary(b1.data());
    algoHashes[a] = hashBuf(b1.data(), b1.size());
  }
  assert(algoHashes[0] != algoHashes[3]);
  assert(algoHashes[1] != algoHashes[7]);
  assert(algoHashes[4] != algoHashes[8]);

  // 7. Native resolution scaling & host CPU render benchmark (128x64, 240x135, 400x300).
  const int dims[3][2] = {{128, 64}, {240, 135}, {400, 300}};
  for (const auto& d : dims) {
    VibesEngine bench;
    assert(bench.init(d[0], d[1], 0x42u));
    std::vector<uint8_t> out(size_t(d[0]) * size_t(d[1]));
    bench.selectScene(1, true);  // Plasma
    bench.selectAlgorithm(AlgorithmId::Bayer4);
    const auto t0 = std::chrono::steady_clock::now();
    constexpr int kIters = 20;
    for (int i = 0; i < kIters; ++i) {
      bench.step(40);
      bench.renderBinary(out.data());
    }
    const auto t1 = std::chrono::steady_clock::now();
    const double avgMs =
        std::chrono::duration<double, std::milli>(t1 - t0).count() / double(kIters);
    std::printf("BENCH_CPU_HOST res=%dx%d plasma_bayer4_avg_ms=%.3f\n", d[0], d[1], avgMs);
  }

  // 8. Regressions: custom scene cache invalidations (WaveInterf sep/freq, Lenticular M0/M1/M2, Lissajous damp),
  // batched sync phase preservation, paused stochastic freeze, shared external gallery, yields, and ClockUsFn.
  {
    struct HookState {
      uint32_t yields = 0;
      uint32_t fakeUs = 1000;
    } hs;
    auto countYield = [](void* ctx) {
      auto* st = static_cast<HookState*>(ctx);
      ++st->yields;
    };
    auto fakeClock = [](void* ctx) -> uint32_t {
      auto* st = static_cast<HookState*>(ctx);
      st->fakeUs += 137u;
      return st->fakeUs;
    };

    dither_gallery::DitherEngine sharedGallery;
    assert(sharedGallery.init(400, 300, 0x7777u));
    VibesEngine ve;
    assert(ve.init(400, 300, 0x561B3501u, DitherEffectEngine::defaultAlloc,
                   DitherEffectEngine::defaultFree, countYield, &hs, &sharedGallery));
    assert(ve.usingExternalGallery());
    ve.setClockCallback(fakeClock, &hs);

    // Cooperative yield fires inside every heavy custom scene loop + Lenticular/WaveInterf cache builds.
    for (size_t sc : {size_t(8), size_t(9), size_t(10), size_t(11)}) {
      const uint32_t yBefore = hs.yields;
      ve.beginFrameTimings();
      ve.selectScene(sc, true, true);
      ve.step(40);
      ve.renderBinary(b1.data());
      assert(hs.yields > yBefore);
      const auto tm = ve.lastTimingsUs();
      assert(tm.grayUs > 0 && tm.ditherUs > 0);
    }

    // WaveInterference cache invalidates cleanly when sep or freq changes.
    ve.selectScene(9, true, true);
    ve.setParam(1, 20);
    ve.renderBinary(b1.data());
    const uint32_t waveH1 = hashBuf(b1.data(), b1.size());
    ve.setParam(1, 140);
    ve.renderBinary(b2.data());
    assert(hashBuf(b2.data(), b2.size()) != waveH1);
    ve.setParam(0, 28);
    ve.renderBinary(b2.data());
    assert(hashBuf(b2.data(), b2.size()) != waveH1);

    // Paused batched sync preserves phase when editing param vs resetting phase when switching scene.
    ve.selectScene(8, true, true);  // Moire
    ve.play();
    for (int i = 0; i < 6; ++i) ve.step(40);
    ve.selectAlgorithm(AlgorithmId::Stochastic);
    ve.pause();
    ve.renderBinary(b1.data());
    const uint32_t mPaused = hashBuf(b1.data(), b1.size());
    ve.renderBinary(b2.data());
    assert(hashBuf(b2.data(), b2.size()) == mPaused);  // Redundant redraw freezes Stochastic!

    // Editing a param via applySyncBatch while paused re-evaluates once without resetting phase.
    const int pKeepPhase[3] = {15, 8, 2};
    assert(ve.applySyncBatch(8, pKeepPhase, 3, AlgorithmId::Bayer4, false, false, false));
    ve.renderBinary(b1.data());
    const uint32_t afterParamPaused = hashBuf(b1.data(), b1.size());
    assert(afterParamPaused != mPaused);

    // Same param at reset phase must differ from phase-preserved paused edit (proves phase was preserved!).
    assert(ve.applySyncBatch(8, pKeepPhase, 3, AlgorithmId::Bayer4, false, true, false));
    ve.renderBinary(b2.data());
    assert(hashBuf(b2.data(), b2.size()) != afterParamPaused);

    // Lissajous damp=0 vs damp>0 produces distinct bounded output, and external gallery remains valid.
    ve.selectScene(10, true, true);
    ve.setParam(2, 0);
    ve.renderBinary(b1.data());
    ve.setParam(2, 16);
    ve.renderBinary(b2.data());
    assert(hashBuf(b1.data(), b1.size()) != hashBuf(b2.data(), b2.size()));
    assert(sharedGallery.valid());
    ve.release();
    sharedGallery.release();
  }

  // 9. Lissajous disk/crescent buffer bounds across r=4 (480x480, 29+ taps) and r=5 fallback (600x600),
  // plus full 81-pair (fx=1..9, fy=1..9) damp=0 validation and Lenticular M1 static invariants.
  for (int dim : {480, 600}) {
    VibesEngine hi;
    assert(hi.init(dim, dim, 0x561B3501u));
    std::vector<uint8_t> bin(size_t(dim) * size_t(dim));
    hi.selectScene(VibesEngine::kLissajousIndex, true, true);
    hi.setParam(0, 7);
    hi.setParam(1, 6);
    hi.setParam(2, 0);
    hi.play();
    hi.step(40);
    hi.renderBinary(bin.data());
    assert(hashBuf(bin.data(), bin.size()) != 0u);
    hi.setParam(2, 5);
    hi.step(40);
    hi.renderBinary(bin.data());
    hi.release();
  }
  {
    VibesEngine sweepEng;
    assert(sweepEng.init(400, 300, 0x561B3501u));
    sweepEng.selectScene(VibesEngine::kLissajousIndex, true, true);
    sweepEng.setParam(2, 0);
    for (int fx = 1; fx <= 9; ++fx) {
      for (int fy = 1; fy <= 9; ++fy) {
        sweepEng.setParam(0, fx);
        sweepEng.setParam(1, fy);
        sweepEng.step(40);
        const float* g = sweepEng.grayBuffer();
        for (size_t i = 0; i < 400u * 300u; ++i) {
          assert(g[i] >= 0.0f && g[i] <= 255.0f);
        }
      }
    }
    sweepEng.release();
  }

  // 10. Lenticular Mode 1 Static invariance under dtMs > 0 (Stochastic, Floyd, Bayer4).
  {
    VibesEngine lentEng;
    assert(lentEng.init(400, 300, 0x561B3501u));
    std::vector<uint8_t> bin0(400u * 300u, 0), bin1(400u * 300u, 0);
    for (AlgorithmId alg : {AlgorithmId::Bayer4, AlgorithmId::Floyd, AlgorithmId::Stochastic}) {
      lentEng.selectScene(VibesEngine::kLenticularIndex, true, true);
      lentEng.setParam(2, 1);
      lentEng.selectAlgorithm(alg);
      lentEng.play();
      lentEng.renderBinary(bin0.data());
      const std::vector<float> gray0(lentEng.grayBuffer(), lentEng.grayBuffer() + 400u * 300u);
      for (int s = 0; s < 5; ++s) {
        lentEng.step(40);
        lentEng.renderBinary(bin1.data());
        for (size_t i = 0; i < gray0.size(); ++i) {
          assert(lentEng.grayBuffer()[i] == gray0[i]);
        }
        assert(bin0 == bin1);
      }
      // Zero-dt step(0) while playing in Mode 1/Stochastic must NOT advance RNG or alter pixels.
      lentEng.renderBinary(bin0.data());
      lentEng.step(0);
      lentEng.renderBinary(bin1.data());
      assert(bin0 == bin1);
      // Deliberate pitch edit still updates output cleanly in Mode 1.
      lentEng.setParam(1, 16);
      lentEng.renderBinary(bin1.data());
      assert(bin0 != bin1);
    }
    lentEng.release();
  }

  std::printf("PASS all VibesEngine bounds, parity, pause/no-jump, lenticular, 480x480 Lissajous, cache/batch/yield, and CPU benchmark checks\n");
  return 0;
}
