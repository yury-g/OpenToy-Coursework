# XIAO ESP32-S3 + Qwiic TCA9548A + Dual/Single SH1106 OLED + Seesaw Gamepad + LSM6DS3TR-C

**0.3.0 · 2026-12-01 · OpenToy App System, Common Gamepad Menu, and Adafruit LSM6DS3TR-C (`#4503`) 6-DoF motion input on one or two 128×64 SH1106 I2C OLEDs behind a SparkFun TCA9548A Qwiic mux.**

Maintained Qwiic OLED port on Seeed Studio XIAO ESP32-S3. Historical XIAO BLE/OLED class builds remain archived in [projects/xiao-class](../xiao-class/README.md). **`0.3.0` is installed on the enrolled assembly** (`xiao-qwiic-oled-0.3.0`); see [live verification](RESULT.md).

## Hardware wiring

| From | To | Signal / color |
| --- | --- | --- |
| XIAO `D4` (`GPIO5`) | TCA9548A mux `MAIN` `SDA` | I2C data (BLUE) |
| XIAO `D5` (`GPIO6`) | TCA9548A mux `MAIN` `SCL` | I2C clock (YELLOW) |
| XIAO `3V3` | TCA9548A mux `MAIN` `3V3` | 3.3 V power (RED) |
| XIAO `GND` | TCA9548A mux `MAIN` `GND` | Ground (BLACK) |
| TCA9548A downstream channels (`0..7`; verified left OLED on `ch 0`, right OLED on `ch 5`) | 1 or 2 × 1.30-inch 128×64 SH1106 OLEDs (`0x3C` / `0x3D`) | `GND` / `VCC` / `SCK` (`SCL`) / `SDA` |
| Free TCA9548A channel (`0..7`), daisy-chained, or mux `MAIN` / root I2C bus | Adafruit Mini I2C Gamepad with seesaw (`#5743`, address `0x50`) | STEMMA QT / Qwiic (`3V3` / `GND` / `SDA` / `SCL`); physical location auto-detected; verified gamepad on `ch 3` |
| Free TCA9548A channel (`0..7`) or mux `MAIN` / root I2C bus | Adafruit LSM6DS3TR-C 6-DoF IMU (`#4503`, `0x6A` / `0x6B`) | STEMMA QT / Qwiic (`3V3` / `GND` / `SDA` / `SCL`); `WHO_AM_I` (`0x0F`) `0x6A` verified before writes; location auto-detected; live IMU verified on `ch 4` |

Only USB power is qualified; the display header shows `BAT --`. No touch sensor, battery gauge, speaker, microphone, camera, or wireless service is connected or enabled. `BOOT` and `RESET` remain strictly recovery controls.

## Mux discovery, dual-OLED mapping, gamepad, and IMU qualification

- **OLED mux and channel scan:** probes TCA9548A addresses `0x70..0x77` at `100 kHz` with a `20 ms` timeout, clears stale channel masks (`0x00`), then probes downstream channels `0..7` isolated.
  - **2 OLEDs (`dual_oled`):** maps endpoints in ascending `(mux, channel, address)` order — first = **LEFT**, second = **RIGHT**. `Animatronic Eyes 1` renders one eye per screen (`eye 0` left, `eye 1` right) from one canonical `CompanionPose`. All other runnable apps and the Common Menu mirror the complete `128×64` scene across both screens, stepped once per frame.
  - **1 OLED (`unique_oled`, fallback):** preserves single-screen whole-face and full-scene rendering.
  - **0, >2 OLEDs, or isolation failure:** refuses arbitrary selection (`no_oled`, `ambiguous_oled`, or `bus_error`).
- **Seesaw gamepad (`#5743`, `0x50`):** root-first discovery with mux-off deduplication, isolated `0..7` channel fallback, `HW_ID` + `(getVersion() >> 16) == 5743` verification before `INPUT_PULLUP` writes, zero `SWReset` on unrelated `0x50` devices, `< 200 ms` stale window, `1000 ms` bounded retry, and disconnect clearing.
- **LSM6DS3TR-C 6-DoF IMU (`#4503`, `0x6A`/`0x6B`):** root-first discovery with mux-off deduplication, isolated `0..7` channel fallback, and **`WHO_AM_I` (`0x0F`) `== 0x6A` verification before any register write** (rejecting `0x69` original LSM6DS3 and unknown chips with zero writes). Bounded `CTRL3_C` reset poll (`<= 50 ms`), explicit write + readback verification of `CTRL3_C` (`0x44`, `BDU=1`, `IF_INC=1`), `CTRL1_XL` (`0x48`, `104 Hz`, `±4 g`), and `CTRL2_G` (`0x44`, `104 Hz`, `±500 dps`), data-ready check (`STATUS_REG & 0x03 == 0x03`), coherent 12-byte gyro+accel burst (`0.000122 g/LSB`, `0.0175 dps/LSB`), finite/range checks, `< 250 ms` stale/stuck-sensor timeout, and `1000 ms` bounded recovery. Absent or faulted IMU never blocks OLEDs or gamepad play, and never injects fake gravity/tilt.
- **IMU axis mapping:** Default `0 DEG` assumes Adafruit `#4503` upright (`+X` right, `+Y` up, `+Z` toward viewer), mapping screen gravity down `= (-ax, ay)`. Adjust `Display → IMU Axis` (`0 / 90 / 180 / 270 DEG`) or serial `imu0`/`imu90`/`imu180`/`imu270`/`imurot` to match loose STEMMA QT mounting. No magnetometer heading is present or claimed.
- **Single-bus serialization:** OLED frame transfers run at `400 kHz`; mux discovery, gamepad, and IMU run at `100 kHz` in a single `loop()` with no concurrent Wire tasks. Setup timestamps (`millis()`) are sampled after OLED initialization at each peripheral read.

