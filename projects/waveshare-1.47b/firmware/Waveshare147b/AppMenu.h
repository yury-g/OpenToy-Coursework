// SPDX-License-Identifier: MIT
#pragma once
#include "BoardAxes.h"
#include "ButtonInput.h"
#include "Metadata.h"
#include "Personality.h"
#include "TinyFont3x5.h"
#include <cstdint>

namespace ws147b {

// Single-button Common Menu controller for Waveshare ESP32-S3-LCD-1.47B:
// - Play: short tap cycles the 6 runnable apps; hold >= 800 ms opens Menu (and restores status bar).
// - Menu: short tap moves Next (with wraparound); hold >= 800 ms selects once (release-gated).
// - Canonical Root order: Return to play, Apps, Personality, Sound, Display, Controls, About.
// - Every submenu and detail card includes an explicit Back entry.
class AppMenuController {
 public:
  static constexpr uint8_t kVisibleRows = 4;

  opentoy_tiny_ui::MenuPage page = opentoy_tiny_ui::MenuPage::Play;
  AppId activeApp = AppId::Eyes1;
  unsigned persona = 1;  // Default: Curious (personality 1).
  unsigned focus = 0;
  unsigned scroll = 0;
  int detailCatalogIdx = -1;
  bool headerVisible = true;  // Default ON at normal boot (APP-STATUS-BAR.md).
  DisplayOrientation orientation = DisplayOrientation::Rot1;
  uint32_t epoch = 1;

  bool imuAxisCycleRequested = false;
  bool orientationChanged = false;
  unsigned pokeRequestMask = 0;

  explicit AppMenuController(AppId initialApp = AppId::Eyes1, unsigned initialPersona = 1)
      : activeApp(initialApp), persona(initialPersona < 4 ? initialPersona : 1) {}

  bool playing() const { return page == opentoy_tiny_ui::MenuPage::Play; }

  void openMenu() {
    headerVisible = true;
    page = opentoy_tiny_ui::MenuPage::Root;
    detailCatalogIdx = -1;
    enterPage();
  }

  void closeToPlay() {
    page = opentoy_tiny_ui::MenuPage::Play;
    detailCatalogIdx = -1;
    enterPage();
  }

  void enterPerformance() {
    headerVisible = false;
    page = opentoy_tiny_ui::MenuPage::Play;
    detailCatalogIdx = -1;
    enterPage();
  }

  void togglePerformance() {
    if (playing() && headerVisible) {
      enterPerformance();
    } else if (playing() && !headerVisible) {
      openMenu();
    } else {
      enterPerformance();
    }
  }

  void selectApp(AppId nextApp) {
    activeApp = nextApp;
    closeToPlay();
  }

  void cycleNextApp() {
    const size_t nextIdx = (size_t(activeApp) + 1u) % kRunnableAppCount;
    activeApp = AppId(nextIdx);
    ++epoch;
  }

  void setPersona(unsigned nextPersona) {
    if (nextPersona < 4u) {
      persona = nextPersona;
      ++epoch;
    }
  }

  void toggleOrientation() {
    orientation = flippedOrientation(orientation);
    orientationChanged = true;
    ++epoch;
  }

  void back() {
    using opentoy_tiny_ui::MenuPage;
    if (page == MenuPage::Apps && detailCatalogIdx >= 0) {
      const unsigned savedFocus = unsigned(kRunnableAppCount + size_t(detailCatalogIdx));
      detailCatalogIdx = -1;
      focus = savedFocus;
      clampScroll();
      ++epoch;
      return;
    }
    if (page == MenuPage::Root) {
      closeToPlay();
    } else if (page != MenuPage::Play) {
      page = MenuPage::Root;
      enterPage();
    }
  }

  void nextItem() {
    const unsigned n = itemCount();
    if (n == 0) return;
    focus = (focus + 1u) % n;
    clampScroll();
    ++epoch;
  }

  void prevItem() {
    const unsigned n = itemCount();
    if (n == 0) return;
    focus = (focus + n - 1u) % n;
    clampScroll();
    ++epoch;
  }

