# Waveshare 1.85C BOX (Rev 2) to Arduino Modulino Knob wiring guide

[← Waveshare 1.85C device track](README.md) · [Waveshare hardware reference](../../hardware/waveshare-round/README.md) · [Hardware source manifest](../../hardware/waveshare-round/SOURCES.md)

Documentation-only wiring reference for connecting an **Arduino Modulino Knob (`ABX00107`)** to the exposed **3.3 V I2C port (`J6`)** on the **Waveshare `ESP32-S3-Touch-LCD-1.85C-BOX-EN` (Rev 2 / V2)**.

![Waveshare 1.85C BOX Rev 2 to Arduino Modulino Knob ABX00107 I2C wiring diagram](images/waveshare-185c-modulino-wiring.svg)

*Original technical diagram derived from Waveshare 1.85C V2 schematic/docs, Arduino ABX00107 datasheet/schematic, and JST `eSH.pdf`. Wire colors are illustrative only — verify actual cable continuity while unplugged before applying power.*

## 1. Port identification (enclosure view vs. board view)

The black plastic BOX enclosure has **no external `I2C` or `UART` labels**; silkscreen labels are printed only on the internal blue PCB (inverted underneath the display when the BOX stands display-side up). Use physical rim landmarks rather than left/right descriptions alone:

| Port | Function | Manual item | External BOX rim landmarks | Use for Modulino? |
| --- | --- | --- | --- | --- |
| **`J6`** | **`I2C`** (`GPIO11` SDA, `GPIO10` SCL, `3V3`, `GND`) | Item 21 | White keyed 4-pin `SH1.0` socket between the **`RESET` button** and the **`Charge indicator` / `Type-C` port** (display-side rim). | **Yes — ONLY valid port** |
| **`J8`** | **`UART`** (`GPIO43` TXD, `GPIO44` RXD, `3V3`, `GND`) | Item 17 | White keyed 4-pin `SH1.0` socket on the opposite side of `Type-C`, near **`Power indicator`**, **`MIC2`**, and the **`Battery power supply ON/OFF`** switch (speaker-side rim). | **No — NEVER connect** |

> **Why `J8` (`UART`) must stay empty:** `J8` provides `3V3` and `GND` on the same two power positions as `J6`, so the Modulino Knob's green power LED (`D1`) will still light up on the wrong port while ESP32-S3 push-pull `UART0_TXD` (`GPIO43`) drives the Modulino's `SDA` (`PB7`) line.

## 2. Verified signal-matched mapping (`J6` ↔ `J1` / `J2`)

Both ends use 4-pin, `1.0 mm` pitch side-entry shrouded headers. Arduino specifies **`JST SM04B-SRSS-TB(LF)(SN)`** (mates with `JST SHR-04V-S`) on both parallel Qwiic ports (`J1` and `J2`). Waveshare calls its 4-wire ports/included cables **`SH1.0 4-pin`** (`1.0 mm` pitch) on the product page without listing a specific connector manufacturer part number in the V2 schematic.

**Consistent mating-face convention (`JST eSH.pdf`, p. 2):** looking **straight into the connector mouth** with the **PCB on the bottom** and the closed shroud roof on top, **JST Circuit No. 1 is far left** and **Circuit No. 4 is far right**. *(When the assembled BOX sits display-side up, the internal PCB is inverted above `J6`, so looking into the rim flips left and right relative to this board-down convention.)*

| Signal | Waveshare `J6` V2 schematic pin # | Waveshare `J6` probable JST cavity # *(conditional\*)* | Arduino Modulino `J1`/`J2` pin & JST cavity # | Electrical notes |
| --- | --- | --- | --- | --- |
| **`GND`** | `4` *(shell `0` = `GND`)* | `Cavity 1*` (far left, PCB below) | `Pin 1` / `Cavity 1` *(mounting `FIX` = `GND`)* | Common ground |
| **`3V3`** | `3` | `Cavity 2*` | `Pin 2` / `Cavity 2` (`+3V3` / `VCC`) | **3.3 V only** (`2.0–3.6 V` abs.; **no 5 V**) |
| **`SDA`** | `2` (`GPIO11`) | `Cavity 3*` | `Pin 3` / `Cavity 3` (`STM32 PB7`) | Shared V2 I2C data (`R45` `10 kΩ` pull-up on Waveshare) |
| **`SCL`** | `1` (`GPIO10`) | `Cavity 4*` | `Pin 4` / `Cavity 4` (`STM32 PB6`) | Shared V2 I2C clock (`R46` `10 kΩ` pull-up on Waveshare) |

