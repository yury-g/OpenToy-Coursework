// SPDX-License-Identifier: MIT
#include "AppMenu.h"
#include "ButtonInput.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace ws147b;
using opentoy_tiny_ui::MenuPage;

namespace {

void testDebounceAndShortVsLong() {
  ButtonDebouncer btn;
  // Initial released sample at t=0.
  assert(btn.sample(false, 0) == ButtonEvent::None);

  // Bounce shorter than 30 ms must NOT trigger short press.
  assert(btn.sample(true, 10) == ButtonEvent::None);
  assert(btn.sample(false, 25) == ButtonEvent::None);
  assert(btn.sample(false, 80) == ButtonEvent::None);
  assert(btn.shortCount == 0 && btn.longCount == 0);

  // Press with initial contact bounce then stable >= 30 ms, released at 200 ms (< 800 ms).
  assert(btn.sample(true, 100) == ButtonEvent::None);
  assert(btn.sample(false, 110) == ButtonEvent::None);
  assert(btn.sample(true, 115) == ButtonEvent::None);
  assert(btn.sample(true, 144) == ButtonEvent::None);  // 29 ms since 115
  assert(!btn.isHeld());
  assert(btn.sample(true, 145) == ButtonEvent::None);  // 30 ms -> debounced press starts at 145
  assert(btn.isHeld());
  // Release bounce < 30 ms does not fire yet.
  assert(btn.sample(false, 200) == ButtonEvent::None);
  assert(btn.sample(false, 229) == ButtonEvent::None);
  assert(btn.sample(false, 230) == ButtonEvent::ShortPress);
  assert(!btn.isHeld());
  assert(btn.shortCount == 1 && btn.longCount == 0);

  // Long hold >= 800 ms fires EXACTLY ONCE at threshold, never repeats, and release does NOT emit ShortPress.
  assert(btn.sample(true, 300) == ButtonEvent::None);
  assert(btn.sample(true, 330) == ButtonEvent::None);  // debounced pressStart = 330
  assert(btn.sample(true, 1129) == ButtonEvent::None);  // 799 ms -> not yet
  assert(btn.sample(true, 1130) == ButtonEvent::LongHold);  // 800 ms -> fires once!
  assert(btn.longCount == 1 && btn.shortCount == 1);
  // Holding another 2 seconds never repeats LongHold.
  for (uint32_t t = 1140; t <= 3200; t += 20) {
    assert(btn.sample(true, t) == ButtonEvent::None);
  }
  assert(btn.longCount == 1 && btn.shortCount == 1);
  // Release after hold must NOT emit ShortPress.
  assert(btn.sample(false, 3220) == ButtonEvent::None);
  assert(btn.sample(false, 3250) == ButtonEvent::None);
  assert(btn.longCount == 1 && btn.shortCount == 1);
}

void testBootHeldIgnoredUntilRelease() {
  ButtonDebouncer btn;
  // Boot with BOOT GPIO0 already LOW (pressed).
  assert(btn.sample(true, 0) == ButtonEvent::None);
  assert(btn.isBootIgnored());
  assert(!btn.isHeld());

  // Holding for 3 seconds must ignore everything (no LongHold, no ShortPress).
  for (uint32_t t = 10; t <= 3000; t += 10) {
    assert(btn.sample(true, t) == ButtonEvent::None);
  }
  assert(btn.isBootIgnored());
  assert(btn.shortCount == 0 && btn.longCount == 0);

  // Releasing clears boot-ignore WITHOUT emitting ShortPress.
  assert(btn.sample(false, 3010) == ButtonEvent::None);
  assert(btn.sample(false, 3040) == ButtonEvent::None);
  assert(!btn.isBootIgnored());
  assert(btn.shortCount == 0 && btn.longCount == 0);

  // Fresh press after release works normally.
  assert(btn.sample(true, 3100) == ButtonEvent::None);
  assert(btn.sample(true, 3130) == ButtonEvent::None);
  assert(btn.sample(false, 3200) == ButtonEvent::None);
  assert(btn.sample(false, 3230) == ButtonEvent::ShortPress);
  assert(btn.shortCount == 1);
}

void testPlayCycle6AppsAndSingleButtonMenuWalk() {
  ButtonDebouncer btn;
  AppMenuController menu(AppId::Eyes1, 1);
  uint32_t t = 0;
  btn.sample(false, t);

  auto doTap = [&]() {
    t += 50; btn.sample(true, t);
    t += 35; btn.sample(true, t);
    t += 40; btn.sample(false, t);
    t += 35;
    const ButtonEvent ev = btn.sample(false, t);
    assert(ev == ButtonEvent::ShortPress);
    menu.handleButtonEvent(ev);
  };
  auto doHold = [&]() {
    t += 50; btn.sample(true, t);
    t += 35; btn.sample(true, t);
    t += 805;
    const ButtonEvent ev = btn.sample(true, t);
    assert(ev == ButtonEvent::LongHold);
    menu.handleButtonEvent(ev);
    // Keep held past threshold then release; must NOT leak a tap or extra hold!
    t += 100;
    assert(btn.sample(true, t) == ButtonEvent::None);
    t += 50;
    assert(btn.sample(false, t) == ButtonEvent::None);
    t += 35;
    assert(btn.sample(false, t) == ButtonEvent::None);
  };

  // Play taps cycle through all 6 runnable apps and wrap back to Eyes1.
  const AppId expectedOrder[6] = {
      AppId::Eyes2, AppId::Water, AppId::Orange, AppId::Nesso, AppId::Hello, AppId::Eyes1};
  for (int i = 0; i < 6; ++i) {
    doTap();
    assert(menu.playing());
    assert(menu.activeApp == expectedOrder[i]);
  }

  // Hold in Play opens Menu with canonical 7-item root order and focus=0 (RETURN TO PLAY).
  doHold();
  assert(!menu.playing());
  assert(menu.page == MenuPage::Root);
  assert(menu.focus == 0);
  assert(menu.itemCount() == 7);
  static constexpr const char* kExpectedRoot[7] = {
      "RETURN TO PLAY", "APPS", "PERSONALITY", "SOUND", "DISPLAY", "CONTROLS", "ABOUT"};
  for (unsigned i = 0; i < 7; ++i) {
    assert(std::strcmp(opentoy_tiny_ui::rootEntryLabel(i), kExpectedRoot[i]) == 0);
  }

  // Tap 7 times to verify wraparound back to 0, then tap once to APPS (1).
  for (int i = 0; i < 7; ++i) doTap();
  assert(menu.focus == 0);
  doTap();
  assert(menu.focus == 1);  // APPS
  doHold();
  assert(menu.page == MenuPage::Apps);
  assert(menu.focus == 0);

  // Navigate in APPS to an unavailable entry (index 6 = Nearby Buddy N/A), hold -> detail card, hold -> Back!
  for (int i = 0; i < 6; ++i) doTap();
  assert(menu.focus == 6);
  doHold();
  assert(menu.page == MenuPage::Apps && menu.detailCatalogIdx == 0);
  assert(menu.activeApp == AppId::Eyes1);  // Never launches unavailable entry.
  assert(menu.itemCount() == 1);
  doHold();  // Detail card has explicit BACK at index 0.
  assert(menu.page == MenuPage::Apps && menu.detailCatalogIdx == -1);
  assert(menu.focus == 6);

  // Reach BACK at end of APPS (index 10) and return to Root.
  for (int i = 0; i < 4; ++i) doTap();
  assert(menu.focus == menu.itemCount() - 1u);
  doHold();
  assert(menu.page == MenuPage::Root);

  // Walk every other submenu and confirm explicit Back returns to Root,
  // plus Display -> Performance mode & restore without cycling app on release!
  // Root -> Personality (2)
  doTap(); doTap();
  assert(menu.focus == 2);
  doHold();
  assert(menu.page == MenuPage::Personality);
  // Select Dreamy (index 1) -> sets persona=2 and returns to Root.
  doTap();
  doHold();
  assert(menu.persona == 2 && menu.page == MenuPage::Root);

  // Root -> Sound (3) -> Back (last item)
  for (int i = 0; i < 3; ++i) doTap();
  assert(menu.focus == 3);
  doHold();
  assert(menu.page == MenuPage::Sound);
  for (unsigned i = 0; i + 1u < menu.itemCount(); ++i) doTap();
  doHold();
  assert(menu.page == MenuPage::Root);

  // Root -> Controls (5) -> Back (last item)
  for (int i = 0; i < 5; ++i) doTap();
  assert(menu.focus == 5);
  doHold();
  assert(menu.page == MenuPage::Controls);
  for (unsigned i = 0; i + 1u < menu.itemCount(); ++i) doTap();
  doHold();
  assert(menu.page == MenuPage::Root);

  // Root -> About (6) -> Back (last item)
  for (int i = 0; i < 6; ++i) doTap();
  assert(menu.focus == 6);
  doHold();
  assert(menu.page == MenuPage::About);
  for (unsigned i = 0; i + 1u < menu.itemCount(); ++i) doTap();
  doHold();
  assert(menu.page == MenuPage::Root);

  // Root -> Display (4) -> Performance Mode (index 0).
  for (int i = 0; i < 4; ++i) doTap();
  assert(menu.focus == 4);
  doHold();
  assert(menu.page == MenuPage::Display);
  assert(menu.focus == 0);
  const AppId beforePerf = menu.activeApp;
  doHold();  // Select PERFORMANCE MODE -> enters Play with headerVisible=false, no app cycle on release!
  assert(menu.playing());
  assert(!menu.headerVisible);
  assert(menu.activeApp == beforePerf);

  // Holding BOOT >= 800 ms in Performance mode restores header AND opens Menu without cycling app!
  doHold();
  assert(!menu.playing());
  assert(menu.headerVisible);
  assert(menu.page == MenuPage::Root);
  assert(menu.activeApp == beforePerf);

  // Root -> Return to play (index 0).
  assert(menu.focus == 0);
  doHold();
  assert(menu.playing() && menu.headerVisible);
}

void testDiagInjectorGoesThroughDebouncer() {
  ButtonDebouncer btn;
  ButtonDebouncer::DiagInjector inj;
  AppMenuController menu(AppId::Eyes1, 1);
  uint32_t t = 0;
  btn.sample(false, t);

  inj.startTap(t);
  while (inj.active()) {
    t += 5;
    const ButtonEvent ev = btn.sample(inj.sampleSyntheticPressed(t), t);
    if (ev != ButtonEvent::None) menu.handleButtonEvent(ev);
  }
  assert(menu.playing() && menu.activeApp == AppId::Eyes2);

  inj.startHold(t);
  while (inj.active()) {
    t += 5;
    const ButtonEvent ev = btn.sample(inj.sampleSyntheticPressed(t), t);
    if (ev != ButtonEvent::None) menu.handleButtonEvent(ev);
  }
  assert(!menu.playing() && menu.page == MenuPage::Root);
}

}  // namespace

int main() {
  testDebounceAndShortVsLong();
  testBootHeldIgnoredUntilRelease();
  testPlayCycle6AppsAndSingleButtonMenuWalk();
  testDiagInjectorGoesThroughDebouncer();
  std::puts("PASS waveshare-1.47b single-button debounce, boot-held gate, wrap, Back reachability, Performance restore, and diag injector");
  return 0;
}
