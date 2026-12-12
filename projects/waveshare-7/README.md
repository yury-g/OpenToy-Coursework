# Waveshare 7-inch touch LCD (`ESP32-S3-Touch-LCD-7`) device track

[**R4 folding deck comparison**](https://yury-g.github.io/OpenToy-Coursework/hinge-lab/) · [Assembly, tolerances and U1 downloads](../3d-printed-designs/retro-command-deck/hinge-lab/README.md) · Physical fit untested

[← All OpenToy projects](../README.md) · [Hardware reference & schematic](../../hardware/waveshare-7/README.md) · [Hardware manifest (`sources.json`)](../../hardware/waveshare-7/sources.json) · [Delsarte Giant Eye guide](delsarte-loop/README.md) · [Touch App Suite (`RoadChase` + 5 apps)](app-suite/README.md)

**`ESP32-S3-Touch-LCD-7` · SKU `27078` · V1.2 hardware.** Touch cover glass `192.96 × 110.76 mm` (`154.88 × 86.72 mm` lens VA, `800 × 480` 16-bit RGB `ST7262` + `GT911` capacitive touch `0x5D` + `CH422G` I/O expander `0x24`/`0x38`). Firmware for `ESP32-S3-Touch-LCD-7B` (`1024 × 600`), `7C-BOX`, Nesso, E1002, and Waveshare `1.85C` is **not interchangeable**.

## Apps & status

| Project | Version | Controls & Motion | Status |
| --- | --- | --- | --- |
| [Touch-First OpenToy App Suite](app-suite/README.md) | **`0.1.0`** | **RoadChase playable first** (`640×480` + L/R touch rails + `AF` assist), discoverable **APPS** picker across `RoadChase`, `Eyes 1`, `Dither Gallery`, `Vibes`, and `Delsarte Giant Eye` (clean default art entry, opt-in `HUD` perf overlay), `zero_external_i2c` | **Built (`1,650,592 B` `huge_app` `app0`), C++17 host & headless-Chrome browser suite tested** ([live preview](https://yury-g.github.io/OpenToy-Coursework/waveshare-7-suite/)); **not flashed** onto hardware yet while read-only ROM check shows `GPIO8/SDA = 0` low |
| [Delsarte Smooth-Gaze Giant Eye](delsarte-loop/README.md) | **`1.0.1`** | `3 × 3` `GT911` capacitive touch retarget (`120 ms` saccade), `1.2 s` long-press Provenance, `4 s` hold → calm `480 ms` clockwise autoplay | **Installed (`949,168 B` `app0` readback match, `GT911` `0x814F` fix)** & UART0 boot/`GT911` (`touch_ready=3`, `touch_errs=0`)/`ST7262` verified; physical `v1.0.1` tap & visual checks open |

## External Modulino Knob (`ABX00107`) wiring requirement

- Do **not** plug an Arduino Qwiic / Modulino cable directly into **`H1` (`I2C`)** without verifying voltage and pin order first:
  1. Check jumper **`H2` (`I2C_VCC`)**: must be set to **`3V3`** (`1–2`), **never `5V`** (Modulino `ABX00107` is strictly `3.3 V` logic/supply).
  2. Build or verify a **signal-matched `HY2.0-4P` ↔ `JST SH 1.0 mm` adapter** with continuity confirmed while unplugged: `H1` pinout (`1 = VCC`, `2 = GND`, `3 = D_SDA`, `4 = D_SCL`) **swaps `VCC` and `GND`** relative to Qwiic (`1 = GND`, `2 = 3V3`, `3 = SDA`, `4 = SCL`).
- When no qualified `H1` knob is attached, firmware runs cleanly in touch + autoplay mode (`0x3A`/`0x3B` optional retry every `2 s`, zero broad I2C scans).
