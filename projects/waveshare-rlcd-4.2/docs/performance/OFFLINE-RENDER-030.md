# Offline Rendering Optimization Report (`perf/rlcd-offline-render-030`)

Relative offline host study targeting the six continuously animated configurations below 12 content updates/s in [the RLCD rendering performance record](../RENDER-PERFORMANCE.md), [the `34a19ea-O3` summary](34a19ea-o3-summary.json), and [`057a8a2-O3` phase medians](../accessories/057a8a2-o3-summary.json) (baseline `e91c7a7`, installed `057a8a2-O3` unchanged). **All numbers below are relative host simulation (`-O3`, no `-ffast-math`), not ESP32-S3 hardware measurements; the exact `f1ad40e-O3` candidate compiled for ESP32-S3, while live hardware qualification remains pending. Independent core review accepts the source as an experimental candidate; the exact-core browser rebuild passed all 108 scene/dither combinations, controls, credits, mobile layout and reduced-motion checks. Reviewed generated assets are integrated.**

## Saved Target Stage Baseline (`34a19ea-O3` / `057a8a2-O3`)

| Configuration | Saved hardware cadence | `gray_us` | `zoom_us` | `dith_us` | `pack_us` | `spi_us` | `ren_us` |
|---|---:|---:|---:|---:|---:|---:|---:|
| `gallery-plasma-bayer4-1x` (`34a19ea-O3`) | 10.83 content/s | 59,691 | 0 | 16,226 | 8,602 | 6,378 | 84,020 |
| `gallery-plasma-bayer4-1x` (`057a8a2-O3`) | 10.62 content/s | 60,747.5 | 0 | 16,355 | 8,863 | 6,454 | 85,312.5 |
| `gallery-plasma-bayer4-4x` (`34a19ea-O3`) | 8.96 content/s | 59,785 | 19,151 | 15,806 | 8,623 | 6,389 | 102,718 |
| `gallery-plasma-floyd-1x` (`34a19ea-O3`) | 9.30 content/s | 59,803 | 0 | 30,901 | 8,567 | 6,380 | 98,722 |
| `vibes-plasma-bayer4` (`34a19ea-O3`) | 10.85 content/s | 59,840.5 | 0 | 16,190 | 8,301.5 | 6,384.5 | 83,717 |
| `vibes-spiral-bayer4` (`34a19ea-O3`) | 11.49 content/s | 54,096.5 | 0 | 16,839.5 | 8,304.5 | 6,388.5 | 78,673.5 |
| `vibes-lissajous-floyd` (`34a19ea-O3`) | 10.43 content/s | 49,054 | 0 | 31,547 | 8,158 | 6,398 | 88,123.5 |

`gray_us` dominates `Plasma` and `Spiral` (~69–71% of render time), while `Floyd` doubles `dith_us` vs `Bayer4` (~31.5 ms vs ~16 ms, pulling `Vibes Lissajous Floyd` below 12 FPS despite meeting 12.40 FPS under `Bayer4`), and `4x` centered zoom adds `zoom_us = 19,151 us`.

## Bounded Modifications (`dither-gallery/engine/` only)

1. **`10.22` fixed-point phase caching & pre-diff interleaved LUT for native `Plasma` and `Spiral`** ([`DitherEffects.h`](../../../dither-gallery/engine/DitherEffects.h), [`DitherAlgorithms.h`](../../../dither-gallery/engine/DitherAlgorithms.h)):
   - Eliminated per-pixel `fastSinCycWithLut` (`std::isfinite`, magnitude range branch, `int32_t` truncation + sign adjust, `floor`, `* 1024`, float-to-int wrap, difference subtraction) from the 120,000-pixel `Plasma` `v4` and `Spiral` loops.
   - `ensurePlasmaPhaseCache(scaleParam)` and `ensureSpiralBaseCache(turnsParam, widthParam)` precompute `double`-precision wrapped `10.22` phases in existing `stateBuf_` (zero extra PSRAM bytes).
   - `init()` appends 2,048 floats (`8,192` bytes) of interleaved `[sin(i), (sin(i+1) - sin(i)) / 2^22]` pairs inside the existing `sinLutBuf_` allocation (preserving exact allocation count: `7` small / `4` bulk), accessed via `fastSinFp10_22()`.
   - Pre-scaled `vx`, `vy + 4`, `sax`, `cax` once per row/column in `Plasma` and folded final scaling into FMA. Preserves `128x64` JS parity path untouched.
