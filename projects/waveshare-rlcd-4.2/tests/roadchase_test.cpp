// SPDX-License-Identifier: MIT
#include "../firmware/RoadChase/Metadata.h"
#include "../firmware/RoadChase/audio/RcldEs8311Audio.h"
#include "../firmware/RoadChase/controls/RoadChaseControllers.h"
#include "../firmware/RoadChase/core/RoadChaseCore.h"
#include "../firmware/RoadChase/core/RoadChaseScheduler.h"
#include "../firmware/RoadChase/panel/PanelPacking.h"
#include "../firmware/RoadChase/renderer/RoadChaseRenderer.h"
#include "../../animatronic-eyes/shared/TinyFont3x5.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace road_chase;

namespace {

int g_checks = 0;
int g_failures = 0;

#define CHECK(cond)                                                               \
  do {                                                                            \
    ++g_checks;                                                                   \
    if (!(cond)) {                                                                \
      ++g_failures;                                                               \
      if (g_failures <= 25) {                                                     \
        std::printf("  FAIL [%s:%d]: %s\n", __func__, __LINE__, #cond);           \
      }                                                                           \
    }                                                                             \
  } while (0)

struct FakeI2cBus final : public I2cBus {
  bool stickPresent = false;
  uint8_t stickId = 0x20;
  uint8_t stickFwMajor = 2;
  uint8_t stickFwMinor = 6;
  uint16_t stickRawX = 512;
  uint16_t stickRawY = 512;
  uint8_t stickBtnByte = 0x01;  // Active low: 1 = released, 0 = pressed
  bool failNextStickRead = false;
  int stickShortReadLen = -1;
  bool sawStickyReg08Read = false;
  int stickProbeCount = 0;

  bool padPresent = false;
  uint16_t padProduct = 5743;
  uint32_t padPressedMask = 0;
  uint16_t padRawX = 512;
  uint16_t padRawY = 512;
  bool failNextPadRead = false;
  bool failNextPadAdcRead = false;
  int padShortReadLen = -1;
  uint32_t padConfigOrder = 0;
  uint32_t lastPadGpioDelayUs = 0;
  uint32_t lastPadAdcDelayUs = 0;
  int padProbeCount = 0;

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    if (addr == kPadAddr && padPresent && len == 6 && data[0] == 0x01) {
      if (data[1] == 0x03) padConfigOrder = padConfigOrder * 10 + 1;
      if (data[1] == 0x0B) padConfigOrder = padConfigOrder * 10 + 2;
      if (data[1] == 0x05) padConfigOrder = padConfigOrder * 10 + 3;
      return true;
    }
    return false;
  }

  bool writeRead(uint8_t addr,
                 const uint8_t* tx,
                 size_t txLen,
                 uint8_t* rx,
                 size_t rxLen,
                 uint32_t delayUsVal) override {
    if (addr == kStickAddr) {
      ++stickProbeCount;
      if (txLen == 1 && tx[0] == 0x08) sawStickyReg08Read = true;
      if (!stickPresent || failNextStickRead) {
        failNextStickRead = false;
        return false;
      }
      if (stickShortReadLen >= 0 && size_t(stickShortReadLen) < rxLen) {
        stickShortReadLen = -1;
        return false;
      }
      if (txLen == 1 && tx[0] == 0x00 && rxLen == 8) {
        rx[0] = stickId;
        rx[1] = stickFwMajor;
        rx[2] = stickFwMinor;
        rx[3] = uint8_t((stickRawX << 6) >> 8);
        rx[4] = uint8_t((stickRawX << 6) & 0xC0);
        rx[5] = uint8_t((stickRawY << 6) >> 8);
        rx[6] = uint8_t((stickRawY << 6) & 0xC0);
        rx[7] = stickBtnByte;
        return true;
      }
      return false;
    }

    if (addr == kPadAddr) {
      if (!padPresent || failNextPadRead) {
        ++padProbeCount;
        failNextPadRead = false;
        return false;
      }
      if (padShortReadLen >= 0 && size_t(padShortReadLen) < rxLen) {
        padShortReadLen = -1;
        return false;
      }
      if (txLen == 2 && tx[0] == 0x00 && tx[1] == 0x02 && rxLen == 4) {
        ++padProbeCount;
        rx[0] = uint8_t(padProduct >> 8);
        rx[1] = uint8_t(padProduct & 0xFF);
        rx[2] = 0x20;
        rx[3] = 0x26;
        return true;
      }
      if (txLen == 2 && tx[0] == 0x01 && tx[1] == 0x04 && rxLen == 4) {
        lastPadGpioDelayUs = delayUsVal;
        const uint32_t levels = ~padPressedMask;
        rx[0] = uint8_t((levels >> 24) & 0xFF);
        rx[1] = uint8_t((levels >> 16) & 0xFF);
        rx[2] = uint8_t((levels >> 8) & 0xFF);
        rx[3] = uint8_t(levels & 0xFF);
        return true;
      }
      if (txLen == 2 && tx[0] == kSeesawAdcBase && rxLen == 2) {
        lastPadAdcDelayUs = delayUsVal;
        if (failNextPadAdcRead) {
          failNextPadAdcRead = false;
          return false;
        }
        uint16_t val = 512;
        if (tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinX)) {
          val = padRawX;
        } else if (tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinY)) {
          val = padRawY;
        } else {
          return false;
        }
        rx[0] = uint8_t(val >> 8);
        rx[1] = uint8_t(val & 0xFF);
        return true;
      }
    }
    return false;
  }

  void delayUs(uint32_t) override {}
};

void testControllersDisconnectNoiseLatchAndEdges() {
  const int f0 = g_failures;

  // Deadzone (center 512, deadzone 72 -> [440..584] == 0.0f) and extremes.
  CHECK(RoadChaseControllers::decodeAxis(512) == 0.0f);
  CHECK(RoadChaseControllers::decodeAxis(440) == 0.0f);
  CHECK(RoadChaseControllers::decodeAxis(584) == 0.0f);
  CHECK(RoadChaseControllers::decodeAxis(0) < -0.99f);
  CHECK(RoadChaseControllers::decodeAxis(1023) > 0.99f);

  FakeI2cBus bus;
  RoadChaseControllers ctrl;
  StickSample stick;
  PadEvents pad;

  // Offline backoff: probes once at t=0, does NOT re-probe at t=10..990, retries at t=1000.
  ctrl.poll(0, bus, stick, pad);
  CHECK(!stick.online && !pad.online);
  CHECK(bus.stickProbeCount == 1 && bus.padProbeCount == 1);
  for (uint32_t t = 10; t < 1000; t += 10) {
    ctrl.poll(t, bus, stick, pad);
  }
  CHECK(bus.stickProbeCount == 1 && bus.padProbeCount == 1);

  // Connect both at t=1000 WITH buttons already held (A + Stick Click):
  // Held buttons at connect MUST be latched out of both edge events AND held masks until released!
  bus.stickPresent = true;
  bus.stickRawX = 0;     // vy = -1 (up)
  bus.stickRawY = 0;     // vx = +1 (right)
  bus.stickBtnByte = 0;  // Click held at connect!
  bus.padPresent = true;
  bus.padPressedMask = (1u << kPinA) | (1u << kPinStart);  // Held at connect!
  bus.padRawX = 1023;  // vx = -1 (left)
  bus.padRawY = 1023;  // vy = +1 (down)

  CHECK(ctrl.poll(1000, bus, stick, pad));
  CHECK(stick.online && stick.justConnected);
  CHECK(!stick.buttonDown && !stick.clickEdge);
  CHECK(stick.vx > 0.99f && stick.vy < -0.99f);
  CHECK(!bus.sawStickyReg08Read);

  CHECK(pad.online && pad.justConnected);
  CHECK(bus.padConfigOrder == 123u);
  CHECK(bus.lastPadGpioDelayUs == 250u && bus.lastPadAdcDelayUs == 500u);
  CHECK(pad.vx < -0.99f && pad.vy > 0.99f);
  CHECK(!pad.a && !pad.start && pad.downMask == 0u);

  // Still held after 40 ms -> still suppressed!
  ctrl.poll(1040, bus, stick, pad);
  CHECK(!stick.buttonDown && !stick.clickEdge);
  CHECK(!pad.a && !pad.start && pad.downMask == 0u);

  // Release held buttons -> unlatches cleanly with no spurious edge.
  bus.stickBtnByte = 0x01;
  bus.padPressedMask = 0u;
  ctrl.poll(1060, bus, stick, pad);
  ctrl.poll(1090, bus, stick, pad);
  CHECK(!stick.buttonDown && !stick.clickEdge);
  CHECK(!pad.a && !pad.start && pad.downMask == 0u);

  // Fresh press of A + Stick Click: debounce >= 25 ms, emits single rising edge, holds downMask.
  bus.stickBtnByte = 0x00;
  bus.padPressedMask = (1u << kPinA);
  ctrl.poll(1100, bus, stick, pad);  // Stick click immediate; pad starts 25ms debounce
  CHECK(stick.buttonDown && stick.clickEdge);
  CHECK(!pad.a);
  ctrl.poll(1110, bus, stick, pad);  // 10 ms < 25 ms
  CHECK(stick.buttonDown && !stick.clickEdge);
  CHECK(!pad.a);
  ctrl.poll(1130, bus, stick, pad);  // 30 ms >= 25 ms -> single rising edge!
  CHECK(pad.a && (pad.downMask & (1u << kPinA)) != 0u);
  ctrl.poll(1140, bus, stick, pad);  // Still held -> no second edge!
  CHECK(!pad.a && (pad.downMask & (1u << kPinA)) != 0u);

  // Simultaneous SELECT + START chord suppresses single-button start/select edges.
  bus.padPressedMask = (1u << kPinSelect) | (1u << kPinStart);
  ctrl.poll(1150, bus, stick, pad);
  ctrl.poll(1180, bus, stick, pad);
  CHECK(!pad.select && !pad.start);

  // Short read / disconnect / out-of-range ADC immediately neutralizes outputs!
  bus.stickShortReadLen = 4;
  bus.padRawX = 2048;  // Invalid > 1023 ADC
  ctrl.poll(1200, bus, stick, pad);
  CHECK(!stick.online && stick.vx == 0.0f && stick.vy == 0.0f && !stick.buttonDown);
  CHECK(!pad.online && pad.vx == 0.0f && pad.vy == 0.0f && pad.downMask == 0u);

  if (g_failures == f0) std::puts("PASS controller protocols, deadzone, boot-latch, debounce & disconnect neutralization");
}

void testSteeringSpeedBoundsAndDualStickMapping() {
  const int f0 = g_failures;

  // Dual-stick priority: either stick works solo; when both deflect, left steers and right sets speed.
  StickSample rightStick;
  rightStick.online = true;
  rightStick.vx = 0.8f;
  rightStick.vy = -1.0f;  // Up -> accelerate (+1.0)
  PadEvents leftPad;
  leftPad.online = true;
  leftPad.vx = -0.6f;     // Left steer wins when non-zero
  leftPad.vy = 0.5f;      // Ignored for speed because right stick vy != 0
  InState mapped = RoadChaseGame::mapControls(rightStick, leftPad);
  CHECK(std::fabs(mapped.sx - (-0.6f)) < 0.001f);
  CHECK(std::fabs(mapped.sy - 1.0f) < 0.001f);

  // Explicit B hard brake overrides stick throttle.
  leftPad.downMask = (1u << kPinB);
  mapped = RoadChaseGame::mapControls(rightStick, leftPad);
  CHECK(mapped.brake && std::fabs(mapped.sy - (-1.0f)) < 0.001f);

  // Verify speed bounds (accelerate, cruise, brake) and off-road boundary crash (explicit MODE_NORMAL).
  RoadChaseGame g;
  g.reset(0, 0x1234567u);
  g.newGame(MODE_NORMAL);
  CHECK(g.state == ST_PLAY);
  const float initialB = g.pl.b;

  // Full throttle for 3 seconds -> approaches kMaxSpeed without exceeding it.
  InState accel{};
  accel.sy = 1.0f;
  for (int i = 0; i < 300; ++i) {
    g.ents[0].t = E_NONE;  // Keep lane clear for pure kinematics check
    for (auto& e : g.ents) e.t = E_NONE;
    g.fuel = 100.0f;
    g.stepInput(0.01f, accel);
    CHECK(g.pl.speed >= RoadChaseGame::kMinSpeed - 0.01f);
    CHECK(g.pl.speed <= RoadChaseGame::kMaxSpeed + 0.01f);
  }
  CHECK(g.pl.speed > 8.5f);
  CHECK(g.distanceMeters() > 100u);

  // Full brake for 3 seconds -> drops toward kMinSpeed without going negative/below min.
  InState brk{};
  brk.sy = -1.0f;
  brk.brake = true;
  for (int i = 0; i < 300; ++i) {
    for (auto& e : g.ents) e.t = E_NONE;
    g.fuel = 100.0f;
    g.stepInput(0.01f, brk);
    CHECK(g.pl.speed >= RoadChaseGame::kMinSpeed - 0.01f);
  }
  CHECK(g.pl.speed < 2.3f);

  // Steer right then steer far left past ROAD_L - 0.7f -> loses 1 life ("OFF ROAD!") & stays bounded (MODE_NORMAL).
  RoadChaseGame steerGame;
  steerGame.reset(0, 0x1234567u);
  steerGame.newGame(MODE_NORMAL);
  steerGame.pl.invuln = 0.0f;
  InState steerRight{};
  steerRight.sx = 1.0f;
  for (int i = 0; i < 25; ++i) {
    for (auto& e : steerGame.ents) e.t = E_NONE;
    steerGame.stepInput(0.01f, steerRight);
  }
  CHECK(steerGame.pl.b > initialB + 0.5f);

  InState steerOffLeft{};
  steerOffLeft.sx = -1.0f;
  for (int i = 0; i < 200 && steerGame.pl.dead <= 0.0f; ++i) {
    for (auto& e : steerGame.ents) e.t = E_NONE;
    steerGame.stepInput(0.01f, steerOffLeft);
    CHECK(steerGame.pl.b >= RoadChaseGame::ROAD_L - 1.2f);
  }
  CHECK(steerGame.lives == 2);
  CHECK(steerGame.pl.dead > 0.0f);

  if (g_failures == f0) std::puts("PASS dual-stick mapping, throttle/brake speed bounds & off-road crash");
}

