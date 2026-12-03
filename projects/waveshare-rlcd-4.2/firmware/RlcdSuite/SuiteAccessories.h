// SPDX-License-Identifier: MIT
#pragma once

#include "SuiteBoschBmp3.h"
#include "SuiteDa7280Haptic.h"
#include "SuiteLsm6dsImu.h"

#if __has_include("vibes/VibesEngine.h")
#include "vibes/VibesEngine.h"
#else
#include "../../../vibes/engine/VibesEngine.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rlcd_suite {

enum class TiltOrientation : uint8_t {
  Deg0 = 0,
  Deg90 = 1,
  Deg180 = 2,
  Deg270 = 3,
};

inline const char* tiltOrientationLabel(TiltOrientation o) {
  switch (o) {
    case TiltOrientation::Deg90: return "90";
    case TiltOrientation::Deg180: return "180";
    case TiltOrientation::Deg270: return "270";
    case TiltOrientation::Deg0:
    default: return "0";
  }
}

enum class AxisOwner : uint8_t {
  None = 0,
  Pad = 1,
  Stick = 2,
  Tilt = 3,
  Hold = 4,
};

inline const char* axisOwnerLabel(AxisOwner o) {
  switch (o) {
    case AxisOwner::Pad: return "pad";
    case AxisOwner::Stick: return "stick";
    case AxisOwner::Tilt: return "tilt";
    case AxisOwner::Hold: return "hold";
    case AxisOwner::None:
    default: return "none";
  }
}

// Gravity/accelerometer-based tilt controller (default OFF, zero gyro integration).
// Captures a multi-sample calm rest reference on enable/recenter/reconnect, rejects
// stillness noise and haptic vibration windows, and clears on stale (>= 250 ms) or disconnect.
class SuiteTiltControl {
 public:
  static constexpr uint8_t kStableSamplesRequired = 5;
  static constexpr float kMinNormG = 0.70f;
  static constexpr float kMaxNormG = 1.30f;
  static constexpr float kMaxRestSpinDps = 25.0f;
  static constexpr float kMaxRestDeltaG = 0.04f;
  static constexpr float kFilterAlpha = 0.25f;
  static constexpr float kEnterDeadbandG = 0.065f;
  static constexpr float kExitDeadbandG = 0.045f;
  static constexpr float kFullScaleG = 0.42f;
  static constexpr uint32_t kStepMinIntervalMs = 170;
  static constexpr uint32_t kStepMaxIntervalMs = 420;

  void reset() {
    enabled_ = false;
    orientation_ = TiltOrientation::Deg0;
    clearReference();
    recenterRequested_ = false;
    lastSampleMs_ = 0;
    hasProcessedSample_ = false;
  }

  bool enabled() const { return enabled_; }
  TiltOrientation orientation() const { return orientation_; }
  bool hasReference() const { return hasRef_; }
  bool isVibMasked() const { return vibMasked_; }
  float rawTiltX() const { return outX_; }
  float rawTiltY() const { return outY_; }

  void setEnabled(bool on) {
    if (enabled_ == on) return;
    enabled_ = on;
    clearReference();
    recenterRequested_ = false;
  }

  void setOrientation(TiltOrientation rot) {
    const TiltOrientation next = TiltOrientation(uint8_t(rot) & 3u);
    if (orientation_ != next) {
      orientation_ = next;
      clearReference();
    }
  }

  void cycleOrientation() {
    setOrientation(TiltOrientation((uint8_t(orientation_) + 1u) & 3u));
  }

  void requestRecenter() {
    recenterRequested_ = true;
    clearReference();
  }

  static void rotatePlanar(float x, float y, TiltOrientation rot, float& outX, float& outY) {
    switch (rot) {
      case TiltOrientation::Deg90:
        outX = -y;
        outY = x;
        break;
      case TiltOrientation::Deg180:
        outX = -x;
        outY = -y;
        break;
      case TiltOrientation::Deg270:
        outX = y;
        outY = -x;
        break;
      case TiltOrientation::Deg0:
      default:
        outX = x;
        outY = y;
        break;
    }
  }