2. **Bit-exact native dither & zoom kernel tightening** ([`DitherAlgorithms.h`](../../../dither-gallery/engine/DitherAlgorithms.h), [`DitherEngine.h`](../../../dither-gallery/engine/DitherEngine.h)):
   - Replaced native `Floyd` (`!atkinson && width >= 2`) 3-row SRAM copy + multi-load/store loop in `errDiffImplFast` with a single-row in-place buffer plus rolling registers (`curR0`, `r1Prev`, `r1Curr`) reading `gray` row `y + 1` once sequentially — preserving bit-identical FMA order (`0/120000` diffs vs baseline across test/adversarial floats and `Lissajous`).
   - Unrolled `orderedDitherImplFast` by tile dimension (`2`, `4`, `8`) with threshold row values hoisted into FPU locals (tail loop preserved for non-multiple widths).
   - Updated vertical interpolation in `sampleCenteredViewport` to `memcpy` exact rows (`fy == 0`) and `4x`-unrolled `std::fmaf`.

## Reproducible Host Benchmark (`-O3`, no `-ffast-math`, 400×300, warmup 15, 15 trials × 40 frames)

Generated with [`dither_perf_bench.cpp`](../../../dither-gallery/tools/dither_perf_bench.cpp) comparing pinned baseline `e91c7a7` against current source (`us/frame` medians):

| Configuration | Baseline `gray` | Current `gray` | Baseline `dith` | Current `dith` | Baseline `total` | Current `total` | Speedup |
|---|---:|---:|---:|---:|---:|---:|---:|
| `gallery-plasma-bayer4-1x` | 202.6 | 72.0 | 31.4 | 8.9 | 247.4 | 94.4 | 2.62× |
| `gallery-plasma-bayer4-4x` | 204.4 | 70.2 | 31.6 | 8.7 | 265.2 | 108.4 | 2.45× |
| `gallery-plasma-floyd-1x` | 196.0 | 68.2 | 389.2 | 271.6 | 597.8 | 354.4 | 1.69× |
| `vibes-plasma-bayer4` | 202.1 | 71.2 | 31.0 | 8.8 | 246.9 | 93.9 | 2.63× |
| `vibes-spiral-bayer4` | 175.9 | 46.0 | 31.3 | 8.6 | 221.0 | 67.5 | 3.27× |
| `vibes-lissajous-floyd` | 304.6 | 303.6 | 389.1 | 267.9 | 704.4 | 583.6 | 1.21× |
| `gallery-spiral-bayer4-2.5x` | 173.4 | 46.4 | 31.3 | 8.8 | 239.6 | 90.6 | 2.64× |
| `gallery-plasma-bayer8-1x` | 205.2 | 71.0 | 31.9 | 18.0 | 250.5 | 102.3 | 2.45× |
| `gallery-ocean-bayer4-1x` | 10.7 | 10.4 | 31.2 | 8.2 | 54.8 | 30.8 | 1.78× |
| `gallery-noise-bayer4-1x` | 267.1 | 267.9 | 30.7 | 8.3 | 310.4 | 289.1 | 1.07× |

*Note:* Host unified-memory CPU benchmarks do not measure ESP32-S3 Octal-SPI PSRAM cache latency (`zoom_us` write+readback of 480 KB, SPI transfer, or FreeRTOS scheduling); target `-O3` measurement remains required.