void testDeterminismDifficultyAndStateTransitions() {
  const int f0 = g_failures;

  // 1. State machine: ST_TITLE <-> ST_HELP -> ST_PLAY -> ST_PAUSE (frozen!) -> Resume / Restart -> ST_OVER.
  RoadChaseGame g;
  g.reset(0, 0xCAFEBABEu);
  CHECK(g.state == ST_TITLE);

  // Attract mode advances road on ST_TITLE.
  const float titleA0 = g.pl.a;
  g.stepInput(0.10f, {});
  CHECK(g.pl.a > titleA0);

  // SELECT opens ST_HELP (Instructions), B returns to ST_TITLE, START begins ST_PLAY.
  InState sel{};
  sel.selEdge = true;
  g.stepInput(0.01f, sel);
  CHECK(g.state == ST_HELP);

  InState back{};
  back.brakeEdge = true;
  g.stepInput(0.01f, back);
  CHECK(g.state == ST_TITLE);

  InState start{};
  start.startEdge = true;
  g.stepInput(0.01f, start);
  CHECK(g.state == ST_PLAY);
  CHECK(g.lives == 3 && g.pl.hull == RoadChaseGame::kMaxHull);
  CHECK(g.pl.sp == SP_SMOKE && g.pl.ammo == 3);

  // Advance 50 steps, then PAUSE via START: stepping while paused must NOT change simulation!
  for (int i = 0; i < 50; ++i) g.stepInput(0.01f, {});
  g.stepInput(0.01f, start);
  CHECK(g.state == ST_PAUSE);
  const float pausedA = g.pl.a;
  const float pausedFuel = g.fuel;
  const uint32_t pausedScore = g.score;
  for (int i = 0; i < 200; ++i) {
    InState noisy{};
    noisy.sx = 1.0f;
    noisy.sy = 1.0f;
    noisy.fire = true;
    g.stepInput(0.01f, noisy);
  }
  CHECK(g.state == ST_PAUSE);
  CHECK(g.pl.a == pausedA && g.fuel == pausedFuel && g.score == pausedScore);

  // Resume via START, advance, then pause and SELECT to restart cleanly!
  g.stepInput(0.01f, start);
  CHECK(g.state == ST_PLAY);
  g.stepInput(0.05f, {});
  CHECK(g.pl.a > pausedA);
  g.stepInput(0.01f, start);
  CHECK(g.state == ST_PAUSE);
  g.stepInput(0.01f, sel);
  CHECK(g.state == ST_PLAY && g.score == 0u && g.lives == 3);

  // 2. Deterministic simulation & difficulty scaling across two independent instances.
  RoadChaseGame a, b;
  a.reset(100, 0x1234567u);
  b.reset(100, 0x1234567u);
  a.newGame();
  b.newGame();
  for (int step = 1; step <= 600; ++step) {
    StickSample s;
    s.online = true;
    s.vx = (step % 80 < 40) ? 0.25f : -0.25f;
    s.vy = -0.3f;
    s.buttonDown = (step % 15 == 0);
    s.clickEdge = (step % 15 == 0);
    PadEvents p;
    p.online = true;
    p.x = (step == 180);
    a.step(uint32_t(100 + step * 10), s, p);
    b.step(uint32_t(100 + step * 10), s, p);
  }
  CHECK(a.stateDigest() == b.stateDigest());
  CHECK(a.score == b.score && a.rngState == b.rngState);

  // Difficulty tier & winding road curvature scale with progress.
  RoadChaseGame diffGame;
  diffGame.reset(0, 0x1234567u);
  diffGame.newGame();
  CHECK(diffGame.difficultyTier() == 1);
  diffGame.tGame = 180.0f;
  diffGame.pl.a = 900.0f;
  CHECK(diffGame.difficultyTier() >= 4);
  bool sawCurveShift = false;
  for (int z = 0; z < 200; z += 7) {
    if (RoadChaseGame::roadCenterScreenX(float(z), 180.0f) != kWidth / 2) {
      sawCurveShift = true;
    }
  }
  CHECK(sawCurveShift);

  if (g_failures == f0) std::puts("PASS state machine, pause freeze, restart, determinism & difficulty ramp");
}

void testCombatCollisionsSmokeAndWeaponVan() {
  const int f0 = g_failures;

  // 1. Forward fire destroys Enemy Gunner (+1000) & Rammer (+750), while shooting Civilian penalizes (-500 + noScoreT) in MODE_NORMAL.
  RoadChaseGame g;
  g.reset(0, 0x1234567u);
  g.newGame(MODE_NORMAL);
  for (auto& e : g.ents) e.t = E_NONE;
  g.spawnT = 999.0f;  // Suppress random traffic during targeted collision checks
  g.vanT = 999.0f;
  g.pl.invuln = 0.0f;

  Ent* gunner = g.spawn(E_GUNNER, g.pl.a + 4.0f, g.pl.b);
  CHECK(gunner != nullptr);
  if (gunner) {
    gunner->va = g.pl.speed;
  }

  auto countType = [](const RoadChaseGame& game, EType t) {
    int n = 0;
    for (const auto& e : game.ents) {
      if (e.t == t) ++n;
    }
    return n;
  };

  InState shoot{};
  shoot.fire = true;
  for (int i = 0; i < 60 && countType(g, E_GUNNER) > 0; ++i) {
    g.stepInput(0.01f, shoot);
  }
  CHECK(countType(g, E_GUNNER) == 0);
  CHECK(g.score >= 1000u);

  // Civilian penalty check: shooting E_CIV deducts 500 and sets noScoreT > 0.
  const uint32_t beforeCivScore = g.score;
  Ent* civ = g.spawn(E_CIV, g.pl.a + 3.5f, g.pl.b);
  if (civ) civ->va = g.pl.speed;
  for (int i = 0; i < 40 && countType(g, E_CIV) > 0; ++i) {
    g.stepInput(0.01f, shoot);
  }
  CHECK(countType(g, E_CIV) == 0);
  CHECK(g.noScoreT > 2.0f);
  CHECK(g.score < beforeCivScore);

  // 2. Smoke Screen (SP_SMOKE) consumes limited ammo in MODE_NORMAL, spins pursuing enemy (+100), and blocks E_EBULLET!
  RoadChaseGame sg;
  sg.reset(0, 0x1234567u);
  sg.newGame(MODE_NORMAL);
  for (auto& e : sg.ents) e.t = E_NONE;
  sg.spawnT = 999.0f;
  sg.vanT = 999.0f;
  sg.pl.invuln = 0.0f;
  CHECK(sg.pl.sp == SP_SMOKE && sg.pl.ammo == 3);

  // Spawn pursuing Rammer just behind player's rear bumper (car length = 1.6f -> a <= -1.85f).
  Ent* pursuer = sg.spawn(E_RAMMER, sg.pl.a - 1.9f, sg.pl.b);
  if (pursuer) pursuer->va = sg.pl.speed + 1.5f;
  Ent* enemyShot = sg.spawn(E_EBULLET, sg.pl.a - 1.2f, sg.pl.b + 0.2f);
  if (enemyShot) {
    enemyShot->va = sg.pl.speed + 2.0f;
    enemyShot->timer = 1.0f;
  }

  InState dropSmoke{};
  dropSmoke.specialEdge = true;
  sg.stepInput(0.01f, dropSmoke);
  CHECK(sg.pl.ammo == 2);

  bool sawPursuerSpin = false;
  for (int i = 0; i < 20; ++i) {
    sg.stepInput(0.01f, {});
    for (const auto& e : sg.ents) {
      if (e.t == E_RAMMER && e.spin > 0.5f) sawPursuerSpin = true;
    }
  }
  CHECK(sawPursuerSpin);
  CHECK(countType(sg, E_EBULLET) == 0);
  CHECK(sg.pl.hull == RoadChaseGame::kMaxHull);  // Player protected!

  // Exhaust remaining 2 smoke charges -> ammo hits 0, sp becomes SP_NONE, extra press never underflows.
  sg.stepInput(0.01f, dropSmoke);
  sg.stepInput(0.01f, dropSmoke);
  CHECK(sg.pl.ammo == 0 && sg.pl.sp == SP_NONE);
  sg.stepInput(0.01f, dropSmoke);
  CHECK(sg.pl.ammo == 0);

  // 3. Allied "W" Weapon Van (E_VAN) rear handoff replenishes special ammo (6) + fuel + 300 pts!
  sg.fuel = 50.0f;
  Ent* van = sg.spawn(E_VAN, sg.pl.a + 1.1f, sg.pl.b);
  if (van) van->va = sg.pl.speed - 2.0f;
  for (int i = 0; i < 25; ++i) {
    sg.stepInput(0.01f, {});
  }
  CHECK(sg.pl.ammo == 6 && sg.pl.sp != SP_NONE);
  CHECK(sg.fuel > 70.0f);

  // 4. Progressive hull damage -> life loss -> GameOver in MODE_NORMAL (held fire does NOT skip ST_OVER!).
  RoadChaseGame dg;
  dg.reset(0, 0x1234567u);
  dg.newGame(MODE_NORMAL);
  dg.lives = 1;
  dg.pl.hull = 2;
  dg.pl.invuln = 0.0f;
  dg.spawnT = 999.0f;
  dg.vanT = 999.0f;

  // First enemy bullet hit reduces hull 2 -> 1 and grants brief invuln (not instant death).
  Ent* eb1 = dg.spawn(E_EBULLET, dg.pl.a + 0.5f, dg.pl.b + 0.2f);
  if (eb1) {
    eb1->va = 0.0f;
    eb1->timer = 1.0f;
  }
  dg.stepInput(0.01f, shoot);  // Holding fire while hit!
  CHECK(dg.pl.hull == 1 && dg.lives == 1 && dg.pl.dead <= 0.0f && dg.pl.invuln > 0.5f);

  // Wait out invuln, take second hit -> hull 1 -> 0 -> life lost -> death timer -> ST_OVER!
  dg.pl.invuln = 0.0f;
  Ent* eb2 = dg.spawn(E_EBULLET, dg.pl.a + 0.5f, dg.pl.b + 0.2f);
  if (eb2) {
    eb2->va = 0.0f;
    eb2->timer = 1.0f;
  }
  for (int i = 0; i < 200; ++i) {
    // Keep fire held continuously (fireEdge = false) across death: must stay on ST_OVER!
    InState heldFire{};
    heldFire.fire = true;
    heldFire.fireEdge = false;
    dg.stepInput(0.01f, heldFire);
  }
  CHECK(dg.state == ST_OVER && dg.lives == 0);

  // Fresh fireEdge or startEdge restarts cleanly from ST_OVER!
  InState freshRetry{};
  freshRetry.fire = true;
  freshRetry.fireEdge = true;
  dg.stepInput(0.01f, freshRetry);
  CHECK(dg.state == ST_PLAY && dg.lives == 3 && dg.pl.hull == RoadChaseGame::kMaxHull);

  if (g_failures == f0) std::puts("PASS combat, civilian penalty, smoke defense, W-van handoff & hull/lives/GameOver");
}

