// SPDX-License-Identifier: MIT
#pragma once

#include "Ws7GrandTourTypes.h"
#include "Ws7SuiteMetadata.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace ws7_suite {

// 256-entry integer sine LUT in Q12 [-4096 .. +4096] (zero libm in render/geometry hot loops).
inline constexpr int16_t kTourSin256Q12[256] = {
       0,   101,   201,   301,   401,   501,   601,   700,   799,   897,   995,  1092,  1189,  1285,  1380,  1474,
    1567,  1660,  1751,  1842,  1931,  2019,  2106,  2191,  2276,  2359,  2440,  2520,  2598,  2675,  2751,  2824,
    2896,  2967,  3035,  3102,  3166,  3229,  3290,  3349,  3406,  3461,  3513,  3564,  3612,  3659,  3703,  3745,
    3784,  3822,  3857,  3889,  3920,  3948,  3973,  3996,  4017,  4036,  4052,  4065,  4076,  4085,  4091,  4095,
    4096,  4095,  4091,  4085,  4076,  4065,  4052,  4036,  4017,  3996,  3973,  3948,  3920,  3889,  3857,  3822,
    3784,  3745,  3703,  3659,  3612,  3564,  3513,  3461,  3406,  3349,  3290,  3229,  3166,  3102,  3035,  2967,
    2896,  2824,  2751,  2675,  2598,  2520,  2440,  2359,  2276,  2191,  2106,  2019,  1931,  1842,  1751,  1660,
    1567,  1474,  1380,  1285,  1189,  1092,   995,   897,   799,   700,   601,   501,   401,   301,   201,   101,
       0,  -101,  -201,  -301,  -401,  -501,  -601,  -700,  -799,  -897,  -995, -1092, -1189, -1285, -1380, -1474,
   -1567, -1660, -1751, -1842, -1931, -2019, -2106, -2191, -2276, -2359, -2440, -2520, -2598, -2675, -2751, -2824,
   -2896, -2967, -3035, -3102, -3166, -3229, -3290, -3349, -3406, -3461, -3513, -3564, -3612, -3659, -3703, -3745,
   -3784, -3822, -3857, -3889, -3920, -3948, -3973, -3996, -4017, -4036, -4052, -4065, -4076, -4085, -4091, -4095,
   -4096, -4095, -4091, -4085, -4076, -4065, -4052, -4036, -4017, -3996, -3973, -3948, -3920, -3889, -3857, -3822,
   -3784, -3745, -3703, -3659, -3612, -3564, -3513, -3461, -3406, -3349, -3290, -3229, -3166, -3102, -3035, -2967,
   -2896, -2824, -2751, -2675, -2598, -2520, -2440, -2359, -2276, -2191, -2106, -2019, -1931, -1842, -1751, -1660,
   -1567, -1474, -1380, -1285, -1189, -1092,  -995,  -897,  -799,  -700,  -601,  -501,  -401,  -301,  -201,  -101,
};

inline int32_t tourSinQ12(int32_t phase256) {
  return kTourSin256Q12[static_cast<uint32_t>(phase256) & 255U];
}

inline int32_t tourCosQ12(int32_t phase256) {
  return kTourSin256Q12[static_cast<uint32_t>(phase256 + 64) & 255U];
}

struct GrandTourManualInput {
  bool manualSteerActive = false;
  float manualSteerCmd = 0.0f;  // [-1 .. +1]
  bool playfieldSteerActive = false;
  int playfieldTouchX = SCREEN_W / 2;
  bool speedUpHeld = false;
  bool speedDownHeld = false;
  float syntheticSpeedCmd = 0.0f;  // [-1 .. +1]
};

class GrandTourEngine {
 public:
  static constexpr int kPlayerScreenY = 348;
  static constexpr int kMaxEntities = 14;
  static constexpr int kMaxHazards = 18;
  static constexpr int kMaxParticles = 44;
  static constexpr uint32_t kFixedStepMs = 20U;      // 50 Hz rate-independent fixed timestep
  static constexpr uint32_t kMaxWallStepMs = 250U;   // Cap per-call wall jump
  static constexpr float kPxPerMeter = 6.0f;         // 80 m vertical sightline on 480 px
  static constexpr float kPlayerCarHalfW = 16.0f;
  static constexpr float kPlayerCarHalfH = 27.0f;
  static constexpr float kPlayerBoatHalfW = 15.0f;
  static constexpr float kPlayerBoatHalfH = 29.0f;

  void reset(uint32_t nowMs, uint32_t seed = 0x70570101u) {
    rng_ = (seed != 0U) ? seed : 0x70570101u;
    state_ = TOUR_STATE_PLAY;
    suspended_ = false;
    autoPilot_ = true;
    autoSpeed_ = true;

    lastWallMs_ = nowMs;
    simAccumMs_ = 0U;
    activeTimeMs_ = 0U;
    chapterIndex_ = 0U;
    prevChapterIndex_ = 0U;
    chapterElapsedMs_ = 0U;
    simTicks_ = 0U;

    worldDistMeters_ = 0.0f;
    worldDistPx_ = 0;
    nextSpawnDistM_ = 28.0f;
    nextHazardDistM_ = 46.0f;

    playerLaneNorm_ = 0.0f;
    playerLatVel_ = 0.0f;
    playerBank_ = 0.0f;
    playerSpeedKmh_ = 122.0f;
    targetSpeedKmh_ = float(kGrandTourChapters[0].baseCruiseKmh);
    manualTargetKmh_ = float(kGrandTourChapters[0].baseCruiseKmh);
    bumpCooldownMs_ = 0U;
    wobbleTimerMs_ = 0U;
    rampTransitionMs_ = 0U;

    shots_ = hits_ = hitMask_ = 0;
    era_ = camera_ = 0;
    sideHits_ = 0;
    shotMs_ = overrideMs_ = flashMs_ = 0;
    kit_ = fired_ = Kit::Burst;
    projectile_ = centered_ = false;
    rearHits_ = shoves_ = neutralClears_ = toolsUsed_ = transfers_ = bullseyes_ = 0;
    wheel_ = false;
    aimX_ = -1;
    lastTouchX_ = -1;
    score_ = 0U;
    bumps_ = 0U;
    overtakes_ = 0U;
    cleanMask_ = 0U;
    autoSteerAdjusts_ = 0U;
    autoSpeedAdjusts_ = 0U;
    terrainsVisitedMask_ = 0U;
    encountersSeenMask_ = 0U;
    boatChaptersVisited_ = 0U;
    boatChaptersCompleted_ = 0U;
    chapterRivalSpawnCount_ = 0U;
    lastAutoTargetLane_ = 0.0f;
    lastAutoTargetSpeed_ = targetSpeedKmh_;

    for (auto& e : entities_) e = TourEntity{};
    for (auto& h : hazards_) h = TourHazard{};
    for (auto& p : particles_) p = TourParticle{};

    markChapterEntered(0U);
    seedOpeningTraffic();
    revision_ = 1U;
    refreshTelemetry();
  }

  void suspend(uint32_t nowMs) {
    lastWallMs_ = nowMs;
    suspended_ = true;
  }

  void resume(uint32_t nowMs) {
    lastWallMs_ = nowMs;
    suspended_ = false;
    revision_++;
  }

  void togglePause(uint32_t nowMs) {
    if (state_ == TOUR_STATE_VICTORY) return;
    lastWallMs_ = nowMs;
    state_ = (state_ == TOUR_STATE_PAUSED) ? TOUR_STATE_PLAY : TOUR_STATE_PAUSED;
    revision_++;
    refreshTelemetry();
  }

  void setPaused(bool paused, uint32_t nowMs) {
    if (state_ == TOUR_STATE_VICTORY) return;
    lastWallMs_ = nowMs;
    state_ = paused ? TOUR_STATE_PAUSED : TOUR_STATE_PLAY;
    revision_++;
    refreshTelemetry();
  }

  void setAutoPilot(bool enabled) {
    if (autoPilot_ != enabled) {
      autoPilot_ = enabled;
      cancelSteer();
      revision_++;
      refreshTelemetry();
    }
  }

  void toggleAutoPilot() { setAutoPilot(!autoPilot_); }

  void setAutoSpeed(bool enabled) {
    if (autoSpeed_ != enabled) {
      autoSpeed_ = enabled;
      if (!autoSpeed_) {
        manualTargetKmh_ = clampSpeedForVehicle(playerSpeedKmh_, currentSpec().vehicle);
      }
      revision_++;
      refreshTelemetry();
    }
  }

