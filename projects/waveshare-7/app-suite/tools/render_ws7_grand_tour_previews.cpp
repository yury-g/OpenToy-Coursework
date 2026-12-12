// SPDX-License-Identifier: MIT
// Renders native 800x480 RGB565 PPM previews of RoadChase Grand Tour chapters (car + boat + victory + HUD).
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

void writePpmFromRgb565(const std::string& path, const uint16_t* px) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) {
    std::fprintf(stderr, "Failed to open %s\n", path.c_str());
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
  auto rlcdFrame = std::make_unique<road_chase::DisplayFrame>();
  auto comp = std::make_unique<Ws7SuiteCompositor>();
  DelsartePsramBuffers emptyDelsarte{};
  std::vector<uint16_t> rgb565(size_t(SCREEN_W) * SCREEN_H, 0U);

  uint32_t nowMs = 0U;
  router->reset(nowMs, 0x70570101u);

  MultiTouchFrame lift{};
  lift.status = MultiTouchStatus::NoContact;

  // Optional highlight reel. Run one continuous tour, select short shots
  // at 80 ms intervals and change only the temporary camera for two shots.
  if (argc==3 && std::string(argv[2])=="--reel") {
    struct Take { uint32_t at; int count; bool flip; };
    constexpr Take takes[] = {
      {6080,26,true}, {8160,25,false}, {147600,60,false},
      {455200,22,false}, {608000,25,false}, {984000,25,false},
      {1656000,24,false}, {1798000,41,false}
    };
    int frame=0;
    for (const auto& take:takes) for(int i=0;i<take.count;++i) {
      const uint32_t mark=take.at+80U*i;
      while(nowMs<mark) {
        nowMs+=std::min<uint32_t>(80U,mark-nowMs);
        router->stepTouchAndLogic(nowMs,lift,false);
      }
      auto& engine=router->grandTour();
      const auto keep=engine;
      if(take.flip) engine.cycleView();
      router->renderFrame(nowMs,*scratch,*rlcdFrame);
      comp->composeFullRgb565(*router,*rlcdFrame,emptyDelsarte,rgb565.data());
      engine=keep;
      char file[32];
      std::snprintf(file,sizeof(file),"/frame-%04d.ppm",frame++);
      writePpmFromRgb565(outDir+file,rgb565.data());
    }
    std::printf("Frames %d at 12.5 fps\n",frame);
    return router->grandTourTelemetry().victory ? 0 : 4;
  }

  uint16_t capturedMask = 0U;
  bool capturedHud = false;
  bool capturedVictory = false;

  for (uint32_t step = 0; step <= 18050U; ++step) {
    nowMs += 100U;
    router->stepTouchAndLogic(nowMs, lift, false);
    const GrandTourTelemetry& t = router->grandTourTelemetry();
    const uint16_t bit = uint16_t(1U << t.terrain);

    // Capture each of the 9 terrains ~8 seconds into its chapter so curves, traffic & landmarks are rich.
    if ((capturedMask & bit) == 0U && t.activeTimeMs >= (uint32_t(t.chapterIndex) * kGrandTourChapterMs + 8000U)) {
      router->renderFrame(nowMs, *scratch, *rlcdFrame);
      comp->composeFullRgb565(*router, *rlcdFrame, emptyDelsarte, rgb565.data());
      writePpmFromRgb565(outDir + "/gt-" + std::string(t.terrainId) + ".ppm", rgb565.data());
      capturedMask = static_cast<uint16_t>(capturedMask | bit);

      if (!capturedHud && t.terrain == TOUR_TERRAIN_HIGHWAY) {
        router->toggleOverlay();
        router->renderFrame(nowMs, *scratch, *rlcdFrame);
        comp->composeFullRgb565(*router, *rlcdFrame, emptyDelsarte, rgb565.data());
        writePpmFromRgb565(outDir + "/gt-highway-hud.ppm", rgb565.data());
        router->toggleOverlay();
        auto& g=router->grandTour();
        auto save=[&](const char* tag) {
          router->renderFrame(nowMs,*scratch,*rlcdFrame);
          comp->composeFullRgb565(*router,*rlcdFrame,emptyDelsarte,rgb565.data());
          writePpmFromRgb565(outDir+"/gt-"+tag+".ppm",rgb565.data());
        };
        auto prior=g;
        g.cycleView(); save("cab");
        for(int i=0;i<5;++i) g.cycleEra();
        save("remix"); g.cycleView(); save("mix-chase");
        g=prior;
        capturedHud = true;
      }
    }

    if (t.victory && !capturedVictory) {
      router->renderFrame(nowMs, *scratch, *rlcdFrame);
      comp->composeFullRgb565(*router, *rlcdFrame, emptyDelsarte, rgb565.data());
      writePpmFromRgb565(outDir + "/gt-victory.ppm", rgb565.data());
      capturedVictory = true;
      break;
    }
  }

  std::printf("GENERATED_GRAND_TOUR_PREVIEWS terrains=0x%02X hud=%d victory=%d\n",
              unsigned(capturedMask), capturedHud ? 1 : 0, capturedVictory ? 1 : 0);
  return (capturedMask == kGrandTourAllTerrainsMask && capturedVictory) ? 0 : 3;
}
