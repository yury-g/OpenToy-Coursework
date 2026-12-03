// SPDX-License-Identifier: MIT
#include "../firmware/RoadChase/Metadata.h"
#include "../firmware/RoadChase/controls/RoadChaseControllers.h"
#include "../firmware/RoadChase/core/RoadChaseCore.h"
#include "../firmware/RoadChase/core/RoadChaseScheduler.h"
#include "../firmware/RoadChase/panel/PanelPacking.h"
#include "../firmware/RoadChase/renderer/RoadChaseRenderer.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
using namespace road_chase;

class SimI2cBus final : public I2cBus {
 public:
  bool stickOnline = true;
  uint16_t rawX = 512;
  uint16_t rawY = 512;
  bool clickDown = false;

  bool padOnline = true;
  uint32_t padDownMask = 0;
  uint16_t padRawX = 512;
  uint16_t padRawY = 512;

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    (void)data;
    (void)len;
    return addr == kPadAddr && padOnline;
  }

  bool writeRead(uint8_t addr,
                 const uint8_t* tx,
                 size_t txLen,
                 uint8_t* rx,
                 size_t rxLen,
                 uint32_t) override {
    if (addr == kStickAddr && stickOnline && txLen == 1 && tx[0] == 0x00 && rxLen == 8) {
      rx[0] = kStickExpectedId;
      rx[1] = 2;
      rx[2] = 6;
      rx[3] = uint8_t((rawX << 6) >> 8);
      rx[4] = uint8_t((rawX << 6) & 0xC0);
      rx[5] = uint8_t((rawY << 6) >> 8);
      rx[6] = uint8_t((rawY << 6) & 0xC0);
      rx[7] = clickDown ? 0x00 : 0x01;
      return true;
    }
    if (addr == kPadAddr && padOnline && txLen == 2) {
      if (tx[0] == 0x00 && tx[1] == 0x02 && rxLen == 4) {
        rx[0] = uint8_t(kPadExpectedProduct >> 8);
        rx[1] = uint8_t(kPadExpectedProduct & 0xFF);
        rx[2] = 0x20;
        rx[3] = 0x26;
        return true;
      }
      if (tx[0] == 0x01 && tx[1] == 0x04 && rxLen == 4) {
        const uint32_t levels = ~padDownMask;
        rx[0] = uint8_t((levels >> 24) & 0xFF);
        rx[1] = uint8_t((levels >> 16) & 0xFF);
        rx[2] = uint8_t((levels >> 8) & 0xFF);
        rx[3] = uint8_t(levels & 0xFF);
        return true;
      }
      if (tx[0] == kSeesawAdcBase &&
          tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinX) && rxLen == 2) {
        rx[0] = uint8_t(padRawX >> 8);
        rx[1] = uint8_t(padRawX & 0xFF);
        return true;
      }
      if (tx[0] == kSeesawAdcBase &&
          tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinY) && rxLen == 2) {
        rx[0] = uint8_t(padRawY >> 8);
        rx[1] = uint8_t(padRawY & 0xFF);
        return true;
      }
    }
    return false;
  }

  void delayUs(uint32_t) override {}
};

constexpr uint8_t kBridgePadPins[6] = {
    kPinA, kPinB, kPinX, kPinY, kPinSelect, kPinStart,
};
constexpr uint32_t kVirtualMinPressMs = 40;

struct RoadChaseSimulator {
  SimI2cBus bus;
  RoadChaseControllers controllers;
  RoadChaseScheduler scheduler;
  RoadChaseSynth synth;
  AudioStats hostAudioStats{};
  uint32_t lastAudioSeq = 0;
  std::vector<int16_t> recentPcm;
  RoadChaseSnapshot activeSnap;
  RoadChaseSnapshot presentedSnap;
  DisplayFrame renderedFrame;
  DisplayFrame presentedFrame;

  uint32_t nowMs = 0;
  uint32_t lastPresentedHash = 0;
  bool havePresented = false;

  bool transferInFlight = false;
  uint32_t transferStartMs = 0;
  uint32_t transferBusyUntilMs = 0;
  uint32_t pendingTransferDurationMs = 0;
  uint32_t simFrameIndex = 0;

