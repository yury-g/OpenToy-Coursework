// SPDX-License-Identifier: MIT
#include "../firmware/Ws7AppSuite/Ws7MultiTouch.h"
#include "../firmware/Ws7AppSuite/Ws7SuiteCompositor.h"
#include "../firmware/Ws7AppSuite/Ws7SuiteMetadata.h"
#include "../firmware/Ws7AppSuite/Ws7SuiteRouter.h"

#include "../firmware/Ws7AppSuite/Ws7Dial.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <unordered_set>
#include <vector>

namespace {
using namespace ws7_suite;

MultiTouchFrame makeContact(int x, int y) {
  MultiTouchFrame f{};
  f.status = MultiTouchStatus::Contact;
  f.count = 1U;
  f.points[0] = TouchPoint{0U, x, y, 24U};
  return f;
}

MultiTouchFrame makeLift() {
  MultiTouchFrame f{};
  f.status = MultiTouchStatus::NoContact;
  f.count = 0U;
  return f;
}

void tapRect(Ws7SuiteRouter& router, const TourRect& r, uint32_t& nowMs) {
  const int cx = r.x + r.w / 2;
  const int cy = r.y + r.h / 2;
  router.stepTouchAndLogic(nowMs, makeContact(cx, cy), true);
  nowMs += 20U;
  router.stepTouchAndLogic(nowMs, makeLift(), true);
  nowMs += 20U;
}

size_t countUniqueColors(const std::vector<uint16_t>& rgb565) {
  std::unordered_set<uint16_t> colors;
  colors.reserve(256U);
  for (size_t i = 0; i < rgb565.size(); i += 7U) {
    colors.insert(rgb565[i]);
  }
  return colors.size();
}

void testFull30MinuteAutonomousGrandTourAndVisualCoverage() {
  auto router = std::make_unique<Ws7SuiteRouter>();
  auto scratch = std::make_unique<rlcd_suite::SuiteRenderScratch>();
  auto rlcdFrame = std::make_unique<road_chase::DisplayFrame>();
  auto comp = std::make_unique<Ws7SuiteCompositor>();
  DelsartePsramBuffers emptyDelsarte{};
  std::vector<uint16_t> rgb565(size_t(SCREEN_W) * SCREEN_H, 0U);

  // Fill legacy 400x300 buffer with sentinel pattern to prove Grand Tour never calls legacy renderer.
  std::memset(rlcdFrame->bytes, 0xA5, sizeof(rlcdFrame->bytes));

  router->reset(1000U, 0x70570101u);
  assert(router->activeApp() == WS7_APP_ROADCHASE);
  assert(router->isGrandTourActive());
  assert(!router->overlayVisible());
  assert(router->grandTourAutoPilot());
  assert(router->grandTourAutoSpeed());
  assert(router->grandTourTelemetry().state == TOUR_STATE_PLAY);

  // Simulate entire 1800 seconds (30 minutes) continuously with self-play ON, no seek or scripted finish.
  uint32_t nowMs = 1000U;
  const uint32_t stepMs = 100U;  // 5 fixed 20ms physics steps per call
  uint16_t renderedTerrainsMask = 0U;
  uint32_t terrainFrameHashes[kGrandTourTerrainCount]{};
  double totalComposeMs = 0.0;
  int renderedSamples = 0;
  bool sawBoatFrame = false;

  // Run up to 1805 seconds wall ceiling; tour must finish cleanly at exact 1800s.
  for (uint32_t i = 0; i <= 18050U; ++i) {
    nowMs += stepMs;
    router->stepTouchAndLogic(nowMs, makeLift(), false);
    const GrandTourTelemetry& t = router->grandTourTelemetry();

    // Capture one real native 800x480 render per newly entered terrain + victory!
    const uint16_t bit = uint16_t(1U << t.terrain);
    if ((renderedTerrainsMask & bit) == 0U && t.activeTimeMs >= (uint32_t(t.chapterIndex) * kGrandTourChapterMs + 4000U)) {
      const bool want = router->renderFrame(nowMs, *scratch, *rlcdFrame);
      assert(want);
      const auto t0 = std::chrono::steady_clock::now();
      comp->composeFullRgb565(*router, *rlcdFrame, emptyDelsarte, rgb565.data());
      const auto t1 = std::chrono::steady_clock::now();
      totalComposeMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
      renderedSamples++;

      const size_t uniqueCols = countUniqueColors(rgb565);
      assert(uniqueCols >= 18U);
      terrainFrameHashes[t.terrain] = hashRgb565Frame32(rgb565.data(), rgb565.size());
      renderedTerrainsMask = static_cast<uint16_t>(renderedTerrainsMask | bit);
      if (t.vehicle == TOUR_VEHICLE_BOAT) sawBoatFrame = true;
    }

    if (t.victory) {
      break;
    }
  }

  const GrandTourTelemetry fin = router->grandTourTelemetry();
  assert(fin.victory);
  assert(fin.state == TOUR_STATE_VICTORY);
  assert(fin.activeTimeMs == kGrandTourDurationMs);
  assert(fin.simTicks == kGrandTourDurationMs / GrandTourEngine::kFixedStepMs);
  assert(fin.terrainsVisitedMask == kGrandTourAllTerrainsMask);
  assert((fin.encountersSeenMask & kGrandTourAllRivalsMask) == kGrandTourAllRivalsMask);
  assert(fin.encountersSeenMask == kGrandTourAllEncountersMask);
  assert(fin.boatChaptersVisited >= 6U);
  assert(fin.boatChaptersCompleted >= 6U);
  assert(fin.autoSteerAdjusts >= 80U);
  assert(fin.autoSpeedAdjusts >= 40U);
  assert(fin.overtakes >= 60U);
  assert(fin.distanceMeters >= 50000U);
  assert(fin.score >= 25000U);
  assert(fin.cleanMask == 127 && fin.bumps < 60U);
  assert((router->grandTour().hitMask() & kGrandTourAllRivalsMask) == kGrandTourAllRivalsMask);
  assert(router->grandTour().shots() >= router->grandTour().hits());
  assert(router->grandTour().hits() > 0U);
  assert(renderedTerrainsMask == kGrandTourAllTerrainsMask);
  assert(sawBoatFrame);

  const auto& drive=router->grandTour();
  std::printf("TOUR tools=%u rear=%u side=%u push=%u neutral=%u ramps=%u center=%u\n",
    drive.toolsUsed(),drive.rearHits(),drive.sideHits(),drive.shoves(),drive.clearCount(),
    drive.transfers(),drive.bullseyes());
  assert(drive.transfers()==12 && drive.sideHits()>0 && drive.toolsUsed()==31 && drive.rearHits()>0);

  // Confirm all nine terrain rendered hashes are distinct from each other.
  for (uint8_t a = 0; a < kGrandTourTerrainCount; ++a) {
    assert(terrainFrameHashes[a] != 0U);
    for (uint8_t b = a + 1U; b < kGrandTourTerrainCount; ++b) {
      assert(terrainFrameHashes[a] != terrainFrameHashes[b]);
    }
  }

  // Render victory frame & verify legacy 400x300 DisplayFrame sentinel remained 100% untouched!
  assert(router->renderFrame(nowMs, *scratch, *rlcdFrame));
  comp->composeFullRgb565(*router, *rlcdFrame, emptyDelsarte, rgb565.data());
  assert(countUniqueColors(rgb565) >= 16U);
  for (size_t b = 0; b < sizeof(rlcdFrame->bytes); ++b) {
    assert(rlcdFrame->bytes[b] == 0xA5U);
  }

  // Victory screen NEW TOUR button restarts a fresh playable 30-minute run.
  tapRect(*router, tour_ui::kBtnNewTour, nowMs);
  assert(router->grandTourTelemetry().state == TOUR_STATE_PLAY);
  assert(!router->grandTourTelemetry().victory);
  assert(router->grandTourTelemetry().activeTimeMs <= 40U);

  std::printf("PASS_30MIN_AUTOPILOT ticks=%lu dist_m=%lu score=%lu overtakes=%lu bumps=%lu "
              "auto_steer=%lu auto_speed=%lu terrains=0x%02X enc=0x%02X boats=%u/%u avg_compose_ms=%.3f\n",
              static_cast<unsigned long>(fin.simTicks),
              static_cast<unsigned long>(fin.distanceMeters),
              static_cast<unsigned long>(fin.score),
              static_cast<unsigned long>(fin.overtakes),
              static_cast<unsigned long>(fin.bumps),
              static_cast<unsigned long>(fin.autoSteerAdjusts),
              static_cast<unsigned long>(fin.autoSpeedAdjusts),
              unsigned(fin.terrainsVisitedMask),
              unsigned(fin.encountersSeenMask),
              unsigned(fin.boatChaptersVisited),
              unsigned(fin.boatChaptersCompleted),
              renderedSamples > 0 ? (totalComposeMs / double(renderedSamples)) : 0.0);
}

void testFrameRateIndependenceAndUptimeWrapSafety() {
  auto runAtStep = [](uint32_t stepMs, uint32_t startWallMs) -> GrandTourTelemetry {
    auto router = std::make_unique<Ws7SuiteRouter>();
    router->reset(startWallMs, 0x12345678u);
    uint32_t nowMs = startWallMs;
    const uint32_t totalAdvanceMs = 120000U;  // 2 full minutes (crosses Highway -> River Bridge)
    uint32_t elapsed = 0U;
    while (elapsed < totalAdvanceMs) {
      const uint32_t dt = std::min(stepMs, totalAdvanceMs - elapsed);
      nowMs = static_cast<uint32_t>(nowMs + dt);  // Intentional uint32 wraparound tested
      elapsed += dt;
      router->stepTouchAndLogic(nowMs, makeLift(), false);
    }
    return router->grandTourTelemetry();
  };

  // Different real renderer rates (10ms=100Hz, 33ms=30Hz, 66ms=15Hz) + uint32_t wraparound!
  const GrandTourTelemetry t10 = runAtStep(10U, 500U);
  const GrandTourTelemetry t33 = runAtStep(33U, 500U);
  const GrandTourTelemetry t66 = runAtStep(66U, 500U);
  const GrandTourTelemetry tWrap = runAtStep(33U, 0xFFFFF800U);  // Wraps across 0xFFFFFFFF -> 0x00000000!

  assert(t10.activeTimeMs == 120000U);
  assert(t33.activeTimeMs == 120000U);
  assert(t66.activeTimeMs == 120000U);
  assert(tWrap.activeTimeMs == 120000U);
  assert(t10.simTicks == t33.simTicks);
  assert(t33.simTicks == t66.simTicks);
  assert(t33.simTicks == tWrap.simTicks);
  assert(t10.distanceMeters == t33.distanceMeters);
  assert(t33.distanceMeters == t66.distanceMeters);
  assert(t33.distanceMeters == tWrap.distanceMeters);
  assert(t10.chapterIndex == 1U && t10.terrain == TOUR_TERRAIN_RIVER_BRIDGE);
  std::printf("PASS_RATE_INDEPENDENCE_AND_WRAP dist_m=%lu ticks=%lu\n",
              static_cast<unsigned long>(tWrap.distanceMeters),
              static_cast<unsigned long>(tWrap.simTicks));
}

void testLiveTouchControlsPausePickerFreezeAndClassicSwitch() {
  auto router = std::make_unique<Ws7SuiteRouter>();
  auto scratch = std::make_unique<rlcd_suite::SuiteRenderScratch>();
  auto rlcdFrame = std::make_unique<road_chase::DisplayFrame>();
  auto comp = std::make_unique<Ws7SuiteCompositor>();
  DelsartePsramBuffers emptyDelsarte{};
  std::vector<uint16_t> rgb565(size_t(SCREEN_W) * SCREEN_H, 0U);

  uint32_t nowMs = 2000U;
  router->reset(nowMs, 0x70570101u);

  // 1. Toggle AUTO PILOT OFF -> manual steering left/right & playfield drag
  assert(router->grandTourAutoPilot());
  tapRect(*router, tour_ui::kBtnAutoPilot, nowMs);
  assert(!router->grandTourAutoPilot());

  const float laneBeforeRight = router->grandTour().playerLaneNorm();
  const int rightCx = tour_ui::kBtnSteerRight.x + tour_ui::kBtnSteerRight.w / 2;
  const int rightCy = tour_ui::kBtnSteerRight.y + tour_ui::kBtnSteerRight.h / 2;
  for (int i = 0; i < 18; ++i) {
    nowMs += 20U;
    router->stepTouchAndLogic(nowMs, makeContact(rightCx, rightCy), true);
  }
  assert(router->tourUiHighlight().steerRight);
  assert(router->grandTour().playerLaneNorm() > laneBeforeRight + 0.15f);
  nowMs += 20U;
  router->stepTouchAndLogic(nowMs, makeLift(), true);

  // Steer left via << button
  const float laneBeforeLeft = router->grandTour().playerLaneNorm();
  const int leftCx = tour_ui::kBtnSteerLeft.x + tour_ui::kBtnSteerLeft.w / 2;
  const int leftCy = tour_ui::kBtnSteerLeft.y + tour_ui::kBtnSteerLeft.h / 2;
  for (int i = 0; i < 24; ++i) {
    nowMs += 20U;
    router->stepTouchAndLogic(nowMs, makeContact(leftCx, leftCy), true);
  }
  assert(router->grandTour().playerLaneNorm() < laneBeforeLeft - 0.15f);
  nowMs += 20U;
  router->stepTouchAndLogic(nowMs, makeLift(), true);

  // Direct playfield drag toward right side (x=540, y=240)
  const float laneBeforeDrag = router->grandTour().playerLaneNorm();
  for (int i = 0; i < 20; ++i) {
    nowMs += 20U;
    router->stepTouchAndLogic(nowMs, makeContact(540, 240), true);
  }
  assert(router->grandTour().playerLaneNorm() > laneBeforeDrag + 0.15f);
  nowMs += 20U;
  router->stepTouchAndLogic(nowMs, makeLift(), true);

  // Re-enable AUTO PILOT ON
  tapRect(*router, tour_ui::kBtnAutoPilot, nowMs);
  assert(router->grandTourAutoPilot());

  // 2. Live AUTO SPEED toggle + SPD+ / SPD- adjustments
  assert(router->grandTourAutoSpeed());
  tapRect(*router, tour_ui::kBtnAutoSpeed, nowMs);
  assert(!router->grandTourAutoSpeed());

  const uint32_t targetBeforeUp = router->grandTourTelemetry().targetSpeedKmh;
  tapRect(*router, tour_ui::kBtnSpeedUp, nowMs);
  tapRect(*router, tour_ui::kBtnSpeedUp, nowMs);
  assert(router->grandTourTelemetry().targetSpeedKmh > targetBeforeUp + 10U);
  for (int i = 0; i < 40; ++i) {
    nowMs += 20U;
    router->stepTouchAndLogic(nowMs, makeLift(), false);
  }
  const uint32_t fastSpeed = router->grandTourTelemetry().speedKmh;

  tapRect(*router, tour_ui::kBtnSpeedDown, nowMs);
  tapRect(*router, tour_ui::kBtnSpeedDown, nowMs);
  tapRect(*router, tour_ui::kBtnSpeedDown, nowMs);
  tapRect(*router, tour_ui::kBtnSpeedDown, nowMs);
  for (int i = 0; i < 50; ++i) {
    nowMs += 20U;
    router->stepTouchAndLogic(nowMs, makeLift(), false);
  }
  assert(router->grandTourTelemetry().speedKmh + 20U < fastSpeed);

  // Re-enable AUTO SPEED ON
  tapRect(*router, tour_ui::kBtnAutoSpeed, nowMs);
  assert(router->grandTourAutoSpeed());

  // 3. Pause / Resume freezes activeTimeMs & skips unchanged frames
  tapRect(*router, tour_ui::kBtnPause, nowMs);
  assert(router->grandTourTelemetry().state == TOUR_STATE_PAUSED);
  const uint32_t pausedTime = router->grandTourTelemetry().activeTimeMs;
  assert(router->renderFrame(nowMs, *scratch, *rlcdFrame));
  comp->composeFullRgb565(*router, *rlcdFrame, emptyDelsarte, rgb565.data());
  const uint32_t pausedHash = hashRgb565Frame32(rgb565.data(), rgb565.size());
  router->recordFramebufferResult(nowMs, 500U, 1000U, pausedHash, FrameWriteResult::Updated);

  for (int i = 0; i < 50; ++i) {
    nowMs += 40U;
    router->stepTouchAndLogic(nowMs, makeLift(), false);
    assert(!router->renderFrame(nowMs, *scratch, *rlcdFrame));
  }
  assert(router->grandTourTelemetry().activeTimeMs == pausedTime);

  // Opt-in HUD toggle while paused updates composed RGB565 frame without changing tour clock/position!
  assert(!router->overlayVisible());
  tapRect(*router, tour_ui::kBtnHud, nowMs);
  assert(router->overlayVisible());
  assert(router->renderFrame(nowMs, *scratch, *rlcdFrame));
  comp->composeFullRgb565(*router, *rlcdFrame, emptyDelsarte, rgb565.data());
  const uint32_t hudOnHash = hashRgb565Frame32(rgb565.data(), rgb565.size());
  assert(hudOnHash != pausedHash);
  assert(router->grandTourTelemetry().activeTimeMs == pausedTime);
  tapRect(*router, tour_ui::kBtnHud, nowMs);
  assert(!router->overlayVisible());

  // Resume from Pause
  tapRect(*router, tour_ui::kBtnPause, nowMs);
  assert(router->grandTourTelemetry().state == TOUR_STATE_PLAY);
  nowMs += 100U;
  router->stepTouchAndLogic(nowMs, makeLift(), false);
  assert(router->grandTourTelemetry().activeTimeMs > pausedTime);

  // 4. Corner APPS button opens Picker and freezes tour clock across 10 seconds!
  const uint32_t prePickerTime = router->grandTourTelemetry().activeTimeMs;
  tapRect(*router, tour_ui::kBtnApps, nowMs);
  assert(router->pickerOpen());
  nowMs += 10000U;
  router->stepTouchAndLogic(nowMs, makeLift(), false);
  // Tap RESUME APP button in picker -> resumes with ZERO time leaked from the 10s picker pause!
  router->stepTouchAndLogic(nowMs, makeContact(400, 428), true);
  assert(!router->pickerOpen());
  assert(router->grandTourTelemetry().activeTimeMs == prePickerTime);
  nowMs += 20U;
  router->stepTouchAndLogic(nowMs, makeLift(), true);
  assert(router->grandTourTelemetry().activeTimeMs == prePickerTime + 20U);

  // 5. Switch to Classic RoadChase via CLSC pill and cycle back to Grand Tour cleanly
  tapRect(*router, tour_ui::kBtnClassic, nowMs);
  assert(router->roadChaseEngineMode() == RoadChaseEngineMode::Classic);
  assert(!router->isGrandTourActive());
  router->setRoadChaseGrandTourMode(nowMs);
  assert(router->isGrandTourActive());

  std::printf("PASS_CONTROLS_PAUSE_PICKER_AND_CLASSIC\n");
}

}  // namespace

