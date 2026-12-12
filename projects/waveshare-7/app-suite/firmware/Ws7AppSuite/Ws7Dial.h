// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <cstddef>

namespace ws7_suite {
// ABX00107 reports a cumulative little-endian counter. Only a change of
// the fourth byte from released to pressed produces a click. Reseed on loss.
struct DialSample {
  bool valid = false;
  int delta = 0;
  bool click = false;
};
class DialTracker {
 public:
  void drop() { known_ = false; }
  DialSample read(uint32_t ms, uint8_t addr, const uint8_t* p, size_t n) {
    if (!p || n != 4 || (addr != 0x3a && addr != 0x3b) || p[0] != (addr<<1) || p[3] > 1) {
      drop();
      return {};
    }
    const uint16_t value = uint16_t(p[1]) | (uint16_t(p[2]) << 8);
    const bool down = p[3] != 0;
    DialSample out{true,0,false};
    if (known_ && addr_ == addr && uint32_t(ms-lastMs_) <= 300) {
      const unsigned wrap = uint16_t(value - last_);
      const int diff = wrap > 32767 ? int(wrap) - 65536 : int(wrap);
      if (diff >= -32 && diff <= 32) {
        out.delta = diff;
        if (down && !pressed_ && (!clicked_ || uint32_t(ms-clickMs_) >= 60)) {
          out.click = true;
          clicked_ = true;
          clickMs_ = ms;
        }
      }
    }
    last_ = value;
    pressed_ = down;
    lastMs_ = ms;
    addr_ = addr;
    known_ = true;
    return out;
  }
 private:
  uint32_t lastMs_ = 0, clickMs_ = 0;
  uint16_t last_ = 0;
  uint8_t addr_ = 0;
  bool known_ = false, pressed_ = false, clicked_ = false;
};
} // namespace ws7_suite
