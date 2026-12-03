// SPDX-License-Identifier: MIT
#pragma once

#include "VibesEngine.h"
#include "VibesMetadata.h"

#if __has_include("DitherGalleryUI.h")
#include "DitherGalleryUI.h"
#elif __has_include("../dg/DitherGalleryUI.h")
#include "../dg/DitherGalleryUI.h"
#elif __has_include("dg/DitherGalleryUI.h")
#include "dg/DitherGalleryUI.h"
#else
#include "../../dither-gallery/engine/DitherGalleryUI.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace vibes_app {

struct InfoPageText {
  enum : int {
    kMaxRows = 14,
    kMaxCols = 64,
  };
  char lines[kMaxRows][kMaxCols + 1]{};
  int lineCount = 0;
};

namespace detail {

inline size_t utf8CharBytes(const std::string& text, size_t idx) {
  if (idx >= text.size()) return 0;
  const unsigned char lead = static_cast<unsigned char>(text[idx]);
  size_t len = 1;
  if ((lead & 0xE0u) == 0xC0u) len = 2;
  else if ((lead & 0xF0u) == 0xE0u) len = 3;
  else if ((lead & 0xF8u) == 0xF0u) len = 4;
  return (idx + len <= text.size()) ? len : (text.size() - idx);
}

inline void appendWrappedParagraph(const std::string& text,
                                   int maxCols,
                                   std::vector<std::string>& outLines) {
  const int cols = std::max(12, std::min<int>(InfoPageText::kMaxCols, maxCols));
  size_t pos = 0;
  while (pos < text.size()) {
    while (pos < text.size() && text[pos] == ' ') ++pos;
    if (pos >= text.size()) break;
    size_t i = pos;
    int colCount = 0;
    size_t lastSpace = std::string::npos;
    while (i < text.size() && colCount < cols) {
      const size_t charLen = utf8CharBytes(text, i);
      if ((i + charLen - pos) > size_t(InfoPageText::kMaxCols)) break;
      if (charLen == 1 && text[i] == ' ') lastSpace = i;
      i += charLen;
      ++colCount;
    }
    if (i >= text.size()) {
      outLines.push_back(text.substr(pos));
      break;
    }
    if (lastSpace != std::string::npos && lastSpace > pos) {
      outLines.push_back(text.substr(pos, lastSpace - pos));
      pos = lastSpace + 1;
    } else {
      // Long token (e.g., URL): split cleanly at UTF-8 codepoint boundary without losing chars.
      if (i <= pos) i = pos + utf8CharBytes(text, pos);
      outLines.push_back(text.substr(pos, i - pos));
      pos = i;
    }
  }
}

inline const uint8_t* glyph3x5Vibes(char c) {
  static const uint8_t kUnderscore[5] = {0, 0, 0, 0, 7};
  static const uint8_t kQuestion[5] = {7, 1, 2, 0, 2};
  static const uint8_t kEqual[5] = {0, 7, 0, 7, 0};
  static const uint8_t kHash[5] = {5, 7, 5, 7, 5};
  static const uint8_t kAmp[5] = {2, 5, 2, 5, 3};
  static const uint8_t kTilde[5] = {0, 5, 2, 0, 0};
  switch (c) {
    case '_': return kUnderscore;
    case '?': return kQuestion;
    case '=': return kEqual;
    case '#': return kHash;
    case '&': return kAmp;
    case '~': return kTilde;
    default: return dither_gallery::ui_detail::glyph3x5Ext(c);
  }
}

inline void drawVibesText(dither_gallery::DisplayFrame& frame,
                          int x,
                          int y,
                          const char* text,
                          bool white,
                          int scale = 1) {
  if (!text || scale < 1) return;
  int curX = x;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    const unsigned char u = static_cast<unsigned char>(text[i]);
    char ch = text[i];
    if (u == 0xC3u && text[i + 1] != '\0') {
      const unsigned char u2 = static_cast<unsigned char>(text[i + 1]);
      if (u2 == 0xA9u || u2 == 0x89u || u2 == 0xA8u || u2 == 0xAAu) ch = 'E';
      else if (u2 == 0xB6u || u2 == 0x96u || u2 == 0xB3u) ch = 'O';
      else ch = '?';
      ++i;
    } else if (u == 0xE2u && text[i + 1] != '\0' && text[i + 2] != '\0') {
      const unsigned char u2 = static_cast<unsigned char>(text[i + 1]);
      const unsigned char u3 = static_cast<unsigned char>(text[i + 2]);
      if (u2 == 0x80u && (u3 == 0x98u || u3 == 0x99u)) ch = '\'';
      else if (u2 == 0x80u && (u3 == 0x9Cu || u3 == 0x9Du)) ch = '"';
      else ch = '-';
      i += 2;
    } else if ((u & 0xC0u) == 0x80u) {
      continue;
    }
    const uint8_t* g = glyph3x5Vibes(ch);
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

}  // namespace detail

// Deterministically builds paginated offline attribution & source pages so
// contributor names, roles, teaching caveats, and primary URLs never silently truncate.
inline void buildInfoPages(size_t sceneIdx,
                           size_t algoIdx,
                           int maxCols,
                           int maxRows,
                           std::vector<InfoPageText>& outPages) {
  outPages.clear();
  const auto& meta = catalog::sceneMeta(sceneIdx);
  const auto& kmeta = catalog::kernelMeta(algoIdx);
  const int cols = std::max(12, std::min<int>(InfoPageText::kMaxCols, maxCols));
  const int rows = std::max(3, std::min<int>(InfoPageText::kMaxRows, maxRows));

  std::vector<std::string> lines;
  detail::appendWrappedParagraph(
      std::string("TECH: ") + meta.name + " [" + meta.family + "]", cols, lines);
  detail::appendWrappedParagraph(std::string("MECH: ") + meta.mechanism, cols, lines);
  if (sceneIdx == VibesEngine::kLenticularIndex) {
    detail::appendWrappedParagraph(
        "MODES: 0:SCAN VIEW  1:INTERLACE (STATIC PRINT-PREP)  2:SLIT BARRIER",
        cols,
        lines);
  }
  detail::appendWrappedParagraph(std::string("NOTE: ") + meta.teachingNote, cols, lines);
  detail::appendWrappedParagraph(std::string("HIST: ") + meta.histCredit, cols, lines);
  detail::appendWrappedParagraph(std::string("REF: ") + meta.algoRef, cols, lines);
  detail::appendWrappedParagraph(std::string("IMPL: ") + meta.implLicense, cols, lines);
  detail::appendWrappedParagraph(std::string("VIBES: ") + meta.vibesLink, cols, lines);
  for (uint8_t i = 0; i < meta.sourceCount; ++i) {
    const auto& src = meta.sources[i];
    detail::appendWrappedParagraph(
        std::string("SRC ") + src.shortId + ": " + src.title + " (" + src.role + ")",
        cols,
        lines);
    detail::appendWrappedParagraph(std::string("URL: ") + src.url, cols, lines);
  }
  detail::appendWrappedParagraph(std::string("DITHER: ") + kmeta.name, cols, lines);
  detail::appendWrappedParagraph(std::string("K-MECH: ") + kmeta.mechanism, cols, lines);
  detail::appendWrappedParagraph(std::string("K-HIST: ") + kmeta.histCredit, cols, lines);
  detail::appendWrappedParagraph(std::string("K-REF: ") + kmeta.algoRef, cols, lines);
  detail::appendWrappedParagraph(std::string("K-IMPL: ") + kmeta.implLicense, cols, lines);
  if (kmeta.vibesLink[0] != '\0') {
    detail::appendWrappedParagraph(std::string("K-VIBES: ") + kmeta.vibesLink, cols, lines);
  }
  for (uint8_t i = 0; i < kmeta.sourceCount; ++i) {
    const auto& ksrc = kmeta.sources[i];
    detail::appendWrappedParagraph(
        std::string("K-SRC ") + ksrc.shortId + ": " + ksrc.title + " (" + ksrc.role + ")",
        cols,
        lines);
    detail::appendWrappedParagraph(std::string("K-URL: ") + ksrc.url, cols, lines);
  }

  for (size_t i = 0; i < lines.size(); i += size_t(rows)) {
    InfoPageText pg{};
    for (int r = 0; r < rows && (i + size_t(r)) < lines.size(); ++r) {
      std::snprintf(pg.lines[r], InfoPageText::kMaxCols + 1, "%s", lines[i + size_t(r)].c_str());
      pg.lineCount = r + 1;
    }
    outPages.push_back(pg);
  }
  if (outPages.empty()) {
    InfoPageText pg{};
    std::snprintf(pg.lines[0], InfoPageText::kMaxCols + 1, "%s", meta.name);
    pg.lineCount = 1;
    outPages.push_back(pg);
  }
}

struct VibesSnapshot {
  VibesMode mode = VibesMode::Browse;
  VibesMode returnMode = VibesMode::Live;
  size_t sceneIndex = 0;
  size_t algoIndex = size_t(dither_gallery::AlgorithmId::Bayer4);
  int params[3] = {0, 0, 0};
  uint8_t selectedParam = 0;
  bool isPlaying = true;
  bool autoplay = false;
  bool overlayVisible = true;
  bool menuOpen = false;
  MenuPage menuPage = MenuPage::Root;
  uint8_t menuCursor = 0;
  uint8_t infoPage = 0;
  uint8_t infoPageCount = 1;
  bool chordHolding = false;
  float chordProgress = 0.0f;
  bool stickOnline = false;
  bool padOnline = false;
  uint32_t sceneEpoch = 0;
  uint32_t reinitEpoch = 0;
  uint32_t stateEpoch = 0;
  uint32_t fps = 0;
  bool suiteHosted = false;
  uint8_t suiteAppCount = 0;
  int8_t suiteSelfIndex = -1;
  const char* suiteAppNames[4] = {nullptr, nullptr, nullptr, nullptr};
  char batteryVoltageText[12]{};
};

class VibesApp {
 public:
  static constexpr int kInfoCols = 31;
  static constexpr int kInfoRows = 10;
  static constexpr uint32_t kMenuChordHoldMs = 800;
  static constexpr uint32_t kKeyHoldMs = 800;
  static constexpr uint32_t kKeyDebounceMs = 30;
  static constexpr uint32_t kAxisRepeatMs = 240;
  static constexpr uint32_t kParamAdjustRepeatMs = 150;
  static constexpr uint32_t kParamAccelAfterMs = 600;
  static constexpr uint32_t kAutoplaySceneMs = 8000;
  static constexpr float kCenterStickThreshold = 0.25f;
  static constexpr float kAxisThreshold = 0.45f;