An independent rerun of the six prioritized cases measured 1.17–3.23× relative host speedups. Variation includes concurrent host workload; no target-speed extrapolation is justified. The longer benchmark stream produces different Plasma/Spiral Bayer hashes, so the selected fixed-frame equality below must not be read as universal bit-exactness. Lissajous Floyd retained the identical output sink.

## Output Fidelity (Separate-Binary Comparison vs `e91c7a7`)

Measured with [`dither_fidelity_dump.cpp`](../../../dither-gallery/tools/dither_fidelity_dump.cpp) built separately against `e91c7a7` and current source:
- **Exact (`0.000000` gray delta, `0` binary pixel diffs):** All `128×64` JS parity tests, `Ocean`, `Noise`, `Rain`, `Stars`, `Vibes Lissajous Floyd`, `Vibes Moire Bayer4`, `Vibes Wave Floyd`.
- **`Plasma` & `Spiral` (`10.22` fixed-point vs `float` LUT phase):** In the selected short-phase snapshots: default, `t = 0/400/5000 ms`, `1x/2.5x/4x` zoom, extreme effective `scale=1`/`30` (the fixture request of 40 is clamped by the public API), extreme `turns=10, width=1`, and `64×64`:
  - Max grayscale difference: **`0.001328` / 255** (`Plasma t=5000`); **`0.000183` / 255** at `t=400`; `0` pixels `> 0.01`.
  - Binary diff under `Bayer4`: **`0/120,000` (`0.00%`)** across all tested `Plasma` and `Spiral` configurations.
  - Binary diff under `Floyd` (error-diffusion tie propagation): `14,995/120,000` (`12.50%`, mean tone delta `-0.000025`) on `Plasma 1x t=400`, `11,180/120,000` (`9.32%`, `+0.000017`) on `Plasma 2.5x scale=30` (requested 40, clamped), `8,323/120,000` (`6.94%`, `+0.000042`) on `Spiral 1x t=400`, `0/120,000` on `Spiral ext turns=10,width=1`.

The small global white-pixel fraction differences above do not establish local tone, geometry, temporal stability or optical equivalence. Independent core review accepts this as an experimental candidate; diffusion output is explicitly not bit-exact.

## Independent extended core comparison

[Portable harnesses, pinned-source reproduction, full metrics and native comparison panels](offline-030-review/README.md).

Separate `-O3` ASan/UBSan executables match exactly for 6,552 algorithm inputs (all nine kernels, including Floyd boundary, fractional and out-of-range inputs) and 3,640 zoom cases across small, odd and native dimensions. These isolate kernel and sampling changes from scene-generation differences.

Analytic phase jumps to 60 seconds and one hour broaden the Plasma differences; these are not elapsed-time soak tests. At the one-hour phase, the tested maximum-parameter / 2.5× case differs by up to 4.609 grayscale levels out of 255 and 0.4983% of Bayer pixels; the default case reaches 2.372 levels and 0.2858%. Floyd can redistribute 44–47% of dots in the extended cases. Similar local tone and adjacent-frame turnover do not establish identical optical appearance.

Across 144 paired native frames (six scene/parameter cases, phase jumps to 0/60 seconds/one hour, then eight 40 ms steps), the inspected broad geometry and tone remain recognizable. Excluding the reproduced baseline sine-boundary outlier described below, the maximum 10×10-cell white-fraction difference was seven percentage points; the maximum difference in adjacent-frame Floyd turnover was under 0.72 percentage points. Cross-version pixels still differed by up to 47.25%. These are bounded digital comparisons, not perceptual or optical equivalence. Fresh-engine/cache comparisons passed 288 cases and six dimension reinitializations, along with static, ownership, counter and hidden-HUD gauge checks.

