// SPDX-License-Identifier: MIT
#include "../firmware/Ws7AppSuite/Ws7MultiTouch.h"
#include "../firmware/Ws7AppSuite/Ws7SuiteCompositor.h"
#include "../firmware/Ws7AppSuite/Ws7SuiteMetadata.h"
#include "../firmware/Ws7AppSuite/Ws7SuiteRouter.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace ws7_suite;

void* hostAlloc(size_t n) { return std::malloc(n); }
void hostFree(void* p) { std::free(p); }

void writePpmFromRgb565(const std::string& path, const uint16_t* px) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) {
    std::fprintf(stderr, "Failed to open %s for writing\n", path.c_str());
    std::exit(2);
  }
  std::fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  std::vector<uint8_t> row(size_t(SCREEN_W) * 3U);
  for (int y = 0; y < SCREEN_H; ++y) {
    const uint16_t* src = px + size_t(y) * SCREEN_W;
    for (int x = 0; x < SCREEN_W; ++x) {
      const uint16_t c = src[x];
      const uint8_t r5 = static_cast<uint8_t>((c >> 11U) & 0x1FU);
      const uint8_t g6 = static_cast<uint8_t>((c >> 5U) & 0x3FU);
      const uint8_t b5 = static_cast<uint8_t>(c & 0x1FU);
      row[size_t(x) * 3U + 0U] = static_cast<uint8_t>((r5 << 3U) | (r5 >> 2U));
      row[size_t(x) * 3U + 1U] = static_cast<uint8_t>((g6 << 2U) | (g6 >> 4U));
      row[size_t(x) * 3U + 2U] = static_cast<uint8_t>((b5 << 3U) | (b5 >> 2U));
    }
    std::fwrite(row.data(), 1U, row.size(), f);
  }
  std::fclose(f);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "Usage: %s <out_ppm_dir>\n", argv[0]);
    return 1;
  }
  const std::string outDir(argv[1]);

  auto router = std::make_unique<Ws7SuiteRouter>();
  auto scratch = std::make_unique<rlcd_suite::SuiteRenderScratch>();
  auto frame = std::make_unique<road_chase::DisplayFrame>();
  auto comp = std::make_unique<Ws7SuiteCompositor>();
  if (!scratch->ensureDitherInitialized(hostAlloc, hostFree, 0xD174u, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree) ||
      !scratch->ensureVibesInitialized(hostAlloc, hostFree, 0x561Bu, nullptr, nullptr, nullptr, nullptr, hostAlloc, hostFree)) {
    return 3;
  }

  DelsartePsramBuffers dBuf{};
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

  std::vector<uint16_t> rgb565(fullPx, 0U);
  router->reset(0U, 0x70570101u);

  // 1. Retain the Classic view alongside the separate Grand Tour captures.
  router->setRoadChaseClassicMode(0U);
  MultiTouchFrame steerRight{};
  steerRight.status = MultiTouchStatus::Contact;
  steerRight.count = 1U;
  steerRight.points[0] = TouchPoint{0, 40, 440, 22};
  for (uint32_t t = 16U; t <= 1200U; t += 16U) {
    router->stepTouchAndLogic(t, steerRight, (t < 320U));
    router->renderFrame(t, *scratch, *frame);
    comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
    const uint32_t fbHash = hashRgb565Frame32(rgb565.data(), rgb565.size());
    router->recordFramebufferResult(t + 2U, 1200U, 2100U, fbHash, FrameWriteResult::Updated);
  }
  writePpmFromRgb565(outDir + "/ws7-suite-roadchase.ppm", rgb565.data());

  // 2. Discoverable App Picker screenshot
  router->openPicker(1220U);
  router->renderFrame(1220U, *scratch, *frame);
  comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
  writePpmFromRgb565(outDir + "/ws7-suite-picker.ppm", rgb565.data());

  // 3. Eyes 1
  router->setActiveApp(WS7_APP_EYES1, 1300U);
  router->renderFrame(1450U, *scratch, *frame);
  comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
  writePpmFromRgb565(outDir + "/ws7-suite-eyes1.ppm", rgb565.data());

  // 4. Dither Gallery
  router->setActiveApp(WS7_APP_DITHER, 1500U);
  router->renderFrame(1650U, *scratch, *frame);
  comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
  writePpmFromRgb565(outDir + "/ws7-suite-dither.ppm", rgb565.data());

  // 5. Vibes
  router->setActiveApp(WS7_APP_VIBES, 1700U);
  router->renderFrame(1900U, *scratch, *frame);
  comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
  writePpmFromRgb565(outDir + "/ws7-suite-vibes.ppm", rgb565.data());

  // 6. Delsarte Giant Eye
  router->setActiveApp(WS7_APP_DELSARTE, 2000U);
  router->renderFrame(2000U, *scratch, *frame);
  comp->composeFullRgb565(*router, *frame, dBuf, rgb565.data());
  writePpmFromRgb565(outDir + "/ws7-suite-delsarte.ppm", rgb565.data());

  delete[] dBuf.baseGray;
  delete[] dBuf.provGray;
  delete[] dBuf.dirtyGray;
  for (uint8_t g = 0; g < ws7_pack::GAZE_COUNT; ++g) delete[] dBuf.anchorCrops[g];
  std::printf("GENERATED_6_PPM_PREVIEWS\n");
  return 0;
}
