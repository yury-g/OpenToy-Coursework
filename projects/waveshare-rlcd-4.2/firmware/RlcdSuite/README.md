# RlcdSuite — Waveshare RLCD 4.2 App Switcher (`v0.2.0`)

**`v0.2.0` (`2026-12-03`, host-verified & target-compiled, installation pending) · Combines real `RoadChase` (`v0.2.1`), `Eyes 1` (`v0.2.1`), and `Dither Gallery` (`v0.1.0`) adapters behind one shared `ST7305` `400 × 300` display, dual-I2C controller bus (`0x20` + `0x50`) + `KEY` (`GPIO 18`), and ES8311 DAC audio lifecycle.**

> [!NOTE]
> **Status boundary:** Standalone [`RoadChase v0.2.1`](../RoadChase/README.md) (`2bd93bd`) was the last installation verified prior to Dither Gallery ownership handoff. `RlcdSuite v0.2.0` is a compiled 3-app image verified offline on host (C++/ASan/UBSan + isolated preview); physical installation, live USB/I2C acceptance, speaker loudness, and optical RLCD contrast checks remain pending. Unavailable targets (`SketchToy`, music players) are not exposed as selectable entries.

## Hosted apps

1. **`ROADCHASE` (`0.2.1`, MIT / `AGENT RUN` MIT adaptation):** Hosted via unchanged `RoadChaseScheduler` + `renderDisplayFrame`. Default human `MODE_CREATIVE` + `30 s` idle protected 6-terrain `MODE_AUTO` tour + ES8311 DAC speaker music/SFX. Leaving `ROADCHASE` pauses active `MODE_CREATIVE` play (`ST_PAUSE`) and freezes `RoadChaseAdapter`'s virtual clock so timers/idle counters never jump while browsing Menu, `EYES 1`, or `DITHER`; returning via Menu `A`/`START` or `B` preserves paused score, distance, laps, and Pause audio settings without replaying stale voices/SFX.
2. **`EYES 1` (`0.2.1`, MIT OpenToy `Companion` + `NativeEyes`):** Hosted via `EyesAdapter` calling canonical `feather_face::Companion` and `rlcd_eyes::renderNative(..., header=false)` decoded pixel-for-pixel into display-owned `SuiteRenderScratch` (`black` background, `white` eyes / 2× pupils), keeping audio quiet in Menu and `EYES 1`.
3. **`DITHER` (`0.1.0`, OpenToy port of Yury Gitman's *OLED Dither Browser*, Feb 2026):** Hosted via `DitherSuiteAdapter` inside PSRAM-allocated `SuiteRenderScratch::ditherEngine` (~`1.08 MB`, checked explicitly on init with explicit `MEM ALLOC FAILED` fallback if allocation fails). Evaluates all 8 procedural effects across native `400 × 300` pixels with all 9 native 1-px dither algorithms, virtual-clock suspend/resume without catchup, preserved effect/algorithm/parameters/playing state across switches, and speaker audio muted (`ES8311` muted + PA gated quiet via audio generation sync).

## Controls (`0x50` + `0x20` + `KEY` `GPIO 18`)

| Input | Suite Menu (`ROUTE_MENU`) | In `ROADCHASE` | In `EYES 1` | In `DITHER` (`Dither Gallery`) |
| --- | --- | --- | --- | --- |
| **Left Stick (`0x50`)** | Up/Down: select app (`240 ms` repeat) | Steer / accelerate | Look / pupil gaze | L/R: Effect (`8`), U/D: Algo (`9`) |
| **Right Stick (`0x20`)** | Up/Down: select app (`240 ms` repeat) | Aim / fire / look | Look / pupil gaze | U/D: Select Param, L/R: Adjust Param · Click: Reset params |
| **`A` / Right Click** | Launch highlighted app | Fire / Start / Retry | `A`: Happy · Click: Both-eye reaction | Play / Pause (or Activate inside Dither menu) |
| **`B`** | Return to active app (`hasReturnApp`) | Hard brake / Pause Mute | Both-eye poke reaction | Randomize current effect parameters (or Back in Dither menu) |
| **`X`** | — | Deploy gadget / Pause Music | Surprised mood (`SELECT+X`: wink) | Toggle Autoplay (default **OFF**) |
| **`START`** | Launch highlighted app | Play / Pause / Resume | Lid squint modifier | Step / hold with `SELECT` for Menu |
| **`SELECT`** | — | Help / Cycle gadget / Restart | Cycle personality (`CURIOUS`/`DREAMY`/`CHEEKY`) | Solo tap (centered sticks): open Dither Common Menu (`Apps` switches between `ROADCHASE`, `EYES 1`, `DITHER`) |
| **`SELECT + START` (~`0.8 s`, centered)** | Return to active app (latched) | Open Suite Menu (consumes solo edges) | Open Suite Menu (consumes solo edges) | Open Suite Menu (consumes solo edges) |
| **`Y`** | Toggle `RLCD SUITE V0.2.0` / `BAT --` HUD | Toggle `ROADCHASE V0.2.1` / `BAT --` HUD | Toggle `EYES 1 V0.2.1` / `BAT --` HUD | Toggle `DITHER V0.1.0` / `BAT --` HUD (global; no double toggle) |
| **Onboard `KEY` (`GPIO 18`)** | Short press: Next app · `0.8 s` hold: Launch | `0.8 s` hold: Open Suite Menu | `0.8 s` hold: Open Suite Menu | Short press: Next Effect · `0.8 s` hold: Open Suite Menu |

- **Reserved recovery pins:** Hardware `BOOT` (`GPIO 0`) and `RESET` are never sampled. Seesaw `SELECT` (`kPinSelect = 0`) is on the I2C `0x50` expander, not MCU `GPIO 0`.
- **Cold-boot, wrap & disconnect safety:** Cold-boot held buttons, controller disconnects/reconnects, and menu/app transitions latch held buttons (and deflected Dither sticks on entry) until neutral/released and advance chord timers using modular `uint32_t` subtraction across `millis()` rollover.

## Bounded Serial Developer Protocol (`115200` baud)

These commands are **explicitly synthetic USB test hooks** (never physical controller evidence). Every command is newline-terminated, bounded (`<= 63` bytes via `SuiteSerialFramer`, max `48` bytes drained per loop), routed under `stateMutex`, and returns deterministic `ACK ...` or `ERR ...` (overlong lines discard the entire line with `ERR overflow` without prefix execution):

- `?` / `status` — emits single-line telemetry (`RLCD_SUITE`, `route`, `dither` effect/algo/play/auto/params, `dg_psram_ok`, `free_psram`, I2C/display/audio stats).
- `H` / `overlay [0|1|show|hide]` — toggles or sets global status/HUD overlay visibility.
- `menu` — opens `ROUTE_MENU` safely (suspending any active app cleanly).
- `app <roadchase|eyes1|dither>` — launches the named real app cleanly via `SuiteRouter`.
- `dither effect <0..7|name>` (`ocean`, `plasma`, `noise`, `rain`, `stars`, `spiral`, `life`, `waveform`) — switches effect.
- `dither algo <0..8|name>` (`bayer2`, `bayer4`, `bayer8`, `floyd`, `atkinson`, `stochastic`, `bluenoise`, `halftone`, `threshold`) — switches dither algorithm.
- `dither param <idx> <val>` — validates active parameter index and range `[min, max]`, returning `ERR range` if out of bounds.
- `dither play` / `dither pause` / `dither autoplay <0|1|on|off>` / `dither randomize` / `dither status` — controls or queries `Dither Gallery`.

## External build & navigation preview (never upload / never commit binaries)

```sh
CXX="clang++ -isysroot $(xcrun --show-sdk-path)" python3 projects/waveshare-rlcd-4.2/tools/check.py
CXX="clang++ -isysroot $(xcrun --show-sdk-path)" python3 projects/waveshare-rlcd-4.2/tools/rlcd_suite_preview.py --self-test --capture-media ../previews-suite --build-dir ../build/suite-preview
python3 projects/waveshare-rlcd-4.2/tools/build_rlcd_suite.py --build-path ../build/suite-gallery --revision local
```