void testRolloverStallsSchedulerAndOverlayInvariance() {
  const int f0 = g_failures;

  // 1. Bounded 5000 ms stall clamps to kMaxStepMs (100 ms) and uint32_t rollover is exact.
  RoadChaseGame g;
  g.reset(0xFFFFFFE0u, 0x1234567u);
  g.newGame();
  const float a0 = g.pl.a;
  StickSample sOnline{true, false, false, false, 512, 512, 2, 6, 0.0f, 0.0f};
  PadEvents pOnline{true};
  g.step(0x00000008u, sOnline, pOnline);  // Exact 40 ms across 0xFFFFFFFF rollover!
  const float delta40 = g.pl.a - a0;
  CHECK(delta40 > 0.15f && delta40 < 0.30f);

  const float beforeStall = g.pl.a;
  g.step(0x00001390u, sOnline, pOnline);  // ~5000 ms jump -> clamped to 100 ms!
  const float deltaStall = g.pl.a - beforeStall;
  CHECK(deltaStall > 0.40f && deltaStall <= RoadChaseGame::kMaxSpeed * 0.105f);

  // 2. Strict proof that toggling Y (overlayVisible) NEVER alters game physics or RNG!
  RoadChaseGame hudKeep, hudToggle;
  hudKeep.reset(0, 0x778899AAu);
  hudToggle.reset(0, 0x778899AAu);
  hudKeep.newGame();
  hudToggle.newGame();
  for (int step = 1; step <= 400; ++step) {
    StickSample st{true, false, (step % 12 == 0), (step % 12 == 0), 300, 700, 2, 6, -0.35f, -0.4f};
    PadEvents pKeep{true};
    pKeep.x = (step == 90);
    PadEvents pTog = pKeep;
    pTog.y = (step % 25 == 0);  // Toggle HUD overlay 16 times mid-chase!
    hudKeep.step(uint32_t(step * 10), st, pKeep);
    hudToggle.step(uint32_t(step * 10), st, pTog);
    CHECK(hudKeep.stateDigest() == hudToggle.stateDigest());
  }
  // 16 toggles -> back to true; toggle once more to confirm opposite overlay state!
  PadEvents oneMoreY{true};
  oneMoreY.y = true;
  hudToggle.step(4010, sOnline, oneMoreY);
  hudKeep.step(4010, sOnline, {true});
  CHECK(hudKeep.overlayVisible && !hudToggle.overlayVisible);
  CHECK(hudKeep.stateDigest() == hudToggle.stateDigest());

  // 3. Scheduler 10 ms input vs 40 ms display with simulated 100 ms SPI stalls & rollover.
  RoadChaseScheduler sched;
  sched.reset(0xFFFFFFC0u, 0x1234567u);
  PadEvents startPress{true};
  startPress.start = true;
  sched.onInputPoll(0xFFFFFFD6u, sOnline, startPress);  // 10 ms before 0xFFFFFFE0u!
  CHECK(sched.game.state == ST_PLAY);

  bool transferInFlight = false;
  uint32_t busyUntil = 0;
  uint32_t xferStart = 0;
  RoadChaseSnapshot activeSnap;
  int frameIdx = 0;
  for (int i = 0; i < 60; ++i) {
    const uint32_t t = 0xFFFFFFE0u + uint32_t(i * 10);
    StickSample move{true, false, false, false, 300, 250, 2, 6, 0.45f, -0.40f};
    PadEvents p{true};
    if (i == 15) p.x = true;  // Smoke deployed right during a 100 ms SPI stall!
    sched.onInputPoll(t, move, p);

    if (transferInFlight && int32_t(t - busyUntil) >= 0) {
      sched.completeDisplayFrame(t, uint32_t(t - xferStart), true, activeSnap);
      transferInFlight = false;
      CHECK(!sched.shouldRunDisplay(t));  // Catch-up without burst!
    }
    if (!transferInFlight && sched.shouldRunDisplay(t)) {
      sched.takeSnapshot(t, activeSnap);
      transferInFlight = true;
      xferStart = t;
      ++frameIdx;
      const uint32_t dur = (frameIdx % 3 == 0) ? 100u : 20u;
      busyUntil = t + dur;
    }
  }
  int smokeCnt = 0;
  for (const auto& e : sched.game.ents) {
    if (e.t == E_SMOKE) ++smokeCnt;
  }
  CHECK(sched.game.pl.ammo == 3);  // Unlimited in MODE_CREATIVE.
  CHECK(smokeCnt >= 1);           // Smoke edge was NOT dropped during 100 ms stall!
  CHECK(sched.telemetry().inputMaxGapMs == 10u);
  CHECK(sched.telemetry().displayMaxGapMs >= 100u);
  CHECK(sched.telemetry().maxInputLatencyMs >= 100u);

  if (g_failures == f0) std::puts("PASS rollover, 100ms stall clamp, Y-overlay physics invariance & 10ms/40ms scheduler");
}

void testRendererPolarityStatusOverlayAndU8g2Packing() {
  const int f0 = g_failures;

  // 1. DisplayFrame bounds guards & polarity.
  std::array<uint8_t, sizeof(DisplayFrame) + 16> raw{};
  raw.fill(0xA5);
  auto* df = new (raw.data() + 8) DisplayFrame();
  df->clearWhite();
  df->setWhite(-5, 10, false);
  df->setWhite(400, 10, false);
  df->setWhite(10, -1, false);
  df->setWhite(10, 300, false);
  df->setWhite(0, 0, false);
  df->setWhite(399, 299, false);
  CHECK(!df->isWhite(0, 0) && !df->isWhite(399, 299));
  CHECK(df->isWhite(200, 150));
  for (int i = 0; i < 8; ++i) {
    CHECK(raw[i] == 0xA5 && raw[raw.size() - 1 - i] == 0xA5);
  }

  // 2. Render full scene with overlay ON vs OFF: check exact APP-STATUS-BAR fields & 1-px halo!
  RoadChaseScheduler sched;
  sched.reset(0, 0x1234567u);
  sched.game.newGame();
  sched.game.stepInput(0.5f, {});
  RoadChaseSnapshot snapOn;
  sched.takeSnapshot(500, snapOn);
  snapOn.overlayVisible = true;
  RoadChaseSnapshot snapOff = snapOn;
  snapOff.overlayVisible = false;

  DisplayFrame frameOn, frameOff;
  renderDisplayFrame(snapOn, frameOn);
  renderDisplayFrame(snapOff, frameOff);
  CHECK(frameOn.fnv1aHash() != 0u);
  CHECK(frameOn.fnv1aHash() != frameOff.fnv1aHash());

  // Verify exact "ROADCHASE V0.2.1 2026-12-03" at (8, 6) scale=2 and right-aligned "BAT --".
  char expectedLeft[48];
  std::snprintf(expectedLeft, sizeof(expectedLeft), "%s V%s %s", appName, version, created);
  CHECK(std::strcmp(expectedLeft, "ROADCHASE V0.2.1 2026-12-03") == 0);
  const int scale = 2;
  int curX = 8;
  for (size_t i = 0; expectedLeft[i] != '\0'; ++i) {
    const uint8_t* g = opentoy_tiny_ui::glyph3x5(expectedLeft[i]);
    for (int r = 0; r < 5; ++r) {
      for (int c = 0; c < 3; ++c) {
        const bool expectedInk = (g[r] & (4u >> c)) != 0;
        if (expectedInk) {
          CHECK(!frameOn.isWhite(curX + c * scale, 6 + r * scale));
        }
      }
    }
    curX += 4 * scale;
  }

  const int batX = kWidth - 8 - opentoy_tiny_ui::textWidth3x5(batteryText, scale);
  CHECK(curX - scale < batX);
  int bx = batX;
  for (size_t i = 0; batteryText[i] != '\0'; ++i) {
    const uint8_t* g = opentoy_tiny_ui::glyph3x5(batteryText[i]);
    for (int r = 0; r < 5; ++r) {
      for (int c = 0; c < 3; ++c) {
        if ((g[r] & (4u >> c)) != 0) {
          CHECK(!frameOn.isWhite(bx + c * scale, 6 + r * scale));
        }
      }
    }
    bx += 4 * scale;
  }

  // Verify no opaque full-width header bar: between left status text and BAT -- (x=240..330, y=6..15),
  // road surface pixels remain white/light!
  int whiteHeaderGapPixels = 0;
  for (int y = 6; y <= 15; ++y) {
    for (int x = 245; x <= 325; ++x) {
      if (frameOn.isWhite(x, y)) ++whiteHeaderGapPixels;
    }
  }
  CHECK(whiteHeaderGapPixels > 400);

  // Verify distinct non-blank frames across ST_TITLE, ST_HELP, ST_PLAY, ST_PAUSE, ST_OVER.
  uint32_t hashes[5]{};
  const GState states[5] = {ST_TITLE, ST_HELP, ST_PLAY, ST_PAUSE, ST_OVER};
  for (int i = 0; i < 5; ++i) {
    RoadChaseSnapshot s = snapOn;
    s.state = states[i];
    DisplayFrame f;
    renderDisplayFrame(s, f);
    hashes[i] = f.fnv1aHash();
    for (int j = 0; j < i; ++j) {
      CHECK(hashes[i] != hashes[j]);
    }
  }

  // 3. ST7305 U8G2_R1 packing (15,200 bytes, 304-byte stride, padding cols 300..303 untouched).
  std::array<uint8_t, 15202> guarded{};
  guarded.front() = 0xA5;
  guarded.back() = 0x5A;
  uint8_t* u8buf = guarded.data() + 1;
  std::fill(u8buf, u8buf + 15200, 0xCC);
  DisplayFrame pat;
  for (int y = 0; y < 300; ++y) {
    for (int x = 0; x < 400; ++x) {
      pat.setWhite(x, y, ((x * 3 + y * 5) & 1) == 0);
    }
  }
  packToU8g2R1(pat, u8buf, 15200);
  CHECK(guarded.front() == 0xA5 && guarded.back() == 0x5A);
  for (int row = 0; row < 50; ++row) {
    for (int padCol = 300; padCol < 304; ++padCol) {
      CHECK(u8buf[row * 304 + padCol] == 0xCC);
    }
  }
  int pixelMismatches = 0;
  for (int y = 0; y < 300; ++y) {
    for (int x = 0; x < 400; ++x) {
      const bool expectedWhite = ((x * 3 + y * 5) & 1) == 0;
      const uint8_t byteVal = u8buf[(x >> 3) * 304 + (299 - y)];
      const bool actualWhite = (byteVal & uint8_t(1u << (x & 7))) != 0;
      if (actualWhite != expectedWhite) ++pixelMismatches;
    }
  }
  CHECK(pixelMismatches == 0);

  if (g_failures == f0) std::puts("PASS DisplayFrame guards, APP-STATUS-BAR halo/non-opaque check & U8G2_R1 304-stride pack");
}

void testFractionalTravelScoreAndFuelHudRegressions() {
  const int f0 = g_failures;

  // Defect 1a: 10 s neutral cruise with 10 ms vs 20 ms slices must yield matching travel score
  // (repro previously gave score=1000 at 10ms vs score=500 at 20ms).
  RoadChaseGame g10, g20;
  g10.reset(0, 0x1234567u);
  g20.reset(0, 0x1234567u);
  g10.newGame();
  g20.newGame();
  g10.spawnT = g10.vanT = 999.0f;
  g20.spawnT = g20.vanT = 999.0f;
  g10.pl.speed = RoadChaseGame::kCruiseSpeed;  // Exact constant speed 5.5 tiles/s
  g20.pl.speed = RoadChaseGame::kCruiseSpeed;
  for (int i = 0; i < 1000; ++i) {
    g10.fuel = 100.0f;
    g10.stepInput(0.01f, {});
  }
  for (int i = 0; i < 500; ++i) {
    g20.fuel = 100.0f;
    g20.stepInput(0.02f, {});
  }
  CHECK(std::fabs(g10.pl.a - 55.0f) < 0.05f);
  CHECK(std::fabs(g20.pl.a - 55.0f) < 0.05f);
  CHECK(g10.score == 550u);
  CHECK(g20.score == 550u);
  CHECK(g10.score == g20.score);

  // Also check g.step() 10 ms vs 20 ms from default resetPlayer() acceleration over 10 s:
  RoadChaseGame s10, s20;
  s10.reset(0, 0x1234567u);
  s20.reset(0, 0x1234567u);
  s10.newGame();
  s20.newGame();
  s10.spawnT = s10.vanT = 999.0f;
  s20.spawnT = s20.vanT = 999.0f;
  StickSample online{true};
  PadEvents padOn{true};
  for (int i = 1; i <= 1000; ++i) {
    s10.fuel = 100.0f;
    s10.step(uint32_t(i * 10), online, padOn);
  }
  for (int i = 1; i <= 500; ++i) {
    s20.fuel = 100.0f;
    s20.step(uint32_t(i * 20), online, padOn);
  }
  CHECK(std::abs(int(s10.score) - int(s20.score)) <= 1);
  CHECK(s10.score >= 540u && s10.score <= 555u);

  // Defect 1b: Low-speed (2.0 tiles/s) at 10 ms slices must accumulate nonzero score (~20 pts/s).
  RoadChaseGame lowSpd;
  lowSpd.reset(0, 0x1234567u);
  lowSpd.newGame();
  lowSpd.spawnT = lowSpd.vanT = 999.0f;
  InState fullBrake{};
  fullBrake.sy = -1.0f;
  fullBrake.brake = true;
  lowSpd.pl.speed = RoadChaseGame::kMinSpeed;
  for (int i = 0; i < 100; ++i) {  // 1.0 s at 2.0 tiles/s -> 20 pts
    lowSpd.fuel = 100.0f;
    lowSpd.stepInput(0.01f, fullBrake);
  }
  CHECK(lowSpd.score == 20u);

  // Defect 1c: During noScoreT civilian-hit penalty (MODE_NORMAL), travel score is discarded (not paid out later),
  // and newGame() resets any fractional carry (digest includes carry).
  RoadChaseGame pen;
  pen.reset(0, 0x1234567u);
  pen.newGame(MODE_NORMAL);
  pen.spawnT = pen.vanT = 999.0f;
  pen.pl.speed = RoadChaseGame::kMinSpeed;  // 0.2 pts per 10ms -> builds 0.8 fractional carry in 4 steps
  for (int i = 0; i < 4; ++i) pen.stepInput(0.01f, fullBrake);
  CHECK(pen.score == 0u);

  RoadChaseGame freshCompare;
  freshCompare.reset(0, 0x1234567u);
  freshCompare.newGame(MODE_NORMAL);
  freshCompare.spawnT = freshCompare.vanT = 999.0f;
  freshCompare.pl.a = pen.pl.a;
  freshCompare.pl.b = pen.pl.b;
  freshCompare.pl.speed = pen.pl.speed;
  freshCompare.pl.invuln = pen.pl.invuln;
  freshCompare.pl.fireCd = pen.pl.fireCd;
  freshCompare.camA = pen.camA;
  freshCompare.fuel = pen.fuel;
  freshCompare.banner = pen.banner;
  freshCompare.tGame = pen.tGame;
  CHECK(pen.stateDigest() != freshCompare.stateDigest());  // Fractional remainder is in digest!

  // Trigger noScoreT penalty for 0.50 s: discards the 0.8 carry and awards 0 during penalty,
  // then after penalty expires, 1 step of 0.2 pts must NOT jump to 1 pt from stale carry!
  pen.score = 100u;
  pen.noScoreT = 0.50f;
  for (int i = 0; i < 50; ++i) {
    pen.fuel = 100.0f;
    pen.stepInput(0.01f, fullBrake);
  }
  CHECK(pen.score == 100u);
  pen.stepInput(0.01f, fullBrake);  // +0.2 pts from 0.0 carry -> still 100u!
  CHECK(pen.score == 100u);
  for (int i = 0; i < 4; ++i) pen.stepInput(0.01f, fullBrake);  // +0.8 -> 1.0 -> 101u!
  CHECK(pen.score == 101u);

  // newGame() resets carry cleanly so 4 steps of 0.2 pts after newGame() stays 0u.
  pen.stepInput(0.01f, fullBrake);  // +0.2 carry
  pen.stepInput(0.01f, fullBrake);  // +0.4 carry
  pen.stepInput(0.01f, fullBrake);  // +0.6 carry
  pen.stepInput(0.01f, fullBrake);  // +0.8 carry
  pen.newGame(MODE_NORMAL);
  pen.spawnT = pen.vanT = 999.0f;
  pen.pl.speed = RoadChaseGame::kMinSpeed;
  for (int i = 0; i < 4; ++i) pen.stepInput(0.01f, fullBrake);
  CHECK(pen.score == 0u);

  // Defect 2: Fuel readout AND non-color low-fuel warning must alter rendered pixels even when
  // gadget ammo (default SMOKE:3) is active in MODE_NORMAL / MODE_AUTO, in both normal and Performance modes!
  RoadChaseScheduler sched;
  sched.reset(0, 0x1234567u);
  sched.game.newGame(MODE_NORMAL);
  CHECK(sched.game.pl.sp == SP_SMOKE && sched.game.pl.ammo == 3);

  RoadChaseSnapshot snap100, snap60, snapLow;
  sched.takeSnapshot(100, snap100);
  snap100.fuel = 100.0f;
  snap60 = snap100;
  snap60.fuel = 60.0f;
  snapLow = snap100;
  snapLow.fuel = 12.0f;  // Low fuel (<= 25%)

  for (bool overlayVis : {true, false}) {
    snap100.overlayVisible = overlayVis;
    snap60.overlayVisible = overlayVis;
    snapLow.overlayVisible = overlayVis;

    DisplayFrame f100, f60, fLow;
    renderDisplayFrame(snap100, f100);
    renderDisplayFrame(snap60, f60);
    renderDisplayFrame(snapLow, fLow);

    CHECK(f100.fnv1aHash() != f60.fnv1aHash());
    CHECK(f60.fnv1aHash() != fLow.fnv1aHash());
    CHECK(f100.fnv1aHash() != fLow.fnv1aHash());

    // Low-fuel non-color warning badge in top-left HUD area (x=8..110, y=32..46) must add dark pixels!
    int darkBadge60 = 0, darkBadgeLow = 0;
    for (int y = 32; y <= 46; ++y) {
      for (int x = 8; x <= 110; ++x) {
        if (!f60.isWhite(x, y)) ++darkBadge60;
        if (!fLow.isWhite(x, y)) ++darkBadgeLow;
      }
    }
    CHECK(darkBadgeLow > darkBadge60 + 150);
  }

  if (g_failures == f0) std::puts("PASS fractional travel scoring (10ms==20ms, low-speed, penalty, reset) & fuel/low-fuel HUD");
}