  void toggleAutoSpeed() { setAutoSpeed(!autoSpeed_); }

  void adjustManualSpeed(int deltaKmh) {
    if (autoSpeed_) {
      manualTargetKmh_ = playerSpeedKmh_;
      autoSpeed_ = false;
    }
    manualTargetKmh_ = clampSpeedForVehicle(manualTargetKmh_ + float(deltaKmh), currentSpec().vehicle);
    targetSpeedKmh_ = manualTargetKmh_;
    revision_++;
    refreshTelemetry();
  }

  // Advance simulation using wrap-safe modular uint32_t delta and fixed 20ms sub-steps.
  bool advance(uint32_t nowMs, const GrandTourManualInput& input) {
    const uint32_t wallDelta = static_cast<uint32_t>(nowMs - lastWallMs_);
    lastWallMs_ = nowMs;

    if (suspended_ || state_ != TOUR_STATE_PLAY) {
      return false;
    }

    const uint32_t clampedDelta = std::min(wallDelta, kMaxWallStepMs);
    simAccumMs_ += clampedDelta;
    bool stepped = false;
    while (simAccumMs_ >= kFixedStepMs) {
      simAccumMs_ -= kFixedStepMs;
      stepFixed20ms(input);
      stepped = true;
      if (state_ != TOUR_STATE_PLAY) {
        simAccumMs_ = 0U;
        break;
      }
    }
    if (stepped) {
      revision_++;
      refreshTelemetry();
    }
    return stepped;
  }

  // Deterministic integer road/waterway geometry shared verbatim with the RGB565 renderer.
  void roadGeometryAtWorldPx(int32_t sampleWorldPx, int16_t& outCenterX, int16_t& outHalfW) const {
    const GrandTourChapterSpec& cur = kGrandTourChapters[chapterIndex_];
    const GrandTourChapterSpec& prev = kGrandTourChapters[prevChapterIndex_];

    // Smooth 3.5-second morph between chapters so width & curvature transitions never snap.
    int32_t blendQ8 = 256;
    if (chapterIndex_ != prevChapterIndex_ && chapterElapsedMs_ < 3500U) {
      blendQ8 = int32_t((chapterElapsedMs_ * 256U) / 3500U);
    }
    const int32_t invQ8 = 256 - blendQ8;

    const int32_t effAmp = (int32_t(prev.curveAmpPx) * invQ8 + int32_t(cur.curveAmpPx) * blendQ8) >> 8;
    const int32_t effFreq = (int32_t(prev.curveFreqQ8) * invQ8 + int32_t(cur.curveFreqQ8) * blendQ8) >> 8;
    const int32_t effHalfW = (int32_t(prev.halfWidthPx) * invQ8 + int32_t(cur.halfWidthPx) * blendQ8) >> 8;

    const int32_t p1 = (sampleWorldPx * effFreq) >> 12;
    const int32_t p2 = (sampleWorldPx * ((effFreq * 11) >> 3)) >> 13;
    const int32_t s1 = tourSinQ12(p1);
    const int32_t s2 = tourSinQ12(p2 + 37);
    const int32_t offset = ((s1 * effAmp * 3) + (s2 * effAmp)) >> 14;

    const int32_t minMargin = 54;
    const int32_t halfW = std::max<int32_t>(116, std::min<int32_t>(264, effHalfW));
    const int32_t minC = halfW + minMargin;
    const int32_t maxC = SCREEN_W - halfW - minMargin;
    int32_t cx = (SCREEN_W / 2) + offset;
    if (cx < minC) cx = minC;
    if (cx > maxC) cx = maxC;

    outCenterX = static_cast<int16_t>(cx);
    outHalfW = static_cast<int16_t>(halfW);
  }

  void roadGeometryAtScreenY(int screenY, int16_t& outCenterX, int16_t& outHalfW) const {
    const int32_t sampleWorldPx = worldDistPx_ + (kPlayerScreenY - screenY);
    roadGeometryAtWorldPx(sampleWorldPx, outCenterX, outHalfW);
  }

  int playerScreenX() const {
    int16_t cx = SCREEN_W / 2;
    int16_t hw = 160;
    roadGeometryAtScreenY(kPlayerScreenY, cx, hw);
    return int(cx) + int(std::lround(playerLaneNorm_ * float(hw)));
  }

  // Read-only state accessors for renderer and telemetry.
  const GrandTourTelemetry& telemetry() const { return telemetry_; }
  const GrandTourChapterSpec& currentSpec() const { return kGrandTourChapters[chapterIndex_]; }
  uint8_t state() const { return state_; }
  uint8_t chapterIndex() const { return chapterIndex_; }
  uint32_t chapterElapsedMs() const { return chapterElapsedMs_; }
  uint32_t activeTimeMs() const { return activeTimeMs_; }
  int32_t worldDistPx() const { return worldDistPx_; }
  float playerLaneNorm() const { return playerLaneNorm_; }
  float playerBank() const { return playerBank_; }
  float playerSpeedKmh() const { return playerSpeedKmh_; }
  float targetSpeedKmh() const { return targetSpeedKmh_; }
  bool autoPilot() const { return autoPilot_; }
  bool autoSpeed() const { return autoSpeed_; }
  uint16_t bumpCooldownMs() const { return bumpCooldownMs_; }
  uint16_t rampTransitionMs() const { return rampTransitionMs_; }
  uint32_t revision() const { return revision_; }
  const TourEntity* entities() const { return entities_; }
  const TourHazard* hazards() const { return hazards_; }
  const TourParticle* particles() const { return particles_; }

