// SPDX-License-Identifier: MIT
#pragma once

#include "DitherEngine.h"
#include "DitherMetadata.h"

#if __has_include("TinyFont3x5.h")
#include "TinyFont3x5.h"
#else
#include "../../animatronic-eyes/shared/TinyFont3x5.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace dither_gallery {

// 400x300 1-bit framebuffer: bit 1 = white/light reflective surface, bit 0 = dark ink.
struct DisplayFrame {
  static constexpr size_t kBytesPerRow = size_t(kWidth) / 8u;
  static constexpr size_t kTotalBytes = kBytesPerRow * size_t(kHeight);

  uint8_t bytes[kTotalBytes]{};

  void clearWhite() { std::memset(bytes, 0xFF, sizeof(bytes)); }
  void clearBlack() { std::memset(bytes, 0x00, sizeof(bytes)); }

  bool isWhite(int x, int y) const {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return true;
    const size_t idx = size_t(y) * kBytesPerRow + size_t(x >> 3);
    return (bytes[idx] & uint8_t(1u << (x & 7))) != 0;
  }

  void setWhite(int x, int y, bool white) {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return;
    const size_t idx = size_t(y) * kBytesPerRow + size_t(x >> 3);
    const uint8_t mask = uint8_t(1u << (x & 7));
    if (white) {
      bytes[idx] |= mask;
    } else {
      bytes[idx] &= uint8_t(~mask);
    }
  }

  uint32_t fnv1aHash() const {
    uint32_t h = 2166136261u;
    for (uint8_t b : bytes) {
      h ^= b;
      h *= 16777619u;
    }
    return h;
  }
};

// Pack 400x300 DisplayFrame into ST7305_U8g2 U8G2_R1 buffer (15,200 bytes, stride 304).
// Leaves padding columns 300..303 untouched.
inline void packToU8g2R1(const DisplayFrame& frame, uint8_t* u8g2Buf, size_t bufBytes) {
  if (!u8g2Buf || bufBytes < size_t(kSt7305BufferBytes)) return;
  for (int tileRow = 0; tileRow < kSt7305TileHeight; ++tileRow) {
    const int xBase = tileRow * 8;
    uint8_t* dstRow = u8g2Buf + size_t(tileRow) * size_t(kSt7305RowStride);
    for (int y = 0; y < kHeight; ++y) {
      const int col = (kHeight - 1) - y;  // U8G2_R1: xx = 299 - y
      const size_t srcOffset = size_t(y) * DisplayFrame::kBytesPerRow + size_t(xBase >> 3);
      dstRow[col] = frame.bytes[srcOffset];
    }
  }
}

struct I2cBus {
  virtual ~I2cBus() = default;
  virtual bool write(uint8_t addr, const uint8_t* data, size_t len) = 0;
  virtual bool writeRead(uint8_t addr,
                         const uint8_t* tx,
                         size_t txLen,
                         uint8_t* rx,
                         size_t rxLen,
                         uint32_t delayUs) = 0;
  virtual void delayUs(uint32_t us) = 0;
};

struct StickSample {
  bool online = false;
  bool justConnected = false;
  bool buttonDown = false;
  bool clickEdge = false;
  uint16_t rawX = 512;
  uint16_t rawY = 512;
  uint8_t fwMajor = 0;
  uint8_t fwMinor = 0;
  float vx = 0.0f;
  float vy = 0.0f;
};

struct PadEvents {
  bool online = false;
  bool justConnected = false;
  bool a = false;
  bool b = false;
  bool x = false;
  bool y = false;
  bool select = false;
  bool start = false;
  uint32_t downMask = 0;
  uint16_t rawX = 512;
  uint16_t rawY = 512;
  float vx = 0.0f;
  float vy = 0.0f;
};

struct ControllerDiagnostics {
  bool stickOnline = false;
  uint8_t stickFwMajor = 0;
  uint8_t stickFwMinor = 0;
  uint16_t stickRawX = 512;
  uint16_t stickRawY = 512;
  bool stickButtonDown = false;
  uint32_t stickErrors = 0;
  bool padOnline = false;
  uint16_t padProduct = 0;
  uint16_t padRawX = 512;
  uint16_t padRawY = 512;
  uint32_t padErrors = 0;
};

enum class MenuPage : uint8_t {
  Root = 0,
  Apps = 1,
  Personality = 2,
  Sound = 3,
  Display = 4,
  Controls = 5,
  About = 6,
};

struct GallerySnapshot {
  EffectId effect = EffectId::Plasma;
  AlgorithmId algorithm = AlgorithmId::Bayer4;
  int params[3] = {5, 10, 0};
  uint8_t selectedParam = 0;
  bool isPlaying = true;
  bool autoplay = false;
  bool overlayVisible = true;
  bool menuOpen = false;
  MenuPage menuPage = MenuPage::Root;
  uint8_t menuCursor = 0;
  bool chordHolding = false;
  float chordProgress = 0.0f;
  bool stickOnline = false;
  bool padOnline = false;
  uint32_t effectEpoch = 0;
  uint32_t reinitEpoch = 0;
  uint32_t stateEpoch = 0;
  uint32_t fps = 0;
  bool suiteHosted = false;
  uint8_t suiteAppCount = 0;
  int8_t suiteSelfIndex = -1;
  const char* suiteAppNames[4] = {nullptr, nullptr, nullptr, nullptr};
  float zoom = kZoomDefault;
  bool advancedParamMode = false;
  char batteryVoltageText[12]{};
};

namespace ui_detail {

inline const uint8_t* glyph3x5Ext(char c) {
  static const uint8_t kBang[5] = {2, 2, 2, 0, 2};
  static const uint8_t kPlus[5] = {0, 2, 7, 2, 0};
  static const uint8_t kLt[5] = {1, 2, 4, 2, 1};
  static const uint8_t kGt[5] = {4, 2, 1, 2, 4};
  static const uint8_t kPipe[5] = {2, 2, 2, 2, 2};
  static const uint8_t kLBrk[5] = {6, 4, 4, 4, 6};
  static const uint8_t kRBrk[5] = {3, 1, 1, 1, 3};
  static const uint8_t kLPar[5] = {2, 4, 4, 4, 2};
  static const uint8_t kRPar[5] = {2, 1, 1, 1, 2};
  static const uint8_t kComma[5] = {0, 0, 0, 2, 4};
  static const uint8_t kQuestion[5] = {7, 1, 2, 0, 2};
  switch (c) {
    case '!': return kBang;
    case '+': return kPlus;
    case '<': return kLt;
    case '>': return kGt;
    case '|': return kPipe;
    case '[': return kLBrk;
    case ']': return kRBrk;
    case '(': return kLPar;
    case ')': return kRPar;
    case ',': return kComma;
    case '?': return kQuestion;
    default: return opentoy_tiny_ui::glyph3x5(c);
  }
}

inline int textWidth(const char* text, int scale = 1) {
  if (!text || !text[0]) return 0;
  return int(std::strlen(text)) * 4 * scale - scale;
}

inline void fillRect(DisplayFrame& f, int x, int y, int w, int h, bool white) {
  const int x0 = std::max(0, x);
  const int y0 = std::max(0, y);
  const int x1 = std::min(kWidth, x + w);
  const int y1 = std::min(kHeight, y + h);
  for (int py = y0; py < y1; ++py) {
    for (int px = x0; px < x1; ++px) {
      f.setWhite(px, py, white);
    }
  }
}

inline void drawRectOutline(DisplayFrame& f, int x, int y, int w, int h, bool white, int thick = 1) {
  for (int t = 0; t < thick; ++t) {
    fillRect(f, x + t, y + t, w - 2 * t, 1, white);
    fillRect(f, x + t, y + h - 1 - t, w - 2 * t, 1, white);
    fillRect(f, x + t, y + t, 1, h - 2 * t, white);
    fillRect(f, x + w - 1 - t, y + t, 1, h - 2 * t, white);
  }
}

inline void drawTextRaw(DisplayFrame& frame,
                        int x,
                        int y,
                        const char* text,
                        bool white,
                        int scale = 1) {
  if (!text || scale < 1) return;
  int curX = x;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    const uint8_t* g = glyph3x5Ext(text[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        for (int sy = 0; sy < scale; ++sy) {
          for (int sx = 0; sx < scale; ++sx) {
            frame.setWhite(curX + c * scale + sx, y + r * scale + sy, white);
          }
        }
      }
    }
    curX += 4 * scale;
  }
}

// Contrast halo around dark glyphs (APP-STATUS-BAR.md compliant, no opaque full-width bar).
inline void drawHaloText(DisplayFrame& frame,
                         int x,
                         int y,
                         const char* text,
                         int scale = 2) {
  if (!text || scale < 1) return;
  const int pad = 2;
  int curX = x;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    const uint8_t* g = glyph3x5Ext(text[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        const int x0 = curX + c * scale;
        const int y0 = y + r * scale;
        for (int py = y0 - pad; py < y0 + scale + pad; ++py) {
          for (int px = x0 - pad; px < x0 + scale + pad; ++px) {
            frame.setWhite(px, py, true);
          }
        }
      }
    }
    curX += 4 * scale;
  }
  drawTextRaw(frame, x, y, text, false, scale);
}

