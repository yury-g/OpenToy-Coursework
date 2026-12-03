// SPDX-License-Identifier: MIT
// Reproducible host stage benchmark (gray, zoom, dither, pack) for Dither Gallery & Vibes.
// Build with ordinary speed optimization (-O3, NO -ffast-math):
//   clang++ -std=c++14 -O3 -Wall -Wextra -Werror projects/dither-gallery/tools/dither_perf_bench.cpp -o /tmp/dither_perf_bench
#include "../engine/DitherEngine.h"
#include "../engine/DitherGalleryUI.h"
#include "../../vibes/engine/VibesEngine.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
using namespace dither_gallery;

uint32_t hostMicros(void*) {
  using Clock = std::chrono::steady_clock;
  static const Clock::time_point kEpoch = Clock::now();
  const auto us = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - kEpoch).count();
  return uint32_t(us);
}

struct StageStats {
  double grayUs = 0.0;
  double zoomUs = 0.0;
  double ditherUs = 0.0;
  double packUs = 0.0;
  double totalUs = 0.0;
  uint64_t sink = 0u;
};

template <typename T>
double medianVec(std::vector<T> v) {
  if (v.empty()) return 0.0;
  std::sort(v.begin(), v.end());
  const size_t n = v.size();
  return (n & 1u) ? double(v[n / 2u]) : 0.5 * (double(v[n / 2u - 1u]) + double(v[n / 2u]));
}

inline void packToFrameAndU8g2(const uint8_t* bin01, DisplayFrame& frame, uint8_t* u8g2Buf, size_t u8g2Len) {
  for (int y = 0; y < kHeight; ++y) {
    const uint8_t* sRow = bin01 + size_t(y) * size_t(kWidth);
    uint8_t* dstRow = frame.bytes + size_t(y) * DisplayFrame::kBytesPerRow;
    for (size_t bx = 0; bx < DisplayFrame::kBytesPerRow; ++bx) {
      const uint8_t* s = sRow + bx * 8u;
      dstRow[bx] = uint8_t(((s[0] != 0) << 0) | ((s[1] != 0) << 1) | ((s[2] != 0) << 2) |
                           ((s[3] != 0) << 3) | ((s[4] != 0) << 4) | ((s[5] != 0) << 5) |
                           ((s[6] != 0) << 6) | ((s[7] != 0) << 7));
    }
  }
  packToU8g2R1(frame, u8g2Buf, u8g2Len);
}

StageStats benchGallery(EffectId eff,
                        AlgorithmId alg,
                        float zoom,
                        const int params[3],
                        int warmupFrames,
                        int trials,
                        int framesPerTrial) {
  DitherEngine eng;
  if (!eng.init(kWidth, kHeight, 0xD174E201u)) return {};
  eng.setClockCallback(hostMicros, nullptr);
  eng.selectEffect(eff, true);
  if (params) {
    for (uint8_t i = 0; i < 3; ++i) {
      if (params[i] >= 0) eng.setParam(i, params[i]);
    }
  }
  eng.selectAlgorithm(alg);
  eng.setZoom(zoom);

  std::vector<uint8_t> bin(size_t(kWidth) * size_t(kHeight), 0u);
  DisplayFrame frame{};
  std::vector<uint8_t> u8g2(size_t(kSt7305BufferBytes), 0u);
  for (int i = 0; i < warmupFrames; ++i) {
    eng.beginFrameTimings();
    eng.step(40u);
    eng.renderBinary(bin.data());
    packToFrameAndU8g2(bin.data(), frame, u8g2.data(), u8g2.size());
  }

  std::vector<double> graySamples, zoomSamples, dithSamples, packSamples, totalSamples;
  uint64_t sink = 0u;
  for (int tr = 0; tr < trials; ++tr) {
    uint64_t sumGray = 0, sumZoom = 0, sumDith = 0, sumPack = 0, sumTot = 0;
    for (int f = 0; f < framesPerTrial; ++f) {
      eng.beginFrameTimings();
      const auto t0 = std::chrono::steady_clock::now();
      eng.step(40u);
      eng.renderBinary(bin.data());
      const uint32_t tp0 = hostMicros(nullptr);
      packToFrameAndU8g2(bin.data(), frame, u8g2.data(), u8g2.size());
      const uint32_t packUs = uint32_t(hostMicros(nullptr) - tp0);
      const auto t1 = std::chrono::steady_clock::now();
      const auto& tm = eng.lastTimingsUs();
      sumGray += tm.grayUs;
      sumZoom += tm.zoomUs;
      sumDith += tm.ditherUs;
      sumPack += packUs;
      sumTot += uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count());
      sink = (sink * 1315423911ULL) ^ uint64_t(frame.fnv1aHash()) ^ u8g2[f & 127u];
    }
    const double invN = 1.0 / double(framesPerTrial);
    graySamples.push_back(double(sumGray) * invN);
    zoomSamples.push_back(double(sumZoom) * invN);
    dithSamples.push_back(double(sumDith) * invN);
    packSamples.push_back(double(sumPack) * invN);
    totalSamples.push_back(double(sumTot) * invN);
  }
  StageStats out{};
  out.grayUs = medianVec(graySamples);
  out.zoomUs = medianVec(zoomSamples);
  out.ditherUs = medianVec(dithSamples);
  out.packUs = medianVec(packSamples);
  out.totalUs = medianVec(totalSamples);
  out.sink = sink;
  return out;
}

