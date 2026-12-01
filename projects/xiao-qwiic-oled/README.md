# XIAO ESP32-S3 + Qwiic TCA9548A + Dual/Single SH1106 OLED + Seesaw Gamepad

**0.2.0 · 2026-12-01 · Hello World and Curious Eyes (`EYES1`, personality 1) on one or two 128×64 SH1106 I2C OLEDs behind a SparkFun TCA9548A Qwiic mux, with Adafruit Mini I2C Gamepad QT (`#5743`) starter controls.**

Maintained Qwiic OLED port on Seeed Studio XIAO ESP32-S3. Historical XIAO BLE/OLED class builds remain archived in [projects/xiao-class](../xiao-class/README.md). Version `0.2.0` is installed on the enrolled assembly; live discovery and frame/input reads passed. Owner visual and button-motion confirmation remains open.

## Hardware wiring

| From | To | Signal / color |
| --- | --- | --- |
| XIAO `D4` (`GPIO5`) | TCA9548A mux `MAIN` `SDA` | I2C data (BLUE) |
| XIAO `D5` (`GPIO6`) | TCA9548A mux `MAIN` `SCL` | I2C clock (YELLOW) |
| XIAO `3V3` | TCA9548A mux `MAIN` `3V3` | 3.3 V power (RED) |
| XIAO `GND` | TCA9548A mux `MAIN` `GND` | Ground (BLACK) |
| TCA9548A downstream channels (`0..7`; verified left OLED on `ch 0`, right OLED on `ch 5`) | 1 or 2 × 1.30-inch 128×64 SH1106 OLEDs (`0x3C` / `0x3D`) | `GND` / `VCC` / `SCK` (`SCL`) / `SDA` |
| Free TCA9548A channel (`0..7`), daisy-chained on an OLED channel, or mux `MAIN` / root I2C bus | Adafruit Mini I2C Gamepad with seesaw (`#5743`, address `0x50`) | STEMMA QT / Qwiic (`3V3` / `GND` / `SDA` / `SCL`); physical location auto-detected; verified gamepad on `ch 3` |

Only USB power is qualified; the display header shows `BAT --`. No touch sensor, battery gauge, wireless service, or speaker is connected or required. `BOOT` and `RESET` remain strictly recovery controls.

## Mux discovery, dual-OLED mapping, and gamepad qualification

- **OLED mux and channel scan:** probes only standard TCA9548A addresses `0x70..0x77` at `100 kHz` with a `20 ms` transaction timeout, disables stale channel masks (`0x00`), then probes downstream channels `0..7` one at a time with all other channels disabled.
  - **2 OLEDs (`dual_oled`, default one eye per screen):** maps endpoints deterministically in ascending `(mux, channel, address)` order — first endpoint = **LEFT** eye (`eye 0`), second = **RIGHT** eye (`eye 1`). Use serial `swap` to exchange physical LEFT/RIGHT assignment without rewiring.
  - **1 OLED (`unique_oled`, fallback):** preserves the original single-screen whole-face rendering (`0.1.0` hardware remains usable).
  - **0, >2 OLEDs, or isolation error:** refuses silent or arbitrary selection (`no_oled`, `ambiguous_oled`, or `bus_error`).
- **Dual-eye projection & per-display isolation:** computes **one** canonical `CompanionPose` per frame (`Companion.h` / `companionPixel`) and renders both eyes from that same pose (`eye 0` = left, `eye 1` = right) so targeted poke/wink inputs and per-eye jitter match the intended screen. Each eye is centered and enlarged in `128×64` with aspect ratio preserved, motion-envelope scaling (preserving manual vertical shift and anger jitter), and fixed geometry independent of the status overlay. If one OLED fails mid-run, its endpoint is marked uninitialized and retried every `1000 ms` without silently changing the surviving OLED into whole-face or the opposite eye.
- **Gamepad root/channel discovery and dedup:** probes `0x50` on the root bus first with all mux channels disabled (`0x00`) so a root-connected gamepad is selected once (`root`) rather than appearing on every mux channel; otherwise scans each mux channel `0..7` isolated.
- **Seesaw qualification without side effects:** verifies valid seesaw `HW_ID` (`0x00/0x01`) and product `(getVersion() >> 16) == 5743` (`0x00/0x02`) **before** writing `INPUT_PULLUP` configuration (`DIRCLR_BULK`, `PULLENSET`, `BULK_SET`). Never issues `SWReset` to unrelated `0x50` devices or reinitializes `Wire` pins. Protocol verified against installed `Adafruit seesaw Library` `1.7.9` (`Adafruit_seesaw.h`, `Adafruit_seesaw.cpp`, `Mini_I2C_Gamepad_QT.ino`) and [Feather.cpp](../animatronic-eyes/firmware/AnimatronicEyes/Feather.cpp).
- **Single-bus serialized sampling:** OLEDs and gamepad share one `Wire` bus in a single `loop()`. Mux switching between endpoints and gamepad is serialized around each transfer/read. Reads ADC `14` (X) and `15` (Y) (`<= 1023` range check) and active-low GPIO bulk buttons (`A=5, B=1, X=6, Y=2, Select=0, Start=16`). Missing/unplugged gamepads never block OLED rendering or Curious autonomous idle (`valid=false`, bounded `1000 ms` retry, `< 200 ms` stale window, disconnect clearing without held-button latch).
- **Controller honesty & shared renderer:** diagnostics report `SH1106 configured, not detected`. Curious Eyes (`EYES1`, personality `1`) reuses canonical [Companion.h](../animatronic-eyes/firmware/AnimatronicEyes/Companion.h), [Personality.h](../animatronic-eyes/firmware/AnimatronicEyes/Personality.h), and [Controls.h](../animatronic-eyes/firmware/AnimatronicEyes/Controls.h) plus Nesso/shared OpenToy dependencies staged without mutation.