  int baseTransferMs = 16;
  int stallTransferMs = 0;
  int stallEveryN = 0;

  bool demoActive = false;
  uint32_t demoElapsedMs = 0;
  bool demoSpawnedSetpiece = false;
  bool demoSpawnedSmokePursuer = false;
  bool demoSpawnedVan = false;

  uint16_t userRawX = 512;
  uint16_t userRawY = 512;
  bool userClick = false;
  bool userStickOnline = true;
  uint32_t userPadMask = 0;
  uint16_t userPadRawX = 512;
  uint16_t userPadRawY = 512;
  uint32_t padPulseRemainingMs[6]{};
  bool userPadOnline = true;

  void reset(uint32_t seed = 0x1234567u) {
    controllers = RoadChaseControllers{};
    nowMs = 0;
    scheduler.reset(0, seed);
    lastPresentedHash = 0;
    havePresented = false;
    transferInFlight = false;
    transferStartMs = 0;
    transferBusyUntilMs = 0;
    pendingTransferDurationMs = 0;
    simFrameIndex = 0;
    demoActive = false;
    demoElapsedMs = 0;
    demoSpawnedSetpiece = false;
    demoSpawnedSmokePursuer = false;
    demoSpawnedVan = false;

    userRawX = 512;
    userRawY = 512;
    userClick = false;
    userStickOnline = true;
    userPadMask = 0;
    userPadRawX = 512;
    userPadRawY = 512;
    for (int i = 0; i < 6; ++i) {
      padPulseRemainingMs[i] = 0;
    }
    userPadOnline = true;
    synth.reset(0x9E3779B9u);
    hostAudioStats = AudioStats{};
    hostAudioStats.initialized = true;
    hostAudioStats.ready = true;
    hostAudioStats.paEnabled = true;
    lastAudioSeq = 0;
    recentPcm.clear();

    applyBusInputs();
    StickSample s;
    PadEvents p;
    controllers.poll(nowMs, bus, s, p);
    scheduler.onInputPoll(nowMs, s, p);
    scheduler.takeSnapshot(nowMs, presentedSnap);
    renderDisplayFrame(presentedSnap, presentedFrame);
    lastPresentedHash = presentedFrame.fnv1aHash();
    havePresented = true;
    scheduler.completeDisplayFrame(nowMs, 0, true, presentedSnap);
  }

  void setUserPad(uint32_t downMask, bool online) {
    const uint32_t masked = downMask & kPadMask;
    if (!online) {
      for (int i = 0; i < 6; ++i) {
        padPulseRemainingMs[i] = 0;
      }
    } else {
      for (int i = 0; i < 6; ++i) {
        const uint32_t bit = 1u << kBridgePadPins[i];
        const bool rising = ((masked & bit) != 0u) && ((userPadMask & bit) == 0u);
        if (rising) {
          padPulseRemainingMs[i] = kVirtualMinPressMs;
          if (kBridgePadPins[i] == kPinSelect && ((masked & (1u << kPinStart)) == 0u)) {
            padPulseRemainingMs[5] = 0;
          } else if (kBridgePadPins[i] == kPinStart && ((masked & (1u << kPinSelect)) == 0u)) {
            padPulseRemainingMs[4] = 0;
          }
        }
      }
    }
    userPadMask = masked;
    userPadOnline = online;
  }

