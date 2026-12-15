// SPDX-License-Identifier: MIT
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "../firmware/HeartbeatUp/Beat.h"

namespace {

bool isValidPower(int p) {
  return p == 0 || (p >= Beat::kMinPower && p <= Beat::kMaxPower);
}

void testDefaultsAndInvalidQueries() {
  Beat b;
  assert(b.bpm == 72);
  assert(b.intensity == 65);
  assert(b.fade == 180);
  assert(!b.paused);
  assert(!b.initialized());

  // Safe off before first tick.
  assert(b.power(0) == 0);
  assert(b.power(1) == 0);

  b.tick(1000u);
  assert(b.initialized());
  assert(b.power(-1) == 0);
  assert(b.power(2) == 0);
  assert(b.power(99) == 0);
}

void testKnobAdjustmentsAndClamping() {
  Beat b;

  // Knob 0: BPM [40..160]
  b.adjust(0, 1);
  assert(b.bpm == 74);
  b.adjust(0, -1);
  assert(b.bpm == 72);
  b.adjust(0, 100000);
  assert(b.bpm == 160);
  b.adjust(0, -100000);
  assert(b.bpm == 40);

  // Knob 1: intensity [0..100]
  b.adjust(1, 2);
  assert(b.intensity == 75);
  b.adjust(1, 100000);
  assert(b.intensity == 100);
  b.adjust(1, -100000);
  assert(b.intensity == 0);

  // Knob 2: fade [40..500]
  b.adjust(2, 1);
  assert(b.fade == 200);
  b.adjust(2, 100000);
  assert(b.fade == 500);
  b.adjust(2, -100000);
  assert(b.fade == 40);

  // Unknown knobs and zero detents are no-ops.
  const int prevBpm = b.bpm;
  const int prevInt = b.intensity;
  const int prevFade = b.fade;
  b.adjust(0, 0);
  b.adjust(-1, 5);
  b.adjust(3, 5);
  assert(b.bpm == prevBpm);
  assert(b.intensity == prevInt);
  assert(b.fade == prevFade);
}

void testLubDubOrderSoftnessAndAttackDecay() {
  Beat b;
  b.bpm = 72;
  b.intensity = 65;
  b.fade = 180;

  int firstLubMs = -1;
  int firstDubMs = -1;
  int maxLub = 0;
  int maxDub = 0;

  std::vector<int> lubSamples;
  for (uint32_t t = 0; t <= 840; t += 20) {
    b.tick(t);
    const int p0 = b.power(0);
    const int p1 = b.power(1);
    assert(isValidPower(p0));
    assert(isValidPower(p1));
    if (p0 > 0 && firstLubMs < 0) firstLubMs = static_cast<int>(t);
    if (p1 > 0 && firstDubMs < 0) firstDubMs = static_cast<int>(t);
    if (p0 > maxLub) maxLub = p0;
    if (p1 > maxDub) maxDub = p1;
    if (t <= 220) lubSamples.push_back(p0);
  }

  // Lub starts first on motor A, dub starts later and is softer on motor B.
  assert(firstLubMs == 0);
  assert(firstDubMs >= 240 && firstDubMs <= 280);
  assert(maxLub >= 35 && maxLub <= 45);
  assert(maxDub >= 25 && maxDub < maxLub);

  // Short perceptual attack: t=0 engages above 20, t=20 hits peak > t=0.
  assert(lubSamples.size() >= 11);
  assert(lubSamples[0] >= 20 && lubSamples[0] < lubSamples[1]);
  assert(lubSamples[1] == maxLub);

  // Monotonically non-increasing exponential-like decay after peak, then off.
  for (size_t i = 2; i < lubSamples.size(); ++i) {
    assert(lubSamples[i] <= lubSamples[i - 1]);
  }
  assert(lubSamples.back() == 0);

  // Convex (exponential-like) check: early drop (t=20->60) exceeds late drop (t=120->160).
  const int earlyDrop = lubSamples[1] - lubSamples[3];
  const int lateDrop = lubSamples[6] - lubSamples[8];
  assert(earlyDrop > lateDrop);
  assert(earlyDrop >= 6);

  // Stepped check: within one 20 ms decay step (e.g., t=42..58), power holds steady.
  Beat bStep;
  bStep.tick(0u);
  bStep.tick(42u);
  const int stepStart = bStep.power(0);
  bStep.tick(50u);
  const int stepMid = bStep.power(0);
  bStep.tick(58u);
  const int stepEnd = bStep.power(0);
  assert(stepStart >= 20);
  assert(stepStart == stepMid && stepMid == stepEnd);
}

void testFadeKnobControlsDurationAndClampsForSilence() {
  auto measureLubActiveMs = [](int bpm, int fade) {
    Beat b;
    b.bpm = bpm;
    b.intensity = 80;
    b.fade = fade;
    int active = 0;
    const int period = b.periodMs();
    for (int t = 0; t < period; t += 1) {
      b.tick(static_cast<uint32_t>(t));
      if (b.power(0) > 0) ++active;
    }
    return active;
  };

  // At 72 BPM, longer fade produces longer lub duration.
  const int shortMs = measureLubActiveMs(72, 60);
  const int midMs = measureLubActiveMs(72, 180);
  const int longMs = measureLubActiveMs(72, 340);
  assert(shortMs < midMs && midMs < longMs);

  // At every BPM with maximum fade (500 ms), effective decay clamps to guarantee silence.
  const int bpms[] = {40, 60, 72, 100, 130, 160};
  for (int bpm : bpms) {
    Beat b;
    b.bpm = bpm;
    b.intensity = 100;
    b.fade = 500;
    const int period = b.periodMs();
    if (bpm >= 100) {
      assert(b.effectiveFade() < b.fade);
    }

    int lastActiveMs = -1;
    int maxLub = 0;
    int maxDub = 0;
    for (int t = 0; t < period; t += 1) {
      b.tick(static_cast<uint32_t>(t));
      const int p0 = b.power(0);
      const int p1 = b.power(1);
      assert(isValidPower(p0));
      assert(isValidPower(p1));
      if (p0 > maxLub) maxLub = p0;
      if (p1 > maxDub) maxDub = p1;
      if (p0 > 0 || p1 > 0) lastActiveMs = t;
    }

    assert(maxLub == Beat::kMaxPower);
    assert(maxDub >= Beat::kMinPower && maxDub < maxLub);
    const int trailingSilenceMs = period - 1 - lastActiveMs;
    assert(trailingSilenceMs >= Beat::kMinSilenceMs);
  }
}

void testParameterSweepValidRangeAndSilence() {
  const int bpms[] = {40, 72, 120, 160};
  const int intensities[] = {0, 1, 25, 65, 100};
  const int fades[] = {40, 180, 500};

  for (int bpm : bpms) {
    for (int inten : intensities) {
      for (int fade : fades) {
        Beat b;
        b.bpm = bpm;
        b.intensity = inten;
        b.fade = fade;
        int seen0 = 0;
        int seen1 = 0;
        const uint32_t span = static_cast<uint32_t>(b.periodMs() * 2 + 40);
        for (uint32_t t = 0; t <= span; t += 20) {
          b.tick(t);
          const int p0 = b.power(0);
          const int p1 = b.power(1);
          assert(isValidPower(p0));
          assert(isValidPower(p1));
          if (inten == 0) {
            assert(p0 == 0 && p1 == 0);
          } else {
            if (p0 > 0) ++seen0;
            if (p1 > 0) ++seen1;
          }
        }
        if (inten > 0) {
          assert(seen0 >= 2);
          assert(seen1 >= 2);
        }
      }
    }
  }
}

void testTimestampWraparound() {
  Beat ref;
  Beat wrap;

  const uint32_t startWrap = 0xFFFFFF40u;
  for (uint32_t step = 0; step < 120; ++step) {
    const uint32_t elapsed = step * 20u;
    ref.tick(elapsed);
    wrap.tick(startWrap + elapsed);  // Intentional uint32_t wrap across 0xFFFFFFFF -> 0
    assert(ref.power(0) == wrap.power(0));
    assert(ref.power(1) == wrap.power(1));
    assert(std::fabs(ref.phase() - wrap.phase()) < 1e-12);
  }

  // Backward timestamp jump must not corrupt phase or throw off outputs.
  const double phaseBefore = wrap.phase();
  wrap.tick((startWrap + 119u * 20u) - 50u);
  assert(std::fabs(wrap.phase() - phaseBefore) < 1e-12);
}

void testPhaseContinuityAcrossSettingChanges() {
  Beat b;
  b.tick(0u);
  for (uint32_t t = 20u; t <= 300u; t += 20u) {
    b.tick(t);
  }
  const double phaseAt300 = b.phase();
  assert(phaseAt300 > 0.30 && phaseAt300 < 0.42);

  // Change BPM, intensity, and fade mid-cycle: phase must not reset or jump backwards.
  b.adjust(0, 20);  // 72 -> 112 BPM
  b.adjust(1, 5);   // 65 -> 90%
  b.adjust(2, 4);   // 180 -> 260 ms
  assert(std::fabs(b.phase() - phaseAt300) < 1e-12);

  b.tick(320u);
  const double expectedDelta = 20.0 / (60000.0 / 112.0);
  assert(std::fabs((b.phase() - phaseAt300) - expectedDelta) < 1e-9);
}

void testPauseAndResumeBehavior() {
  Beat b;
  b.tick(0u);
  b.tick(20u);
  assert(b.power(0) > 0);
  const double phaseBeforePause = b.phase();

  // Pausing immediately forces both outputs to zero even before next tick.
  b.paused = true;
  assert(b.power(0) == 0);
  assert(b.power(1) == 0);

  // Ticking across 5 seconds while paused keeps outputs zero and freezes phase.
  for (uint32_t t = 40u; t <= 5000u; t += 20u) {
    b.tick(t);
    assert(b.power(0) == 0);
    assert(b.power(1) == 0);
    assert(std::fabs(b.phase() - phaseBeforePause) < 1e-12);
  }

  // Unpausing resumes cleanly from the frozen phase without a 5-second jump.
  b.paused = false;
  assert(b.power(0) >= Beat::kMinPower);
  b.tick(5020u);
  const double expectedDelta = 20.0 / (60000.0 / 72.0);
  assert(std::fabs((b.phase() - phaseBeforePause) - expectedDelta) < 1e-9);
}

void testDirectFieldMutationSafety() {
  Beat b;
  b.bpm = 0;
  b.intensity = 999;
  b.fade = 5000;
  b.tick(0u);
  b.tick(20u);
  assert(isValidPower(b.power(0)));
  assert(b.power(0) == Beat::kMaxPower);

  b.bpm = 500;
  b.intensity = -50;
  b.fade = -10;
  b.tick(40u);
  assert(b.power(0) == 0 && b.power(1) == 0);
}

}  // namespace

int main() {
  testDefaultsAndInvalidQueries();
  testKnobAdjustmentsAndClamping();
  testLubDubOrderSoftnessAndAttackDecay();
  testFadeKnobControlsDurationAndClampsForSilence();
  testParameterSweepValidRangeAndSilence();
  testTimestampWraparound();
  testPhaseContinuityAcrossSettingChanges();
  testPauseAndResumeBehavior();
  testDirectFieldMutationSafety();
  std::printf("beat_test: all 9 test suites passed\n");
  return 0;
}