  // Manual input supersedes the pilot. Hold an absolute touch target long
  // enough for even very brief taps to steer between consecutive ticks.
  void cancelSteer() {
    wheel_ = false;
    aimX_ = lastTouchX_ = -1;
    overrideMs_ = 0;
  }
  void aimAt(int x) {
    if (state_ != TOUR_STATE_PLAY || suspended_) return;
    if (x < 0) { lastTouchX_ = -1; return; }
    if (wheel_ && lastTouchX_ >= 0 && std::abs(x-lastTouchX_) <= 4) return;
    lastTouchX_ = aimX_ = x;
    wheel_ = false;
    overrideMs_ = 920;
  }
  void turnDial(int steps) {
    if (!steps || state_ != TOUR_STATE_PLAY || suspended_) return;
    if (!wheel_) wheelLane_ = playerLaneNorm_;
    wheelLane_ = std::clamp(wheelLane_ + .14f*float(steps), -.84f, .84f);
    overrideMs_ = 2400;
    wheel_ = true;
    aimX_ = -1;
  }
  bool steering() const { return overrideMs_ > 0; }
  bool byDial() const { return wheel_ && overrideMs_; }
  uint32_t shots() const { return shots_; }
  uint32_t hits() const { return hits_; }
  uint8_t hitMask() const { return hitMask_; }
  // Grand Tour equipment uses lane coordinates, so every effect follows a bend.
  unsigned sideHits() const { return sideHits_; }
  // Automatic direction can be overridden without restarting the stage.
  bool cab() const {
    if (camera_) return camera_ == 2;
    switch (chapterIndex_ + 1) {
      case 4: case 7: case 9: case 12: case 14: case 17: case 20: case 23: return true;
      default: return false;
    }
  }
  unsigned camera() const { return camera_; }
  void cycleView() {
    camera_ = !camera_ ? (cab()?1:2) : camera_ == 2 ? 1 : 2;
    ++revision_;
  }
  void cycleEra() { era_ = (era_+1)%6; ++revision_; }
  unsigned era() const { return era_; }
  int sceneryEra() const {
    // The opening stage is a modern showcase. Lap two reverses the cycle.
    if (era_) return era_==5 ? 0 : era_-1;
    return (3 + (chapterIndex_ < 8 ? chapterIndex_/2 : 8 - chapterIndex_/2)) & 3;
  }
  int playerEra() const {
    if (era_==5) return 3;
    return (era_ || chapterIndex_%5!=3) ? sceneryEra() : (sceneryEra()+2)%4;
  }
  Kit kit() const { return kit_; }
  Kit firedKit() const { return fired_; }
  void cycleKit() {
    if (state_ == TOUR_STATE_PLAY && !suspended_) {
      kit_ = Kit((unsigned(kit_)+1)%5);
      ++revision_;
    }
  }
  unsigned toolsUsed() const { return toolsUsed_; }
  unsigned clearCount() const { return neutralClears_; }
  unsigned shoves() const { return shoves_; }
  unsigned rearHits() const { return rearHits_; }
  unsigned transfers() const { return transfers_; }
  unsigned bullseyes() const { return bullseyes_; }
  bool centered() const { return centered_; }
  bool approachingRamp() const {
    return chapterIndex_+1 < int(kGrandTourChapterCount) &&
      currentSpec().vehicle != kGrandTourChapters[chapterIndex_+1].vehicle &&
      chapterElapsedMs_ >= kGrandTourChapterMs - 2800;
  }
  int rampY() const {
    if (approachingRamp()) return kPlayerScreenY - int(kGrandTourChapterMs - chapterElapsedMs_) / 7;
    return rampTransitionMs_ ? kPlayerScreenY + int(2400 - rampTransitionMs_)/7 : -200;
  }
  int effectY() const { return int(effectY_); }
  float effectLane() const { return effectLane_; }
  bool inFlight() const { return projectile_; }
  int flashAge() const { return 280-int(flashMs_); }
  uint16_t shotAge() const { return shotMs_ ? shotPeriod_-shotMs_ : 1200U; }
  int shotEndX() const { return shotX_; }
  int shotEndY() const { return shotY_; }
  bool shotHit() const { return shotHit_; }
  bool shoot(bool automatic = false) {
    if (state_ != TOUR_STATE_PLAY || suspended_ || shotMs_) return false;
    TourEntity* first = nullptr;
    TourEntity* chase = nullptr;
    for (auto& e : entities_) {
      if (!e.active || e.slip) continue;
      if (e.tail && e.screenY >= kPlayerScreenY+52 && e.screenY <= 466 &&
          std::fabs(playerLaneNorm_-e.laneNorm)<.15f) chase=&e;
      if (e.screenY < 52 || e.screenY > kPlayerScreenY-36) continue;
      int16_t cx,hw;
      roadGeometryAtScreenY(int(e.screenY),cx,hw);
      if (std::fabs(playerLaneNorm_-e.laneNorm)*hw > e.halfW+12) continue;
      if (!first || e.screenY > first->screenY) first = &e;
    }
    Kit use = kit_;
    if (automatic) {
      if (chase) {
        use = (rearHits_ % 2) ? Kit::Slick : Kit::Tacks;
      } else {
        if (!first || !isRival(*first) || first->screenY < 112 || first->screenY > 238 ||
            !(cleanMask_ & (1U << encounterBitForEntity(first->kind))) || simTicks_ % 12U) return false;
        use = Kit(shots_%3);
      }
    }
    fired_ = use;
    ++shots_;
    toolsUsed_ |= 1U << unsigned(use);
    shotHit_ = false;
    effectLane_ = playerLaneNorm_;
    const bool rear = use == Kit::Tacks || use == Kit::Slick;
    effectY_ = rear ? kPlayerScreenY+35.f : kPlayerScreenY-28.f;
    projectile_ = use != Kit::Burst;
    shotPeriod_ = shotMs_ = rear ? 760 : (projectile_ ? 600 : 280);
    shotY_ = 48;
    if (use == Kit::Burst && first) impact(*first);
    ++revision_;
    refreshTelemetry();
    return true;
  }

  // Remaining milliseconds until the 30:00 checkered finish arch (visible in final 5 seconds).
  uint32_t remainingMs() const {
    return (activeTimeMs_ >= kGrandTourDurationMs) ? 0U : (kGrandTourDurationMs - activeTimeMs_);
  }

 private:
  static bool isRival(const TourEntity& e) {
    return ((1U << encounterBitForEntity(e.kind)) & kGrandTourAllRivalsMask) != 0;
  }
  void impact(TourEntity& e, bool flank=false) {
    if (!flank) projectile_ = false;
    shotY_ = int(e.screenY);
    int16_t cx, hw;
    roadGeometryAtScreenY(shotY_,cx,hw);
    shotX_ = cx + int(e.laneNorm*hw);
    const bool rival = isRival(e);
    shotHit_ = rival;
    flashMs_ = 280;
    if (rival) {
      hitMask_ |= 1U << encounterBitForEntity(e.kind);
      ++hits_;
      score_ += 200;
    } else {
      ++neutralClears_;
    }
    if (flank) {
      ++sideHits_;
      e.bumped = true;
      e.slip = 1;
      e.speedKmh = std::max(0.f, playerSpeedKmh_-75.f);
      e.laneNorm += e.laneNorm < playerLaneNorm_ ? -.075f : .075f;
    } else if (fired_==Kit::Slick || fired_==Kit::Tacks) {
      ++rearHits_;
      e.bumped = true;
      e.slip = fired_==Kit::Slick ? 1 : 2;
      e.speedKmh = std::max(0.f,playerSpeedKmh_-92.f);
    } else {
      e.active=false;
    }
  }
  void advanceEquipment() {
    if (!projectile_ || !shotMs_) { projectile_=false; return; }
    const bool rear = fired_==Kit::Tacks || fired_==Kit::Slick;
    if (fired_==Kit::Seeker) {
      const TourEntity* lock = nullptr;
      for (const auto& e : entities_) {
        if (!e.active || e.slip || !isRival(e) || e.screenY<36 || e.screenY>effectY_+8) continue;
        if (!lock || e.screenY>lock->screenY) lock=&e;
      }
      if (lock) effectLane_ += std::clamp(lock->laneNorm-effectLane_,-.092f,.092f);
    }
    effectY_ += rear ? playerSpeedKmh_/30.f : (fired_==Kit::Seeker ? -11.f : -16.f);
    if (effectY_<26 || effectY_>492) { projectile_=false; return; }
    int16_t cx,hw;
    roadGeometryAtScreenY(int(effectY_),cx,hw);
    for (auto& e : entities_) {
      if (!e.active || e.slip || std::fabs(e.screenY-effectY_)>e.halfH+8) continue;
      if (std::fabs(e.laneNorm-effectLane_)*hw > e.halfW+(rear?40:8)) continue;
      if (fired_==Kit::Seeker && !isRival(e)) continue;
      impact(e);
      return;
    }
  }
  void spawnChaser(const GrandTourChapterSpec& spec) {
    for (auto& e : entities_) {
      if (e.active) continue;
      e=TourEntity{};
      e.active=e.tail=true;
      e.kind=spec.vehicle==TOUR_VEHICLE_BOAT ? ENTITY_RIVAL_PATROL_BOAT : ENTITY_RIVAL_INTERCEPTOR;
      e.laneNorm=e.targetLaneNorm=playerLaneNorm_;
      e.screenY=506;
      e.speedKmh=playerSpeedKmh_+29;
      return;
    }
  }

  uint32_t nextRand() {
    uint32_t x = rng_;
    x ^= (x << 13U);
    x ^= (x >> 17U);
    x ^= (x << 5U);
    rng_ = x;
    return x;
  }

  float randUnit() {
    return float(nextRand() & 0xFFFFU) / 65535.0f;
  }

  static float clampSpeedForVehicle(float kmh, GrandTourVehicle v) {
    if (v == TOUR_VEHICLE_BOAT) {
      return std::max(55.0f, std::min(168.0f, kmh));
    }
    return std::max(72.0f, std::min(238.0f, kmh));
  }

  static uint8_t encounterBitForEntity(uint8_t kind) {
    switch (kind) {
      case ENTITY_CIVILIAN_CAR: return TOUR_ENC_CIVILIAN_CAR;
      case ENTITY_CARGO_VAN: return TOUR_ENC_CARGO_VAN;
      case ENTITY_RIVAL_INTERCEPTOR: return TOUR_ENC_INTERCEPTOR;
      case ENTITY_RIVAL_SWEEPER_SUV: return TOUR_ENC_SWEEPER_SUV;
      case ENTITY_RIVAL_GADGET_CAR: return TOUR_ENC_GADGET_CAR;
      case ENTITY_RIVAL_PATROL_BOAT: return TOUR_ENC_PATROL_BOAT;
      case ENTITY_WATER_SAILBOAT:
      case ENTITY_WATER_CRUISER: return TOUR_ENC_WATER_CRAFT;
      default: return TOUR_ENC_CIVILIAN_CAR;
    }
  }