  void update(uint32_t nowMs, const SuiteLsm6dsImu& imu, bool vibrationMaskActive) {
    vibMasked_ = vibrationMaskActive;
    if (!enabled_) {
      clearReference();
      return;
    }

    if (!imu.isFresh(nowMs)) {
      clearReference();
      hasProcessedSample_ = false;
      return;
    }

    // Ignore vibrating accel samples during haptic pulse + settle without resetting
    // sustained tilt output or capturing a corrupted rest baseline.
    if (vibrationMaskActive) {
      return;
    }

    const auto& s = imu.sample();
    if (hasProcessedSample_ && s.sampleMs == lastSampleMs_) {
      return;
    }
    hasProcessedSample_ = true;
    lastSampleMs_ = s.sampleMs;

    float rx = 0.0f;
    float ry = 0.0f;
    rotatePlanar(s.axG, s.ayG, orientation_, rx, ry);
    const float rz = s.azG;

    const float norm = std::sqrt(rx * rx + ry * ry + rz * rz);
    if (!std::isfinite(norm) || norm < kMinNormG || norm > kMaxNormG) {
      clearReference();
      return;
    }

    const float ux = rx / norm;
    const float uy = ry / norm;
    const float uz = rz / norm;

    if (!hasRef_) {
      const float spin = std::sqrt(s.gxDps * s.gxDps + s.gyDps * s.gyDps + s.gzDps * s.gzDps);
      const bool calm = (spin <= kMaxRestSpinDps) &&
                        (!hasPrevCalm_ ||
                         (std::fabs(ux - prevUx_) <= kMaxRestDeltaG &&
                          std::fabs(uy - prevUy_) <= kMaxRestDeltaG &&
                          std::fabs(uz - prevUz_) <= kMaxRestDeltaG));
      prevUx_ = ux;
      prevUy_ = uy;
      prevUz_ = uz;
      hasPrevCalm_ = true;
      if (calm) {
        sumUx_ += ux;
        sumUy_ += uy;
        sumUz_ += uz;
        ++calmCount_;
        if (calmCount_ >= kStableSamplesRequired) {
          const float rLen = std::sqrt(sumUx_ * sumUx_ + sumUy_ * sumUy_ + sumUz_ * sumUz_);
          if (rLen > 0.5f) {
            refX_ = sumUx_ / rLen;
            refY_ = sumUy_ / rLen;
            refZ_ = sumUz_ / rLen;
            buildTangentBasis();
            hasRef_ = true;
            recenterRequested_ = false;
          } else {
            resetCalmAccum();
          }
        }
      } else {
        resetCalmAccum();
      }
      filtX_ = filtY_ = outX_ = outY_ = 0.0f;
      activeX_ = activeY_ = false;
      return;
    }

    const float dx = ux - refX_;
    const float dy = uy - refY_;
    const float dz = uz - refZ_;
    const float projR = dx * trX_ + dy * trY_ + dz * trZ_;
    const float projU = dx * tuX_ + dy * tuY_ + dz * tuZ_;

    const float alphaX = (std::fabs(projR) < std::fabs(filtX_)) ? 0.55f : kFilterAlpha;
    const float alphaY = (std::fabs(projU) < std::fabs(filtY_)) ? 0.55f : kFilterAlpha;
    filtX_ += alphaX * (projR - filtX_);
    filtY_ += alphaY * (projU - filtY_);

    outX_ = evalHysteresisAxis(filtX_, activeX_);
    outY_ = evalHysteresisAxis(filtY_, activeY_);
  }

  // Emits rate-proportional discrete pulses for step-based controls (Dither Speed/Zoom, Vibes
  // continuous param) so mild tilt steps slower, steep tilt steps faster, and neutral holds.
  float sampleDiscreteStepX(uint32_t nowMs) {
    return sampleDiscreteStepAxis(nowMs, outX_, nextStepXMs_, hasStepX_);
  }
  float sampleDiscreteStepY(uint32_t nowMs) {
    return sampleDiscreteStepAxis(nowMs, outY_, nextStepYMs_, hasStepY_);
  }

 private:
  bool enabled_ = false;
  TiltOrientation orientation_ = TiltOrientation::Deg0;
  bool recenterRequested_ = false;
  bool vibMasked_ = false;

  bool hasRef_ = false;
  float refX_ = 0.0f, refY_ = 0.0f, refZ_ = 1.0f;
  float trX_ = -1.0f, trY_ = 0.0f, trZ_ = 0.0f;
  float tuX_ = 0.0f, tuY_ = -1.0f, tuZ_ = 0.0f;

  bool hasPrevCalm_ = false;
  float prevUx_ = 0.0f, prevUy_ = 0.0f, prevUz_ = 1.0f;
  float sumUx_ = 0.0f, sumUy_ = 0.0f, sumUz_ = 0.0f;
  uint8_t calmCount_ = 0;