## App catalog and compatibility

| App | Status on XIAO Qwiic OLED | Rendering & inputs |
| --- | --- | --- |
| **Animatronic Eyes 1** (`EYES1`) | **Supported** (default boot: `Curious`) | Dual OLED: one eye per screen (`LEFT`/`RIGHT`). Single OLED: whole face. Personalities: `Curious`, `Dreamy`, `Cheeky`, `Classic`. Reuses canonical `Companion.h`/`Controls.h`/`Personality.h`. |
| **Animatronic Eyes 2** (`EYES2`) | **Supported** | Mirrored `128×64` doodle scene via canonical `Controls(2)` + `DoodleAnimator` + `drawDoodle`. |
| **Gravity Water** (`WATER`) | **Adapted** (monochrome `128×64`, `100` particles) | Reuses canonical `gravity_water::{Particles, Gravity, Motion}` + `GamepadCursor`. Driven by real IMU tilt/shake even without gamepad; offline IMU sets neutral `0g` gravity without fabricating input. Gamepad stick moves cursor, `A` repels, `B` heats, `X` scatters, `Y` recenters. |
| **Orange Face** (`ORANGE`) | **Adapted** (monochrome; no orange color or MPR121 touch) | Reuses canonical `orange-face` `Reactions` + `Orientation` + `DoodlePixels`. Gamepad `X`/`A`/`Y`/`B` substitute for Left/Middle/Right/All-Over tickle pads; real IMU drives tilt gaze and shake (`Startled`/`Dizzy`/`Giggle`). |
| **Nesso Face** (`NESSO`) | **Adapted** (monochrome; no touch, BLE, or battery gauge) | Reuses canonical `nesso-n1` `Reactions` + `Orientation` + `DoodlePixels`. Gamepad `X`/`A`/`Y`/`B` tickle substitutes + real IMU shake/tilt. |
| **Hello / Hardware Diag** (`HELLO`) | **Supported** | Edge-to-edge border, mux/channel/OLED location, live gamepad + IMU status/axes, and sweep marker. |
| **Nearby Buddy** (`NEARBY BUDDY N/A`) | **Unavailable** (non-launchable catalog detail) | No BLE peer or radio enabled. |
| **Battery Faces** (`BATTERY FACES N/A`) | **Unavailable** (non-launchable catalog detail) | No battery gauge or peer radio. |
| **Copy-Face** (`COPY-FACE N/A`) | **Unavailable** (non-launchable catalog detail) | No camera or face model. |
| **Camera Eye** (`CAMERA EYE N/A`) | **Unavailable** (non-launchable catalog detail) | No camera module attached. |

## Status bar, Common Menu, and controls

Following [APP-STATUS-BAR.md](../../docs/APP-STATUS-BAR.md) and [CONTROLS.md](../../docs/CONTROLS.md), every app renders edge to edge under a 2-row 1-pixel-haloed status overlay (`<APP> V0.3.0`, `BAT --`, `2026-12-01`, and screen/state note).

### Common Menu & Play controls (`#5743` QT Gamepad)

- **Open Menu / Restore from Performance:** Hold stationary `Select + Start` for `0.8 s` (`800 ms`). While disambiguating, `Select + Start` is withheld from Play so no blink leaks into Menu.
- **Short chord blink (documented migration):** Tapping and releasing `Select + Start` in `< 800 ms` triggers a `180 ms` blink pulse on release without opening Menu. Held `Start + stick up/down` remains the direct close-eyes control in `EYES1`.
- **Menu navigation:** Stick `Up / Down` moves focus with deadzone, initial delay (`380 ms`), repeat (`140 ms`), and wraparound. `A` selects, `B` goes back one level. All transitions, app switches, boot-held buttons, and disconnects require full release before new actions trigger.
- **Canonical Menu order:** `RETURN TO PLAY` · `APPS` · `PERSONALITY` · `SOUND` (`NO SPEAKER OR MIC`) · `DISPLAY` (`PERFORMANCE MODE`, `SWAP EYES`, `IMU AXIS: 0/90/180/270 DEG`, `BACK`) · `CONTROLS` · `ABOUT` (live OLED/gamepad/IMU status + `LAUNCH HELLO DIAG`).