void testCreativeModeInvincibleWeaponsAndProgress() {
  const int f0 = g_failures;

  // 1. Default newGame() starts MODE_CREATIVE with full hull, lives, fuel, and selectable unlimited gadgets.
  RoadChaseGame g;
  g.reset(0, 0x1234567u);
  g.newGame();
  CHECK(g.state == ST_PLAY);
  CHECK(g.mode == MODE_CREATIVE);
  CHECK(g.lives == 3 && g.pl.hull == RoadChaseGame::kMaxHull && g.fuel == 100.0f);
  CHECK(g.pl.sp == SP_SMOKE);

  // 2. Steer hard off left/right road edges -> NEVER dies, NEVER drains fuel, NEVER spins!
  InState hardLeft{};
  hardLeft.sx = -1.0f;
  for (int i = 0; i < 400; ++i) {
    for (auto& e : g.ents) e.t = E_NONE;
    g.stepInput(0.01f, hardLeft);
    CHECK(g.state == ST_PLAY);
    CHECK(g.lives == 3 && g.pl.hull == RoadChaseGame::kMaxHull);
    CHECK(g.pl.dead == 0.0f && g.pl.spin == 0.0f);
    CHECK(g.fuel == 100.0f);
    CHECK(g.pl.b >= RoadChaseGame::ROAD_L - 0.7f);
  }
  InState hardRight{};
  hardRight.sx = 1.0f;
  for (int i = 0; i < 400; ++i) {
    for (auto& e : g.ents) e.t = E_NONE;
    g.stepInput(0.01f, hardRight);
    CHECK(g.state == ST_PLAY && g.lives == 3 && g.pl.hull == RoadChaseGame::kMaxHull);
    CHECK(g.pl.dead == 0.0f && g.pl.spin == 0.0f);
    CHECK(g.pl.b + 0.8f <= RoadChaseGame::ROAD_R + 0.7f);
  }

  // 3. Direct enemy bullets, enemy rammer collisions, and civilian collisions never kill, damage, or spin player!
  g.pl.b = RoadChaseGame::laneB(1);
  g.pl.invuln = 0.0f;
  g.spawnT = g.vanT = 999.0f;
  Ent* eb = g.spawn(E_EBULLET, g.pl.a + 0.4f, g.pl.b + 0.2f);
  if (eb) {
    eb->va = 0.0f;
    eb->timer = 1.0f;
  }
  Ent* ram = g.spawn(E_RAMMER, g.pl.a + 0.4f, g.pl.b);
  if (ram) ram->va = g.pl.speed;
  for (int i = 0; i < 30; ++i) {
    g.stepInput(0.01f, {});
    CHECK(g.lives == 3 && g.pl.hull == RoadChaseGame::kMaxHull && g.pl.dead == 0.0f && g.pl.spin == 0.0f);
  }

  // 4. SELECT cycles SMOKE -> OIL -> MISSILE -> SMOKE during CREATIVE ST_PLAY; X deploys with bounded cooldown
  //    and NEVER depletes ammo!
  auto countType = [](const RoadChaseGame& game, EType t) {
    int n = 0;
    for (const auto& e : game.ents) {
      if (e.t == t) ++n;
    }
    return n;
  };
  for (auto& e : g.ents) e.t = E_NONE;
  InState cycle{};
  cycle.selEdge = true;
  InState deploy{};
  deploy.specialEdge = true;

  CHECK(g.pl.sp == SP_SMOKE);
  g.stepInput(0.01f, deploy);
  CHECK(countType(g, E_SMOKE) == 1);
  // Bounded cooldown blocks rapid spam immediately, then allows deploy again after 0.35 s!
  g.stepInput(0.01f, deploy);
  CHECK(countType(g, E_SMOKE) == 1);
  for (int i = 0; i < 40; ++i) g.stepInput(0.01f, {});

  g.stepInput(0.01f, cycle);
  CHECK(g.pl.sp == SP_OIL);
  g.stepInput(0.01f, deploy);
  CHECK(countType(g, E_OIL) == 1);
  for (int i = 0; i < 40; ++i) g.stepInput(0.01f, {});

  g.stepInput(0.01f, cycle);
  CHECK(g.pl.sp == SP_MISSILE);
  g.stepInput(0.01f, deploy);
  CHECK(countType(g, E_MISSILE) == 1);
  for (int i = 0; i < 40; ++i) g.stepInput(0.01f, {});

  g.stepInput(0.01f, cycle);
  CHECK(g.pl.sp == SP_SMOKE);
  CHECK(g.pl.ammo > 0);

  // 5. Shooting enemies scores & advances; shooting civilians has ZERO score penalty and ZERO noScoreT freeze!
  for (auto& e : g.ents) e.t = E_NONE;
  g.score = 1000u;
  g.noScoreT = 0.0f;
  Ent* civ = g.spawn(E_CIV, g.pl.a + 3.0f, g.pl.b);
  if (civ) civ->va = g.pl.speed;
  InState shoot{};
  shoot.fire = true;
  for (int i = 0; i < 40 && countType(g, E_CIV) > 0; ++i) {
    g.stepInput(0.01f, shoot);
  }
  CHECK(countType(g, E_CIV) == 0);
  CHECK(g.noScoreT == 0.0f);
  CHECK(g.score >= 1000u);

  // Scene progression still advances past SCENE_LEN!
  g.pl.a = RoadChaseGame::SCENE_LEN + 2.0f;
  g.stepInput(0.01f, {});
  CHECK(g.sceneIdx == 1);
  CHECK(g.creativeBestScore >= g.score);
  CHECK(g.creativeBestDistM >= g.distanceMeters());

  if (g_failures == f0) std::puts("PASS CREATIVE mode invincibility, unlimited selectable gadgets, no penalty & progression");
}

void testIdleAutoplayTakeoverAndSeparateBests() {
  const int f0 = g_failures;

  // 1. Title enters MODE_AUTO after 30 s; deadzone noise, disconnects, and millis() wrap do NOT reset idle.
  RoadChaseGame g;
  g.reset(0xFFFFF800u, 0x1234567u);
  CHECK(g.state == ST_TITLE && g.mode == MODE_CREATIVE);

  uint32_t nowMs = 0xFFFFF800u;
  for (int step = 0; step < 2990; ++step) {  // 29.90 s across 32-bit wrap
    nowMs += 10u;
    StickSample noisy{};
    noisy.online = (step % 3 != 0);  // Intermittently offline/reconnecting
    noisy.justConnected = (step % 3 == 1);
    noisy.rawX = uint16_t(512 + ((step % 11) - 5) * 10);  // Inside deadzone 72 -> vx=0
    noisy.rawY = uint16_t(512 - ((step % 9) - 4) * 10);   // Inside deadzone 72 -> vy=0
    noisy.vx = 0.0f;
    noisy.vy = 0.0f;
    PadEvents padNoisy{};
    padNoisy.online = (step % 4 != 0);
    padNoisy.justConnected = (step % 4 == 1);
    padNoisy.y = (step == 500);  // Y HUD toggle must not interrupt idle or takeover!
    g.step(nowMs, noisy, padNoisy);
  }
  CHECK(g.mode == MODE_CREATIVE && g.state == ST_TITLE);

  // Advance remaining 0.20 s -> enters MODE_AUTO!
  for (int step = 0; step < 20; ++step) {
    nowMs += 10u;
    g.step(nowMs, {true}, {true});
  }
  CHECK(g.mode == MODE_AUTO && g.state == ST_PLAY);

  // 2. Play, Pause, and Help also yield to MODE_AUTO after 30 s idle!
  for (GState testSt : {ST_PLAY, ST_PAUSE, ST_HELP}) {
    RoadChaseGame ig;
    ig.reset(0, 0x1234567u);
    if (testSt == ST_PLAY) ig.newGame(MODE_CREATIVE);
    if (testSt == ST_PAUSE) {
      ig.newGame(MODE_CREATIVE);
      ig.state = ST_PAUSE;
    }
    if (testSt == ST_HELP) ig.state = ST_HELP;

    uint32_t t = 0;
    for (int i = 0; i < 3010; ++i) {
      t += 10u;
      ig.step(t, {false}, {false});
    }
    CHECK(ig.mode == MODE_AUTO && ig.state == ST_PLAY);
  }

  // 3. Real AUTO driver moves, steers/avoids, fires at lined-up enemies, can die & auto-restart,
  //    and tracks AUTO best separately without overwriting CREATIVE best!
  RoadChaseGame ag;
  ag.reset(0, 0x1234567u);
  ag.creativeBestScore = 12345u;
  ag.creativeBestDistM = 4321u;
  ag.hiScore = 12345u;
  ag.newGame(MODE_AUTO);
  ag.spawnT = ag.vanT = 999.0f;

  // Verify AUTO fires at an aligned gunner ahead without civilian blocking!
  Ent* gun = ag.spawn(E_GUNNER, ag.pl.a + 5.0f, ag.pl.b);
  if (gun) gun->va = ag.pl.speed;
  bool autoFired = false;
  for (int i = 0; i < 120; ++i) {
    ag.step(uint32_t((i + 1) * 10), {true}, {true});
    for (const auto& e : ag.ents) {
      if (e.t == E_BULLET) autoFired = true;
    }
  }
  CHECK(autoFired);
  CHECK(ag.score > 0u);
  CHECK(ag.autoBestScore >= ag.score);
  CHECK(ag.creativeBestScore == 12345u && ag.hiScore == 12345u);  // Creative best untouched!

  // Verify AUTO is now protected sightseeing mode: immune to fuel exhaustion, rear rammer & shots,
  // stays ST_PLAY advancing forward while keeping creativeBestScore untouched!
  ag.fuel = 0.01f;
  Ent* rearRam = ag.spawn(E_RAMMER, ag.pl.a - 0.5f, ag.pl.b);
  if (rearRam) rearRam->va = ag.pl.speed + 2.0f;
  Ent* rearShot = ag.spawn(E_EBULLET, ag.pl.a - 0.1f, ag.pl.b + 0.3f);
  if (rearShot) rearShot->va = ag.pl.speed + 6.0f;
  const uint32_t distBeforeDanger = ag.distanceMeters();
  const uint32_t savedAutoBest = ag.autoBestScore;
  for (int i = 0; i < 200; ++i) {
    ag.step(uint32_t(2000 + i * 10), {true}, {true});
    CHECK(ag.state == ST_PLAY && ag.mode == MODE_AUTO);
    CHECK(ag.lives == 3 && ag.pl.hull == RoadChaseGame::kMaxHull);
    CHECK(ag.fuel >= 99.9f && ag.pl.spin == 0.0f && ag.pl.dead == 0.0f);
  }
  CHECK(ag.distanceMeters() > distBeforeDanger + 25u);
  CHECK(ag.autoBestScore >= savedAutoBest);
  CHECK(ag.creativeBestScore == 12345u);

  // 4. Takeover edge cases: pressing START / SELECT / X / stick from AUTO enters fresh CREATIVE ST_PLAY
  //    WITHOUT accidentally pausing, cycling gadget, opening Help, or firing a duplicate button action!
  {
    RoadChaseGame tk;
    tk.reset(0, 0x1234567u);
    tk.newGame(MODE_AUTO);
    tk.score = 999u;
    PadEvents startTap{true};
    startTap.start = true;
    startTap.downMask = (1u << kPinStart);
    tk.step(10, {true}, startTap);
    CHECK(tk.mode == MODE_CREATIVE && tk.state == ST_PLAY);
    CHECK(tk.score < 50u);  // Fresh run started!
  }
  {
    RoadChaseGame tkSel;
    tkSel.reset(0, 0x1234567u);
    tkSel.newGame(MODE_AUTO);
    PadEvents selTap{true};
    selTap.select = true;
    selTap.downMask = (1u << kPinSelect);
    tkSel.step(10, {true}, selTap);
    CHECK(tkSel.mode == MODE_CREATIVE && tkSel.state == ST_PLAY);
    CHECK(tkSel.pl.sp == SP_SMOKE);  // Takeover edge did NOT also cycle gadget!
  }
  {
    RoadChaseGame tkStick;
    tkStick.reset(0, 0x1234567u);
    tkStick.newGame(MODE_AUTO);
    StickSample steer{true};
    steer.vx = 0.8f;
    tkStick.step(10, steer, {true});
    CHECK(tkStick.mode == MODE_CREATIVE && tkStick.state == ST_PLAY);
  }

  // 5. Mode-aware renderer: AUTO label stays visible even when overlayVisible == false!
  RoadChaseScheduler rSched;
  rSched.reset(0, 0x1234567u);
  rSched.game.newGame(MODE_AUTO);
  rSched.game.setOverlayVisible(false);
  RoadChaseSnapshot autoSnap, creativeSnap;
  rSched.takeSnapshot(100, autoSnap);
  rSched.game.newGame(MODE_CREATIVE);
  rSched.game.setOverlayVisible(false);
  rSched.takeSnapshot(110, creativeSnap);
  DisplayFrame dfAuto, dfCreative;
  renderDisplayFrame(autoSnap, dfAuto);
  renderDisplayFrame(creativeSnap, dfCreative);
  CHECK(dfAuto.fnv1aHash() != dfCreative.fnv1aHash());

  // Check "AUTO" glyphs appear at (8, 20) scale=2 even with metadata overlay hidden!
  const char* autoTag = "AUTO";
  int ax = 8;
  for (size_t i = 0; autoTag[i] != '\0'; ++i) {
    const uint8_t* gl = opentoy_tiny_ui::glyph3x5(autoTag[i]);
    for (int r = 0; r < 5; ++r) {
      for (int c = 0; c < 3; ++c) {
        if ((gl[r] & (4u >> c)) != 0) {
          CHECK(!dfAuto.isWhite(ax + c * 2, 20 + r * 2));
        }
      }
    }
    ax += 8;
  }

  if (g_failures == f0) std::puts("PASS idle->AUTO 30s/noise/wrap, real AUTO driver/restart, takeover & separate bests");
}

