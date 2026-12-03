# RLCD rendering performance

December 3, 2026 source candidate: Suite 0.2.5, Gallery 0.1.4 and Vibes 0.1.1. Installation and live acceptance of this candidate are pending. The prior installed source is [`4f13675`](https://github.com/yury-g/OpenToy-Coursework/commit/4f13675c69ebe7c0668269ee86145e26acaf096f), Suite 0.2.4.

The owner's animation floor is 12 completed visible frames per second, with a target of 24–30. Render calls, duplicate frames and requested scheduler rates do not establish visible cadence. Physical flicker is a separate acceptance check.

## Fresh installed baseline

Each approximately ten-second window waited for the requested scene/state to complete and two additional frames. These are firmware completion/transfer measurements, not camera observations. All rows use default parameters; Vibes rows use Bayer4.

| Configuration | Changed transfers/s | Sampled median rendering time |
|---|---:|---:|
| Gallery Plasma, Bayer4, 1× | 8.32 | 91.5 ms |
| Gallery Plasma, Bayer4, 4× | 6.23 | 137.6 ms |
| Gallery Plasma, Floyd, 1× | 6.24 | 120.7 ms |
| Vibes Moiré | 6.24 | 123.1 ms |
| Vibes Wave Interference | 4.19 | 207.4 ms |
| Vibes Lissajous | 2.25 | 416.2 ms |
| Vibes Lenticular, mode 0 | 0.82 | 292.3 ms |

Packing plus SPI transfer took about 7.8 ms for changed frames. Rendering dominates these cases. Lenticular mode 0 intentionally holds either view outside its blend region; mode 1 is static print preparation and mode 2 moves at discrete slit boundaries. Their intentional holds must not be counted as dropped animation or replaced with artificial changes.

## Candidate changes and fidelity

Vibes batches parameter/scene synchronization into one evaluation, caches static lenticular artwork and wave geometry, precomputes the horizontal moiré grating, and reuses soft-disk coverage for Lissajous. All 480 curve segments remain; a shortened periodic path was rejected after comparison exposed rounding differences. Caches allocate during initialization, with capacity/fallback tests at 400×300, 480×480 and 600×600.

Gallery preserves native grayscale-before-dither zoom. It precomputes horizontal sampling coordinates, separates error-diffusion interior pixels from edge checks, and packs monochrome bytes without per-pixel branches. The original 128×64 reference, attribution, algorithm ordering and strict threshold rules remain intact.

The measured custom-scene approximations are not universally bit-exact. Selected moiré cases differ by less than 0.003 grayscale levels; wave cases by less than 0.012 on the 0–255 scale. Error diffusion can propagate these differences into many changed binary dots: tested extreme Floyd cases changed 8,824/120,000 moiré pixels and 36,780/120,000 wave pixels. Selected default Bayer4 cases changed zero and two pixels respectively. Visual comparison and target performance acceptance remain required; a small grayscale error alone is not an appearance guarantee.

## Reproducing measurements

Build with the [suite build tool](../tools/build_rlcd_suite.py) and an explicit source revision, placing output outside the repository. Run Gallery, Vibes and RLCD host checks before installing through the qualified private USB procedure.

Select a scene/algorithm, wait for completed epochs to match the requested state, then issue `perf reset`. `status` reports completed render/transfer counts, unchanged-frame skips, phases and battery diagnostics before its final `AUDIO` line. `perf status` reports the last completed route/epochs, grayscale, zoom, dithering, packing and SPI times, phase maxima, cooperative-yield gaps and input polling gaps. `done_ms` and `tx_ms` are firmware completion timestamps for rendering and actual transfers. Resetting performance maxima does not reset animation or frame counters.

Calculate throughput from counter deltas over measured firmware elapsed time. For interval percentiles, retain only consecutive completion counters with distinct timestamps and report capture coverage; do not silently substitute sampled render duration for frame cadence. Measure transitions separately from steady state. Missing qualified camera evidence leaves physical flicker/visible cadence pending.

## Readable UI and battery limits

The menu uses the full 400×300 canvas: a scale-4 heading, scale-3 app choices and primary instructions, and scale-3 supporting text. Original menu text used scale 3 for its heading and scale 2 for app names. Developer metadata remains compact. Gallery and RoadChase help/cards also use scale-3 instructions with scale-4 headings. Vibes credits reflow to 31 columns × 10 lines at scale 3, with page counts shared by the app and browser.

The suite reuses the existing [GPIO4 ADC battery-node path](../firmware/RlcdEyes/Board.cpp): calibrated ADC1 channel 3, four samples, a 3:1 divider, two-second polling and a five-second freshness limit. The badge shows a question mark with valid node voltage, or `--` for absent/stale/unqualified data. Battery presence, state of charge and charging/discharging/idle state have no qualified sensing path in this adapter. Voltage and USB connection do not establish those states; no percentage or charging state is invented. This does not claim that newly attached I2C accessories have been identified or tested.