  void applyBusInputs() {
    if (!demoActive) {
      uint32_t pulseMask = 0;
      for (int i = 0; i < 6; ++i) {
        if (padPulseRemainingMs[i] > 0) {
          pulseMask |= (1u << kBridgePadPins[i]);
        }
      }
      bus.stickOnline = userStickOnline;
      bus.rawX = userRawX;
      bus.rawY = userRawY;
      bus.clickDown = userClick;
      bus.padOnline = userPadOnline;
      bus.padRawX = userPadRawX;
      bus.padRawY = userPadRawY;
      bus.padDownMask = userPadOnline ? ((userPadMask | pulseMask) & kPadMask) : 0u;
      return;
    }

    bus.stickOnline = true;
    bus.padOnline = true;
    bus.rawX = 512;
    bus.rawY = 512;
    bus.clickDown = false;
    bus.padRawX = 512;
    bus.padRawY = 512;
    bus.padDownMask = 0;

    const uint32_t t = demoElapsedMs;
    if (t >= 320 && t < 380) {
      bus.padDownMask = (1u << kPinSelect);  // Open Instructions (ST_HELP)
    } else if (t >= 760 && t < 820) {
      bus.padDownMask = (1u << kPinStart);   // Start Game (ST_PLAY)
    } else if (t >= 900 && t < 1800) {
      bus.rawX = 220;  // Accelerate + weave left toward lane 1
      bus.rawY = 760;
    } else if (t >= 1800 && t < 3100) {
      if (!demoSpawnedSetpiece && scheduler.game.state == ST_PLAY) {
        demoSpawnedSetpiece = true;
        scheduler.game.pl.invuln = 0.0f;
        if (Ent* g = scheduler.game.spawn(E_GUNNER, scheduler.game.pl.a + 5.2f, scheduler.game.pl.b)) {
          g->va = scheduler.game.pl.speed;
        }
        if (Ent* c = scheduler.game.spawn(E_CIV, scheduler.game.pl.a + 7.5f, RoadChaseGame::laneB(3))) {
          c->va = 3.5f;
        }
      }
      bus.rawX = 360;
      bus.rawY = 512;
      bus.clickDown = true;  // Forward twin cannon fire -> blasts Gunner!
      bus.padDownMask = (1u << kPinA);
    } else if (t >= 3200 && t < 4400) {
      if (!demoSpawnedSmokePursuer && scheduler.game.state == ST_PLAY) {
        demoSpawnedSmokePursuer = true;
        if (Ent* r = scheduler.game.spawn(E_RAMMER, scheduler.game.pl.a - 2.0f, scheduler.game.pl.b)) {
          r->va = scheduler.game.pl.speed + 2.0f;
        }
      }
      if (t >= 3260 && t < 3320) {
        bus.padDownMask = (1u << kPinX);  // Deploy Smoke Screen!
      } else if (t >= 3700 && t < 3760) {
        bus.padDownMask = (1u << kPinSelect);  // Cycle SMOKE -> OIL (Creative)
      } else if (t >= 3840 && t < 3900) {
        bus.padDownMask = (1u << kPinX);  // Drop Oil Slick!
      } else if (t >= 4120 && t < 4180) {
        bus.padDownMask = (1u << kPinSelect);  // Cycle OIL -> MISSILE (Creative)
      } else if (t >= 4240 && t < 4300) {
        bus.padDownMask = (1u << kPinX);  // Launch Missile!
      }
      bus.rawX = 340;
      bus.rawY = 300;  // Weave right while smoke billows behind!
    } else if (t >= 4500 && t < 5600) {
      if (!demoSpawnedVan && scheduler.game.state == ST_PLAY) {
        demoSpawnedVan = true;
        if (Ent* v = scheduler.game.spawn(E_VAN, scheduler.game.pl.a + 2.4f, scheduler.game.pl.b)) {
          v->va = scheduler.game.pl.speed - 2.2f;
        }
      }
      bus.rawX = 260;  // Dock into W Weapon Van rear!
    } else if (t >= 5700 && t < 5760) {
      bus.padDownMask = (1u << kPinY);  // Hide status overlay (Performance mode)
    } else if (t >= 6400 && t < 6460) {
      bus.padDownMask = (1u << kPinY);  // Restore status overlay
    } else if (t >= 6800) {
      demoActive = false;
    }
  }

