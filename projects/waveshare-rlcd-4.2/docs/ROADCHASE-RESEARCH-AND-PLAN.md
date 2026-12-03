# RoadChase — Upstream Survey and Porting Plan

Created: `2026-12-02`. Target: Waveshare `ESP32-S3-RLCD-4.2` (`400 × 300` 1-bit reflective `ST7305` LCD + SparkFun Qwiic Joystick `0x20` + Adafruit Mini I2C Gamepad `#5743` at `0x50`).

## 1. Primary-source survey of existing implementations

Each candidate repository below was inspected at its pinned commit and root license files rather than inferring reuse terms from public visibility.

| Candidate | Primary source & pinned commit | Inspected license status | Dependencies & runtime profile | ESP32-S3 `400 × 300` 1-bit RLCD assessment |
| --- | --- | --- | --- | --- |
| **`williammorgansgrokbot/agent-run`** | <https://github.com/williammorgansgrokbot/agent-run> (`main` @ `13a8ee1011f79fd86026bbe8818a5b3eee9a68ae`) | `LICENSE`: **MIT** (`Copyright (c) 2026 William Morgan`) for original code and assets; `cyd/THIRD_PARTY_LICENSES.txt` notes third-party libraries (`Bluepad32`, `TFT_eSPI`, `BTstack`, etc.) remain under their own licenses | `cyd/main/game_core.h` (`468` lines: bounded `40`-entity pool, road/traffic/weapons/lives/score logic in lines `24–288`; isometric `TFT_eSprite` strip renderer in lines `290–468`), `Bluepad32` Bluetooth input, I2S synth audio | **Selected for gameplay core reuse:** Permissive MIT license with original code and separable C++ gameplay logic (`EType`, `Ent[40]`, `Player`, `spawnTraffic`, `fireWeapons`, `update`, `overlap`, `E_CIV`/`E_RAMMER`/`E_GUNNER`/`E_VAN`/`E_SMOKE`/`E_OIL`). Its RGB565 isometric renderer (`game_gfx.h`), opaque `26 px` HUD bar, `Bluepad32` Bluetooth input, and I2S audio are replaced by normal target porting to `400 × 300` 1-bit top-down rendering and wired I2C controls. |
| **`jerzyszyjut/spy-hunter`** | <https://github.com/jerzyszyjut/spy-hunter> (`master` @ `6c12e246dd903492b83c7be067a83d70a148928e`) | No `LICENSE` file found at repository root (`404`; no verified reuse permission) | Desktop C++, bundled `SDL2-2.0.10`, `640 × 480` BMP surfaces (`auto.bmp`, `road.bmp`, `roadside.bmp`), file save states | **Not selected:** Absence of verified open-source license; desktop SDL2 surface blitter without enemy combat or defensive gadgets. |
| **`LightVirus/SpyHunterTribute`** | <https://github.com/LightVirus/SpyHunterTribute> (`master` @ `a6e13e03d4a92580f46d34e5bfcb643baf6a823f`) | No `LICENSE` file found at repository root (`404`; no verified reuse permission, and asset licensing in `Game/` is undocumented) | Desktop Windows C++ / SDL2 (`SDL2_image`, `SDL2_mixer`), external sprite sheets and audio files | **Not selected:** Absence of verified reuse permission for code and bundled assets; desktop SDL2 module architecture. |
| **`ZuzannaZawartka/Spy-Hunter`** | <https://github.com/ZuzannaZawartka/Spy-Hunter> (`main` @ `7904691c15cc28d70e5245a9bfb112f9eb200471`) | No `LICENSE` file found at repository root (`404`; no verified reuse permission) | Browser JavaScript / Vite web app (`npm run dev`) | **Not selected:** Absence of verified reuse permission and browser-only JS runtime. |
| **`coringao/roadfighter`** | <https://github.com/coringao/roadfighter> (`master` @ `ecfa9dd2658744f83a908f3bb0182273ea8c74c3`) | `LICENSE`: **GPL-2.0** (`GNU General Public License v2.0`) | Desktop C++, `SDL2`, `SDL2_image`, `SDL2_mixer`, `SDL2_ttf`, external color PNGs (`graphics/`) and audio (`sound/`) | **Not selected:** Combined distribution with GPL-2.0 code would carry GPL-2.0 copyleft obligations rather than MIT-only terms, and the desktop SDL2 *Road Fighter* gameplay lacks forward weapons and defensive smoke/oil gadgets. |
| **`rveilleux/ard-drivin`** | <https://github.com/rveilleux/ard-drivin> (`master` @ `78b6a0730878a622f3ca5b0c8fffd572507cd9b1`) | `LICENSE.txt`: **MIT** (`Copyright (c) 2018 Remi Veilleux and Louis-Philippe Guilbert`) | AVR ATmega32u4 (`ArduboyCoreRem` AVR SPI/port registers), `128 × 64` OLED, `ArduboyTones` | **Not selected:** Pseudo-3D behind-the-car racer without weapons/gadgets, `128 × 64` assets, and relies on 67 Hz temporal flicker + alternating dithering for 3-shade grayscale (`README.md`), unsuitable for `25 Hz` (`40 ms`) reflective LCD updates. |
| **`tonym128/ArduRacer`** | <https://github.com/tonym128/ArduRacer> (`master` @ `8a661c0fb50edc51eac80b0285b6dbbc1b6843e0`) | `LICENSE`: **MIT** (`Copyright (c) 2020 Tony Mamacos`) | C++ fixed-point (`fixpoint.h`), `ArdBitmap.h` (`128 × 64` 1-bit), optional `cross_sdl.cpp` | **Not selected:** Closed-circuit 4-way scrolling time-trial track racer (`8 × 8` tiles for `128 × 64`) without highway traffic, enemies, or weapons. |
| **`harbaum/galagino` / `jandelgado/galagino-max`** | <https://github.com/harbaum/galagino> (`main` @ `33ecd3707fe847f0335fff39f413093534d9fddf`) | No root `LICENSE` file found (`404`); requires user-supplied external arcade ROM archives (`roadf.zip`) | ESP32 Z80 arcade hardware emulator targeting `224 × 288` color `ILI9341` TFT + I2S audio | **Not selected:** Arcade emulator requiring external proprietary ROMs rather than native 1-bit `400 × 300` RLCD gameplay. |

