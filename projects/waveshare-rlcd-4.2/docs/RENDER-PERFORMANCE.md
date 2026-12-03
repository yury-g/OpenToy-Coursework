# RLCD rendering performance

December 3, 2026 experimental target: Suite 0.2.5, Gallery 0.1.4 and Vibes 0.1.1, source [`e60b53d`](https://github.com/yury-g/OpenToy-Coursework/commit/e60b53d59dddd6660aed1e6ca72f64e68f8a17a6). App-only USB installation, payload/padding readback and all outside-flash checks pass. **Performance acceptance is not passed:** several scenes remain below 12 completed transfers/s. High-rate diagnostics also alter cadence; the low-query comparisons below separate that load. A bounded source correction is still pending. This is not a ready-to-test performance release. The preserved prior installed source is [`4f13675`](https://github.com/yury-g/OpenToy-Coursework/commit/4f13675c69ebe7c0668269ee86145e26acaf096f), Suite 0.2.4.

The owner's animation floor is 12 completed visible frames per second, with a target of 24–30. Render calls, duplicate frames and requested scheduler rates do not establish visible cadence. Physical flicker is a separate acceptance check.

## 0.2.6 source review checkpoint — not installed

Candidate `ec7ed7f` adds the persistent actual/30 FPS gauge, scheduler correction, internal scratch allocation, static Lenticular stability and bounded audio startup diagnostics/retry. Gallery, suite, RoadChase and Eyes host tests pass; Vibes engine/UI/bridge tests pass, with browser regeneration intentionally pending. Target builds compile. These are source/build results, not new device performance evidence.

Independent review found blockers before installation:

- Pause/resume can reuse old frame timestamps with a new short denominator, producing an incorrect 60 FPS reading; route changes also retain the prior window.
- A late completion from the previous app can overwrite the current app's FPS state. Vibes Browse is incorrectly classified as active animation.
- The compact performance response can exceed the firmware's 384-byte reply buffer. A sanitizer-backed reproduction produces a 407-byte line truncated to 383 bytes, losing the newline and final state field.

The follow-up source correction now passes those regression cases: steady 25 FPS counts 25, resume counts only new frames, stale route completions cannot alter the new window, Browse is idle, and the shared 640-byte reply capacity retains the full performance line. Static Lenticular zero-time steps are stable, and intentional held views have a HOLD label. These are host-test results; updated browser integration and device acceptance remain pending. The candidate stays experimental and unmerged, and the installed image is still the 0.2.5 O3 build documented below. No 0.2.6 cadence, startup-reliability or optical acceptance is claimed.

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

## Experimental target check (0.2.5, default size optimization)

The exact `e60b53d` source was built with Arduino-ESP32's default `-Os`. All 19 configurations completed six-second low-query windows; these are transfer counters, not optical measurements. The new larger HUD is visible.

| Configuration | Changed transfers/s |
|---|---:|
| gallery-plasma-bayer4-1x | 8.28 |
| gallery-plasma-bayer4-4x | 6.17 |
| gallery-plasma-floyd-1x | 6.21 |
| vibes-moire-bayer4 | 12.53 |
| vibes-wave-interference-bayer4 | 12.51 |
| vibes-lissajous-bayer4 | 8.33 |
| vibes-lenticular-bayer4 | 2.70 |

Gallery remains approximately at its prior cadence. Rapid continuous status queries instead reduced Plasma to 6.34 transfers/s, crossing the scheduler's 40 ms timing boundaries; this diagnostic stress result must not be presented as normal-use performance. Separate 12-second, approximately 1 Hz query windows measured Plasma at 8.29 with the HUD and 8.33 with it hidden; 4× zoom measured 6.31 and 7.51 respectively. The larger readable HUD adds about 11 ms of raster work.

Twenty paused zoom changes returned ACKs in median 8.41 ms, maximum 9.40 ms. Observing the corresponding completed transfer took median 87.06 ms, maximum 100.25 ms, including USB polling delay; this is not physical screen latency. Both controllers remained online with zero errors, audio reported zero short writes, and the calibrated battery node read about 4.12 V without ADC errors. Presence, charge state and percentage remain unknown.

Functional target checks completed all 72 Gallery and 108 Vibes combinations. A repeated Vibes run passed all 95 enlarged credit pages, pause/overlay restoration and four-app switching. The preceding credit sweep once stopped receiving serial replies, and one fresh reboot reported audio unavailable; both observations remain unresolved despite successful subsequent checks. They are not discarded as passing evidence.

These gains do not satisfy the animation requirement across all modes. Distinctly revision-labelled `e60b53d-O2` and `e60b53d-O3` builds were evaluated using ordinary speed optimization, without fast-math or source/algorithm changes. The compiler comparison is complete; further source hardening remains necessary.

## Speed-optimized build: healthy target comparison

[All 19 sampled configurations and health/coverage metadata](performance/e60b53d-o3-healthy-summary.json) are preserved as a sanitized data artifact. These counters describe changed composed-frame transfers, including any HUD changes; the planned gauge will count content separately.

The `e60b53d-O3` build passed all 72 Gallery combinations, all 108 Vibes combinations, 95 credit pages, four-app switching and short latency/health checks on healthy boots. A separate health-gated sweep completed all 19 configurations with audio ready, zero audio short writes and both controllers online. Six-second low-query windows measured:

| Configuration | Changed transfers/s |
|---|---:|
| gallery-plasma-bayer4-1x | 8.35 |
| gallery-plasma-bayer4-4x | 8.37 |
| gallery-plasma-floyd-1x | 8.26 |
| vibes-moire-bayer4 | 12.47 |
| vibes-wave-interference-bayer4 | 12.61 |
| vibes-lissajous-bayer4 | 8.67 |
| vibes-moire-floyd | 12.49 |
| vibes-wave-interference-floyd | 11.53 |
| vibes-lissajous-floyd | 8.33 |

A separate 12-second RoadChase health window counted 24.99 changed transfers/s, versus 8.32 in the equivalent default-size-optimization window. This is transport evidence, not optical proof. Lissajous and several Gallery modes still miss the 12 FPS floor. No measured 24–30 FPS claim is made for those studies.

Twenty paused zoom changes measured ACK median 8.40 ms / maximum 9.81 ms, and command-to-completed-transfer observation median 86.59 ms / maximum 98.39 ms. These USB observations include polling delay and do not measure input-to-photon latency. The larger HUD adds roughly 3 ms in the optimized paired Plasma test, compared with roughly 11 ms in the size-optimized build.

**Unresolved startup failure:** other boots of the same sources reported audio unavailable with zero primed/played blocks. One earlier O3 sweep ran entirely in that audio-off state and is excluded from the healthy comparison above. A later scene-transition latency test stopped at its initial audio-health gate; it produced no transition result. Successful subsequent boots do not erase these failures. Precise initialization-stage diagnostics and bounded recovery remain required before a ready notice.

The O3 image is 695,280 bytes, SHA-256 `65c9a996089b3a5eabce326302c499b18fc196e850c89a21fab5dc5083e26316`. App-only installation, payload/padding readback and all outside-flash verification pass; original, 0.2.4, size-optimized and O2 recoveries remain private. Ordinary O3 host checks and sanitizers also pass. This experimental build does not yet include the persistent FPS gauge or the static Lenticular correction.

## Candidate changes and fidelity

Vibes batches parameter/scene synchronization into one evaluation, caches static lenticular artwork and wave geometry, precomputes the horizontal moiré grating, and reuses soft-disk coverage for Lissajous. All 480 curve segments remain; a shortened periodic path was rejected after comparison exposed rounding differences. Caches allocate during initialization, with capacity/fallback tests at 400×300, 480×480 and 600×600.

Gallery preserves native grayscale-before-dither zoom. It precomputes horizontal sampling coordinates, separates error-diffusion interior pixels from edge checks, and packs monochrome bytes without per-pixel branches. The original 128×64 reference, attribution, algorithm ordering and strict threshold rules remain intact.

The measured custom-scene approximations are not universally bit-exact. Selected moiré cases differ by less than 0.003 grayscale levels; wave cases by less than 0.012 on the 0–255 scale. Error diffusion can propagate these differences into many changed binary dots: tested extreme Floyd cases changed 8,824/120,000 moiré pixels and 36,780/120,000 wave pixels. Selected default Bayer4 cases changed zero and two pixels respectively. Visual comparison and target performance acceptance remain required; a small grayscale error alone is not an appearance guarantee.

See the [reproducible temporal-dither comparison](../../vibes/docs/temporal-dither-evidence/README.md) for matched native host frames, changed-pixel distributions and paused stability. These fixtures pin the historical e60b53d source; they are not panel observations.

## Optical report still unresolved

The owner reports that gradient scenes flicker more noticeably while flat two-color scenes appear smoother. An earlier light-versus-dark explanation was corrected: brightness alone is not consistent. This is direct user observation, not a measured refresh rate or established panel defect. Comparisons must hold motion, cadence and overlays constant, and distinguish changing spatial dither patterns from transfer artifacts. Paused deterministic framebuffer checks do not establish physical optical stability. No panel voltage or undocumented timing changes are justified by this observation alone.

A separate reproducible software issue remains in this candidate: Lenticular mode 1 has unchanged grayscale while playing, but the stochastic kernel receives a new content epoch and changes its dots. All 108 paused combinations remain stable. The next bounded correction will preserve unchanged static content, retain intentional animated noise, and add the owner-requested persistent measured-content FPS/30 target indicator with a 12 FPS minimum mark. The indicator is planned here, not implemented in this source.

## Reproducing measurements

Build with the [suite build tool](../tools/build_rlcd_suite.py) and an explicit source revision, placing output outside the repository. Run Gallery, Vibes and RLCD host checks before installing through the qualified private USB procedure.

Select a scene/algorithm, wait for completed epochs to match the requested state, then issue `perf reset`. `status` reports completed render/transfer counts, unchanged-frame skips, phases and battery diagnostics before its final `AUDIO` line. `perf status` reports the last completed route/epochs, grayscale, zoom, dithering, packing and SPI times, phase maxima, cooperative-yield gaps and input polling gaps. `done_ms` and `tx_ms` are firmware completion timestamps for rendering and actual transfers. Resetting performance maxima does not reset animation or frame counters.

Calculate throughput from counter deltas over measured firmware elapsed time. For interval percentiles, retain only consecutive completion counters with distinct timestamps and report capture coverage; do not silently substitute sampled render duration for frame cadence. Measure transitions separately from steady state. Missing qualified camera evidence leaves physical flicker/visible cadence pending.

## Readable UI and battery limits

The menu uses the full 400×300 canvas: a scale-4 heading, scale-3 app choices and primary instructions, and scale-3 supporting text. Original menu text used scale 3 for its heading and scale 2 for app names. Developer metadata remains compact. Gallery and RoadChase help/cards also use scale-3 instructions with scale-4 headings. Vibes credits reflow to 31 columns × 10 lines at scale 3, with page counts shared by the app and browser.

The suite reuses the existing [GPIO4 ADC battery-node path](../firmware/RlcdEyes/Board.cpp): calibrated ADC1 channel 3, four samples, a 3:1 divider, two-second polling and a five-second freshness limit. The badge shows a question mark with valid node voltage, or `--` for absent/stale/unqualified data. Battery presence, state of charge and charging/discharging/idle state have no qualified sensing path in this adapter. Voltage and USB connection do not establish those states; no percentage or charging state is invented. This does not claim that newly attached I2C accessories have been identified or tested.
