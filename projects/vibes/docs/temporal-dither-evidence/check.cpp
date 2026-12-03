// SPDX-License-Identifier: MIT
// Host-only evidence harness; see README.md for fixed source, conditions and
// limitations.
#include "VibesEngine.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace vibes_app;
constexpr int W = 400, H = 300, N = W * H;
size_t diff(const std::vector<unsigned char> &a,
            const std::vector<unsigned char> &b) {
  size_t n = 0;
  for (int i = 0; i < N; ++i)
    n += a[i] != b[i];
  return n;
}
int main() {
  std::vector<unsigned char> a(N), b(N);
  size_t pausedTotal = 0;
  for (int s = 0; s < 12; ++s)
    for (int k = 0; k < 9; ++k) {
      VibesEngine e;
      assert(e.init(W, H, 0x561B3501u));
      e.selectScene(s, true, true);
      e.selectAlgorithm(dither_gallery::AlgorithmId(k));
      e.step(40);
      e.pause();
      e.renderBinary(a.data());
      for (int t = 0; t < 5; ++t) {
        e.step(40);
        e.renderBinary(b.data());
        pausedTotal += diff(a, b);
      }
    }
  std::printf("PAUSED 108 combinations x5 redraws changed_pixels=%zu\n",
              pausedTotal);
  for (int k : {1, 3, 5}) {
    VibesEngine e;
    assert(e.init(W, H, 0x561B3501u));
    e.selectScene(11, true, true);
    e.setParam(2, 1);
    e.selectAlgorithm(dither_gallery::AlgorithmId(k));
    e.play();
    e.renderBinary(a.data());
    std::vector<float> g(e.grayBuffer(), e.grayBuffer() + N);
    e.step(40);
    e.renderBinary(b.data());
    size_t gd = 0, bd[3] = {}, n[3] = {};
    for (int i = 0; i < N; ++i) {
      gd += g[i] != e.grayBuffer()[i];
      int bin = g[i] >= 192 ? 2 : g[i] >= 64 ? 1 : 0;
      n[bin]++;
      bd[bin] += a[i] != b[i];
    }
    std::printf("STATIC_LENT_MODE1 algo=%d gray_changed=%zu binary_changed=%zu "
                "dark=%zu/%zu mid=%zu/%zu light=%zu/%zu\n",
                k, gd, diff(a, b), bd[0], n[0], bd[1], n[1], bd[2], n[2]);
  }
  std::vector<float> g(N), err(3 * W);
  for (int pat = 0; pat < 2; ++pat) {
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x)
        g[y * W + x] = pat ? ((((x / 8) + (y / 8)) % 2) ? 240.f : 224.f)
                           : (255.f * x / (W - 1));
    for (int k = 0; k < 9; ++k) {
      uint32_t seed = 0x561B3501u;
      dither_gallery::applyAlgorithm(dither_gallery::AlgorithmId(k), g.data(),
                                     a.data(), W, H, seed, err.data());
      dither_gallery::applyAlgorithm(dither_gallery::AlgorithmId(k), g.data(),
                                     b.data(), W, H, seed, err.data());
      size_t advanced = diff(a, b);
      seed = 0x561B3501u;
      dither_gallery::applyAlgorithm(dither_gallery::AlgorithmId(k), g.data(),
                                     b.data(), W, H, seed, err.data());
      std::printf(
          "FIXTURE %s algo=%d same_seed_diff=%zu advancing_seed_diff=%zu\n",
          pat ? "light_checker" : "ramp", k, diff(a, b), advanced);
    }
  }
}