inline void drawCenteredHaloText(DisplayFrame& frame, int y, const char* text, int scale = 2) {
  drawHaloText(frame, (kWidth - textWidth(text, scale)) / 2, y, text, scale);
}

inline void drawCardBox(DisplayFrame& f, int x, int y, int w, int h) {
  fillRect(f, x - 2, y - 2, w + 4, h + 4, true);
  drawRectOutline(f, x, y, w, h, false, 2);
  fillRect(f, x + 2, y + 2, w - 4, h - 4, true);
  drawRectOutline(f, x + 4, y + 4, w - 8, h - 8, false, 1);
}

// Draws a crisp battery outline containing '?' (unknown SOC/charging) + voltage text.
inline void drawBatteryUnknownBadge(DisplayFrame& frame,
                                    int rightX,
                                    int y,
                                    const char* voltText,
                                    int textScale = 3,
                                    bool whiteInk = false) {
  const char* label = (voltText && voltText[0]) ? voltText : "--";
  const int tw = textWidth(label, textScale);
  constexpr int kIconW = 22;
  constexpr int kIconH = 14;
  constexpr int kGap = 5;
  const int textY = y;
  const int iconY = (textScale >= 3) ? (y + 1) : (y - 2);
  const int totalW = kIconW + kGap + tw;
  const int iconX = rightX - totalW;
  const bool haloWhite = !whiteInk;

  fillRect(frame, iconX - 1, iconY - 1, kIconW + 2, kIconH + 2, haloWhite);
  drawRectOutline(frame, iconX, iconY, 20, kIconH, whiteInk, 1);
  fillRect(frame, iconX + 20, iconY + 4, 2, 6, whiteInk);
  const uint8_t* qg = glyph3x5Ext('?');
  for (int r = 0; r < 5; ++r) {
    for (int c = 0; c < 3; ++c) {
      if (!(qg[r] & (4u >> c))) continue;
      fillRect(frame, iconX + 7 + c * 2, iconY + 2 + r * 2, 2, 2, whiteInk);
    }
  }

  const int pad = (textScale >= 2) ? 2 : 1;
  int curX = iconX + kIconW + kGap;
  for (size_t i = 0; label[i] != '\0'; ++i) {
    const uint8_t* g = glyph3x5Ext(label[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        const int x0 = curX + c * textScale;
        const int y0 = textY + r * textScale;
        fillRect(frame, x0 - pad, y0 - pad, textScale + 2 * pad, textScale + 2 * pad, haloWhite);
      }
    }
    curX += 4 * textScale;
  }
  drawTextRaw(frame, iconX + kIconW + kGap, textY, label, whiteInk, textScale);
}

struct PersistentFpsGauge {
  uint8_t fps = 0u;
  ContentActivityState state = ContentActivityState::Idle;
  bool visible = true;
};

// Draws ONE persistent scale-3 content FPS / state gauge + 0..30 bar at bottom-right [x=269..393, y=275..298].
template <typename FrameT>
inline void drawPersistentFpsGauge(FrameT& frame,
                                   const PersistentFpsGauge& gauge,
                                   bool whiteInk = false) {
  if (!gauge.visible) return;
  const bool bgWhite = !whiteInk;
  constexpr int kRightX = 392;
  constexpr int kTrackW = 120;  // 0..30 FPS at 4 px/FPS
  constexpr int kTrackX = kRightX - kTrackW - 1;  // 271 (border 270..392)
  constexpr int kBarY = 292;
  constexpr int kBarH = 6;
  constexpr int kFloorX = kTrackX + int(ContentFpsTracker::kFloorFps) * 4;  // 319

  char label[16];
  if (gauge.state == ContentActivityState::Active) {
    std::snprintf(label, sizeof(label), "%u/%u FPS",
                  unsigned(gauge.fps), unsigned(ContentFpsTracker::kTargetFps));
  } else if (gauge.state == ContentActivityState::Hold) {
    std::snprintf(label, sizeof(label), "HOLD %u/%u",
                  unsigned(gauge.fps), unsigned(ContentFpsTracker::kTargetFps));
  } else {
    switch (gauge.state) {
      case ContentActivityState::Paused: std::snprintf(label, sizeof(label), "PAUSED"); break;
      case ContentActivityState::Static: std::snprintf(label, sizeof(label), "STATIC"); break;
      case ContentActivityState::Idle:
      default: std::snprintf(label, sizeof(label), "IDLE"); break;
    }
  }

  constexpr int kScale = 3;
  const int tw = textWidth(label, kScale);
  const int lx = kRightX - tw;
  const int ly = 276;
  int curX = lx;
  for (size_t i = 0; label[i] != '\0'; ++i) {
    const uint8_t* g = glyph3x5Ext(label[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        const int px = curX + c * kScale;
        const int py = ly + r * kScale;
        for (int dy = -1; dy < kScale + 1; ++dy) {
          for (int dx = -1; dx < kScale + 1; ++dx) {
            frame.setWhite(px + dx, py + dy, bgWhite);
          }
        }
      }
    }
    curX += 4 * kScale;
  }
  curX = lx;
  for (size_t i = 0; label[i] != '\0'; ++i) {
    const uint8_t* g = glyph3x5Ext(label[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        const int px = curX + c * kScale;
        const int py = ly + r * kScale;
        for (int dy = 0; dy < kScale; ++dy) {
          for (int dx = 0; dx < kScale; ++dx) {
            frame.setWhite(px + dx, py + dy, whiteInk);
          }
        }
      }
    }
    curX += 4 * kScale;
  }

  for (int y = kBarY - 1; y < kBarY + kBarH + 1; ++y) {
    for (int x = kTrackX - 2; x <= kRightX + 1; ++x) {
      frame.setWhite(x, y, bgWhite);
    }
  }
  for (int x = kTrackX - 1; x <= kRightX; ++x) {
    frame.setWhite(x, kBarY, whiteInk);
    frame.setWhite(x, kBarY + kBarH - 1, whiteInk);
  }
  for (int y = kBarY; y < kBarY + kBarH; ++y) {
    frame.setWhite(kTrackX - 1, y, whiteInk);
    frame.setWhite(kRightX, y, whiteInk);
  }

  const uint32_t clampedFps =
      isAnimatedContentState(gauge.state)
          ? std::min<uint32_t>(gauge.fps, uint32_t(ContentFpsTracker::kTargetFps))
          : 0u;
  const int fillW = int(clampedFps) * 4;
  if (fillW > 0) {
    for (int y = kBarY + 1; y < kBarY + kBarH - 1; ++y) {
      for (int x = kTrackX; x < kTrackX + fillW; ++x) {
        frame.setWhite(x, y, whiteInk);
      }
    }
  }

  // Distinct 12 FPS floor tick: protruding top/bottom notches + high-contrast interior.
  for (int x = kFloorX; x <= kFloorX + 1; ++x) {
    frame.setWhite(x, kBarY - 1, whiteInk);
    frame.setWhite(x, kBarY, whiteInk);
    frame.setWhite(x, kBarY + kBarH - 1, whiteInk);
    frame.setWhite(x, kBarY + kBarH, whiteInk);
    for (int y = kBarY + 1; y < kBarY + kBarH - 1; ++y) {
      frame.setWhite(x, y, (x - kTrackX < fillW) ? bgWhite : whiteInk);
    }
  }

  // Distinct 30 FPS target end cap at right edge of bar.
  for (int y = kBarY - 1; y <= kBarY + kBarH; ++y) {
    for (int x = kRightX - 2; x <= kRightX; ++x) {
      frame.setWhite(x, y, whiteInk);
    }
  }
}

}  // namespace ui_detail

// Full navigation, Common Menu, chord gate, and display cadence state machine.
class DitherGalleryApp {
 public:
  static constexpr uint32_t kMenuChordHoldMs = 800;
  static constexpr uint32_t kKeyHoldMs = 800;
  static constexpr uint32_t kKeyDebounceMs = 30;
  static constexpr uint32_t kAxisRepeatMs = 260;
  static constexpr uint32_t kParamAdjustRepeatMs = 170;
  static constexpr uint32_t kParamAccelAfterMs = 600;
  static constexpr uint32_t kMenuRepeatMs = 240;
  static constexpr uint32_t kAutoplayEffectMs = 8000;
  static constexpr float kCenterStickThreshold = 0.25f;
  static constexpr float kAxisThreshold = 0.45f;