  void reset(uint32_t nowMs, uint32_t seed = 0x561B3501u) {
    rng_ = (seed != 0u) ? seed : 0x561B3501u;
    mode_ = VibesMode::Browse;
    returnFromInfo_ = VibesMode::Live;
    sceneIdx_ = 0;
    algo_ = dither_gallery::AlgorithmId::Bayer4;
    resetCurrentParams();
    selectedParam_ = 0;
    isPlaying_ = true;
    autoplay_ = false;
    overlayVisible_ = true;
    menuOpen_ = false;
    menuPage_ = MenuPage::Root;
    menuCursor_ = 0;
    infoPage_ = 0;
    rebuildInfoPageCount();

    sceneEpoch_ = 1;
    reinitEpoch_ = 1;
    stateEpoch_ = 1;

    latchedPadMask_ = dither_gallery::kPadMask;
    latchedStickClick_ = true;
    prevPadDown_ = 0u;
    prevStickClick_ = false;
    chordArming_ = false;
    chordTriggered_ = false;
    chordBlocked_ = false;
    chordStartMs_ = nowMs;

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
    nextDisplayDeadlineMs_ = nowMs;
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
    completedSceneIdx_ = 0;
    completedAlgoIdx_ = size_t(algo_);
    completedSceneEpoch_ = 0;
    completedStateEpoch_ = 0;
  }

  VibesMode mode() const { return mode_; }
  bool overlayVisible() const { return overlayVisible_; }
  bool menuOpen() const { return menuOpen_; }
  MenuPage menuPage() const { return menuPage_; }
  uint8_t menuCursor() const { return menuCursor_; }
  size_t sceneIndex() const { return sceneIdx_; }
  size_t algorithmIndex() const { return size_t(algo_); }
  uint8_t selectedParam() const { return selectedParam_; }
  bool isPlaying() const { return isPlaying_; }
  bool autoplay() const { return autoplay_; }
  uint8_t infoPage() const { return infoPage_; }
  uint8_t infoPageCount() const { return infoPageCount_; }
  uint32_t fps() const { return fps_; }
  uint32_t frames() const { return frames_; }
  uint32_t transfers() const { return transfers_; }
  uint32_t skipped() const { return skipped_; }
  uint32_t lastRenderUs() const { return lastRenderUs_; }
  uint32_t maxRenderUs() const { return maxRenderUs_; }
  uint32_t lastPackSendUs() const { return lastPackSendUs_; }
  uint32_t maxPackSendUs() const { return maxPackSendUs_; }
  size_t completedSceneIndex() const { return completedSceneIdx_; }
  size_t completedAlgoIndex() const { return completedAlgoIdx_; }
  uint32_t completedSceneEpoch() const { return completedSceneEpoch_; }
  uint32_t completedStateEpoch() const { return completedStateEpoch_; }

  void setOverlayVisible(bool visible) {
    if (overlayVisible_ != visible) {
      overlayVisible_ = visible;
      ++stateEpoch_;
    }
  }
  void toggleOverlay() { setOverlayVisible(!overlayVisible_); }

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
    latchedPadMask_ = dither_gallery::kPadMask;
    latchedStickClick_ = true;
    keyLatched_ = true;
    keyHoldFired_ = false;
    chordArming_ = false;
    chordTriggered_ = false;
    chordBlocked_ = false;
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
  }
  bool consumeSuiteAppSwitch(int& outSlot) {
    if (pendingSuiteAppSwitch_ < 0) return false;
    outSlot = pendingSuiteAppSwitch_;
    pendingSuiteAppSwitch_ = -1;
    return true;
  }

