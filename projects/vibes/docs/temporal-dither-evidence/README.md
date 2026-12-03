# Moving gradients and temporal dithering

This December 3, 2026 host comparison tests why moving gradients can change many more monochrome pixels than flat two-color patterns. It follows an observation that gradients looked more prone to flicker on the RLCD; brightness alone did not consistently explain the artifact. **These results measure digital pixel changes, not physical flicker, visible FPS or display latency.** No hardware was accessed.

The historical source is [`e60b53d`](https://github.com/yury-g/OpenToy-Coursework/commit/e60b53d59dddd6660aed1e6ca72f64e68f8a17a6), before the pending static-lenticular correction. The harness uses its original algorithms, including advancing stochastic randomness. It changes no production code or artwork. See [device performance work](https://github.com/yury-g/OpenToy-Coursework/pull/22) for device measurements and acceptance limits.

## Matched scene results

At native 400×300, each scene uses default parameters, seed `0x561B3501`, no overlays and 24 adjacent transitions at fixed **40 ms simulation steps**. Geometry and phase are identical across algorithms for a given scene. The step is an input to the simulation, **not a measured 25 FPS capability**.

Mean changed pixels per transition, as a percentage of the 120,000-pixel canvas:

| Study | Bayer4 | Floyd–Steinberg | Stochastic | Threshold |
|---|---:|---:|---:|---:|
| Plasma | 23.82% | 52.36% | 52.25% | 60.90% |
| Moiré | 2.45% | 17.86% | 21.95% | 2.48% |
| Wave interference | 8.83% | 38.25% | 39.19% | 15.26% |

For Moiré, the changes under Floyd and stochastic dithering are spread across all 48 sampled 50×50 tiles: mean per-tile turnover ranges are 16.91–19.09% and 21.10–23.02%, versus Bayer4's 2.31–2.60%. Wave shows a similar difference. Plasma's threshold result is a counterexample to any claim that threshold always changes fewer pixels. These observations do not justify removing gray or dithering globally.

![Host Moiré comparison: before, after, and XOR; four algorithm rows, each cell native 400×300](moire-before-after-xor.svg)

The panel shows steps 11→12. White in the XOR column means a changed pixel; it is not a brightness map. Open the image at native size to avoid scaled-image aliasing. A single pair illustrates the pattern; the table averages all 24 transitions.

## Stability and synthetic controls

All **108 scene/algorithm combinations × five paused redraws** have zero changed pixels. Repeating fixed-seed ramp and light-checker inputs also produces identical output for all nine kernels. This establishes paused software stability in these cases, not optical stability of a panel repeatedly receiving the same bytes.

A translating triangular gradient and its two-color thresholded counterpart use the same one-pixel phase step. Gradient turnover averages 1.47% for Bayer4, 35.43% for Floyd, 31.05% for Atkinson and 33.04% for stochastic; the two-color control averages about 1.5–1.6%. Resetting the stochastic seed on each frame lowers gradient turnover to 1.56%. That reset is a **diagnostic condition only**, not a proposed global change to intentional stochastic behavior. The synthetic control necessarily changes tone representation; the matched scene table above retains the same grayscale image across algorithms.

A separate defect remains **unresolved in the tested `e60b53d` source**: lenticular mode 1 (static print preparation), while playing, leaves grayscale unchanged across 40 ms but stochastic re-dithering changes **30,927/120,000 pixels** in the sampled pair. Bayer4 and Floyd remain identical; pausing stabilizes stochastic output too. In [`VibesEngine.h` at this revision](https://github.com/yury-g/OpenToy-Coursework/blob/e60b53d59dddd6660aed1e6ca72f64e68f8a17a6/projects/vibes/engine/VibesEngine.h), `evaluateCustomScene()` increments the content epoch unconditionally and `renderBinary()` re-dithers on the new epoch. This is a reproducible static-mode problem, not a diagnosis of the broader physical artifact. Intentional Noise, randomize and moving stochastic studies must remain distinct from that correction.

## Reproduce without changing the checkout

Requires Python 3, Git and a C++14 compiler supporting AddressSanitizer/UndefinedBehaviorSanitizer. The script extracts **seven headers from the exact historical commit** into temporary storage; it does not use whichever engine is currently checked out. If that commit is absent, first fetch it from this public repository:

```sh
git fetch origin e60b53d59dddd6660aed1e6ca72f64e68f8a17a6
python3 projects/vibes/docs/temporal-dither-evidence/reproduce.py \
  --output ../temporal-dither-output
```

The output directory must be empty. Set `CXX` to select another compiler or supply SDK flags. On macOS with Command Line Tools:

```sh
export DEVELOPER_DIR=/Library/Developer/CommandLineTools
CXX="clang++ -isysroot $(xcrun --show-sdk-path)" \
  python3 projects/vibes/docs/temporal-dither-evidence/reproduce.py \
  --output ../temporal-dither-output
```

All three harnesses were freshly run with ASan/UBSan; their outputs reproduced the committed result files exactly on the recorded compiler. A different compiler/architecture may change floating-point rounding or diffusion results; inspect new output rather than silently replacing the historical evidence.

- [`scenes.cpp`](scenes.cpp) / [`scenes.csv`](scenes.csv): matched scenes, gray-band conditional turnover, tile distribution and paused stability. Algorithm IDs: Bayer4=1, Floyd=3, Stochastic=5, Threshold=8. Gray bands use mean pre/post gray: dark <64, middle 64..<192, light ≥192.
- [`check.cpp`](check.cpp) / [`results.txt`](results.txt): all paused combinations, repeated fixed inputs and the static-lenticular defect.
- [`motion.cpp`](motion.cpp) / [`motion.csv`](motion.csv): synthetic gradient/two-color controls; additional IDs Atkinson=4 and BlueNoise=6.
- [`provenance.json`](provenance.json): exact source/header hashes, compiler and flags. The script also regenerates the labeled SVG and raw comparison frames outside Git.

The harnesses, report and generated figure are MIT-licensed OpenToy material. Original scene, technique and algorithm credits remain in the [shared catalog](../../../../library/visual-techniques/catalog.json) and source; this comparison adds no invention or hardware-compatibility claims.
