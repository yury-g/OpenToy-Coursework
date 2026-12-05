// SPDX-License-Identifier: MIT
#include "AppMenu.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace xiao_qwiic;
using feather_face::A;
using feather_face::B;
using feather_face::SELECT;
using feather_face::START;
using feather_face::X;
using feather_face::Y;
using opentoy_tiny_ui::MenuPage;

namespace {

bool monoPixel(const uint8_t* mono, int x, int y) {
  if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return false;
  return (mono[(y / 8) * kWidth + x] & (1u << (y & 7))) != 0;
}

void testBootHeldInputIgnoredUntilReleased() {
  AppMenuController ui(AppId::Eyes1, 1);
  // Boot with A and SELECT|START held -> must ignore and return 0 until released.
  assert(ui.update(512, 512, A | SELECT | START, true, 0, 10) == 0);
  assert(ui.playing());
  assert(ui.update(512, 512, A | SELECT | START, true, 0, 1000) == 0);
  assert(ui.playing());
  // Release completely -> normal play resumes on next press.
  assert(ui.update(512, 512, 0, true, 0, 1050) == 0);
  assert(ui.update(512, 512, X, true, 0, 1100) == X);
}

void testChordMenuVsBlinkAndNoFocusDriftInPlay() {
  AppMenuController ui(AppId::Eyes1, 1);
  assert(ui.playing());
  assert(ui.headerVisible);

  // Move stick up/down while playing -> must NOT drift focus!
  assert(ui.update(512, 50, 0, true, 0, 100) == 0);
  assert(ui.update(512, 950, 0, true, 0, 200) == 0);
  assert(ui.focus == 0);

  // Return neutral, then short Select+Start tap (< 800 ms) -> withholds SELECT|START during hold,
  // triggers blink pulse on release without opening Menu.
  assert(ui.update(512, 512, 0, true, 0, 300) == 0);
  const uint32_t duringShort = ui.update(512, 512, SELECT | START, true, 0, 400);
  assert((duringShort & (SELECT | START)) == 0);
  assert(ui.playing());
  assert(ui.update(512, 512, SELECT | START, true, 0, 900) == 0);  // 500ms < 800ms
  assert(ui.playing());
  assert(ui.update(512, 512, 0, true, 0, 950) == 0);  // Released < 800ms -> blink pulse!
  assert(int32_t(ui.blinkPulseUntilMs - 950) > 0);
  assert(ui.playing());

  // Non-stationary Select+Start (stick moved) must NOT open Menu even after 800ms.
  ui.blinkPulseUntilMs = 0;
  const uint32_t nonStat = ui.update(100, 512, SELECT | START, true, 0, 1300);
  assert((nonStat & (SELECT | START)) == (SELECT | START));
  assert(ui.update(100, 512, SELECT | START, true, 0, 2200) == (SELECT | START));
  assert(ui.playing());

  // Release, then stationary Select+Start >= 800 ms -> opens Menu WITHOUT blink leak!
  assert(ui.update(512, 512, 0, true, 0, 2300) == 0);
  assert(ui.update(512, 512, SELECT | START, true, 0, 2400) == 0);
  assert(ui.update(512, 512, SELECT | START, true, 0, 3199) == 0);
  assert(ui.playing());
  assert(ui.update(512, 512, SELECT | START, true, 0, 3200) == 0);
  assert(!ui.playing());
  assert(ui.page == MenuPage::Root);
  assert(ui.focus == 0);  // Initial focus is Return to play.
  assert(ui.blinkPulseUntilMs == 0);  // No blink leaked!

  // While Select+Start still held after opening Menu, A/stick must wait for full release.
  assert(ui.update(512, 950, SELECT | START | A, true, 0, 3250) == 0);
  assert(ui.focus == 0);
  assert(ui.page == MenuPage::Root);
}

void testMenuNavigationRepeatWrapBackAndPerformanceRestore() {
  AppMenuController ui(AppId::Eyes1, 1);
  // Open menu via stationary Select+Start >= 800 ms.
  ui.update(512, 512, 0, true, 0, 0);
  ui.update(512, 512, SELECT | START, true, 0, 100);
  ui.update(512, 512, SELECT | START, true, 0, 900);
  assert(ui.page == MenuPage::Root && ui.focus == 0);
  // Release all inputs.
  ui.update(512, 512, 0, true, 0, 950);

  // Deadzone stick jitter must NOT move focus.
  ui.update(512, 560, 0, true, 0, 1000);
  ui.update(512, 460, 0, true, 0, 1050);
  assert(ui.focus == 0);

  // Stick up from 0 wraps around to item 6 (ABOUT).
  ui.update(512, 50, 0, true, 0, 1100);
  assert(ui.focus == 6);
  assert(std::strcmp(opentoy_tiny_ui::rootEntryLabel(ui.focus), "ABOUT") == 0);

  // Hold up past initial repeat delay (380ms) + rate (140ms) -> steps backward cleanly.
  ui.update(512, 50, 0, true, 0, 1400);  // < 380ms -> still 6
  assert(ui.focus == 6);
  ui.update(512, 50, 0, true, 0, 1480);  // >= 380ms -> steps to 5 (CONTROLS)
  assert(ui.focus == 5);
  ui.update(512, 50, 0, true, 0, 1620);  // >= 140ms -> steps to 4 (DISPLAY)
  assert(ui.focus == 4);

  // Release stick, press A -> enters Display submenu.
  ui.update(512, 512, 0, true, 0, 1650);
  ui.update(512, 512, A, true, 0, 1700);
  assert(ui.page == MenuPage::Display);
  assert(ui.focus == 0);  // PERFORMANCE MODE

  // A held from entering Display must be released before activating Performance!
  ui.update(512, 512, A, true, 0, 1750);
  assert(ui.page == MenuPage::Display);
  assert(ui.headerVisible);

  // Release A, then move down to Swap Eyes (1) and IMU Axis (2), then back to 0 and select Performance.
  ui.update(512, 512, 0, true, 0, 1800);
  ui.update(512, 950, 0, true, 0, 1850);  // Swap Eyes
  assert(ui.focus == 1);
  ui.update(512, 512, 0, true, 0, 1900);
  ui.update(512, 512, A, true, 0, 1950);
  assert(ui.swapRequested);
  ui.swapRequested = false;

  ui.update(512, 512, 0, true, 0, 2000);
  ui.update(512, 950, 0, true, 0, 2050);  // IMU Axis
  assert(ui.focus == 2);
  ui.update(512, 512, 0, true, 0, 2100);
  ui.update(512, 512, A, true, 0, 2150);
  assert(ui.imuAxisCycleRequested);
  ui.imuAxisCycleRequested = false;

  // Go to Performance Mode (item 0), press A -> enters Play with headerVisible = false!
  ui.update(512, 512, 0, true, 0, 2200);
  ui.update(512, 50, 0, true, 0, 2250);
  ui.update(512, 512, 0, true, 0, 2280);
  ui.update(512, 50, 0, true, 0, 2300);
  assert(ui.focus == 0);
  ui.update(512, 512, 0, true, 0, 2320);
  ui.update(512, 512, A, true, 0, 2350);
  assert(ui.playing());
  assert(!ui.headerVisible);

  // Held A after exiting Menu must NOT leak into Play!
  assert(ui.update(512, 512, A, true, 0, 2400) == 0);
  ui.update(512, 512, 0, true, 0, 2450);

  // Same stationary Select+Start >= 800 ms restores header AND opens Menu!
  ui.update(512, 512, SELECT | START, true, 0, 2500);
  ui.update(512, 512, SELECT | START, true, 0, 3300);
  assert(!ui.playing());
  assert(ui.headerVisible);
  assert(ui.page == MenuPage::Root);

  // B from Root returns to Play (also requiring release before play buttons fire).
  ui.update(512, 512, 0, true, 0, 3350);
  ui.update(512, 512, B, true, 0, 3400);
  assert(ui.playing());
  assert(ui.update(512, 512, B, true, 0, 3450) == 0);  // No B poke leak!
}

void testAppsCatalogAndHonestUnavailableEntriesAndDisconnect() {
  AppMenuController ui(AppId::Eyes1, 1);
  ui.openMenu();
  ui.update(512, 512, 0, true, 0, 10);
  // Root index 1 = APPS
  ui.update(512, 950, 0, true, 0, 20);
  assert(ui.focus == 1);
  ui.update(512, 512, 0, true, 0, 30);
  ui.update(512, 512, A, true, 0, 40);
  assert(ui.page == MenuPage::Apps);
  ui.update(512, 512, 0, true, 0, 50);

  // Navigate to unavailable catalog entry: Nearby Buddy (index kRunnableAppCount = 6).
  for (size_t i = 0; i < kRunnableAppCount; ++i) {
    ui.update(512, 950, 0, true, 0, uint32_t(60 + i * 20));
    ui.update(512, 512, 0, true, 0, uint32_t(70 + i * 20));
  }
  assert(ui.focus == kRunnableAppCount);
  ui.update(512, 512, A, true, 0, 300);
  // Must NOT launch any fake app: remains in Apps with detailCatalogIdx == 0!
  assert(ui.page == MenuPage::Apps);
  assert(ui.detailCatalogIdx == 0);
  assert(ui.activeApp == AppId::Eyes1);

  // B returns from detail card back to Apps list at index 6.
  ui.update(512, 512, 0, true, 0, 320);
  ui.update(512, 512, B, true, 0, 340);
  assert(ui.page == MenuPage::Apps);
  assert(ui.detailCatalogIdx == -1);
  assert(ui.focus == kRunnableAppCount);
  ui.update(512, 512, 0, true, 0, 360);  // Release B.

  // Scroll back up to Gravity Water (index 2) and launch it!
  for (int i = 0; i < 4; ++i) {
    ui.update(512, 50, 0, true, 0, uint32_t(400 + i * 20));
    ui.update(512, 512, 0, true, 0, uint32_t(410 + i * 20));
  }
  assert(ui.focus == 2);
  ui.update(512, 512, A, true, 0, 500);
  assert(ui.playing());
  assert(ui.activeApp == AppId::Water);

  // Disconnect while button X held -> clears held input; reconnect with X still held waits for release!
  assert(ui.update(512, 512, X, true, 0, 550) == 0);  // waitPadRelease after app switch
  assert(ui.update(512, 512, 0, true, 0, 600) == 0);
  assert(ui.update(512, 512, X, true, 0, 650) == X);
  assert(ui.update(512, 512, 0, false, 1, 700) == 0);  // Disconnected
  assert(ui.update(512, 512, X, true, 1, 750) == 0);   // Reconnected with X held -> suppressed!
  assert(ui.update(512, 512, 0, true, 1, 800) == 0);
  assert(ui.update(512, 512, X, true, 1, 850) == X);   // Fresh press works!
}

void testMonoMenuRenderBoundsAndContrast() {
  AppMenuController ui(AppId::Eyes1, 1);
  ui.openMenu();
  uint8_t mono[kMonoBytes] = {};
  // Fill top 16 rows with sentinel pattern to verify renderMonoMenuOverlay leaves y=0..15 untouched!
  std::memset(mono, 0xAA, 2 * kWidth);
  MenuRenderContext ctx;
  renderMonoMenuOverlay(mono, ui, ctx);

  for (int i = 0; i < 2 * kWidth; ++i) {
    assert(mono[i] == 0xAA);
  }
  // Focused row 0 at y=25..35 should have inverted solid white background at (3, 26) and dark text inside.
  assert(monoPixel(mono, 3, 26));
  // 'R' top-left pixel at x=6, y=28 should be dark (false) against lit bar!
  assert(!monoPixel(mono, 6, 28));
  // Unfocused row 1 at y=38..48 should have dark background at (3, 39).
  assert(!monoPixel(mono, 3, 39));

  // Verify Triple OLED status and Swap Eyes menu consistency.
  Sh1106MuxController tripleCtrl;
  tripleCtrl.discovery.status = DiscoveryStatus::TripleOled;
  tripleCtrl.discovery.displayCount = 3;
  tripleCtrl.discovery.displays[0] = {0x70, 0, 0x3C};
  tripleCtrl.discovery.displays[1] = {0x70, 5, 0x3C};
  tripleCtrl.discovery.displays[2] = {0x70, 7, 0x3C};
  tripleCtrl.displayStats[0].initialized = true;
  tripleCtrl.displayStats[1].initialized = true;
  tripleCtrl.displayStats[2].initialized = true;
  ctx.displays = &tripleCtrl;

  ui.page = MenuPage::Display;
  ui.focus = 1;  // SWAP EYES
  ui.scroll = 0;
  std::memset(mono, 0, kMonoBytes);
  renderMonoMenuOverlay(mono, ui, ctx);
  uint8_t singleMono[kMonoBytes] = {};
  Sh1106MuxController singleCtrl;
  singleCtrl.discovery.status = DiscoveryStatus::UniqueOled;
  singleCtrl.discovery.displayCount = 1;
  singleCtrl.displayStats[0].initialized = true;
  ctx.displays = &singleCtrl;
  renderMonoMenuOverlay(singleMono, ui, ctx);
  // Triple display Swap Eyes must differ from "SWAP EYES: 1 OLED".
  assert(std::memcmp(mono, singleMono, kMonoBytes) != 0);

  // About page OLED row (index 3) in Triple mode must differ from Dual mode ("TRIPLE" vs "DUAL").
  ui.page = MenuPage::About;
  ui.focus = 3;
  ui.scroll = 2;
  ctx.displays = &tripleCtrl;
  renderMonoMenuOverlay(mono, ui, ctx);
  Sh1106MuxController dualCtrl = tripleCtrl;
  dualCtrl.discovery.status = DiscoveryStatus::DualOled;
  dualCtrl.discovery.displayCount = 2;
  ctx.displays = &dualCtrl;
  renderMonoMenuOverlay(singleMono, ui, ctx);
  assert(std::memcmp(mono, singleMono, kMonoBytes) != 0);

  // Quad & Penta About OLED row must differ from Triple and from each other.
  Sh1106MuxController quadCtrl = tripleCtrl;
  quadCtrl.discovery.status = DiscoveryStatus::QuadOled;
  quadCtrl.discovery.displayCount = 4;
  quadCtrl.discovery.displays[3] = {0x70, 1, 0x3C};
  quadCtrl.displayStats[3].initialized = true;
  ctx.displays = &quadCtrl;
  uint8_t quadMono[kMonoBytes] = {};
  renderMonoMenuOverlay(quadMono, ui, ctx);
  assert(std::memcmp(mono, quadMono, kMonoBytes) != 0);

  Sh1106MuxController pentaCtrl = quadCtrl;
  pentaCtrl.discovery.status = DiscoveryStatus::PentaOled;
  pentaCtrl.discovery.displayCount = 5;
  pentaCtrl.discovery.displays[4] = {0x70, 2, 0x3C};
  pentaCtrl.displayStats[4].initialized = true;
  ctx.displays = &pentaCtrl;
  uint8_t pentaMono[kMonoBytes] = {};
  renderMonoMenuOverlay(pentaMono, ui, ctx);
  assert(std::memcmp(quadMono, pentaMono, kMonoBytes) != 0);

  // Hexa (6) & Hepta (7) About OLED row must differ from Penta and from each other.
  Sh1106MuxController hexaCtrl = pentaCtrl;
  hexaCtrl.discovery.status = DiscoveryStatus::HexaOled;
  hexaCtrl.discovery.displayCount = 6;
  hexaCtrl.discovery.displays[4] = {0x70, 6, 0x3C};
  hexaCtrl.discovery.displays[5] = {0x70, 4, 0x3C};
  hexaCtrl.displayStats[5].initialized = true;
  ctx.displays = &hexaCtrl;
  uint8_t hexaMono[kMonoBytes] = {};
  renderMonoMenuOverlay(hexaMono, ui, ctx);
  assert(std::memcmp(pentaMono, hexaMono, kMonoBytes) != 0);

  Sh1106MuxController heptaCtrl = hexaCtrl;
  heptaCtrl.discovery.status = DiscoveryStatus::HeptaOled;
  heptaCtrl.discovery.displayCount = 7;
  heptaCtrl.discovery.displays[6] = {0x70, 2, 0x3C};
  heptaCtrl.displayStats[6].initialized = true;
  ctx.displays = &heptaCtrl;
  uint8_t heptaMono[kMonoBytes] = {};
  renderMonoMenuOverlay(heptaMono, ui, ctx);
  assert(std::memcmp(hexaMono, heptaMono, kMonoBytes) != 0);
}

}  // namespace

int main() {
  testBootHeldInputIgnoredUntilReleased();
  testChordMenuVsBlinkAndNoFocusDriftInPlay();
  testMenuNavigationRepeatWrapBackAndPerformanceRestore();
  testAppsCatalogAndHonestUnavailableEntriesAndDisconnect();
  testMonoMenuRenderBoundsAndContrast();
  std::puts("PASS common menu navigation, deadzone/repeat/wrap, Select+Start disambiguation, boot/disconnect release, Performance restore, unavailable catalog honesty, and 128x64 render bounds");
  return 0;
}
