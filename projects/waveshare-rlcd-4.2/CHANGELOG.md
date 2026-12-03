# RLCD app changes

## SketchToy 0.1.2 — 2026-12-02 (installed)

Installed from `7c06716`; app readback, padding and outside-flash verification pass. Live USB confirms display/tasks and both controllers online with zero errors. See the firmware guide for measured timing and remaining physical acceptance.

- Preserve SparkFun (`0x20`, right stick) horizontal `vx = -decodeAxis(rawY)` and fix vertical ONLY to `vy = +decodeAxis(rawX)` (`dy` positive on right HUD dot, raw `X`/`Y` diagnostics preserved).
- Read Adafruit Seesaw Gamepad (`0x50`, product `5743`, left stick) analog pins `14` (`0x09, 0x15`) X and `15` (`0x09, 0x16`) Y with `500 µs` delay (`vx = -decodeAxis(raw14)`, `vy = +decodeAxis(raw15)`, deadzone `72`): left stick motion selects `ERASE` (using chosen base size and taking priority when both sticks move), centered left resumes right-stick `DRAW`, and holding right stick click (`reg 0x07`) enters temporary `BOLD` mode (`2×` width capped at `31 px`, preserving base size on release; no stationary phantom dots).
- Update bottom-left HUD (`PAD:ON/OFF`, live left-stick arena, raw `X`/`Y`, `L:ERASE`/`L:IDLE`, all 6 buttons), top row `BOLD`/effective size readout, dual-stick browser preview (`WASD` + left pad, `Arrows` + right pad, `Space` bold), host/preview tests, and external target compilation (`0.1.2` installed and USB-verified).

## SketchToy 0.1.1 — 2026-12-02 (historical installation)

App-only installation from `ce8fd35` passed flash readback/padding/outside-range verification and live version/task/controller checks. The prior 0.1.0 image remains backed up; owner screen/direction acceptance is pending.

- Rotate SparkFun Qwiic Joystick (`0x20`) screen-velocity mapping `90°` counterclockwise (`vx = -decodeAxis(rawY)`, `vy = -decodeAxis(rawX)`: previous right→up, up→left, left→down, down→right) and apply the same `90°` counterclockwise transform to the HUD stick arena dot while keeping raw `X`/`Y` readouts and active-low click-to-erase (`reg 0x07`) unchanged.
- Swap the bottom HUD controller diagrams to match physical layout: miniature Adafruit Seesaw Gamepad (`0x50`) on bottom-left (`x=8`), timing readout shifted to bottom-center (`x=154`), and miniature SparkFun Qwiic Joystick (`0x20`) on bottom-right (`x=302`).
- Align `SketchToy` metadata (`0.1.1`, `2026-12-02`), browser preview stick controls, and cardinal/neutral/click-erase regression coverage (`tests/sketchtoy_test.cpp`); host tests, preview self-test, and external target compilation pass. Hardware remains on `0.1.0` (`e33541d`) until coordinator verification.

## SketchToy 0.1.0 — 2026-12-02 (host-tested, compiled and installed)

App-only installation from `e33541d` passed image/padding/outside-flash verification and live USB/display-task/controller checks; prior music image and original backups preserved. Owner visual/control acceptance remains pending.

Add separate [SketchToy](firmware/SketchToy/README.md) (`projects/waveshare-rlcd-4.2/firmware/SketchToy`) for the assembled OpenToy Retro Mini / Waveshare ESP32-S3-RLCD-4.2:
- Portable C++ core (`SketchCanvas`, `SketchBrush`, `SketchControllers`, `SketchEngine`, `SketchScheduler`, `SketchRenderer`) with bit-packed persistent `400 × 300` canvas separated from display framebuffer, XOR cursor, and compact haloed developer HUD (`SKETCHTOY V0.1.0 2026-12-02`, `BAT --`, brush size/shape/mode, miniature SparkFun `0x20` stick + `UNUSED` Adafruit pad stick + 6 button held/recent states, `FPS`, `render ms`, `displayMaxGap`, `inputMaxGap`, and oldest/latest sample-to-transfer latency).
- Independent `10 ms` FreeRTOS input task and `40 ms` display task synchronized by a short engine/snapshot-state mutex (`SketchSnapshot`) with deadline catch-up without burst and `<= 32` bytes/loop serial cap.
- Unchanged `ST7305_U8g2` driver (`U8G2_R1`, `15,200` bytes, `304`-byte stride) with retained Apache-2.0 vendor license (`LICENSE.vendor` / `THIRD-PARTY.md`).
- SparkFun Qwiic Joystick (`0x20`, contiguous `0..7` read, `0x07` active-low click-to-erase, freeze on failed read, reconnect suppression) and Adafruit Seesaw Gamepad (`0x50` product `5743`, `>= 25 ms` debounce, `SELECT`/`START` size `1..31`, `A`/`B`/`X` shapes, `Y` session-only HUD toggle).
- Host ASan/UBSan suite (`tests/sketchtoy_test.cpp`), localhost C++ preview server (`tools/preview_server.py`), deterministic PNG/GIF capture, and external target build (`tools/build_sketch.py`). Physical device testing pending.

## RLCD Eyes 0.2.1 — 2026-11-17 (source candidate; parked hardware remains 0.2.0)

Replace the hollow empty-battery rectangle icon in `drawHeader()` with explicit neutral `BAT --` when unavailable/stale and `BAT X.XXV` when a fresh calibrated voltage sample is valid. Never invent SOC percentage or firmware charge state.

## 0.2.0 — 2026-11-17

Native-resolution analytic eye contours replace four-times bitmap enlargement on this target. Black background, light eye shapes/dark enlarged pupils, and light status ink match the owner’s requested polarity. Existing pose/personality/reaction behavior and controller initialization remain unchanged; the historical pixel renderer stays preserved. No grayscale or dithering claim. Add calibrated battery sample/failure/freshness/timing diagnostics while retaining genuine volts or unknown in the header. Source comparisons and animation are recorded in docs/NATIVE-RENDERING.md. Replace normal-play BOOT mappings with the GPIO18 KEY short/hold menu profile: short reaction, 0.8-second hold Menu, short Next/hold Select, explicit Back, per-eye actions and reversible performance mode. Header/telemetry share voltage formatting and treat readings older than five seconds as unavailable.

## 0.1.1 — 2026-11-17

Move application entry points from the sketch into an ordinary C++ translation unit. On this Mac, Arduino's prototype preprocessing inserted calls to setup/loop inside setup, causing recursive startup and a live boot panic in0.1.0. The generated sketch and decoded backtrace establish the cause. Shared animation, button behavior and display drivers are unchanged. Rebuild and real boot verification required; host geometry tests alone did not detect this toolchain failure.

## 0.1.0 — 2026-11-17 — failed live boot, superseded

First RLCD adapter, shared personalities/large pupils/reactions, native mono packing, button mapping, voltage header and session performance toggle. Host checks and build passed; original backups and bounded write verified. Failed on live boot due to generated startup recursion. Do not install this checkpoint.