  void reset(uint32_t nowMs, uint32_t seed = 0xD174E201u) {
    rng_ = (seed != 0u) ? seed : 0xD174E201u;
    effect_ = EffectId::Plasma;
    algorithm_ = AlgorithmId::Bayer4;
    zoom_ = kZoomDefault;
    advancedParamMode_ = false;
    resetCurrentParams();
    selectedParam_ = speedParamIndex(effect_);
    isPlaying_ = true;
    autoplay_ = false;
    overlayVisible_ = true;
    menuOpen_ = false;
    menuPage_ = MenuPage::Root;
    menuCursor_ = 0;

    effectEpoch_ = 1;
    reinitEpoch_ = 1;
    stateEpoch_ = 1;

    latchedPadMask_ = kPadMask;
    latchedStickClick_ = true;
    prevPadDown_ = 0u;
    prevStickClick_ = false;

    chordArming_ = false;
    chordTriggered_ = false;
    chordBlocked_ = false;
    chordStartMs_ = nowMs;
    soloStartPending_ = false;
    soloStartPendingAtMs_ = nowMs;

    keyRawLast_ = false;
    keyStable_ = false;
    keyDebounceAtMs_ = nowMs;
    keyPressedAtMs_ = nowMs;
    keyHoldFired_ = false;
    keyLatched_ = true;

    leftAxisXDir_ = 0;
    leftAxisYDir_ = 0;
    rightAxisXDir_ = 0;
    rightAxisYDir_ = 0;
    leftXRepeatAtMs_ = nowMs;
    leftYRepeatAtMs_ = nowMs;
    rightXRepeatAtMs_ = nowMs;
    rightXHeldSinceMs_ = nowMs;
    rightYRepeatAtMs_ = nowMs;
    menuAxisDir_ = 0;
    menuAxisRepeatAtMs_ = nowMs;

    autoplayTimerMs_ = 0;
    autoplayStepCount_ = 0;
    lastInputTickMs_ = nowMs;
    hasInputTick_ = true;

    stickOnline_ = false;
    padOnline_ = false;
    cadence_.reset(nowMs, kDisplayPeriodMs);
    fpsWindowStartMs_ = nowMs;
    fpsWindowTransfers_ = 0;
    fps_ = 0;
    transfers_ = 0;
    skipped_ = 0;
    frames_ = 0;
    lastRenderUs_ = 0;
    maxRenderUs_ = 0;
    lastPackSendUs_ = 0;
    maxPackSendUs_ = 0;
    completedEffect_ = EffectId::Plasma;
    completedAlgo_ = AlgorithmId::Bayer4;
    completedEffectEpoch_ = 0;
    completedStateEpoch_ = 0;
  }

  void setOverlayVisible(bool visible) {
    if (overlayVisible_ != visible) {
      overlayVisible_ = visible;
      ++stateEpoch_;
    }
  }
  void toggleOverlay() {
    overlayVisible_ = !overlayVisible_;
    ++stateEpoch_;
  }

  // Suite integration hooks (used when DitherGalleryApp is hosted inside RlcdSuite).
  void setSuiteHosted(bool hosted) { suiteHosted_ = hosted; }
  void setSuiteApps(const char* const* names, uint8_t count, int8_t selfIndex) {
    suiteAppCount_ = (count <= 4) ? count : 4;
    for (uint8_t i = 0; i < suiteAppCount_; ++i) {
      suiteAppNames_[i] = names[i];
    }
    suiteSelfIndex_ = selfIndex;
  }
  void onSuiteEnter(uint32_t nowMs, bool overlayVisible) {
    overlayVisible_ = overlayVisible;
    menuOpen_ = false;
    menuPage_ = MenuPage::Root;
    menuCursor_ = 0;
    pendingSuiteAppSwitch_ = -1;
    latchedPadMask_ = kPadMask;
    latchedStickClick_ = true;
    keyLatched_ = true;
    keyHoldFired_ = false;
    chordArming_ = false;
    chordTriggered_ = false;
    chordBlocked_ = false;
    leftAxisXDir_ = 0;
    leftAxisYDir_ = 0;
    rightAxisXDir_ = 0;
    rightAxisYDir_ = 0;
    menuAxisDir_ = 0;
    latchedAxisUntilNeutral_ = true;
    lastInputTickMs_ = nowMs;
    hasInputTick_ = true;
  }
  void onSuiteSuspend() {
    menuOpen_ = false;
    menuPage_ = MenuPage::Root;
    chordArming_ = false;
    chordTriggered_ = false;
    chordBlocked_ = false;
    leftAxisXDir_ = 0;
    leftAxisYDir_ = 0;
    rightAxisXDir_ = 0;
    rightAxisYDir_ = 0;
    menuAxisDir_ = 0;
  }
  bool consumeSuiteAppSwitch(int& outSlot) {
    if (pendingSuiteAppSwitch_ < 0) return false;
    outSlot = pendingSuiteAppSwitch_;
    pendingSuiteAppSwitch_ = -1;
    return true;
  }

  bool setEffectIndex(int idx) {
    if (idx < 0 || idx >= int(EffectId::Count)) return false;
    effect_ = EffectId(idx);
    resetCurrentParams();
    selectedParam_ = 0;
    ++effectEpoch_;
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
    return true;
  }
  bool setAlgorithmIndex(int idx) {
    if (idx < 0 || idx >= int(AlgorithmId::Count)) return false;
    algorithm_ = AlgorithmId(idx);
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
    return true;
  }
  bool setParamValue(int idx, int value) {
    const auto& desc = effectDescriptor(effect_);
    if (idx < 0 || idx >= int(desc.paramCount)) return false;
    const auto& pd = desc.params[idx];
    if (value < pd.minVal || value > pd.maxVal) return false;
    params_[idx] = value;
    selectedParam_ = uint8_t(idx);
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
    return true;
  }
  void setPlaying(bool playing) {
    isPlaying_ = playing;
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
  }
  void setAutoplay(bool enabled) {
    autoplay_ = enabled;
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
  }
  void randomizeNow() { randomizeParams(); }
  void onKeyNextEffect() {
    if (menuOpen_) {
      const uint8_t count = pageItemCount(menuPage_);
      menuCursor_ = uint8_t((int(menuCursor_) + 1) % int(count));
    } else {
      cycleEffect(+1);
      autoplayTimerMs_ = 0;
    }
  }
  void closeMenu() {
    menuOpen_ = false;
    menuPage_ = MenuPage::Root;
    ++stateEpoch_;
  }
  void syncSnapshotToRender(GallerySnapshot& out) const {
    out.suiteHosted = suiteHosted_;
    out.suiteAppCount = suiteAppCount_;
    out.suiteSelfIndex = suiteSelfIndex_;
    for (uint8_t i = 0; i < 4; ++i) {
      out.suiteAppNames[i] = (i < suiteAppCount_) ? suiteAppNames_[i] : nullptr;
    }
  }

  float zoom() const { return zoom_; }
  bool advancedParamMode() const { return advancedParamMode_; }
  bool setZoom(float z) {
    if (!std::isfinite(z)) return false;
    const float clamped = std::max(kZoomMin, std::min(kZoomMax, z));
    if (std::fabs(clamped - zoom_) > 1e-5f) {
      zoom_ = clamped;
      ++stateEpoch_;
    }
    return true;
  }
  void resetZoom() { (void)setZoom(kZoomDefault); }
  void setAdvancedParamMode(bool enabled) {
    if (advancedParamMode_ != enabled) {
      advancedParamMode_ = enabled;
      if (!advancedParamMode_) {
        selectedParam_ = speedParamIndex(effect_);
      }
      ++stateEpoch_;
    }
  }
  void toggleAdvancedParamMode() { setAdvancedParamMode(!advancedParamMode_); }

  bool overlayVisible() const { return overlayVisible_; }
  bool autoplay() const { return autoplay_; }
  bool isPlaying() const { return isPlaying_; }
  bool menuOpen() const { return menuOpen_; }
  MenuPage menuPage() const { return menuPage_; }
  uint8_t menuCursor() const { return menuCursor_; }
  uint8_t selectedParam() const { return selectedParam_; }
  EffectId effect() const { return effect_; }
  AlgorithmId algorithm() const { return algorithm_; }
  uint32_t transfers() const { return transfers_; }
  uint32_t skipped() const { return skipped_; }
  uint32_t frames() const { return frames_; }
  uint32_t fps() const { return fps_; }
  uint32_t effectEpoch() const { return effectEpoch_; }
  uint32_t stateEpoch() const { return stateEpoch_; }
  uint32_t lastRenderUs() const { return lastRenderUs_; }
  uint32_t maxRenderUs() const { return maxRenderUs_; }
  uint32_t lastPackSendUs() const { return lastPackSendUs_; }
  uint32_t maxPackSendUs() const { return maxPackSendUs_; }
  EffectId completedEffect() const { return completedEffect_; }
  AlgorithmId completedAlgo() const { return completedAlgo_; }
  uint32_t completedEffectEpoch() const { return completedEffectEpoch_; }
  uint32_t completedStateEpoch() const { return completedStateEpoch_; }