| App | Gamepad controls in Play |
| --- | --- |
| `EYES1` | Stick: pupils · `Select`+stick: vertical shift · `Start`+stick: wink / close lids · `A` Happy · `B` Angry · `X` Surprised · `Y` Neutral · `Select+X`/`Y`: poke left/right · Tap `Select+Start` (`<0.8s`): blink |
| `EYES2` | Stick: eye/brow bend · `Select`+stick: mouth bend/skew · `Start`+stick: jaw/winks · `A`/`Select+A`: Happy/Nervous · `B`/`Select+B`: Angry/Neutral · `X`: Surprised · `Y`: Sorry · Tap `Select+Start`: blink |
| `WATER` | Stick: move cursor · Hold `A`: repel water · Hold `B`: heat · `X`: scatter burst · `Y`: recenter cursor · IMU tilt/shake: gravity & splash |
| `ORANGE` / `NESSO` | `X`: left tickle · `A`: middle tickle · `Y`: right tickle · `B`: all-over tickle · IMU: tilt gaze & shake (`Startled`/`Dizzy`/`Giggle`) |

### Serial diagnostics & verification aliases (`115200` baud USB CDC, non-blocking)

| Serial input | Action |
| --- | --- |
| `?` or `status` | Core summary (`XIAO_QWIIC_OLED`, `BUILD`, `I2C`, `DISP`, `GAMEPAD`, `IMU`, `XFER`; `< 1024` bytes) |
| `imu` | Dedicated IMU page (`WHO_AM_I`, location, raw/scaled axes, observed min/max ranges, stale/error counts, config) |
| `gamepad` | Dedicated Gamepad page (`status`, location, product `5743`, axes/buttons, observed min/max & `buttons_seen`) |
| `apps` | Active app, personality, runnable list, and unavailable catalog entries with missing-hardware reasons |
| `hw` or `diag` | Muxes, candidates, displays, capability flags (`bat_gauge=0 spk=0 mic=0 touch=0 camera=0 ble=0 wifi=0`) |
| `p` or `perf` | Toggle session-only Performance mode (hides/restores status overlay without resetting app or physics) |
| `swap` | Exchange physical LEFT/RIGHT eye assignment between dual OLEDs |
| `hello`, `eyes`/`curious`/`eyes1`, `dreamy`, `cheeky`, `eyes2`/`doodle`, `water`, `orange`, `nesso` | Switch active app / personality for deterministic verification |
| `menu`, `up`, `down`, `ok`/`select`, `back` | Deterministic serial menu navigation aliases |
| `imu0`, `imu90`, `imu180`, `imu270`, `imurot` | Set or cycle IMU axis rotation (`0 / 90 / 180 / 270 DEG`) |
| `rescan` | Re-run mux OLED, gamepad, and IMU discovery |

## Host tests and target builds

Run host tests (ASan + UBSan) and compile both Hello and Curious/App-System targets outside Git:

```sh
python3 projects/xiao-qwiic-oled/tools/check.py
python3 projects/xiao-qwiic-oled/tools/build.py --mode hello --build-path ../xiao-app-build/hello
python3 projects/xiao-qwiic-oled/tools/build.py --mode curious --build-path ../xiao-app-build/curious
```

- **Target FQBN:** `esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=default_8MB`
- **Core / dependencies:** Arduino ESP32 core `3.3.10`, GNU C++17, native Hardware CDC (`ARDUINO_USB_MODE=1`, `ARDUINO_USB_CDC_ON_BOOT=1`).
- **Flashing note:** `tools/build.py` never uploads. Codex owns hardware verification and bounded app-only installation.

## Verification status

- **Installed `0.3.0` (2026-12-01):** all five XIAO host suites and both target builds pass. The application-only write is verified, with flash outside its write range unchanged. Live discovery confirms LEFT OLED `ch0`, RIGHT OLED `ch5`, gamepad `ch3`, and LSM6DS3TR-C IMU `ch4` (`0x6A`, `WHO_AM_I=0x6A`). See [RESULT.md](RESULT.md) for runtime checks and remaining physical acceptance.
- **Previous `0.2.0`:** dual-eye and gamepad starter release, preserved in [CHANGELOG.md](CHANGELOG.md).
