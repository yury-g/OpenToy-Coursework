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
// Modified for OpenToy RLCD:
//   - Encapsulated globals into instantiable zero-allocation `RoadChaseGame`, deterministic
//     10 ms stepping (`100 ms` stall clamp, `uint32_t` rollover-safe), `ST_HELP` instructions,
//     3-bar `hull` armor per life, initial `SP_SMOKE` (x3), smoke neutralization of `E_EBULLET`,
//     top-down `400x300` spawn/despawn distances, LUT road curvature, and dual-I2C input mapping.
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
  static constexpr float SCENE_LEN = 420.0f;
  static constexpr float ROAD_L = -3.0f;
  static constexpr float ROAD_R = 4.0f;
  static constexpr float kRoadMidB = 0.5f;
  static constexpr int8_t kMaxHull = 3;
  static constexpr float kMinSpeed = 2.0f;
  static constexpr float kCruiseSpeed = 5.5f;
  static constexpr float kMaxSpeed = 9.0f;

  // Screen projection constants shared with RoadChaseRenderer (full 400x300 canvas).
  static constexpr float kPxPerUnitA = 18.0f;
  static constexpr float kPxPerUnitB = 28.0f;
  static constexpr int kCamScreenY = 168;
  static constexpr float kCamLeadA = 3.5f;

  GState state = ST_TITLE;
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
  float tGame = 0.0f;
  uint32_t score = 0;
  uint32_t hiScore = 0;
  uint32_t nextLife = 15000;
  int lives = 3;
  int sceneIdx = 0;
  bool newHi = false;
  bool overlayVisible = true;
  char bannerText[32]{};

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
        "HIGHWAY", "NIGHT RUN", "RIVER BRIDGE", "CANYON PASS", "SNOW PASS", "DOWNTOWN",
    };
    return kNames[((idx % kSceneCount) + kSceneCount) % kSceneCount];
  }

  static Deco sceneDeco(int idx) {
    static constexpr Deco kDecos[kSceneCount] = {
        D_TREES, D_NEON, D_BRIDGE, D_DESERT, D_SNOW, D_CITY,
    };
    return kDecos[((idx % kSceneCount) + kSceneCount) % kSceneCount];
  }

  // Smooth deterministic winding road centerline in screen X [148..252], leaving generous
  // space on 400x300 for the 196 px roadway, 6 px curbs, and off-road landmarks.
  static int roadCenterScreenX(float worldA, float elapsedSec = 0.0f) {
    const float ramp = clampf(elapsedSec / 180.0f, 0.0f, 1.0f);
    const float amp1 = 18.0f + ramp * 22.0f;
    const float amp2 = 8.0f + ramp * 10.0f;
    const float offset = amp1 * detail::sinLut(worldA * 0.095f) +
                         amp2 * detail::sinLut(worldA * 0.21f + 1.1f);
    return kWidth / 2 + int(std::lround(offset));
  }

  // Dual-controller arcade mapping:
  // - Either stick drives solo (steer + speed).
  // - When both sticks deflect simultaneously, left stick steers and right stick controls speed.
  // - Gamepad A or Right Stick Click fires; B brakes; X deploys special gadget; Y toggles HUD.
  static InState mapControls(const StickSample& stick, const PadEvents& pad) {
    InState out{};
    if (pad.online && pad.vx != 0.0f) {
      out.sx = pad.vx;
    } else if (stick.online) {
      out.sx = stick.vx;
    }

    const bool bHeld = pad.online && ((pad.downMask & (1u << kPinB)) != 0u);
    out.brake = bHeld;
    out.brakeEdge = pad.online && pad.b;
    if (bHeld) {
      out.sy = -1.0f;
    } else if (stick.online && stick.vy != 0.0f) {
      out.sy = -stick.vy;  // Screen up (vy < 0) -> accelerate (sy > 0).
    } else if (pad.online && pad.vy != 0.0f) {
      out.sy = -pad.vy;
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

  void reset(uint32_t startMs = 0, uint32_t seed = 0x1234567u) {
    std::memset(ents, 0, sizeof(ents));
    state = ST_TITLE;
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
    tGame = 0.0f;
    score = 0;
    hiScore = 0;
    nextLife = 15000;
    lives = 3;
    sceneIdx = 0;
    newHi = false;
    overlayVisible = true;
    bannerText[0] = '\0';
    hasStepMs_ = true;
    lastStepMs_ = startMs;
  }

  void toggleOverlay() { overlayVisible = !overlayVisible; }
  void setOverlayVisible(bool vis) { overlayVisible = vis; }

  uint32_t distanceMeters() const {
    return (pl.a > 0.0f) ? uint32_t(pl.a * 5.0f + 0.5f) : 0u;
  }

  int difficultyTier() const {
    const int byTime = int(tGame / 45.0f);
    const int byDist = int(pl.a / 240.0f);
    return 1 + std::min(5, std::max(byTime, byDist));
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

  void newGame() {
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
    spawnT = 0.8f;
    vanT = 15.0f;
    noScoreT = 0.0f;
    scoreCarry = 0.0f;
    tGame = 0.0f;
    newHi = false;
    setBanner(sceneName(sceneIdx), 2.2f);
    state = ST_PLAY;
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

    if (clampedMs == 0u) {
      // Still process state-transition button edges if polled at dt == 0.
      stepInput(0.0f, in);
      return;
    }

    // Subdivide steps > 20 ms so collisions never tunnel during a bounded stall.
    uint32_t remMs = clampedMs;
    bool firstSub = true;
    while (remMs > 0u) {
      const uint32_t sliceMs = std::min<uint32_t>(remMs, 20u);
      remMs -= sliceMs;
      InState subIn = in;
      if (!firstSub) {
        subIn.fireEdge = false;
        subIn.brakeEdge = false;
        subIn.specialEdge = false;
        subIn.startEdge = false;
        subIn.selEdge = false;
        subIn.hudEdge = false;
      }
      firstSub = false;
      stepInput(float(sliceMs) * 0.001f, subIn);
    }
  }

  void stepInput(float dt, const InState& in) {
    const float safeDt = clampf(dt, 0.0f, float(kMaxStepMs) * 0.001f);
    if (banner > 0.0f && state != ST_PAUSE) {
      banner = std::max(0.0f, banner - safeDt);
    }

    switch (state) {
      case ST_TITLE:
        if (safeDt > 0.0f) {
          pl.a += 4.0f * safeDt;
          camA = pl.a + kCamLeadA;
          tGame += safeDt;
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
        } else if (in.startEdge || in.fireEdge) {
          newGame();
        }
        break;

      case ST_HELP:
        if (in.startEdge || in.fireEdge) {
          newGame();
        } else if (in.selEdge || in.brakeEdge) {
          state = ST_TITLE;
        }
        break;

      case ST_PLAY:
        if (in.startEdge) {
          state = ST_PAUSE;
          break;
        }
        if (safeDt > 0.0f) {
          updatePlay(safeDt, in);
        }
        break;

      case ST_PAUSE:
        if (in.startEdge) {
          state = ST_PLAY;
        } else if (in.selEdge) {
          newGame();
        }
        break;

      case ST_OVER:
        if (in.startEdge || in.fireEdge) {
          newGame();
        } else if (in.selEdge) {
          state = ST_TITLE;
          std::memset(ents, 0, sizeof(ents));
          pl.dead = 0.0f;
          pl.speed = 4.0f;
        }
        break;
    }
  }

  // Hash of gameplay simulation state only (excludes overlayVisible so tests can prove
  // Y-button HUD toggling has zero effect on simulation physics, timers, or RNG).
  uint32_t stateDigest() const {
    uint32_t h = 2166136261u;
    const uint8_t st = uint8_t(state);
    detail::fnvMixBytes(h, &st, 1);
    detail::fnvMixFloat(h, pl.a);
    detail::fnvMixFloat(h, pl.b);
    detail::fnvMixFloat(h, pl.speed);
    detail::fnvMixFloat(h, pl.vb);
    detail::fnvMixFloat(h, pl.spin);
    detail::fnvMixFloat(h, pl.invuln);
    detail::fnvMixFloat(h, pl.dead);
    detail::fnvMixFloat(h, pl.fireCd);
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
    detail::fnvMixFloat(h, tGame);
    detail::fnvMixBytes(h, &score, sizeof(score));
    detail::fnvMixBytes(h, &lives, sizeof(lives));
    detail::fnvMixBytes(h, &sceneIdx, sizeof(sceneIdx));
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

  void resetPlayer() {
    pl.b = 0.1f;
    pl.vb = 0.0f;
    pl.speed = 5.0f;
    pl.spin = 0.0f;
    pl.invuln = 2.5f;
    pl.dead = 0.0f;
    pl.fireCd = 0.0f;
    pl.hitCd = 0.0f;
    pl.hull = kMaxHull;
    if (pl.ammo <= 0) {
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
    if (pl.dead > 0.0f || pl.invuln > 0.0f) return;
    pl.hull = 0;
    explode(pl.a + 0.8f, pl.b + 0.4f);
    pl.dead = 1.4f;
    --lives;
    setBanner(why, 1.5f);
  }

  void damagePlayer(int dmg, const char* why) {
    if (pl.dead > 0.0f || pl.invuln > 0.0f) return;
    const int nextHull = int(pl.hull) - dmg;
    if (nextHull <= 0) {
      killPlayer(why);
    } else {
      pl.hull = int8_t(nextHull);
      pl.invuln = 0.9f;
      explode(pl.a + 0.8f, pl.b + 0.4f);
      setBanner("HULL HIT!", 1.1f);
    }
  }

  void addScore(int pts) {
    if (noScoreT <= 0.0f || pts < 0) {
      if (pts < 0 && int(score) < -pts) {
        score = 0;
      } else {
        score = uint32_t(int(score) + pts);
      }
    }
  }

  void destroy(Ent& e, bool byPlayer) {
    explode(e.a + 0.8f, e.b + 0.4f);
    if (byPlayer) {
      if (e.t == E_CIV) {
        addScore(-500);
        noScoreT = 4.0f;
        setBanner("CIVILIAN HIT! -500", 1.5f);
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
    const float diff = clampf(tGame / 240.0f, 0.0f, 1.0f);
    if (r < uint32_t(45.0f - diff * 15.0f)) {
      // Civilian ahead, slower than cruise.
      if (Ent* e = spawn(E_CIV, camA + 12.0f, b)) {
        e->va = frand(2.5f, 4.0f);
        e->style = uint8_t(rnd() & 3u);
      }
    } else if (r < 75u) {
      // Enemy Rammer overtaking from behind!
      if (Ent* e = spawn(E_RAMMER, camA - 9.5f, b)) {
        e->va = pl.speed + frand(1.5f, 3.0f);
        e->hp = 1;
      }
    } else {
      // Enemy Gunner ahead (2 HP, paces ahead and shoots rearwards).
      if (Ent* e = spawn(E_GUNNER, camA + 12.0f, b)) {
        e->va = 3.2f;
        e->hp = 2;
        e->timer = 0.9f;
      }
    }
  }

  void fireWeapons(float dt, const InState& in) {
    pl.fireCd -= dt;
    if (in.fire && pl.fireCd <= 0.0f) {
      pl.fireCd = 0.14f;
      if (Ent* e = spawn(E_BULLET, pl.a + 1.65f, pl.b + 0.35f)) {
        e->va = pl.speed + 14.0f;
        e->timer = 0.9f;
      }
    }
    if (in.specialEdge && pl.ammo > 0 && pl.sp != SP_NONE) {
      --pl.ammo;
      switch (pl.sp) {
        case SP_OIL:
          if (Ent* e = spawn(E_OIL, pl.a - 1.3f, pl.b - 0.15f)) {
            e->timer = 7.0f;
          }
          break;
        case SP_SMOKE:
          if (Ent* e = spawn(E_SMOKE, pl.a - 1.4f, pl.b - 0.20f)) {
            e->timer = 3.2f;
            e->va = pl.speed * 0.45f;
          }
          break;
        case SP_MISSILE:
          if (Ent* e = spawn(E_MISSILE, pl.a + 1.6f, pl.b + 0.30f)) {
            e->va = pl.speed + 11.0f;
            e->timer = 1.8f;
          }
          break;
        default:
          break;
      }
      if (pl.ammo <= 0) {
        pl.ammo = 0;
        pl.sp = SP_NONE;
      }
    }
  }

  void updatePlay(float dt, const InState& in) {
    tGame += dt;
    const bool penaltyActive = (noScoreT > 0.0f);
    if (noScoreT > 0.0f) {
      noScoreT -= dt;
      if (noScoreT < 1e-5f) noScoreT = 0.0f;
    }
    if (pl.hitCd > 0.0f) pl.hitCd = std::max(0.0f, pl.hitCd - dt);

    // --- Player update
    if (pl.dead > 0.0f) {
      pl.dead -= dt;
      pl.speed = 0.0f;
      if (pl.dead <= 0.0f) {
        if (lives <= 0) {
          lives = 0;
          state = ST_OVER;
          if (score > hiScore) {
            hiScore = score;
            newHi = true;
          }
          return;
        }
        fuel = std::max(fuel, 60.0f);
        resetPlayer();
      }
    } else {
      if (pl.invuln > 0.0f) pl.invuln = std::max(0.0f, pl.invuln - dt);
      const float targetSpeed = clampf(kCruiseSpeed + in.sy * 3.5f, kMinSpeed, kMaxSpeed);
      const float accelRate = in.brake ? 4.5f : 2.6f;
      pl.speed = clampf(pl.speed + (targetSpeed - pl.speed) * clampf(dt * accelRate, 0.0f, 1.0f),
                        kMinSpeed, kMaxSpeed);
      float steer = in.sx * 4.4f;
      if (pl.spin > 0.0f) {
        pl.spin = std::max(0.0f, pl.spin - dt);
        steer = detail::sinLut(tGame * 13.0f) * 5.0f;
      }
      pl.b += (steer + pl.vb) * dt;
      pl.b = clampf(pl.b, ROAD_L - 0.95f, ROAD_R - 0.8f + 0.95f);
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

    camA = pl.a + kCamLeadA;
    if (score >= nextLife) {
      lives = std::min(lives + 1, 6);
      nextLife += 15000;
      setBanner("EXTRA LIFE!", 1.5f);
    }

    // --- Highway scene progression (6 zones, +40 fuel bonus per zone)
    const int sIdx = int(pl.a / SCENE_LEN) % kSceneCount;
    if (sIdx != sceneIdx) {
      sceneIdx = sIdx;
      setBanner(sceneName(sceneIdx), 2.2f);
      fuel = std::min(100.0f, fuel + 40.0f);
    }

    // --- Spawning
    spawnT -= dt;
    if (spawnT <= 0.0f) {
      spawnTraffic();
      spawnT = frand(0.75f, 1.65f) - clampf(tGame / 300.0f, 0.0f, 0.45f);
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

    // --- Pass 1: Player projectiles & defensive Smoke/Oil clouds (order-independent)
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
    if (pl.dead > 0.0f) return;
    for (auto& e : ents) {
      if (e.t == E_NONE) continue;
      if (e.t == E_EBULLET &&
          overlap(e.a, e.b - 0.1f, 0.35f, 0.35f, pl.a, pl.b, 1.6f, 0.8f)) {
        e.t = E_NONE;
        damagePlayer(1, "SHOT DOWN!");
        if (pl.dead > 0.0f) return;
        continue;
      }
      if (isCar(e.t) && overlap(e.a, e.b, 1.6f, 0.8f, pl.a, pl.b, 1.6f, 0.8f)) {
        if (e.t == E_VAN) {
          if (e.hp >= 0 && e.a > pl.a + 0.35f) {
            pl.sp = Special(SP_OIL + (rnd() % 3u));
            pl.ammo = 6;
            fuel = std::min(100.0f, fuel + 30.0f);
            if (pl.hull < kMaxHull) ++pl.hull;
            char buf[32];
            std::snprintf(buf, sizeof(buf), "GOT %s!", specialName(pl.sp));
            setBanner(buf, 1.5f);
            addScore(300);
            e.va = pl.speed + 3.5f;
            e.hp = -1;
            e.a += 0.6f;
          }
          continue;
        }
        const float dir = (pl.b + 0.4f) < (e.b + 0.4f) ? -1.0f : 1.0f;
        pl.vb = dir * 6.0f;
        e.vb = -dir * 6.0f;
        e.spin = (e.t == E_CIV) ? 0.6f : 0.35f;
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
};

}  // namespace road_chase