  void onInputPoll(uint32_t nowMs,
                   const StickSample& rawStick,
                   const PadEvents& rawPad,
                   bool keyPhysicalDown) {
    stickOnline_ = rawStick.online;
    padOnline_ = rawPad.online;

    const uint32_t dtPoll = hasInputTick_ ? uint32_t(nowMs - lastInputTickMs_) : 0u;
    lastInputTickMs_ = nowMs;
    hasInputTick_ = true;

    // 1. Handle controller disconnect/reconnect & boot/transition button latches.
    if (!rawPad.online || rawPad.justConnected) {
      chordArming_ = false;
      chordTriggered_ = false;
      chordBlocked_ = false;
      soloStartPending_ = false;
      leftAxisXDir_ = 0;
      leftAxisYDir_ = 0;
      if (!rawPad.online) {
        prevPadDown_ = 0u;
        latchedPadMask_ = 0u;
      } else {
        latchedPadMask_ |= rawPad.downMask;
        if (std::fabs(rawPad.vx) > kAxisThreshold || std::fabs(rawPad.vy) > kAxisThreshold) {
          latchedAxisUntilNeutral_ = true;
        }
      }
    }
    if (!rawStick.online || rawStick.justConnected) {
      chordArming_ = false;
      chordTriggered_ = false;
      chordBlocked_ = false;
      soloStartPending_ = false;
      rightAxisXDir_ = 0;
      rightAxisYDir_ = 0;
      if (!rawStick.online) {
        prevStickClick_ = false;
        latchedStickClick_ = false;
      } else {
        if (rawStick.buttonDown) {
          latchedStickClick_ = true;
        }
        if (std::fabs(rawStick.vx) > kAxisThreshold || std::fabs(rawStick.vy) > kAxisThreshold) {
          latchedAxisUntilNeutral_ = true;
        }
      }
    }

    const uint32_t rawDown = rawPad.online ? rawPad.downMask : 0u;
    latchedPadMask_ &= rawDown;
    const uint32_t effDown = rawDown & ~latchedPadMask_;

    const bool rawStickDown = rawStick.online && rawStick.buttonDown;
    if (!rawStickDown) {
      latchedStickClick_ = false;
    }
    const bool effStickDown = rawStickDown && !latchedStickClick_;

    const uint32_t pressed = effDown & ~prevPadDown_;
    const bool clickEdge = effStickDown && !prevStickClick_;
    prevPadDown_ = effDown;
    prevStickClick_ = effStickDown;

    // 2. Debounce exposed user KEY (GPIO 18): short press on release, 0.8s hold once.
    bool keyShortEdge = false;
    bool keyHoldEdge = false;
    stepKeyButton(nowMs, keyPhysicalDown, keyShortEdge, keyHoldEdge);

    // 3. Evaluate Select+Start 0.8s neutral hold chord (skipped when RlcdSuite owns global chord).
    constexpr uint32_t kSelectBit = (1u << kPinSelect);
    constexpr uint32_t kStartBit = (1u << kPinStart);
    constexpr uint32_t kChordBits = kSelectBit | kStartBit;

    const bool stickDeflected =
        (rawStick.online && (std::fabs(rawStick.vx) > kCenterStickThreshold ||
                             std::fabs(rawStick.vy) > kCenterStickThreshold)) ||
        (rawPad.online && (std::fabs(rawPad.vx) > kCenterStickThreshold ||
                           std::fabs(rawPad.vy) > kCenterStickThreshold));

    const bool bothHeld = !suiteHosted_ && rawPad.online && ((effDown & kChordBits) == kChordBits);
    if (!bothHeld) {
      chordArming_ = false;
      chordTriggered_ = false;
      chordBlocked_ = false;
    } else if (!chordTriggered_) {
      if (stickDeflected) {
        chordArming_ = false;
        chordBlocked_ = true;
      } else if (!chordArming_ && !chordBlocked_) {
        chordArming_ = true;
        chordStartMs_ = nowMs;
      } else if (chordArming_ && uint32_t(nowMs - chordStartMs_) >= kMenuChordHoldMs) {
        chordTriggered_ = true;
        chordArming_ = false;
        toggleMenuFromChord(rawDown, rawStickDown);
        return;
      }
    }

    if (menuOpen_) {
      stepMenuInput(nowMs, rawStick, rawPad, pressed, clickEdge, keyShortEdge, keyHoldEdge,
                    rawDown, rawStickDown);
      return;
    }

    // 4. Play Mode inputs (suppress chord bits while both Select+Start are held).
    const bool suppressChord = bothHeld || chordTriggered_;

    // Solo START tap toggles Advanced All-Params Mode without colliding with SELECT+START chord.
    bool startTapEdge = false;
    if (suiteHosted_) {
      startTapEdge = rawPad.start;
      soloStartPending_ = false;
    } else if (rawPad.online && !suppressChord) {
      constexpr uint32_t kSelectBit = (1u << kPinSelect);
      constexpr uint32_t kStartBit = (1u << kPinStart);
      constexpr uint32_t kChordMask = kSelectBit | kStartBit;
      constexpr uint32_t kSoloStartDisambigMs = 150;
      const bool startDown = (effDown & kStartBit) != 0u;
      const bool selectDown = (effDown & kSelectBit) != 0u;
      if (!soloStartPending_) {
        if ((pressed & kStartBit) != 0u && !selectDown) {
          if (stickDeflected) {
            startTapEdge = true;
          } else {
            soloStartPending_ = true;
            soloStartPendingAtMs_ = nowMs;
          }
        }
      } else {
        const bool otherActed = (pressed & ~kChordMask) != 0u;
        if (selectDown) {
          soloStartPending_ = false;
        } else if (!startDown || otherActed ||
                   uint32_t(nowMs - soloStartPendingAtMs_) >= kSoloStartDisambigMs) {
          startTapEdge = true;
          soloStartPending_ = false;
        }
      }
    } else {
      soloStartPending_ = false;
    }

    if (!suiteHosted_ && (pressed & (1u << kPinY)) != 0u) {
      toggleOverlay();
    }

    if (suiteHosted_ && rawPad.select) {
      openMenu(rawDown, rawStickDown);
      return;
    }

    if (!suiteHosted_ && keyHoldEdge) {
      openMenu(rawDown, rawStickDown);
      return;
    }

    if ((pressed & (1u << kPinA)) != 0u) {
      isPlaying_ = !isPlaying_;
      ++stateEpoch_;
      autoplayTimerMs_ = 0;
    }

    if ((pressed & (1u << kPinB)) != 0u) {
      randomizeParams();
      autoplayTimerMs_ = 0;
    }

    if ((pressed & (1u << kPinX)) != 0u) {
      autoplay_ = !autoplay_;
      ++stateEpoch_;
      autoplayTimerMs_ = 0;
    }

    if (keyShortEdge) {
      cycleEffect(+1);
      autoplayTimerMs_ = 0;
    }

    if (clickEdge) {
      resetCurrentParams();
      zoom_ = kZoomDefault;
      if (!advancedParamMode_) {
        selectedParam_ = speedParamIndex(effect_);
      }
      ++reinitEpoch_;
      ++stateEpoch_;
      autoplayTimerMs_ = 0;
    }

    if (startTapEdge) {
      toggleAdvancedParamMode();
      rightAxisXDir_ = 0;
      rightAxisYDir_ = 0;
      autoplayTimerMs_ = 0;
    }

    // Prevent held stick deflection during suite/app transitions from advancing effects/params.
    if (latchedAxisUntilNeutral_) {
      const bool padCentered = !rawPad.online || (std::fabs(rawPad.vx) <= kAxisThreshold &&
                                                  std::fabs(rawPad.vy) <= kAxisThreshold);
      const bool stkCentered = !rawStick.online || (std::fabs(rawStick.vx) <= kAxisThreshold &&
                                                    std::fabs(rawStick.vy) <= kAxisThreshold);
      if (padCentered && stkCentered) {
        latchedAxisUntilNeutral_ = false;
      }
    }
    const bool allowAxes = !suppressChord && !latchedAxisUntilNeutral_;

    // Left Stick (0x50 pad): L/R cycles Effect, U/D cycles Algorithm.
    if (rawPad.online && allowAxes) {
      const int dirX = (rawPad.vx > kAxisThreshold) ? 1 : ((rawPad.vx < -kAxisThreshold) ? -1 : 0);
      if (dirX == 0) {
        leftAxisXDir_ = 0;
      } else if (dirX != leftAxisXDir_ || int32_t(nowMs - leftXRepeatAtMs_) >= 0) {
        cycleEffect(dirX);
        leftAxisXDir_ = dirX;
        leftXRepeatAtMs_ = nowMs + kAxisRepeatMs;
        autoplayTimerMs_ = 0;
      }

      // vy > 0 is Up (previous algorithm), vy < 0 is Down (next algorithm).
      const int dirY = (rawPad.vy > kAxisThreshold) ? -1 : ((rawPad.vy < -kAxisThreshold) ? 1 : 0);
      if (dirY == 0) {
        leftAxisYDir_ = 0;
      } else if (dirY != leftAxisYDir_ || int32_t(nowMs - leftYRepeatAtMs_) >= 0) {
        cycleAlgorithm(dirY);
        leftAxisYDir_ = dirY;
        leftYRepeatAtMs_ = nowMs + kAxisRepeatMs;
        autoplayTimerMs_ = 0;
      }
    }

    // Right Stick (0x20 Qwiic Joystick):
    // Default mode: L/R adjusts speed (Noise: Flicker), U/D adjusts pre-dither zoom (1x..4x).
    // Advanced mode (START tap): U/D selects any original param, L/R adjusts value.
    if (rawStick.online && allowAxes) {
      if (advancedParamMode_) {
        const uint8_t pCount = effectDescriptor(effect_).paramCount;
        const int selDir = (rawStick.vy > kAxisThreshold) ? -1 : ((rawStick.vy < -kAxisThreshold) ? 1 : 0);
        if (selDir == 0) {
          rightAxisYDir_ = 0;
        } else if (selDir != rightAxisYDir_ || int32_t(nowMs - rightYRepeatAtMs_) >= 0) {
          if (pCount > 0) {
            selectedParam_ = uint8_t((int(selectedParam_) + selDir + int(pCount)) % int(pCount));
          }
          rightAxisYDir_ = selDir;
          rightYRepeatAtMs_ = nowMs + kMenuRepeatMs;
          ++stateEpoch_;
          autoplayTimerMs_ = 0;
        }
      } else {
        // U/D zooms centered grayscale viewport BEFORE dithering: Up = zoom in, Down = zoom out.
        const int zoomDir = (rawStick.vy > kAxisThreshold) ? 1 : ((rawStick.vy < -kAxisThreshold) ? -1 : 0);
        if (zoomDir == 0) {
          rightAxisYDir_ = 0;
        } else if (zoomDir != rightAxisYDir_ || int32_t(nowMs - rightYRepeatAtMs_) >= 0) {
          const float rawNext = zoom_ + float(zoomDir) * kZoomStep;
          const float quantized = float(std::lround(double(rawNext) * 4.0)) * 0.25f;
          const float nextZoom = std::max(kZoomMin, std::min(kZoomMax, quantized));
          if (std::fabs(nextZoom - zoom_) > 1e-5f) {
            zoom_ = nextZoom;
            ++stateEpoch_;
          }
          rightAxisYDir_ = zoomDir;
          rightYRepeatAtMs_ = nowMs + kParamAdjustRepeatMs;
          autoplayTimerMs_ = 0;
        }
      }

      const uint8_t editIdx = advancedParamMode_ ? selectedParam_ : speedParamIndex(effect_);
      const int adjDir = (rawStick.vx > kAxisThreshold) ? 1 : ((rawStick.vx < -kAxisThreshold) ? -1 : 0);
      if (adjDir == 0) {
        rightAxisXDir_ = 0;
      } else {
        const bool fresh = (adjDir != rightAxisXDir_);
        if (fresh) {
          rightXHeldSinceMs_ = nowMs;
        }
        if (fresh || int32_t(nowMs - rightXRepeatAtMs_) >= 0) {
          const auto& pd = effectDescriptor(effect_).params[editIdx];
          const int range = pd.maxVal - pd.minVal;
          const bool accel = !fresh && (range >= 50) &&
                             (uint32_t(nowMs - rightXHeldSinceMs_) >= kParamAccelAfterMs);
          const int step = accel ? 4 : 1;
          const int nextVal = std::max(pd.minVal, std::min(pd.maxVal, params_[editIdx] + adjDir * step));
          if (params_[editIdx] != nextVal) {
            params_[editIdx] = nextVal;
            ++stateEpoch_;
          }
          selectedParam_ = editIdx;
          rightAxisXDir_ = adjDir;
          rightXRepeatAtMs_ = nowMs + kParamAdjustRepeatMs;
          autoplayTimerMs_ = 0;
        }
      }
    }

    // Optional Autoplay (default OFF): advances effect/algorithm cleanly when idle.
    if (autoplay_ && isPlaying_) {
      autoplayTimerMs_ += std::min<uint32_t>(dtPoll, kMaxStepMs);
      if (autoplayTimerMs_ >= kAutoplayEffectMs) {
        autoplayTimerMs_ = 0;
        ++autoplayStepCount_;
        cycleEffect(+1);
        if ((autoplayStepCount_ % 2u) == 0u) {
          cycleAlgorithm(+1);
        }
      }
    }
  }

