// SPDX-License-Identifier: MIT
#pragma once
#include "BoardAxes.h"
#include "deps/imu/Qmi8658.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ws147b {

// Reuses the checked touch169::qmi8658 driver (WHO_AM_I 0x05 gate, soft-reset,
// register readback verification, data-ready polling, +/-4g & +/-512dps decode)
// with landscape axis rotation, observed-range diagnostics, and bounded stale handling.
struct Qmi8658Adapter {
  touch169::qmi8658::ImuState state{};
  ImuAxisRotation axisRotation = ImuAxisRotation::Deg0;
  DisplayOrientation displayOrientation = DisplayOrientation::Rot1;

  uint32_t staleTimeouts = 0;
  bool staleCountedForSample = false;
  bool wrongChipSeen = false;
  uint8_t seenAddr = 0;
  uint8_t seenWhoAmI = 0;

  bool hasObservedRanges = false;
  float axMin = 0.0f, axMax = 0.0f;
  float ayMin = 0.0f, ayMax = 0.0f;
  float azMin = 0.0f, azMax = 0.0f;
  float gxMaxAbs = 0.0f, gyMaxAbs = 0.0f, gzMaxAbs = 0.0f;
  float spinMax = 0.0f;

  void setAxisRotation(ImuAxisRotation r) { axisRotation = r; }
  void cycleAxisRotation() { axisRotation = nextImuAxisRotation(axisRotation); }
  void setDisplayOrientation(DisplayOrientation o) { displayOrientation = o; }

  const char* statusName(uint32_t nowMs) const {
    if (state.present) {
      return state.isFresh(nowMs) ? "ok" : "stale";
    }
    return wrongChipSeen ? "wrong_chip" : "offline";
  }

  bool isMotionValid(uint32_t nowMs) const {
    if (!state.isFresh(nowMs)) return false;
    return std::isfinite(state.ax) && std::isfinite(state.ay) && std::isfinite(state.az) &&
           std::isfinite(state.gx) && std::isfinite(state.gy) && std::isfinite(state.gz);
  }

  template <class Bus>
  bool probe(Bus& bus, uint32_t nowMs) {
    wrongChipSeen = false;
    seenAddr = 0;
    seenWhoAmI = 0;
    if (touch169::qmi8658::probeAndConfigure(bus, state, nowMs)) {
      staleCountedForSample = false;
      return true;
    }
    // Read-only WHO_AM_I peek for honest diagnostic reporting (never writes).
    for (uint8_t addr : {touch169::qmi8658::kAddrPrimary, touch169::qmi8658::kAddrSecondary}) {
      uint8_t who = 0;
      if (bus.readReg(addr, touch169::qmi8658::kRegWhoAmI, &who, 1) &&
          who != touch169::qmi8658::kExpectedWhoAmI) {
        wrongChipSeen = true;
        seenAddr = addr;
        seenWhoAmI = who;
        break;
      }
    }
    return false;
  }

  template <class Bus>
  bool poll(Bus& bus, uint32_t nowMs) {
    if (!state.present) {
      if (state.lastProbeMs == 0 ||
          uint32_t(nowMs - state.lastProbeMs) >= touch169::qmi8658::kRetryIntervalMs) {
        probe(bus, nowMs);
      }
      return false;
    }

    const bool gotSample = touch169::qmi8658::pollSample(bus, state, nowMs);
    if (gotSample) {
      staleCountedForSample = false;
      recordObserved();
      return true;
    }

    if (state.hasSample && !state.isFresh(nowMs) && !staleCountedForSample) {
      staleCountedForSample = true;
      ++staleTimeouts;
    }
    return false;
  }

  void mappedMotion(float& ax,
                    float& ay,
                    float& az,
                    float& gx,
                    float& gy,
                    float& gz,
                    float& spin) const {
    board_axes::mapLandscapeMotion(state.ax, state.ay, state.az, state.gx, state.gy, state.gz,
                                   axisRotation, displayOrientation, ax, ay, az, gx, gy, gz);
    spin = std::sqrt(gx * gx + gy * gy + gz * gz);
  }

  void screenDown(float& downX, float& downY) const {
    float ax = 0.0f, ay = 0.0f, az = 0.0f, gx = 0.0f, gy = 0.0f, gz = 0.0f, spin = 0.0f;
    mappedMotion(ax, ay, az, gx, gy, gz, spin);
    const auto p = board_axes::screenDownFromMapped(ax, ay);
    downX = p.x;
    downY = p.y;
  }

 private:
  void recordObserved() {
    const float spin = std::sqrt(state.gx * state.gx + state.gy * state.gy + state.gz * state.gz);
    if (!hasObservedRanges) {
      hasObservedRanges = true;
      axMin = axMax = state.ax;
      ayMin = ayMax = state.ay;
      azMin = azMax = state.az;
      gxMaxAbs = std::fabs(state.gx);
      gyMaxAbs = std::fabs(state.gy);
      gzMaxAbs = std::fabs(state.gz);
      spinMax = spin;
      return;
    }
    axMin = std::min(axMin, state.ax);
    axMax = std::max(axMax, state.ax);
    ayMin = std::min(ayMin, state.ay);
    ayMax = std::max(ayMax, state.ay);
    azMin = std::min(azMin, state.az);
    azMax = std::max(azMax, state.az);
    gxMaxAbs = std::max(gxMaxAbs, std::fabs(state.gx));
    gyMaxAbs = std::max(gyMaxAbs, std::fabs(state.gy));
    gzMaxAbs = std::max(gzMaxAbs, std::fabs(state.gz));
    spinMax = std::max(spinMax, spin);
  }
};

}  // namespace ws147b