void testLongSessionsCreativeAndAutoBoundedAndSmooth() {
  const int f0 = g_failures;

  // 1. 30+ minutes (180,000 x 10 ms = 1800 s) simulated human Creative run across scenes/gadgets.
  RoadChaseGame cr;
  cr.reset(0, 0x20261203u);
  cr.newGame(MODE_CREATIVE);
  uint32_t maxEntsCr = 0;
  uint32_t seenScenesCr = 0;
  bool deployedEachGadget[3] = {false, false, false};
  for (int i = 1; i <= 180000; ++i) {
    InState in{};
    in.sx = (i % 400 < 200) ? 0.35f : -0.35f;
    in.sy = 0.75f;
    in.fire = (i % 7 == 0);
    in.selEdge = (i % 1500 == 10);
    in.specialEdge = (i % 90 == 0);
    if (in.specialEdge) {
      if (cr.pl.sp == SP_SMOKE) deployedEachGadget[0] = true;
      else if (cr.pl.sp == SP_OIL) deployedEachGadget[1] = true;
      else if (cr.pl.sp == SP_MISSILE) deployedEachGadget[2] = true;
    }
    cr.stepInput(0.01f, in);
    uint32_t cnt = 0;
    for (const auto& e : cr.ents) {
      if (e.t != E_NONE) ++cnt;
    }
    if (cnt > maxEntsCr) maxEntsCr = cnt;
    seenScenesCr |= (1u << uint32_t(cr.sceneIdx));
    CHECK(cr.state == ST_PLAY && cr.mode == MODE_CREATIVE);
    CHECK(cr.lives == 3 && cr.pl.hull == RoadChaseGame::kMaxHull);
    CHECK(cr.fuel >= 99.9f && cr.pl.ammo >= 3);
  }
  CHECK(maxEntsCr <= uint32_t(RoadChaseGame::MAX_ENT));
  CHECK(seenScenesCr == 0x3Fu);  // Visited all 6 scenes!
  CHECK(deployedEachGadget[0] && deployedEachGadget[1] && deployedEachGadget[2]);
  CHECK(cr.creativeBestScore >= 10000u && cr.creativeBestDistM >= 1000u);
  CHECK(cr.autoBestScore == 0u && cr.autoBestDistM == 0u);

  // 2. 30+ minutes (180,000 x 10 ms = 1800 s) pure idle/AUTO tour session starting from ST_TITLE.
  RoadChaseGame au;
  au.reset(0x50000000u, 0xCAFE2026u);
  au.creativeBestScore = 4321u;
  au.creativeBestDistM = 654u;
  uint32_t maxEntsAu = 0;
  uint32_t seenScenesAu = 0;
  uint32_t prevDistAu = 0;
  const StickSample idleS{true, false, false, false, 512, 512, 0, 0, 0.0f, 0.0f};
  const PadEvents idleP{true};
  uint32_t ms = 0x50000000u;
  for (int i = 1; i <= 183500; ++i) {
    ms += 10u;
    au.step(ms, idleS, idleP);
    if (au.mode == MODE_AUTO) {
      CHECK(au.state == ST_PLAY);
      CHECK(au.distanceMeters() >= prevDistAu);
      prevDistAu = au.distanceMeters();
      seenScenesAu |= (1u << uint32_t(au.sceneIdx));
    }
    uint32_t cnt = 0;
    for (const auto& e : au.ents) {
      if (e.t != E_NONE) ++cnt;
    }
    if (cnt > maxEntsAu) maxEntsAu = cnt;
    CHECK(cnt <= uint32_t(RoadChaseGame::MAX_ENT));
    CHECK(au.creativeBestScore == 4321u && au.creativeBestDistM == 654u);
  }
  CHECK(au.mode == MODE_AUTO);
  CHECK(maxEntsAu <= uint32_t(RoadChaseGame::MAX_ENT));
  CHECK(seenScenesAu == 0x3Fu);
  CHECK(au.routeLaps >= 10u);
  CHECK(au.autoBestScore > 0u && au.autoBestDistM > 50000u);

  if (g_failures == f0) std::puts("PASS 30+ min CREATIVE & 30+ min AUTO deterministic long sessions");
}

void testReviewBugRegressions() {
  const int f0 = g_failures;

  // 1. Supply van docking in normal challenge rules (AUTO uses computeAutoInput() against MODE_NORMAL):
  RoadChaseGame vanNormal;
  vanNormal.reset(0, 0x1234567u);
  vanNormal.newGame(MODE_NORMAL);
  vanNormal.spawnT = vanNormal.vanT = 999.0f;
  vanNormal.fuel = 50.0f;
  vanNormal.pl.ammo = 0;
  vanNormal.pl.sp = SP_NONE;
  vanNormal.pl.b = 0.2f;
  vanNormal.pl.invuln = 0.0f;
  Ent* van = vanNormal.spawn(E_VAN, vanNormal.pl.a + 5.0f, 0.2f);
  CHECK(van != nullptr);
  van->va = 3.5f;
  van->hp = 1;
  bool docked = false;
  for (int i = 0; i < 2000; ++i) {
    const InState botIn = vanNormal.computeAutoInput();
    vanNormal.stepInput(0.01f, botIn);
    if (vanNormal.pl.ammo == 6 && vanNormal.fuel > 60.0f) {
      docked = true;
      break;
    }
  }
  CHECK(docked);
  CHECK(vanNormal.fuel > 60.0f && vanNormal.pl.ammo == 6);

  // Confirm protected AUTO avoids unwanted vans/cars cleanly without slowing down to dock.
  RoadChaseGame autoSkipVan;
  autoSkipVan.reset(0, 0x1234567u);
  autoSkipVan.newGame(MODE_AUTO);
  autoSkipVan.spawnT = autoSkipVan.vanT = 999.0f;
  autoSkipVan.pl.b = 0.2f;
  if (Ent* v2 = autoSkipVan.spawn(E_VAN, autoSkipVan.pl.a + 5.0f, 0.2f)) {
    v2->va = 3.5f;
    v2->hp = 1;
  }
  const InState skipVanIn = autoSkipVan.computeAutoInput();
  CHECK(skipVanIn.sy > 0.0f || std::fabs(skipVanIn.sx) > 0.2f);

  // Confirm AUTO still avoids unwanted civilian cars ahead.
  RoadChaseGame avoidAuto;
  avoidAuto.reset(0, 0x1234567u);
  avoidAuto.newGame(MODE_AUTO);
  avoidAuto.spawnT = avoidAuto.vanT = 999.0f;
  avoidAuto.fuel = 95.0f;
  avoidAuto.pl.b = 0.2f;
  Ent* civ = avoidAuto.spawn(E_CIV, avoidAuto.pl.a + 2.5f, 0.2f);
  CHECK(civ != nullptr);
  civ->va = 3.5f;
  const InState avoidIn = avoidAuto.computeAutoInput();
  CHECK(avoidIn.sy < 0.0f || std::fabs(avoidIn.sx) > 0.25f);

  // 2. AUTO special spam: Rammer 3 units behind in same lane deploys 1 smoke cleanly without spamming
  //    adjacent ticks, preserves infinite charges (ammo >= 3), and can redeploy later after cooldown/cloud clear!
  RoadChaseGame spamAuto;
  spamAuto.reset(0, 0x1234567u);
  spamAuto.newGame(MODE_AUTO);
  spamAuto.spawnT = spamAuto.vanT = 999.0f;
  spamAuto.pl.b = 0.2f;
  CHECK(spamAuto.pl.sp == SP_SMOKE && spamAuto.pl.ammo == 3);
  Ent* ram = spamAuto.spawn(E_RAMMER, spamAuto.pl.a - 3.0f, 0.2f);
  CHECK(ram != nullptr);
  ram->va = spamAuto.pl.speed;
  for (int i = 0; i < 5; ++i) {
    spamAuto.stepInput(0.01f, InState{});
  }
  int smokeCountFirst = 0;
  for (const auto& e : spamAuto.ents) {
    if (e.t == E_SMOKE) ++smokeCountFirst;
  }
  CHECK(smokeCountFirst == 1 && spamAuto.pl.ammo == 3 && spamAuto.pl.specialCd > 0.5f);

  // After cooldown + previous cloud clear, AUTO can reuse gadget on a fresh threat.
  for (int i = 0; i < 360; ++i) {
    spamAuto.stepInput(0.01f, InState{});
  }
  CHECK(spamAuto.pl.specialCd == 0.0f);
  if (Ent* ram2 = spamAuto.spawn(E_RAMMER, spamAuto.pl.a - 2.6f, spamAuto.pl.b)) {
    ram2->va = spamAuto.pl.speed;
  }
  spamAuto.stepInput(0.01f, InState{});
  int smokeCountSecond = 0;
  for (const auto& e : spamAuto.ents) {
    if (e.t == E_SMOKE || e.t == E_OIL) ++smokeCountSecond;
  }
  CHECK(smokeCountSecond == 1 && spamAuto.pl.ammo == 3 && spamAuto.pl.specialCd > 0.5f);

  // 3. Long-running float precision: rebase extreme pl.a=2097152 and tGame=262144 cleanly.
  RoadChaseGame precA;
  precA.reset(0, 0x1234567u);
  precA.newGame(MODE_CREATIVE);
  precA.spawnT = precA.vanT = 999.0f;
  precA.pl.a = 2097152.0f;
  precA.camA = precA.pl.a + RoadChaseGame::kCamLeadA;
  precA.pl.speed = RoadChaseGame::kCruiseSpeed;  // 5.5 u/s
  Ent* rel = precA.spawn(E_CIV, precA.pl.a + 4.0f, 0.2f);
  CHECK(rel != nullptr);
  rel->va = RoadChaseGame::kCruiseSpeed;
  const uint32_t distBefore = precA.distanceMeters();
  const uint32_t scoreBefore = precA.score;
  for (int i = 0; i < 1000; ++i) {  // 10.0 s neutral
    precA.stepInput(0.01f, InState{});
  }
  const uint32_t distDelta = precA.distanceMeters() - distBefore;
  const uint32_t scoreDelta = precA.score - scoreBefore;
  CHECK(distDelta >= 265u && distDelta <= 285u);  // ~55 u * 5 m/u = 275 m (must NOT stall at 0!)
  CHECK(scoreDelta >= 540u && scoreDelta <= 560u);
  CHECK(precA.pl.a < 10000.0f);  // World coordinate was bounded/rebased cleanly!

  RoadChaseGame precT;
  precT.reset(0, 0x1234567u);
  precT.newGame(MODE_CREATIVE);
  precT.spawnT = precT.vanT = 999.0f;
  precT.tGame = 262144.0f;
  for (int i = 0; i < 1000; ++i) {  // 10.0 s
    precT.stepInput(0.01f, InState{});
  }
  CHECK(precT.tGame < 2000.0f);  // Bounded elapsed animation clock (must NOT freeze at 262144!)
  CHECK(precT.difficultyTier() == 6);

  if (g_failures == f0) std::puts("PASS review bug regressions (AUTO van dock, AUTO cooldown, float rebase)");
}

