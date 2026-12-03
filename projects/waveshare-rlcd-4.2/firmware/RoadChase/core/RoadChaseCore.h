// SPDX-License-Identifier: MIT
//
// RoadChaseCore.h — Portable 100 Hz top-down vehicular action gameplay core.
//
// Substantially adapted from AGENT RUN (`cyd/main/game_core.h` & state flow in
// `cyd/main/sketch.cpp` at commit 13a8ee1011f79fd86026bbe8818a5b3eee9a68ae):
//   Copyright (c) 2026 William Morgan (MIT License; see ../LICENSE.agent-run).
//   OpenToy RLCD top-down adaptation Copyright (c) 2026 OpenToy contributors (MIT).
//
// Retained from upstream AGENT RUN:
//   - Bounded 40-entity pool (`Ent`, `EType`), `Special` slots (`OIL`, `SMOKE`, `MISSILE`),
//     `Player` movement/weapon/spin/invuln/death state, `rnd`/`frand`/`hash2`/`clampf`.
//   - Road coordinate model (`a` longitudinal, `b` lateral across `ROAD_L..ROAD_R`, 4 lanes),
//     `SCENE_LEN = 420` highway stage progression with +40 fuel bonus, `15000` extra-life
//     threshold, `noScoreT` civilian penalty (-500 & 4s score lock), `spawnTraffic` difficulty
//     ramp, `E_RAMMER` pursuit, `E_GUNNER` standoff & rear `E_EBULLET` fire, `E_VAN` ("W" van)
//     rear weapon/fuel handoff, `E_SMOKE`/`E_OIL` spinout defense (+100), and AABB `overlap`
//     sideswipe bump physics.
// Modified for OpenToy RLCD (0.2.0 casual + AUTO):
//   - Encapsulated globals into instantiable zero-allocation `RoadChaseGame`, deterministic
//     10 ms stepping (`100 ms` stall clamp, `uint32_t` rollover-safe), fractional `scoreCarry`,
//     `ST_HELP` instructions, `3`-bar `hull` armor in normal/AUTO rules, default invincible
//     `MODE_CREATIVE` human play (unlimited fuel/gadgets, `SELECT` cycles `SMOKE`/`OIL`/`MISSILE`,
//     no civilian score freeze), `30 s` idle entry to real autonomous `MODE_AUTO` driver with
//     separate session score/best tracking and auto-restart, and dual-I2C input mapping.
// Omitted: coast boat mode (`E_EBOAT`/`E_TORPEDO`), 3D `E_HELI`/`E_BOMB`, RGB565 renderer,
//   Bluepad32 Bluetooth, NVS, RGB LEDs, and I2S audio.
#pragma once

#include "../controls/RoadChaseControllers.h"
#include "RoadChaseTypes.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace road_chase {

namespace detail {

// Deterministic 64-entry quarter-wave sine table (scaled by 1024) for cross-platform determinism.
inline float sinLut(float rad) {
  static constexpr int16_t kQuarterSin[65] = {
      0,   25,  50,  75,  100, 125, 150, 175, 199, 224, 248, 273, 297,
      321, 344, 368, 391, 414, 437, 460, 482, 504, 526, 547, 568, 589,
      609, 629, 649, 668, 687, 705, 724, 741, 758, 775, 791, 807, 822,
      837, 851, 865, 878, 890, 903, 914, 925, 935, 945, 954, 963, 971,
      978, 985, 991, 997, 1002, 1007, 1011, 1014, 1017, 1019, 1021, 1023, 1024,
  };
  constexpr float kInvTwoPi = 0.15915494309f;
  float turns = rad * kInvTwoPi;
  turns -= std::floor(turns);
  const int idx256 = int(turns * 256.0f) & 255;
  const int quad = idx256 >> 6;
  const int off = idx256 & 63;
  int16_t v = 0;
  switch (quad) {
    case 0: v = kQuarterSin[off]; break;
    case 1: v = kQuarterSin[64 - off]; break;
    case 2: v = -kQuarterSin[off]; break;
    default: v = -kQuarterSin[64 - off]; break;
  }
  return float(v) * (1.0f / 1024.0f);
}

inline void fnvMixBytes(uint32_t& h, const void* data, size_t len) {
  const auto* p = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < len; ++i) {
    h ^= p[i];
    h *= 16777619u;
  }
}

inline void fnvMixFloat(uint32_t& h, float v) {
  const int32_t q = int32_t(std::lround(v * 1024.0f));
  fnvMixBytes(h, &q, sizeof(q));
}

}  // namespace detail

class RoadChaseGame {
 public:
  static constexpr int MAX_ENT = RoadChaseSnapshot::kMaxEnt;
  static constexpr int kSceneCount = 6;
  static constexpr float SCENE_LEN = 120.0f;  // ~18-20s per terrain (~2 min full 6-area route)
  static constexpr float ROAD_L = -3.0f;
  static constexpr float ROAD_R = 4.0f;
  static constexpr float kRoadMidB = 0.5f;
  static constexpr int8_t kMaxHull = 3;
  static constexpr float kMinSpeed = 2.0f;
  static constexpr float kCruiseSpeed = 5.5f;
  static constexpr float kMaxSpeed = 9.0f;
  static constexpr float kIdleToAutoSec = 30.0f;
  static constexpr float kAutoRestartSec = 2.5f;
  static constexpr float kCreativeSpecialCooldownSec = 0.35f;
  static constexpr float kAutoSpecialCooldownSec = 1.20f;
  static constexpr float kPauseVolRepeatSec = 0.20f;
  static constexpr float kPauseVolDeadzone = 0.45f;
  static constexpr float kWorldRebaseSpan = SCENE_LEN * float(kSceneCount);  // 2520.0 (exact 6 zones)
  static constexpr float kAnimRebasePeriod = 64.0f * 6.28318530718f;         // Exact 2*pi multiple > 300 s
  static constexpr float kTwoPi = 6.28318530718f;

  // Screen projection constants shared with RoadChaseRenderer (full 400x300 canvas).
  static constexpr float kPxPerUnitA = 18.0f;
  static constexpr float kPxPerUnitB = 28.0f;
  static constexpr int kCamScreenY = 168;
  static constexpr float kCamLeadA = 3.5f;

