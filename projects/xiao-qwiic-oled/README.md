# XIAO ESP32-S3 + Qwiic TCA9548A + 1–7× I2C OLEDs (SH1106 + SSD1306 Eyes & 128×32 Mouths) + Seesaw Gamepad + LSM6DS3TR-C

**0.6.0 · 2026-12-05 · Installed: five 128×64 eyes plus two native 128×32 Hosyond mouths, with the same smile → frown → confused loop and a 3.1-second timing offset.**

![Host-rendered 7-display preview: 5 eyes plus 2 Hosyond 128x32 mouths](previews/seven-display-mouths-preview.png)

Maintained Qwiic OLED port on Seeed Studio XIAO ESP32-S3. Historical XIAO class builds remain in [the archive](../xiao-class/README.md). **0.6.0 is installed; all seven displays passed live frame-ACK checks. Physical appearance/orientation await owner confirmation.** See [current verification](MOUTH-RESULT.md), [release history](RESULT.md), and the [Hosyond OLED hardware-family guide](../../hardware/hosyond-oled-0.91/README.md). Gamepad and IMU were not detected on the December 5 wiring; their existing support and controls are preserved.

For printable open-back holders, see the **[six-screen one-piece faceplate (`X6F R2`, zero screws/clamps)](../3d-printed-designs/xiao-six-screen-faceplate/r2-one-piece/README.md)** (`1` connected Snapmaker U1 part holding `2× 1.30"` `ch0/ch5` + `2× 0.96"` `ch1/ch6` + `2× 0.91"` `ch4/ch2` mouths + Mux + XIAO; `ch7` omitted in faceplate CAD only, firmware unchanged; supersedes multi-piece [`X6F R1`](../3d-printed-designs/xiao-six-screen-faceplate/README.md)) and the [five-eye adjustable faceplate (`X5F R1`)](../3d-printed-designs/xiao-five-eye-faceplate/README.md) (`3× 1.30"` + `2× 0.96"`). Both follow the Orange Face flat-front rear-loading layout; physical print, holding force, and board fit remain untested — qualify unmeasured display boards with insulated dummy cards and calipers before inserting electronics.

## Hardware wiring