  // Convenience overload for single-threaded host tests & previews that immediately syncs `engine`.
  void onInputPoll(uint32_t nowMs,
                   const StickSample& rawStick,
                   const PadEvents& rawPad,
                   bool keyPhysicalDown,
                   DitherEngine& engine) {
    onInputPoll(nowMs, rawStick, rawPad, keyPhysicalDown);
    GallerySnapshot snap;
    takeSnapshot(nowMs, snap);
    syncEngine(snap, engine, &inlineSyncEffectEpoch_, &inlineSyncReinitEpoch_);
  }

  bool shouldRunDisplay(uint32_t nowMs) const {
    return cadence_.isDue(nowMs);
  }

  uint32_t nextDisplayDeadlineMs() const { return cadence_.nextDeadlineMs; }

  void takeSnapshot(uint32_t snapNowMs, GallerySnapshot& out) {
    out.effect = effect_;
    out.algorithm = algorithm_;
    for (int i = 0; i < 3; ++i) out.params[i] = params_[i];
    out.selectedParam = advancedParamMode_ ? selectedParam_ : speedParamIndex(effect_);
    out.isPlaying = isPlaying_;
    out.autoplay = autoplay_;
    out.overlayVisible = overlayVisible_;
    out.menuOpen = menuOpen_;
    out.menuPage = menuPage_;
    out.menuCursor = menuCursor_;
    out.chordHolding = chordArming_;
    out.chordProgress = chordArming_
                            ? std::min(1.0f, float(uint32_t(snapNowMs - chordStartMs_)) / float(kMenuChordHoldMs))
                            : 0.0f;
    out.stickOnline = stickOnline_;
    out.padOnline = padOnline_;
    out.effectEpoch = effectEpoch_;
    out.reinitEpoch = reinitEpoch_;
    out.stateEpoch = stateEpoch_;
    out.fps = fps_;
    out.zoom = zoom_;
    out.advancedParamMode = advancedParamMode_;
    syncSnapshotToRender(out);

    cadence_.beginFrame(snapNowMs);
  }

  void completeDisplayFrame(uint32_t doneMs,
                            bool transferred,
                            const GallerySnapshot* completedSnap = nullptr,
                            uint32_t renderUs = 0,
                            uint32_t packSendUs = 0) {
    cadence_.completeFrame(doneMs);

    ++frames_;
    lastRenderUs_ = renderUs;
    if (renderUs > maxRenderUs_) maxRenderUs_ = renderUs;
    lastPackSendUs_ = packSendUs;
    if (packSendUs > maxPackSendUs_) maxPackSendUs_ = packSendUs;
    if (completedSnap) {
      completedEffect_ = completedSnap->effect;
      completedAlgo_ = completedSnap->algorithm;
      completedEffectEpoch_ = completedSnap->effectEpoch;
      completedStateEpoch_ = completedSnap->stateEpoch;
    }

    if (transferred) {
      ++transfers_;
      ++fpsWindowTransfers_;
    } else {
      ++skipped_;
    }

    const uint32_t fpsElapsed = uint32_t(doneMs - fpsWindowStartMs_);
    if (fpsElapsed >= 1000u) {
      fps_ = (fpsWindowTransfers_ * 1000u + fpsElapsed / 2u) / fpsElapsed;
      fpsWindowStartMs_ = doneMs;
      fpsWindowTransfers_ = 0;
    } else if (transfers_ > 0 && fps_ == 0 && fpsElapsed >= 200u) {
      fps_ = (fpsWindowTransfers_ * 1000u + fpsElapsed / 2u) / fpsElapsed;
    }
  }