StageStats benchVibes(size_t sceneIdx,
                      AlgorithmId alg,
                      int warmupFrames,
                      int trials,
                      int framesPerTrial) {
  DitherEngine gallery;
  vibes_app::VibesEngine vibes;
  if (!gallery.init(kWidth, kHeight, 0xD174E201u)) return {};
  if (!vibes.init(kWidth, kHeight, 0x561B3501u, DitherEffectEngine::defaultAlloc,
                  DitherEffectEngine::defaultFree, nullptr, nullptr, &gallery)) {
    return {};
  }
  gallery.setClockCallback(hostMicros, nullptr);
  vibes.setClockCallback(hostMicros, nullptr);
  vibes.selectScene(sceneIdx, true, true);
  vibes.selectAlgorithm(alg);
  vibes.play();

  std::vector<uint8_t> bin(size_t(kWidth) * size_t(kHeight), 0u);
  DisplayFrame frame{};
  std::vector<uint8_t> u8g2(size_t(kSt7305BufferBytes), 0u);
  for (int i = 0; i < warmupFrames; ++i) {
    gallery.beginFrameTimings();
    vibes.beginFrameTimings();
    vibes.step(40u);
    vibes.renderBinary(bin.data());
    packToFrameAndU8g2(bin.data(), frame, u8g2.data(), u8g2.size());
  }

  std::vector<double> graySamples, zoomSamples, dithSamples, packSamples, totalSamples;
  uint64_t sink = 0u;
  for (int tr = 0; tr < trials; ++tr) {
    uint64_t sumGray = 0, sumZoom = 0, sumDith = 0, sumPack = 0, sumTot = 0;
    for (int f = 0; f < framesPerTrial; ++f) {
      gallery.beginFrameTimings();
      vibes.beginFrameTimings();
      const auto t0 = std::chrono::steady_clock::now();
      vibes.step(40u);
      vibes.renderBinary(bin.data());
      const uint32_t tp0 = hostMicros(nullptr);
      packToFrameAndU8g2(bin.data(), frame, u8g2.data(), u8g2.size());
      const uint32_t packUs = uint32_t(hostMicros(nullptr) - tp0);
      const auto t1 = std::chrono::steady_clock::now();
      const auto& tm = (sceneIdx < vibes_app::VibesEngine::kGallerySceneCount)
                           ? gallery.lastTimingsUs()
                           : vibes.lastTimingsUs();
      sumGray += tm.grayUs;
      sumZoom += tm.zoomUs;
      sumDith += tm.ditherUs;
      sumPack += packUs;
      sumTot += uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count());
      sink = (sink * 1315423911ULL) ^ uint64_t(frame.fnv1aHash()) ^ u8g2[f & 127u];
    }
    const double invN = 1.0 / double(framesPerTrial);
    graySamples.push_back(double(sumGray) * invN);
    zoomSamples.push_back(double(sumZoom) * invN);
    dithSamples.push_back(double(sumDith) * invN);
    packSamples.push_back(double(sumPack) * invN);
    totalSamples.push_back(double(sumTot) * invN);
  }
  StageStats out{};
  out.grayUs = medianVec(graySamples);
  out.zoomUs = medianVec(zoomSamples);
  out.ditherUs = medianVec(dithSamples);
  out.packUs = medianVec(packSamples);
  out.totalUs = medianVec(totalSamples);
  out.sink = sink;
  return out;
}