  void markChapterEntered(uint8_t ch) {
    const GrandTourChapterSpec& spec = kGrandTourChapters[ch];
    terrainsVisitedMask_ = static_cast<uint16_t>(terrainsVisitedMask_ | (1U << spec.terrain));
    if (spec.vehicle == TOUR_VEHICLE_BOAT) {
      boatChaptersVisited_++;
    }
    chapterRivalSpawnCount_ = 0U;
  }

  void seedOpeningTraffic() {
    // A touring car and a rival in the starting lane give an immediate first shot.
    entities_[0].active = true;
    entities_[0].kind = ENTITY_CIVILIAN_CAR;
    entities_[0].variant = 1U;
    entities_[0].screenY = 172.0f;
    entities_[0].laneNorm = -0.44f;
    entities_[0].targetLaneNorm = -0.44f;
    entities_[0].speedKmh = 96.0f;
    entities_[0].halfW = 15.0f;
    entities_[0].halfH = 25.0f;

    entities_[1].active = true;
    entities_[1].kind = ENTITY_RIVAL_INTERCEPTOR;
    entities_[1].variant = 0U;
    entities_[1].screenY = 74.0f;
    entities_[1].laneNorm = 0.0f;
    entities_[1].targetLaneNorm = 0.0f;
    entities_[1].speedKmh = 112.0f;
    entities_[1].halfW = 16.0f;
    entities_[1].halfH = 27.0f;
  }

  void stepFixed20ms(const GrandTourManualInput& input) {
    constexpr float dt = 0.02f;
    simTicks_++;
    activeTimeMs_ += kFixedStepMs;
    if (shotMs_) shotMs_ -= kFixedStepMs;
    if (flashMs_) flashMs_ -= kFixedStepMs;
    if (overrideMs_) {
      overrideMs_ -= kFixedStepMs;
      if (!overrideMs_) cancelSteer();
    }
    chapterElapsedMs_ += kFixedStepMs;

    if (bumpCooldownMs_ > kFixedStepMs) bumpCooldownMs_ -= kFixedStepMs;
    else bumpCooldownMs_ = 0U;

    if (wobbleTimerMs_ > kFixedStepMs) wobbleTimerMs_ -= kFixedStepMs;
    else wobbleTimerMs_ = 0U;

    if (rampTransitionMs_ > kFixedStepMs) rampTransitionMs_ -= kFixedStepMs;
    else rampTransitionMs_ = 0U;

    // Check chapter transition (24 chapters x 75,000 ms = 1,800,000 ms exact).
    const uint8_t targetChapter = static_cast<uint8_t>(
        std::min<uint32_t>(kGrandTourChapterCount - 1U, activeTimeMs_ / kGrandTourChapterMs));
    if (targetChapter != chapterIndex_) {
      const GrandTourChapterSpec& oldSpec = kGrandTourChapters[chapterIndex_];
      const GrandTourChapterSpec& newSpec = kGrandTourChapters[targetChapter];
      if (oldSpec.vehicle == TOUR_VEHICLE_BOAT) {
        boatChaptersCompleted_++;
      }
      prevChapterIndex_ = chapterIndex_;
      chapterIndex_ = targetChapter;
      chapterElapsedMs_ = activeTimeMs_ % kGrandTourChapterMs;
      score_ += 500U * uint32_t(newSpec.lap);
      markChapterEntered(chapterIndex_);

      // Smooth vehicle transition (car <-> boat) with shoreline ramp splash & clearing incompatible ahead spawns.
      if (oldSpec.vehicle != newSpec.vehicle) {
        rampTransitionMs_ = 2400U;
        shotMs_ = flashMs_ = 0;
        projectile_ = false;
        ++transfers_;
        centered_ = std::fabs(playerLaneNorm_) <= .32f;
        if (centered_) { score_ += 450; ++bullseyes_; }
        manualTargetKmh_ = clampSpeedForVehicle(float(newSpec.baseCruiseKmh), newSpec.vehicle);
        spawnSplashBurst(float(playerScreenX()), float(kPlayerScreenY), 10);
        for (auto& e : entities_) {
          if (e.active) {
            e.active = false;
          }
        }
        for (auto& h : hazards_) {
          if (h.active) {
            h.active = false;
          }
        }
      }
    }

    // Check 1800-second completion & Victory condition.
    if (activeTimeMs_ >= kGrandTourDurationMs) {
      activeTimeMs_ = kGrandTourDurationMs;
      if (kGrandTourChapters[chapterIndex_].vehicle == TOUR_VEHICLE_BOAT) {
        boatChaptersCompleted_++;
      }
      const bool allTerrains = (terrainsVisitedMask_ == kGrandTourAllTerrainsMask);
      const bool allRivals = ((encountersSeenMask_ & kGrandTourAllRivalsMask) == kGrandTourAllRivalsMask);
      const bool boatsDone = (boatChaptersCompleted_ == 6U);
      if (allTerrains && allRivals && boatsDone && encountersSeenMask_ == kGrandTourAllEncountersMask) {
        state_ = TOUR_STATE_VICTORY;
        score_ += 5000U;
        return;
      }
    }

    const GrandTourChapterSpec& spec = kGrandTourChapters[chapterIndex_];

    // 1. Compute Steering & Speed (Autopilot vs Manual)
    int16_t roadCxNow = SCREEN_W / 2;
    int16_t roadHwNow = spec.halfWidthPx;
    roadGeometryAtScreenY(kPlayerScreenY, roadCxNow, roadHwNow);

    int16_t roadCxAhead = SCREEN_W / 2;
    int16_t roadHwAhead = spec.halfWidthPx;
    roadGeometryAtScreenY(kPlayerScreenY - 140, roadCxAhead, roadHwAhead);
    const float curveSlope = float(roadCxAhead - roadCxNow) / 140.0f;

    float steerCmd = 0.0f;
    bool laneBlockedAhead = false;
    float blockingSpeedKmh = float(spec.baseCruiseKmh);

    const bool manual = overrideMs_ || input.manualSteerActive || input.playfieldSteerActive;
    if (!manual && autoPilot_) shoot(true);
    if (input.manualSteerActive) {
      steerCmd = std::max(-1.0f, std::min(1.0f, input.manualSteerCmd));
    } else if (overrideMs_) {
      const float aim = wheel_ ? wheelLane_ :
          std::clamp(float(aimX_-roadCxNow)/roadHwNow, -.84f, .84f);
      steerCmd = std::clamp((aim-playerLaneNorm_)*7.2f - playerLatVel_*.55f, -1.f, 1.f);
    } else if (input.playfieldSteerActive) {
      const float desiredLane = std::max(-0.84f, std::min(0.84f,
          float(input.playfieldTouchX - int(roadCxNow)) / float(std::max<int16_t>(80, roadHwNow))));
      steerCmd = std::max(-1.0f, std::min(1.0f, (desiredLane - playerLaneNorm_) * 3.0f));
    } else if (autoPilot_) {
      steerCmd = computeAutopilotSteer(spec, roadHwNow, curveSlope, laneBlockedAhead, blockingSpeedKmh);
      if (approachingRamp() && !laneBlockedAhead)
        steerCmd = std::clamp(-5.f*playerLaneNorm_-.42f*playerLatVel_, -1.f, 1.f);
    }

    // Gentle oil-slick wobble (forgiving & brief).
    if (wobbleTimerMs_ > 0U) {
      const float wob = float(tourSinQ12(int32_t(simTicks_ * 22U))) / 4096.0f;
      steerCmd = std::max(-1.0f, std::min(1.0f, steerCmd + wob * 0.35f));
    }

    // Target speed computation.
    if (autoSpeed_ && !input.speedUpHeld && !input.speedDownHeld && std::fabs(input.syntheticSpeedCmd) < 0.05f) {
      float desired = float(spec.baseCruiseKmh) +
                      0.45f * float(spec.maxCruiseKmh - spec.baseCruiseKmh);
      // Adapt speed smoothly to road curvature!
      const float absCurve = std::fabs(curveSlope);
      if (absCurve > 0.16f) {
        desired -= std::min(44.0f, (absCurve - 0.16f) * 95.0f);
      }
      // Adapt to weather / surface grip.
      if (spec.terrain == TOUR_TERRAIN_SNOW) {
        desired -= 12.0f;
      } else if (spec.terrain == TOUR_TERRAIN_RIVER_BRIDGE) {
        desired -= 6.0f;
      }
      // Speed assist also watches the lane when a person takes the wheel.
      if (!autoPilot_ || manual) {
        for (const auto& e : entities_) {
          if (!e.active || std::fabs(playerLaneNorm_ - e.laneNorm) * roadHwNow > e.halfW + 22.f) continue;
          const float lead = kPlayerScreenY - e.screenY;
          if (lead > 0 && lead < 86.f + std::max(0.f, playerSpeedKmh_ - e.speedKmh)) {
            desired = std::min(desired, e.speedKmh);
          }
        }
      }
      // Slow briefly if boxed behind traffic while changing lanes.
      if (laneBlockedAhead) {
        desired = std::min(desired, std::max(72.0f, blockingSpeedKmh - 8.0f));
      }
      // Slight festive cruise swell near the finish arch.
      if (remainingMs() < 8000U) {
        desired = std::max(desired, float(spec.baseCruiseKmh));
      }
      const float cruise = clampSpeedForVehicle(desired, spec.vehicle);
      targetSpeedKmh_ += (cruise - targetSpeedKmh_) * (cruise < targetSpeedKmh_ ? .22f : .06f);
      if (std::fabs(targetSpeedKmh_ - lastAutoTargetSpeed_) >= 6.0f) {
        autoSpeedAdjusts_++;
        lastAutoTargetSpeed_ = targetSpeedKmh_;
      }
    } else {
      if (input.speedUpHeld) {
        manualTargetKmh_ = clampSpeedForVehicle(manualTargetKmh_ + 55.0f * dt, spec.vehicle);
      } else if (input.speedDownHeld) {
        manualTargetKmh_ = clampSpeedForVehicle(manualTargetKmh_ - 75.0f * dt, spec.vehicle);
      } else if (std::fabs(input.syntheticSpeedCmd) >= 0.05f) {
        manualTargetKmh_ = clampSpeedForVehicle(
            manualTargetKmh_ + input.syntheticSpeedCmd * 70.0f * dt, spec.vehicle);
      }
      targetSpeedKmh_ = clampSpeedForVehicle(manualTargetKmh_, spec.vehicle);
    }

    // Smooth longitudinal acceleration / braking.
    const float accelRate = (targetSpeedKmh_ > playerSpeedKmh_) ? 46.0f : 78.0f;
    const float spdDiff = targetSpeedKmh_ - playerSpeedKmh_;
    const float maxDelta = accelRate * dt;
    if (std::fabs(spdDiff) <= maxDelta) {
      playerSpeedKmh_ = targetSpeedKmh_;
    } else {
      playerSpeedKmh_ += (spdDiff > 0.0f ? maxDelta : -maxDelta);
    }

    // Smooth lateral steering dynamics (boats feel slightly more buoyant than cars).
    const float latAccel = (spec.vehicle == TOUR_VEHICLE_BOAT) ? 11.5f : 15.5f;
    const float latDamp = (spec.vehicle == TOUR_VEHICLE_BOAT) ? 6.5f : 8.0f;
    playerLatVel_ += (steerCmd * latAccel - playerLatVel_ * latDamp) * dt;
    playerLaneNorm_ += playerLatVel_ * dt;
    playerBank_ += (steerCmd - playerBank_) * (8.0f * dt);

    // Forgiving road/channel boundary retention (gentle elastic shoulder/buoy bounce).
    if (playerLaneNorm_ < -0.88f) {
      playerLaneNorm_ = -0.88f;
      if (playerLatVel_ < -0.35f) {
        playerLatVel_ = 0.25f;
        playerSpeedKmh_ = std::max(60.0f, playerSpeedKmh_ * 0.94f);
      } else {
        playerLatVel_ = 0.0f;
      }
    } else if (playerLaneNorm_ > 0.88f) {
      playerLaneNorm_ = 0.88f;
      if (playerLatVel_ > 0.35f) {
        playerLatVel_ = -0.25f;
        playerSpeedKmh_ = std::max(60.0f, playerSpeedKmh_ * 0.94f);
      } else {
        playerLatVel_ = 0.0f;
      }
    }

    // 2. Advance world distance & score.
    const float distStepM = (playerSpeedKmh_ / 3.6f) * dt;
    worldDistMeters_ += distStepM;
    worldDistPx_ = static_cast<int32_t>(worldDistMeters_ * kPxPerMeter);
    if ((simTicks_ % 5U) == 0U) {
      score_ += static_cast<uint32_t>(std::max(1.0f, playerSpeedKmh_ * 0.06f));
    }

    // 3. Spawn & update traffic, rivals, watercraft, hazards, and wakes/particles.
    if (worldDistMeters_ >= nextSpawnDistM_) {
      spawnAheadEntity(spec);
      const float spacingJitter = 0.78f + randUnit() * 0.44f;
      nextSpawnDistM_ = worldDistMeters_ + float(spec.spawnSpacingM) * spacingJitter;
    }
    if (worldDistMeters_ >= nextHazardDistM_) {
      spawnAheadHazard(spec);
      nextHazardDistM_ = worldDistMeters_ + 55.0f + randUnit() * 48.0f;
    }

    if (chapterElapsedMs_ % 18000 == 9000) spawnChaser(spec);
    advanceEquipment();
    updateEntities(spec, dt, roadHwNow);
    updateHazards(spec, dt, roadHwNow);
    emitVehicleParticles(spec);
    updateParticles(dt);
  }