  bool hasProcessedSample_ = false;
  uint32_t lastSampleMs_ = 0;

  float filtX_ = 0.0f, filtY_ = 0.0f;
  float outX_ = 0.0f, outY_ = 0.0f;
  bool activeX_ = false, activeY_ = false;

  bool hasStepX_ = false, hasStepY_ = false;
  uint32_t nextStepXMs_ = 0, nextStepYMs_ = 0;

  void resetCalmAccum() {
    calmCount_ = 0;
    sumUx_ = sumUy_ = sumUz_ = 0.0f;
  }

  void clearReference() {
    hasRef_ = false;
    hasPrevCalm_ = false;
    resetCalmAccum();
    filtX_ = filtY_ = outX_ = outY_ = 0.0f;
    activeX_ = activeY_ = false;
    hasStepX_ = hasStepY_ = false;
  }

  void buildTangentBasis() {
    // Runtime-selectable 0/90/180/270 orientation over ST LSM6DS3TR-C axes;
    // provisional default axis sign before live physical orientation check.
    float rx = -1.0f, ry = 0.0f, rz = 0.0f;
    if (std::fabs(refX_) > 0.90f) {
      rx = 0.0f;
      ry = 0.0f;
      rz = 1.0f;
    }
    const float d = rx * refX_ + ry * refY_ + rz * refZ_;
    rx -= d * refX_;
    ry -= d * refY_;
    rz -= d * refZ_;
    const float rLen = std::sqrt(rx * rx + ry * ry + rz * rz);
    trX_ = rx / rLen;
    trY_ = ry / rLen;
    trZ_ = rz / rLen;

    // Cross(ref, right) gives orthogonal up-tilt axis (flat desk +Z=1 => (0, -1, 0),
    // vertical upright => blends Y/Z cleanly without gimbal lock).
    float ux = refY_ * trZ_ - refZ_ * trY_;
    float uy = refZ_ * trX_ - refX_ * trZ_;
    float uz = refX_ * trY_ - refY_ * trX_;
    const float uLen = std::sqrt(ux * ux + uy * uy + uz * uz);
    tuX_ = ux / uLen;
    tuY_ = uy / uLen;
    tuZ_ = uz / uLen;
  }

  static float evalHysteresisAxis(float val, bool& active) {
    const float absV = std::fabs(val);
    if (!active) {
      if (absV < kEnterDeadbandG) return 0.0f;
      active = true;
    } else if (absV <= kExitDeadbandG) {
      active = false;
      return 0.0f;
    }
    const float mag =
        std::min(1.0f, std::max(0.0f, (absV - kExitDeadbandG) / (kFullScaleG - kExitDeadbandG)));
    return (val >= 0.0f) ? mag : -mag;
  }

  static float sampleDiscreteStepAxis(uint32_t nowMs, float magSigned, uint32_t& nextMs, bool& armed) {
    const float mag = std::fabs(magSigned);
    if (mag <= 0.0f) {
      armed = false;
      return 0.0f;
    }
    if (!armed || int32_t(nowMs - nextMs) >= 0) {
      const uint32_t interval = kStepMaxIntervalMs -
                                uint32_t(mag * float(kStepMaxIntervalMs - kStepMinIntervalMs));
      nextMs = nowMs + interval;
      armed = true;
      return (magSigned >= 0.0f) ? 0.85f : -0.85f;
    }
    return 0.0f;
  }
};

// Per-axis stick-priority arbiter with 250 ms release debounce/handoff window.
struct AxisArbiterState {
  static constexpr uint32_t kHoldWindowMs = 250u;
  static constexpr float kAbsMaxSlewPer250Ms = 2.0f;

  AxisOwner owner = AxisOwner::None;
  bool holdingRelease = false;
  uint32_t holdStartMs = 0;
  uint32_t holdUntilMs = 0;
  uint32_t lastUpdateMs = 0;
  bool hasUpdateMs = false;
  float lastOut = 0.0f;

  void reset() {
    owner = AxisOwner::None;
    holdingRelease = false;
    holdStartMs = 0;
    holdUntilMs = 0;
    lastUpdateMs = 0;
    hasUpdateMs = false;
    lastOut = 0.0f;
  }

