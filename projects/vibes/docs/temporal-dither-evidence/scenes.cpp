// SPDX-License-Identifier: MIT
// Host-only evidence harness; see README.md for fixed source, conditions and
// limitations.
#include "VibesEngine.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
constexpr int W = 400, H = 300, N = W * H;
int main(int argc, char **argv) {
  assert(argc == 2);
  std::puts("scene,algorithm,transitions,mean_changed,mean_dark_fraction,mean_"
            "mid_fraction,mean_light_fraction,tile_min_fraction,tile_max_"
            "fraction,tile_fraction_above_10pct,paused_changed");
  for (int scene : {1, 8, 9})
    for (int k : {1, 3, 5, 8}) {
      vibes_app::VibesEngine e;
      assert(e.init(W, H, 0x561B3501u));
      e.selectScene(scene, true, true);
      e.selectAlgorithm(dither_gallery::AlgorithmId(k));
      e.play();
      std::vector<uint8_t> b(N), prevB(N), delta(N);
      std::vector<float> prevG(N);
      size_t changed = 0, tiles[48] = {}, binN[3] = {}, binDiff[3] = {};
      e.renderBinary(prevB.data());
      std::copy(e.grayBuffer(), e.grayBuffer() + N, prevG.begin());
      for (int frame = 1; frame <= 24; ++frame) {
        e.step(40);
        e.renderBinary(b.data());
        for (int y = 0; y < H; ++y)
          for (int x = 0; x < W; ++x) {
            int i = y * W + x;
            bool d = b[i] != prevB[i];
            changed += d;
            tiles[(y / 50) * 8 + x / 50] += d;
            float avg = .5f * (prevG[i] + e.grayBuffer()[i]);
            int bin = avg < 64 ? 0 : avg < 192 ? 1 : 2;
            binN[bin]++;
            binDiff[bin] += d;
            delta[i] = d;
          }
        if (frame == 12) {
          std::string name = std::string(argv[1]) + "/scene" +
                             std::to_string(scene) + "-algo" +
                             std::to_string(k) + ".raw";
          FILE *f = std::fopen(name.c_str(), "wb");
          assert(f);
          std::fwrite(prevB.data(), 1, N, f);
          std::fwrite(b.data(), 1, N, f);
          std::fwrite(delta.data(), 1, N, f);
          std::fclose(f);
        }
        prevB = b;
        std::copy(e.grayBuffer(), e.grayBuffer() + N, prevG.begin());
      }
      e.pause();
      size_t paused = 0;
      for (int t = 0; t < 5; ++t) {
        e.step(40);
        e.renderBinary(b.data());
        for (int i = 0; i < N; ++i)
          paused += b[i] != prevB[i];
      }
      auto mm = std::minmax_element(tiles, tiles + 48);
      int active = 0;
      for (size_t n : tiles)
        active += n > 24 * 2500 * .1;
      std::printf("%d,%d,24,%.3f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%zu\n", scene, k,
                  changed / 24.,
                  double(binDiff[0]) / std::max(size_t(1), binN[0]),
                  double(binDiff[1]) / std::max(size_t(1), binN[1]),
                  double(binDiff[2]) / std::max(size_t(1), binN[2]),
                  *mm.first / (24. * 2500), *mm.second / (24. * 2500),
                  active / 48., paused);
    }
}
