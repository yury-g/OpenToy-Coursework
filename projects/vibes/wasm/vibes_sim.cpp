// SPDX-License-Identifier: MIT
// Static WebAssembly & host C++ bridge for The Vibes Are People OpenToy app.
// Reuses exact portable VibesEngine, VibesApp, VibesCatalogGenerated, and
// dither_gallery::DitherEngine headers without duplicating rendering logic.
#include "VibesApp.h"
#include "VibesEngine.h"
#include "VibesMetadata.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace vibes_app;
using dither_gallery::DisplayFrame;
using dither_gallery::PadEvents;
using dither_gallery::StickSample;
using dither_gallery::kHeight;
using dither_gallery::kWidth;

struct SimState {
  VibesApp app{};
  VibesEngine engine{};
  DisplayFrame frame{};
  std::vector<uint8_t> rgba{};
  uint32_t lastSceneEpoch = 0;
  uint32_t lastReinitEpoch = 0;
  uint32_t nowMs = 0;  // Simulation/input time, independent of presentation time.
  uint32_t clockMs = 0;
  dither_gallery::ContentFpsTracker contentFps{};
  VibesSnapshot renderedSnapshot{};
  uint32_t contentHash = 0;
  dither_gallery::ContentActivityState activity = dither_gallery::ContentActivityState::Idle;
  bool hasSnapshot = false;
  bool initialized = false;
  std::string stateJson{};
  std::string catalogJson{};
  std::string infoJson{};
};

SimState& sim() {
  static SimState s;
  return s;
}

void appendJsonEscaped(std::string& out, const char* s) {
  out.push_back('"');
  if (s) {
    for (const char* p = s; *p; ++p) {
      const unsigned char ch = static_cast<unsigned char>(*p);
      if (ch == '"') out += "\\\"";
      else if (ch == '\\') out += "\\\\";
      else if (ch == '\n') out += "\\n";
      else if (ch == '\r') out += "\\r";
      else if (ch == '\t') out += "\\t";
      else if (ch >= 0x20) out.push_back(char(ch));
    }
  }
  out.push_back('"');
}

void frameToRgba(const DisplayFrame& f, std::vector<uint8_t>& rgba) {
  rgba.resize(size_t(kWidth) * size_t(kHeight) * 4u);
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const bool light = f.isWhite(x, y);
      const size_t o = (size_t(y) * size_t(kWidth) + size_t(x)) * 4u;
      // Reflective RLCD contrast palette: warm paper-white vs deep ink
      rgba[o + 0] = light ? 242u : 18u;
      rgba[o + 1] = light ? 244u : 22u;
      rgba[o + 2] = light ? 238u : 26u;
      rgba[o + 3] = 255u;
    }
  }
}

using dither_gallery::ContentActivityState;

ContentActivityState activityFor(const VibesSnapshot& snap) {
  if (snap.menuOpen || snap.mode == VibesMode::Browse || snap.mode == VibesMode::Info)
    return ContentActivityState::Idle;
  if (VibesEngine::sceneUsesLenticularMode1(snap.sceneIndex, snap.params))
    return ContentActivityState::Static;
  return snap.isPlaying ? ContentActivityState::Active : ContentActivityState::Paused;
}

void composeFrame(const VibesSnapshot& snap) {
  auto& s = sim();
  const auto& previous = s.renderedSnapshot;
  if (!s.hasSnapshot || previous.sceneIndex != snap.sceneIndex ||
      previous.algoIndex != snap.algoIndex || previous.mode != snap.mode ||
      previous.menuOpen != snap.menuOpen) {
    s.contentFps.beginSession(s.clockMs);
  }
  s.renderedSnapshot = snap;
  s.hasSnapshot = true;
  // Same portable renderer and pre-gauge content hash as the suite. Offscreen
  // render/thumbnail calls do not count until JS acknowledges canvas submission.
  renderVibesFrame(snap, s.engine, s.frame, nullptr, &s.contentHash);
  s.activity = activityFor(snap);
  if (s.activity == ContentActivityState::Active && snap.sceneIndex == 11 &&
      (snap.params[2] == 0 || snap.params[2] == 2) && s.contentFps.hasContentHash &&
      s.contentHash == s.contentFps.lastContentHash) {
    s.activity = ContentActivityState::Hold;
  }
  // Keep the numeric gauge at the last completed submission. Refreshing the
  // active window before each completion would quantize it one frame too low.
  if (s.activity != s.contentFps.displayState)
    s.contentFps.refreshDisplay(s.clockMs, s.activity);
  const dither_gallery::ui_detail::PersistentFpsGauge gauge{
      s.contentFps.displayFps, s.contentFps.displayState, true};
  dither_gallery::ui_detail::drawPersistentFpsGauge(s.frame, gauge);
  frameToRgba(s.frame, s.rgba);
}