  void selectFocused() {
    using opentoy_tiny_ui::MenuPage;
    if (page == MenuPage::Root) {
      switch (focus) {
        case 0: closeToPlay(); break;
        case 1: page = MenuPage::Apps; enterPage(); break;
        case 2: page = MenuPage::Personality; enterPage(); break;
        case 3: page = MenuPage::Sound; enterPage(); break;
        case 4: page = MenuPage::Display; enterPage(); break;
        case 5: page = MenuPage::Controls; enterPage(); break;
        case 6: page = MenuPage::About; enterPage(); break;
      }
      return;
    }

    if (page == MenuPage::Apps) {
      if (detailCatalogIdx >= 0) {
        back();
        return;
      }
      if (focus < kRunnableAppCount) {
        selectApp(AppId(focus));
        return;
      }
      const size_t unavailIdx = size_t(focus) - kRunnableAppCount;
      if (unavailIdx < kUnavailableAppCount) {
        detailCatalogIdx = int(unavailIdx);
        focus = 0;
        scroll = 0;
        ++epoch;
        return;
      }
      back();
      return;
    }

    if (page == MenuPage::Personality) {
      if (activeApp == AppId::Eyes1) {
        static constexpr unsigned kPersonaMap[4] = {1u, 2u, 3u, 0u};
        if (focus < 4u) {
          persona = kPersonaMap[focus];
          page = MenuPage::Root;
          enterPage();
        } else if (focus == 4u) {
          pokeRequestMask = 3u;
          closeToPlay();
        } else {
          back();
        }
      } else {
        if (focus == 1u) {
          selectApp(AppId::Eyes1);
        } else if (focus == 2u) {
          back();
        }
      }
      return;
    }

    if (page == MenuPage::Display) {
      if (focus == 0u) {
        enterPerformance();
      } else if (focus == 1u) {
        toggleOrientation();
      } else if (focus == 2u) {
        imuAxisCycleRequested = true;
        ++epoch;
      } else {
        back();
      }
      return;
    }

    if (page == MenuPage::About) {
      if (focus + 2u == itemCount()) {
        selectApp(AppId::Hello);
      } else if (focus + 1u == itemCount()) {
        back();
      }
      return;
    }

    // Sound / Controls: last row is BACK; informational rows are safe no-ops.
    if (focus + 1u == itemCount()) {
      back();
    }
  }

  void handleButtonEvent(ButtonEvent ev) {
    if (ev == ButtonEvent::None) return;
    if (playing()) {
      if (ev == ButtonEvent::ShortPress) {
        cycleNextApp();
      } else if (ev == ButtonEvent::LongHold) {
        openMenu();
      }
      return;
    }
    if (ev == ButtonEvent::ShortPress) {
      nextItem();
    } else if (ev == ButtonEvent::LongHold) {
      selectFocused();
    }
  }

  unsigned itemCount() const {
    using opentoy_tiny_ui::MenuPage;
    switch (page) {
      case MenuPage::Root: return 7;
      case MenuPage::Apps:
        return detailCatalogIdx >= 0 ? 1u : unsigned(kRunnableAppCount + kUnavailableAppCount + 1u);
      case MenuPage::Personality:
        return activeApp == AppId::Eyes1 ? 6u : 3u;
      case MenuPage::Sound: return 3u;
      case MenuPage::Display: return 4u;
      case MenuPage::Controls: return 9u;
      case MenuPage::About: return 10u;
      case MenuPage::Play: return 0u;
    }
    return 1u;
  }

 private:
  void enterPage() {
    ++epoch;
    focus = 0;
    scroll = 0;
  }

  void clampScroll() {
    const unsigned n = itemCount();
    const unsigned maxScroll = (n > kVisibleRows) ? (n - kVisibleRows) : 0u;
    if (focus < scroll) scroll = focus;
    if (focus >= scroll + kVisibleRows) scroll = focus - kVisibleRows + 1u;
    if (scroll > maxScroll) scroll = maxScroll;
  }
};

}  // namespace ws147b