  // Discrete / rate-control arbitration (RoadChase, Dither, Vibes): holds neutral 0.0f during
  // the 250 ms release debounce so releasing physical stick never drifts rates/zoom unexpectedly.
  float arbitrate(uint32_t nowMs,
                  float padVal,
                  float stickVal,
                  bool allowPad,
                  bool allowStick,
                  bool allowTilt,
                  float tiltVal,
                  float activeThreshold = 0.05f) {
    lastUpdateMs = nowMs;
    hasUpdateMs = true;
    if (allowPad && std::fabs(padVal) > activeThreshold) {
      owner = AxisOwner::Pad;
      holdingRelease = true;
      holdStartMs = nowMs;
      holdUntilMs = nowMs + kHoldWindowMs;
      lastOut = padVal;
      return padVal;
    }
    if (allowStick && std::fabs(stickVal) > activeThreshold) {
      owner = AxisOwner::Stick;
      holdingRelease = true;
      holdStartMs = nowMs;
      holdUntilMs = nowMs + kHoldWindowMs;
      lastOut = stickVal;
      return stickVal;
    }
    if (holdingRelease && int32_t(nowMs - holdUntilMs) < 0) {
      owner = AxisOwner::Hold;
      lastOut = 0.0f;
      return 0.0f;
    }
    holdingRelease = false;
    if (allowTilt && std::fabs(tiltVal) > 0.0f) {
      owner = AxisOwner::Tilt;
      lastOut = tiltVal;
      return tiltVal;
    }
    owner = AxisOwner::None;
    lastOut = 0.0f;
    return 0.0f;
  }

  // Continuous absolute-position arbitration (Eyes gaze): seeds release from the last active
  // physical stick position and slews smoothly over the 250 ms handoff window into tilt (or
  // back to 0.0f if tilt is disabled/stale/neutral), preventing center-snap or takeover jumps.
  float arbitrateAbsolute(uint32_t nowMs,
                          float padVal,
                          float stickVal,
                          bool allowPad,
                          bool allowStick,
                          bool allowTilt,
                          float tiltVal,
                          float activeThreshold = 0.02f) {
    const uint32_t dtMs =
        hasUpdateMs ? std::max<uint32_t>(1u, std::min<uint32_t>(uint32_t(nowMs - lastUpdateMs), 100u))
                    : 20u;
    lastUpdateMs = nowMs;
    hasUpdateMs = true;

    auto clampUnit = [](float v) -> float {
      if (!std::isfinite(v)) return 0.0f;
      return std::max(-1.0f, std::min(1.0f, v));
    };

    if (allowPad && std::fabs(padVal) > activeThreshold) {
      const float clamped = clampUnit(padVal);
      owner = AxisOwner::Pad;
      holdingRelease = true;
      holdStartMs = nowMs;
      holdUntilMs = nowMs + kHoldWindowMs;
      lastOut = clamped;
      return clamped;
    }
    if (allowStick && std::fabs(stickVal) > activeThreshold) {
      const float clamped = clampUnit(stickVal);
      owner = AxisOwner::Stick;
      holdingRelease = true;
      holdStartMs = nowMs;
      holdUntilMs = nowMs + kHoldWindowMs;
      lastOut = clamped;
      return clamped;
    }

    const bool tiltActive = allowTilt && std::fabs(tiltVal) > 0.0f;
    const float target = tiltActive ? clampUnit(tiltVal) : 0.0f;
    const float slewCap = (float(dtMs) / float(kHoldWindowMs)) * kAbsMaxSlewPer250Ms;

    if (holdingRelease && int32_t(nowMs - holdUntilMs) < 0) {
      owner = AxisOwner::Hold;
      const uint32_t remMs = uint32_t(holdUntilMs - nowMs);
      const float frac = std::min(1.0f, float(dtMs) / float(dtMs + remMs));
      float step = (target - lastOut) * frac;
      if (std::fabs(step) > slewCap) {
        step = (step >= 0.0f) ? slewCap : -slewCap;
      }
      lastOut = clampUnit(lastOut + step);
      return lastOut;
    }

    holdingRelease = false;
    owner = tiltActive ? AxisOwner::Tilt : AxisOwner::None;
    const float diff = target - lastOut;
    if (std::fabs(diff) <= slewCap) {
      lastOut = target;
    } else {
      lastOut = clampUnit(lastOut + ((diff >= 0.0f) ? slewCap : -slewCap));
    }
    return lastOut;
  }
};

struct AccessorySnapshot {
  SuiteLsm6dsImu::Status imu{};
  SuiteLsm6dsImu::Sample imuSample{};
  int32_t imuAgeMs = -1;

