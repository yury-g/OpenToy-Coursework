// SPDX-License-Identifier: MIT
#pragma once

#include <cmath>
#include <cstdint>

struct Beat {
  int bpm = 72;
  int intensity = 65;
  int fade = 180;
  bool paused = false;

  enum : int {
    kMinBpm = 40,
    kMaxBpm = 160,
    kBpmStep = 2,
    kMinIntensity = 0,
    kMaxIntensity = 100,
    kIntensityStep = 5,
    kMinFadeMs = 40,
    kMaxFadeMs = 500,
    kFadeStepMs = 20,
    kMinPower = 20,
    kMaxPower = 50,
    kAttackMs = 20,
    kDecayStepMs = 20,
    kMinSilenceMs = 60,
    kMinDubDelayMs = 110,
    kMaxDubDelayMs = 320
  };

  void adjust(int index, int detents) {
    if (detents == 0) return;
    const long long delta = static_cast<long long>(detents);
    switch (index) {
      case 0:
        bpm = clampInt64(static_cast<long long>(bpm) + delta * kBpmStep,
                         kMinBpm, kMaxBpm);
        break;
      case 1:
        intensity = clampInt64(static_cast<long long>(intensity) + delta * kIntensityStep,
                               kMinIntensity, kMaxIntensity);
        break;
      case 2:
        fade = clampInt64(static_cast<long long>(fade) + delta * kFadeStepMs,
                          kMinFadeMs, kMaxFadeMs);
        break;
      default:
        break;
    }
  }

  void tick(uint32_t nowMs) {
    if (!initialized_) {
      initialized_ = true;
      lastMs_ = nowMs;
      phase_ = 0.0;
      return;
    }

    const uint32_t dt = nowMs - lastMs_;
    lastMs_ = nowMs;

    // Guard against backward timestamps while handling uint32_t wraparound.
    if (dt == 0u || dt >= 0x80000000u || paused) {
      return;
    }

    const double period = periodMsDouble();
    phase_ += static_cast<double>(dt) / period;
    if (phase_ >= 1.0) {
      phase_ = std::fmod(phase_, 1.0);
    }
    if (phase_ < 0.0 || phase_ >= 1.0) {
      phase_ = 0.0;
    }
  }

  int power(int motor) const {
    if (motor != 0 && motor != 1) return 0;
    if (!initialized_ || paused) return 0;

    const int inten = safeIntensity();
    if (inten <= 0) return 0;

    const double period = periodMsDouble();
    const double phaseMs = phase_ * period;
    const double onset = (motor == 0) ? 0.0 : dubDelayMsDouble();
    const double decay = (motor == 0) ? effectiveFadeMsDouble() : dubDecayMsDouble();
    const double tau = phaseMs - onset;
    const double total = static_cast<double>(kAttackMs) + decay;

    if (tau < 0.0 || tau >= total) {
      return 0;
    }

    double env = 0.0;
    const double attack = static_cast<double>(kAttackMs);
    if (tau < attack) {
      // Short perceptual attack: immediate tactile onset rising cleanly to peak.
      env = 0.72 + 0.28 * (tau / attack);
    } else {
      // Exponential-like stepped fade matched to ~20 ms motor update cadence.
      const double dTau = tau - attack;
      int numSteps = static_cast<int>(std::ceil(decay / static_cast<double>(kDecayStepMs)));
      if (numSteps < 1) numSteps = 1;
      int stepIdx = static_cast<int>(dTau / static_cast<double>(kDecayStepMs));
      if (stepIdx < 0) stepIdx = 0;
      if (stepIdx >= numSteps) stepIdx = numSteps - 1;

      const double u = (numSteps > 1)
                           ? (static_cast<double>(stepIdx) / static_cast<double>(numSteps))
                           : 0.0;
      const double kDecayRate = 2.8;
      const double eEnd = std::exp(-kDecayRate);
      env = (std::exp(-kDecayRate * u) - eEnd) / (1.0 - eEnd);
      if (env < 0.0) env = 0.0;
      if (env > 1.0) env = 1.0;
    }

    // Map active envelope strictly into Modulino Vibro useful range [20..50].
    // Motor 0 ("lub") reaches full scaled peak; Motor 1 ("dub") is slightly softer.
    const double norm = static_cast<double>(inten) / 100.0;
    const double peak = (motor == 0) ? (20.0 + 30.0 * norm) : (20.0 + 22.0 * norm);
    const int level = static_cast<int>(std::lround(20.0 + (peak - 20.0) * env));
    return clampInt(level, kMinPower, kMaxPower);
  }

  int effectiveFade() const {
    return static_cast<int>(std::lround(effectiveFadeMsDouble()));
  }

  int periodMs() const {
    return static_cast<int>(std::lround(periodMsDouble()));
  }

  int dubDelayMs() const {
    return static_cast<int>(std::lround(dubDelayMsDouble()));
  }

  int silenceMs() const {
    return static_cast<int>(std::lround(silenceGapMsDouble()));
  }

  double phase() const {
    return phase_;
  }

  bool initialized() const {
    return initialized_;
  }

 private:
  bool initialized_ = false;
  uint32_t lastMs_ = 0u;
  double phase_ = 0.0;

  static int clampInt(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
  }

  static int clampInt64(long long v, int lo, int hi) {
    if (v < static_cast<long long>(lo)) return lo;
    if (v > static_cast<long long>(hi)) return hi;
    return static_cast<int>(v);
  }

  int safeBpm() const {
    return clampInt(bpm, kMinBpm, kMaxBpm);
  }

  int safeIntensity() const {
    return clampInt(intensity, kMinIntensity, kMaxIntensity);
  }

  int safeFade() const {
    return clampInt(fade, kMinFadeMs, kMaxFadeMs);
  }

  double periodMsDouble() const {
    return 60000.0 / static_cast<double>(safeBpm());
  }

  double dubDelayMsDouble() const {
    double d = periodMsDouble() * 0.30;
    if (d < static_cast<double>(kMinDubDelayMs)) d = static_cast<double>(kMinDubDelayMs);
    if (d > static_cast<double>(kMaxDubDelayMs)) d = static_cast<double>(kMaxDubDelayMs);
    return d;
  }

  double silenceGapMsDouble() const {
    const double proportional = periodMsDouble() * 0.18;
    const double floorGap = static_cast<double>(kMinSilenceMs);
    return (proportional > floorGap) ? proportional : floorGap;
  }

  double effectiveFadeMsDouble() const {
    const double period = periodMsDouble();
    const double dubDelay = dubDelayMsDouble();
    const double silence = silenceGapMsDouble();
    const double attack = static_cast<double>(kAttackMs);

    // Clamp effective decay so both lub and dub finish leaving guaranteed silence.
    const double maxByDub = period - dubDelay - silence - attack;
    const double maxByLub = period - silence - attack;
    double cap = (maxByDub < maxByLub) ? maxByDub : maxByLub;
    if (cap < static_cast<double>(kDecayStepMs)) {
      cap = static_cast<double>(kDecayStepMs);
    }

    const double requested = static_cast<double>(safeFade());
    return (requested < cap) ? requested : cap;
  }

  double dubDecayMsDouble() const {
    const double eff = effectiveFadeMsDouble();
    double d = eff * 0.85;
    const double minStep = static_cast<double>(kDecayStepMs);
    if (d < minStep) {
      d = (eff < minStep) ? eff : minStep;
    }
    return d;
  }
};
