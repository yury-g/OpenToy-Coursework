// SPDX-License-Identifier: MIT
// Host-only evidence harness; see README.md for fixed source, conditions and
// limitations.
#include "DitherAlgorithms.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>
constexpr int W = 400, H = 300, N = W * H;
int main() {
  std::puts("pattern,algorithm,seed_policy,frames,mean_gray_changed,mean_"
            "binary_changed,mean_binary_changes_where_gray_unchanged");
  for (int pattern = 0; pattern < 2; ++pattern)
    for (int k : {1, 3, 4, 5, 6, 8})
      for (int fixed = 0; fixed < 2; ++fixed) {
        std::vector<float> g(N), prevG(N), err(3 * W);
        std::vector<uint8_t> b(N), prevB(N);
        uint32_t rng = 0x561B3501u;
        size_t gc = 0, bc = 0, stable = 0;
        for (int frame = 0; frame <= 24; ++frame) {
          for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
              int p = (x + frame) % 128;
              float v = 255.f * (p < 64 ? p : 127 - p) / 63.f;
              g[y * W + x] = pattern ? (v >= 127.5f ? 255.f : 0.f) : v;
            }
          if (fixed)
            rng = 0x561B3501u;
          dither_gallery::applyAlgorithm(dither_gallery::AlgorithmId(k),
                                         g.data(), b.data(), W, H, rng,
                                         err.data());
          if (frame)
            for (int i = 0; i < N; ++i) {
              bool gd = g[i] != prevG[i], bd = b[i] != prevB[i];
              gc += gd;
              bc += bd;
              stable += bd && !gd;
            }
          prevG = g;
          prevB = b;
        }
        std::printf("%s,%d,%s,24,%.2f,%.2f,%.2f\n",
                    pattern ? "two_color" : "gradient", k,
                    fixed ? "fixed_per_frame" : "continuous", gc / 24.,
                    bc / 24., stable / 24.);
      }
}
