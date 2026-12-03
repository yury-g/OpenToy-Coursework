# Dither Gallery verification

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