*\*Schematic symbol numbers vs. physical cavity numbers:* Waveshare's V2 schematic draws `J6` numbered `1=SCL, 2=SDA, 3=3V3, 4=GND` (reverse numerical order relative to Arduino's `1=GND..4=SCL`), whereas Waveshare's official V1 port pinout photograph shows `GND, 3V3, SDA (GPIO11), SCL (GPIO10)` in standard Qwiic physical cavity order (PCB below, looking into mouth) and Waveshare's text table lists `GND, 3V3, SCL, SDA` without pin numbers. **Do not invert or cross wires purely from Waveshare's schematic pin numbering.** Treat Waveshare V2 `J6` physical cavity order as **conditional** until checked directly on the V2 PCB or confirmed with a continuity check.

## 3. Cable polarity & pre-power continuity check

1. **Check continuity while completely unplugged:** 4-pin `SH1.0` cables with identical-looking white `SHR-04V-S` housings are sold in two incompatible wirings:
   - **Standard 1:1 Qwiic (`Cavity 1↔1, 2↔2, 3↔3, 4↔4`):** matches `J6` if the V2 header follows Waveshare's V1 pinout photo (`GND, 3V3, SDA, SCL`).
   - **Flat reversed `SH1.0` (`Cavity 1↔4, 2↔3, 3↔2, 4↔1`):** swaps `GND↔SCL` and `3V3↔SDA`, risking power or bus damage.
