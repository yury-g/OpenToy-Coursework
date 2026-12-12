# Waveshare 7-inch touch LCD (`ESP32-S3-Touch-LCD-7`) device track

[**R4 folding deck comparison**](https://yury-g.github.io/OpenToy-Coursework/hinge-lab/) · [Assembly, tolerances and U1 downloads](../3d-printed-designs/retro-command-deck/hinge-lab/README.md) · Physical fit untested

[← All OpenToy projects](../README.md) · [Hardware reference & schematic](../../hardware/waveshare-7/README.md) · [Hardware manifest (`sources.json`)](../../hardware/waveshare-7/sources.json) · [Delsarte Giant Eye guide](delsarte-loop/README.md) · [Touch App Suite (5 apps including RoadChase)](app-suite/README.md)

**`ESP32-S3-Touch-LCD-7` · SKU `27078` · V1.2 hardware.** Touch cover glass `192.96 × 110.76 mm` (`154.88 × 86.72 mm` lens VA, `800 × 480` 16-bit RGB `ST7262` + `GT911` capacitive touch `0x5D` + `CH422G` I/O expander `0x24`/`0x38`). Firmware for `ESP32-S3-Touch-LCD-7B` (`1024 × 600`), `7C-BOX`, Nesso, E1002, and Waveshare `1.85C` is **not interchangeable**.

## Apps & status

| Project | Version | Controls & Motion | Status |
| --- | --- | --- | --- |
| [RoadChase Grand Tour and app suite](app-suite/README.md) | **`0.4.0`** | Native 800 × 480 car and boat tour with cockpit and chase cameras, four eras and Remix, Classic, Eyes 1, Dither Gallery, Vibes and Delsarte. Drag to steer, tap FIRE with a second finger, or switch to cockpit view. The physical knob remains unverified. | [Bench record](app-suite/BENCH.md) · [Play in a browser](https://yury-g.github.io/OpenToy-Coursework/waveshare-7-suite/tour.html) |
| [Delsarte Smooth-Gaze Giant Eye](delsarte-loop/README.md) | **`1.0.1`** | `3 × 3` `GT911` capacitive touch retarget (`120 ms` saccade), `1.2 s` long-press Provenance, `4 s` hold → calm `480 ms` clockwise autoplay | **Prior standalone installation (`949,168 B` `app0` readback match, `GT911` `0x814F` fix)** & UART0 boot/`GT911` (`touch_ready=3`, `touch_errs=0`)/`ST7262` verified; physical `v1.0.1` tap & visual checks open |

## External Modulino Knob (`ABX00107`) wiring requirement

- Do **not** plug an Arduino Qwiic / Modulino cable directly into **`H1` (`I2C`)** without verifying voltage and pin order first:
  1. Check jumper **`H2` (`I2C_VCC`)**: must be set to **`3V3`** (`1–2`), **never `5V`** (Modulino `ABX00107` is strictly `3.3 V` logic/supply).
  2. Build or verify a **signal-matched `HY2.0-4P` ↔ `JST SH 1.0 mm` adapter** with continuity confirmed while unplugged: `H1` pinout (`1 = VCC`, `2 = GND`, `3 = D_SDA`, `4 = D_SCL`) **swaps `VCC` and `GND`** relative to Qwiic (`1 = GND`, `2 = 3V3`, `3 = SDA`, `4 = SCL`).
- Grand Tour boots with **DIAL OFF**. A tap enables read-only checks while playing. The intended controls are turn to steer and press to fire. The connected knob failed packet validation in the [live check](app-suite/BENCH.md#physical-encoder-status). See the [control guide](app-suite/README.md#optional-arduino-modulino-knob). The standalone Delsarte firmware has its own retry policy.
