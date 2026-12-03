// SPDX-License-Identifier: MIT
#pragma once

#include "SuiteMetadata.h"
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace rlcd_suite {

enum SerialCmdKind : uint8_t {
  CMD_NONE = 0,
  CMD_STATUS = 1,
  CMD_OVERLAY_TOGGLE = 2,
  CMD_OVERLAY_SET = 3,
  CMD_MENU = 4,
  CMD_APP = 5,
  CMD_DITHER_EFFECT = 6,
  CMD_DITHER_ALGO = 7,
  CMD_DITHER_PARAM = 8,
  CMD_DITHER_PLAY = 9,
  CMD_DITHER_RANDOMIZE = 10,
  CMD_DITHER_AUTOPLAY = 11,
  CMD_DITHER_STATUS = 12,
  CMD_VIBES_SCENE = 13,
  CMD_VIBES_ALGO = 14,
  CMD_VIBES_PARAM = 15,
  CMD_VIBES_PLAY = 16,
  CMD_VIBES_MODE = 17,
  CMD_VIBES_INFO_PAGE = 18,
  CMD_VIBES_RETURN = 19,
  CMD_VIBES_STATUS = 20,
  CMD_DITHER_ZOOM = 21,
  CMD_PERF_STATUS = 22,
  CMD_PERF_RESET = 23,
  CMD_DIAG_MODE = 24,
  CMD_DIAG_RESEND = 25,
  CMD_SENSORS_STATUS = 26,
  CMD_TILT_ENABLE = 27,
  CMD_TILT_ORIENT = 28,
  CMD_TILT_RECENTER = 29,
  CMD_HAPTIC_MODE = 30,
  CMD_HAPTIC_TEST = 31,
  CMD_HAPTIC_STOP = 32,
  CMD_MODAL_SENSORS = 33,
  CMD_ERR_OVERFLOW = 34,
  CMD_ERR_MALFORMED = 35,
};

enum DiagPatternMode : uint8_t {
  DIAG_OFF = 0,
  DIAG_STATIC_BLACK = 1,
  DIAG_STATIC_WHITE = 2,
  DIAG_STATIC_RAMP = 3,
  DIAG_STATIC_CHECKER = 4,
  DIAG_MOTION_BINARY = 5,
  DIAG_MOTION_GRADIENT = 6,
};

inline const char* diagModeName(uint8_t m) {
  switch (m) {
    case DIAG_STATIC_BLACK: return "static:black";
    case DIAG_STATIC_WHITE: return "static:white";
    case DIAG_STATIC_RAMP: return "static:ramp";
    case DIAG_STATIC_CHECKER: return "static:checker";
    case DIAG_MOTION_BINARY: return "motion:binary";
    case DIAG_MOTION_GRADIENT: return "motion:gradient";
    case DIAG_OFF:
    default: return "off";
  }
}

struct SuiteSerialCommand {
  SerialCmdKind kind = CMD_NONE;
  AppSlot appSlot = APP_ROADCHASE;
  bool boolArg = false;
  int intArg0 = 0;
  int intArg1 = 0;
  float floatArg = 0.0f;
  const char* errCode = nullptr;
};

namespace serial_detail {

inline bool parseStrictInt(const char* tok, int& out) {
  if (!tok || tok[0] == '\0') return false;
  char* endPtr = nullptr;
  errno = 0;
  const long val = std::strtol(tok, &endPtr, 10);
  if (errno == ERANGE || endPtr == tok || *endPtr != '\0') return false;
  if (val < -2147483647L || val > 2147483647L) return false;
  out = int(val);
  return true;
}

inline bool parseStrictFloat(const char* tok, float& out) {
  if (!tok || tok[0] == '\0') return false;
  const unsigned char c0 = static_cast<unsigned char>(tok[0]);
  if (!std::isdigit(c0) && c0 != '+' && c0 != '-' && c0 != '.') return false;
  char* endPtr = nullptr;
  errno = 0;
  const float val = std::strtof(tok, &endPtr);
  if (errno == ERANGE || endPtr == tok || *endPtr != '\0' || !std::isfinite(val)) return false;
  out = val;
  return true;
}

inline int matchEffectToken(const char* tok) {
  if (!tok || tok[0] == '\0') return -1;
  int idx = -1;
  if (parseStrictInt(tok, idx)) {
    return (idx >= 0 && idx < int(dither_gallery::EffectId::Count)) ? idx : -1;
  }
  for (int i = 0; i < int(dither_gallery::EffectId::Count); ++i) {
    if (std::strcmp(tok, dither_gallery::effectDescriptors()[i].idStr) == 0) {
      return i;
    }
  }
  return -1;
}

inline int matchAlgoToken(const char* tok) {
  if (!tok || tok[0] == '\0') return -1;
  int idx = -1;
  if (parseStrictInt(tok, idx)) {
    return (idx >= 0 && idx < int(dither_gallery::AlgorithmId::Count)) ? idx : -1;
  }
  for (int i = 0; i < int(dither_gallery::AlgorithmId::Count); ++i) {
    if (std::strcmp(tok, dither_gallery::algorithmDescriptors()[i].idStr) == 0) {
      return i;
    }
  }
  return -1;
}

inline int matchVibesSceneToken(const char* tok) {
  if (!tok || tok[0] == '\0') return -1;
  int idx = -1;
  if (parseStrictInt(tok, idx)) {
    return (idx >= 0 && idx < int(vibes_app::catalog::kSceneCount)) ? idx : -1;
  }
  for (int i = 0; i < int(vibes_app::catalog::kSceneCount); ++i) {
    if (std::strcmp(tok, vibes_app::catalog::sceneMeta(size_t(i)).id) == 0) {
      return i;
    }
  }
  return -1;
}

inline SuiteSerialCommand parseLine(const char* rawLine) {
  SuiteSerialCommand cmd{};
  if (!rawLine || rawLine[0] == '\0') {
    cmd.kind = CMD_NONE;
    return cmd;
  }

  // Tokenize up to 4 whitespace-separated tokens inside fixed stack buffer.
  char copy[64];
  const size_t len = std::strlen(rawLine);
  if (len >= sizeof(copy)) {
    cmd.kind = CMD_ERR_OVERFLOW;
    cmd.errCode = "overflow";
    return cmd;
  }
  std::memcpy(copy, rawLine, len + 1);

  const char* toks[5] = {};
  int nTok = 0;
  char* p = copy;
  while (*p != '\0') {
    while (*p == ' ' || *p == '\t') ++p;
    if (*p == '\0') break;
    if (nTok >= 5) {
      cmd.kind = CMD_ERR_MALFORMED;
      cmd.errCode = "too_many_args";
      return cmd;
    }
    toks[nTok++] = p;
    while (*p != '\0' && *p != ' ' && *p != '\t') ++p;
    if (*p != '\0') {
      *p = '\0';
      ++p;
    }
  }
  if (nTok == 0) {
    cmd.kind = CMD_NONE;
    return cmd;
  }

  const char* t0 = toks[0];
  if ((std::strcmp(t0, "?") == 0 || std::strcmp(t0, "status") == 0) && nTok == 1) {
    cmd.kind = CMD_STATUS;
    return cmd;
  }
  if ((std::strcmp(t0, "H") == 0 || std::strcmp(t0, "overlay") == 0) && nTok == 1) {
    cmd.kind = CMD_OVERLAY_TOGGLE;
    return cmd;
  }
  if (std::strcmp(t0, "overlay") == 0 && nTok == 2) {
    if (std::strcmp(toks[1], "1") == 0 || std::strcmp(toks[1], "show") == 0 ||
        std::strcmp(toks[1], "on") == 0) {
      cmd.kind = CMD_OVERLAY_SET;
      cmd.boolArg = true;
      return cmd;
    }
    if (std::strcmp(toks[1], "0") == 0 || std::strcmp(toks[1], "hide") == 0 ||
        std::strcmp(toks[1], "off") == 0) {
      cmd.kind = CMD_OVERLAY_SET;
      cmd.boolArg = false;
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_overlay_arg";
    return cmd;
  }
  if (std::strcmp(t0, "menu") == 0 && nTok == 1) {
    cmd.kind = CMD_MENU;
    return cmd;
  }
  if (std::strcmp(t0, "app") == 0 && nTok == 2) {
    const char* a = toks[1];
    if (std::strcmp(a, "roadchase") == 0 || std::strcmp(a, "road-chase") == 0) {
      cmd.kind = CMD_APP;
      cmd.appSlot = APP_ROADCHASE;
      return cmd;
    }
    if (std::strcmp(a, "eyes1") == 0 || std::strcmp(a, "animatronic-eyes-1") == 0) {
      cmd.kind = CMD_APP;
      cmd.appSlot = APP_EYES1;
      return cmd;
    }
    if (std::strcmp(a, "dither") == 0 || std::strcmp(a, "dither-gallery") == 0) {
      cmd.kind = CMD_APP;
      cmd.appSlot = APP_DITHER;
      return cmd;
    }
    if (std::strcmp(a, "vibes") == 0 || std::strcmp(a, "vibes-app") == 0) {
      cmd.kind = CMD_APP;
      cmd.appSlot = APP_VIBES;
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_app";
    return cmd;
  }
  if (std::strcmp(t0, "dither") == 0 && nTok >= 2) {
    const char* sub = toks[1];
    if (std::strcmp(sub, "effect") == 0 && nTok == 3) {
      const int idx = matchEffectToken(toks[2]);
      if (idx < 0) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_effect";
        return cmd;
      }
      cmd.kind = CMD_DITHER_EFFECT;
      cmd.intArg0 = idx;
      return cmd;
    }
    if (std::strcmp(sub, "algo") == 0 && nTok == 3) {
      const int idx = matchAlgoToken(toks[2]);
      if (idx < 0) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_algo";
        return cmd;
      }
      cmd.kind = CMD_DITHER_ALGO;
      cmd.intArg0 = idx;
      return cmd;
    }
    if (std::strcmp(sub, "param") == 0 && nTok == 4) {
      int pIdx = 0;
      int pVal = 0;
      if (!parseStrictInt(toks[2], pIdx) || !parseStrictInt(toks[3], pVal)) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_param";
        return cmd;
      }
      cmd.kind = CMD_DITHER_PARAM;
      cmd.intArg0 = pIdx;
      cmd.intArg1 = pVal;
      return cmd;
    }
    if (std::strcmp(sub, "play") == 0 && nTok == 2) {
      cmd.kind = CMD_DITHER_PLAY;
      cmd.boolArg = true;
      return cmd;
    }
    if (std::strcmp(sub, "pause") == 0 && nTok == 2) {
      cmd.kind = CMD_DITHER_PLAY;
      cmd.boolArg = false;
      return cmd;
    }
    if (std::strcmp(sub, "randomize") == 0 && nTok == 2) {
      cmd.kind = CMD_DITHER_RANDOMIZE;
      return cmd;
    }
    if (std::strcmp(sub, "autoplay") == 0 && nTok == 3) {
      if (std::strcmp(toks[2], "1") == 0 || std::strcmp(toks[2], "on") == 0) {
        cmd.kind = CMD_DITHER_AUTOPLAY;
        cmd.boolArg = true;
        return cmd;
      }
      if (std::strcmp(toks[2], "0") == 0 || std::strcmp(toks[2], "off") == 0) {
        cmd.kind = CMD_DITHER_AUTOPLAY;
        cmd.boolArg = false;
        return cmd;
      }
      cmd.kind = CMD_ERR_MALFORMED;
      cmd.errCode = "bad_autoplay";
      return cmd;
    }
    if (std::strcmp(sub, "zoom") == 0 && nTok == 3) {
      float z = 0.0f;
      if (!parseStrictFloat(toks[2], z) ||
          z < dither_gallery::kZoomMin - 1e-4f ||
          z > dither_gallery::kZoomMax + 1e-4f) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_zoom";
        return cmd;
      }
      cmd.kind = CMD_DITHER_ZOOM;
      cmd.floatArg = (z < dither_gallery::kZoomMin)
                         ? dither_gallery::kZoomMin
                         : ((z > dither_gallery::kZoomMax) ? dither_gallery::kZoomMax : z);
      return cmd;
    }
    if (std::strcmp(sub, "status") == 0 && nTok == 2) {
      cmd.kind = CMD_DITHER_STATUS;
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_dither_cmd";
    return cmd;
  }
  if (std::strcmp(t0, "vibes") == 0 && nTok >= 2) {
    const char* sub = toks[1];
    if (std::strcmp(sub, "scene") == 0 && nTok == 3) {
      const int idx = matchVibesSceneToken(toks[2]);
      if (idx < 0) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_scene";
        return cmd;
      }
      cmd.kind = CMD_VIBES_SCENE;
      cmd.intArg0 = idx;
      return cmd;
    }
    if (std::strcmp(sub, "algo") == 0 && nTok == 3) {
      const int idx = matchAlgoToken(toks[2]);
      if (idx < 0) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_algo";
        return cmd;
      }
      cmd.kind = CMD_VIBES_ALGO;
      cmd.intArg0 = idx;
      return cmd;
    }
    if (std::strcmp(sub, "param") == 0 && nTok == 4) {
      int pIdx = 0;
      int pVal = 0;
      if (!parseStrictInt(toks[2], pIdx) || !parseStrictInt(toks[3], pVal)) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_param";
        return cmd;
      }
      cmd.kind = CMD_VIBES_PARAM;
      cmd.intArg0 = pIdx;
      cmd.intArg1 = pVal;
      return cmd;
    }
    if (std::strcmp(sub, "play") == 0 && nTok == 2) {
      cmd.kind = CMD_VIBES_PLAY;
      cmd.boolArg = true;
      return cmd;
    }
    if (std::strcmp(sub, "pause") == 0 && nTok == 2) {
      cmd.kind = CMD_VIBES_PLAY;
      cmd.boolArg = false;
      return cmd;
    }
    if (nTok == 2 && (std::strcmp(sub, "browse") == 0 || std::strcmp(sub, "live") == 0 ||
                      std::strcmp(sub, "param") == 0 || std::strcmp(sub, "info") == 0)) {
      cmd.kind = CMD_VIBES_MODE;
      cmd.intArg0 = (std::strcmp(sub, "browse") == 0) ? 0
                    : ((std::strcmp(sub, "live") == 0) ? 1
                       : ((std::strcmp(sub, "param") == 0) ? 2 : 3));
      return cmd;
    }
    if (std::strcmp(sub, "infopage") == 0 && nTok == 3) {
      if (std::strcmp(toks[2], "next") == 0) {
        cmd.kind = CMD_VIBES_INFO_PAGE;
        cmd.intArg0 = 1;
        return cmd;
      }
      if (std::strcmp(toks[2], "prev") == 0) {
        cmd.kind = CMD_VIBES_INFO_PAGE;
        cmd.intArg0 = -1;
        return cmd;
      }
      int pg = 0;
      if (!parseStrictInt(toks[2], pg) || pg < 0) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_infopage";
        return cmd;
      }
      cmd.kind = CMD_VIBES_INFO_PAGE;
      cmd.intArg0 = 0;
      cmd.intArg1 = pg;
      return cmd;
    }
    if (std::strcmp(sub, "return") == 0 && nTok == 2) {
      cmd.kind = CMD_VIBES_RETURN;
      return cmd;
    }
    if (std::strcmp(sub, "status") == 0 && nTok == 2) {
      cmd.kind = CMD_VIBES_STATUS;
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_vibes_cmd";
    return cmd;
  }
  if (std::strcmp(t0, "perf") == 0 && nTok == 2) {
    if (std::strcmp(toks[1], "status") == 0) {
      cmd.kind = CMD_PERF_STATUS;
      return cmd;
    }
    if (std::strcmp(toks[1], "reset") == 0) {
      cmd.kind = CMD_PERF_RESET;
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_perf_cmd";
    return cmd;
  }
  if (std::strcmp(t0, "perf") == 0) {
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_perf_cmd";
    return cmd;
  }
  if (std::strcmp(t0, "diag") == 0) {
    if (nTok == 2 && std::strcmp(toks[1], "off") == 0) {
      cmd.kind = CMD_DIAG_MODE;
      cmd.intArg0 = DIAG_OFF;
      return cmd;
    }
    if (nTok == 3 && std::strcmp(toks[1], "static") == 0) {
      cmd.kind = CMD_DIAG_MODE;
      if (std::strcmp(toks[2], "black") == 0) cmd.intArg0 = DIAG_STATIC_BLACK;
      else if (std::strcmp(toks[2], "white") == 0) cmd.intArg0 = DIAG_STATIC_WHITE;
      else if (std::strcmp(toks[2], "ramp") == 0) cmd.intArg0 = DIAG_STATIC_RAMP;
      else if (std::strcmp(toks[2], "checker") == 0) cmd.intArg0 = DIAG_STATIC_CHECKER;
      else {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_diag_pat";
      }
      return cmd;
    }
    if (nTok == 3 && std::strcmp(toks[1], "motion") == 0) {
      cmd.kind = CMD_DIAG_MODE;
      if (std::strcmp(toks[2], "binary") == 0) cmd.intArg0 = DIAG_MOTION_BINARY;
      else if (std::strcmp(toks[2], "gradient") == 0) cmd.intArg0 = DIAG_MOTION_GRADIENT;
      else {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_diag_pat";
      }
      return cmd;
    }
    if (nTok == 3 && std::strcmp(toks[1], "resend") == 0) {
      int v = 0;
      if (!parseStrictInt(toks[2], v) || (v != 0 && v != 1)) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_diag_resend";
        return cmd;
      }
      cmd.kind = CMD_DIAG_RESEND;
      cmd.boolArg = (v == 1);
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_diag_cmd";
    return cmd;
  }
  if (std::strcmp(t0, "sensors") == 0) {
    if (nTok == 1 || (nTok == 2 && std::strcmp(toks[1], "status") == 0)) {
      cmd.kind = CMD_SENSORS_STATUS;
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_sensors_cmd";
    return cmd;
  }
  if (std::strcmp(t0, "tilt") == 0 && nTok >= 2) {
    const char* sub = toks[1];
    if (nTok == 2 && (std::strcmp(sub, "on") == 0 || std::strcmp(sub, "1") == 0)) {
      cmd.kind = CMD_TILT_ENABLE;
      cmd.boolArg = true;
      return cmd;
    }
    if (nTok == 2 && (std::strcmp(sub, "off") == 0 || std::strcmp(sub, "0") == 0)) {
      cmd.kind = CMD_TILT_ENABLE;
      cmd.boolArg = false;
      return cmd;
    }
    if (nTok == 2 && std::strcmp(sub, "recenter") == 0) {
      cmd.kind = CMD_TILT_RECENTER;
      return cmd;
    }
    if (nTok == 3 && std::strcmp(sub, "orient") == 0) {
      int deg = -1;
      if (!parseStrictInt(toks[2], deg) ||
          (deg != 0 && deg != 90 && deg != 180 && deg != 270)) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_tilt_orient";
        return cmd;
      }
      cmd.kind = CMD_TILT_ORIENT;
      cmd.intArg0 = deg / 90;
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_tilt_cmd";
    return cmd;
  }
  if (std::strcmp(t0, "haptic") == 0 && nTok >= 2) {
    const char* sub = toks[1];
    if (nTok == 2 && std::strcmp(sub, "off") == 0) {
      cmd.kind = CMD_HAPTIC_MODE;
      cmd.boolArg = false;
      return cmd;
    }
    if (nTok == 2 && std::strcmp(sub, "low") == 0) {
      cmd.kind = CMD_HAPTIC_MODE;
      cmd.boolArg = true;
      return cmd;
    }
    if (nTok == 3 && std::strcmp(sub, "mode") == 0) {
      if (std::strcmp(toks[2], "off") == 0 || std::strcmp(toks[2], "0") == 0) {
        cmd.kind = CMD_HAPTIC_MODE;
        cmd.boolArg = false;
        return cmd;
      }
      if (std::strcmp(toks[2], "low") == 0 || std::strcmp(toks[2], "1") == 0) {
        cmd.kind = CMD_HAPTIC_MODE;
        cmd.boolArg = true;
        return cmd;
      }
      cmd.kind = CMD_ERR_MALFORMED;
      cmd.errCode = "bad_haptic_mode";
      return cmd;
    }
    if (nTok == 2 && std::strcmp(sub, "stop") == 0) {
      cmd.kind = CMD_HAPTIC_STOP;
      return cmd;
    }
    if (std::strcmp(sub, "test") == 0 && (nTok == 2 || nTok == 4)) {
      int drv = 20;
      int durMs = 120;
      if (nTok == 4) {
        if (!parseStrictInt(toks[2], drv) || !parseStrictInt(toks[3], durMs)) {
          cmd.kind = CMD_ERR_MALFORMED;
          cmd.errCode = "bad_haptic_args";
          return cmd;
        }
      }
      cmd.kind = CMD_HAPTIC_TEST;
      cmd.intArg0 = drv;
      cmd.intArg1 = durMs;
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_haptic_cmd";
    return cmd;
  }
  if (std::strcmp(t0, "modal") == 0 && nTok >= 2) {
    if (std::strcmp(toks[1], "close") == 0 && nTok == 2) {
      cmd.kind = CMD_MODAL_SENSORS;
      cmd.boolArg = false;
      cmd.intArg0 = 0;
      return cmd;
    }
    if (std::strcmp(toks[1], "sensors") == 0 && (nTok == 2 || nTok == 3)) {
      int pg = 0;
      if (nTok == 3 && (!parseStrictInt(toks[2], pg) || pg < 0 || pg > 2)) {
        cmd.kind = CMD_ERR_MALFORMED;
        cmd.errCode = "bad_modal_page";
        return cmd;
      }
      cmd.kind = CMD_MODAL_SENSORS;
      cmd.boolArg = true;
      cmd.intArg0 = pg;
      return cmd;
    }
    cmd.kind = CMD_ERR_MALFORMED;
    cmd.errCode = "bad_modal_cmd";
    return cmd;
  }

  cmd.kind = CMD_ERR_MALFORMED;
  cmd.errCode = "unknown_cmd";
  return cmd;
}

}  // namespace serial_detail

// Bounded non-blocking serial line framer: rejects overlong lines completely without prefix execution.
class SuiteSerialFramer {
 public:
  static constexpr size_t kMaxLineLen = 63;

  bool pushByte(int c, SuiteSerialCommand& outCmd) {
    outCmd = SuiteSerialCommand{};
    if (c == '\r' || c == '\n') {
      if (overflowed_) {
        overflowed_ = false;
        len_ = 0;
        outCmd.kind = CMD_ERR_OVERFLOW;
        outCmd.errCode = "overflow";
        return true;
      }
      line_[len_] = '\0';
      len_ = 0;
      if (line_[0] == '\0') {
        return false;
      }
      outCmd = serial_detail::parseLine(line_);
      return true;
    }

    if (overflowed_) {
      return false;
    }
    if (c == '?' && len_ == 0) {
      outCmd.kind = CMD_STATUS;
      return true;
    }
    if (c < 32 || c > 126) {
      // Reject non-printable junk cleanly by marking overflow/malformed on EOL.
      overflowed_ = true;
      return false;
    }
    if (len_ >= kMaxLineLen) {
      overflowed_ = true;
      return false;
    }
    line_[len_++] = char(c);
    return false;
  }

 private:
  char line_[kMaxLineLen + 1]{};
  size_t len_ = 0;
  bool overflowed_ = false;
};

// Bounded non-blocking serial output buffer (default 2048 B) sized so full multi-line
// SUITE+DISPLAY+APPS+CONTROLS+AUDIO telemetry never silently drops trailing lines at max values.
template <size_t Capacity = 2048>
class BoundedTelemetry {
 public:
  static constexpr size_t kCapacity = Capacity;

  bool pending() const { return sent_ < used_; }
  size_t usedBytes() const { return used_; }
  bool overflowed() const { return overflowed_; }
  const char* data() const { return bytes_; }

  void clear() {
    used_ = 0;
    sent_ = 0;
    overflowed_ = false;
    bytes_[0] = '\0';
  }

  bool append(const char* format, ...) {
    va_list args;
    va_start(args, format);
    const int n = std::vsnprintf(bytes_ + used_, Capacity - used_, format, args);
    va_end(args);
    if (n >= 0 && size_t(n) < (Capacity - used_)) {
      used_ += size_t(n);
      return true;
    }
    overflowed_ = true;
    return false;
  }

  template <class Port>
  void pump(Port& port) {
    if (!port) {
      clear();
      return;
    }
    if (!pending()) return;
    const int space = port.availableForWrite();
    if (space <= 0) return;
    size_t n = used_ - sent_;
    if (n > size_t(space)) n = size_t(space);
    sent_ += port.write(reinterpret_cast<const unsigned char*>(bytes_ + sent_), n);
    if (sent_ == used_) {
      clear();
    }
  }

 private:
  char bytes_[Capacity]{};
  size_t used_ = 0;
  size_t sent_ = 0;
  bool overflowed_ = false;
};

}  // namespace rlcd_suite