| From | To | Signal / color |
| --- | --- | --- |
| XIAO `D4` (`GPIO5`) | TCA9548A mux `MAIN` `SDA` | I2C data (BLUE) |
| XIAO `D5` (`GPIO6`) | TCA9548A mux `MAIN` `SCL` | I2C clock (YELLOW) |
| XIAO `3V3` | TCA9548A mux `MAIN` `3V3` | 3.3 V power (RED) |
| XIAO `GND` | TCA9548A mux `MAIN` `GND` | Ground (BLACK) |
| TCA9548A downstream channels (`0..7`; `ch 0` LEFT, `ch 5` RIGHT, `ch 7` THIRD) | 1 to 3 × 1.30-inch 128×64 SH1106 OLEDs (`0x3C` / `0x3D`) | `GND` / `VCC` / `SCK` (`SCL`) / `SDA` |
| TCA9548A `ch 1` (`0x3C`) and `ch 6` (`0x3C`; or free channel in `0.5.0`) | 1 to 2 × 0.96-inch white [GME12864-11](https://robu.in/wp-content/uploads/2019/12/GME12864-11.pdf) `128×64` SSD1306 I2C OLEDs (`0x3C`) | `GND` / `VDD` (`3V3`) / `SCK` (`SCL`) / `SDA` |
| TCA9548A `ch 4` (`Mouth1`, `0x3C`) and `ch 2` (`Mouth2`, `0x3C`) — `0.6.0` | 1 to 2 × 0.91-inch white [Hosyond](https://www.amazon.com/dp/B09MZ8DW4R) ([LCDWiki `MC091GW`](https://www.lcdwiki.com/0.91inch_IIC_OLED_Module_SSD1306_SKU:MC091GX)) `128×32` SSD1306 I2C OLEDs (`0x3C`) | `GND` / `VCC` (`3V3`) / `SCK` (`SCL`) / `SDA` |
| Free TCA9548A channel (`0..7`), daisy-chained, or mux `MAIN` / root I2C bus | Adafruit Mini I2C Gamepad with seesaw (`#5743`, address `0x50`) | STEMMA QT / Qwiic (`3V3` / `GND` / `SDA` / `SCL`); physical location auto-detected; historically verified gamepad on `ch 3`; not detected on 2026-12-05 |
| Free TCA9548A channel (`0..7`), daisy-chained, or mux `MAIN` / root I2C bus | Adafruit LSM6DS3TR-C 6-DoF IMU (`#4503`, `0x6A` / `0x6B`) | STEMMA QT / Qwiic (`3V3` / `GND` / `SDA` / `SCL`); `WHO_AM_I` (`0x0F`) `0x6A` verified before writes; location auto-detected (historically verified on `ch 4`; not detected on 2026-12-05; may coexist at a different address or move) |

Only USB power is qualified; the display header shows `BAT --`. No touch sensor, battery gauge, speaker, microphone, camera, or wireless service is connected or enabled. `BOOT` and `RESET` remain strictly recovery controls.

## Mux discovery, triple/dual OLED mapping, gamepad, and IMU qualification

- **OLED mux and channel scan:** probes TCA9548A addresses `0x70..0x77` at `100 kHz` with a `20 ms` timeout, clears stale channel masks (`0x00`), then probes downstream channels `0..7` isolated in deterministic ascending `(mux, channel, address)` order.
  - **7 OLEDs (`hepta_oled`, `0.6.0`, mux `0x70`):** fixed five eyes `{0, 5, 7, 1, 6}` (`0x3C`) plus `ch 4` (`Mouth1`) and `ch 2` (`Mouth2`) driving vendor-qualified `128×32` SSD1306 OLEDs (`0xA8 0x1F`, `0xDA 0x02`, `col=0`, 4 pages / 512 bytes). Both mouths run the same autonomous `9000 ms` `Smile -> Frown -> Confused -> Smile` loop (`Mouth2` `+3100 ms` ahead), independent of gamepad, `Swap Eyes`, personality, and app switches, with compact `y=0..12` metadata overlays and native `128×32` `Hello` / `MENU` indication.
  - **6 OLEDs (`hexa_oled`, `0.6.0`, mux `0x70`):** fixed five eyes `{0, 5, 7, 1, 6}` plus either `ch 4` (`Mouth1`) or `ch 2` (`Mouth2`), preserving `Mouth2`'s role and `+3100 ms` offset when `Mouth1` is absent.
  - **5 OLEDs (`penta_oled`, known `0x70` layout):** requires mux `0x70` only with `ch 0`, `ch 5`, `ch 7` (`0x3C`, SH1106 `col=2`), `ch 1` (`0x3C`, SSD1306 `col=0`), and one additional free channel in `{2, 3, 4, 6}` (`0x3C`, SSD1306 `col=0`). Maps deterministic display slots `0/5/7/1/<extraCh>` (`LEFT`, `RIGHT`, `THIRD` Dreamy, `FOURTH` Cheeky, `FIFTH` Classic).
  - **4 OLEDs (`quad_oled`, known `0x70` layout):** requires mux `0x70` only with `ch 0`, `ch 5`, `ch 7`, and `ch 1` (all `0x3C`). Maps deterministic slots `0/5/7/1` (`LEFT`, `RIGHT`, `THIRD` Dreamy, `FOURTH` Cheeky), keeping `ch 0/5/7` on exact SH1106 `col=2` and driving `ch 1` with full `128×64` SSD1306 page-mode init and `col=0`.
  - **3 OLEDs (`triple_oled`):** maps endpoints in ascending order — first = **LEFT** (`ch 0`), second = **RIGHT** (`ch 5`), third = **THIRD** (`ch 7`). In `Animatronic Eyes 1`, the main pair (`LEFT`/`RIGHT`) retains full gamepad controls from one shared `CompanionPose`, while the third screen runs an independent autonomous `Companion(2)` (`Dreamy`) eye with asynchronous lingering blinks and gaze and zero gamepad leakage. `Swap Eyes` exchanges only `LEFT`/`RIGHT` while keeping `THIRD`/`FOURTH`/`FIFTH`/`MOUTH1`/`MOUTH2` stable. All other runnable eye screens and the Common Menu mirror the complete `128×64` scene across eye displays, stepped once per frame, while `128×32` mouths continue their autonomous loop. Per-display failure preserves remaining endpoints and roles without collapsing to single-display fallback.
  - **2 OLEDs (`dual_oled`, fallback):** maps first = **LEFT**, second = **RIGHT** (`Animatronic Eyes 1` one eye per screen; other apps and Menu mirrored across both screens).
  - **1 OLED (`unique_oled`, fallback):** preserves single-screen whole-face and full-scene rendering.
  - **0, unsupported 4/5/6/7, `>= 8` OLEDs, or isolation failure:** refuses arbitrary selection (`no_oled`, `ambiguous_oled`, or `bus_error`).
- **Seesaw gamepad (`#5743`, `0x50`):** root-first discovery with mux-off deduplication, isolated `0..7` channel fallback, `HW_ID` + `(getVersion() >> 16) == 5743` verification before `INPUT_PULLUP` writes, zero `SWReset` on unrelated `0x50` devices, `< 200 ms` stale window, `1000 ms` bounded retry, and disconnect clearing.
- **LSM6DS3TR-C 6-DoF IMU (`#4503`, `0x6A`/`0x6B`):** root-first discovery with mux-off deduplication, isolated `0..7` channel fallback, and **`WHO_AM_I` (`0x0F`) `== 0x6A` verification before any register write** (rejecting `0x69` original LSM6DS3 and unknown chips with zero writes). Bounded `CTRL3_C` reset poll (`<= 50 ms`), explicit write + readback verification of `CTRL3_C` (`0x44`, `BDU=1`, `IF_INC=1`), `CTRL1_XL` (`0x48`, `104 Hz`, `±4 g`), and `CTRL2_G` (`0x44`, `104 Hz`, `±500 dps`), data-ready check (`STATUS_REG & 0x03 == 0x03`), coherent 12-byte gyro+accel burst (`0.000122 g/LSB`, `0.0175 dps/LSB`), finite/range checks, `< 250 ms` stale/stuck-sensor timeout, and `1000 ms` bounded recovery. Absent or faulted IMU never blocks OLEDs or gamepad play, and never injects fake gravity/tilt.
- **IMU axis mapping:** Default `0 DEG` assumes Adafruit `#4503` upright (`+X` right, `+Y` up, `+Z` toward viewer), mapping screen gravity down `= (-ax, ay)`. Adjust `Display → IMU Axis` (`0 / 90 / 180 / 270 DEG`) or serial `imu0`/`imu90`/`imu180`/`imu270`/`imurot` to match loose STEMMA QT mounting. No magnetometer heading is present or claimed.
- **Single-bus serialization:** OLED frame transfers run at `400 kHz`; mux discovery, gamepad, and IMU run at `100 kHz` in a single `loop()` with no concurrent Wire tasks. Setup timestamps (`millis()`) are sampled after OLED initialization at each peripheral read.

## App catalog and compatibility

| App | Status on XIAO Qwiic OLED | Rendering & inputs |
| --- | --- | --- |
| **Animatronic Eyes 1** (`EYES1`) | **Supported** (default boot: `Curious` + autonomous `Dreamy` 3rd / `Cheeky` 4th / `Classic` 5th) | Quad/Penta OLED: `LEFT`/`RIGHT` (`ch0`/`ch5`) retain gamepad controls while `THIRD` (`ch7`, `DREAMY`), `FOURTH` (`ch1`, `CHEEKY`), and optional `FIFTH` (free ch, `CLASSIC`) run independent out-of-phase autonomous eyes. Triple/Dual/Single OLED preserved. Reuses canonical `Companion.h`/`Controls.h`/`Personality.h`. |
| **Animatronic Eyes 2** (`EYES2`) | **Supported** | Mirrored `128×64` doodle scene across all detected OLEDs via canonical `Controls(2)` + `DoodleAnimator` + `drawDoodle`. |
| **Gravity Water** (`WATER`) | **Adapted** (monochrome `128×64`, `100` particles) | Reuses canonical `gravity_water::{Particles, Gravity, Motion}` + `GamepadCursor`, mirrored across all detected OLEDs. Driven by real IMU tilt/shake even without gamepad; offline IMU sets neutral `0g` gravity without fabricating input. Gamepad stick moves cursor, `A` repels, `B` heats, `X` scatters, `Y` recenters. |
| **Orange Face** (`ORANGE`) | **Adapted** (monochrome; no orange color or MPR121 touch) | Reuses canonical `orange-face` `Reactions` + `Orientation` + `DoodlePixels`, mirrored across all detected OLEDs. Gamepad `X`/`A`/`Y`/`B` substitute for Left/Middle/Right/All-Over tickle pads; real IMU drives tilt gaze and shake (`Startled`/`Dizzy`/`Giggle`). |
| **Nesso Face** (`NESSO`) | **Adapted** (monochrome; no touch, BLE, or battery gauge) | Reuses canonical `nesso-n1` `Reactions` + `Orientation` + `DoodlePixels`, mirrored across all detected OLEDs. Gamepad `X`/`A`/`Y`/`B` tickle substitutes + real IMU shake/tilt. |
| **Hello / Hardware Diag** (`HELLO`) | **Supported** | Edge-to-edge border, per-display `LEFT EYE`/`RIGHT EYE`/`THIRD EYE`/`FOURTH EYE`/`FIFTH EYE` endpoint labels, live gamepad + IMU status/axes, and sweep marker. |
| **Nearby Buddy** (`NEARBY BUDDY N/A`) | **Unavailable** (non-launchable catalog detail) | No BLE peer or radio enabled. |
| **Battery Faces** (`BATTERY FACES N/A`) | **Unavailable** (non-launchable catalog detail) | No battery gauge or peer radio. |
| **Copy-Face** (`COPY-FACE N/A`) | **Unavailable** (non-launchable catalog detail) | No camera or face model. |
| **Camera Eye** (`CAMERA EYE N/A`) | **Unavailable** (non-launchable catalog detail) | No camera module attached. |

## Status bar, Common Menu, and controls

Following [APP-STATUS-BAR.md](../../docs/APP-STATUS-BAR.md) and [CONTROLS.md](../../docs/CONTROLS.md), every app renders edge to edge under a 2-row 1-pixel-haloed status overlay (`<APP> V0.5.0`, `BAT --`, `2026-12-04`, and screen/state note).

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
| `?` or `status` | Core summary (`XIAO_QWIIC_OLED`, `BUILD`, `I2C`, per-display `DISP` for `<= 5` or `EYES` + `MOUTH1`/`MOUTH2` for `6..7`, `GAMEPAD`, `IMU`, `XFER`; `< 1024` bytes) |
| `displays` or `disp` | Dedicated all-slot page (`DISPS` + every `DISP idx=0..6` with `role`, `loc`, driver, geometry/pages/bytes, `col`, `init`, `ok/att/err`; `< 1024` bytes) |
| `mouth` | Dedicated `128×32` mouth page (`cycle_ms=9000`, `offset2_ms=3100`, `MOUTH1`/`MOUTH2` presence, location, phase, expression, counters; `< 1024` bytes) |
| `imu` | Dedicated IMU page (`WHO_AM_I`, location, raw/scaled axes, observed min/max ranges, stale/error counts, config) |
| `gamepad` | Dedicated Gamepad page (`status`, location, product `5743`, axes/buttons, observed min/max & `buttons_seen`) |
| `apps` | Active app, personality, runnable list, and unavailable catalog entries with missing-hardware reasons |
| `hw` or `diag` | Board ID, muxes, candidates, displays, capability flags (`bat_gauge=0 spk=0 mic=0 touch=0 camera=0 ble=0 wifi=0`) |
| `p` or `perf` | Toggle session-only Performance mode (hides/restores status overlay without resetting app or physics) |
| `swap` | Exchange physical LEFT/RIGHT eye assignment between displays 0 and 1 (keeps THIRD display stable) |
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

- **Installed `0.6.0` (2026-12-05; physical appearance pending):** all five XIAO host suites (`mux_discovery_test`, `gamepad_seesaw_test`, `imu_lsm6ds3trc_test`, `app_menu_test`, `scene_overlay_test`), canonical Animatronic Eyes checks, host previews, and external `hello`/`curious` `3.3.10` target builds pass (`362,368` bytes each). Adds `HexaOled`/`HeptaOled` (`ch4`/`ch2` `128×32` `Mouth1`/`Mouth2`), `0xA8 0x1F` / `0xDA 0x02` SSD1306 init, `512`-byte guarded transfers, autonomous `9000 ms` mouth loop (`+3100 ms` offset), and `< 1024`-byte `displays`/`mouth` telemetry pages. See [MOUTH-RESULT.md](MOUTH-RESULT.md).
- **Installed `0.5.0` (2026-12-04):** all five XIAO host suites (`mux_discovery_test`, `gamepad_seesaw_test`, `imu_lsm6ds3trc_test`, `app_menu_test`, `scene_overlay_test`), canonical Animatronic Eyes checks, and both external `hello`/`curious` `3.3.10` target builds pass. Host checks cover `QuadOled` (`0/5/7/1`), `PentaOled` (`0/5/7/1/<extraCh>`), `SSD1306` `col=0` init/transfer on slots 3–4 vs `SH1106` `col=2` on slots 0–2, independent `Cheeky` (4th) & `Classic` (5th) eyes, `Swap` stability, unsupported 4/5/6 ambiguity refusal, per-display fault recovery, and `< 1024`-byte 5-display telemetry. All five channels acknowledged live frames. Physical appearance remains for hands-on confirmation.
- **Installed `0.4.0` (2026-12-02):** all five XIAO host suites, canonical Animatronic Eyes checks, and both external `hello`/`curious` target builds pass. Host-rendered triple-OLED previews (including a 6-frame contact sheet) verify independent Dreamy third-eye motion/blinks and zero gamepad leakage.
- **Live hardware (`0.4.0`):** LEFT OLED `ch0`, RIGHT OLED `ch5`, THIRD OLED `ch7`, gamepad `ch3`, and LSM6DS3TR-C IMU `ch4` (`0x6A`, `WHO_AM_I=0x6A`). The app-only installation verified the written image and unchanged flash outside its write range. See [RESULT.md](RESULT.md) for runtime checks, build digests, and remaining physical acceptance.
- **Previous `0.2.0`:** dual-eye and gamepad starter release, preserved in [CHANGELOG.md](CHANGELOG.md).