void renderNowInternal() {
  auto& s = sim();
  if (!s.initialized) return;
  VibesSnapshot snap{};
  s.app.takeSnapshot(s.nowMs, snap);
  VibesApp::syncEngine(snap, s.engine, &s.lastSceneEpoch, &s.lastReinitEpoch);
  composeFrame(snap);
}

const char* modeStr(VibesMode m) {
  switch (m) {
    case VibesMode::Browse: return "browse";
    case VibesMode::Live: return "live";
    case VibesMode::Parameter: return "parameter";
    case VibesMode::Info: return "info";
  }
  return "browse";
}

const char* menuPageStr(MenuPage p) {
  switch (p) {
    case MenuPage::Root: return "ROOT";
    case MenuPage::Apps: return "APPS";
    case MenuPage::Personality: return "PERSONALITY";
    case MenuPage::Sound: return "SOUND";
    case MenuPage::Display: return "DISPLAY";
    case MenuPage::Controls: return "CONTROLS";
    case MenuPage::About: return "ABOUT";
  }
  return "ROOT";
}

}  // namespace

extern "C" {

int vibes_init(int width, int height) {
  auto& s = sim();
  const int w = (width > 0) ? width : kWidth;
  const int h = (height > 0) ? height : kHeight;
  if (!s.engine.init(w, h, 0x561B3501u)) {
    return 0;
  }
  s.nowMs = 100;
  s.clockMs = 0;
  s.contentFps.reset(0);
  s.hasSnapshot = false;
  s.app.reset(s.nowMs, 0x561B3501u);
  // Perform initial neutral poll past debounce window so buttons and KEY are unlatched.
  StickSample stk{};
  stk.online = true;
  PadEvents pad{};
  pad.online = true;
  s.nowMs += 40;
  s.app.onInputPoll(s.nowMs, stk, pad, false);
  s.lastSceneEpoch = 0;
  s.lastReinitEpoch = 0;
  s.initialized = true;
  renderNowInternal();
  return 1;
}

void vibes_reset() { vibes_init(kWidth, kHeight); }

void vibes_step(uint32_t dtMs) {
  auto& s = sim();
  if (!s.initialized) return;
  const uint32_t clamped = std::min<uint32_t>(dtMs, 200u);
  s.nowMs += clamped;
  VibesSnapshot snap{};
  s.app.takeSnapshot(s.nowMs, snap);
  const bool willStep = !snap.menuOpen && snap.mode != VibesMode::Browse &&
                        snap.mode != VibesMode::Info && snap.isPlaying && clamped > 0;
  VibesApp::syncEngine(snap, s.engine, &s.lastSceneEpoch, &s.lastReinitEpoch, willStep);
  if (willStep) s.engine.step(clamped);
  composeFrame(snap);
}

// Browser monotonic wall-clock milliseconds, never the clamped simulation dt.
void vibes_clock(uint32_t nowMs) { sim().clockMs = nowMs; }

// Called only AFTER putImageData submits the main canvas. This is not proof of
// browser compositor presentation, physical refresh, SPI completion or optical FPS.
void vibes_present(uint32_t nowMs) {
  auto& s = sim();
  if (!s.initialized || !s.hasSnapshot) return;
  s.clockMs = nowMs;
  s.contentFps.recordCompleted(nowMs, s.contentHash, true, s.activity);
  s.app.completeDisplayFrame(s.nowMs, true, &s.renderedSnapshot, 0, 0);
}

void vibes_render_now() { renderNowInternal(); }

const uint8_t* vibes_rgba_ptr() {
  auto& s = sim();
  return s.rgba.empty() ? nullptr : s.rgba.data();
}

int vibes_width() { return kWidth; }
int vibes_height() { return kHeight; }

void vibes_set_mode(int mode) {
  auto& s = sim();
  if (!s.initialized) return;
  if (mode == 0) s.app.enterBrowseMode();
  else if (mode == 1) s.app.enterLiveMode();
  else if (mode == 2) s.app.enterParameterMode();
  else if (mode == 3) s.app.openInfo();
  renderNowInternal();
}

void vibes_select_scene(int idx) {
  auto& s = sim();
  if (!s.initialized) return;
  if (s.app.selectSceneIndex(size_t(std::max(0, idx)))) {
    renderNowInternal();
  }
}

void vibes_select_algo(int idx) {
  auto& s = sim();
  if (!s.initialized) return;
  if (s.app.selectAlgorithmIndex(size_t(std::max(0, idx)))) {
    renderNowInternal();
  }
}

void vibes_set_param(int idx, int value) {
  auto& s = sim();
  if (!s.initialized) return;
  if (s.app.setParamValue(idx, value)) {
    renderNowInternal();
  }
}

void vibes_select_param(int idx) {
  auto& s = sim();
  if (!s.initialized) return;
  s.app.setSelectedParamIndex(uint8_t(std::max(0, idx)));
  renderNowInternal();
}

void vibes_set_playing(int playing) {
  auto& s = sim();
  if (!s.initialized) return;
  s.app.setPlaying(playing != 0);
  renderNowInternal();
}

void vibes_randomize() {
  auto& s = sim();
  if (!s.initialized) return;
  s.app.randomizeNow();
  renderNowInternal();
}

void vibes_set_overlay(int visible) {
  auto& s = sim();
  if (!s.initialized) return;
  s.app.setOverlayVisible(visible != 0);
  renderNowInternal();
}

void vibes_set_autoplay(int enabled) {
  auto& s = sim();
  if (!s.initialized) return;
  s.app.setAutoplay(enabled != 0);
  renderNowInternal();
}

void vibes_open_info() {
  auto& s = sim();
  if (!s.initialized) return;
  s.app.openInfo();
  renderNowInternal();
}

void vibes_info_page(int delta) {
  auto& s = sim();
  if (!s.initialized) return;
  if (delta >= 0) s.app.nextInfoPage();
  else s.app.prevInfoPage();
  renderNowInternal();
}

void vibes_return_back() {
  auto& s = sim();
  if (!s.initialized) return;
  s.app.returnBack();
  renderNowInternal();
}

void vibes_menu_open(int open) {
  auto& s = sim();
  if (!s.initialized) return;
  if (open) s.app.openMenuPage(MenuPage::Root);
  else s.app.closeMenu();
  renderNowInternal();
}

void vibes_menu_activate(int idx) {
  auto& s = sim();
  if (!s.initialized) return;
  if (!s.app.menuOpen()) s.app.openMenuPage(MenuPage::Root);
  s.app.activateMenuIndex(uint8_t(std::max(0, idx)));
  renderNowInternal();
}

void vibes_key_event(int isHold) {
  auto& s = sim();
  if (!s.initialized) return;
  StickSample stk{};
  stk.online = true;
  PadEvents pad{};
  pad.online = true;
  if (isHold) {
    s.nowMs += 10;
    s.app.onInputPoll(s.nowMs, stk, pad, true);
    s.nowMs += 40;
    s.app.onInputPoll(s.nowMs, stk, pad, true);
    s.nowMs += 820;
    s.app.onInputPoll(s.nowMs, stk, pad, true);
    s.nowMs += 40;
    s.app.onInputPoll(s.nowMs, stk, pad, false);
    s.nowMs += 40;
    s.app.onInputPoll(s.nowMs, stk, pad, false);
  } else {
    s.nowMs += 10;
    s.app.onInputPoll(s.nowMs, stk, pad, true);
    s.nowMs += 40;
    s.app.onInputPoll(s.nowMs, stk, pad, true);
    s.nowMs += 40;
    s.app.onInputPoll(s.nowMs, stk, pad, false);
    s.nowMs += 40;
    s.app.onInputPoll(s.nowMs, stk, pad, false);
  }
  renderNowInternal();
}

const char* vibes_state_json() {
  auto& s = sim();
  if (!s.initialized) return "{}";
  const auto& sm = catalog::sceneMeta(s.app.sceneIndex());
  const auto& km = catalog::kernelMeta(s.app.algorithmIndex());
  VibesSnapshot snap{};
  s.app.takeSnapshot(s.nowMs, snap);

  std::string out;
  out.reserve(1024);
  out += "{";
  out += "\"appId\":"; appendJsonEscaped(out, appId);
  out += ",\"appName\":"; appendJsonEscaped(out, appName);
  out += ",\"version\":"; appendJsonEscaped(out, version);
  out += ",\"created\":"; appendJsonEscaped(out, created);
  out += ",\"batteryText\":"; appendJsonEscaped(out, batteryText);
  out += ",\"mode\":"; appendJsonEscaped(out, modeStr(snap.mode));
  out += ",\"sceneIndex\":" + std::to_string(snap.sceneIndex);
  out += ",\"sceneId\":"; appendJsonEscaped(out, sm.id);
  out += ",\"sceneName\":"; appendJsonEscaped(out, sm.name);
  out += ",\"sceneShort\":"; appendJsonEscaped(out, sm.shortName);
  out += ",\"algoIndex\":" + std::to_string(snap.algoIndex);
  out += ",\"algoId\":"; appendJsonEscaped(out, km.id);
  out += ",\"algoName\":"; appendJsonEscaped(out, km.name);
  out += ",\"selectedParam\":" + std::to_string(snap.selectedParam);
  out += ",\"playing\":" + std::string(snap.isPlaying ? "true" : "false");
  out += ",\"autoplay\":" + std::string(snap.autoplay ? "true" : "false");
  out += ",\"overlayVisible\":" + std::string(snap.overlayVisible ? "true" : "false");
  out += ",\"menuOpen\":" + std::string(snap.menuOpen ? "true" : "false");
  out += ",\"menuPage\":"; appendJsonEscaped(out, menuPageStr(snap.menuPage));
  out += ",\"menuCursor\":" + std::to_string(snap.menuCursor);
  out += ",\"infoPage\":" + std::to_string(snap.infoPage);
  out += ",\"infoPageCount\":" + std::to_string(snap.infoPageCount);
  out += ",\"frames\":" + std::to_string(s.app.frames());
  out += ",\"frameCounter\":" + std::to_string(s.engine.frameCounter());
  out += ",\"ditherRenders\":" + std::to_string(s.engine.ditherRenderCount());
  out += ",\"contentFps\":" + std::to_string(s.contentFps.displayFps);
  out += ",\"contentState\":"; appendJsonEscaped(out, dither_gallery::contentStateLabel(s.contentFps.displayState));
  out += ",\"changedContentCount\":" + std::to_string(s.contentFps.changedContentCount);
  out += ",\"contentHash\":" + std::to_string(s.contentHash);
  out += ",\"contentWindowMs\":" + std::to_string(dither_gallery::ContentFpsTracker::kWindowMs);
  out += ",\"targetFps\":" + std::to_string(dither_gallery::ContentFpsTracker::kTargetFps);
  out += ",\"params\":[";
  for (uint8_t i = 0; i < sm.paramCount; ++i) {
    if (i > 0) out += ",";
    out += "{";
    out += "\"id\":"; appendJsonEscaped(out, sm.params[i].id);
    out += ",\"label\":"; appendJsonEscaped(out, sm.params[i].label);
    out += ",\"min\":" + std::to_string(sm.params[i].minVal);
    out += ",\"max\":" + std::to_string(sm.params[i].maxVal);
    out += ",\"default\":" + std::to_string(sm.params[i].defaultVal);
    out += ",\"val\":" + std::to_string(snap.params[i]);
    out += "}";
  }
  out += "]}";
  s.stateJson = out;
  return s.stateJson.c_str();
}

const char* vibes_catalog_json() {
  auto& s = sim();
  if (!s.catalogJson.empty()) return s.catalogJson.c_str();
  std::string out;
  out.reserve(16384);
  out += "{";
  out += "\"schema\":"; appendJsonEscaped(out, catalog::kCatalogSchema);
  out += ",\"version\":"; appendJsonEscaped(out, catalog::kCatalogVersion);
  out += ",\"updated\":"; appendJsonEscaped(out, catalog::kCatalogUpdated);
  out += ",\"catalogSha256\":"; appendJsonEscaped(out, catalog::kCatalogSha256);
  out += ",\"scenes\":[";
  for (size_t i = 0; i < catalog::kSceneCount; ++i) {
    if (i > 0) out += ",";
    const auto& m = catalog::sceneMeta(i);
    out += "{";
    out += "\"index\":" + std::to_string(i);
    out += ",\"id\":"; appendJsonEscaped(out, m.id);
    out += ",\"name\":"; appendJsonEscaped(out, m.name);
    out += ",\"shortName\":"; appendJsonEscaped(out, m.shortName);
    out += ",\"family\":"; appendJsonEscaped(out, m.family);
    out += ",\"mechanism\":"; appendJsonEscaped(out, m.mechanism);
    out += ",\"teachingNote\":"; appendJsonEscaped(out, m.teachingNote);
    out += ",\"vibesLink\":"; appendJsonEscaped(out, m.vibesLink);
    out += ",\"histCredit\":"; appendJsonEscaped(out, m.histCredit);
    out += ",\"algoRef\":"; appendJsonEscaped(out, m.algoRef);
    out += ",\"implLicense\":"; appendJsonEscaped(out, m.implLicense);
    out += ",\"browserStatus\":"; appendJsonEscaped(out, m.browserStatus);
    out += ",\"rlcdStatus\":"; appendJsonEscaped(out, m.rlcdStatus);
    out += ",\"featherStatus\":"; appendJsonEscaped(out, m.featherStatus);
    out += ",\"params\":[";
    for (uint8_t p = 0; p < m.paramCount; ++p) {
      if (p > 0) out += ",";
      out += "{\"id\":"; appendJsonEscaped(out, m.params[p].id);
      out += ",\"label\":"; appendJsonEscaped(out, m.params[p].label);
      out += ",\"min\":" + std::to_string(m.params[p].minVal);
      out += ",\"max\":" + std::to_string(m.params[p].maxVal);
      out += ",\"default\":" + std::to_string(m.params[p].defaultVal) + "}";
    }
    out += "],\"sources\":[";
    for (uint8_t q = 0; q < m.sourceCount; ++q) {
      if (q > 0) out += ",";
      out += "{\"shortId\":"; appendJsonEscaped(out, m.sources[q].shortId);
      out += ",\"title\":"; appendJsonEscaped(out, m.sources[q].title);
      out += ",\"url\":"; appendJsonEscaped(out, m.sources[q].url);
      out += ",\"role\":"; appendJsonEscaped(out, m.sources[q].role); out += "}";
    }
    out += "]}";
  }
  out += "],\"kernels\":[";
  for (size_t k = 0; k < catalog::kKernelCount; ++k) {
    if (k > 0) out += ",";
    const auto& km = catalog::kernelMeta(k);
    out += "{";
    out += "\"index\":" + std::to_string(k);
    out += ",\"id\":"; appendJsonEscaped(out, km.id);
    out += ",\"name\":"; appendJsonEscaped(out, km.name);
    out += ",\"shortName\":"; appendJsonEscaped(out, km.shortName);
    out += ",\"mechanism\":"; appendJsonEscaped(out, km.mechanism);
    out += ",\"teachingNote\":"; appendJsonEscaped(out, km.teachingNote);
    out += ",\"vibesLink\":"; appendJsonEscaped(out, km.vibesLink);
    out += ",\"histCredit\":"; appendJsonEscaped(out, km.histCredit);
    out += ",\"algoRef\":"; appendJsonEscaped(out, km.algoRef);
    out += ",\"implLicense\":"; appendJsonEscaped(out, km.implLicense);
    out += ",\"sources\":[";
    for (uint8_t q = 0; q < km.sourceCount; ++q) {
      if (q > 0) out += ",";
      out += "{\"shortId\":"; appendJsonEscaped(out, km.sources[q].shortId);
      out += ",\"title\":"; appendJsonEscaped(out, km.sources[q].title);
      out += ",\"url\":"; appendJsonEscaped(out, km.sources[q].url);
      out += ",\"role\":"; appendJsonEscaped(out, km.sources[q].role); out += "}";
    }
    out += "]}";
  }
  out += "]}";
  s.catalogJson = out;
  return s.catalogJson.c_str();
}

const char* vibes_info_pages_json(int maxCols, int maxRows) {
  auto& s = sim();
  if (!s.initialized) return "[]";
  std::vector<InfoPageText> pages;
  buildInfoPages(s.app.sceneIndex(), s.app.algorithmIndex(), maxCols, maxRows, pages);
  std::string out = "[";
  for (size_t p = 0; p < pages.size(); ++p) {
    if (p > 0) out += ",";
    out += "[";
    for (int r = 0; r < pages[p].lineCount; ++r) {
      if (r > 0) out += ",";
      appendJsonEscaped(out, pages[p].lines[r]);
    }
    out += "]";
  }
  out += "]";
  s.infoJson = out;
  return s.infoJson.c_str();
}

}  // extern "C"
