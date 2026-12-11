// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace ws7_suite {

inline constexpr uint16_t GT911_REG_STATUS = 0x814EU;
inline constexpr uint16_t GT911_REG_POINT1 = 0x814FU; // [0]=track_id, [1..2]=X, [3..4]=Y, [5..6]=size, [7]=res
inline constexpr size_t GT911_POINT_STRIDE = 8U;
inline constexpr uint8_t GT911_MAX_POINTS = 5U;
inline constexpr uint32_t kTouchStaleMs = 120U;

struct TouchPoint {
  uint8_t trackId = 0U;
  int x = 0;
  int y = 0;
  uint16_t size = 0U;
};

enum class MultiTouchStatus : uint8_t {
  NotReady = 0,
  NoContact,
  Contact,
  InvalidCount,
  ReadError,
  AckError,
};

struct MultiTouchFrame {
  MultiTouchStatus status = MultiTouchStatus::NotReady;
  TouchPoint points[GT911_MAX_POINTS]{};
  uint8_t count = 0U;
  uint8_t rejectedOutOfRange = 0U;
};

inline MultiTouchFrame parseGt911MultiFrame(uint8_t statusByte,
                                           const uint8_t* rawPointsBytes,
                                           size_t rawLen,
                                           int maxW = 800,
                                           int maxH = 480) {
  MultiTouchFrame out{};
  if ((statusByte & 0x80U) == 0U) {
    out.status = MultiTouchStatus::NotReady;
    return out;
  }
  const uint8_t pts = statusByte & 0x0FU;
  if (pts > GT911_MAX_POINTS) {
    out.status = MultiTouchStatus::InvalidCount;
    return out;
  }
  if (pts == 0U) {
    out.status = MultiTouchStatus::NoContact;
    return out;
  }
  if (!rawPointsBytes || rawLen < size_t(pts) * GT911_POINT_STRIDE) {
    out.status = MultiTouchStatus::ReadError;
    return out;
  }
  for (uint8_t i = 0; i < pts; ++i) {
    const uint8_t* p = rawPointsBytes + size_t(i) * GT911_POINT_STRIDE;
    const uint8_t trackId = p[0];
    const uint16_t rx = static_cast<uint16_t>(p[1]) | (static_cast<uint16_t>(p[2]) << 8U);
    const uint16_t ry = static_cast<uint16_t>(p[3]) | (static_cast<uint16_t>(p[4]) << 8U);
    const uint16_t rsz = static_cast<uint16_t>(p[5]) | (static_cast<uint16_t>(p[6]) << 8U);
    if (rx >= static_cast<uint16_t>(maxW) || ry >= static_cast<uint16_t>(maxH)) {
      out.rejectedOutOfRange++;
      continue;
    }
    if (out.count < GT911_MAX_POINTS) {
      out.points[out.count++] = TouchPoint{trackId, int(rx), int(ry), rsz};
    }
  }
  out.status = (out.count > 0U) ? MultiTouchStatus::Contact : MultiTouchStatus::NoContact;
  return out;
}

template <typename ReadFn, typename WriteFn>
inline MultiTouchFrame pollGt911Multi(ReadFn&& readReg,
                                      WriteFn&& writeRegByte,
                                      int maxW = 800,
                                      int maxH = 480) {
  MultiTouchFrame frame{};
  uint8_t status = 0U;
  if (!readReg(GT911_REG_STATUS, &status, 1U)) {
    frame.status = MultiTouchStatus::ReadError;
    return frame;
  }
  if ((status & 0x80U) == 0U) {
    frame.status = MultiTouchStatus::NotReady;
    return frame;
  }
  const uint8_t count = status & 0x0FU;
  uint8_t buf[GT911_MAX_POINTS * GT911_POINT_STRIDE]{};
  if (count > 0U && count <= GT911_MAX_POINTS) {
    if (!readReg(GT911_REG_POINT1, buf, size_t(count) * GT911_POINT_STRIDE)) {
      frame.status = MultiTouchStatus::ReadError;
      return frame;
    }
  }
  if (!writeRegByte(GT911_REG_STATUS, 0x00U)) {
    frame.status = MultiTouchStatus::AckError;
    return frame;
  }
  return parseGt911MultiFrame(status, buf, size_t(count) * GT911_POINT_STRIDE, maxW, maxH);
}

// Tracks live touch state with stale-contact expiry so lost I2C or dropped lift events never latch steer/fire.
struct TouchTrackerState {
  uint8_t count = 0U;
  TouchPoint points[GT911_MAX_POINTS]{};
  uint32_t lastContactMs = 0U;
  bool anyDown = false;
  uint32_t staleClearedCount = 0U;

  void applyFrame(const MultiTouchFrame& f, uint32_t nowMs) {
    if (f.status == MultiTouchStatus::Contact && f.count > 0U) {
      count = f.count;
      for (uint8_t i = 0; i < count; ++i) {
        points[i] = f.points[i];
      }
      lastContactMs = nowMs;
      anyDown = true;
    } else if (f.status == MultiTouchStatus::NoContact ||
               f.status == MultiTouchStatus::ReadError ||
               f.status == MultiTouchStatus::AckError) {
      clear();
    }
  }

  void expireIfStale(uint32_t nowMs) {
    if (anyDown && static_cast<uint32_t>(nowMs - lastContactMs) >= kTouchStaleMs) {
      clear();
      staleClearedCount++;
    }
  }

  void clear() {
    count = 0U;
    anyDown = false;
  }
};

}  // namespace ws7_suite
