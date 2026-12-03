// SPDX-License-Identifier: MIT
// Host reference parity tests against original JS (128x64) golden fixtures from jsc.
#include "../engine/DitherAlgorithms.h"
#include "../engine/DitherEffects.h"
#include "../engine/DitherEngine.h"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
using namespace dither_gallery;

uint32_t fnv1a(const uint8_t* data, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i) {
    h ^= data[i];
    h *= 16777619u;
  }
  return h;
}

struct AlgoExpected {
  AlgorithmId id;
  uint32_t hash;
};

void checkAlgHashes(const float* gray, int w, int h, const AlgoExpected* expected, size_t count, const char* label) {
  std::vector<uint8_t> out(size_t(w * h), 0);
  std::vector<float> scratch(size_t(w * 3), 0.0f);
  uint32_t rng = 0x12345678u;
  for (size_t i = 0; i < count; ++i) {
    std::fill(out.begin(), out.end(), 0);
    applyAlgorithm(expected[i].id, gray, out.data(), w, h, rng, scratch.data());
    const uint32_t got = fnv1a(out.data(), out.size());
    if (got != expected[i].hash) {
      std::fprintf(stderr, "PARITY MISMATCH [%s / %s]: got=%08x expected=%08x\n",
                   label, algorithmDescriptor(expected[i].id).idStr, got, expected[i].hash);
      assert(got == expected[i].hash);
    }
  }
}

void testOrderedQuirksAndRamp() {
  constexpr int W = 128;
  constexpr int H = 64;
  std::vector<float> gray(W * H, 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      gray[y * W + x] = float((double(y * W + x) * 255.0) / double(W * H - 1));
    }
  }
  for (int x = 0; x < W; ++x) {
    gray[x] = float(x * 2);
    gray[W + x] = float(x * 2 + 1);
  }

  // Exact golden hashes produced by jsc running reference/index.html.
  const AlgoExpected expected[8] = {
      {AlgorithmId::Bayer2, 0x185a6213u},
      {AlgorithmId::Bayer4, 0x45727b48u},
      {AlgorithmId::Bayer8, 0x2ae44335u},
      {AlgorithmId::Floyd, 0xe13d125du},
      {AlgorithmId::Atkinson, 0x6baae3b6u},
      {AlgorithmId::BlueNoise, 0x4917e326u},
      {AlgorithmId::Halftone, 0xcf8df8d4u},
      {AlgorithmId::Threshold, 0x2c74ef35u},
  };
  checkAlgHashes(gray.data(), W, H, expected, 8, "ramp-128x64");

  // Explicitly verify peculiar endpoint: gray==255 yields 0 at max matrix cell (v==mVal).
  std::vector<float> allWhite(W * H, 255.0f);
  std::vector<uint8_t> out(W * H, 0);
  std::vector<float> scratch(W * 3, 0.0f);
  uint32_t rng = 1u;
  applyAlgorithm(AlgorithmId::Bayer2, allWhite.data(), out.data(), W, H, rng, scratch.data());
  // Cell (1, 0) in bayer2 is 2 (<3 -> 1); cell (1, 1) is 1 (<3 -> 1); cell (0, 1) is 3 (==3 -> 0!).
  assert(out[0 * W + 0] == 1);  // bayer2[0][0] == 0
  assert(out[0 * W + 1] == 1);  // bayer2[0][1] == 2
  assert(out[1 * W + 0] == 0);  // bayer2[1][0] == 3 => 255/255 > 3/3 is FALSE!
  assert(out[1 * W + 1] == 1);  // bayer2[1][1] == 1

  // Verify bluenoise duplicate-4 preserved: (y=0,x=2)==4 and (y=5,x=7)==4.
  assert(kBlueNoise8[0][2] == 4);
  assert(kBlueNoise8[5][7] == 4);
}

void testEffectParity(EffectId effId, uint32_t dtMs, int frames, const AlgoExpected* expected, const char* label) {
  DitherEffectEngine eff;
  assert(eff.init(128, 64));
  eff.selectEffect(effId, true);
  for (int i = 0; i < frames; ++i) {
    eff.stepExact(dtMs);
  }
  checkAlgHashes(eff.gray(), 128, 64, expected, 8, label);
  eff.release();
}