void testPauseAudioControlsAndSettingsPreservation() {
  const int f0 = g_failures;

  RoadChaseGame g;
  g.reset(0, 0x1234567u);
  CHECK(g.audio.volume == kAudioDefaultVolume && g.audio.volume == 2u);
  CHECK(!g.audio.muted && g.audio.musicEnabled && !g.audio.isEffectivelyMuted());

  g.newGame(MODE_CREATIVE);
  const StickSample neutralStick{true, false, false, false, 512, 512, 0, 0, 0.0f, 0.0f};

  // Press START to pause.
  PadEvents pStart{true};
  pStart.start = true;
  g.step(10, neutralStick, pStart);
  CHECK(g.state == ST_PAUSE);

  // Deadzone jitter in Pause must NOT adjust volume.
  StickSample slightUp{true, false, false, false, 512, 480, 0, 0, 0.0f, -0.05f};
  g.step(20, slightUp, {true});
  CHECK(g.audio.volume == 2u);

  // Advance idle close to 30s, then deflect stick UP -> steps volume +1 and resets idleSec!
  g.idleSec = 28.0f;
  StickSample volUp{true, false, false, false, 512, 950, 0, 0, 0.0f, -0.85f};
  g.step(30, volUp, {true});
  CHECK(g.audio.volume == 3u && g.idleSec == 0.0f);

  // Bounded repeat while held: 100 ms (<0.20 s) stays at 3, next 150 ms steps to 4.
  for (int t = 40; t <= 130; t += 10) g.step(uint32_t(t), volUp, {true});
  CHECK(g.audio.volume == 3u);
  for (int t = 140; t <= 260; t += 10) g.step(uint32_t(t), volUp, {true});
  CHECK(g.audio.volume == 4u);

  // Step to ceiling 10 cleanly without wrap or overshoot.
  for (int k = 0; k < 20; ++k) {
    g.step(uint32_t(270 + k * 210), neutralStick, {true});
    g.step(uint32_t(280 + k * 210), volUp, {true});
  }
  CHECK(g.audio.volume == 10u);

  // Step down via stick DOWN to 0 -> mutes cleanly, then B unmutes restoring lastNonZeroVolume (>=1)!
  uint32_t nowMs = 5000;
  StickSample volDn{true, false, false, false, 512, 50, 0, 0, 0.0f, 0.85f};
  for (int k = 0; k < 12; ++k) {
    nowMs += 10;
    g.step(nowMs, neutralStick, {true});
    nowMs += 10;
    g.step(nowMs, volDn, {true});
  }
  CHECK(g.audio.volume == 0u && g.audio.isEffectivelyMuted());

  PadEvents pB{true};
  pB.b = true;
  pB.downMask = (1u << kPinB);
  nowMs += 10;
  g.step(nowMs, neutralStick, pB);
  CHECK(!g.audio.isEffectivelyMuted() && g.audio.volume >= 1u && g.audio.volume <= 10u);
  const uint8_t restoredVol = g.audio.volume;

  // Toggle mute ON with B, verify Pause B does not leave held brake or mutate physics/ammo/fuel.
  nowMs += 10;
  g.step(nowMs, neutralStick, pB);
  CHECK(g.audio.muted && g.audio.isEffectivelyMuted() && g.audio.lastNonZeroVolume == restoredVol);

  // Toggle music OFF with X in Pause; verify gadget (smoke) was NOT deployed during Pause!
  const uint32_t entsBeforeX = g.audioEvents.writeSeq;
  PadEvents pX{true};
  pX.x = true;
  pX.downMask = (1u << kPinX);
  nowMs += 10;
  g.step(nowMs, neutralStick, pX);
  CHECK(!g.audio.musicEnabled);
  int pauseSmoke = 0;
  for (const auto& e : g.ents) {
    if (e.t == E_SMOKE) ++pauseSmoke;
  }
  CHECK(pauseSmoke == 0);
  (void)entsBeforeX;

  // Press A in Pause -> ignored cleanly (does not fire cannons or leave ST_PAUSE).
  PadEvents pA{true};
  pA.a = true;
  pA.downMask = (1u << kPinA);
  nowMs += 10;
  g.step(nowMs, neutralStick, pA);
  CHECK(g.state == ST_PAUSE);
  int pauseBullets = 0;
  for (const auto& e : g.ents) {
    if (e.t == E_BULLET) ++pauseBullets;
  }
  CHECK(pauseBullets == 0);

  // Unmute back with B & keep specific session settings: volume=6, muted=false, musicEnabled=false.
  g.audio.volume = 6;
  g.audio.lastNonZeroVolume = 6;
  g.audio.muted = false;

  // Physics invariance check: identical game with different audio settings yields identical stateDigest!
  RoadChaseGame ref, noisy;
  ref.reset(0, 0xABCDEF1u);
  noisy.reset(0, 0xABCDEF1u);
  noisy.audio.volume = 9;
  noisy.audio.muted = true;
  noisy.audio.musicEnabled = false;
  ref.newGame(MODE_NORMAL);
  noisy.newGame(MODE_NORMAL);
  for (int i = 1; i <= 300; ++i) {
    StickSample st{true, false, false, false, 350, 720, 0, 0, -0.35f, -0.50f};
    PadEvents pd{true};
    pd.a = (i % 9 == 1);
    pd.downMask = pd.a ? (1u << kPinA) : 0u;
    ref.step(uint32_t(i * 10), st, pd);
    noisy.step(uint32_t(i * 10), st, pd);
  }
  CHECK(ref.stateDigest() == noisy.stateDigest());

  // Session preservation across newGame(), MODE_AUTO idle/restart, and human takeover!
  g.newGame(MODE_AUTO);
  CHECK(g.audio.volume == 6 && !g.audio.muted && !g.audio.musicEnabled);
  nowMs += 10;
  PadEvents pTake{true};
  pTake.a = true;
  g.step(nowMs, neutralStick, pTake);
  CHECK(g.mode == MODE_CREATIVE && g.state == ST_PLAY);
  CHECK(g.audio.volume == 6 && !g.audio.muted && !g.audio.musicEnabled);

  // Controller reconnect with B/X held must latch until released (does NOT mute/toggle on reconnect).
  RoadChaseControllers ctrl;
  FakeI2cBus recBus;
  recBus.stickPresent = false;
  recBus.padPresent = true;
  recBus.padPressedMask = (1u << kPinB) | (1u << kPinX);  // Held at connect!
  StickSample sOut;
  PadEvents pOut;
  for (int t = 10; t <= 100; t += 10) {
    if (ctrl.poll(uint32_t(t), recBus, sOut, pOut)) {
      CHECK(!pOut.b && !pOut.x);
    }
  }

  // Pause overlay renders differently when volume / music changes.
  RoadChaseScheduler ps1, ps2;
  ps1.reset(0, 0x11u);
  ps1.game.state = ST_PAUSE;
  ps1.game.audio.volume = 2;
  ps1.game.audio.musicEnabled = true;
  ps2.reset(0, 0x11u);
  ps2.game.state = ST_PAUSE;
  ps2.game.audio.volume = 8;
  ps2.game.audio.musicEnabled = false;
  RoadChaseSnapshot sn1, sn2;
  ps1.takeSnapshot(20, sn1);
  ps2.takeSnapshot(20, sn2);
  DisplayFrame df1, df2;
  renderDisplayFrame(sn1, df1);
  renderDisplayFrame(sn2, df2);
  CHECK(df1.fnv1aHash() != df2.fnv1aHash());

  if (g_failures == f0) std::puts("PASS Pause volume/mute/music controls, deadzone/repeat, physics invariance & preservation");
}

void testAudioSynthBoundsMuteDeterminismAndWav() {
  const int f0 = g_failures;

  // 1. Ring overflow bounded safety: push 24 events into 16-slot ring.
  RoadChaseGame g;
  g.reset(0, 0x1234567u);
  for (int i = 0; i < 24; ++i) g.emitSfx(SFX_CANNON);
  uint32_t lastSeq = 0;
  AudioSyncSnapshot sync{};
  g.fillAudioSync(lastSeq, sync);
  CHECK(sync.newEventCount == kAudioRingCap);
  CHECK(lastSeq == g.audioEvents.writeSeq);

  // Subsequent sync with no new events returns 0.
  g.fillAudioSync(lastSeq, sync);
  CHECK(sync.newEventCount == 0u);

  // 2. Mute (muted=true or volume=0) outputs strict zeros after zero-start.
  RoadChaseSynth sMute;
  sMute.reset(0x5555u);
  AudioSyncSnapshot muteSync{};
  muteSync.settings.volume = 0;
  muteSync.settings.muted = true;
  muteSync.settings.musicEnabled = true;
  muteSync.musicShouldPlay = true;
  muteSync.engineShouldPlay = true;
  muteSync.engineSpeedNorm = 1.0f;
  int16_t pcm[kAudioBlockFrames * 2]{};
  for (int b = 0; b < 8; ++b) {
    sMute.renderBlock(muteSync, pcm, kAudioBlockFrames);
    for (int i = 0; i < kAudioBlockFrames * 2; ++i) {
      CHECK(pcm[i] == 0);
    }
  }

  // Mute transition mid-stream converges cleanly to exact zero within 2 blocks.
  RoadChaseSynth sFade;
  sFade.reset(0x5555u);
  AudioSyncSnapshot loudSync{};
  loudSync.settings.volume = 8;
  loudSync.settings.musicEnabled = true;
  loudSync.musicShouldPlay = true;
  sFade.triggerSfx(SFX_EXPLOSION);
  sFade.renderBlock(loudSync, pcm, kAudioBlockFrames);
  bool hadNonZero = false;
  for (int i = 0; i < kAudioBlockFrames * 2; ++i) {
    if (pcm[i] != 0) hadNonZero = true;
  }
  CHECK(hadNonZero);
  sFade.renderBlock(muteSync, pcm, kAudioBlockFrames);
  sFade.renderBlock(muteSync, pcm, kAudioBlockFrames);
  for (int i = 0; i < kAudioBlockFrames * 2; ++i) {
    CHECK(pcm[i] == 0);
  }

  // 3. Volume scaling monotonic & strict headroom (never saturates +-32767 even all voices max vol).
  auto peakForVol = [](uint8_t vol) {
    RoadChaseSynth s;
    s.reset(0x7777u);
    AudioSyncSnapshot syn{};
    syn.settings.volume = vol;
    syn.settings.muted = false;
    syn.settings.musicEnabled = true;
    syn.musicShouldPlay = true;
    syn.engineShouldPlay = true;
    syn.engineSpeedNorm = 1.0f;
    s.triggerSfx(SFX_EXPLOSION);
    s.triggerSfx(SFX_CANNON);
    s.triggerSfx(SFX_VAN_SUPPLY);
    s.triggerSfx(SFX_MISSILE);
    int16_t buf[kAudioBlockFrames * 2]{};
    int32_t maxAbs = 0;
    for (int b = 0; b < 12; ++b) {
      s.renderBlock(syn, buf, kAudioBlockFrames);
      for (int i = 0; i < kAudioBlockFrames * 2; ++i) {
        const int32_t a = std::abs(int32_t(buf[i]));
        if (a > maxAbs) maxAbs = a;
      }
    }
    return maxAbs;
  };
  const int32_t pk2 = peakForVol(2);
  const int32_t pk6 = peakForVol(6);
  const int32_t pk10 = peakForVol(10);
  CHECK(pk2 > 50 && pk2 < pk6 && pk6 < pk10 && pk10 <= 31500);

  // 4. Every SFX enum & background music produces nonzero audio cleanly.
  const SfxId allSfx[] = {
      SFX_CANNON, SFX_SMOKE, SFX_OIL, SFX_MISSILE, SFX_EXPLOSION,
      SFX_HIT, SFX_VAN_SUPPLY, SFX_SCENE_CHIME, SFX_UI_TICK, SFX_GAME_OVER,
  };
  for (SfxId id : allSfx) {
    RoadChaseSynth sv;
    sv.reset(0x3333u);
    AudioSyncSnapshot syn{};
    syn.settings.volume = 5;
    syn.settings.musicEnabled = false;
    sv.triggerSfx(id);
    int16_t buf[kAudioBlockFrames * 2]{};
    int32_t pk = 0;
    for (int b = 0; b < 16; ++b) {
      sv.renderBlock(syn, buf, kAudioBlockFrames);
      for (int i = 0; i < kAudioBlockFrames * 2; ++i) {
        const int32_t a = std::abs(int32_t(buf[i]));
        if (a > pk) pk = a;
      }
    }
    CHECK(pk > 20);
  }

  // 5. Determinism across two synth instances fed identical inputs.
  RoadChaseSynth d1, d2;
  d1.reset(0xCAFEBABEu);
  d2.reset(0xCAFEBABEu);
  int16_t b1[kAudioBlockFrames * 2]{};
  int16_t b2[kAudioBlockFrames * 2]{};
  for (int blk = 0; blk < 20; ++blk) {
    AudioSyncSnapshot syn{};
    syn.settings.volume = 4;
    syn.settings.musicEnabled = true;
    syn.musicShouldPlay = true;
    if (blk == 2 || blk == 9) {
      syn.newEventCount = 1;
      syn.newEvents[0] = uint8_t(SFX_VAN_SUPPLY);
    }
    d1.applySync(syn);
    d2.applySync(syn);
    d1.renderBlock(syn, b1, kAudioBlockFrames);
    d2.renderBlock(syn, b2, kAudioBlockFrames);
    CHECK(std::memcmp(b1, b2, sizeof(b1)) == 0);
  }

  // 6. Pause state stops music while keeping UI tick audibly renderable.
  g.reset(0, 0x1111u);
  CHECK(g.musicShouldPlayNow());
  g.newGame(MODE_CREATIVE);
  CHECK(g.musicShouldPlayNow());
  g.state = ST_PAUSE;
  CHECK(!g.musicShouldPlayNow());

  if (g_failures == f0) std::puts("PASS audio synth bounds, mute zeros, headroom, SFX/music nonzero & determinism");
}