  // Synchronizes display-task-owned DitherEngine with a snapshot safely outside stateMutex.
  static void syncEngine(const GallerySnapshot& snap,
                         DitherEngine& engine,
                         uint32_t* lastEffectEpoch = nullptr,
                         uint32_t* lastReinitEpoch = nullptr) {
    if (!engine.valid()) return;
    const bool effectChanged = (engine.effect() != snap.effect) ||
                               (lastEffectEpoch && *lastEffectEpoch != snap.effectEpoch);
    const bool reinitChanged = (lastReinitEpoch && *lastReinitEpoch != snap.reinitEpoch);
    if (effectChanged) {
      engine.selectEffect(snap.effect, false, false);
    }
    const uint8_t pCount = effectDescriptor(snap.effect).paramCount;
    bool paramChanged = false;
    for (uint8_t i = 0; i < pCount; ++i) {
      if (engine.getParam(i) != snap.params[i]) {
        engine.setParam(i, snap.params[i]);
        paramChanged = true;
      }
    }
    if (effectChanged || reinitChanged) {
      engine.effects().initEffectState();
    } else if (paramChanged && !snap.isPlaying &&
               (snap.effect == EffectId::Ocean || snap.effect == EffectId::Plasma ||
                snap.effect == EffectId::Spiral)) {
      engine.effects().stepExact(0);
    }
    engine.selectAlgorithm(snap.algorithm);
    engine.setZoom(snap.zoom);
    if (snap.isPlaying) {
      engine.play();
    } else {
      engine.pause();
    }
    if (lastEffectEpoch) *lastEffectEpoch = snap.effectEpoch;
    if (lastReinitEpoch) *lastReinitEpoch = snap.reinitEpoch;
  }

 private:
  uint32_t rng_ = 0xD174E201u;
  EffectId effect_ = EffectId::Plasma;
  AlgorithmId algorithm_ = AlgorithmId::Bayer4;
  int params_[3] = {5, 10, 0};
  uint8_t selectedParam_ = 0;
  float zoom_ = kZoomDefault;
  bool advancedParamMode_ = false;
  bool isPlaying_ = true;
  bool autoplay_ = false;
  bool overlayVisible_ = true;
  bool menuOpen_ = false;
  MenuPage menuPage_ = MenuPage::Root;
  uint8_t menuCursor_ = 0;

  uint32_t effectEpoch_ = 1;
  uint32_t reinitEpoch_ = 1;
  uint32_t stateEpoch_ = 1;
  uint32_t inlineSyncEffectEpoch_ = 0;
  uint32_t inlineSyncReinitEpoch_ = 0;
  bool suiteHosted_ = false;
  uint8_t suiteAppCount_ = 0;
  int8_t suiteSelfIndex_ = -1;
  const char* suiteAppNames_[4] = {nullptr, nullptr, nullptr, nullptr};
  int pendingSuiteAppSwitch_ = -1;
  bool latchedAxisUntilNeutral_ = false;

  uint32_t latchedPadMask_ = 0;
  bool latchedStickClick_ = false;
  uint32_t prevPadDown_ = 0;
  bool prevStickClick_ = false;

  bool chordArming_ = false;
  bool chordTriggered_ = false;
  bool chordBlocked_ = false;
  uint32_t chordStartMs_ = 0;
  bool soloStartPending_ = false;
  uint32_t soloStartPendingAtMs_ = 0;

  bool keyRawLast_ = false;
  bool keyStable_ = false;
  uint32_t keyDebounceAtMs_ = 0;
  uint32_t keyPressedAtMs_ = 0;
  bool keyHoldFired_ = false;
  bool keyLatched_ = false;

  int leftAxisXDir_ = 0;
  int leftAxisYDir_ = 0;
  int rightAxisXDir_ = 0;
  int rightAxisYDir_ = 0;
  uint32_t leftXRepeatAtMs_ = 0;
  uint32_t leftYRepeatAtMs_ = 0;
  uint32_t rightXRepeatAtMs_ = 0;
  uint32_t rightXHeldSinceMs_ = 0;
  uint32_t rightYRepeatAtMs_ = 0;
  int menuAxisDir_ = 0;
  uint32_t menuAxisRepeatAtMs_ = 0;

  uint32_t autoplayTimerMs_ = 0;
  uint32_t autoplayStepCount_ = 0;
  uint32_t lastInputTickMs_ = 0;
  bool hasInputTick_ = false;

  bool stickOnline_ = false;
  bool padOnline_ = false;
  DisplayCadenceTracker cadence_{};
  uint32_t fpsWindowStartMs_ = 0;
  uint32_t fpsWindowTransfers_ = 0;
  uint32_t fps_ = 0;
  uint32_t transfers_ = 0;
  uint32_t skipped_ = 0;
  uint32_t frames_ = 0;
  uint32_t lastRenderUs_ = 0;
  uint32_t maxRenderUs_ = 0;
  uint32_t lastPackSendUs_ = 0;
  uint32_t maxPackSendUs_ = 0;
  EffectId completedEffect_ = EffectId::Plasma;
  AlgorithmId completedAlgo_ = AlgorithmId::Bayer4;
  uint32_t completedEffectEpoch_ = 0;
  uint32_t completedStateEpoch_ = 0;

  void resetCurrentParams() {
    const auto& desc = effectDescriptor(effect_);
    for (uint8_t i = 0; i < 3; ++i) {
      params_[i] = (i < desc.paramCount) ? desc.params[i].defaultVal : 0;
    }
  }

  void randomizeParams() {
    const auto& desc = effectDescriptor(effect_);
    for (uint8_t i = 0; i < desc.paramCount; ++i) {
      const auto& pd = desc.params[i];
      const int range = pd.maxVal - pd.minVal;
      const int v = pd.minVal + int(std::floor(nextRand01(rng_) * double(range + 1)));
      params_[i] = std::max(pd.minVal, std::min(pd.maxVal, v));
    }
    if (!isPlaying_) isPlaying_ = true;
    ++reinitEpoch_;
    ++stateEpoch_;
  }

  void cycleEffect(int delta) {
    const int n = int(EffectId::Count);
    effect_ = EffectId((int(effect_) + delta % n + n) % n);
    resetCurrentParams();
    selectedParam_ = 0;
    ++effectEpoch_;
    ++stateEpoch_;
  }

  void cycleAlgorithm(int delta) {
    const int n = int(AlgorithmId::Count);
    algorithm_ = AlgorithmId((int(algorithm_) + delta % n + n) % n);
    ++stateEpoch_;
  }

  void stepKeyButton(uint32_t nowMs, bool rawDown, bool& shortOut, bool& holdOut) {
    shortOut = false;
    holdOut = false;
    if (rawDown != keyRawLast_) {
      keyRawLast_ = rawDown;
      keyDebounceAtMs_ = nowMs;
    }
    if (uint32_t(nowMs - keyDebounceAtMs_) < kKeyDebounceMs) {
      return;
    }
    if (rawDown != keyStable_) {
      keyStable_ = rawDown;
      if (keyStable_) {
        if (!keyLatched_) {
          keyPressedAtMs_ = nowMs;
          keyHoldFired_ = false;
        }
      } else {
        if (!keyLatched_ && !keyHoldFired_) {
          shortOut = true;
        }
        keyLatched_ = false;
        keyHoldFired_ = false;
      }
    } else if (!keyStable_) {
      keyLatched_ = false;
    } else if (keyStable_ && !keyLatched_ && !keyHoldFired_) {
      if (uint32_t(nowMs - keyPressedAtMs_) >= kKeyHoldMs) {
        keyHoldFired_ = true;
        holdOut = true;
      }
    }
  }

  void openMenu(uint32_t rawDown, bool rawStickDown) {
    latchedPadMask_ |= rawDown;
    latchedStickClick_ |= rawStickDown;
    menuOpen_ = true;
    menuPage_ = MenuPage::Root;
    menuCursor_ = 0;
    menuAxisDir_ = 0;
    // Restoring overlays when entering Menu guarantees status bar visibility in standalone mode.
    if (!suiteHosted_) {
      overlayVisible_ = true;
    }
  }

  void toggleMenuFromChord(uint32_t rawDown, bool rawStickDown) {
    if (menuOpen_) {
      latchedPadMask_ |= rawDown;
      latchedStickClick_ |= rawStickDown;
      menuOpen_ = false;
      menuPage_ = MenuPage::Root;
    } else {
      openMenu(rawDown, rawStickDown);
    }
  }

  uint8_t pageItemCount(MenuPage p) const {
    switch (p) {
      case MenuPage::Root: return 7;
      case MenuPage::Apps: return (suiteAppCount_ > 0) ? uint8_t(suiteAppCount_ + 1) : 2;
      case MenuPage::Display: return 3;
      default: return 1;
    }
  }

