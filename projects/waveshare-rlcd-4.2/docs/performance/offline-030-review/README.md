# Independent offline renderer review

Candidate `f1ad40ea3075422ef1fd461d0beb2c568f25e050` against baseline `e91c7a7a262dcde19dbe084f5cb2e7f20a1f89c4`, December 3, 2026. Separate native processes, C++14 `-O3`, ASan/UBSan, no fast-math. This supports retaining the fixed-phase cache as an **experimental offline candidate**. It does not establish target FPS, sustained optical quality, perceptual equivalence or installation. See the [canonical optimization report](../OFFLINE-RENDER-030.md).

## Coverage and limits

- [Kernel/zoom harness](kernels.cpp): 6,552 algorithm cases (all nine kernels) and 3,640 centered grayscale zoom cases are byte-identical. Widths 1–400 include small/odd sizes and the exact 128×64 path; heights 1–300. Fixtures include threshold-adjacent floats, noise, checker/ramp and out-of-range input. Zoom uses the public engine API at 1×, 1.25×, 2×, 2.5× and 4×. This is fixture equality on this compiler, not proof over every input/compiler.
- [Cache harness](cache.cpp): 288 effect/parameter/dimension transitions match a fresh engine; six reinitializations pass. Both revisions pass with sanitizers.
- [Pattern harness](patterns.cpp): 144 paired native 400×300 frames across six default/extreme Plasma/Spiral cases, phase starts 0, 60,000 and 3,600,000 ms, then seven 40 ms steps. Seed `0xD174E201`. These are analytic phase jumps through `stepExact`, **not elapsed-hour soaks**. Extreme Plasma is speed 10/scale 30; negative Spiral is speed −10/turns 10/width 1. Zoomed cases compare the grayscale input to dithering. Overlays are excluded.
- [Results](pattern-results.json) record maximum per-pixel grayscale differences, binary disagreement, maximum white-fraction differences in aligned non-overlapping 10×10 blocks, and adjacent-frame changed-pixel fractions. Each case has eight frames and seven temporal pairs. Local and temporal summaries do not establish optical equivalence or rule out localized artifacts.

| Representative phase case | Max gray difference, 0–255 units | Max Bayer disagreement | Max Floyd disagreement |
| --- | ---: | ---: | ---: |
| Plasma default, start | 0.000305 | 0% | 15.80% |
| Plasma default, 1 h analytic phase | 2.37210 | 0.2858% | 44.03% |
| Plasma max, 2.5×, 1 h analytic phase | 4.60901 | 0.4983% | 44.47% |
| Plasma minimum, 1 h analytic phase | 0.66594 | 0.2008% | 47.25% |
| Spiral default, 1 h analytic phase | 0.000382 | 0.00083% | 13.05% |

Native comparison panels preserve broad geometry on visual inspection, while Floyd redistributes fine dots materially. Excluding the separately identified baseline boundary defect below, maximum 10×10 white-fraction difference is seven percentage points. Maximum difference between matched adjacent-frame turnover fractions is 0.7192 percentage points for Floyd and 0.2175 for Bayer. These finite cases support the bounded appearance review; neither selected Bayer equality nor the short-phase gray bound extends to all phases.

Left: baseline. Middle: candidate. Right: binary XOR. Each panel is 400×300, Floyd, default parameters, analytic 1 h phase plus 280 ms. These are generated host frames, not photographs.

![Plasma baseline, candidate and XOR](plasma-default-3600000-floyd.png)

![Spiral baseline, candidate and XOR](spiral-default-3600000-floyd.png)

## Pre-existing boundary defect, unresolved

[`lut_boundary.cpp`](lut_boundary.cpp) reproduces `fastSinCycWithLut(-1e-9f)` returning about 6.28315 instead of a sine value near zero in both revisions. Float subtraction rounds the fractional cycle to 1; the lookup index wraps to 0 while the interpolation fraction becomes 1024. In baseline negative-speed Spiral, the 160 ms frame has zoomed grayscale up to 753.97 and a 613.34-unit cross-version difference; this is not a normal approximation bound. Its local tone difference reaches 19 percentage points. The candidate's fixed-phase Spiral path avoids that outlier in these fixtures, but the old float helper remains in Ocean/Plasma paths. No new exposure was identified; a bounded helper fix and caller regression suite remain follow-up work. This report does not silently exclude the outlier: it remains in the full JSON.

## Reproduction

Requires both commits locally, Git, tar, Python 3 and a Clang-compatible C++14 compiler with ASan/UBSan. About 400 MB of temporary output; use a new output directory outside the repository. No hardware or network operation is performed. On macOS, select an already installed/accepted command-line SDK if required. `CXX` may supply compiler and SDK flags.

```sh
python3 projects/waveshare-rlcd-4.2/docs/performance/offline-030-review/reproduce.py \
  --repo . --out /tmp/opentoy-offline-030-review
```

The script archives the pinned source, compiles each revision separately (no shared C++ symbols), checks combined kernel/zoom SHA-256 equality, reruns cache/boundary probes and writes pattern metrics/panels. Dumps are native-endian temporary test fixtures, not a proposed content-pack format. The checked-in JSON and two PNG panels reproduced byte-for-byte on the review host.

Separate suite probes also passed on this candidate: 25 FPS accounting, resume count 1, rejection of stale-route completions, Browse idle, static Lenticular all nine algorithms/zero-time step, Gallery/Vibes ownership, hidden-overlay gauge isolation, and 41 completed Hold/40 following Hold snapshots. Existing product tests and browser checks are recorded in [Vibes verification](../../../../vibes/VERIFICATION.md).