OLED frame writes run at `400 kHz`, with discovery and gamepad reads at `100 kHz`; the loop targets a 50 ms frame interval. This follows the [Adafruit SH1106G transfer-clock default](https://adafruit.github.io/Adafruit_SH110x/html/class_adafruit___s_h1106_g.html). Both physical OLEDs acknowledged frames without errors at this speed. Actual cadence depends on bus and rendering time.

## Status bar and controls

Following [APP-STATUS-BAR.md](../../docs/APP-STATUS-BAR.md), the full `128×64` scene renders edge to edge first, and two non-overlapping rows (`HELLO V0.2.0` or `EYES1 V0.2.0`, `BAT --`, `2026-12-01`, and `LEFT` / `RIGHT` in dual-OLED mode or `SH1106` / `CURIOUS` in single-OLED mode) are drawn afterward using a 1-pixel dark halo with no opaque reserved bar.

### Gamepad starter controls (Curious Eyes `EYES1`)

Reuses the existing Animatronic Eyes 1 mapping unchanged (`Controls.h` / `Companion.h`). **No on-gamepad Common Menu yet**; use serial `p`/`perf` for the session-only Performance overlay toggle.

| Gamepad (`#5743` @ `0x50`) | Curious Eyes (`EYES1`) |
| --- | --- |
| Stick (neutral `±64` deadzone activates idle after `0.9 s`) | Move pupils |
| Hold `Select` + stick | Up/down moves eye shapes |
| Hold `Start` + stick | Left/right winks that eye; up closes both from bottom; down closes from top |
| Hold `Select` + `Start` | Close both eyes |
| `A` / `B` / `X` / `Y` | `A`: Happy · `B`: Both eyes angry (recovers) · `X`: Surprised · `Y`: Neutral |
| Hold `Select` + `X` / `Select` + `Y` | Poke left / right eye (close, anger, slower recovery) |

### Serial controls (`115200` baud USB CDC, non-blocking)

| Serial input | Action |
| --- | --- |
| `?` or `status` | Print app/version/build, `I2C` summary, per-display `DISP` (`idx`, `side`, `loc`, `init`, `att`, `ok`, `err`, `cerr`), and `GAMEPAD` / `GAMEPAD_EVIDENCE` |
| `p` or `perf` | Toggle session-only Performance mode (hides/restores the 2-row overlay on both screens without resetting or moving eyes; reboot restores header) |
| `swap` | Exchange physical LEFT/RIGHT eye assignment between the two discovered OLED endpoints without rewiring or altering Curious state |
| `hello` | Switch to Hello World edge-to-edge diagnostic pattern (`LEFT EYE` / `RIGHT EYE` with mux/channel/address in dual-OLED mode) |
| `eyes` or `curious` | Switch to Curious Eyes (`EYES1`, personality 1) |
| `rescan` | Re-run `0x70..0x77` mux OLED and `0x50` gamepad discovery |

## Host tests and target builds

Run host tests (ASan + UBSan) and compile both Hello World and Curious targets outside Git:

```sh
python3 projects/xiao-qwiic-oled/tools/check.py
python3 projects/xiao-qwiic-oled/tools/build.py --mode hello --build-path ../xiao-gamepad-build/hello
python3 projects/xiao-qwiic-oled/tools/build.py --mode curious --build-path ../xiao-gamepad-build/curious
```

- **Target FQBN:** `esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=default_8MB`
- **Core / dependencies:** Arduino ESP32 core `3.3.10`, GNU C++17, native Hardware CDC (`ARDUINO_USB_MODE=1`, `ARDUINO_USB_CDC_ON_BOOT=1`).
- **Flashing note:** `tools/build.py` never uploads. Inspect the existing flash partition table on the board and use a bounded app-only install rather than a stock erase-all upload.

## Current verification limits

- **`0.2.0` installed and live-checked on 2026-12-01:** host suites and both target builds pass; app-only write and unchanged flash outside its write range verified. Mux `0x70`: **LEFT channel 0**, **RIGHT channel 5**, both OLEDs at `0x3C`; seesaw gamepad **channel 3**, address `0x50`, confirmed product `5743`. Both display counters and real gamepad samples advance with zero errors. Initial neutral axes read `500,510`. Live `p`, `swap`, Hello/Curious switching and rescan also passed, as did an unconsumed-serial check. Physical joystick/button and visual acceptance remain separate from successful reads.
- **Historical `0.1.0` installed & USB/I2C checked on 2026-12-01:** Curious Eyes `0.1.0` (`5595a3e3bf2bdb6d4626b15a5eb9972f1356166e77292f9ce670a9d82c7eba22`) installed in active app slot (`0x10000`) with original flash backed up privately; single mux `0x70`, downstream **channel 5**, OLED `0x3C`, `100 kHz` frame ACKs and `?`/`p`/`hello`/`eyes`/`rescan` serial checks passed with zero I2C errors; owner visual check remained open.

## Next checks

Confirm physical LEFT/RIGHT orientation, pupil and eyelid motion, expressions, and overlay readability. Serial `swap` exchanges the screen assignments for the current session; reboot restores ascending-channel order. Physical unplug/reconnect and power-only visual checks remain open; their recovery logic passes host tests. See the [dated verification record](RESULT.md).