void testAudioMixHeadroomAndWrapSafety() {
  const int f0 = g_failures;

  // Issue 1 (P2): 4 simultaneous SFX_EXPLOSION voices with warmed gain (music/engine off)
  // must scale linearly without internal clampf(sum, -1.1, 1.1) plateaus below output rail!
  RoadChaseSynth expMix;
  expMix.reset(0x4242u);
  AudioSyncSnapshot syn{};
  syn.settings.volume = 6;
  syn.settings.muted = false;
  syn.settings.musicEnabled = false;
  syn.musicShouldPlay = false;
  syn.engineShouldPlay = false;
  int16_t warm[kAudioBlockFrames * 2]{};
  for (int w = 0; w < 6; ++w) expMix.renderBlock(syn, warm, kAudioBlockFrames);
  for (int i = 0; i < 4; ++i) expMix.triggerSfx(SFX_EXPLOSION);

  int16_t pcm1[1000 * 2]{};
  for (int b = 0; b < 3; ++b) {
    expMix.renderBlock(syn, &pcm1[b * kAudioBlockFrames * 2], kAudioBlockFrames);
  }
  int plateauCount = 0;
  int16_t peakExp = 0;
  for (int i = 2; i < 3 * kAudioBlockFrames; ++i) {
    const int16_t s = pcm1[2 * i];
    const int16_t absS = (s < 0) ? int16_t(-s) : s;
    if (absS > peakExp) peakExp = absS;
    // Detect hard plateau runs (>=2 identical nonzero samples at >50% of peak or repeated rail).
    if (absS > 3000 && pcm1[2 * i] == pcm1[2 * (i - 1)] && pcm1[2 * i] == pcm1[2 * (i - 2)]) {
      ++plateauCount;
    }
  }
  CHECK(peakExp > 500 && plateauCount == 0);

  // Strict linear superposition of 4 deterministic tone voices (SFX_VAN_SUPPLY x4 vs 4x single).
  auto renderMulti = [](int count) {
    RoadChaseSynth s;
    s.reset(0x99u);
    AudioSyncSnapshot cfg{};
    cfg.settings.volume = 5;
    cfg.settings.musicEnabled = false;
    int16_t tmp[kAudioBlockFrames * 2]{};
    for (int w = 0; w < 8; ++w) s.renderBlock(cfg, tmp, kAudioBlockFrames);
    for (int k = 0; k < count; ++k) s.triggerSfx(SFX_VAN_SUPPLY);
    s.renderBlock(cfg, tmp, kAudioBlockFrames);
    return std::vector<int16_t>(tmp, tmp + kAudioBlockFrames * 2);
  };
  const std::vector<int16_t> oneV = renderMulti(1);
  const std::vector<int16_t> fourV = renderMulti(4);
  int maxLinErr = 0;
  for (size_t i = 0; i < oneV.size(); ++i) {
    const int err = std::abs(int(fourV[i]) - 4 * int(oneV[i]));
    if (err > maxLinErr) maxLinErr = err;
  }
  CHECK(maxLinErr <= 8);  // 4-voice sum matches 4x single-voice within fixed-point rounding!

  // Issue 4 (P3): UINT32_MAX rollover-safe fillAudioSync & monotonic writeSeq across newGame().
  RoadChaseGame wg;
  wg.reset(0, 0x1234u);
  wg.audioEvents.writeSeq = 0xFFFFFFFEu;
  uint32_t cursor = 0xFFFFFFFEu;
  wg.emitSfx(SFX_CANNON);     // seq = 0xFFFFFFFF
  AudioSyncSnapshot wSync{};
  wg.fillAudioSync(cursor, wSync);
  CHECK(wSync.newEventCount == 1u && wSync.newEvents[0] == uint8_t(SFX_CANNON));
  CHECK(cursor == 0xFFFFFFFFu);

  wg.emitSfx(SFX_EXPLOSION);  // seq = 0x00000000 (exact wrap to 0!)
  wg.emitSfx(SFX_SMOKE);      // seq = 0x00000001
  wg.fillAudioSync(cursor, wSync);
  CHECK(wSync.newEventCount == 2u);
  CHECK(wSync.newEvents[0] == uint8_t(SFX_EXPLOSION));
  CHECK(wSync.newEvents[1] == uint8_t(SFX_SMOKE));
  CHECK(cursor == 0x00000001u);

  // Exact no-op repeat with cursor == writeSeq.
  wg.fillAudioSync(cursor, wSync);
  CHECK(wSync.newEventCount == 0u);

  // Burst overrun (>16 events) spanning UINT32_MAX delivers newest kAudioRingCap events in FIFO order.
  wg.audioEvents.clear();
  wg.audioEvents.writeSeq = 0xFFFFFFF0u;
  cursor = 0xFFFFFFF0u;
  for (int i = 0; i < 24; ++i) {
    wg.emitSfx((i == 23) ? SFX_VAN_SUPPLY : SFX_CANNON);
  }
  wg.fillAudioSync(cursor, wSync);
  CHECK(wSync.newEventCount == kAudioRingCap);
  CHECK(wSync.newEvents[kAudioRingCap - 1] == uint8_t(SFX_VAN_SUPPLY));
  CHECK(cursor == wg.audioEvents.writeSeq);

  // Verify newGame() never resets writeSeq back to 0 (prevents sequence rollback).
  const uint32_t seqBeforeNewGame = wg.audioEvents.writeSeq;
  wg.newGame(MODE_AUTO);
  wg.newGame(MODE_CREATIVE);
  CHECK(wg.audioEvents.writeSeq >= seqBeforeNewGame);

  if (g_failures == f0) std::puts("PASS audio linear mix headroom & UINT32_MAX wrap-safe event ring");
}

struct FakeAudioPort final : public AudioHardwarePort {
  bool allowI2sStart = true;
  bool allowDacInit = true;
  int failDacAttempts = 0;
  uint8_t mockFailReg = 0x16;
  uint16_t mockDacFails = 1;
  int failWriteAfterCalls = -1;
  int forceShortBytes = -1;
  bool currentPa = false;
  bool i2sRunning = false;
  int stopI2sCalls = 0;
  int paEnableTransitions = 0;
  uint32_t totalDelayMs = 0;
  uint32_t mockUs = 1000;
  std::vector<bool> paHistory;
  std::vector<int16_t> firstTwoBlocksPcm;

  bool startI2s() override {
    if (!allowI2sStart) return false;
    i2sRunning = true;
    return true;
  }
  void stopI2s() override {
    ++stopI2sCalls;
    i2sRunning = false;
  }
  bool initSpeakerDac(I2cBus&) override {
    if (failDacAttempts > 0) {
      --failDacAttempts;
      return false;
    }
    return allowDacInit;
  }
  uint16_t lastDacRegFails() const override { return mockDacFails; }
  uint8_t lastDacFailReg() const override { return mockFailReg; }
  void setPaEnabled(bool on) override {
    if (on && !currentPa) ++paEnableTransitions;
    currentPa = on;
    paHistory.push_back(on);
  }
  size_t writeStereoBytes(const uint8_t* data, size_t lenBytes) override {
    mockUs += 16000;
    if (firstTwoBlocksPcm.size() < size_t(kAudioBlockFrames * 4)) {
      const auto* s = reinterpret_cast<const int16_t*>(data);
      firstTwoBlocksPcm.insert(firstTwoBlocksPcm.end(), s, s + lenBytes / sizeof(int16_t));
    }
    if (failWriteAfterCalls == 0) {
      return (forceShortBytes >= 0) ? size_t(forceShortBytes) : 0u;
    }
    if (failWriteAfterCalls > 0) --failWriteAfterCalls;
    return lenBytes;
  }
  void delayMs(uint32_t ms) override {
    totalDelayMs += ms;
    mockUs += ms * 1000u;
  }
  uint32_t nowUs() override { return mockUs; }
};

void testAudioDriverStartupAndFaultPolicy() {
  const int f0 = g_failures;

  FakeI2cBus i2c;
  // 1. I2S failure keeps PA LOW & cleans up quietly.
  {
    FakeAudioPort hw;
    hw.allowI2sStart = false;
    AudioSessionManager mgr;
    AudioStats st{};
    CHECK(!mgr.initAndPrime(i2c, hw, st));
    CHECK(!hw.currentPa && hw.paEnableTransitions == 0 && hw.stopI2sCalls >= 1);
    CHECK(!st.ready && !st.paEnabled);
    CHECK(st.initStage == AUDIO_STAGE_I2S_BEGIN && st.firstFailStage == AUDIO_STAGE_I2S_BEGIN);
  }

  // 2. DAC init failure stops I2S & keeps PA LOW + preserves failing register.
  {
    FakeAudioPort hw;
    hw.allowDacInit = false;
    hw.mockFailReg = 0x1b;
    hw.mockDacFails = 2;
    AudioSessionManager mgr;
    AudioStats st{};
    CHECK(!mgr.initAndPrime(i2c, hw, st));
    CHECK(!hw.currentPa && hw.paEnableTransitions == 0 && !hw.i2sRunning && hw.stopI2sCalls >= 1);
    CHECK(!st.ready && !st.paEnabled);
    CHECK(st.initStage == AUDIO_STAGE_DAC_I2C && st.firstFailStage == AUDIO_STAGE_DAC_I2C);
    CHECK(st.failReg == 0x1b && st.firstFailReg == 0x1b && st.dacRegFails == 2u);
  }

  // 2b. Bounded retry (<=3 attempts) recovers on attempt 2 WITHOUT hiding attempt 1 failure!
  {
    FakeAudioPort hw;
    hw.failDacAttempts = 1;
    hw.mockFailReg = 0x0b;
    AudioSessionManager mgr;
    AudioStats st{};
    CHECK(mgr.initAndPrimeWithRetry(i2c, hw, st, 3, 20u));
    CHECK(!hw.currentPa && st.initialized);
    CHECK(st.initStage == AUDIO_STAGE_OK && st.firstFailStage == AUDIO_STAGE_DAC_I2C);
    CHECK(st.firstFailReg == 0x0b && st.initAttempts == 2u && st.dacRegFails >= 1u);
    CHECK(hw.totalDelayMs == 20u);
    // Persistent failure caps strictly at 3 attempts & keeps PA OFF.
    hw.failDacAttempts = 10;
    CHECK(!mgr.initAndPrimeWithRetry(i2c, hw, st, 5, 10u));
    CHECK(st.initAttempts == 3u && !hw.currentPa && st.initStage == AUDIO_STAGE_DAC_I2C);
  }

  // 3. Initial silence short write prevents PA enable & shuts down cleanly.
  {
    FakeAudioPort hw;
    hw.failWriteAfterCalls = 0;  // Fail very first initial silence block!
    AudioSessionManager mgr;
    AudioStats st{};
    CHECK(!mgr.initAndPrime(i2c, hw, st));
    CHECK(!hw.currentPa && hw.paEnableTransitions == 0 && !hw.i2sRunning);
    CHECK(st.shortWrites == 1u && !st.ready && !st.paEnabled);
  }

  // 4. Task-create failure gate: primed silence succeeds, PA is STILL LOW until activateOutput(),
  //    and shutdownOutput() guarantees PA LOW + I2S stopped on task failure.
  {
    FakeAudioPort hw;
    AudioSessionManager mgr;
    AudioStats st{};
    CHECK(mgr.initAndPrime(i2c, hw, st));
    CHECK(!hw.currentPa && !st.paEnabled && !st.ready);
    CHECK(hw.firstTwoBlocksPcm.size() == size_t(AudioSessionManager::kInitSilenceBlocks * kAudioBlockFrames * 2));
    for (int16_t s : hw.firstTwoBlocksPcm) CHECK(s == 0);
    mgr.shutdownOutput(hw, st);
    CHECK(!hw.currentPa && hw.paEnableTransitions == 0 && !hw.i2sRunning && !st.ready && !st.paEnabled);
  }

  // 5. Transient short writes (<=3) trigger backoff delay & recover without shutdown;
  //    persistent short writes (4 consecutive) backoff 3x then disable PA + stopI2S + sleep/exit!
  {
    FakeAudioPort hw;
    AudioSessionManager mgr;
    AudioStats st{};
    RoadChaseSynth synth;
    synth.reset(0x777u);
    CHECK(mgr.initAndPrime(i2c, hw, st));
    mgr.activateOutput(hw, st);
    CHECK(hw.currentPa && hw.paEnableTransitions == 1 && st.ready && st.paEnabled);

    AudioSyncSnapshot syn{};
    syn.settings.volume = 4;
    syn.musicShouldPlay = true;
    int16_t pcm[kAudioBlockFrames * 2]{};

    // 2 transient short writes followed by recovery:
    hw.failWriteAfterCalls = 0;
    hw.forceShortBytes = 64;
    CHECK(mgr.runOneBlock(hw, synth, syn, pcm, kAudioBlockFrames, st));
    CHECK(mgr.runOneBlock(hw, synth, syn, pcm, kAudioBlockFrames, st));
    CHECK(mgr.consecutiveShortWrites() == 2u);
    CHECK(hw.totalDelayMs == 2u * AudioSessionManager::kShortWriteBackoffMs);
    CHECK(hw.currentPa && st.ready);

    // Full write resets streak back to 0:
    hw.failWriteAfterCalls = -1;
    CHECK(mgr.runOneBlock(hw, synth, syn, pcm, kAudioBlockFrames, st));
    CHECK(mgr.consecutiveShortWrites() == 0u);
    CHECK(hw.currentPa && st.ready);

    // 4 consecutive short writes shuts down cleanly:
    hw.failWriteAfterCalls = 0;
    hw.forceShortBytes = 0;
    const uint32_t delayBefore = hw.totalDelayMs;
    CHECK(mgr.runOneBlock(hw, synth, syn, pcm, kAudioBlockFrames, st));
    CHECK(mgr.runOneBlock(hw, synth, syn, pcm, kAudioBlockFrames, st));
    CHECK(mgr.runOneBlock(hw, synth, syn, pcm, kAudioBlockFrames, st));
    CHECK(!mgr.runOneBlock(hw, synth, syn, pcm, kAudioBlockFrames, st));  // 4th -> fault shutdown!
    CHECK(hw.totalDelayMs == delayBefore + 3u * AudioSessionManager::kShortWriteBackoffMs);
    CHECK(!hw.currentPa && !hw.i2sRunning && !st.ready && !st.paEnabled);
    CHECK(st.shortWrites == 6u);
  }

  if (g_failures == f0) std::puts("PASS ES8311 startup silence gate, task-fail cleanup & short-write backoff/shutdown");
}

