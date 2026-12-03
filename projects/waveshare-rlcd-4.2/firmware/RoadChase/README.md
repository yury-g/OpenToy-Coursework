# RoadChase — Waveshare ESP32-S3-RLCD-4.2

**`v0.2.0` candidate (`2026-12-03`; built & host-verified, not yet installed) · Physically installed: `v0.1.0` (source `16c9a0a`, `2026-12-02`) · Monochrome `400 × 300` top-down road action game for the OpenToy RLCD target (`Waveshare ESP32-S3-RLCD-4.2` + SparkFun Qwiic Joystick `0x20` + Adafruit Mini I2C Gamepad `#5743` at `0x50`).**

> [!NOTE]
> **Verification boundary:** Hardware currently has `RoadChase v0.1.0` (`16c9a0a`) installed from December 2 (app readback, padding, outside-flash digests, live display/tasks ready, and `0x20`/`0x50` online with zero read errors passed). Source `v0.2.0` (`2026-12-03`) adds default invincible Creative mode (`MODE_CREATIVE`), idle `30 s` → autonomous `MODE_AUTO` driver (including usable W-van docking, bot special cooldown, and long-run coordinate/timer rebasing), built-in ES8311 DAC speaker audio (`16 kHz` stereo SFX + original chiptune music at default quiet volume `2/10` with Pause controls, linear multi-voice mix headroom, silence-before-PA startup gating, bounded short-write backoff/shutdown, and `UINT32_MAX` wrap-safe event sync), `918,085` host/sanitizer assertions (`30+ min` Creative & Auto sessions + WAV/synth/mute/driver tests), `jsc` preview-input queue tests, native local preview self-tests + WAV export, and `Arduino-ESP32 3.3.10` + `U8g2 2.35.30` target compilation (`414,898` B flash, `45,236` B RAM); `v0.2.0` installation, audible speaker output, physical display contrast, gameplay feel, and left-stick axis direction remain pending. See [hardware evidence](../../VERIFICATION.md).

![RoadChase 1-bit top-down highway preview](../../docs/images/roadchase-demo.gif)

*Native C++ core and 1-bit renderer capture (`400 × 300`, host/synthetic timing): Creative mode forward fire, unlimited cycleable gadgets (`SMOKE`/`OIL`/`MISSILE`), autonomous `AUTO` driving & low-fuel warning, and session `Y` status-overlay toggle. Not camera footage from the physical RLCD.*

## Upstream reuse and provenance

