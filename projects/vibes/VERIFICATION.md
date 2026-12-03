# Vibes app verification — December 3, 2026

## Browser and host

The browser bridge reconciled to firmware core `34a19ea` uses the same portable `ContentFpsTracker` and gauge. A separate monotonic clock measures main-canvas submissions after `putImageData`; the clamped simulation step is not the FPS clock. Thumbnail generation and gauge-only redraws do not increase the changed-content count. Browser compositor timing, physical refresh and target SPI completion are not measured by this counter.

New bridge sanitizer checks cover a controlled 25 FPS stream, pause/resume, window aging, idle Browse, static stochastic redraws (including zero-time steps), hold states and counter isolation from HUD changes. Browser checks additionally require automatic requestAnimationFrame motion, preventing the former per-callback elapsed-time reset from silently stopping animation on ordinary refresh rates. All 108 combinations, controls, credits, mobile layout and reduced-motion checks pass. Browser results alone do not establish installation or optical acceptance; target evidence is recorded separately below.

Hands-on Chrome review confirmed the live gauge with ordinary overlays hidden, readable paused/static labels, parameter changes, and paginated credits with return navigation. No warning or error was recorded in that browser session. Physical panel appearance remains a separate acceptance step.

After PR #22 deployed, the public viewer's HTML, JavaScript, provenance and WebAssembly bytes matched the local export of `ef8e4a0`. The 205,166-byte WASM has SHA-256 `abcc0c1b67c938f9298eb37181d7944a201b9be6321b88935e16af1661eb58bd`.

The static browser app executes the portable C++ Vibes engine through WebAssembly, including the original Gallery renderer. It does not play prerecorded animation. The separate JavaScript lenticular study on The Vibes Are People is an illustrative reference model, not this firmware renderer.

- C++ engine/UI checks and ASan/UBSan bridge checks pass: parameter bounds, source parity, pause determinism, odd-pitch interlacing, animated view scanning, UTF-8 credit pagination and overlay-independent credit access.
- Automated Chrome checks pass all 12 scenes × 9 dithering algorithms, representative parameter bounds, stochastic pause, selected-algorithm credits, keyboard focus isolation, pointer controls, 390-pixel layout and reduced-motion startup. No page/console errors or external requests are required for the core app.
- Manual browser review cycled all twelve scenes, changed lenticular mix/pitch/mode, paused/resumed, used a canvas keyboard shortcut, opened/returned from the common menu and paged credits with overlays hidden. A narrow viewport had no horizontal overflow. Screenshots in the README are labelled host simulations.
- The reconciled four-app suite passes its host tests, including renderer handoff, input disambiguation, bounded command rejection, quiet audio outside RoadChase and existing RoadChase/Eyes regressions.
- Repository viewer tests pass (19 tests), exported local links pass (15 viewers), and WASM source hashes match the checked-in rendering sources.

Reproduce with the commands in [the app guide](README.md) and [maintainer guide](../../library/visual-techniques/MAINTAINER.md). `tools/test_browser.mjs` requires Playwright/Chrome; its arguments are the exported viewer directory and a screenshot output directory.

## Target and physical boundaries

**Vibes 0.1.2 is installed experimentally in RlcdSuite 0.2.6**, source [`34a19ea`](https://github.com/yury-g/OpenToy-Coursework/commit/34a19ead732651dd4e1d0a4525049735c77e0111), runtime `34a19ea-O3`, alongside RoadChase, Eyes 1 and Dither Gallery. The sole RLCD operator verified enrolled identity and recovery copies, bounded app-only installation, full payload/padding readback and preservation of every byte outside the write area. The [canonical installation and performance record](../waveshare-rlcd-4.2/docs/RENDER-PERFORMANCE.md) contains the exact image hash, size, phase timings and peripheral results. The separate standalone Vibes firmware remains compile-only.

The 180.1-second Vibes USB acceptance run passed all 12 scenes × 9 algorithms with matching completed-frame epochs and 95 enlarged offline credit pages. Paused stochastic stability, overlay preservation, browse/live/parameter/info/return and actual four-app/menu transitions passed. Digital diagnostics also verified the persistent gauge, exclusion of identical/HUD-only transfers, Browse idle, pause/resume accounting and stable static Lenticular stochastic output. These are serial-driven checks and renderer telemetry, not physical button presses or camera observations.

Both controllers remained online without errors during the performance sweep. Eight USB-reset startups passed the health gate; one needed a second bounded audio-initialization attempt after a DAC register ACK failure. All finished audio-ready without short writes. This is not cold-power-cycle endurance or acoustic acceptance. Battery-node voltage is calibrated; percentage, presence and charging state remain unknown. Optical appearance, physical control feel and acoustic output remain **unverified**; no bench camera view was qualified.

### Measured animation and response

The [sanitized measurements](../waveshare-rlcd-4.2/docs/performance/34a19ea-o3-summary.json) cover nominal eight-second windows at native 400×300, default study parameters and visible readable HUD/gauge. Rates count successfully completed **changed-content transfers**, excluding identical content and HUD-only redraws. They are not render-only rates, browser timings or optical measurements.

| Vibes study | Bayer 4×4 content updates/s | Floyd–Steinberg content updates/s |
| --- | ---: | ---: |
| Moiré | 19.47 | 15.10 |
| Wave interference | 15.61 | 12.72 |
| Lissajous / Harmonograph | 12.40 | 10.43 |
| Plasma | 10.85 | Not sampled in this Vibes sweep |
| Spiral | 11.49 | Not sampled in this Vibes sweep |

Across the full Gallery/Vibes sweep, 11 of 17 continuously animated configurations met the measured 12-update floor; six did not, and none reached 24 FPS. The Vibes configurations still below 12 were Plasma/Bayer4, Spiral/Bayer4 and Lissajous/Floyd. This short-window transport evidence does not establish sustained physical smoothness. Lenticular's two additional test configurations intentionally hold views; mode 1 is static strip preparation. Their unchanged content must not be altered simply to raise the counter.

Twelve custom-scene entry samples measured command ACK median **12.43 ms**, maximum **13.69 ms**, and completed-frame observation median **155.11 ms**, maximum **363.72 ms**. These USB observations include polling delay and are not physical input-to-photon latency. Seven separate approximately 12-second suite health windows passed; these are short checks, not extended soak acceptance.

Performance acceptance remains incomplete. Next work targets measured Plasma/Spiral and diffusion costs, transition stalls, longer runtime/startup tests and a qualified optical comparison of gradients with matched binary patterns. The owner's gradient-flicker observation remains unresolved; the static stochastic software fix is not proof of an optical fix. [Historical baselines and numerical-fidelity limits](../waveshare-rlcd-4.2/docs/RENDER-PERFORMANCE.md#historical-024-baseline) remain in the canonical report. Sensor/tilt/haptic qualification is separate and absent from this installed image.

The browser runs Vibes as one app. The target suite hosts RoadChase, Eyes 1, Dither Gallery and Vibes. Native screen packing and display transfer are target-specific; browser timing is not an RLCD frame-rate measurement. Shared Gallery/Vibes render scratch is reinitialized on renderer handoff; scene controls persist, while evolving simulation buffers restart when switching between those two apps.

The lenticular reference exports millimetre-sized calibration and two-view SVGs with a 100 mm ruler. Software checks verify dimensions, repeat spacing and exports. Printed scale, physical lens registration and optical switching remain untested. An ordinary screen does not provide lenticular optics.

Other family adapters and the Three.js device-shaped simulator remain [proposed](../../library/visual-techniques/PORTING-ROADMAP.md).
