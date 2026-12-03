# SketchToy — Waveshare ESP32-S3-RLCD-4.2

**`v0.1.2` (installed; unreleased) · Created `2026-12-02` · Monochrome `400 × 300` landscape sketch app for the assembled OpenToy Retro Mini (Waveshare ESP32-S3-RLCD-4.2 + SparkFun Qwiic Joystick `0x20` + Adafruit Mini I2C Gamepad `0x50`).**

> [!NOTE]
> **Verification status:** `0.1.2` source `7c06716` was installed app-only on December 2. Image readback, padding and all flash outside the written sectors passed verification. Host sanitizer, dual-stick ADC, bold/erase, scheduling, preview and target-build checks pass. A 20-second USB check confirms both tasks, the display and both controllers online, with zero controller errors. Physical axis/bold/erase feel remains for owner acceptance. Prior app images, music sources and original full backups are preserved privately.

![SketchToy mini controls and drawing demonstration](../../docs/images/sketchtoy-demo.gif)

*Native C++ simulator demonstration: drawing, erasing, brush changes and injected display stalls. This is not footage from the device.*

## Controls

| Input | Action | Notes |
| --- | --- | --- |
| **SparkFun Qwiic Joystick (`0x20`, right stick)** | Move drawing point & draw continuous marks | Horizontal `vx = -decodeAxis(rawY)`, vertical `vy = +decodeAxis(rawX)` (`rawY=0` right, `rawY=1023` left, `rawX=0` up, `rawX=1023` down). Starts centered `(200, 150)`, deadzone `72` (`440..584`), bounded speed (`160 px/s`, `100 ms` pause cap), Bresenham stroke interpolation, clamped to `[0, 399] × [0, 299]` |
| **Hold right stick click (`reg 0x07` active low)** | Temporary `BOLD` (`2×` width) while drawing | Temporarily doubles brush width (capped at `31 px`) during right-stick drawing without changing chosen base size on release; stationary click paints no phantom dot |
| **Adafruit Gamepad stick (`0x50`, left stick)** | Move cursor & `ERASE` existing marks | Reads Seesaw ADC pins `14` (`0x09, 0x15`) X and `15` (`0x09, 0x16`) Y (`500 µs` delay, canonical orientation `vx = -decodeAxis(raw14)`, `vy = +decodeAxis(raw15)`, deadzone `72`); uses chosen base brush size; left motion wins predictably when both sticks move; centering left stick immediately resumes right-stick drawing; both centered paints nothing |
| **Gamepad `SELECT` (`GPIO 0`)** | Decrease brush size by `1 px` | Range `1..31 px`, default `3 px`, `>= 25 ms` debounce, no autorepeat |
| **Gamepad `START` (`GPIO 16`)** | Increase brush size by `1 px` | Simultaneous `SELECT + START` produces no change |
| **Gamepad `A` (`GPIO 5`)** | Round brush | Applies at current position with no spurious connecting stroke |
| **Gamepad `B` (`GPIO 1`)** | Square brush | Exact `w × w` footprint (`w = 1..31`) |
| **Gamepad `X` (`GPIO 6`)** | Diamond brush | Manhattan diamond footprint (`|rx| + |ry| <= w`) |
| **Gamepad `Y` (`GPIO 2`)** | Toggle metadata & developer HUD (session only) | Hides/restores all top metadata and bottom mini controller HUD without reboot or canvas reset; brush cursor remains visible. Pressing `Y` while visible hides the HUD immediately; pressing `Y` again restores the HUD and shows `Y`'s recent-press highlight |
| **Full-canvas clear** | None assigned | No button clears the canvas |
| **USB Serial (`115200` baud)** | `?` / `status`, `H` / `overlay` | Bounded serial reads (`<= 32` bytes/loop), non-blocking status query and session overlay toggle; no audio or radio |

## Architecture, Developer HUD, and Latency Telemetry

- **Independent dual-task scheduling:** `SketchToyMain.cpp` separates the `10 ms` FreeRTOS I2C input task (`Wire` owned exclusively; ordered `SketchEngine::step` updates even during slow SPI transfers) from the `40 ms` (`25 Hz` target) display task. A short mutex (`stateMutex`) protects engine updates, frame snapshots and diagnostic state, never `renderDisplayFrame` or `u8g2->sendBuffer()`. Display deadlines catch up without burst frames, and redundant transfers are skipped by frame hash.
- **Separate persistent canvas:** `SketchCanvas` stores the `400 × 300` artwork (`15,000` bytes, 1 bit/pixel) completely separate from `DisplayFrame`, XOR cursor, and overlays.
- **On-screen developer HUD (`docs/APP-STATUS-BAR.md`):** Drawn **after** artwork using `TinyFont3x5` with a 1-pixel halo (no big opaque bar):
  - **Top rows:** `SKETCHTOY V0.1.2 2026-12-02`, right-aligned `BAT --` (unqualified), brush `SZ:<1..31> <SHAPE> <DRAW|ERASE>` (or `SZ:<eff>(<base>) <SHAPE> BOLD` in bold mode), and live `<N>FPS R:<N>MS`.
  - **Bottom-left (Adafruit `0x50`):** `PAD:ON/OFF`, live left-stick arena dot, raw `X`/`Y` (`pin 14`/`15`) `0..1023` counts, `L:ERASE`/`L:IDLE` indicator, and all 6 mapped buttons (`SEL`, `STR`, `X`, `Y`, `A`, `B`) distinguishing **idle** (hollow single frame), **held** (solid black fill), and **recent press** (`< 350 ms`, double-ring outline).
  - **Bottom-center (Timing):** `XFER LAT O/N/MAX` (oldest sample since prior completed frame / newest sample / worst observed sample-to-transfer-completion latency `ms`), `XGAP / RND MAX` (worst completed transfer-to-transfer gap `ms`, which includes idle/coalesced-skip intervals when no frame changed / worst render+transfer `ms`), and `CYC:<N> COAL:<N>` (worst 40 ms display cycle gap `ms` and coalesced input samples). Firmware latency runs from the input poll start through display-transfer completion, including the intervening I2C read and scheduling time. Physical movement-to-sample delay and LCD optical response remain unmeasured. The preview advances in virtual 10 ms steps, so transfer completion is rounded up to the next step; its timing is simulated rather than host wall-clock performance.
  - **Bottom-right (SparkFun `0x20`):** `STK:ON/OFF`, live right-stick arena dot (`vx = -decodeAxis(rawY)`, `vy = +decodeAxis(rawX)`), unrotated `X`/`Y` raw `0..1023` counts, `CLK:DRAW`/`CLK:BOLD` indicator, and `IGAP` (max input poll gap `ms`).