static void testDialAndDrag() {
  using namespace ws7_suite;
  DialTracker d;
  uint8_t bytes[4] = {0x74,255,255,0};
  assert(!d.read(0,0x3a,bytes,3).valid);
  assert(d.read(100,0x3a,bytes,4).valid);
  bytes[1]=bytes[2]=0;
  auto cw = d.read(120,0x3a,bytes,4);
  assert(cw.valid && cw.delta==1 && !cw.click);
  bytes[1]=bytes[2]=255;
  auto ccw = d.read(140,0x3a,bytes,4);
  assert(ccw.valid && ccw.delta==-1 && !ccw.click);
  bytes[3]=1;
  assert(d.read(170,0x3a,bytes,4).click);
  assert(!d.read(260,0x3a,bytes,4).click);
  bytes[3]=7;
  assert(!d.read(290,0x3a,bytes,4).valid);
  bytes[3]=1;
  assert(!d.read(350,0x3a,bytes,4).click);
  assert(!d.read(390,0x3b,bytes,4).valid);
  bytes[0]=0x76;
  assert(!d.read(410,0x3b,bytes,4).click);
  auto r = std::make_unique<Ws7SuiteRouter>();
  r->reset(0);
  r->onDial(0,true);
  assert(r->grandTour().shots()==1 && r->grandTour().hits()==1);
  assert(!r->grandTour().entities()[1].active);
  r->onDial(-4,false);
  for (int t=20;t<=360;t+=20) r->stepTouchAndLogic(t,makeLift(),true);
  assert(r->grandTour().playerLaneNorm() < -.2f && r->grandTour().shots()==1);
  r->onDial(8,false);
  for (int t=380;t<=1100;t+=20) r->stepTouchAndLogic(t,makeLift(),true);
  assert(r->grandTour().playerLaneNorm() > .2f && r->grandTour().shots()==1);
  auto f = makeContact(162,205);
  f.count=2;
  f.points[1]=TouchPoint{1,714,274,12};
  for (int t=1120;t<=1800;t+=20) r->stepTouchAndLogic(t,f,true);
  assert(r->grandTour().playerLaneNorm()<-.2f && r->grandTour().shots()>1);
  assert(r->grandTour().hits()==1); // No rival in the second lane
  r->onDial(8,false);
  for (int t=1820;t<=2600;t+=20) r->stepTouchAndLogic(t,makeContact(162,205),true);
  assert(r->grandTour().byDial() && r->grandTour().playerLaneNorm() > .15f);
  r->stepTouchAndLogic(2620,makeContact(275,200),true);
  assert(!r->grandTour().byDial());
  r->openPicker(2640);
  const auto before = r->grandTour().shots();
  r->onDial(2,true);
  assert(r->grandTour().shots()==before);
  std::puts("PASS_DIAL_WRAP_PRESS_LOSS_AND_MULTITOUCH");
}