  void stepMenuInput(uint32_t nowMs,
                     const StickSample& rawStick,
                     const PadEvents& rawPad,
                     uint32_t pressed,
                     bool clickEdge,
                     bool keyShortEdge,
                     bool keyHoldEdge,
                     uint32_t rawDown,
                     bool rawStickDown) {
    float vy = 0.0f;
    if (rawPad.online && std::fabs(rawPad.vy) > std::fabs(vy)) vy = rawPad.vy;
    if (rawStick.online && std::fabs(rawStick.vy) > std::fabs(vy)) vy = rawStick.vy;

    const uint8_t count = pageItemCount(menuPage_);
    const int dir = (vy > kAxisThreshold) ? -1 : ((vy < -kAxisThreshold) ? 1 : 0);
    if (dir == 0) {
      menuAxisDir_ = 0;
    } else if (dir != menuAxisDir_ || int32_t(nowMs - menuAxisRepeatAtMs_) >= 0) {
      menuCursor_ = uint8_t((int(menuCursor_) + dir + int(count)) % int(count));
      menuAxisDir_ = dir;
      menuAxisRepeatAtMs_ = nowMs + kMenuRepeatMs;
    }

    if (keyShortEdge) {
      menuCursor_ = uint8_t((int(menuCursor_) + 1) % int(count));
    }

    if ((pressed & (1u << kPinB)) != 0u) {
      if (menuPage_ == MenuPage::Root) {
        latchedPadMask_ |= rawDown;
        latchedStickClick_ |= rawStickDown;
        menuOpen_ = false;
      } else {
        const uint8_t prevItem = uint8_t(menuPage_);
        menuPage_ = MenuPage::Root;
        menuCursor_ = prevItem;
      }
      return;
    }

    const bool activate =
        ((pressed & ((1u << kPinA) | (1u << kPinStart))) != 0u) || clickEdge || keyHoldEdge;
    if (!activate) return;

    if (menuPage_ == MenuPage::Root) {
      switch (menuCursor_) {
        case 0:  // Return to play
          latchedPadMask_ |= rawDown;
          latchedStickClick_ |= rawStickDown;
          menuOpen_ = false;
          break;
        case 1: menuPage_ = MenuPage::Apps; menuCursor_ = 0; break;
        case 2: menuPage_ = MenuPage::Personality; menuCursor_ = 0; break;
        case 3: menuPage_ = MenuPage::Sound; menuCursor_ = 0; break;
        case 4: menuPage_ = MenuPage::Display; menuCursor_ = 0; break;
        case 5: menuPage_ = MenuPage::Controls; menuCursor_ = 0; break;
        case 6: menuPage_ = MenuPage::About; menuCursor_ = 0; break;
        default: break;
      }
      return;
    }

    if (menuPage_ == MenuPage::Display) {
      if (menuCursor_ == 0) {
        overlayVisible_ = !overlayVisible_;
        if (!overlayVisible_) {
          latchedPadMask_ |= rawDown;
          latchedStickClick_ |= rawStickDown;
          menuOpen_ = false;
          menuPage_ = MenuPage::Root;
        }
      } else if (menuCursor_ == 1) {
        autoplay_ = !autoplay_;
        autoplayTimerMs_ = 0;
      } else {
        menuPage_ = MenuPage::Root;
        menuCursor_ = 4;
      }
      return;
    }

    if (menuPage_ == MenuPage::Apps) {
      if (suiteAppCount_ > 0) {
        if (menuCursor_ < suiteAppCount_) {
          latchedPadMask_ |= rawDown;
          latchedStickClick_ |= rawStickDown;
          menuOpen_ = false;
          menuPage_ = MenuPage::Root;
          if (int(menuCursor_) != int(suiteSelfIndex_)) {
            pendingSuiteAppSwitch_ = int(menuCursor_);
          }
        } else {
          menuPage_ = MenuPage::Root;
          menuCursor_ = 1;
        }
      } else {
        if (menuCursor_ == 0) {
          latchedPadMask_ |= rawDown;
          latchedStickClick_ |= rawStickDown;
          menuOpen_ = false;
          menuPage_ = MenuPage::Root;
        } else {
          menuPage_ = MenuPage::Root;
          menuCursor_ = 1;
        }
      }
      return;
    }

    // Personality, Sound, Controls, About: single Back entry.
    const uint8_t backCursor = uint8_t(menuPage_);
    menuPage_ = MenuPage::Root;
    menuCursor_ = backCursor;
  }
};

