// SPDX-License-Identifier: MIT
// Same touch router, simulation and 800 x 480 compositor used by the ESP32.
#include <emscripten.h>
#include "../firmware/Ws7AppSuite/Ws7SuiteCompositor.h"
#include <cstdlib>

namespace {
using namespace ws7_suite;
Ws7SuiteRouter router;
rlcd_suite::SuiteRenderScratch scratch;
road_chase::DisplayFrame frame;
Ws7SuiteCompositor compositor;
DelsartePsramBuffers dBuf;
uint16_t image[SCREEN_W * SCREEN_H];
uint32_t rgba[SCREEN_W * SCREEN_H];
bool initialized;
void* hostAlloc(size_t n) { return std::malloc(n); }
void hostFree(void* p) { std::free(p); }
}  // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE int ws_init() {
  if (initialized) return 0;
  if (!scratch.ensureDitherInitialized(hostAlloc, hostFree, 0xD174E201u, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree) ||
      !scratch.ensureVibesInitialized(hostAlloc, hostFree, 0x561B3501u, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree)) {
    return 3;
  }

  const size_t fullPx = size_t(SCREEN_W) * SCREEN_H;
  dBuf.baseGray = new uint8_t[fullPx];
  dBuf.provGray = new uint8_t[fullPx];
  dBuf.dirtyGray = new uint8_t[ws7_pack::SCLERA_PIXELS];
  ws7_delsarte::decodePackBits(ws7_pack::BASE_GRAY_RLE, ws7_pack::BASE_RLE_BYTES, dBuf.baseGray, fullPx);
  ws7_delsarte::decodePackBits(ws7_pack::PROV_GRAY_RLE, ws7_pack::PROV_RLE_BYTES, dBuf.provGray, fullPx);
  for (uint8_t g = 0; g < ws7_pack::GAZE_COUNT; ++g) {
    dBuf.anchorCrops[g] = new uint8_t[ws7_pack::SCLERA_PIXELS];
    ws7_delsarte::decodePackBits(
        ws7_pack::ANCHOR_CROPS_RLE + ws7_pack::ANCHOR_RLE_OFFSETS[g],
        ws7_pack::ANCHOR_RLE_LENGTHS[g],
        dBuf.anchorCrops[g],
        ws7_pack::SCLERA_PIXELS);
  }
  dBuf.valid = true;

  router.reset(0U, 0x70570101u);
  initialized = true;
  return 0;
}

// One output per animation tick. Pointer events may arrive between ticks.
EMSCRIPTEN_KEEPALIVE void ws_input(uint32_t now, int x, int y, int x2, int y2) {
  MultiTouchFrame f{};
  f.status = MultiTouchStatus::NoContact;
  if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) {
    f.status = MultiTouchStatus::Contact;
    f.points[f.count++] = TouchPoint{0U, x, y, 20U};
    if (x2 >= 0 && x2 < SCREEN_W && y2 >= 0 && y2 < SCREEN_H)
      f.points[f.count++] = TouchPoint{1U, x2, y2, 20U};
  }
  router.stepTouchAndLogic(now, f, true);
}

EMSCRIPTEN_KEEPALIVE void ws_dial(int delta, int clicked) {
  if (router.dialEnabled()) router.onDial(delta, clicked!=0);
}
EMSCRIPTEN_KEEPALIVE const uint32_t* ws_draw(uint32_t now) {
  if (router.dialEnabled() && router.tourUiHighlight().dialState==1) router.setDialConnected(true);
  if (!router.renderFrame(now, scratch, frame)) return nullptr;
  compositor.composeFullRgb565(router, frame, dBuf, image);
  for (size_t i=0; i<SCREEN_W*SCREEN_H; ++i) {
    const uint16_t px = image[i];
    const uint32_t r = px >> 11, g = (px >> 5) & 63, b = px & 31;
    rgba[i] = ((r << 3) | (r >> 2)) | (((g << 2) | (g >> 4)) << 8) |
              (((b << 3) | (b >> 2)) << 16) | 0xff000000U;
  }
  router.recordFramebufferResult(now, 0, 0, hashRgb565Frame32(image, SCREEN_W * SCREEN_H), FrameWriteResult::Updated);
  return rgba;
}

EMSCRIPTEN_KEEPALIVE void ws_select(uint32_t now, int app) {
  if (app < 0 || app >= int(kWs7AppCount)) return;
  router.setActiveApp(Ws7AppId(app), now);
  if (app == 0) router.setRoadChaseGrandTourMode(now);
}
// Browser-only route sampler. Run all preceding physics with both assists
// enabled. No elapsed time, score or victory state is injected.
EMSCRIPTEN_KEEPALIVE void ws_visit(uint32_t now, int idx) {
  if (idx < 0 || idx >= int(kGrandTourChapterCount)) return;
  ws_select(now, 0);
  uint32_t clock = now - uint32_t(idx)*kGrandTourChapterMs;
  router.restartGrandTour(clock);
  for (; clock != now; ) {
    clock += std::min<uint32_t>(200, now - clock);
    router.grandTour().advance(clock, {});
  }
  router.markDirty();
}
EMSCRIPTEN_KEEPALIVE unsigned ws_stat(int id) {
  const auto& t = router.grandTourTelemetry();
  switch (id) {
    case 0: return router.pickerOpen() ? 5 : (router.activeApp() == WS7_APP_ROADCHASE &&
        !router.isGrandTourModeSelected() ? 6 : int(router.activeApp()));
    case 1: return t.activeTimeMs;
    case 2: return t.chapterIndex;
    case 3: return t.state;
    case 4: return t.autoPilot;
    case 5: return t.autoSpeed;
    case 6: return t.speedKmh;
    case 7: return t.overtakes;
    case 8: return t.bumps;
    case 9: return t.score;
    case 10: return t.encountersSeenMask;
    case 11: return t.terrainsVisitedMask;
    case 12: return t.boatChaptersCompleted;
    case 13: return t.cleanMask;
    case 14: return router.dialEnabled();
    case 15: return router.grandTour().shots();
    case 16: return router.grandTour().hits();
    case 17: return router.grandTour().hitMask();
    case 18: return router.grandTour().playerScreenX();
    default: return 0;
  }
}
EMSCRIPTEN_KEEPALIVE const char* ws_stage(int idx) {
  return idx >= 0 && idx < kGrandTourChapterCount ? kGrandTourChapters[idx].title : "";
}
EMSCRIPTEN_KEEPALIVE bool ws_water(int idx) {
  return idx >= 0 && idx < kGrandTourChapterCount && kGrandTourChapters[idx].vehicle == TOUR_VEHICLE_BOAT;
}
}  // extern "C"