### Engineering decision: Top-down 1-bit OpenToy adaptation of `AGENT RUN`

**`RoadChase`** (`appId = "road-chase"`, display name `ROADCHASE`, `v0.1.0`, created `2026-12-02`) is built by **reusing and adapting the MIT-licensed C++ gameplay core of `AGENT RUN`** (`williammorgansgrokbot/agent-run`, `cyd/main/game_core.h` lines `20–288` and state loop in `cyd/main/sketch.cpp` lines `221–232` at commit `13a8ee1011f79fd86026bbe8818a5b3eee9a68ae`, `Copyright (c) 2026 William Morgan`). RoadChase is a 1-bit top-down adaptation of `AGENT RUN` for OpenToy, not a port of *Spy Hunter* or any proprietary arcade ROM.

#### Retained, modified, and omitted upstream components

- **Retained from `AGENT RUN` (`cyd/main/game_core.h` @ `13a8ee1011f7`):**
  - Bounded `MAX_ENT = 40` entity array (`Ent`, `EType`: `E_CIV`, `E_RAMMER`, `E_GUNNER`, `E_VAN`, `E_OIL`, `E_SMOKE`, `E_BULLET`, `E_EBULLET`, `E_MISSILE`, `E_EXPL`), `Special` weapon/gadget slots (`SP_NONE`, `SP_OIL`, `SP_SMOKE`, `SP_MISSILE`), `Player` state (`a, b, speed, vb, spin, invuln, dead, fireCd, sp, ammo`), `GState`, and `rnd()`/`frand()`/`hash2()`/`clampf()` helpers.
  - Road-space coordinate model (`a` longitudinal travel, `b` lateral offset across `ROAD_L = -3.0f .. ROAD_R = 4.0f`, 4 lanes via `laneB(0..3)`), `SCENE_LEN = 420.0f` highway stage progression with `+40` fuel bonus and zone banners (`HIGHWAY`, `NIGHT RUN`, `RIVER BRIDGE`, `CANYON PASS`, `SNOW PASS`, `DOWNTOWN`), `fuel` drain, `15,000`-point extra-life awards, and `noScoreT` civilian-destruction penalty (`-500` score + `4 s` score freeze).
  - `spawnTraffic()` time-ramped traffic/enemy mix (`E_CIV` ahead, `E_RAMMER` overtaking from behind, `E_GUNNER` ahead), `E_VAN` `"W"` supply/weapon van rear-approach handoff (`+30` fuel, `+300` pts, `6` gadget ammo, accelerates away once used), `E_RAMMER` lateral pursuit AI, `E_GUNNER` standoff pacing + rear `E_EBULLET` shots when aligned, `E_SMOKE`/`E_OIL` spinout defense (`+100` pts), `overlap()` AABB hit detection, and car-to-car sideswipe bump physics (`vb` lateral impulse + off-road enemy takedowns).
