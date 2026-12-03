// SPDX-License-Identifier: MIT
// Standalone separate-binary dumper for exact baseline vs current fidelity comparison.
// Compile two independent executables (avoiding ODR conflicts):
//   clang++ -std=c++14 -O3 -I/tmp/baseline_e91c7a7 ... -o /tmp/dump_baseline
//   clang++ -std=c++14 -O3 -Iprojects/dither-gallery/engine ... -o /tmp/dump_current
#include "DitherEngine.h"
#include "VibesEngine.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
using namespace dither_gallery;

void writeBlob(FILE* f, const char* name, int w, int h, const float* gray, const uint8_t* bin) {
  const uint32_t nameLen = uint32_t(std::strlen(name));
  const uint32_t wu = uint32_t(w), hu = uint32_t(h);
  std::fwrite(&nameLen, 4, 1, f);
  std::fwrite(name, 1, nameLen, f);
  std::fwrite(&wu, 4, 1, f);
  std::fwrite(&hu, 4, 1, f);
  const size_t n = size_t(w) * size_t(h);
  std::fwrite(gray, sizeof(float), n, f);
  std::fwrite(bin, 1, n, f);
}

void dumpGalleryCase(FILE* f,
                     const char* name,
                     int w,
                     int h,
                     EffectId eff,
                     AlgorithmId alg,
                     float zoom,
                     int p0,
                     int p1,
                     int p2,
                     int steps,
                     uint32_t dtMs) {
  DitherEngine eng;
  if (!eng.init(w, h, 0xD174E201u)) return;
  eng.selectEffect(eff, true);
  if (p0 >= 0) eng.setParam(0, p0);
  if (p1 >= 0) eng.setParam(1, p1);
  if (p2 >= 0) eng.setParam(2, p2);
  eng.selectAlgorithm(alg);
  eng.setZoom(zoom);
  for (int i = 0; i < steps; ++i) {
    eng.step(dtMs);
  }
  std::vector<uint8_t> bin(size_t(w) * size_t(h), 0u);
  eng.renderBinary(bin.data());
  const float* gray = (zoom > 1.0001f) ? eng.zoomGrayScratch() : eng.effects().gray();
  writeBlob(f, name, w, h, gray, bin.data());
}

void dumpVibesCase(FILE* f,
                   const char* name,
                   size_t sceneIdx,
                   AlgorithmId alg,
                   int steps,
                   uint32_t dtMs) {
  DitherEngine gallery;
  vibes_app::VibesEngine vibes;
  if (!gallery.init(kWidth, kHeight, 0xD174E201u)) return;
  if (!vibes.init(kWidth, kHeight, 0x561B3501u, DitherEffectEngine::defaultAlloc,
                  DitherEffectEngine::defaultFree, nullptr, nullptr, &gallery)) {
    return;
  }
  vibes.selectScene(sceneIdx, true, true);
  vibes.selectAlgorithm(alg);
  vibes.play();
  for (int i = 0; i < steps; ++i) {
    vibes.step(dtMs);
  }
  std::vector<uint8_t> bin(size_t(kWidth) * size_t(kHeight), 0u);
  vibes.renderBinary(bin.data());
  const float* gray = vibes.grayBuffer();
  writeBlob(f, name, kWidth, kHeight, gray, bin.data());
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return 2;
  FILE* f = std::fopen(argv[1], "wb");
  if (!f) return 3;

  // Fixed-phase default & stepped Gallery cases across prioritized scenes/algos/zooms:
  dumpGalleryCase(f, "plasma_bayer4_1x_t0", 400, 300, EffectId::Plasma, AlgorithmId::Bayer4, 1.0f, -1, -1, -1, 0, 40);
  dumpGalleryCase(f, "plasma_bayer4_1x_t400", 400, 300, EffectId::Plasma, AlgorithmId::Bayer4, 1.0f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "plasma_bayer4_1x_t5000", 400, 300, EffectId::Plasma, AlgorithmId::Bayer4, 1.0f, -1, -1, -1, 125, 40);
  dumpGalleryCase(f, "plasma_bayer4_4x_t400", 400, 300, EffectId::Plasma, AlgorithmId::Bayer4, 4.0f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "plasma_floyd_1x_t400", 400, 300, EffectId::Plasma, AlgorithmId::Floyd, 1.0f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "plasma_bayer4_ext_minscale", 400, 300, EffectId::Plasma, AlgorithmId::Bayer4, 1.0f, 1, 1, -1, 20, 40);
  dumpGalleryCase(f, "plasma_bayer4_ext_maxscale", 400, 300, EffectId::Plasma, AlgorithmId::Bayer4, 1.0f, 20, 40, -1, 20, 40);
  dumpGalleryCase(f, "plasma_floyd_ext_maxscale", 400, 300, EffectId::Plasma, AlgorithmId::Floyd, 2.5f, 20, 40, -1, 20, 40);

  dumpGalleryCase(f, "spiral_bayer4_1x_t0", 400, 300, EffectId::Spiral, AlgorithmId::Bayer4, 1.0f, -1, -1, -1, 0, 40);
  dumpGalleryCase(f, "spiral_bayer4_1x_t400", 400, 300, EffectId::Spiral, AlgorithmId::Bayer4, 1.0f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "spiral_bayer4_1x_t5000", 400, 300, EffectId::Spiral, AlgorithmId::Bayer4, 1.0f, -1, -1, -1, 125, 40);
  dumpGalleryCase(f, "spiral_floyd_1x_t400", 400, 300, EffectId::Spiral, AlgorithmId::Floyd, 1.0f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "spiral_bayer4_25x_t400", 400, 300, EffectId::Spiral, AlgorithmId::Bayer4, 2.5f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "spiral_bayer4_ext_t10_w1", 400, 300, EffectId::Spiral, AlgorithmId::Bayer4, 1.0f, 15, 10, 1, 20, 40);
  dumpGalleryCase(f, "spiral_floyd_ext_t10_w1", 400, 300, EffectId::Spiral, AlgorithmId::Floyd, 1.0f, 15, 10, 1, 20, 40);

  dumpGalleryCase(f, "ocean_bayer4_1x_t400", 400, 300, EffectId::Ocean, AlgorithmId::Bayer4, 1.0f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "noise_floyd_1x_t400", 400, 300, EffectId::Noise, AlgorithmId::Floyd, 1.0f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "rain_bayer8_1x_t400", 400, 300, EffectId::Rain, AlgorithmId::Bayer8, 1.0f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "stars_atkinson_1x_t400", 400, 300, EffectId::Stars, AlgorithmId::Atkinson, 1.0f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "plasma_small_64x64_25x", 64, 64, EffectId::Plasma, AlgorithmId::Floyd, 2.5f, -1, -1, -1, 10, 40);
  dumpGalleryCase(f, "plasma_128x64_parity", 128, 64, EffectId::Plasma, AlgorithmId::Floyd, 1.0f, -1, -1, -1, 10, 40);

  dumpVibesCase(f, "vibes_plasma_bayer4_t400", 1u, AlgorithmId::Bayer4, 10, 40);
  dumpVibesCase(f, "vibes_spiral_bayer4_t400", 5u, AlgorithmId::Bayer4, 10, 40);
  dumpVibesCase(f, "vibes_lissajous_floyd_t400", 10u, AlgorithmId::Floyd, 10, 40);
  dumpVibesCase(f, "vibes_moire_bayer4_t400", 8u, AlgorithmId::Bayer4, 10, 40);
  dumpVibesCase(f, "vibes_wave_floyd_t400", 9u, AlgorithmId::Floyd, 10, 40);

  std::fclose(f);
  return 0;
}
