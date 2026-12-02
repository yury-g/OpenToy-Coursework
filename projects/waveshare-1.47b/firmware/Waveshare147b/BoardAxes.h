// SPDX-License-Identifier: MIT
#pragma once
#include "deps/fluid/Gravity.h"
#include <cstdint>

namespace ws147b {

enum class ImuAxisRotation : uint8_t {
  Deg0 = 0,
  Deg90 = 1,
  Deg180 = 2,
  Deg270 = 3,
};

enum class DisplayOrientation : uint8_t {
  Rot1 = 1,  // Landscape default (USB / long axis horizontal).
  Rot3 = 3,  // 180-degree flipped landscape.
};

inline const char* imuAxisRotationName(ImuAxisRotation r) {
  switch (r) {
    case ImuAxisRotation::Deg0: return "0 DEG";
    case ImuAxisRotation::Deg90: return "90 DEG";
    case ImuAxisRotation::Deg180: return "180 DEG";
    case ImuAxisRotation::Deg270: return "270 DEG";
  }
  return "0 DEG";
}

inline int imuAxisRotationDegrees(ImuAxisRotation r) {
  return int(uint8_t(r) & 3u) * 90;
}

inline ImuAxisRotation nextImuAxisRotation(ImuAxisRotation r) {
  return ImuAxisRotation((uint8_t(r) + 1u) & 3u);
}

inline DisplayOrientation flippedOrientation(DisplayOrientation o) {
  return (o == DisplayOrientation::Rot1) ? DisplayOrientation::Rot3 : DisplayOrientation::Rot1;
}

inline const char* orientationLabel(DisplayOrientation o) {
  return (o == DisplayOrientation::Rot1) ? "ROT1" : "ROT3";
}

namespace board_axes {

// Waveshare ESP32-S3-LCD-1.47B landscape (320x172) axis mapping for onboard QMI8658.
// Base Rot1 screen-down projection is {rawAy, -rawAx}. This is a provisional
// mounting convention; physical tilt-sign qualification remains pending.
// Display -> IMU Axis rotates it by 0/90/180/270 degrees, and Rot3 adds a 180-degree flip.
inline void rotate2D(float x, float y, ImuAxisRotation rot, float& ox, float& oy) {
  switch (rot) {
    case ImuAxisRotation::Deg0:
      ox = x;
      oy = y;
      break;
    case ImuAxisRotation::Deg90:
      ox = -y;
      oy = x;
      break;
    case ImuAxisRotation::Deg180:
      ox = -x;
      oy = -y;
      break;
    case ImuAxisRotation::Deg270:
      ox = y;
      oy = -x;
      break;
  }
}

inline void mapLandscapeMotion(float rawAx,
                               float rawAy,
                               float rawAz,
                               float rawGx,
                               float rawGy,
                               float rawGz,
                               ImuAxisRotation imuRot,
                               DisplayOrientation dispRot,
                               float& outAx,
                               float& outAy,
                               float& outAz,
                               float& outGx,
                               float& outGy,
                               float& outGz) {
  // Map the provisional sensor projection into screen coordinates.
  float bx = rawAy;
  float by = -rawAx;
  float gx = rawGy;
  float gy = -rawGx;

  float rx = 0.0f, ry = 0.0f, rgx = 0.0f, rgy = 0.0f;
  rotate2D(bx, by, imuRot, rx, ry);
  rotate2D(gx, gy, imuRot, rgx, rgy);

  if (dispRot == DisplayOrientation::Rot3) {
    rx = -rx;
    ry = -ry;
    rgx = -rgx;
    rgy = -rgy;
  }

  outAx = rx;
  outAy = ry;
  outAz = rawAz;
  outGx = rgx;
  outGy = rgy;
  outGz = rawGz;
}

inline gravity_water::Point screenDownFromMapped(float mappedAx, float mappedAy) {
  return {mappedAx, mappedAy};
}

}  // namespace board_axes
}  // namespace ws147b