  SuiteBoschBmp3::Status baro{};
  SuiteBoschBmp3::Sample baroSample{};
  int32_t baroAgeMs = -1;

  SuiteDa7280Haptic::Status haptic{};

  bool tiltEnabled = false;
  bool tiltRefReady = false;
  bool tiltVibMasked = false;
  TiltOrientation tiltOrientation = TiltOrientation::Deg0;
  float tiltX = 0.0f;
  float tiltY = 0.0f;
  AxisOwner ownerX = AxisOwner::None;
  AxisOwner ownerY = AxisOwner::None;
  const char* tiltMapDesc = "OFF";
};

// Coordinates serialized I2C accessory polling, per-axis tilt arbitration,
// haptic safety gating, and snapshot extraction on Core 0 inputTask.
class AccessoryManager {
 public:
  void reset() {
    imu_.reset();
    baro_.reset();
    haptic_.reset();
    tilt_.reset();
    arbX_.reset();
    arbY_.reset();
    activeMapDesc_ = "MENU (TILT LOCKED)";
  }

  void poll(uint32_t nowMs, road_chase::I2cBus& bus) {
    haptic_.poll(nowMs, bus);
    imu_.poll(nowMs, bus);
    baro_.poll(nowMs, bus);
    tilt_.update(nowMs, imu_, haptic_.vibrationMaskActive(nowMs));
  }

  void stopHaptics(uint32_t nowMs, road_chase::I2cBus* bus) {
    if (bus) {
      haptic_.stop(nowMs, *bus);
    } else {
      haptic_.setMode(haptic_.mode(), nowMs, nullptr);
    }
  }

  bool triggerSparseFeedback(uint32_t nowMs,
                             road_chase::I2cBus* bus,
                             uint8_t drive = SuiteDa7280Haptic::kFeedbackDriveLow,
                             uint32_t durationMs = SuiteDa7280Haptic::kDefaultFeedbackMs) {
    if (!bus) return false;
    return haptic_.triggerPulse(nowMs, *bus, drive, durationMs);
  }

  void clearArbiters() {
    arbX_.reset();
    arbY_.reset();
  }

  void setActiveMapDesc(const char* desc) { activeMapDesc_ = desc ? desc : "NONE"; }

  static bool vibesParamContinuous(size_t sceneIndex, uint8_t selectedParam) {
    if (sceneIndex == vibes_app::VibesEngine::kLenticularIndex && selectedParam == 2u) {
      return false;  // Lenticular MODE (0..2) is discrete.
    }
    return true;
  }

  SuiteLsm6dsImu& imu() { return imu_; }
  const SuiteLsm6dsImu& imu() const { return imu_; }
  SuiteBoschBmp3& baro() { return baro_; }
  const SuiteBoschBmp3& baro() const { return baro_; }
  SuiteDa7280Haptic& haptic() { return haptic_; }
  const SuiteDa7280Haptic& haptic() const { return haptic_; }
  SuiteTiltControl& tilt() { return tilt_; }
  const SuiteTiltControl& tilt() const { return tilt_; }
  AxisArbiterState& arbiterX() { return arbX_; }
  AxisArbiterState& arbiterY() { return arbY_; }

  AccessorySnapshot snapshot(uint32_t nowMs) const {
    AccessorySnapshot s{};
    s.imu = imu_.status(nowMs);
    s.imuSample = imu_.sample();
    s.imuAgeMs = imu_.sampleAgeMs(nowMs);
    s.baro = baro_.status(nowMs);
    s.baroSample = baro_.sample();
    s.baroAgeMs = baro_.sampleAgeMs(nowMs);
    s.haptic = haptic_.status();
    s.tiltEnabled = tilt_.enabled();
    s.tiltRefReady = tilt_.hasReference();
    s.tiltVibMasked = tilt_.isVibMasked();
    s.tiltOrientation = tilt_.orientation();
    s.tiltX = tilt_.rawTiltX();
    s.tiltY = tilt_.rawTiltY();
    s.ownerX = arbX_.owner;
    s.ownerY = arbY_.owner;
    s.tiltMapDesc = activeMapDesc_;
    return s;
  }

 private:
  SuiteLsm6dsImu imu_{};
  SuiteBoschBmp3 baro_{};
  SuiteDa7280Haptic haptic_{};
  SuiteTiltControl tilt_{};
  AxisArbiterState arbX_{};
  AxisArbiterState arbY_{};
  const char* activeMapDesc_ = "MENU (TILT LOCKED)";
};

}  // namespace rlcd_suite
