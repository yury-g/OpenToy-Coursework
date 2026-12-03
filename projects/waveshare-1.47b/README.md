# Waveshare ESP32-S3-LCD-1.47B — OpenToy App Suite

**0.1.0 · 2026-12-02 · Full-color native `320×172` landscape 6-app suite (`Eyes 1`, `Eyes 2`, `Gravity Water`, `Orange Face`, `Nesso Face`, `Hello / Diag`) with single-button Common Menu and onboard QMI8658 6-DoF IMU.**

Target board: **Waveshare ESP32-S3-LCD-1.47B** (B variant ONLY — not non-B `LCD-1.47`, not `Touch-LCD-1.47`, not `1.69`). See [hardware reference](../../hardware/waveshare-1.47b/README.md), [verification record](RESULT.md), and [interactive 3D browser viewer](https://yury-g.github.io/OpenToy-Coursework/devices/waveshare-1.47b/) ([local viewer source](../../devices/waveshare-1.47b/index.html)).

[<img src="previews/waveshare-1.47b-tour.gif" width="420" alt="Simulated 320x172 C++ Scene.h tour across Eyes 1, Common Menu, Eyes 2, Gravity Water, Orange Face, Nesso Face, and Hello diagnostic">](https://yury-g.github.io/OpenToy-Coursework/devices/waveshare-1.47b/)

*Deterministic simulation preview generated from the canonical C++ `Scene.h` renderers (`python3 devices/waveshare-1.47b/tools/generate_preview_gif.py`), not camera footage. [Open interactive 3D viewer](https://yury-g.github.io/OpenToy-Coursework/devices/waveshare-1.47b/) (`BAT --`, simulated QMI8658 tilt/shake, simplified dimension-based board).*

Installed on the enrolled board on **2026-12-02**. App-only flash verification, live USB/IMU checks, and synthetic button navigation pass. Physical screen appearance, BOOT feel, and tilt direction await owner confirmation; see the [verification record](RESULT.md).

## Controls (owner-specific `BOOT` exception)

> [!IMPORTANT]
> **Owner exception for this board only:** Because the Waveshare ESP32-S3-LCD-1.47B has no other exposed user button or touchscreen, the owner explicitly assigned **`BOOT` (`GPIO 0`, active LOW)** as the single OpenToy app button for this board only. `RESET` (`CHIP_PU`) remains hardware reset only, and holding `BOOT` while pressing `RESET` still enters the ESP32-S3 ROM bootloader. A `BOOT` press held across boot/reset is ignored until released.

| Context | Short tap (`< 0.8 s`, 30 ms debounced) | Long hold (`>= 0.8 s`, fires once; release-gated) |
| --- | --- | --- |
| **Play** (all 6 apps) | Cycle to next runnable app (`EYES1 -> EYES2 -> WATER -> ORANGE -> NESSO -> HELLO`) | Open Common Menu (`RETURN TO PLAY` focused) |
| **Menu** | Move focus to next item (wraps around) | Select focused item (never repeats or leaks into Play on release) |
| **Performance mode** | Cycle to next app (overlays stay hidden) | Restore 2-row status overlay and open Common Menu (no app cycle on release) |

Canonical Common Menu root order: **`RETURN TO PLAY · APPS · PERSONALITY · SOUND · DISPLAY · CONTROLS · ABOUT`**. Every submenu and unavailable-app detail card includes an explicit **`BACK`** entry. `Eyes 1` runs autonomously (`Curious`, `Dreamy`, `Cheeky`, `Classic`) with optional `POKE / REACT` in `PERSONALITY`; no external gamepad is required.

## App catalog and capabilities

| App | Status | Native `320×172` rendering & behavior |
| --- | --- | --- |
| **Animatronic Eyes 1** (`EYES1`) | **Supported** (default boot: `Curious`) | Native `320×172` full-color pair using canonical `Companion.h` / `Personality.h` (`Curious`, `Dreamy`, `Cheeky`, `Classic`); autonomous idle and blinks |
| **Animatronic Eyes 2** (`EYES2`) | **Supported** | Native `320×172` smooth vector doodle renderer driven by canonical `DoodleAnimator` (`DoodlePixels.h`) |
| **Gravity Water** (`WATER`) | **Adapted** (`320×172`, `400` beads) | Canonical `gravity_water::{Particles, Gravity, Motion}` + `NessoPixels` shading edge-to-edge under real QMI8658 tilt/shake (`0g` when offline/stale) |
| **Orange Face** (`ORANGE`) | **Adapted** (no capacitive pads) | Canonical `orange-face` `Reactions` / `Orientation` (separate namespace) + native `320×172` `OrangeShade` rendering driven by IMU tilt/shake |
| **Nesso Face** (`NESSO`) | **Adapted** (no touch/BLE/gauge) | Canonical `nesso-n1` `Reactions` / `Orientation` (separate namespace) + native `320×172` vector rendering driven by IMU shake/orientation |
| **Hello / Hardware Diag** (`HELLO`) | **Supported** | Edge-to-edge `320×172` border + corner ticks (`34, 0` offset check), 8-swatch RGBCMYKW bar, ST7789 config, live QMI8658 axes, frame/button counters, sweep bar |
| **Nearby Buddy / Battery Faces / Copy-Face / Camera Eye** | **Unavailable** | Listed in `APPS` as non-launchable detail cards explaining missing BLE peer/radio, battery gauge, or camera/face model |

Every app renders edge to edge across `320×172` (`rotation(1)` or optional `rotation(3)`), then draws the 2-row 1-px-haloed status overlay (`<APP> V0.1.0`, `BAT --`, `2026-12-02`, context note) after the scene per [APP-STATUS-BAR.md](../../docs/APP-STATUS-BAR.md). `Display -> Performance Mode` hides overlays without resetting Water physics or eye geometry.

## Serial diagnostics (`115200` baud USB Hardware CDC, non-blocking)

| Serial input | Action |
| --- | --- |
| `?` or `status` | Bounded `< 1024`-byte summary (`WS147B`, `BUILD`, `LCD`, `BTN`, `IMU`, `CMDS`) |
| `imu` | Dedicated QMI8658 page (`WHO_AM_I`, address, axis rotation, raw/mapped accel & gyro, ranges, error/stale counts) |
| `apps` | Active app, personality, menu state, runnable list, and unavailable catalog reasons |
| `hw` or `diag` | Board ID, pin map, ST7789 configuration (`320×172`, `34,0` offset, `40 MHz`), capability flags (`bat_gauge=0 spk=0 mic=0 touch=0 camera=0 ble=0 wifi=0`) |
| `menu`, `next`/`down`, `up`, `ok`, `back` | Deterministic serial menu navigation |
| `eyes`/`eyes1`, `curious`, `dreamy`, `cheeky`, `classic`, `eyes2`, `water`, `orange`, `nesso`, `hello` | Switch active app / personality |
| `p` or `perf` | Toggle session-only Performance mode |
| `imurot`, `imu0`, `imu90`, `imu180`, `imu270` | Cycle or set QMI8658 landscape axis rotation |
| `orientation`, `rot1`, `rot3` | Flip landscape orientation (`rotation(1)` ↔ `rotation(3)`) |
| `diagtap`, `diaghold` | Explicit diagnostic test injection routed strictly through `ButtonDebouncer` (tracked separately from physical presses) |

## Host tests and external build

`tools/build.py` stages canonical headers externally and **never uploads or flashes**.

```sh
python3 projects/waveshare-1.47b/tools/check.py
python3 projects/waveshare-1.47b/tools/build.py --build-path ../waveshare147-build/app
```

- **Target FQBN:** `esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,USBMode=hwcdc,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB`
- **Core / libraries:** Arduino ESP32 core `3.3.10`, GNU C++17, Adafruit ST7735 and ST7789 `1.11.0`, Adafruit GFX `1.12.6`, Adafruit BusIO `1.17.4`.
- **Manufacturer sources:** [Waveshare ESP32-S3-LCD-1.47B Docs](https://docs.waveshare.com/ESP32-S3-LCD-1.47B) · [Resources](https://docs.waveshare.com/ESP32-S3-LCD-1.47B/Resources-And-Documents) · [Demo ZIP](https://files.waveshare.com/wiki/ESP32-S3-LCD-1.47B/ESP32-S3-LCD-1.47B-Demo.zip) · [Schematic PDF](https://files.waveshare.com/wiki/ESP32-S3-LCD-1.47B/ESP32-S3-LCD-1.47B_schematic_diagram.pdf).