void testAutoTourAllTerrainsRouteLapsAndVisuals() {
  const int f0 = g_failures;

  // 1. Metadata version & SCENE_LEN=120 / route definitions.
  CHECK(std::strcmp(version, "0.2.1") == 0);
  CHECK(std::strcmp(created, "2026-12-03") == 0);
  CHECK(RoadChaseGame::SCENE_LEN == 120.0f);
  CHECK(std::strcmp(RoadChaseGame::sceneName(0), "HIGHWAY") == 0);
  CHECK(std::strcmp(RoadChaseGame::sceneName(1), "LAKESIDE") == 0);
  CHECK(std::strcmp(RoadChaseGame::sceneName(2), "RIVER BRIDGE") == 0);
  CHECK(std::strcmp(RoadChaseGame::sceneName(3), "CANYON PASS") == 0);
  CHECK(std::strcmp(RoadChaseGame::sceneName(4), "SNOW PASS") == 0);
  CHECK(std::strcmp(RoadChaseGame::sceneName(5), "DOWNTOWN") == 0);
  CHECK(RoadChaseGame::sceneDeco(1) == D_LAKE);

  // 2. 8+ fixed seeds real unprotected-spawning AUTO runs: every seed visits all 6 areas and
  //    completes a full lap within <=180 s with zero ST_OVER, zero score reset, and monotonic distance.
  static constexpr uint32_t kSeeds[8] = {
      0x1u, 0x1234567u, 0xCAFE2026u, 0x9E3779B9u,
      0x20261203u, 0x778899AAu, 0xDEADBEEFu, 0x31415926u,
  };
  for (uint32_t seed : kSeeds) {
    RoadChaseGame g;
    g.reset(0, seed);
    g.creativeBestScore = 7777u;
    g.creativeBestDistM = 888u;
    g.audio.volume = 6;
    g.audio.musicEnabled = false;
    g.newGame(MODE_AUTO);
    uint32_t seenMask = 0;
    uint32_t prevDist = 0;
    uint32_t prevScore = 0;
    int lapStep = -1;
    for (int step = 1; step <= 18000; ++step) {
      g.stepInput(0.01f, InState{});
      CHECK(g.state == ST_PLAY && g.mode == MODE_AUTO);
      CHECK(g.lives == 3 && g.pl.hull == RoadChaseGame::kMaxHull);
      CHECK(g.fuel >= 99.9f && g.pl.ammo >= 3);
      CHECK(g.distanceMeters() >= prevDist);
      CHECK(g.score >= prevScore);
      prevDist = g.distanceMeters();
      prevScore = g.score;
      seenMask |= (1u << uint32_t(g.sceneIdx));
      if (g.routeLaps >= 1u && lapStep < 0) {
        lapStep = step;
        CHECK(std::strcmp(g.bannerText, "ROUTE COMPLETE!") == 0);
      }
      CHECK(g.creativeBestScore == 7777u && g.creativeBestDistM == 888u);
      CHECK(g.audio.volume == 6u && !g.audio.musicEnabled);
    }
    CHECK(seenMask == 0x3Fu);
    CHECK(lapStep > 0 && lapStep <= 18000);
    CHECK(g.routeLaps >= 1u);
    CHECK(g.autoBestScore >= g.score && g.score > 1500u);
    std::printf("  seed=0x%08x routeLap1=%.2fs laps180s=%lu dist=%lum score=%lu\n",
                unsigned(seed), double(lapStep) * 0.01,
                static_cast<unsigned long>(g.routeLaps),
                static_cast<unsigned long>(g.distanceMeters()),
                static_cast<unsigned long>(g.score));
  }

  // 3. Renderer visual distinction across all 6 areas + Lakeside vs River Bridge asymmetry & wave motion.
  uint32_t hashes[6]{};
  DisplayFrame frames[6];
  for (int sc = 0; sc < 6; ++sc) {
    RoadChaseScheduler rs;
    rs.reset(0, 0x1234567u);
    rs.game.newGame(MODE_AUTO);
    rs.game.spawnT = rs.game.vanT = 999.0f;
    rs.game.pl.a = float(sc) * RoadChaseGame::SCENE_LEN + 25.0f;
    rs.game.camA = rs.game.pl.a + RoadChaseGame::kCamLeadA;
    rs.game.sceneIdx = sc;
    RoadChaseSnapshot snap;
    rs.takeSnapshot(100, snap);
    renderDisplayFrame(snap, frames[sc]);
    hashes[sc] = frames[sc].fnv1aHash();
    for (int prev = 0; prev < sc; ++prev) {
      CHECK(hashes[sc] != hashes[prev]);  // Every terrain renders distinctly!
    }
  }

  // Verify LAKESIDE (right-side open water/shore) differs strongly from RIVER BRIDGE (left+right river+piers)
  // in off-road verges (left column x=0..65 vs right column x=335..399), keeping center road white/clear.
  auto darkCountRect = [](const DisplayFrame& df, int x0, int x1, int y0, int y1) {
    int n = 0;
    for (int y = y0; y < y1; ++y) {
      for (int x = x0; x < x1; ++x) {
        if (!df.isWhite(x, y)) ++n;
      }
    }
    return n;
  };
  const int lakeRightDark = darkCountRect(frames[1], 320, 395, 55, 275);
  const int lakeLeftDark = darkCountRect(frames[1], 5, 80, 55, 275);
  const int riverLeftDark = darkCountRect(frames[2], 5, 80, 55, 275);
  const int riverRightDark = darkCountRect(frames[2], 320, 395, 55, 275);
  CHECK(lakeRightDark > 50);
  CHECK(riverLeftDark > 50 && riverRightDark > 50);
  CHECK(riverLeftDark > lakeLeftDark || std::abs(riverLeftDark - lakeLeftDark) > 20);

  // Water animation advances cleanly across time even in LAKESIDE.
  RoadChaseScheduler wSched;
  wSched.reset(0, 0x1234567u);
  wSched.game.newGame(MODE_AUTO);
  wSched.game.sceneIdx = 1;
  wSched.game.pl.a = RoadChaseGame::SCENE_LEN + 30.0f;
  wSched.game.camA = wSched.game.pl.a + RoadChaseGame::kCamLeadA;
  wSched.game.tGame = 1.0f;
  RoadChaseSnapshot ws1, ws2;
  wSched.takeSnapshot(100, ws1);
  wSched.game.tGame = 1.6f;
  wSched.game.pl.a += 3.0f;
  wSched.game.camA = wSched.game.pl.a + RoadChaseGame::kCamLeadA;
  wSched.takeSnapshot(200, ws2);
  DisplayFrame wf1, wf2;
  renderDisplayFrame(ws1, wf1);
  renderDisplayFrame(ws2, wf2);
  CHECK(wf1.fnv1aHash() != wf2.fnv1aHash());

  // Check HUD hides fake finite HP/LV/fuel in protected AUTO while showing AUTO/TOUR/INF even when metadata hidden!
  RoadChaseScheduler ah;
  ah.reset(0, 0x1234567u);
  ah.game.newGame(MODE_AUTO);
  ah.game.setOverlayVisible(false);
  RoadChaseSnapshot as;
  ah.takeSnapshot(50, as);
  DisplayFrame af;
  renderDisplayFrame(as, af);
  const char* tourTag = "TOUR";
  int tx = kWidth - 8 - opentoy_tiny_ui::textWidth3x5("TOUR 1/6 FUEL:INF", 2);
  for (size_t i = 0; tourTag[i] != '\0'; ++i) {
    const uint8_t* gl = opentoy_tiny_ui::glyph3x5(tourTag[i]);
    for (int r = 0; r < 5; ++r) {
      for (int c = 0; c < 3; ++c) {
        if ((gl[r] & (4u >> c)) != 0) CHECK(!af.isWhite(tx + c * 2, 20 + r * 2));
      }
    }
    tx += 8;
  }

  if (g_failures == f0) std::puts("PASS protected AUTO tour, 8 seeds <=180s all 6 areas/ROUTE COMPLETE & terrain visuals");
}


void testRouteCompletionBannerPriority() {
  const int f0 = g_failures;
  RoadChaseGame g;
  g.reset(); g.newGame(MODE_AUTO);
  g.pl.a = RoadChaseGame::SCENE_LEN * RoadChaseGame::kSceneCount - 0.01f;
  g.pl.b = 0.2f; g.pl.speed = 6.9f;
  g.camA = g.pl.a + RoadChaseGame::kCamLeadA;
  g.sceneIdx = 5; g.spawnT = 999.0f; g.vanT = 999.0f;
  Ent* van = g.spawn(E_VAN, g.pl.a + 1.0f, g.pl.b);
  CHECK(van != nullptr); van->va = 3.5f;
  g.stepInput(0.01f, InState{});
  CHECK(g.routeLaps == 1u);
  CHECK(g.score >= 300u);  // Supply reward still applies at the finish.
  CHECK(std::strcmp(g.bannerText, "ROUTE COMPLETE!") == 0);
  CHECK(g.banner > 2.4f);
  RoadChaseGame takeover = g;
  takeover.newGame(MODE_CREATIVE);
  CHECK(std::strcmp(takeover.bannerText, "CREATIVE PLAY") == 0);
  CHECK(takeover.routeLaps == 0u);
  g.nextLife = g.score + 1u;
  g.stepInput(0.02f, InState{});
  CHECK(std::strcmp(g.bannerText, "ROUTE COMPLETE!") == 0);
  CHECK(g.banner > 2.4f);  // Extra-life announcement must not hide the finish.
  for (int i = 0; i < 26; ++i) g.stepInput(0.1f, InState{});
  CHECK(g.banner <= 0.0f);
  std::memset(g.ents, 0, sizeof(g.ents));
  van = g.spawn(E_VAN, g.pl.a + 1.0f, g.pl.b);
  CHECK(van != nullptr); van->va = 3.5f;
  const uint32_t before = g.score;
  g.stepInput(0.01f, InState{});
  CHECK(g.score >= before + 300u);
  CHECK(std::strcmp(g.bannerText, "SUPPLY +300!") == 0);
  if (g_failures == f0) std::puts("PASS route completion priority, pickup rewards, expiry and fresh takeover");
}

}  // namespace

int main() {
  testControllersDisconnectNoiseLatchAndEdges();
  testSteeringSpeedBoundsAndDualStickMapping();
  testDeterminismDifficultyAndStateTransitions();
  testCombatCollisionsSmokeAndWeaponVan();
  testRolloverStallsSchedulerAndOverlayInvariance();
  testRendererPolarityStatusOverlayAndU8g2Packing();
  testFractionalTravelScoreAndFuelHudRegressions();
  testCreativeModeInvincibleWeaponsAndProgress();
  testIdleAutoplayTakeoverAndSeparateBests();
  testLongSessionsCreativeAndAutoBoundedAndSmooth();
  testReviewBugRegressions();
  testPauseAudioControlsAndSettingsPreservation();
  testAudioSynthBoundsMuteDeterminismAndWav();
  testAudioMixHeadroomAndWrapSafety();
  testAudioDriverStartupAndFaultPolicy();
  testAutoTourAllTerrainsRouteLapsAndVisuals();
  testRouteCompletionBannerPriority();
  if (g_failures > 0) {
    std::printf("RED/FAIL: %d/%d checks failed\n", g_failures, g_checks);
    return 1;
  }
  std::printf("PASS all %d RoadChase host checks\n", g_checks);
  return 0;
}