2. **Never trust wire colors alone.** Wire insulation colors vary across vendors. Verify all four end-to-end connections by signal (`GND↔GND`, `3V3↔3V3`, `SDA↔SDA`, `SCL↔SCL`) using the Modulino Knob's labeled `J4` breakout pads (`GND`, `3V3`, `SDA`, `SCL`) and the molded Circuit No. 1 triangle mark on each `SHR-04V-S` housing before applying power.
3. **Custom / pigtail adapter option:** If a continuity check shows a mismatched harness, build or re-pin a signal-matched adapter (for example using two compatible 4-pin JST SH `1.0 mm` single-ended pigtails such as [Pololu #5522](https://www.pololu.com/product/5522), or repurposing an included Waveshare `SH1.0` pigtail after verifying its conductor order). Do not assume any stock cable or single pigtail automatically provides the required mapping without testing continuity first.

## 4. Shared V2 I2C bus & one-knob rule

- **Voltage:** `J6` supplies `3.3 V` (`3V3` rail, not `USB_5V`). The Modulino Knob requires `3.3 V` nominal (`2.0–3.6 V` STM32C011F4 range, ~3.4 mA typical) and is **not 5 V tolerant**.
- **Shared V2 peripherals on `GPIO11`/`GPIO10`:** Onboard 7-bit addresses documented in the V2 schematic/docs are `0x15` (`CST816` touch), `0x18` (`ES8311` audio codec), `0x20` (`TCA9554PWR` I/O expander), `0x40` (`ES7210` mic ADC), `0x51` (`PCF85063` RTC), and `0x6A`/`0x6B` (`QMI8658A` IMU if populated). None conflict with the Modulino Knob's default 7-bit address (`0x3A` or `0x3B`; listed as 8-bit `0x74`/`0x76` in Arduino's datasheet table).
- **Pull-ups & cable length:** Waveshare V2 provides `R45`/`R46` (`10 kΩ`) pull-ups to `3V3`, while the Modulino Knob ships with `R2`/`R3` (`4.7 kΩ`) **not mounted**. Keep the I2C cable short (`50–100 mm`) and fall back to `100 kHz` I2C if `400 kHz` shows errors.
- **Start with one knob (`0x3A` collision warning):** Two unmodified Modulino Knobs share the same default 7-bit address (`0x3A` / `0x3B`) and will collide on the shared bus. Start with a single knob on `J6` (leaving `J2` open). Only daisy-chain a second knob from `J2` after reprogramming one knob to a distinct non-conflicting address using the official [`Arduino_Modulino`](https://github.com/arduino-libraries/Arduino_Modulino) `AddressChanger` sketch.

## 5. Verification status

- **Schematic & manufacturer documentation verified:**
  - Waveshare V2 `J6` (`I2C`) and `J8` (`UART`) signal nets, `3V3` supply rail, and `R45`/`R46` (`10 kΩ`) pull-ups — verified from the archived V2 schematic ([`ESP32-S3-Touch-LCD-1.85C-V2--Schematic.pdf_.pdf`](../../hardware/waveshare-round/source/ESP32-S3-Touch-LCD-1.85C-V2--Schematic.pdf_.pdf), SHA-256 `88f11c93958fbda384ef7bf825924c4b8cd663052bd37c215f2f9a053c981c3a`).
  - Assembled BOX enclosure rim port locations (`J6` vs. `J8` landmarks) — verified from the [official Waveshare BOX port overview photo](https://www.waveshare.com/img/devkit/ESP32-S3-Touch-LCD-1.85C/ESP32-S3-Touch-LCD-1.85C-details-19-1.jpg) and [Waveshare 1.85C documentation](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C).
  - Arduino Modulino Knob `ABX00107` parallel `J1`/`J2` (`SM04B-SRSS-TB`) pinout, `J4` test pads, unpopulated `R2`/`R3` pull-ups, `3.3 V` supply limits, and default I2C address — verified from the [Arduino Modulino Knob docs](https://docs.arduino.cc/hardware/modulino-knob/), [ABX00107 datasheet](https://docs.arduino.cc/resources/datasheets/ABX00107-datasheet.pdf), and [ABX00107 schematics (V0.3)](https://docs.arduino.cc/resources/schematics/ABX00107-schematics.pdf).
  - JST SH `1.0 mm` Circuit No. 1 keying and mating geometry — verified from the [JST SH series page](https://www.jst-mfg.com/product/index.php?lang=2&series=231) and [JST `eSH.pdf` datasheet](https://www.jst.com/wp-content/uploads/2021/01/eSH.pdf).
- **Unverified physically by this guide:**
  - Direct inspection of the internal Rev 2.0 PCB silkscreen and physical `J6` pin-1 keying inside a closed BOX enclosure (physical cavity order above is inferred from Waveshare's V1 pinout photo and V2 board layout).
  - Any individual user's physical cable conductor order, wire colors, end-to-end continuity, or live I2C knob readout. Record end-to-end continuity measurements and live changing knob telemetry on `J6` separately during bench bring-up.

## 6. Official references

- Waveshare 1.85C documentation: https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C
- Waveshare 1.85C product page (`SH1.0 4-pin` cables): https://www.waveshare.com/product/esp32-s3-touch-lcd-1.85c.htm
- Waveshare BOX enclosure port photo: https://www.waveshare.com/img/devkit/ESP32-S3-Touch-LCD-1.85C/ESP32-S3-Touch-LCD-1.85C-details-19-1.jpg
- Archived Waveshare V2 schematic in this repo: [`hardware/waveshare-round/source/ESP32-S3-Touch-LCD-1.85C-V2--Schematic.pdf_.pdf`](../../hardware/waveshare-round/source/ESP32-S3-Touch-LCD-1.85C-V2--Schematic.pdf_.pdf)
- Arduino Modulino Knob (`ABX00107`) overview: https://docs.arduino.cc/hardware/modulino-knob/
- Arduino Modulino Knob (`ABX00107`) datasheet: https://docs.arduino.cc/resources/datasheets/ABX00107-datasheet.pdf
- Arduino Modulino Knob (`ABX00107`) schematics: https://docs.arduino.cc/resources/schematics/ABX00107-schematics.pdf
- Arduino Modulino library (`AddressChanger` sketch): https://github.com/arduino-libraries/Arduino_Modulino
- JST SH series specification: https://www.jst-mfg.com/product/index.php?lang=2&series=231 and https://www.jst.com/wp-content/uploads/2021/01/eSH.pdf
- Compatible 4-pin JST SH `1.0 mm` single-ended pigtail example (verify continuity before use): https://www.pololu.com/product/5522