  void stepOne10ms() {
    nowMs += kInputPeriodMs;
    if (demoActive) {
      demoElapsedMs += kInputPeriodMs;
    }
    applyBusInputs();

    StickSample stick;
    PadEvents pad;
    if (controllers.poll(nowMs, bus, stick, pad)) {
      scheduler.onInputPoll(nowMs, stick, pad);
    }

    AudioSyncSnapshot audSync{};
    scheduler.fillAudioSync(lastAudioSeq, audSync);
    synth.applySync(audSync);
    int16_t blk[160 * 2]{};
    synth.renderBlock(audSync, blk, 160);
    if (recentPcm.size() < size_t(kAudioSampleRate * 4)) {
      recentPcm.insert(recentPcm.end(), blk, blk + 160 * 2);
    }
    ++hostAudioStats.blocks;
    hostAudioStats.eventsPlayed = synth.eventsPlayed();
    hostAudioStats.lastPeakAbs = synth.lastPeakAbs();
    scheduler.setAudioStats(hostAudioStats);
    if (!demoActive) {
      for (int i = 0; i < 6; ++i) {
        if (padPulseRemainingMs[i] > kInputPeriodMs) {
          padPulseRemainingMs[i] -= kInputPeriodMs;
        } else {
          padPulseRemainingMs[i] = 0;
        }
      }
    }

    if (transferInFlight && int32_t(nowMs - transferBusyUntilMs) >= 0) {
      presentedFrame = renderedFrame;
      presentedSnap = activeSnap;
      lastPresentedHash = presentedFrame.fnv1aHash();
      havePresented = true;
      scheduler.completeDisplayFrame(nowMs, pendingTransferDurationMs, true, activeSnap);
      transferInFlight = false;
    }

    if (!transferInFlight && scheduler.shouldRunDisplay(nowMs)) {
      scheduler.takeSnapshot(nowMs, activeSnap);
      renderDisplayFrame(activeSnap, renderedFrame);
      const uint32_t hash = renderedFrame.fnv1aHash();
      if (!havePresented || hash != lastPresentedHash) {
        ++simFrameIndex;
        const bool isStall =
            (stallEveryN > 0) && ((simFrameIndex % uint32_t(stallEveryN)) == 0);
        const int xferMs = isStall ? stallTransferMs : baseTransferMs;
        if (xferMs <= 0) {
          presentedFrame = renderedFrame;
          presentedSnap = activeSnap;
          lastPresentedHash = hash;
          havePresented = true;
          scheduler.completeDisplayFrame(nowMs, 0, true, activeSnap);
        } else {
          transferInFlight = true;
          transferStartMs = nowMs;
          pendingTransferDurationMs = uint32_t(xferMs);
          transferBusyUntilMs = nowMs + pendingTransferDurationMs;
        }
      } else {
        scheduler.completeDisplayFrame(nowMs, 0, false, activeSnap);
      }
    }
  }

  void tick(uint32_t dtMs) {
    const uint32_t capped = std::min<uint32_t>(dtMs, 500u);
    const uint32_t steps =
        std::max<uint32_t>(1u, (capped + kInputPeriodMs - 1u) / kInputPeriodMs);
    for (uint32_t i = 0; i < steps; ++i) {
      stepOne10ms();
    }
  }
};

}  // namespace