- **Modified for RLCD (`RoadChase` `v0.1.0`):**
  - Wrapped file-scope `static` state into an instantiable, zero-heap-allocation C++14 `RoadChaseGame` struct (`core/RoadChaseCore.h`) stepped deterministically at `10 ms` (`100 Hz`, `100 ms` stall cap, `uint32_t` rollover-safe), with small POD snapshots (`RoadChaseSnapshot`) decoupling simulation from `40 ms` (`25 Hz`) SPI transfers.
  - Added `ST_HELP` (`Instructions` view), `hull` armor (`3` hull points per life so collisions/hits register visible progressive damage before losing a life), initial `SP_SMOKE` (`ammo = 3`) on start/respawn so defensive smoke is immediately available before the first `"W"` van, smoke neutralization of overlapping `E_EBULLET` shots, `distanceMeters` readout derived from `pl.a`, subtle deterministic LUT road curvature (`roadCenterScreenX(a)`), and explicit brake (`B`) input.
  - Replaced `TFT_eSPI` `480 × 320` RGB565 isometric strip drawing (`game_gfx.h` + opaque `26 px` HUD bar) with a full-bleed `400 × 300` 1-bit top-down renderer (`renderer/RoadChaseRenderer.h` + `RoadChaseSprites.h`) using chunky non-flicker silhouettes and post-scene `1 px`-haloed `TinyFont3x5` overlays (`ROADCHASE V0.1.0 2026-12-02` + `BAT --`, reversible session-only `Y` toggle) per `docs/APP-STATUS-BAR.md`.
  - Replaced `Bluepad32`, NVS `Preferences`, RGB LEDs, and I2S audio (`audio.h`) with wired `100 kHz` I2C `RoadChaseControllers` (`0x20` SparkFun Joystick + `0x50` Adafruit Seesaw Gamepad `#5743`), unchanged `ST7305_U8g2` (`U8G2_R1`, Apache-2.0), and `GPIO 46` speaker PA held `LOW`.
- **Omitted from `AGENT RUN`:**
  - Coast `boat` stage (`D_COAST`, `E_EBOAT`, `E_TORPEDO`, `SP_TORPEDO`), 3D altitude `E_HELI` / `E_BOMB` mechanics, I2S synth music/SFX (`audio_synth.cpp`, `audio_esp32.cpp`), `Bluepad32` Bluetooth stack, CYD RGB LED hooks, and Nintendo DS (`ds/`) files.

---

