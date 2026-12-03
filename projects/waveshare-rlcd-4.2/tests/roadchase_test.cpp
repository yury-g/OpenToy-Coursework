// SPDX-License-Identifier: MIT
#include "../firmware/RoadChase/Metadata.h"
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

  // Verify speed bounds (accelerate, cruise, brake) and off-road boundary crash.
  RoadChaseGame g;
  g.reset(0, 0x1234567u);
  g.newGame();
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

  // Steer right then steer far left past ROAD_L - 0.7f -> loses 1 life ("OFF ROAD!") & stays bounded.
  RoadChaseGame steerGame;
  steerGame.reset(0, 0x1234567u);
  steerGame.newGame();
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

  // 1. Forward fire destroys Enemy Gunner (+1000) & Rammer (+750), while shooting Civilian penalizes (-500 + noScoreT).
  RoadChaseGame g;
  g.reset(0, 0x1234567u);
  g.newGame();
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

  // 2. Smoke Screen (SP_SMOKE) consumes limited ammo, spins pursuing enemy (+100), and blocks E_EBULLET!
  RoadChaseGame sg;
  sg.reset(0, 0x1234567u);
  sg.newGame();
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

  // 4. Progressive hull damage -> life loss -> GameOver (held fire does NOT skip ST_OVER!).
  RoadChaseGame dg;
  dg.reset(0, 0x1234567u);
  dg.newGame();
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
  CHECK(sched.game.pl.ammo == 2);  // Smoke edge was NOT dropped during 100 ms stall!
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

  // Verify exact "ROADCHASE V0.1.0 2026-12-02" at (8, 6) scale=2 and right-aligned "BAT --".
  char expectedLeft[48];
  std::snprintf(expectedLeft, sizeof(expectedLeft), "%s V%s %s", appName, version, created);
  CHECK(std::strcmp(expectedLeft, "ROADCHASE V0.1.0 2026-12-02") == 0);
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

  // Defect 1c: During noScoreT civilian-hit penalty, travel score is discarded (not paid out later),
  // and newGame() resets any fractional carry (digest includes carry).
  RoadChaseGame pen;
  pen.reset(0, 0x1234567u);
  pen.newGame();
  pen.spawnT = pen.vanT = 999.0f;
  pen.pl.speed = RoadChaseGame::kMinSpeed;  // 0.2 pts per 10ms -> builds 0.8 fractional carry in 4 steps
  for (int i = 0; i < 4; ++i) pen.stepInput(0.01f, fullBrake);
  CHECK(pen.score == 0u);

  RoadChaseGame freshCompare;
  freshCompare.reset(0, 0x1234567u);
  freshCompare.newGame();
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
  pen.newGame();
  pen.spawnT = pen.vanT = 999.0f;
  pen.pl.speed = RoadChaseGame::kMinSpeed;
  for (int i = 0; i < 4; ++i) pen.stepInput(0.01f, fullBrake);
  CHECK(pen.score == 0u);

  // Defect 2: Fuel readout AND non-color low-fuel warning must alter rendered pixels even when
  // gadget ammo (default SMOKE:3) is active, in both normal and Performance (overlayVisible=false) modes!
  RoadChaseScheduler sched;
  sched.reset(0, 0x1234567u);
  sched.game.newGame();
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

}  // namespace

int main() {
  testControllersDisconnectNoiseLatchAndEdges();
  testSteeringSpeedBoundsAndDualStickMapping();
  testDeterminismDifficultyAndStateTransitions();
  testCombatCollisionsSmokeAndWeaponVan();
  testRolloverStallsSchedulerAndOverlayInvariance();
  testRendererPolarityStatusOverlayAndU8g2Packing();
  testFractionalTravelScoreAndFuelHudRegressions();
  if (g_failures > 0) {
    std::printf("RED/FAIL: %d/%d checks failed\n", g_failures, g_checks);
    return 1;
  }
  std::printf("PASS all %d RoadChase host checks\n", g_checks);
  return 0;
}