  GState state = ST_TITLE;
  PlayMode mode = MODE_CREATIVE;
  Player pl{};
  Ent ents[MAX_ENT]{};
  uint32_t rngState = 0x1234567u;
  float camA = 0.0f;
  float fuel = 100.0f;
  float banner = 0.0f;
  float spawnT = 0.8f;
  float vanT = 15.0f;
  float noScoreT = 0.0f;
  float scoreCarry = 0.0f;
  float idleSec = 0.0f;
  float autoRestartTimer = 0.0f;
  float pauseVolCd = 0.0f;
  int8_t pauseVolDir = 0;
  float tGame = 0.0f;
  double baseWorldA = 0.0;
  double baseTimeSec = 0.0;
  uint32_t score = 0;
  uint32_t hiScore = 0;
  uint32_t creativeBestScore = 0;
  uint32_t creativeBestDistM = 0;
  uint32_t autoBestScore = 0;
  uint32_t autoBestDistM = 0;
  uint32_t nextLife = 15000;
  int lives = 3;
  int sceneIdx = 0;
  uint32_t routeLaps = 0;
  bool newHi = false;
  bool overlayVisible = true;
  char bannerText[32]{};
  AudioSettings audio{};
  AudioEventRing audioEvents{};

  static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
  }

  static inline uint32_t hash2(int x, int y, uint32_t s) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
  }

  static inline float laneB(int lane) { return -2.6f + float(lane) * 1.75f; }

  static const char* sceneName(int idx) {
    static const char* const kNames[kSceneCount] = {
        "HIGHWAY", "LAKESIDE", "RIVER BRIDGE", "CANYON PASS", "SNOW PASS", "DOWNTOWN",
    };
    return kNames[((idx % kSceneCount) + kSceneCount) % kSceneCount];
  }

  static Deco sceneDeco(int idx) {
    static constexpr Deco kDecos[kSceneCount] = {
        D_TREES, D_LAKE, D_BRIDGE, D_DESERT, D_SNOW, D_CITY,
    };
    return kDecos[((idx % kSceneCount) + kSceneCount) % kSceneCount];
  }

  bool isProtectedPlay() const { return mode == MODE_CREATIVE || mode == MODE_AUTO; }

  // Smooth deterministic winding road centerline in screen X [148..252],
  // precision-safe across indefinite world/time rebases.
  static int roadCenterScreenX(float worldA,
                               double elapsedSec = 0.0,
                               double baseA = 0.0) {
    const float ramp = clampf(float(elapsedSec / 180.0), 0.0f, 1.0f);
    const float amp1 = 18.0f + ramp * 22.0f;
    const float amp2 = 8.0f + ramp * 10.0f;
    const double totalA = baseA + double(worldA);
    const float p1 = float(std::fmod(totalA * 0.095, 6.283185307179586));
    const float p2 = float(std::fmod(totalA * 0.21 + 1.1, 6.283185307179586));
    const float offset = amp1 * detail::sinLut(p1) + amp2 * detail::sinLut(p2);
    return kWidth / 2 + int(std::lround(offset));
  }

  // Dual-controller arcade mapping:
  // - Either stick drives solo (steer + speed).
  // - When both sticks deflect simultaneously, left stick steers and right stick controls speed.
  // - Gamepad A or Right Stick Click fires; B brakes (in Pause: toggles Mute);
  //   X deploys special gadget (in Pause: toggles Music); Y toggles HUD.
  static InState mapControls(const StickSample& stick, const PadEvents& pad) {
    InState out{};
    if (pad.online && pad.vx != 0.0f) {
      out.sx = pad.vx;
    } else if (stick.online) {
      out.sx = stick.vx;
    }

    if (stick.online && stick.vy != 0.0f) {
      out.rawSy = -stick.vy;
    } else if (pad.online && pad.vy != 0.0f) {
      out.rawSy = -pad.vy;
    }

    const bool bHeld = pad.online && ((pad.downMask & (1u << kPinB)) != 0u);
    out.brake = bHeld;
    out.brakeEdge = pad.online && pad.b;
    if (bHeld) {
      out.sy = -1.0f;
    } else {
      out.sy = out.rawSy;
    }

    const bool aHeld = pad.online && ((pad.downMask & (1u << kPinA)) != 0u);
    out.fire = aHeld || (stick.online && stick.buttonDown);
    out.fireEdge = (pad.online && pad.a) || (stick.online && stick.clickEdge);
    out.specialEdge = pad.online && pad.x;
    out.startEdge = pad.online && pad.start;
    out.selEdge = pad.online && pad.select;
    out.hudEdge = pad.online && pad.y;
    return out;
  }

  // Deliberate human input excludes deadzone-zeroed sticks, controller reconnects, and Y HUD toggle.
  static bool hasDeliberateInput(const InState& in) {
    return (in.sx != 0.0f) || (in.sy != 0.0f) || (in.rawSy != 0.0f) || in.fire || in.brake ||
           in.fireEdge || in.brakeEdge || in.specialEdge || in.startEdge || in.selEdge;
  }

  static InState consumeActionEdges(InState in) {
    in.fireEdge = false;
    in.brakeEdge = false;
    in.specialEdge = false;
    in.startEdge = false;
    in.selEdge = false;
    in.hudEdge = false;
    return in;
  }

  void reset(uint32_t startMs = 0, uint32_t seed = 0x1234567u) {
    std::memset(ents, 0, sizeof(ents));
    state = ST_TITLE;
    mode = MODE_CREATIVE;
    pl = Player{};
    pl.speed = 4.0f;
    pl.hull = kMaxHull;
    pl.sp = SP_SMOKE;
    pl.ammo = 3;
    rngState = (seed != 0u) ? seed : 0x1234567u;
    camA = pl.a + kCamLeadA;
    fuel = 100.0f;
    banner = 0.0f;
    spawnT = 0.6f;
    vanT = 15.0f;
    noScoreT = 0.0f;
    scoreCarry = 0.0f;
    idleSec = 0.0f;
    autoRestartTimer = 0.0f;
    pauseVolCd = 0.0f;
    pauseVolDir = 0;
    tGame = 0.0f;
    baseWorldA = 0.0;
    baseTimeSec = 0.0;
    score = 0;
    hiScore = 0;
    creativeBestScore = 0;
    creativeBestDistM = 0;
    autoBestScore = 0;
    autoBestDistM = 0;
    nextLife = 15000;
    lives = 3;
    sceneIdx = 0;
    routeLaps = 0;
    newHi = false;
    overlayVisible = true;
    bannerText[0] = '\0';
    audio.resetDefaults();
    audioEvents.clear();
    hasStepMs_ = true;
    lastStepMs_ = startMs;
  }

  void toggleOverlay() { overlayVisible = !overlayVisible; }
  void setOverlayVisible(bool vis) { overlayVisible = vis; }

  void emitSfx(SfxId id) { audioEvents.push(id); }

  bool musicShouldPlayNow() const {
    return (state == ST_TITLE || state == ST_HELP || state == ST_PLAY);
  }

  void fillAudioSync(uint32_t& lastSeq, AudioSyncSnapshot& out) const {
    out.settings = audio;
    out.musicShouldPlay = musicShouldPlayNow();
    out.engineShouldPlay = (state == ST_PLAY) && (pl.dead <= 0.0f);
    out.engineSpeedNorm = clampf((pl.speed - kMinSpeed) / (kMaxSpeed - kMinSpeed), 0.0f, 1.0f);
    out.newEventCount = 0;
    const uint32_t curSeq = audioEvents.writeSeq;
    out.latestSeq = curSeq;
    const uint32_t delta = uint32_t(curSeq - lastSeq);
    if (delta != 0u) {
      const uint32_t count = std::min<uint32_t>(delta, uint32_t(kAudioRingCap));
      const uint32_t firstSeq = uint32_t(curSeq - count + 1u);
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t s = uint32_t(firstSeq + i);
        const AudioEventSlot& slot = audioEvents.slots[s % kAudioRingCap];
        if (slot.seq == s && slot.sfx != SFX_NONE && out.newEventCount < kAudioRingCap) {
          out.newEvents[out.newEventCount++] = slot.sfx;
        }
      }
      lastSeq = curSeq;
    }
  }

  double totalWorldA() const { return baseWorldA + double(pl.a); }
  double totalTimeSec() const { return baseTimeSec + double(tGame); }

  uint32_t distanceMeters() const {
    const double a = totalWorldA();
    return (a > 0.0) ? uint32_t(a * 5.0 + 0.5) : 0u;
  }

  int difficultyTier() const {
    const int byTime = int(totalTimeSec() / 45.0);
    const int byDist = int(totalWorldA() / 240.0);
    return 1 + std::min(5, std::max(byTime, byDist));
  }

  // Bounds/rebases world coordinate & elapsed animation clock cleanly for indefinite runs.
  void rebasePrecisionIfNeeded() {
    if (pl.a >= float(kWorldRebaseSpan)) {
      const float oldA = pl.a;
      const double span = double(kWorldRebaseSpan);
      const uint64_t nCycles = uint64_t(std::floor(double(oldA) / span));
      if (nCycles > 0u) {
        const double shiftD = double(nCycles) * span;
        const float newA = float(double(oldA) - shiftD);
        const float camRel = camA - oldA;
        baseWorldA += shiftD;
        pl.a = newA;
        camA = newA + camRel;
        for (auto& e : ents) {
          if (e.t != E_NONE) {
            e.a = newA + (e.a - oldA);
          }
        }
      }
    }
    if (tGame >= 1000.0f) {
      const double period = double(kAnimRebasePeriod);
      const uint64_t nPer = uint64_t(std::floor((double(tGame) - 400.0) / period));
      if (nPer > 0u) {
        const double shiftT = double(nPer) * period;
        baseTimeSec += shiftT;
        tGame = float(double(tGame) - shiftT);
      }
    }
  }

  Ent* spawn(EType t, float a, float b) {
    for (auto& e : ents) {
      if (e.t == E_NONE) {
        std::memset(&e, 0, sizeof(e));
        e.t = t;
        e.a = a;
        e.b = b;
        e.hp = (t == E_GUNNER) ? 2 : 1;
        if (t == E_GUNNER) e.timer = 0.9f;
        return &e;
      }
    }
    return nullptr;
  }

  void newGame(PlayMode startMode = MODE_CREATIVE) {
    mode = startMode;
    banner = 0.0f;
    bannerText[0] = '\0';
    std::memset(ents, 0, sizeof(ents));
    pl = Player{};
    pl.a = 0.0f;
    pl.sp = SP_SMOKE;
    pl.ammo = 3;
    resetPlayer();
    camA = pl.a + kCamLeadA;
    fuel = 100.0f;
    score = 0;
    lives = 3;
    nextLife = 15000;
    sceneIdx = 0;
    routeLaps = 0;
    spawnT = 0.8f;
    vanT = 15.0f;
    noScoreT = 0.0f;
    scoreCarry = 0.0f;
    idleSec = 0.0f;
    autoRestartTimer = 0.0f;
    pauseVolCd = 0.0f;
    pauseVolDir = 0;
    tGame = 0.0f;
    baseWorldA = 0.0;
    baseTimeSec = 0.0;
    newHi = false;
    // Note: session audio settings (volume, muted, musicEnabled) are intentionally preserved across newGame()!
    if (mode == MODE_CREATIVE) {
      hiScore = creativeBestScore;
      setBanner("CREATIVE PLAY", 2.0f);
      emitSfx(SFX_UI_TICK);
    } else if (mode == MODE_AUTO) {
      setBanner("AUTO DRIVER", 2.0f);
    } else {
      setBanner(sceneName(sceneIdx), 2.2f);
      emitSfx(SFX_UI_TICK);
    }
    state = ST_PLAY;
  }

  // Deterministic bounded obstacle/lane evaluation for autonomous MODE_AUTO driving.
  InState computeAutoInput() const {
    InState ai{};
    if (state != ST_PLAY || pl.dead > 0.0f) return ai;

    static constexpr int kNumCands = 7;
    static constexpr float kCands[kNumCands] = {-2.5f, -1.6f, -0.7f, 0.2f, 1.1f, 2.0f, 2.9f};

    const bool protectedPlay = isProtectedPlay();
    const bool seekVan = (!protectedPlay) && ((fuel < 72.0f) || (pl.ammo == 0));
    float bestB = kCands[3];
    float bestScore = -1e9f;

    for (int ci = 0; ci < kNumCands; ++ci) {
      const float cb = kCands[ci];
      float candScore = -std::fabs(cb - 0.2f) * 0.25f - std::fabs(cb - pl.b) * 0.15f;

      for (const auto& e : ents) {
        if (e.t == E_NONE) continue;
        const float da = e.a - pl.a;
        const float db = std::fabs(e.b - cb);

        if (e.t == E_EBULLET && da >= -0.8f && da <= 8.5f) {
          if (db < 1.35f) candScore -= (1.35f - db) * 95.0f;
        } else if (e.t == E_CIV && da >= -1.2f && da <= 7.0f) {
          if (db < 1.25f) candScore -= (1.25f - db) * 65.0f;
        } else if (e.t == E_RAMMER) {
          if (da >= -4.0f && da <= 3.8f && db < 1.35f) {
            candScore -= (1.35f - db) * 55.0f;
          } else if (da > 3.8f && da <= 10.0f && db < 0.9f) {
            candScore += (0.9f - db) * 10.0f;
          }
        } else if (e.t == E_GUNNER) {
          if (da >= -1.0f && da <= 3.0f && db < 1.25f) {
            candScore -= (1.25f - db) * 60.0f;
          } else if (da > 3.0f && da <= 10.5f && db < 0.9f) {
            bool civBlocks = false;
            for (const auto& c : ents) {
              if ((c.t == E_CIV || c.t == E_VAN) && c.a > pl.a && c.a < e.a &&
                  std::fabs(c.b - cb) < 0.95f) {
                civBlocks = true;
                break;
              }
            }
            if (!civBlocks) candScore += (0.9f - db) * 14.0f;
          }
        } else if (e.t == E_VAN && e.hp >= 0 && da > 0.2f && da < 12.0f) {
          if (seekVan) {
            candScore += std::max(0.0f, 1.5f - db) * 45.0f;
          } else if (da < 5.5f && db < 1.25f) {
            candScore -= (1.25f - db) * 40.0f;
          }
        }
      }

      if (candScore > bestScore) {
        bestScore = candScore;
        bestB = cb;
      }
    }

    ai.sx = clampf((bestB - pl.b) * 2.4f, -1.0f, 1.0f);

    // Maintain ~6-7 u/s touring progress while braking only when tight ahead & avoiding vans when INF.
    bool blockNonVanAhead = false;
    float vanCloseSy = -10.0f;
    bool boostRammer = false;
    for (const auto& e : ents) {
      if (!isCar(e.t)) continue;
      const float da = e.a - pl.a;
      const float db = std::fabs(e.b - pl.b);
      if (seekVan && e.t == E_VAN && e.hp >= 0 && da > 0.2f && da < 12.0f && db < 0.85f) {
        const float wantSpeed = e.va + 1.5f;
        vanCloseSy = clampf((wantSpeed - kCruiseSpeed) / 3.5f, -0.35f, 0.55f);
        continue;
      }
      if (da > 0.0f && da < (protectedPlay ? 2.4f : 3.2f) && db < (protectedPlay ? 0.90f : 1.0f)) {
        blockNonVanAhead = true;
      }
      if (e.t == E_RAMMER && da < 0.0f && da > -3.5f && db < 1.15f) {
        boostRammer = true;
      }
    }
    if (blockNonVanAhead) {
      ai.sy = protectedPlay ? -0.25f : -0.65f;
    } else if (vanCloseSy > -5.0f) {
      ai.sy = vanCloseSy;
    } else if (boostRammer) {
      ai.sy = 0.70f;
    } else {
      ai.sy = protectedPlay ? 0.40f : 0.20f;
    }

    // Fire only when an enemy is lined up ahead and no civilian or W-van is in the line of fire.
    float nearestEnemyA = 1e9f;
    for (const auto& e : ents) {
      if ((e.t == E_GUNNER || e.t == E_RAMMER) && e.a > pl.a + 1.0f && e.a < pl.a + 11.5f &&
          std::fabs(e.b - pl.b) < 0.72f) {
        if (e.a < nearestEnemyA) nearestEnemyA = e.a;
      }
    }
    if (nearestEnemyA < 1e8f) {
      bool civInLine = false;
      for (const auto& c : ents) {
        if ((c.t == E_CIV || c.t == E_VAN) && c.a > pl.a && c.a < nearestEnemyA &&
            std::fabs(c.b - pl.b) < 0.90f) {
          civInLine = true;
          break;
        }
      }
      if (!civInLine) {
        ai.fire = true;
        if (pl.sp == SP_MISSILE && (protectedPlay || pl.ammo > 0) &&
            pl.specialCd <= 0.0f && nearestEnemyA > pl.a + 2.0f) {
          ai.specialEdge = true;
        }
      }
    }

    if (!ai.specialEdge && (protectedPlay || pl.ammo > 0) && pl.specialCd <= 0.0f &&
        (pl.sp == SP_SMOKE || pl.sp == SP_OIL)) {
      bool alreadyCovered = false;
      for (const auto& cov : ents) {
        if ((cov.t == E_SMOKE || cov.t == E_OIL) && cov.a >= pl.a - 3.0f &&
            cov.a <= pl.a + 0.6f && std::fabs(cov.b - pl.b) < 1.25f) {
          alreadyCovered = true;
          break;
        }
      }
      if (!alreadyCovered) {
        for (const auto& e : ents) {
          if ((e.t == E_RAMMER || e.t == E_EBULLET) && e.a >= pl.a - 3.2f && e.a <= pl.a + 0.4f &&
              std::fabs(e.b - pl.b) < 1.15f) {
            ai.specialEdge = true;
            break;
          }
        }
      }
    }
    return ai;
  }

  void step(uint32_t nowMs, const StickSample& stick, const PadEvents& pad) {
    if (!hasStepMs_) {
      hasStepMs_ = true;
      lastStepMs_ = nowMs;
    }
    const uint32_t rawDtMs = uint32_t(nowMs - lastStepMs_);
    lastStepMs_ = nowMs;
    const uint32_t clampedMs = std::min<uint32_t>(rawDtMs, kMaxStepMs);

    InState in = mapControls(stick, pad);
    if (in.hudEdge) {
      toggleOverlay();
    }

    if (mode == MODE_AUTO && hasDeliberateInput(in)) {
      newGame(MODE_CREATIVE);
      in = consumeActionEdges(in);
    }

    if (clampedMs == 0u) {
      stepInput(0.0f, in);
      return;
    }

    // Subdivide steps > 20 ms so collisions never tunnel during a bounded stall.
    uint32_t remMs = clampedMs;
    bool firstSub = true;
    while (remMs > 0u) {
      const uint32_t sliceMs = std::min<uint32_t>(remMs, 20u);
      remMs -= sliceMs;
      InState subIn = firstSub ? in : consumeActionEdges(in);
      firstSub = false;
      stepInput(float(sliceMs) * 0.001f, subIn);
    }
  }

  void stepInput(float dt, const InState& in) {
    const float safeDt = clampf(dt, 0.0f, float(kMaxStepMs) * 0.001f);
    if (banner > 0.0f && state != ST_PAUSE) {
      banner = std::max(0.0f, banner - safeDt);
    }

    if (mode == MODE_AUTO) {
      if (hasDeliberateInput(in)) {
        newGame(MODE_CREATIVE);
        InState cleared = consumeActionEdges(in);
        if (safeDt > 0.0f) updatePlay(safeDt, cleared);
        return;
      }
      if (state == ST_PLAY && safeDt > 0.0f) {
        const InState aiIn = computeAutoInput();
        updatePlay(safeDt, aiIn);
      } else if (state == ST_OVER && safeDt > 0.0f) {
        autoRestartTimer -= safeDt;
        if (autoRestartTimer <= 0.0f) {
          newGame(MODE_AUTO);
        }
      }
      return;
    }

    if (hasDeliberateInput(in)) {
      idleSec = 0.0f;
    } else if (safeDt > 0.0f) {
      idleSec += safeDt;
      if (idleSec >= kIdleToAutoSec) {
        newGame(MODE_AUTO);
        return;
      }
    }

    switch (state) {
      case ST_TITLE:
        if (safeDt > 0.0f) {
          pl.a += 4.0f * safeDt;
          camA = pl.a + kCamLeadA;
          tGame += safeDt;
          rebasePrecisionIfNeeded();
          spawnT -= safeDt;
          if (spawnT <= 0.0f) {
            spawnT = 1.2f;
            if (Ent* e = spawn(E_CIV, camA + 12.0f, laneB(int(rnd() % 4u)))) {
              e->va = 2.4f;
              e->style = uint8_t(rnd() & 3u);
            }
          }
          for (auto& e : ents) {
            if (e.t != E_NONE) {
              e.a += e.va * safeDt;
              if (e.a - camA < -12.0f) e.t = E_NONE;
            }
          }
        }
        if (in.selEdge) {
          state = ST_HELP;
          emitSfx(SFX_UI_TICK);
        } else if (in.startEdge || in.fireEdge) {
          newGame(MODE_CREATIVE);
        }
        break;

      case ST_HELP:
        if (in.startEdge || in.fireEdge) {
          newGame(MODE_CREATIVE);
        } else if (in.selEdge || in.brakeEdge) {
          state = ST_TITLE;
          emitSfx(SFX_UI_TICK);
        }
        break;

      case ST_PLAY:
        if (in.startEdge) {
          state = ST_PAUSE;
          pauseVolCd = 0.0f;
          pauseVolDir = 0;
          emitSfx(SFX_UI_TICK);
          break;
        }
        if (safeDt > 0.0f) {
          updatePlay(safeDt, in);
        }
        break;

      case ST_PAUSE: {
        // Dedicated Pause audio controls: stick UP/DOWN steps volume 0..10 with deadzone &
        // bounded repeat, B toggles Mute/restores last non-zero, X toggles Music, START resumes,
        // SELECT restarts. Never brakes, fires, deploys gadgets, or starts unexpected game.
        if (pauseVolCd > 0.0f && safeDt > 0.0f) {
          pauseVolCd = std::max(0.0f, pauseVolCd - safeDt);
        }
        int8_t dir = 0;
        if (in.rawSy >= kPauseVolDeadzone) dir = 1;
        else if (in.rawSy <= -kPauseVolDeadzone) dir = -1;

        if (dir == 0) {
          pauseVolDir = 0;
          pauseVolCd = 0.0f;
        } else if (dir != pauseVolDir || pauseVolCd <= 0.0f) {
          audio.stepVolume(int(dir));
          pauseVolDir = dir;
          pauseVolCd = kPauseVolRepeatSec;
          idleSec = 0.0f;
          if (!audio.isEffectivelyMuted()) emitSfx(SFX_UI_TICK);
        }

        if (in.brakeEdge) {
          audio.toggleMute();
          idleSec = 0.0f;
          if (!audio.isEffectivelyMuted()) emitSfx(SFX_UI_TICK);
        }
        if (in.specialEdge) {
          audio.toggleMusic();
          idleSec = 0.0f;
          if (!audio.isEffectivelyMuted()) emitSfx(SFX_UI_TICK);
        }
        if (in.startEdge) {
          state = ST_PLAY;
          pauseVolCd = 0.0f;
          pauseVolDir = 0;
          idleSec = 0.0f;
          emitSfx(SFX_UI_TICK);
        } else if (in.selEdge) {
          newGame(mode);
        }
        break;
      }

      case ST_OVER:
        if (in.startEdge || in.fireEdge) {
          newGame(mode);
        } else if (in.selEdge) {
          state = ST_TITLE;
          mode = MODE_CREATIVE;
          std::memset(ents, 0, sizeof(ents));
          pl.a = 0.0f;
          baseWorldA = 0.0;
          baseTimeSec = 0.0;
          tGame = 0.0f;
          pl.dead = 0.0f;
          pl.speed = 4.0f;
          camA = pl.a + kCamLeadA;
          emitSfx(SFX_UI_TICK);
        }
        break;
    }
  }

  // Hash of gameplay simulation state only (excludes overlayVisible so tests can prove
  // Y-button HUD toggling has zero effect on simulation physics, timers, or RNG).
  uint32_t stateDigest() const {
    uint32_t h = 2166136261u;
    const uint8_t st = uint8_t(state);
    const uint8_t md = uint8_t(mode);
    detail::fnvMixBytes(h, &st, 1);
    detail::fnvMixBytes(h, &md, 1);
    detail::fnvMixFloat(h, pl.a);
    detail::fnvMixFloat(h, pl.b);
    detail::fnvMixFloat(h, pl.speed);
    detail::fnvMixFloat(h, pl.vb);
    detail::fnvMixFloat(h, pl.spin);
    detail::fnvMixFloat(h, pl.invuln);
    detail::fnvMixFloat(h, pl.dead);
    detail::fnvMixFloat(h, pl.fireCd);
    detail::fnvMixFloat(h, pl.specialCd);
    detail::fnvMixFloat(h, pl.hitCd);
    const uint8_t sp = uint8_t(pl.sp);
    detail::fnvMixBytes(h, &sp, 1);
    detail::fnvMixBytes(h, &pl.ammo, sizeof(pl.ammo));
    detail::fnvMixBytes(h, &pl.hull, sizeof(pl.hull));
    detail::fnvMixBytes(h, &rngState, sizeof(rngState));
    detail::fnvMixFloat(h, camA);
    detail::fnvMixFloat(h, fuel);
    detail::fnvMixFloat(h, noScoreT);
    detail::fnvMixFloat(h, scoreCarry);
    detail::fnvMixFloat(h, idleSec);
    detail::fnvMixFloat(h, tGame);
    detail::fnvMixBytes(h, &score, sizeof(score));
    detail::fnvMixBytes(h, &creativeBestScore, sizeof(creativeBestScore));
    detail::fnvMixBytes(h, &autoBestScore, sizeof(autoBestScore));
    detail::fnvMixBytes(h, &lives, sizeof(lives));
    detail::fnvMixBytes(h, &sceneIdx, sizeof(sceneIdx));
    detail::fnvMixBytes(h, &routeLaps, sizeof(routeLaps));
    for (const auto& e : ents) {
      const uint8_t et = uint8_t(e.t);
      detail::fnvMixBytes(h, &et, 1);
      if (e.t != E_NONE) {
        detail::fnvMixFloat(h, e.a);
        detail::fnvMixFloat(h, e.b);
        detail::fnvMixFloat(h, e.va);
        detail::fnvMixFloat(h, e.vb);
        detail::fnvMixFloat(h, e.timer);
        detail::fnvMixFloat(h, e.spin);
        detail::fnvMixBytes(h, &e.hp, sizeof(e.hp));
      }
    }
    return h;
  }

 private:
  bool hasStepMs_ = false;
  uint32_t lastStepMs_ = 0;

  uint32_t rnd() {
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return rngState;
  }

  float frand(float lo, float hi) {
    return lo + (hi - lo) * float(rnd() & 0xFFFFu) / 65535.0f;
  }

  void setBanner(const char* s, float t = 2.2f) {
    // Keep the tour finish readable despite simultaneous pickups or bonus lives.
    // A fresh run clears this announcement before setting its own opening banner.
    if (isProtectedPlay() && banner > 0.0f &&
        std::strcmp(bannerText, "ROUTE COMPLETE!") == 0) return;
    std::snprintf(bannerText, sizeof(bannerText), "%s", s ? s : "");
    banner = t;
  }

  static bool isCar(EType t) {
    return t == E_CIV || t == E_RAMMER || t == E_GUNNER || t == E_VAN;
  }

  static bool overlap(float a1, float b1, float l1, float w1,
                      float a2, float b2, float l2, float w2) {
    return a1 < a2 + l2 && a2 < a1 + l1 && b1 < b2 + w2 && b2 < b1 + w1;
  }

  void cycleCreativeGadget() {
    switch (pl.sp) {
      case SP_SMOKE: pl.sp = SP_OIL; break;
      case SP_OIL: pl.sp = SP_MISSILE; break;
      case SP_MISSILE:
      default: pl.sp = SP_SMOKE; break;
    }
    pl.ammo = 3;
    char buf[24];
    std::snprintf(buf, sizeof(buf), "WPN: %s", specialName(pl.sp));
    setBanner(buf, 1.2f);
    emitSfx(SFX_UI_TICK);
  }

  void resetPlayer() {
    pl.b = 0.1f;
    pl.vb = 0.0f;
    pl.speed = 5.0f;
    pl.spin = 0.0f;
    pl.invuln = isProtectedPlay() ? 0.0f : 2.5f;
    pl.dead = 0.0f;
    pl.fireCd = 0.0f;
    pl.specialCd = 0.0f;
    pl.hitCd = 0.0f;
    pl.hull = kMaxHull;
    if (pl.ammo <= 0 || pl.sp == SP_NONE) {
      pl.sp = SP_SMOKE;
      pl.ammo = 2;
    }
    for (auto& e : ents) {
      if (e.t != E_NONE && std::fabs(e.a - pl.a) < 8.0f) {
        e.t = E_NONE;
      }
    }
  }

  void explode(float a, float b) {
    if (Ent* e = spawn(E_EXPL, a, b)) {
      e->timer = 0.55f;
    }
  }

  void killPlayer(const char* why) {
    if (isProtectedPlay()) return;
    if (pl.dead > 0.0f || pl.invuln > 0.0f) return;
    pl.hull = 0;
    explode(pl.a + 0.8f, pl.b + 0.4f);
    pl.dead = 1.4f;
    --lives;
    setBanner(why, 1.5f);
    emitSfx(SFX_EXPLOSION);
  }

  void damagePlayer(int dmg, const char* why) {
    if (isProtectedPlay()) return;
    if (pl.dead > 0.0f || pl.invuln > 0.0f) return;
    const int nextHull = int(pl.hull) - dmg;
    if (nextHull <= 0) {
      killPlayer(why);
    } else {
      pl.hull = int8_t(nextHull);
      pl.invuln = 0.9f;
      explode(pl.a + 0.8f, pl.b + 0.4f);
      setBanner("HULL HIT!", 1.1f);
      emitSfx(SFX_HIT);
    }
  }

  void addScore(int pts) {
    if (isProtectedPlay() || noScoreT <= 0.0f || pts < 0) {
      if (pts < 0 && int(score) < -pts) {
        score = 0;
      } else {
        score = uint32_t(int(score) + pts);
      }
    }
  }

  void updateBestRecords() {
    const uint32_t d = distanceMeters();
    if (mode == MODE_CREATIVE) {
      if (score > creativeBestScore) {
        creativeBestScore = score;
        newHi = true;
      }
      if (d > creativeBestDistM) creativeBestDistM = d;
      hiScore = creativeBestScore;
    } else if (mode == MODE_AUTO) {
      if (score > autoBestScore) {
        autoBestScore = score;
        newHi = true;
      }
      if (d > autoBestDistM) autoBestDistM = d;
    } else {
      if (score > hiScore) {
        hiScore = score;
        newHi = true;
      }
    }
  }

  void destroy(Ent& e, bool byPlayer) {
    explode(e.a + 0.8f, e.b + 0.4f);
    emitSfx(SFX_EXPLOSION);
    if (byPlayer) {
      if (e.t == E_CIV) {
        if (!isProtectedPlay()) {
          addScore(-500);
          noScoreT = 4.0f;
          setBanner("CIVILIAN HIT! -500", 1.5f);
        }
      } else if (e.t == E_RAMMER || e.t == E_GUNNER) {
        addScore(e.t == E_GUNNER ? 1000 : 750);
      }
    }
    e.t = E_NONE;
  }

  void spawnTraffic() {
    const int lane = int(rnd() % 4u);
    const float b = laneB(lane) + frand(0.0f, 0.45f);
    const uint32_t r = rnd() % 100u;
    const float diff = clampf(float(totalTimeSec() / 240.0), 0.0f, 1.0f);
    if (r < uint32_t(45.0f - diff * 15.0f)) {
      if (Ent* e = spawn(E_CIV, camA + 12.0f, b)) {
        e->va = frand(2.5f, 4.0f);
        e->style = uint8_t(rnd() & 3u);
      }
    } else if (r < 75u) {
      if (Ent* e = spawn(E_RAMMER, camA - 9.5f, b)) {
        e->va = pl.speed + frand(1.5f, 3.0f);
        e->hp = 1;
      }
    } else {
      if (Ent* e = spawn(E_GUNNER, camA + 12.0f, b)) {
        e->va = 3.2f;
        e->hp = 2;
        e->timer = 0.9f;
      }
    }
  }

  void fireWeapons(float dt, const InState& in) {
    pl.fireCd -= dt;
    if (pl.specialCd > 0.0f) {
      pl.specialCd = std::max(0.0f, pl.specialCd - dt);
    }
    if (in.fire && pl.fireCd <= 0.0f) {
      pl.fireCd = 0.14f;
      if (Ent* e = spawn(E_BULLET, pl.a + 1.65f, pl.b + 0.35f)) {
        e->va = pl.speed + 14.0f;
        e->timer = 0.9f;
      }
      emitSfx(SFX_CANNON);
    }

    const bool protectedPlay = isProtectedPlay();
    const bool canDeploy = protectedPlay
                               ? (pl.specialCd <= 0.0f)
                               : (pl.ammo > 0 && pl.sp != SP_NONE && pl.specialCd <= 0.0f);
    if (in.specialEdge && canDeploy) {
      if (protectedPlay) {
        if (pl.sp == SP_NONE) pl.sp = SP_SMOKE;
        pl.specialCd = (mode == MODE_AUTO) ? kAutoSpecialCooldownSec : kCreativeSpecialCooldownSec;
      } else {
        --pl.ammo;
      }
      switch (pl.sp) {
        case SP_OIL:
          if (Ent* e = spawn(E_OIL, pl.a - 1.3f, pl.b - 0.15f)) {
            e->timer = 7.0f;
          }
          emitSfx(SFX_OIL);
          break;
        case SP_SMOKE:
          if (Ent* e = spawn(E_SMOKE, pl.a - 1.4f, pl.b - 0.20f)) {
            e->timer = 3.2f;
            e->va = pl.speed * 0.45f;
          }
          emitSfx(SFX_SMOKE);
          break;
        case SP_MISSILE:
          if (Ent* e = spawn(E_MISSILE, pl.a + 1.6f, pl.b + 0.30f)) {
            e->va = pl.speed + 11.0f;
            e->timer = 1.8f;
          }
          emitSfx(SFX_MISSILE);
          break;
        default:
          break;
      }
      if (!protectedPlay && pl.ammo <= 0) {
        pl.ammo = 0;
        pl.sp = SP_NONE;
      }
    }
  }

  void updatePlay(float dt, const InState& in) {
    const bool creative = (mode == MODE_CREATIVE);
    const bool protectedPlay = isProtectedPlay();
    rebasePrecisionIfNeeded();
    tGame += dt;
    const bool penaltyActive = (!protectedPlay) && (noScoreT > 0.0f);
    if (protectedPlay) {
      noScoreT = 0.0f;
      pl.invuln = 0.0f;
      pl.dead = 0.0f;
      pl.spin = 0.0f;
      pl.hull = kMaxHull;
      lives = 3;
      fuel = 100.0f;
    } else if (noScoreT > 0.0f) {
      noScoreT -= dt;
      if (noScoreT < 1e-5f) noScoreT = 0.0f;
    }
    if (pl.hitCd > 0.0f) pl.hitCd = std::max(0.0f, pl.hitCd - dt);

    if (creative && in.selEdge) {
      cycleCreativeGadget();
    }

    // --- Player update
    if (!protectedPlay && pl.dead > 0.0f) {
      pl.dead -= dt;
      pl.speed = 0.0f;
      if (pl.dead <= 0.0f) {
        if (lives <= 0) {
          lives = 0;
          state = ST_OVER;
          autoRestartTimer = 0.0f;
          updateBestRecords();
          emitSfx(SFX_GAME_OVER);
          return;
        }
        fuel = std::max(fuel, 60.0f);
        resetPlayer();
      }
    } else {
      if (!protectedPlay && pl.invuln > 0.0f) pl.invuln = std::max(0.0f, pl.invuln - dt);
      const float targetSpeed = clampf(kCruiseSpeed + in.sy * 3.5f, kMinSpeed, kMaxSpeed);
      const float accelRate = in.brake ? 4.5f : 2.6f;
      pl.speed = clampf(pl.speed + (targetSpeed - pl.speed) * clampf(dt * accelRate, 0.0f, 1.0f),
                        kMinSpeed, kMaxSpeed);
      float steer = in.sx * 4.4f;
      if (!protectedPlay && pl.spin > 0.0f) {
        pl.spin = std::max(0.0f, pl.spin - dt);
        steer = detail::sinLut(tGame * 13.0f) * 5.0f;
      }
      pl.b += (steer + pl.vb) * dt;
      if (protectedPlay) {
        // Clamp cleanly inside road/shoulder bounds so protected Creative & AUTO runs never die off-road.
        pl.b = clampf(pl.b, ROAD_L - 0.55f, ROAD_R - 0.8f + 0.55f);
      } else {
        pl.b = clampf(pl.b, ROAD_L - 0.95f, ROAD_R - 0.8f + 0.95f);
      }
      pl.vb *= clampf(1.0f - 3.8f * dt, 0.0f, 1.0f);
      pl.a += pl.speed * dt;
      if (penaltyActive || noScoreT > 0.0f) {
        scoreCarry = 0.0f;
      } else {
        scoreCarry += pl.speed * dt * 10.0f;
        const int wholePts = int(scoreCarry + 1e-5f);
        if (wholePts > 0) {
          addScore(wholePts);
          scoreCarry = std::max(0.0f, scoreCarry - float(wholePts));
        }
      }

      if (protectedPlay) {
        fuel = 100.0f;
        fireWeapons(dt, in);
      } else {
        fuel -= dt * 1.2f;
        if (fuel <= 0.0f) {
          fuel = 0.0f;
          killPlayer("OUT OF FUEL");
        } else if (pl.b < ROAD_L - 0.7f || pl.b + 0.8f > ROAD_R + 0.7f) {
          killPlayer("OFF ROAD!");
        } else {
          fireWeapons(dt, in);
        }
      }
    }

    camA = pl.a + kCamLeadA;
    if (!protectedPlay && score >= nextLife) {
      lives = std::min(lives + 1, 6);
      nextLife += 15000;
      setBanner("EXTRA LIFE!", 1.5f);
    }

    // --- Endless 6-area highway route progression & lap counter (rebase-safe)
    const double totA = totalWorldA();
    const uint64_t totalZones = (totA >= 0.0) ? uint64_t(totA / double(SCENE_LEN)) : 0ULL;
    const int sIdx = int(totalZones % uint64_t(kSceneCount));
    const uint32_t laps = uint32_t(totalZones / uint64_t(kSceneCount));
    if (laps > routeLaps) {
      routeLaps = laps;
      sceneIdx = sIdx;
      setBanner("ROUTE COMPLETE!", 2.5f);
      if (!protectedPlay) fuel = std::min(100.0f, fuel + 40.0f);
      emitSfx(SFX_SCENE_CHIME);
    } else if (sIdx != sceneIdx) {
      sceneIdx = sIdx;
      setBanner(sceneName(sceneIdx), 2.2f);
      if (!protectedPlay) fuel = std::min(100.0f, fuel + 40.0f);
      emitSfx(SFX_SCENE_CHIME);
    }

    // --- Spawning
    spawnT -= dt;
    if (spawnT <= 0.0f) {
      spawnTraffic();
      spawnT = frand(0.75f, 1.65f) - clampf(float(totalTimeSec() / 300.0), 0.0f, 0.45f);
    }
    vanT -= dt;
    if (vanT <= 0.0f) {
      if (Ent* e = spawn(E_VAN, camA + 12.5f, laneB(int(rnd() % 4u)))) {
        e->va = 3.5f;
        e->hp = 1;
      }
      vanT = frand(20.0f, 30.0f);
    }

    // --- Entity movement & AI
    for (auto& e : ents) {
      if (e.t == E_NONE) continue;
      const float ra = e.a - camA;
      if (e.t != E_EXPL && (ra < -13.5f || ra > 16.5f)) {
        e.t = E_NONE;
        continue;
      }
      switch (e.t) {
        case E_CIV:
        case E_VAN:
          break;
        case E_RAMMER: {
          const float d = pl.b - e.b;
          if (std::fabs(e.a - pl.a) < 3.0f) {
            e.vb = clampf(d * 3.0f, -3.0f, 3.0f);
          } else {
            e.vb = clampf(d, -1.5f, 1.5f);
          }
          if (e.a > pl.a + 1.8f) {
            e.va = std::max(e.va - dt * 2.0f, pl.speed - 0.5f);
          }
          break;
        }
        case E_GUNNER: {
          const float want = pl.a + 5.6f;
          e.va = pl.speed + clampf((want - e.a) * 0.8f, -3.0f, 3.0f);
          e.vb = clampf((pl.b - e.b) * 0.8f, -1.2f, 1.2f);
          e.timer -= dt;
          if (e.spin <= 0.0f && e.timer <= 0.0f && std::fabs(pl.b - e.b) < 0.8f && pl.dead <= 0.0f) {
            e.timer = 1.3f;
            if (Ent* bl = spawn(E_EBULLET, e.a - 0.2f, e.b + 0.35f)) {
              bl->va = e.va - 8.5f;
              bl->timer = 1.4f;
            }
          }
          break;
        }
        case E_EXPL:
          e.timer -= dt;
          if (e.timer <= 0.0f) e.t = E_NONE;
          continue;
        case E_OIL:
        case E_SMOKE:
        case E_BULLET:
        case E_EBULLET:
        case E_MISSILE:
          e.timer -= dt;
          if (e.timer <= 0.0f) {
            e.t = E_NONE;
            continue;
          }
          break;
        default:
          break;
      }
      if (e.spin > 0.0f) {
        e.spin = std::max(0.0f, e.spin - dt);
        e.vb = detail::sinLut(tGame * 11.0f + e.a) * 4.0f;
      }
      e.a += e.va * dt;
      e.b += e.vb * dt;
      if (isCar(e.t) && (e.b < ROAD_L - 0.8f || e.b + 0.8f > ROAD_R + 0.8f)) {
        destroy(e, e.t != E_CIV || e.spin <= 0.0f);
      }
    }

    // --- Pass 1: Player projectiles & defensive Smoke/Oil clouds
    for (auto& e : ents) {
      if (e.t == E_BULLET || e.t == E_MISSILE) {
        for (auto& o : ents) {
          if (!isCar(o.t) || o.t == E_VAN) continue;
          if (overlap(e.a, e.b - 0.1f, 0.5f, 0.35f, o.a, o.b, 1.6f, 0.8f)) {
            if (--o.hp <= 0 || e.t == E_MISSILE) {
              destroy(o, true);
            }
            e.t = E_NONE;
            break;
          }
        }
      } else if (e.t == E_OIL || e.t == E_SMOKE) {
        for (auto& o : ents) {
          if ((o.t == E_RAMMER || o.t == E_GUNNER || o.t == E_CIV) &&
              o.spin <= 0.0f &&
              overlap(e.a - 0.2f, e.b - 0.15f, 1.8f, 1.35f, o.a, o.b, 1.6f, 0.8f)) {
            o.spin = 1.4f;
            if (o.t == E_RAMMER || o.t == E_GUNNER) {
              o.va = std::min(o.va, pl.speed * 0.65f);
            }
            addScore(100);
          } else if (e.t == E_SMOKE && o.t == E_EBULLET &&
                     overlap(e.a - 0.2f, e.b - 0.15f, 1.8f, 1.35f, o.a, o.b - 0.1f, 0.35f, 0.35f)) {
            o.t = E_NONE;
          }
        }
      }
    }

    // --- Pass 2: Enemy shots, Weapon Van docking & car-to-car collisions against player
    if (!protectedPlay && pl.dead > 0.0f) return;
    for (auto& e : ents) {
      if (e.t == E_NONE) continue;
      if (e.t == E_EBULLET &&
          overlap(e.a, e.b - 0.1f, 0.35f, 0.35f, pl.a, pl.b, 1.6f, 0.8f)) {
        e.t = E_NONE;
        if (!protectedPlay) {
          damagePlayer(1, "SHOT DOWN!");
          if (pl.dead > 0.0f) return;
        }
        continue;
      }
      if (isCar(e.t) && overlap(e.a, e.b, 1.6f, 0.8f, pl.a, pl.b, 1.6f, 0.8f)) {
        if (e.t == E_VAN) {
          if (e.hp >= 0 && e.a > pl.a + 0.35f) {
            if (protectedPlay) {
              setBanner("SUPPLY +300!", 1.5f);
              addScore(300);
            } else {
              pl.sp = Special(SP_OIL + (rnd() % 3u));
              pl.ammo = 6;
              fuel = std::min(100.0f, fuel + 30.0f);
              if (pl.hull < kMaxHull) ++pl.hull;
              char buf[32];
              std::snprintf(buf, sizeof(buf), "GOT %s!", specialName(pl.sp));
              setBanner(buf, 1.5f);
              addScore(300);
            }
            emitSfx(SFX_VAN_SUPPLY);
            e.va = pl.speed + 3.5f;
            e.hp = -1;
            e.a += 0.6f;
          }
          continue;
        }
        const float dir = (pl.b + 0.4f) < (e.b + 0.4f) ? -1.0f : 1.0f;
        e.vb = -dir * 6.0f;
        e.spin = (e.t == E_CIV) ? 0.6f : 0.35f;
        if (protectedPlay) {
          pl.vb = dir * 2.2f;
          if (e.t == E_RAMMER || e.t == E_GUNNER) addScore(50);
          if (e.a > pl.a) e.a += 0.35f;
          else e.a -= 0.35f;
        } else {
          pl.vb = dir * 6.0f;
          if (e.a > pl.a) {
            pl.speed = std::max(float(kMinSpeed), pl.speed * 0.72f);
            e.a += 0.3f;
          } else {
            e.a -= 0.3f;
          }
          if ((e.t == E_RAMMER || e.t == E_GUNNER) && pl.hitCd <= 0.0f) {
            pl.hitCd = 0.65f;
            if (e.t == E_RAMMER) addScore(50);
            damagePlayer(1, "RAMMED!");
            if (pl.dead > 0.0f) return;
          }
        }
      }
    }

    rebasePrecisionIfNeeded();
    updateBestRecords();
  }
};

}  // namespace road_chase