// Renders Common Menu dialog card cleanly inside 400x300 DisplayFrame.
inline void renderCommonMenu(const GallerySnapshot& snap, DisplayFrame& out) {
  using namespace ui_detail;
  constexpr int bx = 8;
  constexpr int by = 22;
  constexpr int bw = 384;
  constexpr int bh = 272;
  drawCardBox(out, bx, by, bw, bh);

  auto drawMenuRow = [&](int rowY, const char* label, bool selected) {
    if (selected) {
      fillRect(out, bx + 10, rowY - 3, bw - 20, 21, false);
      drawTextRaw(out, bx + 18, rowY, ">", true, 3);
      drawTextRaw(out, bx + 36, rowY, label, true, 3);
    } else {
      drawTextRaw(out, bx + 36, rowY, label, false, 3);
    }
  };

  if (snap.menuPage == MenuPage::Root) {
    drawTextRaw(out, bx + 16, by + 6, "COMMON MENU", false, 4);
    fillRect(out, bx + 12, by + 29, bw - 24, 1, false);
    for (uint8_t i = 0; i < 7; ++i) {
      drawMenuRow(by + 35 + int(i) * 26, opentoy_tiny_ui::rootEntryLabel(i), snap.menuCursor == i);
    }
    drawTextRaw(out, bx + 16, by + bh - 26, "U/D:MOVE A:OK B:PLAY", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Apps) {
    drawTextRaw(out, bx + 16, by + 6, "APPS", false, 4);
    fillRect(out, bx + 12, by + 29, bw - 24, 1, false);
    if (snap.suiteAppCount > 0) {
      for (uint8_t i = 0; i < snap.suiteAppCount; ++i) {
        char rowLbl[40];
        const char* nm = snap.suiteAppNames[i] ? snap.suiteAppNames[i] : "APP";
        if (int(i) == int(snap.suiteSelfIndex)) {
          std::snprintf(rowLbl, sizeof(rowLbl), "%s (ACTIVE)", nm);
        } else {
          std::snprintf(rowLbl, sizeof(rowLbl), "%s", nm);
        }
        drawMenuRow(by + 36 + int(i) * 28, rowLbl, snap.menuCursor == i);
      }
      drawMenuRow(by + 206, "BACK", snap.menuCursor == snap.suiteAppCount);
    } else {
      char selfLbl[40];
      std::snprintf(selfLbl, sizeof(selfLbl), "DITHER V%s ACTIVE", version);
      drawMenuRow(by + 36, selfLbl, snap.menuCursor == 0);
      drawTextRaw(out, bx + 18, by + 76, "MORE APPS REQUIRE INSTALLATION.", false, 3);
      drawTextRaw(out, bx + 18, by + 98, "NO UNAVAILABLE APPS SHOWN.", false, 3);
      drawMenuRow(by + 206, "BACK", snap.menuCursor == 1);
    }
    drawTextRaw(out, bx + 16, by + bh - 26, "A:SELECT  B:BACK", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Personality) {
    drawTextRaw(out, bx + 16, by + 6, "PERSONALITY", false, 4);
    fillRect(out, bx + 12, by + 29, bw - 24, 1, false);
    drawTextRaw(out, bx + 18, by + 40, "NOT USED IN GALLERY", false, 3);
    drawTextRaw(out, bx + 18, by + 74, "8 EFFECTS + 9 DITHER ALGORITHMS", false, 3);
    drawTextRaw(out, bx + 18, by + 98, "USE L-STICK IN PLAY TO BROWSE", false, 3);
    drawMenuRow(by + 206, "BACK", true);
    drawTextRaw(out, bx + 16, by + bh - 26, "A/B:BACK", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Sound) {
    drawTextRaw(out, bx + 16, by + 6, "SOUND", false, 4);
    fillRect(out, bx + 12, by + 29, bw - 24, 1, false);
    drawTextRaw(out, bx + 18, by + 40, "AUDIO OFF (QUIET)", false, 3);
    drawTextRaw(out, bx + 18, by + 74, "NO SOUND IN GALLERY", false, 3);
    drawTextRaw(out, bx + 18, by + 98, "NO MICROPHONE RECORDING", false, 3);
    drawMenuRow(by + 206, "BACK", true);
    drawTextRaw(out, bx + 16, by + bh - 26, "A/B:BACK", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Display) {
    drawTextRaw(out, bx + 16, by + 6, "DISPLAY", false, 4);
    fillRect(out, bx + 12, by + 29, bw - 24, 1, false);
    drawMenuRow(by + 38,
                snap.overlayVisible ? "PERFORMANCE (HIDE HUD)" : "SHOW OVERLAYS",
                snap.menuCursor == 0);
    drawMenuRow(by + 68,
                snap.autoplay ? "AUTOPLAY: ON" : "AUTOPLAY: OFF",
                snap.menuCursor == 1);
    drawTextRaw(out, bx + 18, by + 106, "400X300 REFLECTIVE MONO", false, 3);
    drawTextRaw(out, bx + 18, by + 128, "NO BACKLIGHT", false, 3);
    drawTextRaw(out, bx + 18, by + 150, "RESTORE HUD: Y OR SEL+STR 0.8S", false, 3);
    drawMenuRow(by + 206, "BACK", snap.menuCursor == 2);
    drawTextRaw(out, bx + 16, by + bh - 26, "A:TOGGLE  B:BACK", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Controls) {
    drawTextRaw(out, bx + 16, by + 6, "CONTROLS HELP", false, 4);
    fillRect(out, bx + 12, by + 29, bw - 24, 1, false);
    drawTextRaw(out, bx + 18, by + 36, "L L/R:8 EFFECTS U/D:9 DITHERS", false, 3);
    drawTextRaw(out, bx + 18, by + 56, "R L/R:SPEED / NOISE:FLICKER", false, 3);
    drawTextRaw(out, bx + 18, by + 76, "R U/D:ZOOM 1.0X..4.0X", false, 3);
    drawTextRaw(out, bx + 18, by + 96, "START:ADVANCED PARAMS", false, 3);
    drawTextRaw(out, bx + 18, by + 116, "R-CLICK:RESET PARAMS + ZOOM", false, 3);
    drawTextRaw(out, bx + 18, by + 136, "A:PLAY B:RANDOM X:AUTOPLAY", false, 3);
    drawTextRaw(out, bx + 18, by + 156, "Y:HUD  KEY:NEXT EFFECT", false, 3);
    drawTextRaw(out, bx + 18, by + 176,
                snap.suiteHosted ? "SEL:MENU SEL+STR 0.8S:SUITE"
                                 : "HOLD SEL+STR 0.8S:MENU",
                false, 3);
    drawMenuRow(by + 208, "BACK", true);
    drawTextRaw(out, bx + 16, by + bh - 26, "A/B:BACK", false, 3);
    return;
  }

  // MenuPage::About
  drawTextRaw(out, bx + 16, by + 6, "ABOUT", false, 4);
  fillRect(out, bx + 12, by + 29, bw - 24, 1, false);
  char verHdr[48];
  std::snprintf(verHdr, sizeof(verHdr), "DITHER GALLERY V%s (%s)", version, created);
  drawTextRaw(out, bx + 18, by + 35, verHdr, false, 2);
  drawTextRaw(out, bx + 18, by + 55, "ORIGIN: OLED DITHER BROWSER", false, 3);
  drawTextRaw(out, bx + 18, by + 75, "YURY GITMAN / FEBRUARY 2026", false, 3);
  drawTextRaw(out, bx + 18, by + 95, "OCEAN PLASMA NOISE RAIN", false, 3);
  drawTextRaw(out, bx + 18, by + 115, "STARS SPIRAL LIFE WAVE", false, 3);
  drawTextRaw(out, bx + 18, by + 135, "BAYER2/4/8 FLOYD ATKINSON", false, 3);
  drawTextRaw(out, bx + 18, by + 155, "STOCH BLUENOISE HALFTONE THR", false, 3);
  drawTextRaw(out, bx + 18, by + 175, "WAVESHARE RLCD 4.2", false, 3);
  char batLine[48];
  const char* batVal = snap.batteryVoltageText[0] ? snap.batteryVoltageText : "--";
  std::snprintf(batLine, sizeof(batLine), "%s CHARGE/LEVEL UNKNOWN", batVal);
  drawTextRaw(out, bx + 18, by + 195, batLine, false, 3);
  drawMenuRow(by + 220, "BACK", true);
  drawTextRaw(out, bx + 16, by + bh - 26, "A/B:BACK", false, 3);
}

// Renders full 400x300 dithered canvas + haloed status & HUD overlays (never shrinks scene).
// If `engine` failed buffer allocation, displays a high-contrast error card instead of blank screen.
inline void renderGalleryFrame(const GallerySnapshot& snap,
                               DitherEngine& engine,
                               DisplayFrame& out,
                               uint8_t* binaryScratch = nullptr,
                               uint32_t* outContentHash = nullptr,
                               const ui_detail::PersistentFpsGauge* fpsGauge = nullptr) {
  using namespace ui_detail;
  const char* batVal = snap.batteryVoltageText[0] ? snap.batteryVoltageText : "--";

  if (!engine.valid() || engine.width() != kWidth || engine.height() != kHeight) {
    out.clearWhite();
    if (outContentHash) *outContentHash = 0u;
    drawCardBox(out, 24, 72, 352, 148);
    drawTextRaw(out, 44, 92, "MEM ALLOC FAILED", false, 3);
    drawTextRaw(out, 44, 126, "PSRAM BUFFER UNAVAILABLE FOR 400X300", false, 2);
    drawTextRaw(out, 44, 148, "DITHER BUFFERS. CHECK PSRAM=OPI.", false, 2);
    char hdr[48];
    std::snprintf(hdr, sizeof(hdr), "%s V%s %s", appName, version, created);
    drawHaloText(out, 8, 6, hdr, 2);
    drawBatteryUnknownBadge(out, kWidth - 8, 4, batVal, 3, false);
    if (fpsGauge && fpsGauge->visible) drawPersistentFpsGauge(out, *fpsGauge, false);
    return;
  }

  uint8_t* scratch = binaryScratch ? binaryScratch : engine.binaryScratch();
  if (!scratch) {
    out.clearWhite();
    if (outContentHash) *outContentHash = 0u;
    drawCardBox(out, 24, 72, 352, 148);
    drawTextRaw(out, 44, 96, "SCRATCH ALLOC FAILED", false, 3);
    if (fpsGauge && fpsGauge->visible) drawPersistentFpsGauge(out, *fpsGauge, false);
    return;
  }
  engine.renderBinary(scratch);
  for (int y = 0; y < kHeight; ++y) {
    const uint8_t* sRow = scratch + size_t(y) * size_t(kWidth);
    uint8_t* dstRow = out.bytes + size_t(y) * DisplayFrame::kBytesPerRow;
    for (size_t bx = 0; bx < DisplayFrame::kBytesPerRow; ++bx) {
      const uint8_t* s = sRow + bx * 8u;
      dstRow[bx] = uint8_t(((s[0] != 0) << 0) | ((s[1] != 0) << 1) | ((s[2] != 0) << 2) |
                           ((s[3] != 0) << 3) | ((s[4] != 0) << 4) | ((s[5] != 0) << 5) |
                           ((s[6] != 0) << 6) | ((s[7] != 0) << 7));
    }
  }
  if (snap.menuOpen) {
    renderCommonMenu(snap, out);
  }
  if (outContentHash) {
    *outContentHash = out.fnv1aHash();
  }

  if (snap.overlayVisible) {
    char topLeft[48];
    std::snprintf(topLeft, sizeof(topLeft), "%s V%s %s", appName, version, created);
    drawHaloText(out, 8, 6, topLeft, 2);
    drawBatteryUnknownBadge(out, kWidth - 8, 4, batVal, 3, false);

    if (!snap.menuOpen) {
      const auto& ed = effectDescriptor(snap.effect);
      const auto& ad = algorithmDescriptor(snap.algorithm);

      char row1[64];
      std::snprintf(row1, sizeof(row1), "%s/%s %.2fX",
                    ed.shortName, ad.shortName, double(snap.zoom));
      drawHaloText(out, 8, 236, row1, 3);

      char row2[64];
      if (snap.advancedParamMode) {
        const uint8_t pIdx = (snap.selectedParam < ed.paramCount) ? snap.selectedParam : 0;
        const auto& pd = ed.params[pIdx];
        std::snprintf(row2, sizeof(row2), "%s:%d [%d..%d]",
                      pd.label, snap.params[pIdx], pd.minVal, pd.maxVal);
      } else {
        const uint8_t sIdx = speedParamIndex(snap.effect);
        const auto& spd = ed.params[sIdx];
        std::snprintf(row2, sizeof(row2), "%s:%d STR:PAR %s%s",
                      spd.label, snap.params[sIdx], snap.isPlaying ? "PLAY" : "PAUSE",
                      snap.autoplay ? " AUT" : "");
      }
      drawHaloText(out, 8, 256, row2, 3);
      drawHaloText(out, 8, 278,
                   snap.advancedParamMode ? "U/D:PRM L/R:VAL STR"
                                          : "A:PLY B:RND X:AUT Y", 3);
    }
  }

  if (snap.chordHolding && snap.chordProgress > 0.0f) {
    const int barW = 120;
    const int bx = (kWidth - barW) / 2;
    const int fillW = std::max(4, std::min(barW - 4, int(float(barW - 4) * snap.chordProgress)));
    fillRect(out, bx - 2, 22, barW + 4, 16, true);
    drawRectOutline(out, bx, 24, barW, 12, false, 1);
    fillRect(out, bx + 2, 26, fillW, 8, false);
  }

  if (fpsGauge && fpsGauge->visible) {
    drawPersistentFpsGauge(out, *fpsGauge, false);
  }
}

}  // namespace dither_gallery
