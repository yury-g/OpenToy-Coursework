# Arduino Nesso N1 hardware

[← Hardware gallery](../README.md) · [OpenToy Nesso projects](../../projects/nesso/README.md) · [Cables & connectors](../CABLES.md#2-qwiic--stemma-qt-jst-sh-100-mm-4-pin--logical-signal-wiring) · [Timestamped manifest (`sources.json`)](sources.json)

**Arduino `TPX00227` / M5Stack `DK001`** encloses an ESP32-C6 board with touchscreen (`FT6336U`), IMU (`BMI270`), charger/fuel gauge (`AW32001ECSR`/`BQ27220`), IO expanders, buzzer, and expansion ports. The STL casing model uses millimeters and pairs separated part copies beside the assembled case. Checked **2026-12-03**. [Arduino hardware page](https://docs.arduino.cc/hardware/nesso-n1/) · [M5Stack Nesso N1 docs](https://docs.m5stack.com/en/core/Arduino_Nesso_N1)

| Assembled STL preview | Full STL layout | Circuit schematic (`2025-03-27`) |
| --- | --- | --- |
| [<img src="previews/nesso-model.png" alt="Assembled casing geometry cropped from M5Stack’s Nesso N1 structure file" width="280">](previews/nesso-model.png) | [<img src="previews/nesso-all.png" alt="Complete Nesso STL with the assembled casing at left and separate parts at right" width="320">](previews/nesso-all.png) | [<img src="previews/nesso-n1.png" alt="Arduino Nesso N1 circuit schematic" width="240">](schematics/nesso-n1.png) |

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Mirrored** | [Arduino_Nesso_N1.stl](originals/Arduino_Nesso_N1.stl) (`20,696` triangles) | MIT ([license](licenses/M5Stack-MIT.txt)), [`M5_Hardware@dde6a98d`](https://github.com/m5stack/M5_Hardware/blob/dde6a98d8a487d298cf5451f6dbcbbca4e90ecdb/Products/DK001_Arduino_Nesso_N1/Structures/Arduino_Nesso_N1.stl) | [M5Stack Nesso N1 docs](https://docs.m5stack.com/en/core/Arduino_Nesso_N1) |
| Schematics / PCB / pinouts | **Mirrored** (+ pinout linked) | [Schematic PDF](originals/TPX00227-schematics.pdf), [full-res PNG](schematics/nesso-n1.png), [`TPX00227-cad-files.zip`](originals/TPX00227-cad-files.zip); [Full pinout PDF](https://docs.arduino.cc/resources/pinouts/TPX00227-full-pinout.pdf) | CC BY-SA 4.0 ([notice](licenses/Arduino-hardware.txt)), [`docs-content@733fec59`](https://github.com/arduino/docs-content/tree/733fec5999a248bf674fad9c51ec5376b2fef9b4/content/hardware/kits/maker/nesso-n1/downloads) | [Arduino hardware page](https://docs.arduino.cc/hardware/nesso-n1/) |
| Datasheets | **Linked-only** | [`TPX00227-datasheet.pdf`](https://docs.arduino.cc/resources/datasheets/TPX00227-datasheet.pdf) | Compiled PDF without separate embedded notice; linked at Arduino | [Arduino hardware page](https://docs.arduino.cc/hardware/nesso-n1/) |
| Official SDK / examples | **Linked-only** | [M5Stack Nesso N1 guide](https://docs.m5stack.com/en/core/Arduino_Nesso_N1) · [Arduino docs](https://docs.arduino.cc/hardware/nesso-n1/) | Vendor documentation pages | [Arduino hardware page](https://docs.arduino.cc/hardware/nesso-n1/) |
| Revisions / errata | **Documented** | Schematic dated `2025-03-27`; Gerbers cover `V1.0` main board + `StickC6L_FPC_8P_v0.2` FPC | Check local `TPX00227-cad-files.zip` | [Arduino hardware page](https://docs.arduino.cc/hardware/nesso-n1/) |

## I2C connections & bus map

**Sources (verified directly against schematic & datasheet):** [`TPX00227-schematics.pdf`](originals/TPX00227-schematics.pdf) (`733fec59`) and [`TPX00227-datasheet.pdf`](https://docs.arduino.cc/resources/datasheets/TPX00227-datasheet.pdf) (Sections 7.1–7.3).

- **Main shared `3.3 V` system bus (`SYS_SDA` = `GPIO 10`, `SYS_SCL` = `GPIO 8`, `400 kHz` max):**
  - Confirmed on `TPX00227-schematics.pdf` net connections (`U8` `G10/SDA`, `G8/SCL` -> `SYS_SDA` / `SYS_SCL`): routes directly to **`U1`** (`AW32001ECSR`), **`U2`** (`BQ27220YZFR`), **`U3`** (`PI4IOE5V6408`), **`U7`** (`BMI270`), internal display/touch B2B **`J5`** (`AXE512127D`), and external Qwiic connector **`J3`**.
  - **Pull-ups:** Onboard pull-up resistors are stated in `TPX00227-datasheet.pdf` Section 7.2 (`exact resistor ohm value requires visual schematic sheet inspection`).
- **Occupied 7-bit addresses on `SYS_SDA` / `SYS_SCL` (`Datasheet / schematic`):**
  - `0x38` — `FT6336U` capacitive touch controller (via internal B2B `J5`).
  - `0x43`, `0x44` — `PI4IOE5V6408` I/O expanders (`E0 @ 0x43`, `E1 @ 0x44`).
  - `0x49` — `AW32001A` / `AW32001ECSR` battery charger.
  - `0x55` — `BQ27220` battery fuel gauge.
  - `0x68` — `BMI270` 6-axis IMU (`SDO=GND` on schematic; `0x69` strapping alt unused here).
- **Grove port `J2` (`HY2.0-4P`, `GPIO 5` / `GPIO 4`):** `TPX00227-schematics.pdf` wires `J2` to `GND`, `INT_5VOUT`, `GROVE_IO1_O` (`GPIO 5`), and `GROVE_IO2_I` (`GPIO 4`). It is **not wired to the default shared `SYS_SDA`/`SYS_SCL` bus**. ESP32-C6 pins `GPIO 4/5` support `3.3 V`-only digital I/O or software/peripheral I2C if configured by firmware, **but** Pin 2 supplies `5 V` (`INT_5VOUT`, gated by `E1.P2` `GROVE_POWER_EN`) while GPIO pins `3` and `4` are **3.3 V-only (not 5 V tolerant)**.

```text
LOGICAL SCHEMATIC NETS ONLY (physical mating-face orientation not depicted from symbol)

TPX00227-schematics.pdf · J3 (QWIIC)      |  J2 (GROVE, not on default SYS_I2C)
Pin 1 : GND                               |  Pin 1 : GND
Pin 2 : SYS_3.3V (3.3 V rail)             |  Pin 2 : INT_5VOUT (5 V boost — NOT 3.3V!)
Pin 3 : SYS_SDA  (GPIO 10, shared bus)    |  Pin 3 : GROVE_IO1_O (GPIO 5, 3.3 V logic only)
Pin 4 : SYS_SCL  (GPIO 8,  shared bus)    |  Pin 4 : GROVE_IO2_I (GPIO 4, 3.3 V logic only)
```

## Connectors & cables

See [CABLES.md — Qwiic & HY2.0-4P Grove](../CABLES.md#2-qwiic--stemma-qt-jst-sh-100-mm-4-pin--logical-signal-wiring).

- **`J3` Qwiic (`PH1.0-4P` / `1.00 mm` JST SH 4-pin):** `1=GND`, `2=SYS_3.3V`, `3=SYS_SDA (GPIO 10)`, `4=SYS_SCL (GPIO 8)` (1:1 Qwiic cable).
- **`J2` Grove (`HY2.0-4P`, `2.00 mm` 4-pin):** `1=GND`, `2=INT_5VOUT (5 V)`, `3=GROVE_IO1_O (GPIO 5)`, `4=GROVE_IO2_I (GPIO 4)`.
- **Internal B2B `J4` (`AXE510127D`) vs external 8-pin HAT port:** On the main PCB schematic, **`J4` (`AXE510127D`)** is an **internal 10-pin Panasonic narrow-pitch mezzanine B2B connector** (+ 4 mounting pads) routing through `StickC6L_FPC_8P_v0.2` (inside `TPX00227-cad-files.zip`) to the **external 8-pin M5StickC-compatible HAT socket** (`GND`, `5VOUT`, `VBAT`, `3V3`, `5VIN`, `HAT_IO1..3`; note external HAT connector SKU/pitch requires checking `FPC`/`DWF` CAD or physical unit). Separately, **`J5` (`AXE512127D`)** is the internal 12-pin `LCD&TP` B2B connector.
- **USB & battery:** USB-C (`J1`, `USB_C_16P_Horizontal`, data + charge); internal `250 mAh` LiPo cell inside enclosure.

<details>
<summary>Complete timestamped archive inventory & upstream references (see sources.json · checksums.json)</summary>

- Local file hashes, legacy flags (`retrieved_at: null` for `Arduino_Nesso_N1.stl`), and live `checked_at` HTTP verification timestamps live in [`sources.json`](sources.json) and [`checksums.json`](checksums.json).
- Original model STL header: `STICKC6L_00_01_ASM_V1_ASM`. [Arduino hardware notice](licenses/Arduino-hardware.txt) · [M5Stack MIT notice](licenses/M5Stack-MIT.txt).

</details>
