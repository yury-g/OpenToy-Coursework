# Waveshare 7″ Grand Tour bench record

[Play](https://yury-g.github.io/OpenToy-Coursework/waveshare-7-suite/tour.html) · [Controls and route](README.md) · [Machine-readable results](bench-0.4.0.json)

December 12, 2026 · OpenToy App Suite 0.4.0 · Waveshare ESP32-S3-Touch-LCD-7 V1.2, SKU 27078 · ST7262 800 × 480 · GT911

## What ran

The earlier bare-board check found SDA and SCL high on all 32 samples after enabling the GPIO input buffers, with outputs disabled. Both pins were restored. A low reading with the input buffers off was inconclusive. The owner subsequently confirmed a connected Modulino Knob, a 3.3 V H2 selection and a signal-matched adapter. The game defaults to DIAL off. The 30-minute validation uses that default.

The private 16 MiB recovery contains the prior Delsarte 1.0.1 installation. The test used the existing single 3 MiB app slot at `0x10000`. It preserved the bootloader, partition table, NVS and all data outside the app. The final image and its erased padding were read back byte for byte, with separate checks of the full slot and exterior regions. The prior software and backups remain private. Wireless and OTA were off.

| Item | Measured or selected |
| --- | --- |
| Build | Arduino ESP32 3.3.10, OPI PSRAM, DIO, huge_app, C++ -O3 |
| App | 1,696,928 bytes, 53.9% of slot |
| SHA-256 | `f6c80141b7778036f33d34355388d132e8dad3d9785364e2b15033ee56ecbce2` |
| LCD | 16 MHz pixel clock, three 800 × 480 RGB565 framebuffers in PSRAM, ten-line bounce buffers |
| Simulation | 20 ms fixed steps, 50 ticks per second, 250 ms maximum catch-up per call |

## Inputs and picker

- The physical board accepted **injected** control events. Signed dial inputs of −5 and +10 moved the car from x = 420 to 312 and 526. Two injected playfield touches took over at 395 and 500. See the x coordinates in the linked results. A simulated click and a touch on FIRE gave two shots. Rotation alone did not increment the shot counter.
- With the default seed and a shot at the opening instant, the host test cleared the aligned rival. The live test counts a press as a shot separately from a hit, since traffic moves before an operator can press the button.
- The pilot and speed toggles operated independently. Pause preserved elapsed time. The picker selected every app and the framebuffer changed after each app received input. Classic also ran. The Dither and Vibes center taps pause animation, so their change counts are functional checks.
- Host tests cover encoder wrap, loss and reconnection, invalid packets, touch takeover and a simultaneous steering touch and FIRE. In Chrome, simulated two-finger drags and wheel turns worked on both the coastal highway and the lake. The browser runs a WASM build of the game. Its timing does not enter the board results.
- The live control script selected both cameras, checked five era choices plus restart, and used every item via injected taps. An earlier prototype counted on-glass contacts between checks, but this build has no independently observed manual touch, optical quality, tearing or glass-to-glass latency result.

### Physical encoder status

The physical input test **failed**. On this board, after 71 read-only attempts at each address, both returned four bytes on every attempt and none passed validation. In 55 status samples, the last report stayed at `74 00 FD FB` on 0x3A and `FF FE FD FB` on 0x3B. The final byte was neither released (0) nor pressed (1). No confirmed human rotation or press event was synchronized with this capture. An address response cannot identify the sender. These observations do not establish the electrical cause.

The [reader](firmware/Ws7AppSuite/Ws7Dial.h) drops these reports and resets its baseline. DIAL stays off by default. To isolate the accessory, first compare a known-good four-byte reading on an independent compatible bus. The shared seven-inch bus also drives the CH422G. Do not run a write-direction scan or address-changing utility on it. See the [wiring and module checks](README.md#optional-arduino-modulino-knob). The UART command `dialraw` reports counters and the last nonempty bytes without making another I²C request.

## How to read the rates

The firmware increments `issued` for each successful changed framebuffer submission and `retired` once a subsequent DMA boundary has been observed. The RGB driver chooses the next source at that boundary. Changes are compared byte for byte with the previous submission. The FPS measure divides the change in `retired` by device elapsed time. The separate `dma` counter includes repeated scan cycles. See the [ESP-IDF RGB panel guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html).

Each setting starts on the coastal highway with the same seed. After at least 0.8 s of warm-up, two readings about 8 s apart give the rate. The p95 column measures the 95th percentile of intervals between changed submissions since the cap reset, including warm-up and rounded to milliseconds. The final run samples about every 15 seconds. Chapter rates use only intervals whose two endpoints were observed within that chapter. The overall rate includes chapter transitions.

For comparison, earlier on-device trials recorded 11.48 changes/s at the first uncapped 0.2.0 reading, about 8.2 in 0.3.0 and 9.76 in 0.3.1. On 0.3.2, the single-core test preserved the expected 39 callbacks/s, while the split-core test sometimes dropped to 13 callbacks/s. The latter is a reason to avoid that mode regardless of its shorter composition time. The final default keeps painting on the LCD core and polls the optional dial between strips of terrain. The renderer uses aligned paired pixel writes and overlaps composition with buffer handoff. An earlier, lighter 0.3.3 prototype reached 13.96 changed frames/s on the highway. It predates the new bodywork, equipment, cockpit and era choices.

## Real-time self-play

**Victory on the board** after 30 minutes of active play, 90,000 fixed steps and 1800.6 seconds between the start command and observed victory. One uninterrupted run, 119 readings, steering and speed assist on, DIAL and diagnostic overlay off. No commands to skip chapters, inject movement or award points were used in this run.

| Measure | Result |
| --- | --- |
| Changed frame handoffs | 19,018 over 1800.36 s, **10.56/s** |
| Individual sample intervals | 8.00–12.98 changes/s, median 11.75 |
| RGB scan boundaries | 39.02/s |
| Stages and terrain | 24/24, three laps, nine terrain types, six boat legs |
| Traffic | All eight encounter classes seen, seven moving traffic classes passed cleanly, all four rival classes hit |
| Route | 69.74 km, 753 clean passes, 5 ordinary bumps |
| Action | 382 items fired or dropped, 373 rival clears including side contacts, 13 ordinary vehicles cleared |
| Gear | All five items used, 25 rear hits, 18 spike contacts, 3 faster bumper shoves |
| Ramps | 12 transitions, 12 center bonuses |
| Score | 308,653 |
| Errors | Zero logged display errors, swap timeouts, framebuffer failures or touch bus errors |
| Minimum sampled free memory | 241,992 bytes heap, 1,865,760 bytes PSRAM |

## Frame cap comparison

For the full tour I left the rate uncapped. The first uncapped result matched the fastest capped result to two decimals on the opening highway. Across different stages, observed chase rates ranged from 8.13–12.93 and cockpit rates from 8.13–8.54 changes/s. The scenes differ as well as the cameras, so this comparison cannot isolate camera cost.

| Cap | Changes/s | RGB boundaries/s | p95 gap (ms) |
| --- | ---: | ---: | ---: |
| Open | 12.16 | 39.09 | 84 |
| 10 | 9.94 | 39.02 | 102 |
| 12 | 11.89 | 39.00 | 86 |
| 15 | 12.16 | 38.97 | 84 |
| 18 | 12.16 | 38.95 | 84 |
| 20 | 12.16 | 38.96 | 84 |
| 24 | 12.14 | 39.03 | 84 |
| 30 | 12.14 | 39.03 | 84 |
| 36 | 12.15 | 39.07 | 84 |
| Open | 12.15 | 39.07 | 84 |

## Stages observed

The era column lists the scenery first and then the player vehicle. The [JSON](bench-0.4.0.json) includes sample counts and stage timestamps.

| Stage | Terrain | Vehicle | Camera | Era | Changes/s |
| ---: | --- | --- | --- | --- | ---: |
| 01 | highway | car | chase | 2020s / 2020s | 12.07 |
| 02 | river_bridge | car | chase | 2020s / 2020s | 12.91 |
| 03 | lake | boat | chase | 1980s / 1980s | 12.90 |
| 04 | canyon | car | cab | 1980s / 2000s | 8.54 |
| 05 | downtown | car | chase | 1990s / 1990s | 8.22 |
| 06 | snow | car | chase | 1990s / 1990s | 12.44 |
| 07 | harbor_channel | boat | cab | 2000s / 2000s | 8.16 |
| 08 | highway | car | chase | 2000s / 2000s | 12.02 |
| 09 | desert | car | cab | 2020s / 1990s | 8.29 |
| 10 | river_bridge | car | chase | 2020s / 2020s | 12.76 |
| 11 | lake | boat | chase | 2000s / 2000s | 12.57 |
| 12 | snow | car | cab | 2000s / 2000s | 8.49 |
| 13 | downtown | car | chase | 1990s / 1990s | 8.20 |
| 14 | forest | car | cab | 1990s / 2020s | 8.37 |
| 15 | harbor_channel | boat | chase | 1980s / 1980s | 12.76 |
| 16 | river_bridge | car | chase | 1980s / 1980s | 12.93 |
| 17 | highway | car | cab | 2020s / 2020s | 8.24 |
| 18 | lake | boat | chase | 2020s / 2020s | 12.37 |
| 19 | canyon | car | chase | 2000s / 1980s | 12.59 |
| 20 | river_bridge | car | cab | 2000s / 2000s | 8.39 |
| 21 | snow | car | chase | 1990s / 1990s | 12.35 |
| 22 | downtown | car | chase | 1990s / 1990s | 8.13 |
| 23 | harbor_channel | boat | cab | 1980s / 1980s | 8.13 |
| 24 | highway | car | chase | 1980s / 2000s | 11.94 |

## Repeating the test

With the exact suite already running on the enrolled board, use one UART console at 115200 baud. Keep the screen untouched. Start with DIAL off and select RoadChase. The following commands keep the test local.

1. Send `?`, `tour`, `controls` and `perf` to check the firmware, app, inputs and errors. Use `worker 0` for the shipping single-core paint path.
2. For each cap in the table, issue `tour restart` followed by `cap N` (0 means Open). Wait 0.8 s, then compare two `perf` samples 8 s apart.
3. For endurance use `cap 0` then `tour restart`. Poll `tour`, `perf` and `ride` approximately every 15 s through victory. Check 90,000 ticks, 1,800,000 ms, chapter 24, worlds 511, seen 255, clean 127, rivals 60, boats 6, tools 31 and ramps 12. The public checkout contains source, browser builds and measurements. Unit identity and raw backups stay private.
