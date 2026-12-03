# RLCD Eyes and app changes

## RoadChase 0.2.0 — 2026-12-03 (built & host-verified candidate; physically installed remains 0.1.0 at `16c9a0a`)

Add casual-play modes, idle autoplay fixes, coordinate/timer rebasing, and built-in ES8311 speaker audio to `RoadChase` (`firmware/RoadChase/`): default invincible `MODE_CREATIVE` human play (`FUEL:INF`, unlimited gadget charges, `0.35 s` gadget cooldown, `SELECT` mid-run `SMOKE → OIL → MISSILE` cycling, no civilian `-500`/`4 s` score freeze, full zone/scene progression); `30 s` idle entry into real `MODE_AUTO` autonomous driving with usable W-van closing/docking, bot special cooldown (`1.2 s` + active-cloud guard), separate `creativeBest` / `autoBest` tracking, `2.5 s` Game Over auto-restart, persistent `AUTO` display tag, and immediate fresh-run human takeover; indefinite coordinate/time rebasing for continuous sessions; and output-only `16 kHz` stereo ES8311 DAC audio (`BCLK 9`, `LRCLK 45`, `DOUT 8`, `MCLK 16`, `0x18`, `GPIO 46` PA kept `LOW` if init fails, no ES7210 mic init) running an original A-Dorian chiptune loop + SFX synthesizer in a dedicated FreeRTOS task with default volume `2/10`, Music ON, Pause volume/mute/music controls (`STK UP/DN`, `B` Mute, `X` Music), session preservation across `newGame()` / `MODE_AUTO`, and readonly `AUDIO` serial telemetry. Passes `918,085` host/sanitizer assertions, `jsc` preview input-queue check, local preview self-test with `16 kHz` WAV synthesis check, and `Arduino-ESP32 3.3.10` build (`414,898` B flash, `45,236` B RAM). Installation, audible speaker test, and physical controller/display verification remain pending.

## RoadChase 0.1.0 — 2026-12-02 (installed; source `16c9a0a`)

Add `RoadChase` (`firmware/RoadChase/`), a `400 × 300` 1-bit top-down road action game adapted from MIT-licensed `AGENT RUN` (`cyd/main/game_core.h` at `13a8ee1011f79fd86026bbe8818a5b3eee9a68ae`, `Copyright (c) 2026 William Morgan`). Separates `10 ms` I2C input/simulation (`0x20` SparkFun Qwiic Joystick + `0x50` Adafruit Seesaw Gamepad `#5743`, disconnect neutralization, boot/reconnect held-button latching) from `40 ms` `ST7305_U8g2` (`U8G2_R1`) rendering/transfers, draws post-scene haloed `ROADCHASE V0.1.0 2026-12-02` + `BAT --` with session-only `Y` toggle (`APP-STATUS-BAR.md` `v1.1`), keeps `GPIO 46` speaker PA `LOW`, and adds `tools/build_roadchase.py`, `tools/roadchase_preview_server.py` (localhost `8771`), and `tests/roadchase_test.cpp`. Installed on December 2 with app-only readback, padding/outside-flash verification and live display/controller checks. SketchToy `0.1.2` is saved for restoration. Physical gameplay acceptance remains pending.

## 0.2.1 — 2026-11-17 (source candidate; parked hardware remains 0.2.0)

Replace the hollow empty-battery rectangle icon in `drawHeader()` with explicit neutral `BAT --` when unavailable/stale and `BAT X.XXV` when a fresh calibrated voltage sample is valid. Never invent SOC percentage or firmware charge state.

## 0.2.0 — 2026-11-17

Native-resolution analytic eye contours replace four-times bitmap enlargement on this target. Black background, light eye shapes/dark enlarged pupils, and light status ink match the owner’s requested polarity. Existing pose/personality/reaction behavior and controller initialization remain unchanged; the historical pixel renderer stays preserved. No grayscale or dithering claim. Add calibrated battery sample/failure/freshness/timing diagnostics while retaining genuine volts or unknown in the header. Source comparisons and animation are recorded in docs/NATIVE-RENDERING.md. Replace normal-play BOOT mappings with the GPIO18 KEY short/hold menu profile: short reaction, 0.8-second hold Menu, short Next/hold Select, explicit Back, per-eye actions and reversible performance mode. Header/telemetry share voltage formatting and treat readings older than five seconds as unavailable.

## 0.1.1 — 2026-11-17

Move application entry points from the sketch into an ordinary C++ translation unit. On this Mac, Arduino's prototype preprocessing inserted calls to setup/loop inside setup, causing recursive startup and a live boot panic in0.1.0. The generated sketch and decoded backtrace establish the cause. Shared animation, button behavior and display drivers are unchanged. Rebuild and real boot verification required; host geometry tests alone did not detect this toolchain failure.

## 0.1.0 — 2026-11-17 — failed live boot, superseded

First RLCD adapter, shared personalities/large pupils/reactions, native mono packing, button mapping, voltage header and session performance toggle. Host checks and build passed; original backups and bounded write verified. Failed on live boot due to generated startup recursion. Do not install this checkpoint.