  bool selectSceneIndex(size_t idx) {
    if (idx >= catalog::kSceneCount) return false;
    sceneIdx_ = idx;
    resetCurrentParams();
    selectedParam_ = 0;
    infoPage_ = 0;
    rebuildInfoPageCount();
    ++sceneEpoch_;
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
    return true;
  }

  bool selectAlgorithmIndex(size_t idx) {
    if (idx >= size_t(dither_gallery::AlgorithmId::Count)) return false;
    algo_ = dither_gallery::AlgorithmId(idx);
    infoPage_ = 0;
    rebuildInfoPageCount();
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
    return true;
  }

  bool setParamValue(int idx, int value) {
    const auto& meta = catalog::sceneMeta(sceneIdx_);
    if (idx < 0 || idx >= int(meta.paramCount)) return false;
    const auto& pd = meta.params[idx];
    const int clamped = std::max(pd.minVal, std::min(pd.maxVal, value));
    params_[idx] = clamped;
    selectedParam_ = uint8_t(idx);
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
    return true;
  }

  void adjustSelectedParam(int delta) {
    const auto& meta = catalog::sceneMeta(sceneIdx_);
    if (meta.paramCount == 0) return;
    const uint8_t pIdx = (selectedParam_ < meta.paramCount) ? selectedParam_ : 0;
    setParamValue(int(pIdx), params_[pIdx] + delta);
  }

  void setSelectedParamIndex(uint8_t idx) {
    const auto& meta = catalog::sceneMeta(sceneIdx_);
    if (meta.paramCount == 0) {
      selectedParam_ = 0;
      return;
    }
    selectedParam_ = (idx < meta.paramCount) ? idx : uint8_t(meta.paramCount - 1);
    ++stateEpoch_;
  }

  void setPlaying(bool playing) {
    isPlaying_ = playing;
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
  }
  void togglePlay() { setPlaying(!isPlaying_); }
  void setAutoplay(bool enabled) {
    autoplay_ = enabled;
    ++stateEpoch_;
    autoplayTimerMs_ = 0;
  }
  void randomizeNow() { randomizeParams(); }

  void enterBrowseMode() {
    mode_ = VibesMode::Browse;
    menuOpen_ = false;
    ++stateEpoch_;
  }
  void enterLiveMode() {
    mode_ = VibesMode::Live;
    menuOpen_ = false;
    ++stateEpoch_;
  }
  void enterParameterMode() {
    mode_ = VibesMode::Parameter;
    menuOpen_ = false;
    ++stateEpoch_;
  }
  void openInfo() {
    if (mode_ != VibesMode::Info) {
      returnFromInfo_ = mode_;
    }
    infoPage_ = 0;
    rebuildInfoPageCount();
    mode_ = VibesMode::Info;
    menuOpen_ = false;
    ++stateEpoch_;
  }
  void nextInfoPage() {
    if (infoPageCount_ > 0) {
      infoPage_ = uint8_t((int(infoPage_) + 1) % int(infoPageCount_));
      ++stateEpoch_;
    }
  }
  void prevInfoPage() {
    if (infoPageCount_ > 0) {
      infoPage_ = uint8_t((int(infoPage_) + int(infoPageCount_) - 1) % int(infoPageCount_));
      ++stateEpoch_;
    }
  }
  bool setInfoPageIndex(int page) {
    if (page < 0 || page >= int(infoPageCount_)) return false;
    infoPage_ = uint8_t(page);
    ++stateEpoch_;
    return true;
  }
  static const char* modeLabel(VibesMode m) {
    switch (m) {
      case VibesMode::Browse: return "browse";
      case VibesMode::Live: return "live";
      case VibesMode::Parameter: return "param";
      case VibesMode::Info: return "info";
    }
    return "browse";
  }
  void returnBack() {
    if (menuOpen_) {
      closeMenu();
      return;
    }
    if (mode_ == VibesMode::Info) {
      mode_ = returnFromInfo_;
    } else if (mode_ == VibesMode::Parameter) {
      mode_ = VibesMode::Live;
    } else if (mode_ == VibesMode::Live) {
      mode_ = VibesMode::Browse;
    }
    ++stateEpoch_;
  }

  void openMenuPage(MenuPage p) {
    menuOpen_ = true;
    menuPage_ = p;
    menuCursor_ = 0;
    if (!suiteHosted_) {
      overlayVisible_ = true;
    }
    ++stateEpoch_;
  }

  void closeMenu() {
    menuOpen_ = false;
    menuPage_ = MenuPage::Root;
    menuCursor_ = 0;
    ++stateEpoch_;
  }

  void activateMenuIndex(uint8_t idx) {
    menuCursor_ = idx;
    activateCurrentMenuItem(0u, false);
  }

  void onKeyNext() {
    if (menuOpen_) {
      const uint8_t count = pageItemCount(menuPage_);
      menuCursor_ = uint8_t((int(menuCursor_) + 1) % int(count));
    } else if (mode_ == VibesMode::Info) {
      nextInfoPage();
    } else if (mode_ == VibesMode::Browse) {
      cycleScene(+1);
    } else if (mode_ == VibesMode::Parameter) {
      const uint8_t pCount = catalog::sceneMeta(sceneIdx_).paramCount;
      if (pCount > 0) selectedParam_ = uint8_t((int(selectedParam_) + 1) % int(pCount));
    } else {
      cycleScene(+1);
    }
    ++stateEpoch_;
  }

