# RoadChase — Waveshare ESP32-S3-RLCD-4.2

**`v0.1.0` (installed; source `16c9a0a`) · Created `2026-12-02` · Monochrome `400 × 300` top-down road action game for the OpenToy RLCD target (`Waveshare ESP32-S3-RLCD-4.2` + SparkFun Qwiic Joystick `0x20` + Adafruit Mini I2C Gamepad `#5743` at `0x50`).**

> [!NOTE]
> **Verification boundary:** `RoadChase v0.1.0` passes host unit/sanitizer tests (`2,010` checks), root OpenToy checks, native C++ local preview self-tests, and `Arduino-ESP32 3.3.10` + `U8g2 2.35.30` target compilation. Installed at the owner’s request on December 2 from source `16c9a0a`. Exact app readback, padding, and all outside-flash ranges passed; live USB checks confirm display/tasks ready and both controllers online with zero read errors. Physical display contrast, gameplay feel, and left-stick axis direction remain unverified. See [hardware evidence](../../VERIFICATION.md).

![RoadChase 1-bit top-down highway preview](../../docs/images/roadchase-demo.gif)

*Native C++ core and 1-bit renderer capture (`400 × 300`, host/synthetic timing): title, instructions, forward cannon takedowns, smoke-screen spinout defense, `"W"` supply-van handoff, and session `Y` status-overlay toggle. Not camera footage from the physical RLCD.*

## Upstream reuse and provenance

RoadChase is a **1-bit top-down OpenToy adaptation of [`AGENT RUN`](https://github.com/williammorgansgrokbot/agent-run)** (`cyd/main/game_core.h` and state loop in `cyd/main/sketch.cpp` at commit `13a8ee1011f79fd86026bbe8818a5b3eee9a68ae`, `Copyright (c) 2026 William Morgan`, MIT License; see [`LICENSE.agent-run`](LICENSE.agent-run) and [`THIRD-PARTY.md`](THIRD-PARTY.md)). It is not a port of *Spy Hunter* and contains no proprietary ROMs, sprites, logos, or music.

- **Retained from `AGENT RUN`:** Bounded `40`-entity pool (`Ent`, `EType`), `Special` gadget slots (`OIL`, `SMOKE`, `MISSILE`), `Player` longitudinal/lateral `(a, b)` highway model across `4` lanes (`ROAD_L = -3.0 .. ROAD_R = 4.0`), `SCENE_LEN = 420` 6-zone progression with `+40` fuel checkpoint bonuses, `15,000`-point extra lives, `-500` score & `4 s` score-lock penalty for shooting civilians, `spawnTraffic()` difficulty ramp, `E_RAMMER` rear pursuit, `E_GUNNER` standoff pacing & rear `E_EBULLET` shots, `E_VAN` (`"W"` van) rear ammo/fuel handoff, `E_SMOKE`/`E_OIL` enemy spinout defense (`+100` pts), and car-to-car sideswipe bump physics.
- **Modified for OpenToy RLCD:** Encapsulated into zero-allocation `RoadChaseGame` (`core/RoadChaseCore.h`) stepped at `10 ms` (`100 Hz`, `100 ms` stall clamp, `uint32_t` rollover-safe, fractional `scoreCarry` travel-score accumulator invariant across `10 ms`/`20 ms` slices and cleared on `noScoreT` civilian penalty or `newGame()`); added `ST_HELP` instructions screen, `3`-point `hull` armor per life, initial `SP_SMOKE` (`×3` charges), smoke neutralization of `E_EBULLET`, `distanceMeters`, LUT highway curvature, original chunky 1-bit top-down sprites (`renderer/RoadChaseSprites.h`), always-visible `FUEL:%` + non-color `[! LOW FUEL !]` (`<= 25%`) warning alongside gadget/ammo, full-screen `APP-STATUS-BAR.md` haloed overlay, and dual-I2C `0x20`/`0x50` controller adapters.
- **Omitted:** Coast boat stage (`E_EBOAT`/`E_TORPEDO`), 3D `E_HELI`/`E_BOMB`, RGB565 `TFT_eSPI` isometric strip renderer, `Bluepad32` Bluetooth stack, NVS writes, RGB LEDs, and I2S audio (`GPIO 46` PA stays `LOW`).

See [`ROADCHASE-RESEARCH-AND-PLAN.md`](../../docs/ROADCHASE-RESEARCH-AND-PLAN.md) for the complete primary-source candidate survey and design notes.

## Controls

| Input | Gameplay (`PLAY`) | Title / Instructions / Pause / Game Over |
| --- | --- | --- |
| **Adafruit Gamepad Stick (`0x50`, left)** | Analog Steer (`vx = -axis(raw14)`) + Speed (`-vy`, `raw15`); primary Steer when both sticks deflect | — |
| **SparkFun Qwiic Joystick (`0x20`, right)** | Analog Steer (`vx = -axis(rawY)`) + Speed (`-vy`, `rawX`); primary Speed when both sticks deflect | — |
| **Gamepad `A` (`GPIO 5`) or Right Stick Click (`0x20` `reg 7`)** | Hold: Forward twin cannons (`0.14 s` cadence) | Fresh press on Title / Instructions / Game Over: Start / Retry |
| **Gamepad `B` (`GPIO 1`)** | Hold: Hard brake | Press on Instructions: Back to Title |
| **Gamepad `X` (`GPIO 6`)** | Press: Deploy special gadget (`SMOKE` initial `×3`, or `OIL`/`MISSILE` from `"W"` van) | — |
| **Gamepad `Y` (`GPIO 2`)** | Press: Toggle `ROADCHASE V0.1.0 2026-12-02` / `BAT --` status overlay (session-only; physics unchanged) | Same in all states |
| **Gamepad `START` (`GPIO 16`)** | Press: Pause (`PAUSE`) | Start (`TITLE`/`HELP`), Resume (`PAUSE`), Retry (`OVER`) |
| **Gamepad `SELECT` (`GPIO 0`)** | — (no mid-run reset; `SELECT+START` chord ignored / reserved for future suite menu) | `TITLE` ↔ `HELP`; Restart from `PAUSE`; `TITLE` from `OVER` |
| **USB Serial (`115200` baud)** | `?` / `status`, `H` / `overlay` (bounded status query & session overlay toggle) | Same |

- **Failure handling:** Disconnected controllers, NACKs, short reads, wrong IDs (`!= 0x20` or `!= 5743`), or out-of-range Seesaw ADCs (`> 1023`) immediately neutralize stick axes and held masks (`1000 ms` offline retry backoff). Buttons held at boot or reconnect are latched out until physically released.

## Status overlay and future multi-app seam

- Follows [`docs/APP-STATUS-BAR.md`](../../../../docs/APP-STATUS-BAR.md) `v1.1`: the highway simulation and rendering occupy the full `400 × 300` native canvas regardless of overlay visibility, with `ROADCHASE V0.1.0 2026-12-02` and right-aligned `BAT --` drawn **after** the scene using a compact white contrast halo and no opaque reserved bar.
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
