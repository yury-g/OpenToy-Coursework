# Waveshare round display and speaker box (`1.85C`)

[← Hardware gallery](../README.md) · [OpenToy Waveshare 1.85C guide](../../projects/waveshare-1.85c/README.md) · [Cables & connectors](../CABLES.md#4-battery--unknown-connectors-summary) · [Timestamped manifest (`sources.json`)](sources.json)

**`ESP32-S3-Touch-LCD-1.85C-BOX-EN` · `V2` · `SKU 30685`** pairs a `1.85"` (`360 × 360`) capacitive round display (`CST816S`) with an enclosure containing `ES8311` / `ES7210` audio, `QMI8658A` IMU, `PCF85063A` RTC, `TCA9554PWR` I/O expander, and speaker. Look for **`Rev2.0`** on the PCB or a **`V2`** QC sticker — **V1 and V2 have incompatible touch/I2C wiring**. Checked **2026-12-03**. [Waveshare docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C)

[![Complete single-sheet V2 schematic](previews/schematic-v2.png)](previews/schematic-v2.png)

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Partial** (head DXF/PDF mirrored; **no STEP**) | [`dimension.dxf`](source/ESP32-S3-Touch-LCD-1.85C-dimension.dxf), [`dimension.pdf`](source/ESP32-S3-Touch-LCD-1.85C-dimension.pdf), [envelope SVG](previews/speaker-box-envelope.svg); **BOX-EN 3D STEP unavailable** | Apache-2.0 ([license](LICENSE-Waveshare.txt)), [`waveshareteam@eb7b13a6`](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.85C/tree/eb7b13a699fe3a1b1a23b49efc459e8caca3bd81/hardware) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C/Resources-And-Documents) |
| Schematics / PCB / pinouts | **Mirrored** | [V2 schematic PDF](source/ESP32-S3-Touch-LCD-1.85C-V2--Schematic.pdf_.pdf), [schematic PNG](previews/schematic-v2.png) | Apache-2.0, [`waveshareteam@eb7b13a6`](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.85C/tree/eb7b13a699fe3a1b1a23b49efc459e8caca3bd81/hardware) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C/Resources-And-Documents) |
| Datasheets | **Linked-only** | [`esp32-s3_datasheet_en.pdf`](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf), [`ES8311.DS.pdf`](https://files.waveshare.com/wiki/common/ES8311.DS.pdf), [`CST816S_Datasheet_EN.pdf`](https://files.waveshare.com/wiki/common/CST816S_Datasheet_EN.pdf), [`QMI8658A.pdf`](https://files.waveshare.com/wiki/common/QMI8658A.pdf), [`PCF85063A.pdf`](https://files.waveshare.com/wiki/common/PCF85063A.pdf) | Vendor file server PDFs (no explicit license inside files) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C/Resources-And-Documents) |
| Official SDK / examples | **Linked-only** | Demos hosted inside [`waveshareteam/ESP32-S3-Touch-LCD-1.85C`](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.85C/tree/eb7b13a699fe3a1b1a23b49efc459e8caca3bd81) | Apache-2.0 | [Waveshare 1.85C docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C) |
| Revisions / errata | **Mirrored** | [V1 schematic PDF](source/ESP32-S3-Touch-LCD-1.85C-V1--Schematic.pdf_.pdf) kept separate from OpenToy target **V2** | `V1` leaves LCD TP `GPIO 10/11` as `NC`; `V2` uses `GPIO 11/10` | [Waveshare 1.85C docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85C) |

## I2C connections & bus map

**Source:** [`ESP32-S3-Touch-LCD-1.85C-V2--Schematic.pdf_.pdf`](source/ESP32-S3-Touch-LCD-1.85C-V2--Schematic.pdf_.pdf).

- **V2 shared `3.3 V` I2C bus:** **`GPIO 11` (`SDA`)** and **`GPIO 10` (`SCL`)** (differs from `V1`, where `GPIO 10/11` on the display header are `NC`).
- **Exposed external I2C header:** Waveshare documents a 4-signal `I2C` header (`GND`, `3V3`, `SCL` = `GPIO 10`, `SDA` = `GPIO 11`) wired to this shared bus; **exact housing family/pitch (`1.25 mm` vs `1.00 mm`) and pull-up resistor BOM values remain `Unknown`** until confirmed directly from PCB silkscreen/bom check before cabling.
- **Occupied 7-bit addresses on the V2 bus (all `Datasheet / schematic`):**
  - `0x15` — `CST816S` capacitive touch controller.
  - `0x18` — `ES8311` audio codec.
  - `0x40` — `ES7210` microphone ADC.
  - `0x6B` (or `0x6A`) — `QMI8658A` 6-axis IMU.
  - `0x51` — `PCF85063` RTC.
  - `0x20..0x27` range (`0x20` typical) — `TCA9554PWR` I/O expander.

## Connectors & cables

See [CABLES.md — Unverified 1.25 mm connectors](../CABLES.md#4-battery--unknown-connectors-summary).

- **Battery / Speaker (vendor label `"MX1.25"`):** `1.25 mm` 2-pin receptacle (exact manufacturer series & mating plug SKU `Unknown` — distinct from `2.00 mm` `JST PH`); verify `+`/`-` against schematic before mating replacement cells.
- **Exposed I2C header:** Exact connector family/pitch/pin `1..4` ordering is unconfirmed in the vendor markdown table (`GND`, `3V3`, `SCL`, `SDA` listed); do not assume a Qwiic `PH1.0-4P` cable fits without inspecting the receptacle.

## Housing & DXF previews

<details>
<summary>Expand Waveshare enclosure dimensions, DXF views, and checksums (see SOURCES.md · sources.json)</summary>

![Waveshare front, rear and side dimensioned render of the complete speaker box](https://www.waveshare.net/photo/development-board/ESP32-S3-Touch-LCD-1.85C/ESP32-S3-Touch-LCD-1.85C-details-size-2.jpg?v=260212)

[![Orthographic and isometric views rendered from the original display-head DXF](previews/dimensions-dxf.png)](previews/dimensions-dxf.png)

- Speaker box is approximately **`58 mm` diameter × `51.1 mm` tall**; display head **`58 × 17 mm`** (`Ø46.08 mm` visible touch window).
- [Speaker-box envelope SVG](previews/speaker-box-envelope.svg) · [Dimension DXF](source/ESP32-S3-Touch-LCD-1.85C-dimension.dxf) · [Dimension PDF](source/ESP32-S3-Touch-LCD-1.85C-dimension.pdf) · [Dimension sheet PNG](previews/dimension-sheet.png) · [`SOURCES.md`](SOURCES.md) · [`sources.json`](sources.json) · [Apache-2.0](LICENSE-Waveshare.txt).

</details>
