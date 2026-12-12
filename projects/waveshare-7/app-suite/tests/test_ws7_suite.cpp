// SPDX-License-Identifier: MIT
#include "../firmware/Ws7AppSuite/Ws7MultiTouch.h"
#include "../firmware/Ws7AppSuite/Ws7SuiteCompositor.h"
#include "../firmware/Ws7AppSuite/Ws7SuiteMetadata.h"
#include "../firmware/Ws7AppSuite/Ws7SuiteRouter.h"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

namespace {
using namespace ws7_suite;

void* hostAlloc(size_t n) { return std::malloc(n); }
void hostFree(void* p) { std::free(p); }

void encodeGt911Point(uint8_t* dst, uint8_t trackId, uint16_t x, uint16_t y, uint16_t sz) {
  dst[0] = trackId;
  dst[1] = static_cast<uint8_t>(x & 0xFFu);
  dst[2] = static_cast<uint8_t>((x >> 8) & 0xFFu);
  dst[3] = static_cast<uint8_t>(y & 0xFFu);
  dst[4] = static_cast<uint8_t>((y >> 8) & 0xFFu);
  dst[5] = static_cast<uint8_t>(sz & 0xFFu);
  dst[6] = static_cast<uint8_t>((sz >> 8) & 0xFFu);
  dst[7] = 0U;
}

DelsartePsramBuffers buildDelsarteTestBuffers() {
  DelsartePsramBuffers out{};
  const size_t fullPx = size_t(SCREEN_W) * SCREEN_H;
  out.baseGray = new uint8_t[fullPx];
  out.provGray = new uint8_t[fullPx];
  out.dirtyGray = new uint8_t[ws7_pack::SCLERA_PIXELS];
  assert(ws7_delsarte::decodePackBits(ws7_pack::BASE_GRAY_RLE, ws7_pack::BASE_RLE_BYTES, out.baseGray, fullPx));
  assert(ws7_delsarte::decodePackBits(ws7_pack::PROV_GRAY_RLE, ws7_pack::PROV_RLE_BYTES, out.provGray, fullPx));
  for (uint8_t g = 0; g < ws7_pack::GAZE_COUNT; ++g) {
    out.anchorCrops[g] = new uint8_t[ws7_pack::SCLERA_PIXELS];
    assert(ws7_delsarte::decodePackBits(
        ws7_pack::ANCHOR_CROPS_RLE + ws7_pack::ANCHOR_RLE_OFFSETS[g],
        ws7_pack::ANCHOR_RLE_LENGTHS[g],
        out.anchorCrops[g],
        ws7_pack::SCLERA_PIXELS));
  }
  out.valid = true;
  return out;
}

void freeDelsarteTestBuffers(DelsartePsramBuffers& b) {
  delete[] b.baseGray;
  delete[] b.provGray;
  delete[] b.dirtyGray;
  for (uint8_t g = 0; g < ws7_pack::GAZE_COUNT; ++g) {
    delete[] b.anchorCrops[g];
  }
}

void testMultiTouchDecodeAndStaleExpiry() {
  uint8_t raw[16]{};
  encodeGt911Point(raw + 0, 1, 40, 360, 28);   // steerLeft rail
  encodeGt911Point(raw + 8, 2, 760, 420, 32);  // right fire rail

  int ackWrites = 0;
  uint8_t ackRegVal = 0xFFu;
  const MultiTouchFrame f = pollGt911Multi(
      [&](uint16_t reg, uint8_t* buf, size_t len) -> bool {
        if (reg == GT911_REG_STATUS && len == 1U) {
          buf[0] = 0x82U;
          return true;
        }
        if (reg == GT911_REG_POINT1 && len == 16U) {
          std::memcpy(buf, raw, 16U);
          return true;
        }
        return false;
      },
      [&](uint16_t reg, uint8_t val) -> bool {
        if (reg == GT911_REG_STATUS) {
          ackWrites++;
          ackRegVal = val;
          return true;
        }
        return false;
      });
  assert(f.status == MultiTouchStatus::Contact);
  assert(f.count == 2U);
  assert(ackWrites == 1 && ackRegVal == 0U);
  assert(f.points[0].x == 40 && f.points[0].y == 360);
  assert(f.points[1].x == 760 && f.points[1].y == 420);

  // Stale touch expiry after kTouchStaleMs
  TouchTrackerState st{};
  st.applyFrame(f, 1000U);
  assert(st.anyDown && st.count == 2U);
  st.expireIfStale(1000U + kTouchStaleMs - 1U);
  assert(st.anyDown);
  st.expireIfStale(1000U + kTouchStaleMs + 1U);
  assert(!st.anyDown && st.count == 0U && st.staleClearedCount == 1U);
}

void testRoadChaseBootPlayRailsPauseAndTelemetry() {
  auto router = std::make_unique<Ws7SuiteRouter>();
  auto scratch = std::make_unique<rlcd_suite::SuiteRenderScratch>();
  auto frame = std::make_unique<road_chase::DisplayFrame>();
  auto comp = std::make_unique<Ws7SuiteCompositor>();
  assert(scratch->ensureDitherInitialized(hostAlloc, hostFree, 0xD174u, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree));
  assert(scratch->ensureVibesInitialized(hostAlloc, hostFree, 0x561Bu, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree));

  DelsartePsramBuffers dBuf = buildDelsarteTestBuffers();
  std::vector<uint16_t> rgb565(size_t(SCREEN_W) * SCREEN_H, 0U);

  router->reset(100U, 0x70570101u);
  assert(router->activeApp() == WS7_APP_ROADCHASE);
  assert(router->isGrandTourActive());
  assert(router->grandTourTelemetry().state == TOUR_STATE_PLAY);
  assert(router->grandTourAutoPilot());
  assert(router->grandTourAutoSpeed());
  assert(!router->pickerOpen());
  assert(!router->overlayVisible());

  // Switch explicitly to Classic 640x480 RoadChase to verify legacy rail & gameplay compatibility.
  router->setRoadChaseClassicMode(100U);
  assert(!router->isGrandTourActive());
  assert(router->roadChase().game().state == road_chase::ST_PLAY);

  const float startRoadB = router->roadChase().game().pl.b;
  const uint32_t startScore = router->roadChase().game().score;

  // Steer right continuously using touch rail (x=40, y=440 -> steerRight) and pump 600ms
  MultiTouchFrame down{};
  down.status = MultiTouchStatus::Contact;
  down.count = 1U;
  down.points[0] = TouchPoint{0, 40, 440, 20};

  for (uint32_t t = 120U; t <= 720U; t += 30U) {
    router->stepTouchAndLogic(t, down, true);
    if (router->renderFrame(t, *scratch, *frame)) {
      comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
      const uint32_t h = hashRgb565Frame32(rgb565.data(), rgb565.size());
      const bool wr = router->shouldWriteFramebuffer(h, false);
      router->recordFramebufferResult(
          t + 4U, 1500U, wr ? 2500U : 0U, h,
          wr ? FrameWriteResult::Updated : FrameWriteResult::SkippedUnchanged);
    }
  }
  assert(router->railHighlight().steerRight);
  assert(router->roadChase().game().pl.b > startRoadB + 0.1f);
  assert(router->telemetry().fbUpdatesCompleted >= 10U);
  assert(router->telemetry().fbUpdateFps > 0U);
  assert(router->telemetry().lastInputToFbUpdateMs <= 30U);

  // Release touch
  MultiTouchFrame up{};
  up.status = MultiTouchStatus::NoContact;
  router->stepTouchAndLogic(740U, up, true);

  // Toggle HUD overlay ON -> physics score/position must continue without resetting!
  MultiTouchFrame hudTap{};
  hudTap.status = MultiTouchStatus::Contact;
  hudTap.count = 1U;
  hudTap.points[0] = TouchPoint{0, 760, 24, 20};
  const float bBeforeHud = router->roadChase().game().pl.b;
  router->stepTouchAndLogic(760U, hudTap, true);
  assert(router->overlayVisible());
  assert(router->roadChase().game().pl.b >= bBeforeHud - 0.15f);
  assert(router->roadChase().game().score >= startScore);
  router->stepTouchAndLogic(780U, up, true);
  // Restore HUD overlay OFF (default clean state)
  router->stepTouchAndLogic(800U, hudTap, true);
  assert(!router->overlayVisible());
  router->stepTouchAndLogic(820U, up, true);

  // Toggle Pause
  MultiTouchFrame pauseTap{};
  pauseTap.status = MultiTouchStatus::Contact;
  pauseTap.count = 1U;
  pauseTap.points[0] = TouchPoint{0, 40, 96, 20};
  router->stepTouchAndLogic(840U, pauseTap, true);
  assert(router->roadChase().game().state == road_chase::ST_PAUSE);
  router->stepTouchAndLogic(860U, up, true);

  // Resume
  router->stepTouchAndLogic(880U, pauseTap, true);
  assert(router->roadChase().game().state == road_chase::ST_PLAY);
  router->stepTouchAndLogic(900U, up, true);

  freeDelsarteTestBuffers(dBuf);
}

void testAppPickerVirtualClockFreezeAndAllFiveApps() {
  auto router = std::make_unique<Ws7SuiteRouter>();
  auto scratch = std::make_unique<rlcd_suite::SuiteRenderScratch>();
  auto frame = std::make_unique<road_chase::DisplayFrame>();
  auto comp = std::make_unique<Ws7SuiteCompositor>();
  assert(scratch->ensureDitherInitialized(hostAlloc, hostFree, 0xD174u, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree));
  assert(scratch->ensureVibesInitialized(hostAlloc, hostFree, 0x561Bu, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree));

  DelsartePsramBuffers dBuf = buildDelsarteTestBuffers();
  std::vector<uint16_t> rgb565(size_t(SCREEN_W) * SCREEN_H, 0U);

  router->reset(1000U, 0x70570101u);
  const uint32_t tourTimeBeforePicker = router->grandTourTelemetry().activeTimeMs;
  const float roadBBeforePicker = router->roadChase().game().pl.b;
  const float roadCamABeforePicker = router->roadChase().game().camA;

  // Tap APPS (x=40, y=24) to open Picker
  MultiTouchFrame tap{};
  MultiTouchFrame up{};
  up.status = MultiTouchStatus::NoContact;
  tap.status = MultiTouchStatus::Contact;
  tap.count = 1U;
  tap.points[0] = TouchPoint{0, 40, 24, 20};
  router->stepTouchAndLogic(1020U, tap, true);
  assert(router->pickerOpen());
  router->stepTouchAndLogic(1040U, up, true);

  // Advance wall clock by 5000ms while switched into Delsarte, then resume RoadChase:
  // Virtual clock freeze must keep RoadChase paused/frozen across other apps!
  tap.points[0] = TouchPoint{0, 44 + 1 * 244 + 50, 88 + 1 * 144 + 50, 20};  // Card 4 = DELSARTE
  router->stepTouchAndLogic(1060U, tap, true);
  assert(router->activeApp() == WS7_APP_DELSARTE && !router->pickerOpen());
  router->stepTouchAndLogic(1080U, up, true);

  // Verify Eyes1, Dither, Vibes also switch and compose cleanly
  const int cardCoords[kWs7AppCount][2] = {
      {44 + 0 * 244 + 60, 88 + 0 * 144 + 60},  // ROADCHASE
      {44 + 1 * 244 + 60, 88 + 0 * 144 + 60},  // EYES 1
      {44 + 2 * 244 + 60, 88 + 0 * 144 + 60},  // DITHER
      {44 + 0 * 244 + 60, 88 + 1 * 144 + 60},  // VIBES
      {44 + 1 * 244 + 60, 88 + 1 * 144 + 60},  // DELSARTE
  };
  for (size_t i = 0; i < kWs7AppCount; ++i) {
    tap.points[0] = TouchPoint{0, 40, 24, 20};  // APPS corner button
    router->stepTouchAndLogic(2000U + uint32_t(i) * 200U, tap, true);
    assert(router->pickerOpen());
    router->stepTouchAndLogic(2020U + uint32_t(i) * 200U, up, true);

    tap.points[0] = TouchPoint{0, cardCoords[i][0], cardCoords[i][1], 20};
    router->stepTouchAndLogic(2040U + uint32_t(i) * 200U, tap, true);
    assert(router->activeApp() == Ws7AppId(i));
    assert(!router->pickerOpen());
    assert(router->renderFrame(2040U + uint32_t(i) * 200U, *scratch, *frame));
    comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
    router->stepTouchAndLogic(2060U + uint32_t(i) * 200U, up, true);
  }

  // After switching through other apps and returning to RoadChase at 2040ms..3000ms,
  // virtual clock remained frozen while suspended (advancing only during the brief 2040..2200ms live RoadChase slice).
  assert(router->grandTourTelemetry().activeTimeMs <= tourTimeBeforePicker + 200U);
  assert(router->roadChase().game().pl.b == roadBBeforePicker);
  assert(router->roadChase().game().camA <= roadCamABeforePicker + 1.0f);

  freeDelsarteTestBuffers(dBuf);
}

void testHashDomainsDuplicateSkipAndFailedWriteRetry() {
  auto router = std::make_unique<Ws7SuiteRouter>();
  auto scratch = std::make_unique<rlcd_suite::SuiteRenderScratch>();
  auto frame = std::make_unique<road_chase::DisplayFrame>();
  auto comp = std::make_unique<Ws7SuiteCompositor>();
  assert(scratch->ensureDitherInitialized(hostAlloc, hostFree, 0xD174u, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree));
  assert(scratch->ensureVibesInitialized(hostAlloc, hostFree, 0x561Bu, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree));

  DelsartePsramBuffers dBuf = buildDelsarteTestBuffers();
  std::vector<uint16_t> rgb565(size_t(SCREEN_W) * SCREEN_H, 0U);
  router->reset(100U, 0x70570101u);

  auto pumpFrame = [&](uint32_t t, bool simulateFail = false) -> bool {
    const bool want = router->renderFrame(t, *scratch, *frame);
    if (!want) {
      router->recordFramebufferResult(t, 100U, 0U, 0U, FrameWriteResult::SkippedUnchanged);
      return false;
    }
    comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
    const uint32_t fbHash = hashRgb565Frame32(rgb565.data(), rgb565.size());
    if (!router->shouldWriteFramebuffer(fbHash, false)) {
      router->recordFramebufferResult(t, 300U, 0U, fbHash, FrameWriteResult::SkippedUnchanged);
      return false;
    }
    if (simulateFail) {
      router->recordFramebufferResult(t, 300U, 900U, fbHash, FrameWriteResult::WriteFailed);
      return false;
    }
    router->recordFramebufferResult(t, 300U, 2000U, fbHash, FrameWriteResult::Updated);
    return true;
  };

  // Pause RoadChase so the rendered frame is completely stationary.
  router->toggleRoadChasePause(120U);
  assert(pumpFrame(120U));
  const uint32_t updatesAtPause = router->telemetry().fbUpdatesCompleted;
  const uint32_t skipsBeforeIdle = router->telemetry().fbUpdatesSkippedUnchanged;

  // Repeated ticks while paused with zero input MUST skip panel writes and count unchanged.
  assert(!pumpFrame(140U));
  assert(!pumpFrame(160U));
  assert(router->telemetry().fbUpdatesCompleted == updatesAtPause);
  assert(router->telemetry().fbUpdatesSkippedUnchanged == skipsBeforeIdle + 2U);

  // Forced re-compose of the exact same paused final frame also skips write cleanly.
  comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
  const uint32_t pausedHash = hashRgb565Frame32(rgb565.data(), rgb565.size());
  assert(!router->shouldWriteFramebuffer(pausedHash, false));

  // HUD ON changes final RGB565 frame -> writes once; repeated tick skips.
  router->toggleOverlay();
  assert(pumpFrame(180U));
  assert(router->telemetry().fbUpdatesCompleted == updatesAtPause + 1U);
  assert(!pumpFrame(200U));

  // Simulated panel write failure on HUD OFF MUST increment fbWriteFailures (not skipped),
  // leave committed hash intact, and retry automatically on next tick.
  router->toggleOverlay();
  assert(!pumpFrame(220U, true));
  assert(router->telemetry().fbWriteFailures == 1U);
  assert(router->telemetry().fbUpdatesCompleted == updatesAtPause + 1U);
  // Next tick retries automatically even without new input!
  assert(pumpFrame(240U, false));
  assert(router->telemetry().fbUpdatesCompleted == updatesAtPause + 2U);

  // Picker & settled Delsarte must also avoid duplicate writes when stationary.
  router->openPicker(260U);
  assert(pumpFrame(260U));
  assert(!pumpFrame(280U));
  router->setActiveApp(WS7_APP_DELSARTE, 300U);
  assert(pumpFrame(300U));
  assert(!pumpFrame(320U));

  freeDelsarteTestBuffers(dBuf);
}

}  // namespace

int main() {
  testMultiTouchDecodeAndStaleExpiry();
  testRoadChaseBootPlayRailsPauseAndTelemetry();
  testAppPickerVirtualClockFreezeAndAllFiveApps();
  testHashDomainsDuplicateSkipAndFailedWriteRetry();
  std::printf("ALL_WS7_SUITE_HOST_TESTS_PASSED\n");
  return 0;
}