- **Panel driver & I2C:** Reuses `ST7305_U8g2.{h,cpp}` unchanged (`U8G2_R1`, `15,200` bytes, `304`-byte stride); `GPIO 46` stays `LOW` (audio off). I2C (`GPIO 13`/`14`, `100 kHz`, `4 ms` timeout) uses `0x20` contiguous 8-byte `0..7` reads (active-low `0x07`, freeze on short/failed read) and `0x50` Seesaw product `5743` (`250 µs` GPIO delay, `500 µs` ADC `0x09 / 0x15..0x16` delay, `>= 25 ms` debounce).

## Local Interactive Developer Preview (`127.0.0.1` only)

Exercises the **compiled native C++ production core** (`SketchControllers`, `SketchEngine`, `SketchScheduler`, `SketchRenderer`) via a local shared library compiled outside Git:

```sh
python3 projects/waveshare-rlcd-4.2/tools/preview_server.py --port 8765 --build-dir ../build/preview
# Prints: READY http://127.0.0.1:8765/
```

Includes pointer/touch controls for both sticks (`Arrows` or right pad = draw stick, `WASD` or left pad = erase stick), right stick click (`Space` / button) for bold, gamepad buttons, keyboard equivalents (`1`/`2`/`3` for `A`/`B`/`X` shape, `Y`/`H` HUD toggle, `[`/`]` or `-`/`=` size), an automated demo button, and simulated transfer latency controls (`27 ms` base + `100 ms` periodic stall every 5th frame), all clearly labeled **SIMULATED**. The layout adapts down to narrow mobile viewports without horizontal overflow while keeping a `600 × 450` desktop canvas, releases virtual inputs on `blur`/`pointercancel`, and applies a `40 ms` simulated minimum press pulse on virtual gamepad taps so sub-25 ms clicks clear debounce while preserving held vs. recent state.

## Host checks and external build

```sh
python3 projects/waveshare-rlcd-4.2/tools/check.py
python3 projects/waveshare-rlcd-4.2/tools/preview_server.py --self-test --capture-media ../previews --build-dir ../build/preview
python3 projects/waveshare-rlcd-4.2/tools/build_sketch.py --build-path ../build/sketchtoy --revision local
```

- **Target FQBN:** `esp32:esp32:esp32s3:FlashSize=16M,FlashMode=qio,PSRAM=opi,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=app3M_fat9M_16MB`
- **Dependencies:** Arduino-ESP32 `3.3.10`, U8g2 `2.35.30`. See [`THIRD-PARTY.md`](THIRD-PARTY.md) and [`LICENSE.vendor`](LICENSE.vendor).

## Historical device check — 0.1.0 — December 2, 2026 (`0.1.0` installed from `e33541d`)

A 22-second USB observation after installation showed a maximum input-poll gap of 10 ms, maximum render/transfer duration of 15 ms, maximum display-cycle gap of 47 ms, and maximum sampled-input-to-transfer latency of 57 ms. These are telemetry measurements from this short observation, not optical latency or a sustained active-drawing FPS benchmark. Completed-transfer gaps include intentional idle coalescing. Both controllers were online at every queried status; the gamepad error counter retained one earlier failed attempt, while the stick error count was zero. Physical shape/size/erase feel, stick direction and screen contrast remain for owner acceptance.

## Device check — 0.1.1 — December 2, 2026

Installed source `ce8fd35` rotates the SparkFun mapping and mini-stick dot 90° counterclockwise, with the gamepad at bottom left and joystick at bottom right. A 20-second USB check confirmed `tasks_ok=1`, `ready=1`, both controllers online and advancing transfers. Maximum input-poll gap was 10 ms, render/transfer time 15 ms, display-cycle gap 47 ms and sampled-input-to-transfer latency 46 ms. This was a short idle observation, not an active drawing/optical latency test. The gamepad retained one earlier failed attempt; stick errors were zero.

## Device check — 0.1.2 — December 2, 2026

Installed from `7c06716`. The 20-second idle USB check measured maximum input-poll gap **10 ms**, render/transfer duration **16 ms**, display-cycle gap **48 ms**, and sampled-input-to-transfer-completion latency **47 ms**. Both controllers were online with zero errors; the new gamepad analog reads were near center. Idle transfers were coalesced (2 FPS in the last reporting window, with an intentional 2-second transfer gap); this is not an active-drawing FPS benchmark. Optical latency and the physical direction/feel of the left stick remain unverified.

The [project guide](../../../sketch-toy/README.md) includes enclosure views and a reproducible animated smiley driven by simulated joystick/button inputs.
