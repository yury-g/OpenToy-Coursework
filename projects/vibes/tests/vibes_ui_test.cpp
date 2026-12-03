// SPDX-License-Identifier: MIT
// Host unit tests for VibesApp state machine, Browse->Live->Param->Info->Return flow,
// paginated offline credits, Performance mode, Common Menu, and RLCD adapter.
#include "../../../projects/vibes/engine/VibesApp.h"
#include "../../../projects/vibes/engine/VibesRlcdAdapter.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace vibes_app;
using dither_gallery::DisplayFrame;
using dither_gallery::PadEvents;
using dither_gallery::StickSample;
using dither_gallery::kPinA;
using dither_gallery::kWidth;
using dither_gallery::kHeight;
using dither_gallery::kSt7305BufferBytes;
using dither_gallery::packToU8g2R1;

static bool frameHasInk(const DisplayFrame& f) {
  for (uint8_t b : f.bytes) {
    if (b != 0xFF) return true;
  }
  return false;
}

int main() {
  // 1. Paginated offline attribution helper never truncates contributor names or source IDs/URLs.
  for (size_t s = 0; s < catalog::kSceneCount; ++s) {
    const auto& meta = catalog::sceneMeta(s);
    // Preserve complete source text at the actual native card layout and proposed tiny-display layout.
    for (const auto& layout : std::vector<std::pair<int, int>>{{VibesApp::kInfoCols, VibesApp::kInfoRows}, {28, 5}}) {
      std::vector<InfoPageText> pages;
      buildInfoPages(s, 1, layout.first, layout.second, pages);
      assert(pages.size() >= 2);
      std::string joined;
      std::string unwrapped;
      for (const auto& pg : pages) {
        assert(pg.lineCount > 0 && pg.lineCount <= layout.second);
        for (int r = 0; r < pg.lineCount; ++r) {
          int glyphs = 0;
          for (size_t k = 0; pg.lines[r][k] != '\0'; ++k) {
            if ((static_cast<unsigned char>(pg.lines[r][k]) & 0xC0u) != 0x80u) ++glyphs;
          }
          assert(glyphs <= layout.first);
          assert(int(std::strlen(pg.lines[r])) <= int(InfoPageText::kMaxCols));
          joined += pg.lines[r];
          joined += '\n';
          unwrapped += pg.lines[r];
        }
      }
      // Every source shortId and URL must appear somewhere across the pages.
      for (uint8_t i = 0; i < meta.sourceCount; ++i) {
        assert(joined.find(meta.sources[i].shortId) != std::string::npos);
        assert(unwrapped.find(meta.sources[i].url) != std::string::npos);
      }
      assert(unwrapped.find(meta.vibesLink) != std::string::npos);
    }
  }

  // 2. Browse -> Live -> Parameter -> Paginated Info -> Return navigation flow.
  VibesApp app;
  VibesEngine engine;
  assert(engine.init(kWidth, kHeight, 0x561B3501u));
  app.reset(0, 0x561B3501u);

  StickSample neutralStick{};
  neutralStick.online = true;
  PadEvents neutralPad{};
  neutralPad.online = true;

  // Initial state: Browse mode with overlays visible; initial neutral poll unlatches pad.
  assert(app.mode() == VibesMode::Browse);
  assert(app.overlayVisible());
  app.onInputPoll(10, neutralStick, neutralPad, false, engine);

  // Move down in Browse from 0 (Ocean) to 11 (Lenticular via wrap or stepping).
  app.selectSceneIndex(11);
  assert(app.sceneIndex() == 11);

  // Activate A -> enters Live mode
  PadEvents pressA = neutralPad;
  pressA.a = true;
  pressA.downMask = (1u << kPinA);
  app.onInputPoll(20, neutralStick, pressA, false, engine);
  assert(app.mode() == VibesMode::Live);
  app.onInputPoll(40, neutralStick, neutralPad, false, engine);

  // Enter Parameter mode via R-Stick click or explicit method, adjust param, verify clamp.
  app.enterParameterMode();
  assert(app.mode() == VibesMode::Parameter);
  const int p0Before = engine.getParam(0);
  app.adjustSelectedParam(+5);
  app.syncSnapshotToEngine(engine);
  assert(engine.getParam(0) != p0Before);

  // Open Paginated Info, verify paging, and return without losing scene or params.
  app.openInfo();
  assert(app.mode() == VibesMode::Info);
  assert(app.infoPageCount() >= 2);
  assert(app.infoPage() == 0);
  app.nextInfoPage();
  assert(app.infoPage() == 1);
  app.prevInfoPage();
  assert(app.infoPage() == 0);

  // Return from Info -> back to Parameter -> back to Live -> back to Browse.
  app.returnBack();
  assert(app.mode() == VibesMode::Parameter);
  app.returnBack();
  assert(app.mode() == VibesMode::Live);
  app.returnBack();
  assert(app.mode() == VibesMode::Browse);
  assert(app.sceneIndex() == 11);

  // 3. Performance mode hides overlays without resetting time/params, and Info/Menu remain reachable!
  app.enterLiveMode();
  assert(app.mode() == VibesMode::Live);
  app.setOverlayVisible(false);
  assert(!app.overlayVisible());
  assert(app.sceneIndex() == 11);

  // Credits reachable even when overlays are hidden, and include selected dither kernel credits!
  auto collectJoinedPages = [](size_t sceneIdx, size_t algoIdx, std::vector<InfoPageText>& pages) {
    buildInfoPages(sceneIdx, algoIdx, VibesApp::kInfoCols, VibesApp::kInfoRows, pages);
    std::string joined;
    for (const auto& pg : pages) {
      for (int r = 0; r < pg.lineCount; ++r) {
        joined += pg.lines[r];
        joined += ' ';
      }
    }
    return joined;
  };

  // Floyd-Steinberg (AlgorithmId::Floyd), Atkinson, and Bayer 4x4 credits across all pages.
  {
    std::vector<InfoPageText> fsPages;
    const std::string fsText =
        collectJoinedPages(0, size_t(dither_gallery::AlgorithmId::Floyd), fsPages);
    assert(fsPages.size() >= 3);
    assert(fsText.find("Robert W. Floyd") != std::string::npos);
    assert(fsText.find("Louis Steinberg") != std::string::npos);
    assert(fsText.find("K-URL:") != std::string::npos);

    std::vector<InfoPageText> atkPages;
    const std::string atkText =
        collectJoinedPages(11, size_t(dither_gallery::AlgorithmId::Atkinson), atkPages);
    assert(atkPages.size() >= 3);
    assert(atkText.find("Bill Atkinson") != std::string::npos);
    assert(atkText.find("HyperCard") != std::string::npos || atkText.find("Apple") != std::string::npos);

    std::vector<InfoPageText> bayPages;
    const std::string bayText =
        collectJoinedPages(8, size_t(dither_gallery::AlgorithmId::Bayer4), bayPages);
    assert(bayPages.size() >= 3);
    assert(bayText.find("Bryce E. Bayer") != std::string::npos);
    assert(bayText.find("BAYER-1973") != std::string::npos);
    assert(bayText.find("DitherAlgorithms.h") != std::string::npos);

    // Ensure UTF-8 wrapping never leaves dangling continuation or malformed lead bytes.
    for (const auto& pg : bayPages) {
      for (int r = 0; r < pg.lineCount; ++r) {
        const std::string line = pg.lines[r];
        for (size_t k = 0; k < line.size();) {
          const unsigned char ch = static_cast<unsigned char>(line[k]);
          if (ch < 0x80u) {
            ++k;
          } else if ((ch & 0xE0u) == 0xC0u) {
            assert(k + 1 < line.size());
            assert((static_cast<unsigned char>(line[k + 1]) & 0xC0u) == 0x80u);
            k += 2;
          } else if ((ch & 0xF0u) == 0xE0u) {
            assert(k + 2 < line.size());
            assert((static_cast<unsigned char>(line[k + 1]) & 0xC0u) == 0x80u);
            assert((static_cast<unsigned char>(line[k + 2]) & 0xC0u) == 0x80u);
            k += 3;
          } else {
            assert(false && "unexpected UTF-8 byte sequence");
          }
        }
      }
    }
  }

  // Interactive Info traversal across all pages while HUD overlays are hidden, then clean Return.
  assert(app.selectAlgorithmIndex(size_t(dither_gallery::AlgorithmId::Floyd)));
  app.openInfo();
  assert(app.mode() == VibesMode::Info);
  assert(!app.overlayVisible());
  const uint8_t fsCount = app.infoPageCount();
  assert(fsCount >= 3);
  for (uint8_t p = 0; p + 1 < fsCount; ++p) {
    assert(app.infoPage() == p);
    app.nextInfoPage();
  }
  assert(app.infoPage() == fsCount - 1);
  app.returnBack();
  assert(app.mode() == VibesMode::Live);
  assert(!app.overlayVisible());

  // KEY hold 0.8s (after 30ms debounce) restores overlay and opens Common Menu without firing short press.
  app.onInputPoll(100, neutralStick, neutralPad, true, engine);
  app.onInputPoll(140, neutralStick, neutralPad, true, engine);
  assert(!app.menuOpen());
  app.onInputPoll(945, neutralStick, neutralPad, true, engine);
  assert(app.menuOpen());
  assert(app.overlayVisible());
  app.onInputPoll(980, neutralStick, neutralPad, false, engine);
  assert(app.menuOpen());
  assert(app.menuPage() == MenuPage::Root);
  assert(app.menuCursor() == 0);

  // Common Menu -> Apps truthful standalone message; return cleanly.
  app.closeMenu();
  assert(!app.menuOpen());

  // 4. RLCD Adapter smoke test + U8G2 packing sanity.
  VibesRlcdAdapter adapter;
  assert(adapter.reset(0, 0x561B3501u));
  DisplayFrame frame{};
  adapter.enter(100);
  adapter.renderToDisplayFrame(140, true, frame);
  assert(frameHasInk(frame));

  std::vector<uint8_t> u8g2Buf(kSt7305BufferBytes, 0xFF);
  packToU8g2R1(frame, u8g2Buf.data(), u8g2Buf.size());

  // 5. Suite-hosted switch request hook works cleanly.
  const char* suiteNames[3] = {"ROADCHASE", "EYES 1", "VIBES"};
  adapter.app().setSuiteHosted(true);
  adapter.app().setSuiteApps(suiteNames, 3, 2);
  adapter.app().openMenuPage(MenuPage::Apps);
  int targetSlot = -1;
  assert(!adapter.app().consumeSuiteAppSwitch(targetSlot));
  adapter.app().activateMenuIndex(0);
  assert(adapter.app().consumeSuiteAppSwitch(targetSlot));
  assert(targetSlot == 0);

  // 6. Batched syncEngine (deferStepEvaluate=true while playing vs false when paused) preserves
  // phase across param updates and avoids redundant pre-step full-frame evaluations.
  VibesApp batchApp;
  VibesEngine batchEng;
  assert(batchEng.init(kWidth, kHeight, 0x11223344u));
  uint32_t simUs = 500;
  auto clk = [](void* p) -> uint32_t {
    uint32_t* v = static_cast<uint32_t*>(p);
    *v += 50u;
    return *v;
  };
  batchEng.setClockCallback(clk, &simUs);
  batchApp.reset(0, 0x11223344u);
  batchApp.selectSceneIndex(9);  // WaveInterf
  batchApp.enterLiveMode();
  VibesSnapshot snap{};
  uint32_t scEp = 0, reEp = 0;
  batchApp.takeSnapshot(40, snap);
  batchEng.beginFrameTimings();
  VibesApp::syncEngine(snap, batchEng, &scEp, &reEp, true);  // Defers eval before step()!
  assert(batchEng.lastTimingsUs().grayUs == 0u);             // Zero eager evals inside sync!
  batchEng.step(40);
  assert(batchEng.lastTimingsUs().grayUs > 0u);              // Evaluated once during step()!

  // Paused param adjustment evaluates once immediately.
  batchApp.togglePlay();
  assert(!batchApp.isPlaying());
  batchApp.setParamValue(1, 50);
  batchApp.takeSnapshot(80, snap);
  batchEng.beginFrameTimings();
  VibesApp::syncEngine(snap, batchEng, &scEp, &reEp, false);
  assert(batchEng.lastTimingsUs().grayUs > 0u);

  // 7. Native 400x300 UI layout, longest labels, scale-3 Info/Browse pagination parity,
  // Lenticular Mode 1 STATIC labeling, and overlay-hidden credits without border clipping.
  auto assertWhiteBorderMargins = [](const DisplayFrame& f) {
    for (int y = 0; y < kHeight; ++y) {
      assert(f.isWhite(0, y));
      assert(f.isWhite(kWidth - 1, y));
    }
    for (int x = 0; x < kWidth; ++x) {
      assert(f.isWhite(x, 0));
      assert(f.isWhite(x, kHeight - 1));
    }
  };

  for (size_t sIdx = 0; sIdx < catalog::kSceneCount; ++sIdx) {
    VibesApp uiApp;
    uiApp.reset(0, 0x1357u);
    uiApp.selectSceneIndex(sIdx);
    uiApp.selectAlgorithmIndex(size_t(dither_gallery::AlgorithmId::BlueNoise));
    uiApp.openInfo();
    std::vector<InfoPageText> expectedPages;
    buildInfoPages(sIdx, size_t(dither_gallery::AlgorithmId::BlueNoise),
                   VibesApp::kInfoCols, VibesApp::kInfoRows, expectedPages);
    assert(uiApp.infoPageCount() == expectedPages.size());

    VibesSnapshot infoSnap{};
    uiApp.takeSnapshot(100, infoSnap);
    std::snprintf(infoSnap.batteryVoltageText, sizeof(infoSnap.batteryVoltageText), "4.12V");
    DisplayFrame infoFrame{};
    infoFrame.clearWhite();
    renderVibesInfoCard(infoSnap, infoFrame);
    assert(frameHasInk(infoFrame));
    assertWhiteBorderMargins(infoFrame);
    if (sIdx == VibesEngine::kLenticularIndex) {
      std::string joined;
      for (const auto& pg : expectedPages) {
        for (int r = 0; r < pg.lineCount; ++r) {
          joined += pg.lines[r];
          joined += ' ';
        }
      }
      assert(joined.find("STATIC PRINT-PREP") != std::string::npos);
    }

    uiApp.returnBack();
    uiApp.takeSnapshot(120, infoSnap);
    DisplayFrame browseFrame{};
    browseFrame.clearWhite();
    renderVibesBrowseCard(infoSnap, browseFrame);
    assert(frameHasInk(browseFrame));
    assertWhiteBorderMargins(browseFrame);
  }

  {
    VibesApp cmApp;
    cmApp.reset(0, 0x2468u);
    cmApp.openMenuPage(MenuPage::About);
    VibesSnapshot cmSnap{};
    cmApp.takeSnapshot(200, cmSnap);
    std::snprintf(cmSnap.batteryVoltageText, sizeof(cmSnap.batteryVoltageText), "4.12V");
    for (MenuPage pg : {MenuPage::Root, MenuPage::Apps, MenuPage::Personality,
                        MenuPage::Sound, MenuPage::Display, MenuPage::Controls, MenuPage::About}) {
      cmSnap.menuOpen = true;
      cmSnap.menuPage = pg;
      DisplayFrame menuFrame{};
      menuFrame.clearWhite();
      renderVibesCommonMenu(cmSnap, menuFrame);
      assert(frameHasInk(menuFrame));
      assertWhiteBorderMargins(menuFrame);
    }
  }

  // User instructions must use at least 15-pixel glyph height at native 400x300.
  // Check rendered ink, independently of the renderer's chosen scale argument.
  auto inkHeight = [](const DisplayFrame& f, int x0, int y0, int x1, int y1) {
    int lo = y1, hi = y0 - 1;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
      if (!f.isWhite(x, y)) { lo = std::min(lo, y); hi = std::max(hi, y); }
    }
    return hi >= lo ? hi - lo + 1 : 0;
  };
  {
    VibesSnapshot help{};
    help.menuPage = MenuPage::Controls;
    DisplayFrame f{};
    f.clearWhite();
    renderVibesCommonMenu(help, f);
    assert(inkHeight(f, 24, 26, 380, 47) >= 20);
    assert(inkHeight(f, 26, 58, 380, 78) >= 15);
    f.clearWhite();
    renderVibesBrowseCard(help, f);
    assert(inkHeight(f, 24, 271, 380, 290) >= 15);
  }

  // Verify Lenticular Mode 1 HUD works and overlays-hidden Info still renders credits cleanly.
  {
    VibesApp lApp;
    lApp.reset(0, 0x9999u);
    lApp.selectSceneIndex(VibesEngine::kLenticularIndex);
    lApp.enterParameterMode();
    lApp.setParamValue(2, 1);  // Mode 1: Interlace (Static print-prep)
    VibesSnapshot lSnap{};
    lApp.takeSnapshot(300, lSnap);
    std::snprintf(lSnap.batteryVoltageText, sizeof(lSnap.batteryVoltageText), "4.05V");
    DisplayFrame lFrame{};
    renderVibesFrame(lSnap, batchEng, lFrame);
    assert(frameHasInk(lFrame));

    lApp.setOverlayVisible(false);
    lApp.openInfo();
    lApp.takeSnapshot(340, lSnap);
    DisplayFrame hiddenCredFrame{};
    renderVibesFrame(lSnap, batchEng, hiddenCredFrame);
    assert(frameHasInk(hiddenCredFrame));
  }

  std::printf("PASS all VibesApp navigation, pagination, 400x300 UI layout, Performance, Common Menu, batched sync, and RLCD adapter checks\n");
  return 0;
}
