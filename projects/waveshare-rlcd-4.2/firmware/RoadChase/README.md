# RoadChase — Waveshare ESP32-S3-RLCD-4.2

**`v0.2.0` installed (`2026-12-03`; source `1ca817e`) · `v0.2.1` host-verified & built candidate (`2026-12-03`, pending install) · Monochrome `400 × 300` top-down road action game for the OpenToy RLCD target (`Waveshare ESP32-S3-RLCD-4.2` + SparkFun Qwiic Joystick `0x20` + Adafruit Mini I2C Gamepad `#5743` at `0x50`).**

> [!NOTE]
> **Verification boundary:** `RoadChase v0.2.0` (`1ca817e`) is currently installed with exact app readback, tail padding and all outside-flash digests verified. Candidate **`v0.2.1`** (`2026-12-03`) passes `2,287,804` host/ASan checks, preview/WAV/contact-sheet checks, `jsc` input-queue tests, and ESP32-S3 compilation (`416,426` B flash, `45,252` B RAM), and is **pending installation**. Physical speaker loudness/quality, control feel, and optical motion remain owner acceptance checks. See [hardware evidence](../../VERIFICATION.md).

![RoadChase 1-bit top-down highway preview](../../docs/images/roadchase-demo.gif)

*Native C++ core and 1-bit renderer capture (`400 × 300`, host/synthetic timing): Creative mode forward fire, unlimited cycleable gadgets (`SMOKE`/`OIL`/`MISSILE`), protected `AUTO` tour across distinct 1-bit terrains (`HIGHWAY`, `LAKESIDE`, `RIVER BRIDGE`, `CANYON PASS`, `SNOW PASS`, `DOWNTOWN`), `ROUTE COMPLETE!` endless lap banner, `MODE_NORMAL` low-fuel warning, and session `Y` status-overlay toggle. Not camera footage from the physical RLCD.*

## Upstream reuse and provenance