extern "C" {

void* roadchase_sim_create() {
  auto* sim = new RoadChaseSimulator();
  sim->reset();
  return sim;
}

void roadchase_sim_destroy(void* ptr) {
  delete static_cast<RoadChaseSimulator*>(ptr);
}

void roadchase_sim_reset(void* ptr) {
  if (!ptr) return;
  static_cast<RoadChaseSimulator*>(ptr)->reset();
}

void roadchase_sim_action(void* ptr, int actionId) {
  if (!ptr) return;
  auto* sim = static_cast<RoadChaseSimulator*>(ptr);
  sim->demoActive = false;
  auto& g = sim->scheduler.game;
  // Direct ergonomic UI actions: 1=Start/Resume, 2=PauseToggle, 3=RestartGame, 4=HelpToggle,
  // 5=HudToggle, 6=WatchAUTO, 7=CycleCreativeGadget
  switch (actionId) {
    case 1:
      if (g.mode == MODE_AUTO) g.newGame(MODE_CREATIVE);
      else if (g.state == ST_PAUSE) g.state = ST_PLAY;
      else if (g.state != ST_PLAY) g.newGame(MODE_CREATIVE);
      break;
    case 2:
      if (g.state == ST_PLAY) g.state = ST_PAUSE;
      else if (g.state == ST_PAUSE) g.state = ST_PLAY;
      break;
    case 3:
      g.newGame(MODE_CREATIVE);
      break;
    case 4:
      if (g.mode == MODE_AUTO) {
        g.newGame(MODE_CREATIVE);
        g.state = ST_HELP;
      } else if (g.state == ST_TITLE) {
        g.state = ST_HELP;
      } else if (g.state == ST_HELP) {
        g.state = ST_TITLE;
      }
      break;
    case 5:
      g.toggleOverlay();
      break;
    case 6:
      g.newGame(MODE_AUTO);
      break;
    case 7:
      if (g.mode == MODE_CREATIVE && g.state == ST_PLAY) {
        g.pl.sp = (g.pl.sp == SP_SMOKE) ? SP_OIL : ((g.pl.sp == SP_OIL) ? SP_MISSILE : SP_SMOKE);
        g.pl.ammo = 3;
      }
      break;
    case 8:
      if (g.mode == MODE_NORMAL && g.state == ST_PLAY) {
        g.fuel = 18.0f;
      }
      break;
    case 9:
      g.newGame(MODE_NORMAL);
      g.fuel = 18.0f;
      break;
    default:
      break;
  }
}

void roadchase_sim_set_audio(void* ptr, int volume, int muted, int musicEnabled) {
  if (!ptr) return;
  auto* sim = static_cast<RoadChaseSimulator*>(ptr);
  auto& a = sim->scheduler.game.audio;
  const int clVol = std::max(0, std::min(int(kAudioMaxVolume), volume));
  a.volume = uint8_t(clVol);
  if (clVol > 0) a.lastNonZeroVolume = uint8_t(clVol);
  a.muted = (muted != 0) || (clVol == 0);
  a.musicEnabled = (musicEnabled != 0);
}

int roadchase_sim_pop_pcm(void* ptr, int16_t* outStereo, int maxFrames) {
  if (!ptr || !outStereo || maxFrames <= 0) return 0;
  auto* sim = static_cast<RoadChaseSimulator*>(ptr);
  const size_t availFrames = sim->recentPcm.size() / 2u;
  const size_t n = std::min(availFrames, size_t(maxFrames));
  if (n == 0) return 0;
  std::memcpy(outStereo, sim->recentPcm.data(), n * 2u * sizeof(int16_t));
  sim->recentPcm.erase(sim->recentPcm.begin(), sim->recentPcm.begin() + ptrdiff_t(n * 2u));
  return int(n);
}

int roadchase_sim_render_wav(void* ptr, const char* path, int volume) {
  if (!path) return 0;
  RoadChaseSynth wavSynth;
  wavSynth.reset(0x20261203u);
  AudioSyncSnapshot syn{};
  if (ptr) {
    const auto* sim = static_cast<const RoadChaseSimulator*>(ptr);
    syn.settings = sim->scheduler.game.audio;
  } else {
    syn.settings.resetDefaults();
  }
  if (volume >= 0) {
    syn.settings.volume = uint8_t(std::max(0, std::min(int(kAudioMaxVolume), volume)));
    syn.settings.muted = (syn.settings.volume == 0);
  }
  syn.musicShouldPlay = true;
  syn.engineShouldPlay = true;
  syn.engineSpeedNorm = 0.55f;

  // 3.0 s sample (48,000 frames @ 16 kHz stereo): 2.5 s music + SFX cues, 0.5 s strict mute tail.
  constexpr int kTotalBlocks = 187;
  std::vector<int16_t> fullPcm(size_t(kTotalBlocks * kAudioBlockFrames * 2), 0);
  for (int b = 0; b < kTotalBlocks; ++b) {
    syn.newEventCount = 0;
    if (b == 10) wavSynth.triggerSfx(SFX_CANNON);
    if (b == 30) wavSynth.triggerSfx(SFX_SMOKE);
    if (b == 60) wavSynth.triggerSfx(SFX_VAN_SUPPLY);
    if (b == 95) wavSynth.triggerSfx(SFX_EXPLOSION);
    if (b == 125) wavSynth.triggerSfx(SFX_SCENE_CHIME);
    if (b >= 156) {
      syn.settings.muted = true;
      syn.settings.volume = 0;
      syn.engineShouldPlay = false;
    }
    wavSynth.renderBlock(syn, &fullPcm[size_t(b * kAudioBlockFrames * 2)], kAudioBlockFrames);
  }
  return RoadChaseSynth::writeWavFile(path, fullPcm.data(), size_t(kTotalBlocks * kAudioBlockFrames)) ? 1 : 0;
}

void roadchase_sim_set_stick(void* ptr, int rawX, int rawY, int clickDown, int online) {
  if (!ptr) return;
  auto* sim = static_cast<RoadChaseSimulator*>(ptr);
  sim->userRawX = uint16_t(std::max(0, std::min(1023, rawX)));
  sim->userRawY = uint16_t(std::max(0, std::min(1023, rawY)));
  sim->userClick = (clickDown != 0);
  sim->userStickOnline = (online != 0);
}

void roadchase_sim_set_pad(void* ptr, uint32_t downMask, int online) {
  if (!ptr) return;
  static_cast<RoadChaseSimulator*>(ptr)->setUserPad(downMask, online != 0);
}

void roadchase_sim_set_pad_stick(void* ptr, int rawX, int rawY) {
  if (!ptr) return;
  auto* sim = static_cast<RoadChaseSimulator*>(ptr);
  sim->userPadRawX = uint16_t(std::max(0, std::min(1023, rawX)));
  sim->userPadRawY = uint16_t(std::max(0, std::min(1023, rawY)));
}

void roadchase_sim_set_timing(void* ptr, int baseMs, int stallMs, int stallEveryN) {
  if (!ptr) return;
  auto* sim = static_cast<RoadChaseSimulator*>(ptr);
  sim->baseTransferMs = std::max(0, std::min(250, baseMs));
  sim->stallTransferMs = std::max(0, std::min(500, stallMs));
  sim->stallEveryN = std::max(0, std::min(50, stallEveryN));
}

void roadchase_sim_start_demo(void* ptr) {
  if (!ptr) return;
  auto* sim = static_cast<RoadChaseSimulator*>(ptr);
  sim->reset(0x1234567u);
  sim->demoActive = true;
  sim->demoElapsedMs = 0;
}

void roadchase_sim_tick(void* ptr, uint32_t dtMs) {
  if (!ptr) return;
  static_cast<RoadChaseSimulator*>(ptr)->tick(dtMs);
}

int roadchase_sim_copy_pixels(void* ptr, uint8_t* out400x300, int len) {
  if (!ptr || !out400x300 || len < kWidth * kHeight) return 0;
  const auto* sim = static_cast<const RoadChaseSimulator*>(ptr);
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      out400x300[y * kWidth + x] = sim->presentedFrame.isWhite(x, y) ? 245 : 18;
    }
  }
  return kWidth * kHeight;
}