void printRow(const char* name, const StageStats& s) {
  std::printf("%-30s gray=%7.1f zoom=%7.1f dith=%7.1f pack=%7.1f total=%7.1f sink=%016llx\n",
              name, s.grayUs, s.zoomUs, s.ditherUs, s.packUs, s.totalUs,
              static_cast<unsigned long long>(s.sink));
}

}  // namespace

int main(int argc, char** argv) {
  const int trials = (argc > 1) ? std::max(3, std::atoi(argv[1])) : 15;
  const int frames = (argc > 2) ? std::max(5, std::atoi(argv[2])) : 40;
  const int defP[3] = {-1, -1, -1};
  const int plasmaExtP[3] = {20, 40, -1};
  const int spiralExtP[3] = {15, 10, 1};

  std::printf("# Dither+Vibes Host Benchmark (400x300, warmup=15, trials=%d, frames/trial=%d, us/frame medians)\n",
              trials, frames);
  // Prioritized 6 cases (<12 FPS on target 0.2.6 / 0.2.9):
  printRow("gallery-plasma-bayer4-1x", benchGallery(EffectId::Plasma, AlgorithmId::Bayer4, 1.0f, defP, 15, trials, frames));
  printRow("gallery-plasma-bayer4-4x", benchGallery(EffectId::Plasma, AlgorithmId::Bayer4, 4.0f, defP, 15, trials, frames));
  printRow("gallery-plasma-floyd-1x", benchGallery(EffectId::Plasma, AlgorithmId::Floyd, 1.0f, defP, 15, trials, frames));
  printRow("vibes-plasma-bayer4", benchVibes(1u, AlgorithmId::Bayer4, 15, trials, frames));
  printRow("vibes-spiral-bayer4", benchVibes(5u, AlgorithmId::Bayer4, 15, trials, frames));
  printRow("vibes-lissajous-floyd", benchVibes(10u, AlgorithmId::Floyd, 15, trials, frames));

  // Representative/extreme sweep:
  printRow("gallery-spiral-bayer4-1x", benchGallery(EffectId::Spiral, AlgorithmId::Bayer4, 1.0f, defP, 15, trials, frames));
  printRow("gallery-spiral-bayer4-2.5x", benchGallery(EffectId::Spiral, AlgorithmId::Bayer4, 2.5f, defP, 15, trials, frames));
  printRow("gallery-plasma-bayer4-ext", benchGallery(EffectId::Plasma, AlgorithmId::Bayer4, 1.0f, plasmaExtP, 15, trials, frames));
  printRow("gallery-spiral-bayer4-ext", benchGallery(EffectId::Spiral, AlgorithmId::Bayer4, 1.0f, spiralExtP, 15, trials, frames));
  printRow("gallery-plasma-bayer8-1x", benchGallery(EffectId::Plasma, AlgorithmId::Bayer8, 1.0f, defP, 15, trials, frames));
  printRow("gallery-plasma-atkinson-1x", benchGallery(EffectId::Plasma, AlgorithmId::Atkinson, 1.0f, defP, 15, trials, frames));
  printRow("gallery-plasma-stoch-1x", benchGallery(EffectId::Plasma, AlgorithmId::Stochastic, 1.0f, defP, 15, trials, frames));
  printRow("gallery-ocean-bayer4-1x", benchGallery(EffectId::Ocean, AlgorithmId::Bayer4, 1.0f, defP, 15, trials, frames));
  printRow("gallery-noise-bayer4-1x", benchGallery(EffectId::Noise, AlgorithmId::Bayer4, 1.0f, defP, 15, trials, frames));
  printRow("gallery-stars-bayer4-1x", benchGallery(EffectId::Stars, AlgorithmId::Bayer4, 1.0f, defP, 15, trials, frames));
  return 0;
}