RoadChase is a **1-bit top-down OpenToy adaptation of [`AGENT RUN`](https://github.com/williammorgansgrokbot/agent-run)** (`cyd/main/game_core.h` and state loop in `cyd/main/sketch.cpp` at commit `13a8ee1011f79fd86026bbe8818a5b3eee9a68ae`, `Copyright (c) 2026 William Morgan`, MIT License; see [`LICENSE.agent-run`](LICENSE.agent-run) and [`THIRD-PARTY.md`](THIRD-PARTY.md)). It is not a port of *Spy Hunter* and contains no proprietary ROMs, sprites, logos, or music.

- **Retained from `AGENT RUN`:** Bounded `40`-entity pool (`Ent`, `EType`), `Special` gadget slots (`OIL`, `SMOKE`, `MISSILE`), `Player` longitudinal/lateral `(a, b)` highway model across `4` lanes (`ROAD_L = -3.0 .. ROAD_R = 4.0`), `SCENE_LEN = 420` 6-zone progression with `+40` fuel checkpoint bonuses, `15,000`-point extra lives, `-500` score & `4 s` score-lock penalty for shooting civilians, `spawnTraffic()` difficulty ramp, `E_RAMMER` rear pursuit, `E_GUNNER` standoff pacing & rear `E_EBULLET` shots, `E_VAN` (`"W"` van) rear ammo/fuel handoff, `E_SMOKE`/`E_OIL` enemy spinout defense (`+100` pts), and car-to-car sideswipe bump physics.
- **Modified for OpenToy RLCD (`0.1.0` -> `0.2.0` -> `0.2.1` candidate):** Encapsulated into zero-allocation `RoadChaseGame` (`core/RoadChaseCore.h`) stepped at `10 ms` (`100 Hz`, `100 ms` stall clamp, `uint32_t` rollover-safe, fractional `scoreCarry` travel-score accumulator invariant across `10 ms`/`20 ms` slices and cleared on `noScoreT` penalty or `newGame()`, `kWorldRebaseSpan = 720.0f` coordinate rebasing preserving `routeLaps`); default human play runs invincible `MODE_CREATIVE` (no death/hull/life loss, `FUEL:INF`, unlimited gadget charges, `0.35 s` gadget cooldown, `SELECT` cycles `SMOKE -> OIL -> MISSILE` mid-run, no `-500`/`4 s` civilian score penalty, normal scene progression); after `30 s` without deliberate input (`TITLE`, `PLAY`, `PAUSE`, `HELP`; ignoring deadzone noise, disconnects, `Y` overlay toggle, and clock wrap), `0.2.1` `MODE_AUTO` launches a **protected sightseeing tour** (no death/hull/life loss, `FUEL:INF`, unlimited gadget defense with `1.20 s` bot cooldown and anti-spam guard, no forced spinout or off-road crash, skips pointless usable `"W"` van seeking, drives `~6.9 u/s` and shoots aligned enemies while avoiding civilians when practical, always showing `AUTO`, `TOUR X/6`, `INVINCIBLE`, and `INF` even when `Y` hides metadata; vs installed `0.2.0` where `AUTO` used classic damage/fuel rules); endless 6-area loop with `SCENE_LEN = 120.0f` (`~103–105 s` per full 6-area lap in `AUTO`), replacing `NIGHT RUN` (`D_NEON`) with visually distinct 1-bit **`LAKESIDE`** (`D_LAKE`, asymmetric right-shore open lake + ripples) alongside **`RIVER BRIDGE`** (`D_BRIDGE`, twin-side river + guardrails/piers), `CANYON PASS`, `SNOW PASS`, `DOWNTOWN`, and `HIGHWAY`, triggering a celebratory `ROUTE COMPLETE!` lap banner/chime without ending the endless run; tracks separate `creativeBestScore`/`creativeBestDistM` and `autoBestScore`/`autoBestDistM`; deliberate human stick/button input during `AUTO` starts a fresh `MODE_CREATIVE` run without triggering the takeover button twice. Also includes `ST_HELP`, original chunky 1-bit top-down sprites (`renderer/RoadChaseSprites.h`), always-visible `FUEL` + `[! LOW FUEL !]` warning (`MODE_NORMAL`), full-screen `APP-STATUS-BAR.md` haloed overlay, and dual-I2C `0x20`/`0x50` controller adapters.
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
| **Gamepad `Y` (`GPIO 2`)** | Press: Toggle `ROADCHASE V0.2.1 2026-12-03` / `BAT --` status overlay (session-only; physics & idle timer unchanged; `AUTO` badge remains visible during idle autoplay; installed `0.2.0` shows `V0.2.0`) | Same in all states |
| **Gamepad `START` (`GPIO 16`)** | Press: Pause (`PAUSE`) in human mode, or start fresh Creative run from `AUTO` | Start (`TITLE`/`HELP`), Resume (`PAUSE`), Retry (`OVER`) |
| **Gamepad `SELECT` (`GPIO 0`)** | Creative `PLAY`: cycle gadget `SMOKE → OIL → MISSILE` (`SELECT+START` chord ignored / reserved); `AUTO`: take over into fresh Creative run | `TITLE` ↔ `HELP`; Restart Creative from `PAUSE`; `TITLE` from `OVER` |
| **USB Serial (`115200` baud)** | `?` / `status`, `H` / `overlay` (bounded status query & session overlay toggle) | Same |

- **Idle autoplay (`MODE_AUTO`):** After `30.0 s` without deliberate stick deflection (`> 72`) or button edge (`TITLE`, `CREATIVE PLAY`, `PAUSE`, `HELP`), candidate `v0.2.1` launches protected endless sightseeing across all 6 distinct terrains (`HIGHWAY` → `LAKESIDE` → `RIVER BRIDGE` → `CANYON PASS` → `SNOW PASS` → `DOWNTOWN` + `ROUTE COMPLETE!` lap milestone without dying or restarting; `AUTO` indicator stays visible even when `Y` hides app metadata). Any deliberate human stick move or button press exits `AUTO` into a fresh `MODE_CREATIVE` run while keeping `creativeBest` and `autoBest` separate.
- **Failure handling:** Disconnected controllers, NACKs, short reads, wrong IDs (`!= 0x20` or `!= 5743`), or out-of-range Seesaw ADCs (`> 1023`) immediately neutralize stick axes and held masks (`1000 ms` offline retry backoff) without resetting the idle autoplay timer. Buttons held at boot or reconnect are latched out until physically released.

## Status overlay and future multi-app seam

- Follows [`docs/APP-STATUS-BAR.md`](../../../../docs/APP-STATUS-BAR.md) `v1.1`: the highway simulation and rendering occupy the full `400 × 300` native canvas regardless of overlay visibility, with `ROADCHASE V0.2.1 2026-12-03` (`V0.2.0` on installed hardware) and right-aligned `BAT --` drawn **after** the scene using a compact white contrast halo and no opaque reserved bar.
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