  static float clampLane(float x, float lo, float hi) { return std::max(lo, std::min(hi, x)); }

  float computeAutopilotSteer(const GrandTourChapterSpec& spec,
                              int16_t roadHwNow,
                              float curveSlope,
                              bool& outBlockedAhead,
                              float& outBlockingSpeedKmh) {
    // Sample the swept trajectory rather than just the destination lane. The
    // same contact shapes apply to humans and autopilot. Predict lateral motion
    // of weaving rivals and penalize crossing occupied lanes before committing.
    const bool boat = spec.vehicle == TOUR_VEHICLE_BOAT;
    const float halfW = boat ? kPlayerBoatHalfW : kPlayerCarHalfW;
    const float halfH = boat ? kPlayerBoatHalfH : kPlayerCarHalfH;
    const float dt = 0.1f;
    float cost[13], pos[13], vel[13];
    for (int i = 0; i < 13; ++i) {
      const float lane = float(i - 6) * .14f;
      pos[i] = playerLaneNorm_;
      vel[i] = playerLatVel_;
      cost[i] = .34f * std::fabs(lane - playerLaneNorm_) +
                .14f * std::fabs(lane - lastAutoTargetLane_) +
                .27f * std::fabs(lane - curveSlope * .2f);
    }
    float nextSpeed = float(spec.baseCruiseKmh);
    const float damping = boat ? 6.5f : 8.0f;
    const float acceleration = boat ? 11.5f : 15.5f;
    const float travel = playerSpeedKmh_ * (kPxPerMeter / 3.6f);
    for (int j = 1; j <= 15; ++j) {
      float t = dt * float(j);
      const float urgency = 1.7f - t;
      for (int i = 0; i < 13; ++i) {
        const float lane = float(i - 6) * .14f;
        const float u = clampLane((lane - pos[i]) * 6.8f - vel[i] * .55f, -1.f, 1.f);
        const float dv = acceleration * u - vel[i] * damping;
        pos[i] += dt * (vel[i] + dv * .04f);
        vel[i] += dv * .075f;
      }
      auto avoid = [&](float lateral, float span, float lead) {
        for (int i = 0; i < 13; ++i) {
          const float gap = std::fabs(pos[i] - lateral) * roadHwNow - span;
          if (gap < 14.f) {
            cost[i] += lead * urgency * (14.f - gap) * (gap < 3.f ? 3.0f : .12f);
          }
        }
      };
      for (const auto& e : entities_) {
        if (!e.active) continue;
        const float dy = kPlayerScreenY - e.screenY - t * (travel - e.speedKmh * (kPxPerMeter / 3.6f));
        if (std::fabs(dy) > halfH + e.halfH + 12.f) continue;
        const float rate = (e.kind == ENTITY_RIVAL_SWEEPER_SUV ? .38f : .56f) * t;
        const float lat = e.laneNorm + clampLane(e.targetLaneNorm - e.laneNorm, -rate, rate);
        avoid(lat, halfW + e.halfW, 1.f);
        if (dy > 0 && std::fabs(lat - playerLaneNorm_) * roadHwNow < 54.f)
          nextSpeed = std::min(nextSpeed, e.speedKmh);
      }
      for (const auto& h : hazards_) {
        if (!h.active || h.hitAlready) continue;
        if (std::fabs(kPlayerScreenY - h.screenY - t * travel) <= halfH + h.radiusPx + 20.f)
          avoid(h.laneNorm, halfW + h.radiusPx, .86f);
      }
    }
    const int pick = int(std::min_element(cost, cost+13) - cost);
    const float bestLane = float(pick - 6) * .14f;
    outBlockedAhead = cost[pick] > 5.f || nextSpeed < spec.baseCruiseKmh * .92f;
    outBlockingSpeedKmh = cost[pick] > 5.f ? nextSpeed :
        std::min(float(spec.baseCruiseKmh), nextSpeed + 56.f);

    if (std::fabs(bestLane - lastAutoTargetLane_) >= 0.17f) {
      autoSteerAdjusts_++;
      lastAutoTargetLane_ = bestLane;
    }

    const float err = bestLane - playerLaneNorm_;
    return std::max(-1.0f, std::min(1.0f, err * 6.8f - playerLatVel_ * 0.55f));
  }