An outlier in negative-speed Spiral is a pre-existing baseline defect: `fastSinCycWithLut(-1e-9f)` can round the fractional phase to one, wrap its table index to zero, but retain an interpolation fraction of 1024. It returns about 6.283 instead of a near-zero sine. The candidate's new fixed-point Spiral path avoids that helper, but other callers still use it. This is a documented follow-up, not a claim that the shared helper has been repaired. Broad numerical differences from that baseline defect must be distinguished from introduced regressions.

## Memory Effects & Host Verification

- **Memory footprint (`400×300`):** Bulk/PSRAM allocations unchanged (`4` allocations, `1,560,000` bytes). Small/internal SRAM allocations preserve count (`7` calls) and increase by `+8,192` bytes (`39,100` -> `47,292` bytes) for interleaved `sinStepLut_`. Zero per-frame heap allocations.
- **Checks run after final edit:**
  - Dither Gallery `check.py` (live `jsc` `128×64` golden check, `ASan/UBSan` `dither_engine_test`, `dither_parity_test`, `dither_ui_test`, self-test, manifest): **PASS**.
  - Vibes engine/UI/native WASM bridge under ASan/UBSan, browser clock/static/gauge checks and all 108 browser combinations: **PASS** after independent rebuild. Initial stale-WASM checks correctly failed before regeneration; they were not waived. Two Emscripten 7.0.1 rebuilds produced identical generated bytes. WASM SHA-256: `8c0d1b12db9973bbac70de6169f08852f3898a38e819d03e4b2776a8e0c6a003`.
  - Waveshare RLCD `check.py` (Suite, Accessories, RoadChase, Animatronic Eyes, manifest): **PASS**.


## Reproduce the offline benchmark

From the repository root, use a C++14 compiler and ordinary `-O3`. On macOS select the installed Command Line Tools with `DEVELOPER_DIR` and `SDKROOT` first. This builds separate executables so baseline and candidate symbols cannot coalesce. The benchmark runs 15 warmup frames, then reports the median of 15 trial averages (40 frames each); the fixed 40 ms simulation step is not measured device frame cadence. `total` includes scene, zoom, dither and host packing, without display transfers, overlays, input polling or scheduling. The output hash is consumed outside the timed section. The new utility is copied unchanged into the archived baseline.

```sh
baseline_dir=$(mktemp -d)
git archive e91c7a7a262dcde19dbe084f5cb2e7f20a1f89c4 projects/dither-gallery projects/vibes | tar -x -C "$baseline_dir"
cp projects/dither-gallery/tools/dither_perf_bench.cpp "$baseline_dir/projects/dither-gallery/tools/"
c++ -std=c++14 -O3 -Wall -Wextra -Werror "$baseline_dir/projects/dither-gallery/tools/dither_perf_bench.cpp" -o "$baseline_dir/base-bench"
c++ -std=c++14 -O3 -Wall -Wextra -Werror projects/dither-gallery/tools/dither_perf_bench.cpp -o "$baseline_dir/candidate-bench"
"$baseline_dir/base-bench" 15 40
"$baseline_dir/candidate-bench" 15 40
```

For separate-binary fixed-phase captures, compile the same `dither_fidelity_dump.cpp` twice with the respective Gallery and Vibes engine include directories, then run each executable with its output filename. Each record stores native-endian `uint32` name length, name bytes, `uint32` width/height, `float32` grayscale pixels, then one byte per binary pixel. These are host comparison fixtures, not a portable content-pack format.

## Target compilation, without installation

The immutable `f1ad40ea3075422ef1fd461d0beb2c568f25e050` source archive compiled with the existing suite build tool and `--revision f1ad40e-O3 --opt O3`. Compiler report: 758,682 bytes program storage, 100,580 bytes static globals. Dynamic scratch is additional; the new 8 KiB allocation must be checked against actual runtime internal-memory headroom before installation. Firmware images and full build logs remain private. No device enumeration, serial access, sensor/motor operation or flashing was performed in this round. Installed Suite 0.2.9 remains unchanged.
