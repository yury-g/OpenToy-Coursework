# Vibes app verification — December 3, 2026

## Browser and host

The static browser app executes the portable C++ Vibes engine through WebAssembly, including the original Gallery renderer. It does not play prerecorded animation. The separate JavaScript lenticular study on The Vibes Are People is an illustrative reference model, not this firmware renderer.

- C++ engine/UI checks and ASan/UBSan bridge checks pass: parameter bounds, source parity, pause determinism, odd-pitch interlacing, animated view scanning, UTF-8 credit pagination and overlay-independent credit access.
- Automated Chrome checks pass all 12 scenes × 9 dithering algorithms, representative parameter bounds, stochastic pause, selected-algorithm credits, keyboard focus isolation, pointer controls, 390-pixel layout and reduced-motion startup. No page/console errors or external requests are required for the core app.
- Manual browser review cycled all twelve scenes, changed lenticular mix/pitch/mode, paused/resumed, used a canvas keyboard shortcut, opened/returned from the common menu and paged credits with overlays hidden. A narrow viewport had no horizontal overflow. Screenshots in the README are labelled host simulations.
- The reconciled four-app suite passes its host tests, including renderer handoff, input disambiguation, bounded command rejection, quiet audio outside RoadChase and existing RoadChase/Eyes regressions.
- Repository viewer tests pass (19 tests), exported local links pass (15 viewers), and WASM source hashes match the checked-in rendering sources.

Reproduce with the commands in [the app guide](README.md) and [maintainer guide](../../library/visual-techniques/MAINTAINER.md). `tools/test_browser.mjs` requires Playwright/Chrome; its arguments are the exported viewer directory and a screenshot output directory.

## Target and physical boundaries

RlcdSuite 0.2.3 with Vibes 0.1.0 compiles for the Waveshare ESP32-S3 RLCD target. It is a four-app candidate, **not an installed or optically observed Vibes release**. The sole device operator must verify the frozen build, app-only readback, state transitions, new-scene render/transfer costs and peripheral health before promoting its status. Existing Gallery measurements apply to their recorded revision, not automatically to Vibes.

The browser runs Vibes as one app. The target suite hosts RoadChase, Eyes 1, Dither Gallery and Vibes. Native screen packing and display transfer are target-specific; browser timing is not an RLCD frame-rate measurement. Shared Gallery/Vibes render scratch is reinitialized on renderer handoff; scene controls persist, while evolving simulation buffers restart when switching between those two apps.

The lenticular reference exports millimetre-sized calibration and two-view SVGs with a 100 mm ruler. Software checks verify dimensions, repeat spacing and exports. Printed scale, physical lens registration and optical switching remain untested. An ordinary screen does not provide lenticular optics.

Other family adapters and the Three.js device-shaped simulator remain [proposed](../../library/visual-techniques/PORTING-ROADMAP.md).
