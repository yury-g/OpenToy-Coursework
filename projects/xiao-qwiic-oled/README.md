# XIAO ESP32-S3 + Qwiic TCA9548A + SH1106 OLED

**0.1.0 · 2026-12-01 · Hello World and Curious Eyes (`EYES1`, personality 1) on a 128×64 SH1106 I2C OLED behind a SparkFun TCA9548A Qwiic mux.**

Maintained Qwiic OLED port on Seeed Studio XIAO ESP32-S3. Historical XIAO BLE/OLED class builds remain archived in [projects/xiao-class](../xiao-class/README.md).

## Hardware wiring

| From | To | Signal / color |
| --- | --- | --- |
| XIAO `D4` (`GPIO5`) | TCA9548A mux `MAIN` `SDA` | I2C data (BLUE) |
| XIAO `D5` (`GPIO6`) | TCA9548A mux `MAIN` `SCL` | I2C clock (YELLOW) |
| XIAO `3V3` | TCA9548A mux `MAIN` `3V3` | 3.3 V power (RED) |
| XIAO `GND` | TCA9548A mux `MAIN` `GND` | Ground (BLACK) |
| TCA9548A downstream channel (`0..7`) | 1.30-inch 128×64 SH1106 OLED | `GND` / `VCC` / `SCK` (`SCL`) / `SDA` |

Only USB power is qualified; the display header shows `BAT --`. No gamepad, touch sensor, battery gauge, wireless service, or speaker is connected or required. `BOOT` and `RESET` remain strictly recovery controls.

## Mux discovery and display behavior

- **Mux and channel scan:** probes only standard TCA9548A addresses `0x70..0x77` at a conservative `100 kHz` I2C clock with a `20 ms` transaction timeout, disables stale channel masks (`0x00`), then probes downstream channels `0..7` one at a time with all other channels disabled.
- **OLED candidate selection:** checks `0x3C` and `0x3D` downstream. Automatically uses a single unique `(mux, channel, oled_addr)` candidate and re-selects that mux channel before initialization and every frame transfer.
- **Ambiguity and fault handling:** if zero muxes, zero OLEDs, multiple `(mux, channel, addr)` candidates, or mux-isolation/scan errors occur, firmware refuses to pick a screen silently, reports discovered muxes and up to 16 candidates (plus overflow count) over serial, and retries discovery on a bounded `1000 ms` interval without freezing.
- **Controller honesty:** an I2C ACK at `0x3C`/`0x3D` does not verify silicon controller ID; diagnostics report `SH1106 configured, not detected`.
- **Shared renderer reuse:** Curious Eyes (`EYES1`, personality `1`) reuses canonical [Companion.h](../animatronic-eyes/firmware/AnimatronicEyes/Companion.h), [Personality.h](../animatronic-eyes/firmware/AnimatronicEyes/Personality.h), and [Controls.h](../animatronic-eyes/firmware/AnimatronicEyes/Controls.h) plus Nesso/shared OpenToy dependencies staged without mutation. Frames transfer the `128×64` page-layout buffer (`mono[(y/8)*128 + x] |= 1<<(y&7)`) with SH1106 column offset `2` at `100 kHz` (~10 fps), checking every I2C ACK and counting `attempts`, `frames_ok`, and `errors` separately.

## Status bar and controls

Following [APP-STATUS-BAR.md](../../docs/APP-STATUS-BAR.md), the full `128×64` scene renders edge to edge first, and two non-overlapping rows (`HELLO V0.1.0` or `EYES1 V0.1.0`, `BAT --`, `2026-12-01`, and `SH1106` / `CURIOUS`) are drawn afterward using a 1-pixel dark halo with no opaque reserved bar.

**Serial-only limitation:** this hardware configuration has no qualified exposed user buttons or touchscreen (`BOOT`/`RESET` are excluded). Runtime controls use non-blocking native USB CDC serial (`115200` baud), and animation continues autonomously when serial is disconnected or unconsumed:

| Serial input | Action |
| --- | --- |
| `?` or `status` | Print mode, version, date, overlay state, discovered mux/channel/OLED candidates, controller notice, and frame/error counters |
| `p` or `perf` | Toggle session-only Performance mode (hides/restores the 2-row overlay without resetting or moving eyes; reboot restores header) |
| `hello` | Switch to Hello World edge-to-edge diagnostic pattern (stays active until `eyes` or reboot) |
| `eyes` or `curious` | Switch to Curious Eyes (`EYES1`, personality 1) |
| `rescan` | Re-run `0x70..0x77` mux and `0..7` downstream OLED discovery |

## Host tests and target builds

Run host tests (ASan + UBSan) and compile both Hello World and Curious targets outside Git:

```sh
python3 projects/xiao-qwiic-oled/tools/check.py
python3 projects/xiao-qwiic-oled/tools/build.py --mode hello --build-path ../xiao-build/hello
python3 projects/xiao-qwiic-oled/tools/build.py --mode curious --build-path ../xiao-build/curious
```

- **Target FQBN:** `esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=default_8MB`
- **Core / dependencies:** Arduino ESP32 core `3.3.10`, GNU C++17, native Hardware CDC (`ARDUINO_USB_MODE=1`, `ARDUINO_USB_CDC_ON_BOOT=1`).
- **Flashing note:** `tools/build.py` never uploads. Inspect the existing flash partition table on the board and use a bounded app-only install rather than a stock erase-all upload.

## Current verification limits

- Host unit tests (`mux_discovery_test`, `scene_overlay_test`), `projects/animatronic-eyes/tools/check.py`, and both external target builds (`hello` and `curious`) passed.
- **Installed and USB/I2C checked on 2026-12-01:** Hello World first, then Curious Eyes as the startup app. Mux `0x70`, downstream **channel 5**, OLED `0x3C`; initialized at `100 kHz`, full-frame ACK counters advancing with zero I2C errors. Commands `?`, `p` (both directions), `hello`, `eyes`, and `rescan` passed live checks. Frames continued while the serial stream was not being read.
- Original flash was backed up privately. The app image was verified after writing the existing active application slot, and all flash outside the permitted app sector range was verified unchanged.
- **Owner visual confirmation pending:** readable Hello text, full-screen border/offset/orientation, moving Curious eyes, and header/Performance appearance. I2C acknowledgments do not prove correct pixels or controller identity. USB serial tools may reset this hardware when opening the port; normal startup restores Curious and the header. A separate USB-power-only visual check remains open.

## Next checks

Confirm the OLED appearance, then qualify any desired input or battery hardware separately. Other OpenToy apps and audio features are not ported by this Eyes installation. See the [dated verification record](RESULT.md).