  void onInputPoll(uint32_t nowMs,
                   const dither_gallery::StickSample& rawStick,
                   const dither_gallery::PadEvents& rawPad,
                   bool keyPhysicalDown) {
    stickOnline_ = rawStick.online;
    padOnline_ = rawPad.online;
    const uint32_t dtPoll = hasInputTick_ ? uint32_t(nowMs - lastInputTickMs_) : 0u;
    lastInputTickMs_ = nowMs;
    hasInputTick_ = true;

    if (!rawPad.online || rawPad.justConnected) {
      chordArming_ = false;
      chordTriggered_ = false;
      chordBlocked_ = false;
      leftAxisXDir_ = 0;
      leftAxisYDir_ = 0;
      if (!rawPad.online) {
        prevPadDown_ = 0u;
        latchedPadMask_ = 0u;
      } else {
        latchedPadMask_ |= rawPad.downMask;
      }
    }
    if (!rawStick.online || rawStick.justConnected) {
      chordArming_ = false;
      chordTriggered_ = false;
      chordBlocked_ = false;
      rightAxisXDir_ = 0;
      rightAxisYDir_ = 0;
      if (!rawStick.online) {
        prevStickClick_ = false;
        latchedStickClick_ = false;
      } else if (rawStick.buttonDown) {
        latchedStickClick_ = true;
      }
    }

    const uint32_t rawDown = rawPad.online ? rawPad.downMask : 0u;
    latchedPadMask_ &= rawDown;
    const uint32_t effDown = rawDown & ~latchedPadMask_;

    const bool rawStickDown = rawStick.online && rawStick.buttonDown;
    if (!rawStickDown) latchedStickClick_ = false;
    const bool effStickDown = rawStickDown && !latchedStickClick_;

    const uint32_t pressed = effDown & ~prevPadDown_;
    const bool clickEdge = effStickDown && !prevStickClick_;
    prevPadDown_ = effDown;
    prevStickClick_ = effStickDown;

    bool keyShortEdge = false;
    bool keyHoldEdge = false;
    stepKeyButton(nowMs, keyPhysicalDown, keyShortEdge, keyHoldEdge);

    constexpr uint32_t kSelectBit = (1u << dither_gallery::kPinSelect);
    constexpr uint32_t kStartBit = (1u << dither_gallery::kPinStart);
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
        if (menuOpen_) {
          latchedPadMask_ |= rawDown;
          latchedStickClick_ |= rawStickDown;
          closeMenu();
        } else {
          openMenu(rawDown, rawStickDown);
        }
        return;
      }
    }

    if (menuOpen_) {
      stepMenuInput(nowMs, rawStick, rawPad, pressed, clickEdge, keyShortEdge, keyHoldEdge,
                    rawDown, rawStickDown);
      return;
    }

    const bool suppressChord = bothHeld || chordTriggered_;

    if (!suiteHosted_ && (pressed & (1u << dither_gallery::kPinY)) != 0u) {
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
    if (keyShortEdge) {
      onKeyNext();
    }

    if (mode_ == VibesMode::Info) {
      if ((pressed & (1u << dither_gallery::kPinB)) != 0u) {
        returnBack();
        return;
      }
      if ((pressed & (1u << dither_gallery::kPinA)) != 0u) {
        nextInfoPage();
      }
      const int dirX = (rawPad.online && rawPad.vx > kAxisThreshold) ? 1
                       : ((rawPad.online && rawPad.vx < -kAxisThreshold) ? -1 : 0);
      if (dirX == 0) {
        leftAxisXDir_ = 0;
      } else if (dirX != leftAxisXDir_ || int32_t(nowMs - leftXRepeatAtMs_) >= 0) {
        if (dirX > 0) nextInfoPage();
        else prevInfoPage();
        leftAxisXDir_ = dirX;
        leftXRepeatAtMs_ = nowMs + kAxisRepeatMs;
      }
      return;
    }

    if (mode_ == VibesMode::Browse) {
      if ((pressed & (1u << dither_gallery::kPinA)) != 0u || clickEdge) {
        enterLiveMode();
        return;
      }
      if ((pressed & (1u << dither_gallery::kPinX)) != 0u) {
        openInfo();
        return;
      }
      float vy = 0.0f;
      if (rawPad.online && std::fabs(rawPad.vy) > std::fabs(vy)) vy = rawPad.vy;
      if (rawStick.online && std::fabs(rawStick.vy) > std::fabs(vy)) vy = rawStick.vy;
      const int dirY = (vy > kAxisThreshold) ? -1 : ((vy < -kAxisThreshold) ? 1 : 0);
      if (dirY == 0) {
        leftAxisYDir_ = 0;
      } else if (dirY != leftAxisYDir_ || int32_t(nowMs - leftYRepeatAtMs_) >= 0) {
        cycleScene(dirY);
        leftAxisYDir_ = dirY;
        leftYRepeatAtMs_ = nowMs + kAxisRepeatMs;
      }
      return;
    }

    // Live or Parameter mode:
    if ((pressed & (1u << dither_gallery::kPinA)) != 0u) {
      togglePlay();
    }
    if ((pressed & (1u << dither_gallery::kPinB)) != 0u) {
      if (mode_ == VibesMode::Parameter) {
        returnBack();
      } else {
        enterBrowseMode();
      }
      return;
    }
    if ((pressed & (1u << dither_gallery::kPinX)) != 0u) {
      openInfo();
      return;
    }
    if (clickEdge) {
      if (mode_ == VibesMode::Live) enterParameterMode();
      else enterLiveMode();
    }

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

    if (rawPad.online && allowAxes) {
      const int dirX = (rawPad.vx > kAxisThreshold) ? 1 : ((rawPad.vx < -kAxisThreshold) ? -1 : 0);
      if (dirX == 0) {
        leftAxisXDir_ = 0;
      } else if (dirX != leftAxisXDir_ || int32_t(nowMs - leftXRepeatAtMs_) >= 0) {
        cycleScene(dirX);
        leftAxisXDir_ = dirX;
        leftXRepeatAtMs_ = nowMs + kAxisRepeatMs;
        autoplayTimerMs_ = 0;
      }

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

    if (rawStick.online && allowAxes) {
      const uint8_t pCount = catalog::sceneMeta(sceneIdx_).paramCount;
      const int selDir = (rawStick.vy > kAxisThreshold) ? -1 : ((rawStick.vy < -kAxisThreshold) ? 1 : 0);
      if (selDir == 0) {
        rightAxisYDir_ = 0;
      } else if (selDir != rightAxisYDir_ || int32_t(nowMs - rightYRepeatAtMs_) >= 0) {
        if (pCount > 0) {
          selectedParam_ = uint8_t((int(selectedParam_) + selDir + int(pCount)) % int(pCount));
          ++stateEpoch_;
        }
        rightAxisYDir_ = selDir;
        rightYRepeatAtMs_ = nowMs + kAxisRepeatMs;
        autoplayTimerMs_ = 0;
      }

      const int adjDir = (rawStick.vx > kAxisThreshold) ? 1 : ((rawStick.vx < -kAxisThreshold) ? -1 : 0);
      if (adjDir == 0) {
        rightAxisXDir_ = 0;
      } else {
        const bool fresh = (adjDir != rightAxisXDir_);
        if (fresh) rightXHeldSinceMs_ = nowMs;
        if (fresh || int32_t(nowMs - rightXRepeatAtMs_) >= 0) {
          const auto& pd = catalog::sceneMeta(sceneIdx_).params[selectedParam_];
          const int range = pd.maxVal - pd.minVal;
          const bool accel = !fresh && (range >= 50) &&
                             (uint32_t(nowMs - rightXHeldSinceMs_) >= kParamAccelAfterMs);
          adjustSelectedParam(adjDir * (accel ? 4 : 1));
          rightAxisXDir_ = adjDir;
          rightXRepeatAtMs_ = nowMs + kParamAdjustRepeatMs;
          autoplayTimerMs_ = 0;
        }
      }
    }

    if (autoplay_ && isPlaying_) {
      autoplayTimerMs_ += std::min<uint32_t>(dtPoll, dither_gallery::kMaxStepMs);
      if (autoplayTimerMs_ >= kAutoplaySceneMs) {
        autoplayTimerMs_ = 0;
        ++autoplayStepCount_;
        cycleScene(+1);
        if ((autoplayStepCount_ % 2u) == 0u) {
          cycleAlgorithm(+1);
        }
      }
    }
  }

  void onInputPoll(uint32_t nowMs,
                   const dither_gallery::StickSample& rawStick,
                   const dither_gallery::PadEvents& rawPad,
                   bool keyPhysicalDown,
                   VibesEngine& engine) {
    onInputPoll(nowMs, rawStick, rawPad, keyPhysicalDown);
    syncSnapshotToEngine(engine);
  }

  void syncSnapshotToEngine(VibesEngine& engine) {
    VibesSnapshot snap;
    takeSnapshot(lastInputTickMs_, snap);
    syncEngine(snap, engine, &inlineSyncSceneEpoch_, &inlineSyncReinitEpoch_);
  }

  bool shouldRunDisplay(uint32_t nowMs) const {
    return int32_t(nowMs - nextDisplayDeadlineMs_) >= 0;
  }

  uint32_t nextDisplayDeadlineMs() const { return nextDisplayDeadlineMs_; }

  void takeSnapshot(uint32_t snapNowMs, VibesSnapshot& out) {
    out.mode = mode_;
    out.returnMode = returnFromInfo_;
    out.sceneIndex = sceneIdx_;
    out.algoIndex = size_t(algo_);
    for (int i = 0; i < 3; ++i) out.params[i] = params_[i];
    out.selectedParam = selectedParam_;
    out.isPlaying = isPlaying_;
    out.autoplay = autoplay_;
    out.overlayVisible = overlayVisible_;
    out.menuOpen = menuOpen_;
    out.menuPage = menuPage_;
    out.menuCursor = menuCursor_;
    out.infoPage = infoPage_;
    out.infoPageCount = infoPageCount_;
    out.chordHolding = chordArming_;
    out.chordProgress = chordArming_
                            ? std::min(1.0f, float(uint32_t(snapNowMs - chordStartMs_)) / float(kMenuChordHoldMs))
                            : 0.0f;
    out.stickOnline = stickOnline_;
    out.padOnline = padOnline_;
    out.sceneEpoch = sceneEpoch_;
    out.reinitEpoch = reinitEpoch_;
    out.stateEpoch = stateEpoch_;
    out.fps = fps_;
    out.suiteHosted = suiteHosted_;
    out.suiteAppCount = suiteAppCount_;
    out.suiteSelfIndex = suiteSelfIndex_;
    for (uint8_t i = 0; i < 4; ++i) {
      out.suiteAppNames[i] = (i < suiteAppCount_) ? suiteAppNames_[i] : nullptr;
    }

    const uint32_t behind = uint32_t(snapNowMs - nextDisplayDeadlineMs_);
    if (int32_t(behind) >= 0) {
      if (behind > 1000u) {
        nextDisplayDeadlineMs_ = snapNowMs + dither_gallery::kDisplayPeriodMs;
      } else {
        while (int32_t(snapNowMs - nextDisplayDeadlineMs_) >= 0) {
          nextDisplayDeadlineMs_ += dither_gallery::kDisplayPeriodMs;
        }
      }
    }
  }

  void completeDisplayFrame(uint32_t doneMs,
                            bool transferred,
                            const VibesSnapshot* completedSnap = nullptr,
                            uint32_t renderUs = 0,
                            uint32_t packSendUs = 0) {
    const uint32_t behind = uint32_t(doneMs - nextDisplayDeadlineMs_);
    if (int32_t(behind) >= 0) {
      if (behind > 1000u) {
        nextDisplayDeadlineMs_ = doneMs + dither_gallery::kDisplayPeriodMs;
      } else {
        while (int32_t(doneMs - nextDisplayDeadlineMs_) >= 0) {
          nextDisplayDeadlineMs_ += dither_gallery::kDisplayPeriodMs;
        }
      }
    }
    ++frames_;
    lastRenderUs_ = renderUs;
    if (renderUs > maxRenderUs_) maxRenderUs_ = renderUs;
    lastPackSendUs_ = packSendUs;
    if (packSendUs > maxPackSendUs_) maxPackSendUs_ = packSendUs;
    if (completedSnap) {
      completedSceneIdx_ = completedSnap->sceneIndex;
      completedAlgoIdx_ = completedSnap->algoIndex;
      completedSceneEpoch_ = completedSnap->sceneEpoch;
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

  static void syncEngine(const VibesSnapshot& snap,
                         VibesEngine& engine,
                         uint32_t* lastSceneEpoch = nullptr,
                         uint32_t* lastReinitEpoch = nullptr,
                         bool deferStepEvaluate = false) {
    if (!engine.valid()) return;
    const bool sceneChanged = (engine.sceneIndex() != snap.sceneIndex) ||
                              (lastSceneEpoch && *lastSceneEpoch != snap.sceneEpoch);
    const bool reinitChanged = (lastReinitEpoch && *lastReinitEpoch != snap.reinitEpoch);
    const uint8_t pCount = catalog::sceneMeta(snap.sceneIndex).paramCount;
    engine.applySyncBatch(snap.sceneIndex,
                          snap.params,
                          pCount,
                          dither_gallery::AlgorithmId(snap.algoIndex),
                          snap.isPlaying,
                          sceneChanged || reinitChanged,
                          deferStepEvaluate);
    if (lastSceneEpoch) *lastSceneEpoch = snap.sceneEpoch;
    if (lastReinitEpoch) *lastReinitEpoch = snap.reinitEpoch;
  }

 private:
  void rebuildInfoPageCount() {
    std::vector<InfoPageText> pages;
    buildInfoPages(sceneIdx_, size_t(algo_), kInfoCols, kInfoRows, pages);
    infoPageCount_ = uint8_t(std::min<size_t>(255, pages.size()));
    if (infoPage_ >= infoPageCount_) infoPage_ = 0;
  }

  void resetCurrentParams() {
    const auto& meta = catalog::sceneMeta(sceneIdx_);
    for (uint8_t i = 0; i < 3; ++i) {
      params_[i] = (i < meta.paramCount) ? meta.params[i].defaultVal : 0;
    }
  }

  void randomizeParams() {
    const auto& meta = catalog::sceneMeta(sceneIdx_);
    for (uint8_t i = 0; i < meta.paramCount; ++i) {
      const auto& pd = meta.params[i];
      const int range = pd.maxVal - pd.minVal;
      const int v = pd.minVal + int(std::floor(dither_gallery::nextRand01(rng_) * double(range + 1)));
      params_[i] = std::max(pd.minVal, std::min(pd.maxVal, v));
    }
    isPlaying_ = true;
    ++reinitEpoch_;
    ++stateEpoch_;
  }

  void cycleScene(int delta) {
    const int n = int(catalog::kSceneCount);
    sceneIdx_ = size_t((int(sceneIdx_) + delta % n + n) % n);
    resetCurrentParams();
    selectedParam_ = 0;
    infoPage_ = 0;
    rebuildInfoPageCount();
    ++sceneEpoch_;
    ++stateEpoch_;
  }

  void cycleAlgorithm(int delta) {
    const int n = int(dither_gallery::AlgorithmId::Count);
    algo_ = dither_gallery::AlgorithmId((int(algo_) + delta % n + n) % n);
    infoPage_ = 0;
    rebuildInfoPageCount();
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
    if (!suiteHosted_) {
      overlayVisible_ = true;
    }
    ++stateEpoch_;
  }

  uint8_t pageItemCount(MenuPage p) const {
    switch (p) {
      case MenuPage::Root: return 7;
      case MenuPage::Apps: return (suiteAppCount_ > 0) ? uint8_t(suiteAppCount_ + 1) : 2;
      case MenuPage::Display: return 3;
      default: return 1;
    }
  }

  void activateCurrentMenuItem(uint32_t rawDown, bool rawStickDown) {
    if (menuPage_ == MenuPage::Root) {
      switch (menuCursor_) {
        case 0:
          latchedPadMask_ |= rawDown;
          latchedStickClick_ |= rawStickDown;
          closeMenu();
          break;
        case 1: menuPage_ = MenuPage::Apps; menuCursor_ = 0; break;
        case 2: menuPage_ = MenuPage::Personality; menuCursor_ = 0; break;
        case 3: menuPage_ = MenuPage::Sound; menuCursor_ = 0; break;
        case 4: menuPage_ = MenuPage::Display; menuCursor_ = 0; break;
        case 5: menuPage_ = MenuPage::Controls; menuCursor_ = 0; break;
        case 6: menuPage_ = MenuPage::About; menuCursor_ = 0; break;
        default: break;
      }
      ++stateEpoch_;
      return;
    }

    if (menuPage_ == MenuPage::Display) {
      if (menuCursor_ == 0) {
        overlayVisible_ = !overlayVisible_;
        if (!overlayVisible_) {
          latchedPadMask_ |= rawDown;
          latchedStickClick_ |= rawStickDown;
          closeMenu();
        }
      } else if (menuCursor_ == 1) {
        autoplay_ = !autoplay_;
        autoplayTimerMs_ = 0;
      } else {
        menuPage_ = MenuPage::Root;
        menuCursor_ = 4;
      }
      ++stateEpoch_;
      return;
    }

    if (menuPage_ == MenuPage::Apps) {
      if (suiteAppCount_ > 0) {
        if (menuCursor_ < suiteAppCount_) {
          latchedPadMask_ |= rawDown;
          latchedStickClick_ |= rawStickDown;
          const int chosen = int(menuCursor_);
          closeMenu();
          if (chosen != int(suiteSelfIndex_)) {
            pendingSuiteAppSwitch_ = chosen;
          }
        } else {
          menuPage_ = MenuPage::Root;
          menuCursor_ = 1;
        }
      } else {
        if (menuCursor_ == 0) {
          latchedPadMask_ |= rawDown;
          latchedStickClick_ |= rawStickDown;
          closeMenu();
        } else {
          menuPage_ = MenuPage::Root;
          menuCursor_ = 1;
        }
      }
      ++stateEpoch_;
      return;
    }

    const uint8_t backCursor = uint8_t(menuPage_);
    menuPage_ = MenuPage::Root;
    menuCursor_ = backCursor;
    ++stateEpoch_;
  }

  void stepMenuInput(uint32_t nowMs,
                     const dither_gallery::StickSample& rawStick,
                     const dither_gallery::PadEvents& rawPad,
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
      menuAxisRepeatAtMs_ = nowMs + kAxisRepeatMs;
    }
    if (keyShortEdge) {
      menuCursor_ = uint8_t((int(menuCursor_) + 1) % int(count));
    }
    if ((pressed & (1u << dither_gallery::kPinB)) != 0u) {
      if (menuPage_ == MenuPage::Root) {
        latchedPadMask_ |= rawDown;
        latchedStickClick_ |= rawStickDown;
        closeMenu();
      } else {
        const uint8_t prevItem = uint8_t(menuPage_);
        menuPage_ = MenuPage::Root;
        menuCursor_ = prevItem;
      }
      return;
    }
    const bool activate =
        ((pressed & ((1u << dither_gallery::kPinA) | (1u << dither_gallery::kPinStart))) != 0u) ||
        clickEdge || keyHoldEdge;
    if (activate) {
      activateCurrentMenuItem(rawDown, rawStickDown);
    }
  }

  uint32_t rng_ = 0x561B3501u;
  VibesMode mode_ = VibesMode::Browse;
  VibesMode returnFromInfo_ = VibesMode::Live;
  size_t sceneIdx_ = 0;
  dither_gallery::AlgorithmId algo_ = dither_gallery::AlgorithmId::Bayer4;
  int params_[3] = {0, 0, 0};
  uint8_t selectedParam_ = 0;
  bool isPlaying_ = true;
  bool autoplay_ = false;
  bool overlayVisible_ = true;
  bool menuOpen_ = false;
  MenuPage menuPage_ = MenuPage::Root;
  uint8_t menuCursor_ = 0;
  uint8_t infoPage_ = 0;
  uint8_t infoPageCount_ = 1;

  uint32_t sceneEpoch_ = 1;
  uint32_t reinitEpoch_ = 1;
  uint32_t stateEpoch_ = 1;
  uint32_t inlineSyncSceneEpoch_ = 0;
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
  uint32_t nextDisplayDeadlineMs_ = 0;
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
  size_t completedSceneIdx_ = 0;
  size_t completedAlgoIdx_ = 1;
  uint32_t completedSceneEpoch_ = 0;
  uint32_t completedStateEpoch_ = 0;
};

inline void renderVibesCommonMenu(const VibesSnapshot& snap, dither_gallery::DisplayFrame& out) {
  using namespace dither_gallery::ui_detail;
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
    drawTextRaw(out, bx + 16, by + 8, "COMMON MENU", false, 3);
    fillRect(out, bx + 12, by + 27, bw - 24, 1, false);
    for (uint8_t i = 0; i < 7; ++i) {
      drawMenuRow(by + 35 + int(i) * 26, opentoy_tiny_ui::rootEntryLabel(i), snap.menuCursor == i);
    }
    drawTextRaw(out, bx + 16, by + bh - 26, "UP/DN:MOVE A:OPEN B:PLAY", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Apps) {
    drawTextRaw(out, bx + 16, by + 8, "APPS", false, 3);
    fillRect(out, bx + 12, by + 27, bw - 24, 1, false);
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
      std::snprintf(selfLbl, sizeof(selfLbl), "VIBES V%s ACTIVE", version);
      drawMenuRow(by + 36, selfLbl, snap.menuCursor == 0);
      drawTextRaw(out, bx + 18, by + 76, "MORE APPS REQUIRE INSTALLATION.", false, 2);
      drawTextRaw(out, bx + 18, by + 98, "RLCD SUITE HOOK READY IN ADAPTER.", false, 2);
      drawMenuRow(by + 206, "BACK", snap.menuCursor == 1);
    }
    drawTextRaw(out, bx + 16, by + bh - 26, "A:SELECT  B:BACK", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Personality) {
    drawTextRaw(out, bx + 16, by + 8, "PERSONALITY", false, 3);
    fillRect(out, bx + 12, by + 27, bw - 24, 1, false);
    drawTextRaw(out, bx + 18, by + 40, "NOT USED IN VIBES APP", false, 3);
    drawTextRaw(out, bx + 18, by + 74, "12 TECHNIQUES + 9 DITHER KERNELS", false, 2);
    drawTextRaw(out, bx + 18, by + 98, "USE BROWSE / X:INFO FOR CREDITS", false, 2);
    drawMenuRow(by + 206, "BACK", true);
    drawTextRaw(out, bx + 16, by + bh - 26, "A/B:BACK", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Sound) {
    drawTextRaw(out, bx + 16, by + 8, "SOUND", false, 3);
    fillRect(out, bx + 12, by + 27, bw - 24, 1, false);
    drawTextRaw(out, bx + 18, by + 40, "AUDIO OFF (QUIET)", false, 3);
    drawTextRaw(out, bx + 18, by + 74, "SPEAKER PA GPIO46 HELD LOW.", false, 2);
    drawTextRaw(out, bx + 18, by + 98, "NO MIC OR AUDIO RECORDING USED.", false, 2);
    drawMenuRow(by + 206, "BACK", true);
    drawTextRaw(out, bx + 16, by + bh - 26, "A/B:BACK", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Display) {
    drawTextRaw(out, bx + 16, by + 8, "DISPLAY", false, 3);
    fillRect(out, bx + 12, by + 27, bw - 24, 1, false);
    drawMenuRow(by + 38,
                snap.overlayVisible ? "PERFORMANCE (HIDE HUD)" : "SHOW OVERLAYS",
                snap.menuCursor == 0);
    drawMenuRow(by + 68,
                snap.autoplay ? "AUTOPLAY: ON" : "AUTOPLAY: OFF",
                snap.menuCursor == 1);
    drawTextRaw(out, bx + 18, by + 106, "REFLECTIVE 400X300 MONO (NO BACKLIGHT)", false, 2);
    drawTextRaw(out, bx + 18, by + 128, "RESTORE HUD: Y OR SEL+STR 0.8S", false, 2);
    drawMenuRow(by + 206, "BACK", snap.menuCursor == 2);
    drawTextRaw(out, bx + 16, by + bh - 26, "A:TOGGLE  B:BACK", false, 3);
    return;
  }

  if (snap.menuPage == MenuPage::Controls) {
    drawTextRaw(out, bx + 16, by + 8, "CONTROLS HELP", false, 3);
    fillRect(out, bx + 12, by + 27, bw - 24, 1, false);
    drawTextRaw(out, bx + 18, by + 36, "BROWSE: UP/DN SELECT  A:OPEN LIVE", false, 2);
    drawTextRaw(out, bx + 18, by + 58, "LIVE: L-STK L/R SCENE  U/D ALGO", false, 2);
    drawTextRaw(out, bx + 18, by + 80, "R-STICK: PARAM SELECT & ADJUST", false, 2);
    drawTextRaw(out, bx + 18, by + 102, "A:PLAY/PAUSE  B:RETURN  X:INFO", false, 2);
    drawTextRaw(out, bx + 18, by + 124, "Y:PERFORMANCE MODE (HIDE HUD)", false, 2);
    drawTextRaw(out, bx + 18, by + 146, "INFO WORKS EVEN IN PERFORMANCE", false, 2);
    drawTextRaw(out, bx + 18, by + 168, "KEY SHORT:NEXT  HOLD 0.8S:MENU", false, 2);
    drawMenuRow(by + 208, "BACK", true);
    drawTextRaw(out, bx + 16, by + bh - 26, "A/B:BACK", false, 3);
    return;
  }

  drawTextRaw(out, bx + 16, by + 8, "ABOUT", false, 3);
  fillRect(out, bx + 12, by + 27, bw - 24, 1, false);
  char verHdr[48];
  std::snprintf(verHdr, sizeof(verHdr), "VIBES APP V%s (%s)", version, created);
  drawTextRaw(out, bx + 18, by + 38, verHdr, false, 2);
  drawTextRaw(out, bx + 18, by + 60, "REF: THEVIBESAREPEOPLE.COM", false, 2);
  drawTextRaw(out, bx + 18, by + 82, "CORE: DITHER GALLERY + VIBES STUDIES", false, 2);
  drawTextRaw(out, bx + 18, by + 104, "NO BLANKET VIBES LICENSE ASSERTED", false, 2);
  drawTextRaw(out, bx + 18, by + 126, "PORT CODE: MIT / DRIVER: APACHE-2.0", false, 2);
  drawTextRaw(out, bx + 18, by + 148, "TARGET: WAVESHARE RLCD 4.2", false, 2);
  char batLine[48];
  const char* batVal = snap.batteryVoltageText[0] ? snap.batteryVoltageText : "--";
  std::snprintf(batLine, sizeof(batLine), "BAT NODE:%s | CHG/SOC: ? (UNKNOWN)", batVal);
  drawTextRaw(out, bx + 18, by + 170, batLine, false, 2);
  drawMenuRow(by + 208, "BACK", true);
  drawTextRaw(out, bx + 16, by + bh - 26, "A/B:BACK", false, 3);
}

inline void renderVibesBrowseCard(const VibesSnapshot& snap, dither_gallery::DisplayFrame& out) {
  using namespace dither_gallery::ui_detail;
  constexpr int bx = 8;
  constexpr int by = 22;
  constexpr int bw = 384;
  constexpr int bh = 272;
  drawCardBox(out, bx, by, bw, bh);
  drawTextRaw(out, bx + 16, by + 8, "BROWSE TECHNIQUES", false, 3);
  fillRect(out, bx + 12, by + 27, bw - 24, 1, false);

  const size_t total = catalog::kSceneCount;
  const size_t window = 6;
  const size_t start = (snap.sceneIndex >= window) ? (snap.sceneIndex - window + 1) : 0;
  for (size_t i = 0; i < window && (start + i) < total; ++i) {
    const size_t idx = start + i;
    const auto& meta = catalog::sceneMeta(idx);
    const int rowY = by + 35 + int(i) * 22;
    char row[48];
    std::snprintf(row, sizeof(row), "%02u %s", unsigned(idx + 1), meta.shortName);
    if (idx == snap.sceneIndex) {
      fillRect(out, bx + 12, rowY - 2, bw - 24, 19, false);
      drawTextRaw(out, bx + 18, rowY, ">", true, 3);
      drawTextRaw(out, bx + 36, rowY, row, true, 3);
    } else {
      drawTextRaw(out, bx + 36, rowY, row, false, 3);
    }
  }
  fillRect(out, bx + 12, by + 168, bw - 24, 1, false);
  const auto& sel = catalog::sceneMeta(snap.sceneIndex);
  detail::drawVibesText(out, bx + 16, by + 176, sel.name, false, 3);
  fillRect(out, bx + 12, by + 196, bw - 24, 1, false);
  drawTextRaw(out, bx + 16, by + 203, "A:LIVE  X:INFO/CREDITS", false, 3);
  drawTextRaw(out, bx + 16, by + 225, "UP/DN:SELECT  KEY:NEXT", false, 3);
  drawTextRaw(out, bx + 16, by + 249, "HOLD SEL+STR OR KEY 0.8S: MENU", false, 2);
}

inline void renderVibesInfoCard(const VibesSnapshot& snap, dither_gallery::DisplayFrame& out) {
  using namespace dither_gallery::ui_detail;
  constexpr int bx = 5;
  constexpr int by = 22;
  constexpr int bw = 390;
  constexpr int bh = 272;
  drawCardBox(out, bx, by, bw, bh);

  std::vector<InfoPageText> pages;
  buildInfoPages(snap.sceneIndex, snap.algoIndex, VibesApp::kInfoCols, VibesApp::kInfoRows, pages);
  const size_t pgIdx = (snap.infoPage < pages.size()) ? size_t(snap.infoPage) : 0u;
  const auto& pg = pages[pgIdx];

  char hdr[48];
  std::snprintf(hdr, sizeof(hdr), "INFO %u/%u: %s",
                unsigned(pgIdx + 1), unsigned(pages.size()),
                catalog::sceneMeta(snap.sceneIndex).shortName);
  drawTextRaw(out, bx + 12, by + 6, hdr, false, 3);
  fillRect(out, bx + 10, by + 24, bw - 20, 1, false);

  for (int r = 0; r < pg.lineCount; ++r) {
    detail::drawVibesText(out, bx + 10, by + 28 + r * 20, pg.lines[r], false, 3);
  }
  drawTextRaw(out, bx + 12, by + bh - 23, "L/R OR A:PAGE   B:BACK", false, 3);
}

inline void renderVibesFrame(const VibesSnapshot& snap,
                             VibesEngine& engine,
                             dither_gallery::DisplayFrame& out,
                             uint8_t* binaryScratch = nullptr) {
  using namespace dither_gallery::ui_detail;
  constexpr int W = dither_gallery::kWidth;
  constexpr int H = dither_gallery::kHeight;
  const char* batVal = snap.batteryVoltageText[0] ? snap.batteryVoltageText : "--";

  if (!engine.valid() || engine.width() != W || engine.height() != H) {
    out.clearWhite();
    drawCardBox(out, 24, 72, 352, 148);
    drawTextRaw(out, 44, 92, "MEM ALLOC FAILED", false, 3);
    drawTextRaw(out, 44, 126, "PSRAM BUFFER UNAVAILABLE FOR 400X300", false, 2);
    drawTextRaw(out, 44, 148, "VIBES BUFFERS. CHECK PSRAM=OPI.", false, 2);
    char hdr[48];
    std::snprintf(hdr, sizeof(hdr), "%s V%s %s", appName, version, created);
    drawHaloText(out, 8, 6, hdr, 2);
    drawBatteryUnknownBadge(out, W - 8, 4, batVal, 3, false);
    return;
  }

  uint8_t* scratch = binaryScratch ? binaryScratch : engine.galleryEngine().binaryScratch();
  if (!scratch) {
    out.clearWhite();
    drawCardBox(out, 24, 72, 352, 148);
    drawTextRaw(out, 44, 96, "SCRATCH ALLOC FAILED", false, 3);
    return;
  }

  engine.renderBinary(scratch);
  for (int y = 0; y < H; ++y) {
    const uint8_t* sRow = scratch + size_t(y) * size_t(W);
    uint8_t* dstRow = out.bytes + size_t(y) * dither_gallery::DisplayFrame::kBytesPerRow;
    for (size_t bx = 0; bx < dither_gallery::DisplayFrame::kBytesPerRow; ++bx) {
      const uint8_t* s = sRow + bx * 8u;
      dstRow[bx] = uint8_t(((s[0] != 0) << 0) | ((s[1] != 0) << 1) | ((s[2] != 0) << 2) |
                           ((s[3] != 0) << 3) | ((s[4] != 0) << 4) | ((s[5] != 0) << 5) |
                           ((s[6] != 0) << 6) | ((s[7] != 0) << 7));
    }
  }

  if (snap.menuOpen) {
    renderVibesCommonMenu(snap, out);
  } else if (snap.mode == VibesMode::Info) {
    renderVibesInfoCard(snap, out);
  } else if (snap.mode == VibesMode::Browse) {
    renderVibesBrowseCard(snap, out);
  }

  if (snap.overlayVisible) {
    char topLeft[48];
    std::snprintf(topLeft, sizeof(topLeft), "%s V%s %s", appName, version, created);
    drawHaloText(out, 8, 6, topLeft, 2);
    drawBatteryUnknownBadge(out, W - 8, 4, batVal, 3, false);

    if (!snap.menuOpen && (snap.mode == VibesMode::Live || snap.mode == VibesMode::Parameter)) {
      const auto& meta = catalog::sceneMeta(snap.sceneIndex);
      const auto& kmeta = catalog::kernelMeta(snap.algoIndex);
      const bool lenticM1Static =
          (snap.sceneIndex == VibesEngine::kLenticularIndex) && (snap.params[2] == 1);
      const char* playTag = lenticM1Static ? (snap.isPlaying ? "M1:STATIC" : "M1:PAUSE")
                                           : (snap.isPlaying ? "PLAY" : "PAUSE");
      char row1[64];
      std::snprintf(row1, sizeof(row1), "%s [%u/%u] %s [%u/9] %s%s",
                    meta.shortName, unsigned(snap.sceneIndex + 1), unsigned(catalog::kSceneCount),
                    kmeta.shortName, unsigned(snap.algoIndex + 1),
                    playTag,
                    (snap.mode == VibesMode::Parameter) ? " PRM" : "");
      drawHaloText(out, 8, 270, row1, 2);

      if (meta.paramCount > 0) {
        const uint8_t pIdx = (snap.selectedParam < meta.paramCount) ? snap.selectedParam : 0;
        const auto& pd = meta.params[pIdx];
        char row2[64];
        if (lenticM1Static && pIdx == 2) {
          std::snprintf(row2, sizeof(row2), ">MODE:1 [0..2] STATIC/PREP A:PP B:LIST X:INFO");
        } else {
          std::snprintf(row2, sizeof(row2), ">%s:%d [%d..%d] A:PP B:LIST X:INFO Y:HUD",
                        pd.label, snap.params[pIdx], pd.minVal, pd.maxVal);
        }
        drawHaloText(out, 8, 285, row2, 2);
      }
    }
  }

  if (snap.chordHolding && snap.chordProgress > 0.0f) {
    const int barW = 120;
    const int bx = (W - barW) / 2;
    const int fillW = std::max(4, std::min(barW - 4, int(float(barW - 4) * snap.chordProgress)));
    fillRect(out, bx - 2, 22, barW + 4, 16, true);
    drawRectOutline(out, bx, 24, barW, 12, false, 1);
    fillRect(out, bx + 2, 26, fillW, 8, false);
  }
}

}  // namespace vibes_app