void testDeterministicEffects128x64() {
  const AlgoExpected oceanExp[8] = {
      {AlgorithmId::Bayer2, 0xb435382au},
      {AlgorithmId::Bayer4, 0xb1373dd5u},
      {AlgorithmId::Bayer8, 0x7abca652u},
      {AlgorithmId::Floyd, 0x15686954u},
      {AlgorithmId::Atkinson, 0x76a3e63eu},
      {AlgorithmId::BlueNoise, 0x7966f159u},
      {AlgorithmId::Halftone, 0x385c9aecu},
      {AlgorithmId::Threshold, 0x5d5e3ea6u},
  };
  testEffectParity(EffectId::Ocean, 50, 10, oceanExp, "ocean-128x64");

  const AlgoExpected plasmaExp[8] = {
      {AlgorithmId::Bayer2, 0x0f978805u},
      {AlgorithmId::Bayer4, 0x06319d35u},
      {AlgorithmId::Bayer8, 0x10a3abfau},
      {AlgorithmId::Floyd, 0x32da66a1u},
      {AlgorithmId::Atkinson, 0x0d1a513cu},
      {AlgorithmId::BlueNoise, 0x002d8fcdu},
      {AlgorithmId::Halftone, 0x7a977ffcu},
      {AlgorithmId::Threshold, 0x93f4c9b7u},
  };
  testEffectParity(EffectId::Plasma, 50, 10, plasmaExp, "plasma-128x64");

  const AlgoExpected spiralExp[8] = {
      {AlgorithmId::Bayer2, 0x5b5e0816u},
      {AlgorithmId::Bayer4, 0xf90e6dd7u},
      {AlgorithmId::Bayer8, 0xb3e81e70u},
      {AlgorithmId::Floyd, 0x5759cfb0u},
      {AlgorithmId::Atkinson, 0x65341940u},
      {AlgorithmId::BlueNoise, 0x31dcfedau},
      {AlgorithmId::Halftone, 0x9072da8eu},
      {AlgorithmId::Threshold, 0x0db84e57u},
  };
  testEffectParity(EffectId::Spiral, 50, 10, spiralExp, "spiral-128x64");

  const AlgoExpected waveExp[8] = {
      {AlgorithmId::Bayer2, 0x795ce0b4u},
      {AlgorithmId::Bayer4, 0x02bf4c71u},
      {AlgorithmId::Bayer8, 0x68d5e987u},
      {AlgorithmId::Floyd, 0x39b9d199u},
      {AlgorithmId::Atkinson, 0xeac7af5du},
      {AlgorithmId::BlueNoise, 0xcc1e1937u},
      {AlgorithmId::Halftone, 0xc9b1f773u},
      {AlgorithmId::Threshold, 0x2f04819au},
  };
  testEffectParity(EffectId::Waveform, 40, 10, waveExp, "waveform-128x64");

  // Life deterministic parity (regen=0, glider + blinker)
  DitherEffectEngine life;
  assert(life.init(128, 64));
  life.selectEffect(EffectId::Life, true);
  life.setParam(1, 0);  // regen = 0
  life.clearLife();
  const int glider[5][2] = {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
  for (const auto& pt : glider) {
    life.seedLifeCell(10 + pt[0], 10 + pt[1], true);
  }
  for (int bx = 0; bx < 3; ++bx) {
    life.seedLifeCell(40 + bx, 20, true);
  }
  for (int f = 0; f < 10; ++f) {
    life.stepExact(100);
  }
  const AlgoExpected lifeExp[8] = {
      {AlgorithmId::Bayer2, 0x1670aeb1u},
      {AlgorithmId::Bayer4, 0xf8aaebc8u},
      {AlgorithmId::Bayer8, 0xf8aaebc8u},
      {AlgorithmId::Floyd, 0xff570544u},
      {AlgorithmId::Atkinson, 0xff570544u},
      {AlgorithmId::BlueNoise, 0x367be7e8u},
      {AlgorithmId::Halftone, 0xff570544u},
      {AlgorithmId::Threshold, 0xff570544u},
  };
  checkAlgHashes(life.gray(), 128, 64, lifeExp, 8, "life-128x64");
  life.release();
}

void testRandomGrayOracle() {
  constexpr int W = 128;
  constexpr int H = 64;
  uint32_t seed = 0x9E3779B9u;
  const AlgoExpected trials[5][8] = {
      {{AlgorithmId::Bayer2, 0x77fe3652u}, {AlgorithmId::Bayer4, 0x63de1ddcu},
       {AlgorithmId::Bayer8, 0x499614dcu}, {AlgorithmId::Floyd, 0x4844860au},
       {AlgorithmId::Atkinson, 0x109329b3u}, {AlgorithmId::BlueNoise, 0x4adb5872u},
       {AlgorithmId::Halftone, 0x020ef20fu}, {AlgorithmId::Threshold, 0x41adebcdu}},
      {{AlgorithmId::Bayer2, 0x4e3408a5u}, {AlgorithmId::Bayer4, 0x5d0fa54au},
       {AlgorithmId::Bayer8, 0x2b827501u}, {AlgorithmId::Floyd, 0x588215feu},
       {AlgorithmId::Atkinson, 0x9a3a9450u}, {AlgorithmId::BlueNoise, 0x707ef204u},
       {AlgorithmId::Halftone, 0x917a84a8u}, {AlgorithmId::Threshold, 0xd5e738a8u}},
      {{AlgorithmId::Bayer2, 0x942590e2u}, {AlgorithmId::Bayer4, 0xae2a3eafu},
       {AlgorithmId::Bayer8, 0xa1cce7c8u}, {AlgorithmId::Floyd, 0x14441192u},
       {AlgorithmId::Atkinson, 0xcf53a6f5u}, {AlgorithmId::BlueNoise, 0xbb7e9fa2u},
       {AlgorithmId::Halftone, 0xd6311fbcu}, {AlgorithmId::Threshold, 0x7cdc947au}},
      {{AlgorithmId::Bayer2, 0xb5a32aedu}, {AlgorithmId::Bayer4, 0xb5227464u},
       {AlgorithmId::Bayer8, 0x484ed57du}, {AlgorithmId::Floyd, 0x348ee7a0u},
       {AlgorithmId::Atkinson, 0x7ada1f59u}, {AlgorithmId::BlueNoise, 0x07363e2cu},
       {AlgorithmId::Halftone, 0x4540615au}, {AlgorithmId::Threshold, 0x5eba26c6u}},
      {{AlgorithmId::Bayer2, 0x96095cfau}, {AlgorithmId::Bayer4, 0xf69407a2u},
       {AlgorithmId::Bayer8, 0xeb87a4b3u}, {AlgorithmId::Floyd, 0xa199ac0au},
       {AlgorithmId::Atkinson, 0x267339d1u}, {AlgorithmId::BlueNoise, 0x6488d174u},
       {AlgorithmId::Halftone, 0x41a90448u}, {AlgorithmId::Threshold, 0xcc4f5a04u}},
  };
  std::vector<float> gray(W * H, 0.0f);
  for (int t = 0; t < 5; ++t) {
    for (int i = 0; i < W * H; ++i) {
      gray[i] = float(nextRand01(seed) * 255.0);
    }
    char label[32];
    std::snprintf(label, sizeof(label), "random-gray-%d", t);
    checkAlgHashes(gray.data(), W, H, trials[t], 8, label);
  }

  // 50-trial critical double-intermediate oracle (25 uniform + 25 near-128 threshold).
  const uint32_t crit[50][2] = {
      {0x3d836d17u, 0x599431eeu}, {0xa9ee4e1fu, 0xb8073c16u}, {0x5fa312b7u, 0xc3dde3f5u},
      {0x49723667u, 0xf35fb00cu}, {0xa580a96cu, 0xfa9e9c1bu}, {0xc2a240cfu, 0x4089d507u},
      {0xf9799d31u, 0xd4a2ed7du}, {0x6d2519c3u, 0x6c4b5bb9u}, {0xb1f2c70fu, 0xd1ab1b2fu},
      {0xeab04870u, 0x97cacfe6u}, {0x0cd73c1eu, 0x4a3f35e4u}, {0x25e8636bu, 0xc050ff21u},
      {0xec65a670u, 0x929fc6aau}, {0x5fe8f4aeu, 0x8fef6770u}, {0x6719d1ebu, 0xf5bcd121u},
      {0xeae37effu, 0x8043a1b0u}, {0x549c9bfdu, 0x623cefdeu}, {0x94c3f2c0u, 0x3abd1327u},
      {0xe4f966ceu, 0x3b69ae0fu}, {0xcb99b5f0u, 0x371ed9ebu}, {0x7029ff64u, 0x40c58afeu},
      {0xdb66017fu, 0x8bcabd6eu}, {0x756471c6u, 0x29d54a80u}, {0xae5ec89au, 0x49271561u},
      {0xc716e22cu, 0xc6d6b45eu}, {0x5c3a8bb1u, 0x5a759dc5u}, {0xc7e310b2u, 0x9a759dc5u},
      {0x02199693u, 0x9a759dc5u}, {0x03a39983u, 0x9a759dc5u}, {0xf10ccbe1u, 0x9a759dc5u},
      {0x12664620u, 0x5a759dc5u}, {0x151631aeu, 0x9a759dc5u}, {0x5c1d9e73u, 0x9a759dc5u},
      {0xb5be0405u, 0x5a759dc5u}, {0xef4ffc47u, 0x5a759dc5u}, {0x889609b3u, 0x9a759dc5u},
      {0x476380d5u, 0x9a759dc5u}, {0xd2ed6474u, 0x9a759dc5u}, {0xa347d8abu, 0x9a759dc5u},
      {0xf55f39d7u, 0x9a759dc5u}, {0x2ae14a53u, 0x9a759dc5u}, {0xc59e10feu, 0x9a759dc5u},
      {0x17555422u, 0x5a759dc5u}, {0x1ed953deu, 0x9a759dc5u}, {0x35492764u, 0x5a759dc5u},
      {0xd7e46b6du, 0x9a759dc5u}, {0x32226d9cu, 0x5a759dc5u}, {0x72946ff7u, 0x5a759dc5u},
      {0x4dfc4526u, 0x5a759dc5u}, {0x6aa77732u, 0x9a759dc5u},
  };
  uint32_t critSeed = 0xCAFEBABEu;
  for (int t = 0; t < 50; ++t) {
    for (int i = 0; i < W * H; ++i) {
      gray[i] = (t < 25) ? float(nextRand01(critSeed) * 255.0)
                         : float(127.0 + nextRand01(critSeed) * 2.0);
    }
    const AlgoExpected pair[2] = {
        {AlgorithmId::Floyd, crit[t][0]},
        {AlgorithmId::Atkinson, crit[t][1]},
    };
    char label[32];
    std::snprintf(label, sizeof(label), "crit-errdiff-%d", t);
    checkAlgHashes(gray.data(), W, H, pair, 2, label);
  }
}

void testSeededStochasticAndNoiseRainStars() {
  DitherEngine a, b;
  assert(a.init(128, 64, 0xCAFEBABEu));
  assert(b.init(128, 64, 0xCAFEBABEu));
  const EffectId stochEffects[3] = {EffectId::Noise, EffectId::Rain, EffectId::Stars};
  for (EffectId e : stochEffects) {
    a.selectEffect(e);
    b.selectEffect(e);
    a.selectAlgorithm(AlgorithmId::Stochastic);
    b.selectAlgorithm(AlgorithmId::Stochastic);
    std::vector<uint8_t> bufA(128 * 64, 0), bufB(128 * 64, 0);
    for (int f = 0; f < 12; ++f) {
      a.step(40);
      b.step(40);
    }
    a.renderBinary(bufA.data());
    b.renderBinary(bufB.data());
    assert(bufA == bufB);
    int ones = 0;
    for (uint8_t v : bufA) ones += (v ? 1 : 0);
    assert(ones > 0 && ones < 128 * 64);
  }
  a.release();
  b.release();
}

}  // namespace

int main() {
  testOrderedQuirksAndRamp();
  testDeterministicEffects128x64();
  testRandomGrayOracle();
  testSeededStochasticAndNoiseRainStars();
  std::printf("PASS all 128x64 JS reference parity, random-gray oracle, and seeded stochastic checks\n");
  return 0;
}