static void testCabAndRemix() {
  auto r=std::make_unique<Ws7SuiteRouter>();
  uint32_t now=0;
  r->reset(now);
  auto& g=r->grandTour();
  assert(!g.cab() && g.playerEra()==3 && g.sceneryEra()==3);
  tapRect(*r,tour_ui::kBtnView,now);
  assert(g.cab());
  for(int i=1;i<=5;++i) {
    tapRect(*r,tour_ui::kBtnEra,now);
    assert(g.era()==unsigned(i));
    if(i<5) assert(g.playerEra()==i-1 && g.sceneryEra()==i-1);
    else assert(g.playerEra()==3 && g.sceneryEra()==0);
    tapRect(*r,tour_ui::kBtnKit,now);
    assert(int(g.kit())==i%5);
  }
  tapRect(*r,tour_ui::kBtnView,now);
  tapRect(*r,tour_ui::kBtnEra,now);
  assert(!g.cab() && !g.era() && g.activeTimeMs()>0);
  std::puts("PASS_CAMERAS_DECADES_AND_TOOLS");
}

// These isolated fixtures edit a non-const engine through its read-only
// entity view. Keep mutation here so neither release exposes a cheat API.
static void testEquipment() {
  GrandTourEngine g;
  auto seed=[&](bool rival,float lane,float y) -> TourEntity& {
    g.reset(0);
    auto* cars=const_cast<TourEntity*>(g.entities());
    for(int i=0;i<GrandTourEngine::kMaxEntities;++i) cars[i]=TourEntity{};
    auto& a=cars[0];
    a.active=true;
    a.kind=rival?ENTITY_RIVAL_INTERCEPTOR:ENTITY_CIVILIAN_CAR;
    a.laneNorm=a.targetLaneNorm=lane;
    a.screenY=y;
    return a;
  };
  for(bool rival:{false,true}) {
    auto& a=seed(rival,0,180);
    const auto before=g.telemetry().score;
    assert(g.shoot() && !g.shoot() && !a.active);
    assert(g.telemetry().score==before+(rival?200U:0U));
    assert(g.clearCount()==unsigned(!rival) && g.hits()==unsigned(rival));
  }
  for(int k=1;k<=4;++k) {
    const bool rear=k>=3;
    auto& a=seed(true,rear?0.f:.49f,rear?418.f:160.f);
    a.tail=rear;
    for(int i=0;i<k;++i) g.cycleKit();
    assert(g.shoot());
    for(uint32_t now=20;now<=360;now+=20) g.advance(now,{});
    if(k==1) assert(g.hits()==0 && a.active);
    if(k==2) assert(g.hits()==1 && !a.active);
    if(rear) assert(g.rearHits()==1 && a.slip==(k==3?2:1));
  }
  for (bool faster:{false,true}) {
    int16_t x,hw;
    auto& a=seed(true,0,GrandTourEngine::kPlayerScreenY);
    g.roadGeometryAtScreenY(GrandTourEngine::kPlayerScreenY,x,hw);
    a.laneNorm=a.targetLaneNorm=38.f/hw;
    a.speedKmh=faster?65.f:185.f;
    g.advance(20,{});
    assert(g.sideHits()==unsigned(faster));
  }
  std::puts("PASS_GEAR_SCORE_LATERAL_SPEED");
}

int main() {
  testEquipment();
  testCabAndRemix();
  testDialAndDrag();
  testFull30MinuteAutonomousGrandTourAndVisualCoverage();
  testFrameRateIndependenceAndUptimeWrapSafety();
  testLiveTouchControlsPausePickerFreezeAndClassicSwitch();
  std::printf("ALL_WS7_GRAND_TOUR_HOST_TESTS_PASSED\n");
  return 0;
}