RoadChase is a **1-bit top-down OpenToy adaptation of [`AGENT RUN`](https://github.com/williammorgansgrokbot/agent-run)** (`cyd/main/game_core.h` and state loop in `cyd/main/sketch.cpp` at commit `13a8ee1011f79fd86026bbe8818a5b3eee9a68ae`, `Copyright (c) 2026 William Morgan`, MIT License; see [`LICENSE.agent-run`](LICENSE.agent-run) and [`THIRD-PARTY.md`](THIRD-PARTY.md)). It is not a port of *Spy Hunter* and contains no proprietary ROMs, sprites, logos, or music.

- **Retained from `AGENT RUN`:** Bounded `40`-entity pool (`Ent`, `EType`), `Special` gadget slots (`OIL`, `SMOKE`, `MISSILE`), `Player` longitudinal/lateral `(a, b)` highway model across `4` lanes (`ROAD_L = -3.0 .. ROAD_R = 4.0`), `SCENE_LEN = 420` 6-zone progression with `+40` fuel checkpoint bonuses, `15,000`-point extra lives, `-500` score & `4 s` score-lock penalty for shooting civilians, `spawnTraffic()` difficulty ramp, `E_RAMMER` rear pursuit, `E_GUNNER` standoff pacing & rear `E_EBULLET` shots, `E_VAN` (`"W"` van) rear ammo/fuel handoff, `E_SMOKE`/`E_OIL` enemy spinout defense (`+100` pts), and car-to-car sideswipe bump physics.
- **Modified for OpenToy RLCD (`0.1.0` -> `0.2.0`):** Encapsulated into zero-allocation `RoadChaseGame` (`core/RoadChaseCore.h`) stepped at `10 ms` (`100 Hz`, `100 ms` stall clamp, `uint32_t` rollover-safe, fractional `scoreCarry` travel-score accumulator invariant across `10 ms`/`20 ms` slices and cleared on `noScoreT` penalty or `newGame()`); default human play runs invincible `MODE_CREATIVE` (no death/hull/life loss, `FUEL:INF`, unlimited gadget charges, `0.35 s` gadget cooldown, `SELECT` cycles `SMOKE -> OIL -> MISSILE` mid-run, no `-500`/`4 s` civilian score penalty, normal scene progression); after `30 s` without deliberate input (`TITLE`, `PLAY`, `PAUSE`, `HELP`; ignoring deadzone noise, disconnects, `Y` overlay toggle, and clock wrap), `MODE_AUTO` launches an autonomous lane/combat driver under normal fuel/damage/penalty rules with automatic `2.5 s` retry on Game Over and a visible `AUTO` label even when metadata overlay is hidden; tracks separate `creativeBestScore`/`creativeBestDistM` and `autoBestScore`/`autoBestDistM` so idle AUTO never overwrites human bests; deliberate human stick/button input during `AUTO` starts a fresh `MODE_CREATIVE` run without triggering the takeover button twice. Also includes `ST_HELP`, original chunky 1-bit top-down sprites (`renderer/RoadChaseSprites.h`), always-visible `FUEL` + `[! LOW FUEL !]` warning (`AUTO`/`NORMAL`), full-screen `APP-STATUS-BAR.md` haloed overlay, and dual-I2C `0x20`/`0x50` controller adapters.
- **Added for OpenToy RLCD `v0.2.0` audio (`audio/`):** Built-in `16 kHz` stereo speaker synthesizer (`RoadChaseAudio.h`) + output-only ES8311 DAC driver (`RcldEs8311Audio.h`: `BCLK 9`, `LRCLK 45`, `DOUT 8`, `DIN -1`, `MCLK 16`, `0x18` DAC sequence only without ES7210 mic init, `GPIO 46` PA kept `LOW` if init fails so game tasks continue without aborting). Quiet session default volume `2/10`, Music ON, strict mixing headroom + gain slewing + exact-zero mute, dedicated Core-0 `audioTask` fed by bounded `16`-slot event ring without blocking I2C/SPI/physics, Pause menu volume/mute/music controls preserved across restarts and `MODE_AUTO` takeovers, and readonly `AUDIO` serial telemetry line.
- **Omitted:** Coast boat stage (`E_EBOAT`/`E_TORPEDO`), 3D `E_HELI`/`E_BOMB`, RGB565 `TFT_eSPI` isometric strip renderer, `Bluepad32` Bluetooth stack, NVS writes, RGB LEDs, `AGENT RUN` I2S audio, and onboard microphones / ES7210 capture.

See [`ROADCHASE-RESEARCH-AND-PLAN.md`](../../docs/ROADCHASE-RESEARCH-AND-PLAN.md) for the complete primary-source candidate survey and design notes.

## Controls

| Input | Gameplay (`PLAY`) | Title / Instructions / Pause / Game Over |
| --- | --- | --- |
| **Adafruit Gamepad Stick (`0x50`, left)** | Analog Steer (`vx = -axis(raw14)`) + Speed (`-vy`, `raw15`); primary Steer when both sticks deflect | In `PAUSE`: Up/Down adjusts volume (`0..10`, bounded repeat) |
| **SparkFun Qwiic Joystick (`0x20`, right)** | Analog Steer (`vx = -axis(rawY)`) + Speed (`-vy`, `rawX`); primary Speed when both sticks deflect | In `PAUSE`: Up/Down adjusts volume (`0..10`, bounded repeat) |
| **Gamepad `A` (`GPIO 5`) or Right Stick Click (`0x20` `reg 7`)** | Hold: Forward twin cannons (`0.14 s` cadence) | Fresh press on Title / Instructions / Game Over: Start / Retry (ignored in `PAUSE`) |
| **Gamepad `B` (`GPIO 1`)** | Hold: Hard brake | In `PAUSE`: Toggle Mute / restore last non-zero volume; on Instructions: Back to Title |
| **Gamepad `X` (`GPIO 6`)** | Press: Deploy selected gadget (unlimited `SMOKE` / `OIL` / `MISSILE` in Creative mode, `0.35 s` cooldown) | In `PAUSE`: Toggle Music ON/OFF; during `AUTO`: starts fresh Creative run |
| **Gamepad `Y` (`GPIO 2`)** | Press: Toggle `ROADCHASE V0.2.0 2026-12-03` / `BAT --` status overlay (session-only; physics & idle timer unchanged; `AUTO` badge remains visible during idle autoplay) | Same in all states |
| **Gamepad `START` (`GPIO 16`)** | Press: Pause (`PAUSE`) in human mode, or start fresh Creative run from `AUTO` | Start (`TITLE`/`HELP`), Resume (`PAUSE`), Retry (`OVER`) |
| **Gamepad `SELECT` (`GPIO 0`)** | Creative `PLAY`: cycle gadget `SMOKE → OIL → MISSILE` (`SELECT+START` chord ignored / reserved); `AUTO`: take over into fresh Creative run | `TITLE` ↔ `HELP`; Restart Creative from `PAUSE`; `TITLE` from `OVER` |
| **USB Serial (`115200` baud)** | `?` / `status`, `H` / `overlay` (bounded status query & session overlay toggle) | Same |

- **Idle autoplay (`MODE_AUTO`):** After `30.0 s` without deliberate stick deflection (`> 72`) or button edge (`TITLE`, `CREATIVE PLAY`, `PAUSE`, `HELP`), the road AI takes over under classic fuel/hull/life/penalty rules (`AUTO` indicator stays visible even when `Y` hides app metadata) and restarts `2.5 s` after Game Over. Any deliberate human stick move or button press exits `AUTO` into a fresh `MODE_CREATIVE` run while keeping `creativeBest` and `autoBest` separate.
- **Failure handling:** Disconnected controllers, NACKs, short reads, wrong IDs (`!= 0x20` or `!= 5743`), or out-of-range Seesaw ADCs (`> 1023`) immediately neutralize stick axes and held masks (`1000 ms` offline retry backoff) without resetting the idle autoplay timer. Buttons held at boot or reconnect are latched out until physically released.

## Status overlay and future multi-app seam

- Follows [`docs/APP-STATUS-BAR.md`](../../../../docs/APP-STATUS-BAR.md) `v1.1`: the highway simulation and rendering occupy the full `400 × 300` native canvas regardless of overlay visibility, with `ROADCHASE V0.2.0 2026-12-03` and right-aligned `BAT --` drawn **after** the scene using a compact white contrast halo and no opaque reserved bar.
- `Metadata.h` exports `kAppDescriptor` (`AppSuiteDescriptor`) alongside header-only `RoadChaseScheduler` / `renderDisplayFrame` entry points (`setOverlayVisible`, `overlayVisible`) so a future RLCD multi-app switcher can host `RoadChase` alongside other RLCD apps while preserving session Performance state without inventing a premature launcher today.

## Local preview, tests, and external build

All build outputs and captured media must point outside the Git checkout (port `8771` recommended on `127.0.0.1`; port `8769` is rejected). The browser preview preserves button/connection transitions in a FIFO, coalesces only axis changes, and prioritizes focus-loss neutral releases for `/api/input` updates with monotonic per-session sequence and server arrival-ticket ordering so a delayed request body cannot overwrite a `blur`/`visibilitychange`/`pagehide` neutral release, while reloads acquire a fresh `clientId` without lockout. Preview metrics are **host/synthetic** (for example, a backgrounded browser tab throttles timers and produces large transport/display gaps unrelated to ESP32-S3 hardware latency):

```sh
python3 projects/waveshare-rlcd-4.2/tools/check.py
node projects/waveshare-rlcd-4.2/tests/roadchase_input_queue_test.js
python3 projects/waveshare-rlcd-4.2/tools/roadchase_preview_server.py --self-test --capture-media ../previews --build-dir ../build/roadchase-preview-selftest
python3 projects/waveshare-rlcd-4.2/tools/roadchase_preview_server.py --port 8771 --build-dir ../build/roadchase-preview
python3 projects/waveshare-rlcd-4.2/tools/build_roadchase.py --build-path ../build/roadchase --revision local
```
