# RLCD rendering performance

December 3, 2026 installed experimental build: **Suite 0.2.6 / Gallery 0.1.5 / Vibes 0.1.2**, source [`34a19ea`](https://github.com/yury-g/OpenToy-Coursework/commit/34a19ead732651dd4e1d0a4525049735c77e0111), ordinary `-O3`, runtime `34a19ea-O3`. App-only USB installation, payload/padding readback and every outside-flash byte passed verification. **Performance acceptance remains incomplete:** six of 17 continuously animated test configurations remain below the owner's 12 FPS floor; none of those 17 reaches the 24–30 FPS target. Two additional Lenticular configurations intentionally hold views. Physical cadence and flicker remain unverified.

The owner's animation floor is 12 completed visible frames per second, with a target of 24–30. Render calls, duplicate frames and requested scheduler rates do not establish visible cadence. The persistent gauge measures completed changed-content transfers, excluding HUD-only and duplicate transfers; it displays actual/30 with a 12 FPS mark and explicit PAUSED, STATIC, IDLE and HOLD states. This transport measurement cannot establish optical flicker or input-to-photon latency.

## Installed 0.2.6 measurements

[All 19 configurations, phase timings, sample coverage and startup results](performance/34a19ea-o3-summary.json) are preserved in a sanitized artifact. Native 400×300 scenes use default parameters except named zoom, with the readable HUD/gauge visible. Each nominal eight-second window uses compact queries at approximately 5 Hz. Interval percentiles describe captured samples only; coverage is recorded for every row.

| Configuration | Changed content/s | Composed transfers/s |
|---|---:|---:|
| gallery-plasma-bayer4-1x | 10.83 | 10.83 |
| gallery-plasma-bayer4-4x | 8.96 | 8.96 |
| gallery-plasma-floyd-1x | 9.30 | 9.30 |
| vibes-ocean-bayer4 | 20.00 | 20.00 |
| vibes-plasma-bayer4 | 10.85 | 10.85 |
| vibes-noise-bayer4 | 16.49 | 16.49 |
| vibes-rain-bayer4 | 20.38 | 20.38 |
| vibes-stars-bayer4 | 20.83 | 20.83 |
| vibes-spiral-bayer4 | 11.49 | 11.49 |
| vibes-life-bayer4 | 18.65 | 18.65 |
| vibes-waveform-bayer4 | 17.21 | 17.21 |
| vibes-moire-bayer4 | 19.47 | 19.47 |
| vibes-wave-interference-bayer4 | 15.61 | 15.61 |
| vibes-lissajous-bayer4 | 12.40 | 12.40 |
| vibes-lenticular-bayer4 | 3.61 | 5.42 |
| vibes-moire-floyd | 15.10 | 15.10 |
| vibes-wave-interference-floyd | 12.72 | 12.72 |
| vibes-lissajous-floyd | 10.43 | 10.43 |
| vibes-lenticular-floyd | 3.02 | 4.91 |

The continuously animated configurations meeting the measured 12-update floor are Ocean, Noise, Rain, Stars, Life, Waveform, Moiré, Wave Interference and Lissajous with Bayer4, plus Moiré and Wave Interference with Floyd. Plasma, Spiral and Floyd Lissajous still need work. Lenticular mode 0 intentionally holds A/B views and mode 2 moves at discrete slit boundaries; low changed-content counts during those holds are not artificial frame drops. Mode 1 is static print preparation.

Plasma/Bayer4 at 1× has median grayscale work **59.69 ms**, dithering **16.23 ms**, packing/composition **8.60 ms**, and SPI **6.38 ms**. Its sampled content interval is median 92 ms, p95/max 93 ms, at 40.5% sample coverage. At 4×, zoom adds about **19.15 ms**. The measured bottleneck is still scene/render work, not display transfer alone. Internal scratch placement is verified but did not remove this cost. Next optimization should target those measured hot loops without reducing native resolution or silently changing the art; adaptive quality would need an explicit label and separate fidelity tests.

Eight USB-reset startups passed the health gate. Seven initialized audio on attempt 1; one recorded a DAC I2C ACK failure at register `0x44` and recovered on bounded attempt 2. All eight finished audio-ready with zero short writes. This identifies the failed initialization stage, not its electrical cause, and is not a physical cold-power-cycle endurance test. Both controllers remained online with zero errors during the benchmark. Battery telemetry remains calibrated node voltage only: percentage, presence and charging state are unknown.

The image is **709,472 bytes**, SHA-256 `4ef5965fdc67a857fce48a359cddddbed4692c68408813c6d79053d41c04faf8`. Only the existing app0 slot was written; original and previous images remain privately preserved. There was no erase-all, partition replacement or OTA install.

## Source, browser and accounting checks

Independent review caught and corrected the candidate's timestamp-window, pause/resume, stale-route, Browse-state and truncated-telemetry defects before this installation. Regression checks now count steady 25 FPS as 25, exclude old timestamps after resume, reject stale completions, classify Browse as idle, and retain full replies. Static Lenticular is stable for zero and positive time steps; intentional holds retain their semantics. The zoom row cache matched 2,880 baseline cases / 86,523,120 compared bytes under sanitizers.

Gallery, suite, RoadChase, Eyes and Vibes host tests and relevant ASan/UBSan checks passed; the exact O3 source archive compiled. Browser integration commit `ff7fc97` adds no firmware or engine changes. Its Vibes bridge uses the same tracker and gauge with a separate monotonic browser clock and acknowledgement after main-canvas submission; offscreen thumbnails and HUD-only redraws do not count. All 108 combinations, actual RAF animation, static stochastic/hold behavior, hidden-HUD gauge, credits, keyboard/pointer and narrow/reduced-motion checks passed. Browser rate means changed canvas submissions, not RLCD performance.

Live gauge diagnostics passed static black/white/ramp/checker stability, forced-identical-transfer exclusion, matched moving binary/gradient patterns, diagnostic cleanup, static stochastic Lenticular, Browse idle and pause/resume accounting. Gallery's 72 combinations, all eight effects' paused zoom/restore checks, invalid-command atomicity, stochastic pause, overlay preservation and autoplay passed. Vibes passed all 108 combinations, 95 credit pages, paused stochastic/overlay checks and actual four-app transitions in 180.1 seconds. These passes do not satisfy the unmet performance floor or optical gate.

## Live latency and short stability checks

Twenty paused zoom changes measured command ACK median **8.09 ms**, p95 **8.86 ms**, max **10.38 ms**. Observing their corresponding completed transfer took median **83.45 ms**, p95 **118.15 ms**, max **125.17 ms**. Twelve custom-scene entries measured ACK median **12.43 ms**, max **13.69 ms**, and completed-frame observation median **155.11 ms**, max **363.72 ms**. These are USB observations including polling delay, not joystick-to-photon latency. The new zoom maximum is higher than the earlier short O3 sample (98.39 ms); median improvement alone does not establish better worst-case latency.

Seven separate approximately 12-second low-query health windows passed with audio ready and no new short writes. Plasma measured **10.77 content updates/s** with metadata visible and **11.16** hidden; 4× zoom measured **8.96** visible and **9.29** hidden. The persistent gauge remains visible in both cases. Lissajous measured **12.40**, RoadChase **25.01**, and Eyes **10.87** changed-content updates/s (Eyes includes intentional still intervals; its composed transfers were 13.14/s). These short windows are not extended endurance tests. No physical acoustic, joystick-feel or optical acceptance is inferred.

This finite round closes the demonstrated accounting/static-content bugs and improves measured throughput without reducing native resolution. Remaining work is the measured Plasma/Spiral and diffusion cost, transition stalls, qualified optical comparison of gradients against binary patterns, and longer startup/runtime testing. Sensor/tilt/haptic qualification is staged separately; it is not included in this installed image.

## Historical 0.2.4 baseline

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

The historical e60b53d candidate had a separate reproducible software issue: Lenticular mode 1 has unchanged grayscale while playing, but the stochastic kernel receives a new content epoch and changes its dots. All 108 paused combinations remain stable. The installed 0.2.6 correction preserves unchanged static content and adds the persistent measured-content gauge while retaining intentional animated noise. Digital stability does not identify the cause of the owner-observed flicker.

## Reproducing measurements

Build with the [suite build tool](../tools/build_rlcd_suite.py) and an explicit source revision, placing output outside the repository. Run Gallery, Vibes and RLCD host checks before installing through the qualified private USB procedure.

Select a scene/algorithm, wait for completed epochs to match the requested state, then issue `perf reset`. `status` reports completed render/transfer counts, unchanged-frame skips, phases and battery diagnostics before its final `AUDIO` line. `perf status` reports the last completed route/epochs, grayscale, zoom, dithering, packing and SPI times, phase maxima, cooperative-yield gaps and input polling gaps. `done_ms` and `tx_ms` are firmware completion timestamps for rendering and actual transfers. Resetting performance maxima does not reset animation or frame counters.

Calculate throughput from counter deltas over measured firmware elapsed time. For interval percentiles, retain only consecutive completion counters with distinct timestamps and report capture coverage; do not silently substitute sampled render duration for frame cadence. Measure transitions separately from steady state. Missing qualified camera evidence leaves physical flicker/visible cadence pending.

## Readable UI and battery limits

The menu uses the full 400×300 canvas: a scale-4 heading, scale-3 app choices and primary instructions, and scale-3 supporting text. Original menu text used scale 3 for its heading and scale 2 for app names. Developer metadata remains compact. Gallery and RoadChase help/cards also use scale-3 instructions with scale-4 headings. Vibes credits reflow to 31 columns × 10 lines at scale 3, with page counts shared by the app and browser.

The suite reuses the existing [GPIO4 ADC battery-node path](../firmware/RlcdEyes/Board.cpp): calibrated ADC1 channel 3, four samples, a 3:1 divider, two-second polling and a five-second freshness limit. The badge shows a question mark with valid node voltage, or `--` for absent/stale/unqualified data. Battery presence, state of charge and charging/discharging/idle state have no qualified sensing path in this adapter. Voltage and USB connection do not establish those states; no percentage or charging state is invented. This does not claim that newly attached I2C accessories have been identified or tested.