  void spawnAheadEntity(const GrandTourChapterSpec& spec) {
    int slot = -1;
    for (int i = 0; i < kMaxEntities; ++i) {
      if (!entities_[i].active) {
        slot = i;
        break;
      }
    }
    if (slot < 0) return;

    // Pick a fair lane that does not create an impassable wall with nearby spawns.
    static constexpr float kSpawnLanes[5] = {-0.64f, -0.32f, 0.0f, 0.32f, 0.64f};
    int startIdx = int(nextRand() % 5U);
    float chosenLane = kSpawnLanes[startIdx];
    bool foundSafe = false;
    for (int attempt = 0; attempt < 5; ++attempt) {
      const float cand = kSpawnLanes[(startIdx + attempt) % 5];
      int nearbyCount = 0;
      bool overlap = false;
      for (int i = 0; i < kMaxEntities; ++i) {
        if (!entities_[i].active) continue;
        if (entities_[i].screenY < 80.0f) {
          nearbyCount++;
          if (std::fabs(entities_[i].laneNorm - cand) < 0.30f) {
            overlap = true;
          }
        }
      }
      if (!overlap && nearbyCount < 2) {
        chosenLane = cand;
        foundSafe = true;
        break;
      }
    }
    if (!foundSafe) return;

    TourEntity& e = entities_[slot];
    e = TourEntity{};
    e.active = true;
    e.screenY = -56.0f;
    e.laneNorm = chosenLane;
    e.targetLaneNorm = chosenLane;
    e.variant = static_cast<uint8_t>(nextRand() % 6U);
    e.aiTimerMs = static_cast<uint16_t>(900U + (nextRand() % 1200U));
    e.gadgetTimerMs = 1300U;

    const uint32_t roll = nextRand() % 100U;
    if (spec.vehicle == TOUR_VEHICLE_BOAT) {
      if (chapterRivalSpawnCount_ == 0U || roll < spec.rivalBiasPct) {
        e.kind = ENTITY_RIVAL_PATROL_BOAT;
        e.speedKmh = float(spec.baseCruiseKmh) * (0.72f + randUnit() * 0.16f);
        e.halfW = 15.0f;
        e.halfH = 29.0f;
        chapterRivalSpawnCount_++;
      } else if (roll < 74U) {
        e.kind = ENTITY_WATER_CRUISER;
        e.speedKmh = float(spec.baseCruiseKmh) * (0.50f + randUnit() * 0.16f);
        e.halfW = 16.0f;
        e.halfH = 30.0f;
      } else {
        e.kind = ENTITY_WATER_SAILBOAT;
        e.speedKmh = float(spec.baseCruiseKmh) * (0.34f + randUnit() * 0.14f);
        e.halfW = 16.0f;
        e.halfH = 26.0f;
      }
    } else {
      // Ensure every rival type appears reliably across road chapters.
      const bool forceRival = (chapterRivalSpawnCount_ < 3U);
      if (forceRival || roll < spec.rivalBiasPct) {
        const uint8_t rivalCycle = static_cast<uint8_t>((chapterRivalSpawnCount_ + chapterIndex_) % 3U);
        chapterRivalSpawnCount_++;
        if (rivalCycle == 0U) {
          e.kind = ENTITY_RIVAL_INTERCEPTOR;
          e.speedKmh = float(spec.baseCruiseKmh) * (0.76f + randUnit() * 0.12f);
          e.halfW = 16.0f;
          e.halfH = 27.0f;
        } else if (rivalCycle == 1U) {
          e.kind = ENTITY_RIVAL_SWEEPER_SUV;
          e.speedKmh = float(spec.baseCruiseKmh) * (0.62f + randUnit() * 0.12f);
          e.halfW = 18.0f;
          e.halfH = 30.0f;
        } else {
          e.kind = ENTITY_RIVAL_GADGET_CAR;
          e.speedKmh = float(spec.baseCruiseKmh) * (0.72f + randUnit() * 0.14f);
          e.halfW = 16.0f;
          e.halfH = 26.0f;
        }
      } else if (roll < 78U) {
        e.kind = ENTITY_CIVILIAN_CAR;
        e.speedKmh = float(spec.baseCruiseKmh) * (0.56f + randUnit() * 0.18f);
        e.halfW = 15.0f;
        e.halfH = 25.0f;
      } else {
        e.kind = ENTITY_CARGO_VAN;
        e.speedKmh = float(spec.baseCruiseKmh) * (0.48f + randUnit() * 0.14f);
        e.halfW = 18.0f;
        e.halfH = 35.0f;
      }
    }
  }

  void spawnAheadHazard(const GrandTourChapterSpec& spec) {
    int slot = -1;
    for (int i = 0; i < kMaxHazards; ++i) {
      if (!hazards_[i].active) {
        slot = i;
        break;
      }
    }
    if (slot < 0) return;

    TourHazard& h = hazards_[slot];
    h = TourHazard{};
    h.active = true;
    h.screenY = -36.0f;
    h.laneNorm = -0.68f + randUnit() * 1.36f;

    if (spec.vehicle == TOUR_VEHICLE_BOAT) {
      const uint32_t r = nextRand() % 3U;
      if (r == 0U) {
        h.kind = HAZARD_BUOY_RED;
        h.laneNorm = -0.66f + randUnit() * 0.42f;
        h.radiusPx = 11.0f;
      } else if (r == 1U) {
        h.kind = HAZARD_BUOY_GREEN;
        h.laneNorm = 0.24f + randUnit() * 0.42f;
        h.radiusPx = 11.0f;
      } else {
        h.kind = HAZARD_DRIFT_LOG;
        h.radiusPx = 15.0f;
      }
    } else {
      h.kind = ((nextRand() & 1U) == 0U) ? HAZARD_ROAD_CONES : HAZARD_OIL_SLICK;
      h.radiusPx = (h.kind == HAZARD_OIL_SLICK) ? 15.0f : 12.0f;
    }
  }

  void dropGadgetHazard(float screenY, float laneNorm, bool smoke) {
    for (int i = 0; i < kMaxHazards; ++i) {
      if (!hazards_[i].active) {
        hazards_[i] = TourHazard{};
        hazards_[i].active = true;
        hazards_[i].kind = smoke ? HAZARD_SMOKE_PUFF : HAZARD_OIL_SLICK;
        hazards_[i].screenY = screenY + 32.0f;
        hazards_[i].laneNorm = laneNorm;
        hazards_[i].radiusPx = smoke ? 16.0f : 14.0f;
        return;
      }
    }
  }

