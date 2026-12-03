# Dither Gallery verification

## Current experimental installation — December 3, 2026

Suite **0.2.6**, Gallery **0.1.5**, Vibes **0.1.2**, source `34a19ea-O3`, supersedes the installed state in the historical sections below. The [canonical performance and acceptance record](../waveshare-rlcd-4.2/docs/RENDER-PERFORMANCE.md) includes the exact image digest, app-only readback, 19 live measurement windows, startup diagnostics and separate host/browser results. Some animation modes remain below the owner's 12 FPS floor; optical, physical-control and acoustic acceptance remain pending. This is an installed experiment, not a completed performance qualification.

## Speed and zoom update — December 3, 2026

Installed **Dither Gallery 0.1.3 in four-app RlcdSuite 0.2.4**, source [`4f13675`](https://github.com/yury-g/OpenToy-Coursework/commit/4f13675c69ebe7c0668269ee86145e26acaf096f). RoadChase 0.2.1, Eyes 1 0.2.1 and Vibes 0.1.0 are present. This section supersedes the installation state below; earlier measurements remain historical.

- **Controls:** Qwiic joystick left/right adjusts speed (Noise: flicker), up/down changes centered 1×–4× zoom. Neutral retains settings; START selects advanced parameter editing. The gamepad joystick retains effect/algorithm selection. Zoom samples grayscale before native dithering. Host tests cover independent/diagonal axes, deadzone/repeat/clamps, reconnect and app-transition latches, menu/chord isolation and access to original parameters.
- **Host/browser:** Original reference parity, native kernels, zoom identity/paused cache and ASan/UBSan tests pass. Hands-on Chrome checks confirmed speed/zoom, advanced mode, selection and focused-slider behavior; corrected preview slider wiring, synchronization, shortcut and version label were retested. Vibes regenerated its WASM against the exact shared engine and passed its separate 108-combination browser gate.
- **Target/build:** Immutable source export compiled to 545,898 bytes program storage and 87,204 bytes static RAM. App image is 546,048 bytes, SHA-256 `90229c9254912e07b4e300a6236055c391f6735b14625a63af2b777e71426546`.
- **USB install:** Exact enrolled identity, previous app, two matching original backups and partition/OTA selection verified. Only 548,864 app0 sector bytes were written. Full payload/padding readback and every byte outside those sectors passed; previous firmware and recovery images remain private and preserved.
- **Gallery live acceptance:** All 72 effect/algorithm combinations completed frames. All eight effects passed paused 1×/2×/4× zoom, stable redraw and exact 1× image restoration; invalid zoom commands left state unchanged. Stochastic pause/overlay restoration, app transitions and autoplay passed. The run took 127.3 seconds; final Plasma/Bayer4 counted 43 transfers in 5.206 seconds (**8.26 FPS**), with maximum sampled ACK/ERR **12.18 ms**. Both controllers remained online with zero errors, PSRAM was healthy and audio reported zero short writes.
- **Four-app / Vibes live acceptance:** The same installed image passed all 108 Vibes scene/algorithm combinations with matching completed-frame epochs, 76 offline credit pages across all 12 scenes while overlays were hidden, paused stochastic stability, overlay restoration, browse/live/parameter/info/return and actual switching among all four apps. The 193.8-second run sampled new-study render ranges: Moiré 115.2–153.4 ms, Wave Interference 199.4–236.6 ms, Lissajous 412.0–450.6 ms, Lenticular 286.9–327.1 ms. The maximum sampled Vibes command reply was 747.2 ms; these added studies do not share Gallery's faster timing. Final state returned to playing Gallery Plasma/Bayer4 at 1× with overlay visible.
- **Limits:** These are host and USB/render checks. Physical joystick feel, optical and acoustic acceptance are separate; no bench camera view was qualified. Battery remains `BAT --`. New sensor/tilt/haptic integration is a separate candidate and is not part of this installed revision.

## Original native port — historical 0.1.2 / Suite 0.2.2

Recorded December 3, 2026. Installed **Dither Gallery 0.1.2 in RlcdSuite 0.2.2**, firmware source [`d554f55`](https://github.com/yury-g/OpenToy-Coursework/commit/d554f5511c1f75e74aa0f368797d40fc3d205a38). The suite also contains RoadChase 0.2.1 and Eyes 1 0.2.1.

| Evidence | Result |
| --- | --- |
| Original source | Exact retrieved HTML for the lab’s February 2026 OLED Dither Browser preserved; [provenance](reference/README.md) separates the original label, server modification date and port date. |
| Host simulation | Original 128×64 JavaScript parity, native 400×300 oracle checks, sanitizers, all 72 combinations, controls/menu and paused stochastic-frame tests pass. Chrome tests verified effect/algorithm selection, range keys, play/pause and overlay restoration. Preview images and GIFs are simulations. |
| Target builds | Arduino-ESP32 3.3.10, U8g2 2.35.30, OPI PSRAM. Suite: 494,382 bytes program / 84,116 bytes static RAM. Standalone: 389,526 / 48,580 bytes; standalone was compiled, not separately installed. |
| USB installation | Enrolled physical ESP32-S3 identity, matching original recovery copies, current app and original partition/OTA selection checked. Only app0 at 0x10000 was written: 494,528 image bytes, 495,616 sector bytes within the existing 0x640000-byte slot. Full payload and padding readback pass; every flash byte outside those sectors unchanged. No erase-all or partition replacement. |
| Live synthetic acceptance | All 8 effects × 9 algorithms reached completed-frame IDs/epochs and advanced frame counters. Pause freezes stochastic grain; overlay restoration and three-app switching preserve it. Invalid commands leave state unchanged. Autoplay advances an effect after 8 seconds. |
| Live peripherals | Display ready at 400×300; PSRAM allocation succeeds; both I2C controllers online with zero errors and neutral sampled sticks; audio stream ready with zero short writes. Audio muting logic passes host tests; no acoustic claim. |
| Optical / physical controls | **Pending.** Only the Studio Display camera was enumerated; no bench view was qualified. Serial/render checks do not establish screen contrast, ghosting, physical button feel or audible output. Battery stays **BAT --**. |

## Measured target timing

The 85.0-second USB acceptance run sampled completed native render work after each configuration settled. These are ESP32 timings, separate from display transfer and optical observation.

| Effect | Render milliseconds across nine algorithms |
| --- | ---: |
| ocean | 40.1–77.7 |
| plasma | 81.1–120.5 |
| noise | 55.6–92.7 |
| rain | 37.2–73.6 |
| stars | 35.5–72.5 |
| spiral | 73.9–110.7 |
| life | 69.9–106.5 |
| waveform | 44.5–82.7 |

Packing plus SPI transfer measured 7.7–8.0 ms in these samples. A separate final Plasma/Bayer4 interval counted 44 transfers over 5.229 seconds (8.4 FPS). The largest measured command-to-ACK/ERR interval was 14.4 ms. These short samples are not a sustained endurance qualification.

## Source fidelity and performance changes

The port evaluates native grayscale scenes before 1-pixel dithering. It retains the original ordered comparison endpoints and blue-noise matrix. Exact 128×64 double-intermediate code remains for the original JavaScript oracle. Native analytic scenes use bounded single-precision/LUT approximations; tested Ocean/Plasma/Spiral gray errors remain below 0.08 out of 255, mean below 0.01. Native ordered kernels and FMA diffusion matched the exact kernels on the recorded boundary and stress fixtures; FMA is not asserted universally identical to JavaScript for every arbitrary float.

Initial Suite 0.2.0 (`630c5f2`) exposed multi-second software-double rendering and serial starvation. Suite 0.2.1 (`399a91e`) passed all 72 functional combinations, but target disassembly found a per-pixel C++ LUT initialization lock. Version 0.2.2 hoists that access outside the pixel loops; numerical calculations and original reference fixtures remain unchanged.

## Reproduction and recovery

Run the [gallery host/build commands](README.md#build-tests--local-host-preview) and [suite build commands](../waveshare-rlcd-4.2/firmware/RlcdSuite/README.md). Build the suite with `--revision d554f55` from the source commit above; keep build output outside Git. The installed app image SHA-256 is `2f8d24ba46c7924e324c9b67a3dfd8569627cb3d9d595f896fe6ac4acd102e79`. The compiled partition image and merged image were **not** installed.

Live developer commands and their synthetic-input boundary are documented in the [suite protocol](../waveshare-rlcd-4.2/firmware/RlcdSuite/README.md#bounded-serial-developer-protocol-115200-baud). Recovery images, raw USB logs, exact device identifiers and private installers remain outside this repository. RoadChase, SketchToy and music sources and prior recovery artifacts were preserved. Future writes require fresh device ownership/identity/slot checks; this record does not authorize other boards or OTA.