int roadchase_sim_get_stats(void* ptr, char* buf, int maxLen) {
  if (!ptr || !buf || maxLen <= 0) return 0;
  const auto* sim = static_cast<const RoadChaseSimulator*>(ptr);
  const auto& t = sim->scheduler.telemetry();
  const auto& ps = sim->presentedSnap;
  int activeEnts = 0;
  for (const auto& e : ps.ents) {
    if (e.t != E_NONE) ++activeEnts;
  }
  return std::snprintf(
      buf, size_t(maxLen),
      "{\"simTimeMs\":%lu,\"demoActive\":%s,\"state\":\"%s\",\"mode\":\"%s\",\"idleSec\":%.1f,"
      "\"score\":%lu,\"hiScore\":%lu,\"creativeBestScore\":%lu,\"creativeBestDistM\":%lu,"
      "\"autoBestScore\":%lu,\"autoBestDistM\":%lu,\"unlimited\":%s,\"protectedPlay\":%s,"
      "\"volume\":%u,\"muted\":%s,\"musicEnabled\":%s,\"musicPlaying\":%s,"
      "\"audioBlocks\":%lu,\"audioEvents\":%lu,\"audioPeak\":%d,"
      "\"distanceMeters\":%lu,\"lives\":%d,\"hull\":%d,\"fuel\":%d,\"special\":\"%s\",\"ammo\":%d,"
      "\"scene\":\"%s\",\"area\":%d,\"routeLaps\":%lu,\"tier\":%d,\"activeEntities\":%d,\"overlayVisible\":%s,"
      "\"fps\":%lu,\"lastRenderMs\":%lu,\"maxRenderMs\":%lu,"
      "\"displayLastGapMs\":%lu,\"displayMaxGapMs\":%lu,"
      "\"hasTransferGap\":%s,\"transferLastGapMs\":%lu,\"transferMaxGapMs\":%lu,"
      "\"inputMaxGapMs\":%lu,\"hasLatency\":%s,\"lastOldestLatencyMs\":%lu,"
      "\"lastLatestLatencyMs\":%lu,\"maxInputLatencyMs\":%lu,"
      "\"transfers\":%lu,\"skipped\":%lu,\"coalescedInputs\":%lu,"
      "\"stickOnline\":%s,\"rawX\":%u,\"rawY\":%u,\"clickDown\":%s,"
      "\"padOnline\":%s,\"padRawX\":%u,\"padRawY\":%u,\"padDownMask\":%u,"
      "\"baseTransferMs\":%d,\"stallTransferMs\":%d,\"stallEveryN\":%d}",
      static_cast<unsigned long>(sim->nowMs),
      sim->demoActive ? "true" : "false",
      stateName(ps.state),
      playModeName(ps.mode),
      double(ps.idleSec),
      static_cast<unsigned long>(ps.score),
      static_cast<unsigned long>(ps.hiScore),
      static_cast<unsigned long>(ps.creativeBestScore),
      static_cast<unsigned long>(ps.creativeBestDistM),
      static_cast<unsigned long>(ps.autoBestScore),
      static_cast<unsigned long>(ps.autoBestDistM),
      (ps.mode == MODE_CREATIVE || ps.mode == MODE_AUTO) ? "true" : "false",
      (ps.mode == MODE_CREATIVE || ps.mode == MODE_AUTO) ? "true" : "false",
      unsigned(ps.audio.volume),
      ps.audio.isEffectivelyMuted() ? "true" : "false",
      ps.audio.musicEnabled ? "true" : "false",
      (ps.musicShouldPlay && ps.audio.musicEnabled && !ps.audio.isEffectivelyMuted()) ? "true" : "false",
      static_cast<unsigned long>(ps.audioStats.blocks),
      static_cast<unsigned long>(ps.audioStats.eventsPlayed),
      int(ps.audioStats.lastPeakAbs),
      static_cast<unsigned long>(ps.distanceMeters),
      ps.lives,
      int(ps.pl.hull),
      int(ps.fuel + 0.5f),
      specialName(ps.pl.sp),
      ps.pl.ammo,
      RoadChaseGame::sceneName(ps.sceneIdx),
      (ps.sceneIdx % RoadChaseGame::kSceneCount) + 1,
      static_cast<unsigned long>(ps.routeLaps),
      ps.difficultyTier,
      activeEnts,
      ps.overlayVisible ? "true" : "false",
      static_cast<unsigned long>(t.fps),
      static_cast<unsigned long>(t.lastRenderMs),
      static_cast<unsigned long>(t.maxRenderMs),
      static_cast<unsigned long>(t.displayLastGapMs),
      static_cast<unsigned long>(t.displayMaxGapMs),
      t.hasTransferGap ? "true" : "false",
      static_cast<unsigned long>(t.transferLastGapMs),
      static_cast<unsigned long>(t.transferMaxGapMs),
      static_cast<unsigned long>(t.inputMaxGapMs),
      t.hasLatency ? "true" : "false",
      static_cast<unsigned long>(t.lastOldestLatencyMs),
      static_cast<unsigned long>(t.lastLatestLatencyMs),
      static_cast<unsigned long>(t.maxInputLatencyMs),
      static_cast<unsigned long>(t.transfers),
      static_cast<unsigned long>(t.skipped),
      static_cast<unsigned long>(t.coalescedInputs),
      ps.stickOnline ? "true" : "false",
      unsigned(ps.stickRawX),
      unsigned(ps.stickRawY),
      ps.stickButtonDown ? "true" : "false",
      ps.padOnline ? "true" : "false",
      unsigned(ps.padRawX),
      unsigned(ps.padRawY),
      unsigned(ps.padDownMask),
      sim->baseTransferMs,
      sim->stallTransferMs,
      sim->stallEveryN);
}

