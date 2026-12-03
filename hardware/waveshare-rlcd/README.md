# Waveshare 4.2-inch reflective LCD (`RLCD-4.2`)

[← Hardware gallery](../README.md) · [ditherCam project](../../projects/ditherCam/README.md) · [ditherCam enclosure](../../projects/3d-printed-designs/ditherCam/README.md) · [Cables & connectors](../CABLES.md#4-battery--unknown-connectors-summary) · [Timestamped manifest (`sources.json`)](sources.json)

**`ESP32-S3-RLCD-4.2` (`SKU 33298` / `-EN 33507`)** drives a `300 × 400` reflective `ST7305` LCD alongside `ES8311` / `ES7210` audio, `PCF85063` RTC, `SHTC3` temp/humidity sensor, microSD, and `18650` battery holder. OpenToy targets **`RLCD-4.2` (`V1` `13.50 mm` / `V2` `14.10 mm` spacer revisions)** — not `RLCD-4.2B`. Checked **2026-12-03**. [Waveshare RLCD-4.2 docs](https://docs.waveshare.com/ESP32-S3-RLCD-4.2)

![Waveshare product photograph of the display and its rear hardware](previews/product.webp)

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Mirrored** (`V1` + `V2`) | [`V1.rar`](source/ESP32-S3-RLCD-4.2-V1.rar) (`2025-12-08`, STEP/DXF/PDF), [`V2.zip`](source/ESP32-S3-RLCD-4.2-V2.zip) (`2026-10-10`, STP/DXF/PDF), [`product.webp`](previews/product.webp) | Apache-2.0 ([license](LICENSE-Waveshare.txt)), [`waveshareteam@53d236e9`](https://github.com/waveshareteam/ESP32-S3-RLCD-4.2/tree/53d236e9e34da88e90733a863b818aad2f7ced87/hardware/mechanical/ESP32-S3-RLCD-4.2) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-RLCD-4.2/Resources-And-Documents) |
| Schematics / PCB / pinouts | **Linked-only** + SVG map | [`ESP32-S3-RLCD-4.2-schematic.pdf`](https://files.waveshare.com/wiki/ESP32-S3-RLCD-4.2/ESP32-S3-RLCD-4.2-schematic.pdf), [functional SVG](previews/electronics.svg) | Schematic PDF on `files.waveshare.com` lacks explicit license (linked-only) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-RLCD-4.2/Resources-And-Documents) |
| Datasheets | **Linked-only** | [`ST_7305_V0_2.pdf`](https://files.waveshare.com/wiki/common/ST_7305_V0_2.pdf), [`ES8311.DS.pdf`](https://files.waveshare.com/wiki/common/ES8311.DS.pdf), [`SHTC3_Datasheet.pdf`](https://files.waveshare.com/wiki/common/SHTC3_Datasheet.pdf), [`PCF85063A`](https://files.waveshare.com/wiki/common/Pcf85063atl1118-NdPQpTGE-loeW7GbZ7.pdf), [`esp32-s3_datasheet_en.pdf`](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf) | Vendor PDFs (linked-only) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-RLCD-4.2/Resources-And-Documents) |
| Official SDK / examples | **Linked-only** | [`waveshareteam/ESP32-S3-RLCD-4.2`](https://github.com/waveshareteam/ESP32-S3-RLCD-4.2/tree/53d236e9e34da88e90733a863b818aad2f7ced87) | Apache-2.0 | [Waveshare RLCD-4.2 docs](https://docs.waveshare.com/ESP32-S3-RLCD-4.2) |
| Revisions / errata | **Mirrored** | Both `V1` (`3.75 mm` spacer / `13.50 mm` body) and `V2` (`4.35 mm` spacer / `14.10 mm` body) preserved; `4.2B` (`29.5 MB`) excluded | Check QC spacer height on physical unit | [Dimensions guide](https://docs.waveshare.com/ESP32-S3-RLCD-4.2#dimensions) |

## I2C connections & bus map

**Sources:** [`ESP32-S3-RLCD-4.2-schematic.pdf`](https://files.waveshare.com/wiki/ESP32-S3-RLCD-4.2/ESP32-S3-RLCD-4.2-schematic.pdf) and [`projects/waveshare-rlcd-4.2/firmware/RlcdEyes/Board.cpp`](../../projects/waveshare-rlcd-4.2/firmware/RlcdEyes/Board.cpp).

- **Internal `3.3 V` I2C bus:** **`GPIO 13` (`SDA`)** and **`GPIO 14` (`SCL`)** (verify external pad breakout pull-ups against schematic PDF).
- **Occupied 7-bit addresses (`Datasheet` + `OpenToy firmware definitions`):**
  - `0x18` — `ES8311` audio codec.
  - `0x40` — `ES7210` microphone ADC.
  - `0x51` — `PCF85063` RTC.
  - `0x70` — `SHTC3` temperature/humidity sensor.
- **No Qwiic / Grove I2C socket** on the board; peripheral expansion uses exposed header pins if populated.

## Connectors & cables

See [CABLES.md](../CABLES.md#4-battery--unknown-connectors-summary).

- **Speaker (`SPK`):** Vendor-labeled `1.25 mm` 2-pin connector (`"MX1.25"`, exact maker/series `Unknown`).
- **RTC battery:** Dedicated RTC independent cell header (`1.25 mm` vendor label `"PH1.25"`, distinct from `2.00 mm` `JST PH`).
- **Main battery & USB:** Onboard `18650` battery holder + `USB Type-C` (`5.1 kΩ` / native USB data).

## Mechanical revisions & vendor drawings

<details>
<summary>Expand V1/V2 thickness comparison, vendor diagrams, and timestamped provenance (sources.json)</summary>

![Functional overview of the Waveshare board circuitry](previews/electronics.svg)

| Revision | LCD-to-acrylic spacing | Body thickness | Mirrored local archive (Apache-2.0) | Upstream mirror |
| --- | --- | --- | --- | --- |
| **V1 · 2025-12-08** | `3.75 mm` | `13.50 mm` | [`ESP32-S3-RLCD-4.2-V1.rar`](source/ESP32-S3-RLCD-4.2-V1.rar) | [`3dFile.rar`](https://files.waveshare.com/wiki/ESP32-S3-RLCD-4.2/ESP32-S3-RLCD-4.2-3dFile.rar) |
| **V2 · 2026-10-10** | `4.35 mm` | `14.10 mm` | [`ESP32-S3-RLCD-4.2-V2.zip`](source/ESP32-S3-RLCD-4.2-V2.zip) | [`20261010.zip`](https://files.waveshare.com/wiki/ESP32-S3-RLCD-4.2/ESP32-S3-RLCD-4.2_20261010.zip) |

- PCB footprint: **`69.1 × 92.5 mm`**, mounting holes **`62.1 × 85.5 mm`**.
- ![Waveshare pin-to-peripheral diagram](https://www.waveshare.net/photo/LCD/ESP32-S3-RLCD-4.2/ESP32-S3-RLCD-4.2-details-10.jpg)
- ![Waveshare V1 orthographic views](https://docs.waveshare.com/assets/images/ESP32-S3-RLCD-4.2-ProductSize-15ee5bf4861e7963ca32409a7fdb4d00.webp)
- ![Waveshare V2 orthographic views](https://www.waveshare.net/photo/LCD/ESP32-S3-RLCD-4.2/ESP32-S3-RLCD-4.2-size.jpg?v=26010402)
- Full provenance & hashes in [`sources.json`](sources.json) · [Photo source](https://github.com/waveshareteam/ESP32-S3-RLCD-4.2/blob/53d236e9e34da88e90733a863b818aad2f7ced87/docs/images/esp32-s3-rlcd-4.2.webp) · [Apache-2.0](LICENSE-Waveshare.txt).

</details>
