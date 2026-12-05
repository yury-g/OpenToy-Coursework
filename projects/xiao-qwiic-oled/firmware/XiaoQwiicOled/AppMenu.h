// SPDX-License-Identifier: MIT
#pragma once
#include "Controls.h"
#include "I2cMuxOled.h"
#include "Lsm6ds3trcImu.h"
#include "Metadata.h"
#include "MonoCanvas.h"
#include "Personality.h"
#include "SeesawGamepad.h"
#include "TinyFont3x5.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>

namespace xiao_qwiic {

// Common Menu + Gamepad Input Controller for XIAO ESP32-S3 + Qwiic OLED + QT Gamepad (#5743).
// Reuses FeatherMenu.h's stationary Select+Start >= 800 ms Menu/Restore disambiguation,
// short-chord (< 800 ms) release blink pulse, and opentoy_tiny_ui::MenuPage 7-item order:
//   Return to play, Apps, Personality, Sound, Display, Controls, About.
class AppMenuController {
 public:
  static constexpr uint32_t kMenuHoldMs = 800;
  static constexpr uint32_t kBlinkPulseMs = 180;
  static constexpr uint32_t kStickRepeatDelayMs = 380;
  static constexpr uint32_t kStickRepeatRateMs = 140;
  static constexpr int kStickNavThreshold = 45;
  static constexpr uint8_t kVisibleRows = 3;

  opentoy_tiny_ui::MenuPage page = opentoy_tiny_ui::MenuPage::Play;
  AppId activeApp = AppId::Eyes1;
  unsigned persona = 1;  // Default: Curious (personality 1).
  unsigned focus = 0;
  unsigned scroll = 0;
  int detailCatalogIdx = -1;
  bool headerVisible = true;  // Default ON at normal boot (APP-STATUS-BAR.md).
  uint32_t blinkPulseUntilMs = 0;
  uint32_t epoch = 1;

  // Set when Menu triggers a side-effect for the host controller (app switch / swap / IMU axis).
  bool swapRequested = false;
  bool imuAxisCycleRequested = false;

  explicit AppMenuController(AppId initialApp = AppId::Eyes1, unsigned initialPersona = 1)
      : activeApp(initialApp), persona(initialPersona < 4 ? initialPersona : 1) {}

  bool playing() const { return page == opentoy_tiny_ui::MenuPage::Play; }

  bool acceptsPlayInput() const { return playing() && !waitPadRelease_; }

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

  void togglePerformance() {
    if (playing() && headerVisible) {
      headerVisible = false;
      enterPage();
    } else {
      openMenu();
    }
  }

  void enterPerformance() {
    headerVisible = false;
    page = opentoy_tiny_ui::MenuPage::Play;
    detailCatalogIdx = -1;
    enterPage();
  }

  void selectApp(AppId nextApp) {
    activeApp = nextApp;
    blinkPulseUntilMs = 0;
    closeToPlay();
  }

  void setPersona(unsigned nextPersona) {
    if (nextPersona < 4) {
      persona = nextPersona;
      ++epoch;
    }
  }

  void back() {
    using opentoy_tiny_ui::MenuPage;
    if (page == MenuPage::Apps && detailCatalogIdx >= 0) {
      const unsigned savedFocus = unsigned(kRunnableAppCount + size_t(detailCatalogIdx));
      detailCatalogIdx = -1;
      focus = savedFocus;
      clampScroll();
      waitPadRelease_ = true;
      prevStickDir_ = 0;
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
        waitPadRelease_ = true;
        prevStickDir_ = 0;
        ++epoch;
        return;
      }
      back();
      return;
    }