  void updateEntities(const GrandTourChapterSpec& spec, float dt, int16_t roadHwNow) {
    const float plHalfW = (spec.vehicle == TOUR_VEHICLE_BOAT) ? kPlayerBoatHalfW : kPlayerCarHalfW;
    const float plHalfH = (spec.vehicle == TOUR_VEHICLE_BOAT) ? kPlayerBoatHalfH : kPlayerCarHalfH;

    for (int i = 0; i < kMaxEntities; ++i) {
      TourEntity& e = entities_[i];
      if (!e.active) continue;

      // Faster rivals close from behind, so a dropped item can catch them.
      if (e.tail && !e.slip && e.screenY>kPlayerScreenY+50) e.speedKmh = playerSpeedKmh_+29;
      // Relative vertical motion on screen.
      const float relSpeedMps = (playerSpeedKmh_ - e.speedKmh) / 3.6f;
      e.screenY += relSpeedMps * kPxPerMeter * dt;

      if (e.slip) {
        if (e.slip==1) e.laneNorm=std::clamp(e.laneNorm + (e.laneNorm<0 ? -.045f : .045f),-.98f,.98f);
        if (e.screenY>530.f || e.screenY < -80.f || std::fabs(e.laneNorm)>.96f) e.active=false;
        continue;
      }
      // Track encounter visibility once cleanly on screen.
      if (!e.seenCounted && e.screenY >= 12.0f && e.screenY <= 440.0f) {
        e.seenCounted = true;
        encountersSeenMask_ = static_cast<uint8_t>(
            encountersSeenMask_ | (1U << encounterBitForEntity(e.kind)));
      }

      // Rival AI playful lane weaves & gadget drops (telegraphed cleanly!).
      if (e.kind == ENTITY_RIVAL_INTERCEPTOR || e.kind == ENTITY_RIVAL_SWEEPER_SUV ||
          e.kind == ENTITY_RIVAL_GADGET_CAR || e.kind == ENTITY_RIVAL_PATROL_BOAT) {
        if (e.aiTimerMs > kFixedStepMs) {
          e.aiTimerMs -= kFixedStepMs;
        } else {
          e.aiTimerMs = static_cast<uint16_t>(1100U + (nextRand() % 1100U));
          if (e.screenY > 10.0f && e.screenY < float(kPlayerScreenY - 85)) {
            if (e.kind == ENTITY_RIVAL_INTERCEPTOR) {
              // Playfully drifts slightly toward player's half, bounded so lane stays passable.
              const float shift = (playerLaneNorm_ > e.laneNorm) ? 0.28f : -0.28f;
              e.targetLaneNorm = std::max(-0.68f, std::min(0.68f, e.laneNorm + shift));
            } else {
              e.targetLaneNorm = -0.62f + randUnit() * 1.24f;
            }
          }
        }
        const float dLane = e.targetLaneNorm - e.laneNorm;
        if (std::fabs(dLane) > 0.03f) {
          e.blinkerDir = (dLane > 0.0f) ? 1 : -1;
          const float weaveRate = (e.kind == ENTITY_RIVAL_SWEEPER_SUV) ? 0.38f : 0.56f;
          e.laneNorm += (dLane > 0.0f ? 1.0f : -1.0f) * std::min(std::fabs(dLane), weaveRate * dt);
        } else {
          e.blinkerDir = 0;
        }

        if (e.kind == ENTITY_RIVAL_GADGET_CAR && e.screenY > 40.0f && e.screenY < float(kPlayerScreenY - 90)) {
          if (e.gadgetTimerMs > kFixedStepMs) {
            e.gadgetTimerMs -= kFixedStepMs;
          } else {
            e.gadgetTimerMs = 2600U;
            dropGadgetHazard(e.screenY, e.laneNorm, (nextRand() & 1U) != 0U);
          }
        }
      }

      // Clean overtake tracking!
      if (!e.tail && !e.passedByPlayer && !e.bumped && e.screenY > float(kPlayerScreenY + 68)) {
        e.passedByPlayer = true;
        overtakes_++;
        cleanMask_ |= uint8_t(1U << encounterBitForEntity(e.kind));
        score_ += isRival(e) ? 120U : 50U;
      }

      // Relaxed, forgiving collision nudges!
      const float dy = std::fabs(e.screenY - float(kPlayerScreenY));
      if (dy < (plHalfH + e.halfH - 4.0f)) {
        const float dxPx = (playerLaneNorm_ - e.laneNorm) * float(roadHwNow);
        const float minDx = plHalfW + e.halfW - 3.0f;
        // Hub spikes reach into the adjacent lane, never through the nose.
        if (spec.vehicle == TOUR_VEHICLE_CAR && dy < 23.f &&
            std::fabs(dxPx) >= minDx*.75f && std::fabs(dxPx) < minDx+18.f &&
            playerSpeedKmh_ > e.speedKmh+1.f && !e.bumped) {
          impact(e,true);
          spawnBumpBurst(float(playerScreenX() + (dxPx>0 ? -25 : 25)),float(kPlayerScreenY),false);
          continue;
        }
        if (std::fabs(dxPx) < minDx) {
          if (playerSpeedKmh_ > e.speedKmh + 1.f && !e.bumped) {
            e.bumped=true;
            ++shoves_;
            float side = dxPx>0 ? -1.f : 1.f;
            if (std::fabs(e.laneNorm + side*.25f)>.87f) side=-side;
            e.laneNorm = std::clamp(e.laneNorm + side*.28f, -.92f,.92f);
            e.targetLaneNorm = e.laneNorm;
            e.speedKmh = std::max(18.f,e.speedKmh-45.f);
            spawnBumpBurst(float(playerScreenX()),float(kPlayerScreenY-22),spec.vehicle==TOUR_VEHICLE_BOAT);
            continue;
          }
          e.bumped = true;
          const float pushDir = (dxPx >= 0.0f) ? 1.0f : -1.0f;
          const float overlapNorm = (minDx - std::fabs(dxPx) + 5.0f) / float(std::max<int16_t>(90, roadHwNow));
          playerLaneNorm_ = std::max(-0.88f, std::min(0.88f, playerLaneNorm_ + pushDir * overlapNorm * 0.65f));
          e.laneNorm = std::max(-0.82f, std::min(0.82f, e.laneNorm - pushDir * overlapNorm * 0.45f));
          playerLatVel_ = pushDir * 0.55f;
          if (bumpCooldownMs_ == 0U) {
            bumps_++;
            bumpCooldownMs_ = 750U;
            playerSpeedKmh_ = std::max(64.0f, playerSpeedKmh_ * 0.88f);
            spawnBumpBurst(float(playerScreenX()), float(kPlayerScreenY), spec.vehicle == TOUR_VEHICLE_BOAT);
          }
        }
      }

      if (e.screenY > 540.0f || e.screenY < -220.0f) {
        e.active = false;
      }
    }
  }

  void updateHazards(const GrandTourChapterSpec& spec, float dt, int16_t roadHwNow) {
    const float scrollPx = (playerSpeedKmh_ / 3.6f) * kPxPerMeter * dt;
    const float plHalfW = (spec.vehicle == TOUR_VEHICLE_BOAT) ? kPlayerBoatHalfW : kPlayerCarHalfW;
    const float plHalfH = (spec.vehicle == TOUR_VEHICLE_BOAT) ? kPlayerBoatHalfH : kPlayerCarHalfH;

    for (int i = 0; i < kMaxHazards; ++i) {
      TourHazard& h = hazards_[i];
      if (!h.active) continue;
      h.screenY += scrollPx;

      if (!h.seenCounted && h.screenY >= 12.0f && h.screenY <= 440.0f) {
        h.seenCounted = true;
        encountersSeenMask_ = static_cast<uint8_t>(encountersSeenMask_ | (1U << TOUR_ENC_HAZARD));
      }

      if (!h.hitAlready) {
        const float dy = std::fabs(h.screenY - float(kPlayerScreenY));
        const float dx = std::fabs(playerLaneNorm_ - h.laneNorm) * float(roadHwNow);
        if (dy < (plHalfH + h.radiusPx - 4.0f) && dx < (plHalfW + h.radiusPx - 4.0f)) {
          h.hitAlready = true;
          if (h.kind == HAZARD_OIL_SLICK || h.kind == HAZARD_SMOKE_PUFF) {
            wobbleTimerMs_ = 650U;
            playerSpeedKmh_ = std::max(68.0f, playerSpeedKmh_ * 0.93f);
          } else {
            if (bumpCooldownMs_ == 0U) {
              bumps_++;
              bumpCooldownMs_ = 650U;
              playerSpeedKmh_ = std::max(64.0f, playerSpeedKmh_ * 0.90f);
              spawnBumpBurst(float(playerScreenX()), float(kPlayerScreenY), spec.vehicle == TOUR_VEHICLE_BOAT);
            }
          }
        }
      }

      if (h.screenY > 520.0f) {
        h.active = false;
      }
    }
  }