## 2. Module layout and control profile

### Files (`projects/waveshare-rlcd-4.2/`)

- `firmware/RoadChase/RoadChase.ino` — minimal sketch file; entry points live in `RoadChaseMain.cpp`.
- `firmware/RoadChase/LICENSE.vendor`, `firmware/RoadChase/LICENSE.agent-run`, `firmware/RoadChase/THIRD-PARTY.md` — exact Apache-2.0 (`ST7305_U8g2`) and MIT (`AGENT RUN` `Copyright (c) 2026 William Morgan` + OpenToy) license texts and provenance.
- `firmware/RoadChase/Metadata.h` — canonical identity (`ROADCHASE`, `0.1.0`, `2026-12-02`, `BAT --`), hardware pins/timings, and `AppSuiteDescriptor` seam.
- `firmware/RoadChase/controls/RoadChaseControllers.h` — `I2cBus` + `0x20` SparkFun Joystick + `0x50` Adafruit `#5743` Seesaw Gamepad (`250 µs` GPIO, `500 µs` ADC14/15, `>= 25 ms` debounce, boot/reconnect held-button latch suppression, `1000 ms` offline backoff).
- `firmware/RoadChase/core/RoadChaseTypes.h`, `core/RoadChaseCore.h`, `core/RoadChaseScheduler.h` — adapted `AGENT RUN` gameplay engine, `10 ms` / `40 ms` scheduler, and POD snapshot/telemetry structs.
- `firmware/RoadChase/renderer/RoadChaseSprites.h`, `renderer/RoadChaseRenderer.h`, `panel/PanelPacking.h` — original 1-bit top-down silhouettes, full-canvas road/entity renderer, haloed `TinyFont3x5` overlays, and `U8G2_R1` (`15,200` bytes, `304`-byte stride) packer.
- `firmware/RoadChase/ST7305_U8g2.{h,cpp}`, `firmware/RoadChase/RoadChaseMain.cpp` — panel driver and dual-core FreeRTOS firmware entry points.
- `tools/build_roadchase.py`, `tools/roadchase_bridge.cpp`, `tools/roadchase_preview_server.py` (localhost `127.0.0.1`, recommended port `8771`, port `8769` untouched), and `tests/roadchase_test.cpp`.

### Controls

| Input | Gameplay (`ST_PLAY`) | Title / Help / Pause / Game Over |
| --- | --- | --- |
| **Left Gamepad Stick (`0x50`)** | Analog Steer (`vx`) + Speed (`-vy`); primary Steer when both sticks deflect | — |
| **Right SparkFun Stick (`0x20`)** | Analog Steer (`vx`) + Speed (`-vy`); primary Speed when both sticks deflect | — |
| **Gamepad `A` (`GPIO 5`) / Right Stick Click (`0x20`)** | Hold: Forward machine-gun fire (`0.14 s` cadence) | Fresh press on Title / Help / Game Over: Start / Retry |
| **Gamepad `B` (`GPIO 1`)** | Hold: Hard brake | Press on Help: Back to Title |
| **Gamepad `X` (`GPIO 6`)** | Press: Deploy active special gadget (`SMOKE` initial `×3`, or `OIL`/`MISSILE` from `"W"` van) | — |
| **Gamepad `Y` (`GPIO 2`)** | Press: Reversible session-only status/diagnostic overlay toggle (simulation unchanged) | Same in all states |
| **Gamepad `START` (`GPIO 16`)** | Press: Pause (`ST_PAUSE`) | Start (`ST_TITLE`/`ST_HELP`), Resume (`ST_PAUSE`), Retry (`ST_OVER`) |
| **Gamepad `SELECT` (`GPIO 0`)** | — (no mid-run reset; `SELECT+START` chord ignored / reserved) | `ST_TITLE` ↔ `ST_HELP`; Restart from `ST_PAUSE`; `ST_TITLE` from `ST_OVER` |