    if (page == MenuPage::Personality) {
      if (activeApp == AppId::Eyes1) {
        // Order: Curious (1), Dreamy (2), Cheeky (3), Classic (0), Back.
        static constexpr unsigned kPersonaMap[4] = {1u, 2u, 3u, 0u};
        if (focus < 4u) {
          persona = kPersonaMap[focus];
          page = MenuPage::Root;
          enterPage();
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
        swapRequested = true;
        ++epoch;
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

    // Sound / Controls: last row is BACK; other informational rows are safe no-ops.
    if (focus + 1u == itemCount()) {
      back();
    }
  }

  void loseInput() {
    chordActive_ = false;
    chordOpenedMenu_ = false;
    waitPadRelease_ = false;
    prevPadButtons_ = 0;
    prevStickDir_ = 0;
    stickNextRepeatMs_ = 0;
  }

  // Processes gamepad state and returns filtered buttons safe to forward to active Play app.
  uint32_t update(int padX,
                  int padY,
                  uint32_t padButtons,
                  bool padValid,
                  uint32_t disconnectGen,
                  uint32_t nowMs) {
    if (disconnectGen != lastDisconnectGen_) {
      lastDisconnectGen_ = disconnectGen;
      loseInput();
      sawDisconnect_ = true;
    }

    if (!padValid) {
      loseInput();
      sawDisconnect_ = true;
      return 0;
    }

    const bool neutralStick =
        (feather_face::Controls::axis(padX) == 0 && feather_face::Controls::axis(padY) == 0);
    const bool allReleased = (padButtons == 0 && neutralStick);

    // Ignore inputs already held at boot or across a disconnect/reconnect until released.
    if (!padInited_ || sawDisconnect_) {
      padInited_ = true;
      sawDisconnect_ = false;
      if (!allReleased) {
        waitPadRelease_ = true;
      }
    }

    if (waitPadRelease_) {
      if (allReleased) {
        waitPadRelease_ = false;
        prevPadButtons_ = 0;
        prevStickDir_ = 0;
        stickNextRepeatMs_ = 0;
      } else {
        prevPadButtons_ = padButtons;
        return 0;
      }
    }

    if (playing()) {
      const uint32_t selStartMask = feather_face::SELECT | feather_face::START;
      const bool selStart = (padButtons & selStartMask) == selStartMask;
      const bool stationary =
          neutralStick &&
          (padButtons & (feather_face::A | feather_face::B | feather_face::X | feather_face::Y)) == 0;

      if (selStart && stationary) {
        if (!chordActive_) {
          chordActive_ = true;
          chordOpenedMenu_ = false;
          chordStartMs_ = nowMs;
        } else if (!chordOpenedMenu_ && uint32_t(nowMs - chordStartMs_) >= kMenuHoldMs) {
          chordOpenedMenu_ = true;
          openMenu();
          prevPadButtons_ = padButtons;
          return 0;
        }
        prevPadButtons_ = padButtons;
        // Withhold SELECT|START while disambiguating so no blink leaks into Menu.
        return padButtons & ~selStartMask;
      }

      if (chordActive_) {
        const bool wasShort = !chordOpenedMenu_;
        chordActive_ = false;
        chordOpenedMenu_ = false;
        if (wasShort && !selStart) {
          blinkPulseUntilMs = nowMs + kBlinkPulseMs;
          ++epoch;
        }
      }

      prevPadButtons_ = padButtons;
      return padButtons;
    }

    // Menu is open: handle stick up/down (deadzone + repeat) and A (Select) / B (Back).
    const int ay = feather_face::Controls::axis(padY);
    const int dir = (ay < -kStickNavThreshold) ? -1 : (ay > kStickNavThreshold) ? 1 : 0;
    if (dir == 0) {
      prevStickDir_ = 0;
      stickNextRepeatMs_ = 0;
    } else if (dir != prevStickDir_) {
      prevStickDir_ = dir;
      if (dir < 0) prevItem();
      else nextItem();
      stickNextRepeatMs_ = nowMs + kStickRepeatDelayMs;
    } else if (int32_t(nowMs - stickNextRepeatMs_) >= 0) {
      if (dir < 0) prevItem();
      else nextItem();
      stickNextRepeatMs_ = nowMs + kStickRepeatRateMs;
    }

    const uint32_t pressed = padButtons & ~prevPadButtons_;
    prevPadButtons_ = padButtons;
    if (pressed & feather_face::A) {
      selectFocused();
    } else if (pressed & feather_face::B) {
      back();
    }
    return 0;
  }

  unsigned itemCount() const {
    using opentoy_tiny_ui::MenuPage;
    switch (page) {
      case MenuPage::Root: return 7;
      case MenuPage::Apps:
        return detailCatalogIdx >= 0 ? 1u : unsigned(kRunnableAppCount + kUnavailableAppCount + 1u);
      case MenuPage::Personality:
        return activeApp == AppId::Eyes1 ? 5u : 3u;
      case MenuPage::Sound: return 3u;
      case MenuPage::Display: return 4u;
      case MenuPage::Controls: return 10u;
      case MenuPage::About: return 11u;
      case MenuPage::Play: return 0u;
    }
    return 1u;
  }

 private:
  void enterPage() {
    ++epoch;
    focus = 0;
    scroll = 0;
    waitPadRelease_ = true;
    prevStickDir_ = 0;
    stickNextRepeatMs_ = 0;
  }

  void clampScroll() {
    const unsigned n = itemCount();
    const unsigned maxScroll = (n > kVisibleRows) ? (n - kVisibleRows) : 0u;
    if (focus < scroll) scroll = focus;
    if (focus >= scroll + kVisibleRows) scroll = focus - kVisibleRows + 1u;
    if (scroll > maxScroll) scroll = maxScroll;
  }

  bool padInited_ = false;
  bool sawDisconnect_ = false;
  bool chordActive_ = false;
  bool chordOpenedMenu_ = false;
  bool waitPadRelease_ = false;
  uint32_t chordStartMs_ = 0;
  uint32_t prevPadButtons_ = 0;
  int prevStickDir_ = 0;
  uint32_t stickNextRepeatMs_ = 0;
  uint32_t lastDisconnectGen_ = 0;
};

struct MenuRenderContext {
  const Sh1106MuxController* displays = nullptr;
  const SeesawGamepadController* gamepad = nullptr;
  const Lsm6ds3trcImuController* imu = nullptr;
  uint32_t nowMs = 0;
};

// Renders the 128x64 monochrome Common Menu below the 2-row status header (y >= 16)
// so both screens mirror crisp scrollable items with strong monochrome contrast.
inline void renderMonoMenuOverlay(uint8_t* mono,
                                  const AppMenuController& ui,
                                  const MenuRenderContext& ctx) {
  if (!mono || ui.playing()) return;
  using opentoy_tiny_ui::MenuPage;

  // Clear menu region below the 2-row header (y=0..15 holds status overlay).
  fillMonoRect(mono, 0, 16, kWidth, kHeight - 16, false);

  auto drawTitle = [&](const char* title, unsigned cur, unsigned total) {
    drawMonoText3x5(mono, 2, 17, title, true, 1, 92);
    if (total > 0) {
      char countBuf[12] = {};
      std::snprintf(countBuf, sizeof(countBuf), "%u/%u", cur, total);
      const int cw = opentoy_tiny_ui::textWidth3x5(countBuf, 1);
      drawMonoText3x5(mono, kWidth - 2 - cw, 17, countBuf, true, 1);
    }
    fillMonoRect(mono, 0, 23, kWidth, 1, true);
  };

  auto drawRow = [&](unsigned slot, const char* label, bool focused, bool activeMark, bool dimBorder) {
    const int y = 25 + int(slot) * 13;
    if (focused) {
      fillMonoRect(mono, 2, y, 119, 11, true);
      if (activeMark) {
        fillMonoRect(mono, 5, y + 3, 3, 5, false);
      }
      drawMonoText3x5(mono, activeMark ? 11 : 6, y + 3, label, false, 1, 119);
    } else {
      if (dimBorder) {
        drawMonoRect(mono, 2, y, 119, 11, true);
      }
      if (activeMark) {
        fillMonoRect(mono, 5, y + 3, 3, 5, true);
      }
      drawMonoText3x5(mono, activeMark ? 11 : 6, y + 3, label, true, 1, 119);
    }
  };

  auto drawScrollbar = [&](unsigned total, unsigned scrollPos) {
    if (total <= AppMenuController::kVisibleRows) return;
    const int trackX = 123;
    const int trackY = 26;
    const int trackH = 36;
    drawMonoRect(mono, trackX, trackY, 3, trackH, true);
    const int thumbH = std::max(6, (trackH - 2) * int(AppMenuController::kVisibleRows) / int(total));
    const unsigned maxScroll = total - AppMenuController::kVisibleRows;
    const int thumbY = trackY + 1 + ((trackH - 2 - thumbH) * int(scrollPos)) / int(maxScroll);
    fillMonoRect(mono, trackX + 1, thumbY, 1, thumbH, true);
  };

  const unsigned total = ui.itemCount();
  if (ui.page == MenuPage::Apps && ui.detailCatalogIdx >= 0) {
    const auto& entry = unavailableApp(size_t(ui.detailCatalogIdx));
    drawTitle("UNAVAILABLE APP", 0, 0);
    drawMonoText3x5(mono, 4, 26, entry.menuLabel, true, 1, 124);
    drawMonoText3x5(mono, 4, 34, entry.reasonLine1, true, 1, 124);
    drawMonoText3x5(mono, 4, 42, entry.reasonLine2, true, 1, 124);
    drawRow(2, "BACK", true, false, false);
    return;
  }

  const char* title = "MENU";
  switch (ui.page) {
    case MenuPage::Root: title = "MENU"; break;
    case MenuPage::Apps: title = "APPS"; break;
    case MenuPage::Personality: title = "PERSONALITY"; break;
    case MenuPage::Sound: title = "SOUND"; break;
    case MenuPage::Display: title = "DISPLAY"; break;
    case MenuPage::Controls: title = "CONTROLS"; break;
    case MenuPage::About: title = "ABOUT"; break;
    case MenuPage::Play: break;
  }
  drawTitle(title, ui.focus + 1u, total);

  char lineBuf[40] = {};
  for (unsigned slot = 0; slot < AppMenuController::kVisibleRows; ++slot) {
    const unsigned idx = ui.scroll + slot;
    if (idx >= total) break;
    const bool focused = (idx == ui.focus);
    bool activeMark = false;
    const char* label = "";

    if (ui.page == MenuPage::Root) {
      label = opentoy_tiny_ui::rootEntryLabel(idx);
    } else if (ui.page == MenuPage::Apps) {
      if (idx < kRunnableAppCount) {
        const AppId id = AppId(idx);
        label = appMenuLabel(id);
        activeMark = (ui.activeApp == id);
      } else if (idx < kRunnableAppCount + kUnavailableAppCount) {
        label = unavailableApp(idx - kRunnableAppCount).menuLabel;
      } else {
        label = "BACK";
      }
    } else if (ui.page == MenuPage::Personality) {
      if (ui.activeApp == AppId::Eyes1) {
        static constexpr unsigned kPersonaMap[4] = {1u, 2u, 3u, 0u};
        if (idx < 4u) {
          const unsigned pid = kPersonaMap[idx];
          label = feather_face::personality(pid).name;
          activeMark = (ui.persona == pid);
        } else {
          label = "BACK";
        }
      } else {
        if (idx == 0u) label = "EYES 1 ONLY";
        else if (idx == 1u) label = "OPEN EYES 1";
        else label = "BACK";
      }
    } else if (ui.page == MenuPage::Sound) {
      if (idx == 0u) label = "NO SPEAKER OR MIC";
      else if (idx == 1u) label = "NO AUDIO HARDWARE";
      else label = "BACK";
    } else if (ui.page == MenuPage::Display) {
      if (idx == 0u) {
        label = "PERFORMANCE MODE";
      } else if (idx == 1u) {
        if (ctx.displays && ctx.displays->discovery.displayCount >= 2) {
          std::snprintf(lineBuf, sizeof(lineBuf), "SWAP EYES: %s",
                        ctx.displays->swapped ? "R/L" : "L/R");
        } else {
          std::snprintf(lineBuf, sizeof(lineBuf), "SWAP EYES: 1 OLED");
        }
        label = lineBuf;
        activeMark = (ctx.displays && ctx.displays->swapped);
      } else if (idx == 2u) {
        const ImuAxisRotation rot = ctx.imu ? ctx.imu->axisRotation : ImuAxisRotation::Deg0;
        std::snprintf(lineBuf, sizeof(lineBuf), "IMU AXIS: %s", imuAxisRotationName(rot));
        label = lineBuf;
      } else {
        label = "BACK";
      }
    } else if (ui.page == MenuPage::Controls) {
      static constexpr const char* kControlLines[10] = {
          "HOLD SEL-ST 0.8S: MENU",
          "TAP SEL-START: BLINK",
          "NAV: STICK  A:OK  B:BACK",
          "EYES1: STICK/ABXY/WINKS",
          "EYES2: STICK/MODS/ABXY",
          "WATER: IMU/STICK/A/B/X",
          "ORANGE: IMU/X-A-Y-B",
          "NESSO: IMU/X-A-Y-B",
          "BOOT/RESET: RECOVERY",
          "BACK",
      };
      label = kControlLines[idx];
    } else if (ui.page == MenuPage::About) {
      const bool imuOk = ctx.imu && ctx.imu->isMotionValid(ctx.nowMs);
      const bool padOk = ctx.gamepad && ctx.gamepad->stats.connected;
      switch (idx) {
        case 0:
          std::snprintf(lineBuf, sizeof(lineBuf), "%s V%s %s",
                        appShortName(ui.activeApp), version, created);
          label = lineBuf;
          break;
        case 1:
          label = (ctx.displays && ctx.displays->discovery.displayCount >= 4)
              ? "XIAO S3 SH1106+1306"
              : "XIAO ESP32-S3 SH1106";
          break;
        case 2:
          label = "BAT --  NO GAUGE/ADC";
          break;
        case 3:
          if (ctx.displays) {
            const char* modeTag =
                ctx.displays->discovery.displayCount == 7 ? "HEPTA" :
                ctx.displays->discovery.displayCount == 6 ? "HEXA" :
                ctx.displays->discovery.displayCount == 5 ? "PENTA" :
                ctx.displays->discovery.displayCount == 4 ? "QUAD" :
                ctx.displays->discovery.displayCount == 3 ? "TRIPLE" :
                ctx.displays->discovery.displayCount == 2 ? "DUAL" :
                ctx.displays->discovery.displayCount == 1 ? "SINGLE" : "NONE";
            std::snprintf(lineBuf, sizeof(lineBuf), "OLED:%u %s",
                          unsigned(ctx.displays->readyCount()), modeTag);
          } else {
            std::snprintf(lineBuf, sizeof(lineBuf), "OLED: UNKNOWN");
          }
          label = lineBuf;
          break;
        case 4:
          std::snprintf(lineBuf, sizeof(lineBuf), "PAD 5743: %s",
                        padOk ? "OK" : (ctx.gamepad ? gamepadStatusName(ctx.gamepad->discovery.status) : "NONE"));
          label = lineBuf;
          break;
        case 5:
          if (!ctx.imu) {
            label = "IMU 6A: NONE";
          } else if (imuOk) {
            std::snprintf(lineBuf, sizeof(lineBuf), "IMU 6A OK %02X",
                          ctx.imu->discovery.selected.addr);
            label = lineBuf;
          } else {
            std::snprintf(lineBuf, sizeof(lineBuf), "IMU: %s",
                          imuStatusName(ctx.imu->discovery.status));
            label = lineBuf;
          }
          break;
        case 6:
          if (ctx.imu && ctx.imu->discovery.hasSelected) {
            if (ctx.imu->discovery.selected.location == ImuLocation::Root) {
              std::snprintf(lineBuf, sizeof(lineBuf), "IMU LOC: ROOT 0X%02X",
                            ctx.imu->discovery.selected.addr);
            } else {
              std::snprintf(lineBuf, sizeof(lineBuf), "IMU LOC: CH%u 0X%02X",
                            unsigned(ctx.imu->discovery.selected.channel),
                            ctx.imu->discovery.selected.addr);
            }
          } else {
            std::snprintf(lineBuf, sizeof(lineBuf), "IMU LOC: NONE");
          }
          label = lineBuf;
          break;
        case 7:
          if (imuOk) {
            float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
            ctx.imu->mappedMotion(ax, ay, az, gx, gy, gz, spin);
            std::snprintf(lineBuf, sizeof(lineBuf), "A % .1f % .1f % .1fG", ax, ay, az);
          } else {
            std::snprintf(lineBuf, sizeof(lineBuf), "ACCEL: OFFLINE");
          }
          label = lineBuf;
          break;
        case 8:
          if (imuOk) {
            float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
            ctx.imu->mappedMotion(ax, ay, az, gx, gy, gz, spin);
            std::snprintf(lineBuf, sizeof(lineBuf), "G % .0f % .0f % .0f", gx, gy, gz);
          } else {
            std::snprintf(lineBuf, sizeof(lineBuf), "GYRO: OFFLINE");
          }
          label = lineBuf;
          break;
        case 9:
          label = "LAUNCH HELLO DIAG";
          break;
        default:
          label = "BACK";
          break;
      }
    }

    drawRow(slot, label, focused, activeMark, false);
  }
  drawScrollbar(total, ui.scroll);
}

}  // namespace xiao_qwiic