  void emitVehicleParticles(const GrandTourChapterSpec& spec) {
    if (spec.vehicle == TOUR_VEHICLE_BOAT) {
      // Twin foaming V-wake + bow spray droplets every other tick.
      if ((simTicks_ & 1U) == 0U) {
        const float px = float(playerScreenX());
        const float py = float(kPlayerScreenY);
        spawnParticle(PARTICLE_WAKE, px - 10.0f, py + 24.0f, -24.0f - randUnit() * 14.0f, 110.0f, 420U, 4U);
        spawnParticle(PARTICLE_WAKE, px + 10.0f, py + 24.0f, 24.0f + randUnit() * 14.0f, 110.0f, 420U, 4U);
        spawnParticle(PARTICLE_SPRAY, px + (randUnit() - 0.5f) * 8.0f, py + 29.0f,
                      (randUnit() - 0.5f) * 20.0f, 140.0f, 260U, 3U);
      }
    } else if (spec.terrain == TOUR_TERRAIN_SNOW && (simTicks_ % 3U) == 0U) {
      const float px = float(playerScreenX());
      spawnParticle(PARTICLE_SPRAY, px + ((simTicks_ & 2U) ? 10.0f : -10.0f),
                    float(kPlayerScreenY + 24), (randUnit() - 0.5f) * 18.0f, 95.0f, 240U, 2U);
    }
  }

  void spawnBumpBurst(float x, float y, bool water) {
    for (int i = 0; i < 8; ++i) {
      const float ang = float(i) * 32.0f;
      const float vx = float(tourCosQ12(int32_t(ang))) * 0.028f;
      const float vy = float(tourSinQ12(int32_t(ang))) * 0.028f + 40.0f;
      spawnParticle(water ? PARTICLE_SPLASH : PARTICLE_SPARK, x, y, vx, vy, 340U, 3U);
    }
  }

  void spawnSplashBurst(float x, float y, int count) {
    for (int i = 0; i < count; ++i) {
      const float vx = (randUnit() - 0.5f) * 160.0f;
      const float vy = (randUnit() - 0.5f) * 120.0f + 50.0f;
      spawnParticle(PARTICLE_SPLASH, x, y, vx, vy, 460U, 4U);
    }
  }

  void spawnParticle(TourParticleKind kind,
                     float x,
                     float y,
                     float vx,
                     float vy,
                     uint16_t lifeMs,
                     uint8_t sizePx) {
    for (int i = 0; i < kMaxParticles; ++i) {
      if (!particles_[i].active) {
        particles_[i] = TourParticle{true, uint8_t(kind), x, y, vx, vy, lifeMs, lifeMs, sizePx};
        return;
      }
    }
  }

  void updateParticles(float dt) {
    for (int i = 0; i < kMaxParticles; ++i) {
      TourParticle& p = particles_[i];
      if (!p.active) continue;
      if (p.lifeMs <= kFixedStepMs) {
        p.active = false;
        continue;
      }
      p.lifeMs -= kFixedStepMs;
      p.x += p.vx * dt;
      p.y += p.vy * dt;
    }
  }

  void refreshTelemetry() {
    const GrandTourChapterSpec& spec = kGrandTourChapters[chapterIndex_];
    telemetry_.state = state_;
    telemetry_.terrain = static_cast<uint8_t>(spec.terrain);
    telemetry_.vehicle = static_cast<uint8_t>(spec.vehicle);
    telemetry_.chapterIndex = chapterIndex_;
    telemetry_.chapterCount = kGrandTourChapterCount;
    telemetry_.lap = spec.lap;
    telemetry_.totalLaps = kGrandTourLapCount;
    telemetry_.autoPilot = autoPilot_;
    telemetry_.autoSpeed = autoSpeed_;
    telemetry_.victory = (state_ == TOUR_STATE_VICTORY);
    telemetry_.activeTimeMs = activeTimeMs_;
    telemetry_.targetDurationMs = kGrandTourDurationMs;
    telemetry_.speedKmh = static_cast<uint32_t>(std::max(0.0f, playerSpeedKmh_ + 0.5f));
    telemetry_.targetSpeedKmh = static_cast<uint32_t>(std::max(0.0f, targetSpeedKmh_ + 0.5f));
    telemetry_.distanceMeters = static_cast<uint32_t>(std::max(0.0f, worldDistMeters_ + 0.5f));
    telemetry_.score = score_;
    telemetry_.bumps = bumps_;
    telemetry_.cleanMask = cleanMask_;
    telemetry_.overtakes = overtakes_;
    telemetry_.autoSteerAdjusts = autoSteerAdjusts_;
    telemetry_.autoSpeedAdjusts = autoSpeedAdjusts_;
    telemetry_.simTicks = simTicks_;
    telemetry_.terrainsVisitedMask = terrainsVisitedMask_;
    telemetry_.encountersSeenMask = encountersSeenMask_;
    telemetry_.boatChaptersVisited = boatChaptersVisited_;
    telemetry_.boatChaptersCompleted = boatChaptersCompleted_;
    telemetry_.terrainId = grandTourTerrainId(spec.terrain);
    telemetry_.terrainLabel = grandTourTerrainLabel(spec.terrain);
    telemetry_.chapterLabel = spec.title;
    telemetry_.vehicleId = grandTourVehicleId(spec.vehicle);
    telemetry_.stateId = grandTourStateId(state_);
  }

  uint32_t rng_ = 0x70570101u;
  uint8_t state_ = TOUR_STATE_PLAY;
  bool suspended_ = false;
  bool autoPilot_ = true;
  bool autoSpeed_ = true;

  uint32_t lastWallMs_ = 0U;
  uint32_t simAccumMs_ = 0U;
  uint32_t activeTimeMs_ = 0U;
  uint8_t chapterIndex_ = 0U;
  uint8_t prevChapterIndex_ = 0U;
  uint32_t chapterElapsedMs_ = 0U;
  uint32_t simTicks_ = 0U;
  uint32_t revision_ = 1U;

  float worldDistMeters_ = 0.0f;
  int32_t worldDistPx_ = 0;
  float nextSpawnDistM_ = 28.0f;
  float nextHazardDistM_ = 46.0f;

  float playerLaneNorm_ = 0.0f;
  float playerLatVel_ = 0.0f;
  float playerBank_ = 0.0f;
  float playerSpeedKmh_ = 122.0f;
  float targetSpeedKmh_ = 138.0f;
  float manualTargetKmh_ = 138.0f;
  uint16_t bumpCooldownMs_ = 0U;
  uint16_t wobbleTimerMs_ = 0U;
  uint16_t rampTransitionMs_ = 0U;

  uint32_t score_ = 0U;
  uint32_t bumps_ = 0U;
  uint32_t shots_ = 0, hits_ = 0;
  int shotX_ = 0, shotY_ = 0, aimX_ = -1, lastTouchX_ = -1;
  uint16_t shotMs_ = 0, overrideMs_ = 0;
  uint8_t hitMask_ = 0, camera_ = 0, era_ = 0;
  unsigned sideHits_ = 0;
  uint16_t shotPeriod_ = 0, flashMs_ = 0;
  Kit kit_ = Kit::Burst, fired_ = Kit::Burst;
  bool projectile_ = false, centered_ = false;
  float effectLane_ = 0, effectY_ = 0;
  unsigned rearHits_ = 0, shoves_ = 0, neutralClears_ = 0, toolsUsed_ = 0;
  unsigned transfers_ = 0, bullseyes_ = 0;
  float wheelLane_ = 0;
  bool shotHit_ = false, wheel_ = false;
  uint8_t cleanMask_ = 0U;
  uint32_t overtakes_ = 0U;
  uint32_t autoSteerAdjusts_ = 0U;
  uint32_t autoSpeedAdjusts_ = 0U;
  uint16_t terrainsVisitedMask_ = 0U;
  uint8_t encountersSeenMask_ = 0U;
  uint8_t boatChaptersVisited_ = 0U;
  uint8_t boatChaptersCompleted_ = 0U;
  uint8_t chapterRivalSpawnCount_ = 0U;
  float lastAutoTargetLane_ = 0.0f;
  float lastAutoTargetSpeed_ = 138.0f;

  TourEntity entities_[kMaxEntities]{};
  TourHazard hazards_[kMaxHazards]{};
  TourParticle particles_[kMaxParticles]{};
  GrandTourTelemetry telemetry_{};
};

}  // namespace ws7_suite
