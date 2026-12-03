# Vibes app verification — December 3, 2026

## Browser and host

The browser bridge reconciled to firmware core `34a19ea` uses the same portable `ContentFpsTracker` and gauge. A separate monotonic clock measures main-canvas submissions after `putImageData`; the clamped simulation step is not the FPS clock. Thumbnail generation and gauge-only redraws do not increase the changed-content count. Browser compositor timing, physical refresh and target SPI completion are not measured by this counter.

New bridge sanitizer checks cover a controlled 25 FPS stream, pause/resume, window aging, idle Browse, static stochastic redraws (including zero-time steps), hold states and counter isolation from HUD changes. Browser checks additionally require automatic requestAnimationFrame motion, preventing the former per-callback elapsed-time reset from silently stopping animation on ordinary refresh rates. All 108 combinations, controls, credits, mobile layout and reduced-motion checks pass. These browser results do not promote the candidate to installed or optically accepted status.

Hands-on Chrome review confirmed the live gauge with ordinary overlays hidden, readable paused/static labels, parameter changes, and paginated credits with return navigation. No warning or error was recorded in that browser session. Physical panel appearance remains a separate acceptance step.

The static browser app executes the portable C++ Vibes engine through WebAssembly, including the original Gallery renderer. It does not play prerecorded animation. The separate JavaScript lenticular study on The Vibes Are People is an illustrative reference model, not this firmware renderer.

- C++ engine/UI checks and ASan/UBSan bridge checks pass: parameter bounds, source parity, pause determinism, odd-pitch interlacing, animated view scanning, UTF-8 credit pagination and overlay-independent credit access.
- Automated Chrome checks pass all 12 scenes × 9 dithering algorithms, representative parameter bounds, stochastic pause, selected-algorithm credits, keyboard focus isolation, pointer controls, 390-pixel layout and reduced-motion startup. No page/console errors or external requests are required for the core app.
- Manual browser review cycled all twelve scenes, changed lenticular mix/pitch/mode, paused/resumed, used a canvas keyboard shortcut, opened/returned from the common menu and paged credits with overlays hidden. A narrow viewport had no horizontal overflow. Screenshots in the README are labelled host simulations.
- The reconciled four-app suite passes its host tests, including renderer handoff, input disambiguation, bounded command rejection, quiet audio outside RoadChase and existing RoadChase/Eyes regressions.
- Repository viewer tests pass (19 tests), exported local links pass (15 viewers), and WASM source hashes match the checked-in rendering sources.

Reproduce with the commands in [the app guide](README.md) and [maintainer guide](../../library/visual-techniques/MAINTAINER.md). `tools/test_browser.mjs` requires Playwright/Chrome; its arguments are the exported viewer directory and a screenshot output directory.

## Target and physical boundaries

**Vibes 0.1.0 is installed in RlcdSuite 0.2.4**, source [`4f13675`](https://github.com/yury-g/OpenToy-Coursework/commit/4f13675c69ebe7c0668269ee86145e26acaf096f), alongside RoadChase, Eyes 1 and Dither Gallery. The sole RLCD operator verified enrolled identity and recovery copies, bounded app-only installation, full payload/padding readback and preservation of every byte outside the write area. The [canonical installation record](../dither-gallery/VERIFICATION.md#speed-and-zoom-update--december-3-2026) contains the image hash, size and peripheral results. The separate standalone Vibes firmware remains compile-only.

The 193.8-second Vibes USB acceptance run passed all 12 scenes × 9 algorithms with matching completed-frame epochs. All 76 offline credit pages across the twelve scenes were rendered with overlays hidden; paused stochastic stability, overlay restoration, browse/live/parameter/info/return and actual four-app/menu transitions passed. These tests use serial commands and renderer telemetry, not physical button presses or a camera. Both I2C controllers were online with zero errors; PSRAM and the audio stream remained healthy. Optical appearance, physical control feel and acoustic output remain **unverified**; no bench camera view was qualified.

### Measured new-study rendering

The installed ESP32-S3 sampled these render costs across nine dithering algorithms at native 400×300. They exclude display packing/transfer and are not browser timings or sustained frame-rate guarantees.

| Study | Sampled render milliseconds |
| --- | ---: |
| Moiré | 115.2–153.4 |
| Wave interference | 199.4–236.6 |
| Lissajous / Harmonograph | 412.0–450.6 |
| Lenticular view model | 286.9–327.1 |

The largest sampled Vibes command-to-ACK/ERR interval was **747.20 ms** (entering Vibes). The slower studies need further optimization before claiming fluid motion or consistently fast controls on this target. Preserve their native resolution, parameter behavior and tested numerical bounds when optimizing; repeat the shared-core browser checks and target measurements. Gallery's FPS and command latency do not describe Vibes. Sensor/tilt/haptic integration is a separate follow-up and is absent from this installed revision.

The browser runs Vibes as one app. The target suite hosts RoadChase, Eyes 1, Dither Gallery and Vibes. Native screen packing and display transfer are target-specific; browser timing is not an RLCD frame-rate measurement. Shared Gallery/Vibes render scratch is reinitialized on renderer handoff; scene controls persist, while evolving simulation buffers restart when switching between those two apps.

The lenticular reference exports millimetre-sized calibration and two-view SVGs with a 100 mm ruler. Software checks verify dimensions, repeat spacing and exports. Printed scale, physical lens registration and optical switching remain untested. An ordinary screen does not provide lenticular optics.

Other family adapters and the Three.js device-shaped simulator remain [proposed](../../library/visual-techniques/PORTING-ROADMAP.md).