// Host-only synthetic benchmark of shared C++ core, 1-bit renderer, and U8G2_R1 packer.
int roadchase_host_benchmark(int frames, char* buf, int maxLen) {
  if (!buf || maxLen <= 0) return 0;
  const int nFrames = std::max(50, std::min(5000, frames));
  RoadChaseScheduler sched;
  sched.reset(0, 0x1234567u);
  sched.game.newGame();

  RoadChaseSnapshot snap;
  DisplayFrame df;
  uint8_t u8buf[kSt7305BufferBytes];
  std::memset(u8buf, 0xFF, sizeof(u8buf));

  std::vector<double> stepUs;
  std::vector<double> renderUs;
  std::vector<double> packUs;
  stepUs.reserve(size_t(nFrames) * 4u);
  renderUs.reserve(size_t(nFrames));
  packUs.reserve(size_t(nFrames));

  using Clock = std::chrono::steady_clock;
  uint32_t simMs = 0;
  uint32_t checksum = 0;
  for (int f = 0; f < nFrames; ++f) {
    for (int s = 0; s < 4; ++s) {
      simMs += 10;
      StickSample st{true, false, (s == 0), (s == 0), 340, uint16_t((f & 16) ? 300 : 720), 2, 6,
                     (f & 16) ? 0.32f : -0.32f, -0.25f};
      PadEvents pd{true};
      pd.x = (f == 60 && s == 0);
      const auto t0 = Clock::now();
      sched.onInputPoll(simMs, st, pd);
      const auto t1 = Clock::now();
      stepUs.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
    }
    sched.takeSnapshot(simMs, snap);
    const auto r0 = Clock::now();
    renderDisplayFrame(snap, df);
    const auto r1 = Clock::now();
    packToU8g2R1(df, u8buf, sizeof(u8buf));
    const auto r2 = Clock::now();
    renderUs.push_back(std::chrono::duration<double, std::micro>(r1 - r0).count());
    packUs.push_back(std::chrono::duration<double, std::micro>(r2 - r1).count());
    checksum ^= u8buf[(f * 97) % kSt7305BufferBytes];
    sched.completeDisplayFrame(simMs, 1, true, snap);
  }

  auto summarize = [](std::vector<double>& v, double& mean, double& p99, double& mx) {
    std::sort(v.begin(), v.end());
    double sum = 0.0;
    for (double x : v) sum += x;
    mean = sum / double(v.size());
    p99 = v[std::min(v.size() - 1, size_t(double(v.size()) * 0.99))];
    mx = v.back();
  };

  double sMean = 0, sP99 = 0, sMax = 0;
  double rMean = 0, rP99 = 0, rMax = 0;
  double pMean = 0, pP99 = 0, pMax = 0;
  summarize(stepUs, sMean, sP99, sMax);
  summarize(renderUs, rMean, rP99, rMax);
  summarize(packUs, pMean, pP99, pMax);

  return std::snprintf(
      buf, size_t(maxLen),
      "{\"kind\":\"host_synthetic_benchmark\","
      "\"note\":\"Measured on host CPU only; excludes ESP32-S3 CPU, 100kHz I2C reads, 48MHz ST7305 SPI transfer, and reflective LCD optical response.\","
      "\"frames\":%d,\"steps\":%d,\"checksum\":%u,"
      "\"step10ms_us\":{\"mean\":%.2f,\"p99\":%.2f,\"max\":%.2f},"
      "\"render400x300_us\":{\"mean\":%.2f,\"p99\":%.2f,\"max\":%.2f},"
      "\"packU8g2R1_us\":{\"mean\":%.2f,\"p99\":%.2f,\"max\":%.2f}}",
      nFrames, nFrames * 4, unsigned(checksum),
      sMean, sP99, sMax, rMean, rP99, rMax, pMean, pP99, pMax);
}

}  // extern "C"
