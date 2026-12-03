# Waveshare ESP32-S3-Touch-LCD-1.69

[← Hardware gallery](../README.md) · [Curious + Gravity Water firmware](../../projects/waveshare-1.69/README.md) · [Cables & connectors](../CABLES.md#4-battery--unknown-connectors-summary) · [Timestamped manifest (`sources.json`)](sources.json)

**`SKU 27350`** pairs an `ESP32-S3R8` (`8 MB` PSRAM / `16 MB` flash) with a `1.69"` (`240 × 280`) capacitive touch ST7789V2 display, `QMI8658C` IMU, `PCF85063` RTC, buzzer, and three side buttons. This is the rectangular **touch** model (distinct from LCD-only, `1.47B`, and round `1.85C`). Checked **2026-12-03**. [Waveshare 1.69 docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.69)

| Product photograph | Pinout diagram | Mechanical dimensions |
| --- | --- | --- |
| [<img src="previews/product.jpg" width="230" alt="Waveshare ESP32-S3-Touch-LCD-1.69 product photograph">](previews/product.jpg) | [<img src="previews/pinout.webp" width="230" alt="Waveshare 1.69 pinout diagram">](previews/pinout.webp) | [<img src="previews/dimension-size.webp" width="230" alt="Waveshare 1.69 dimension drawing">](previews/dimension-size.webp) |

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Partial** (`webp` mirrored; **STEP linked**) | [`dimension-size.webp`](previews/dimension-size.webp); [`ESP32-S3-Touch-LCD-1_69.zip` (`2.1 MB` `.stp`)](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.69/ESP32-S3-Touch-LCD-1_69.zip) (`SHA-256 e9f1555...cb314`) + [`_size.pdf`](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.69/esp32-s3-touch-lcd-1_69_size.pdf) | Images Apache-2.0 (`waveshareteam@f24f10d5`); `.zip`/`.pdf` on file server lack explicit license (linked-only) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.69/Resources-And-Documents) |
| Schematics / PCB / pinouts | **Mirrored** | [`ESP32-S3-Touch-LCD-1.69_V2.1.pdf`](source/ESP32-S3-Touch-LCD-1.69_V2.1.pdf), [`pinout.webp`](previews/pinout.webp) | Apache-2.0 ([license](LICENSE-Waveshare.txt)), [`waveshareteam@f24f10d5`](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.69/tree/f24f10d53d4cff5c2e2ac47a2e23da39a82454a6) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.69/Resources-And-Documents) |
| Datasheets | **Linked-only** | [`esp32-s3_datasheet_en.pdf`](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf), [`ST7789V2.pdf`](https://files.waveshare.com/wiki/common/ST7789V2.pdf), [`CST816S_Datasheet_EN.pdf`](https://files.waveshare.com/wiki/common/CST816S_Datasheet_EN.pdf), [`QMI8658C.pdf`](https://files.waveshare.com/wiki/common/QMI8658C.pdf), [`PCF85063A.pdf`](https://files.waveshare.com/wiki/common/PCF85063A.pdf) | Vendor file server PDFs | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.69/Resources-And-Documents) |
| Official SDK / examples | **Linked-only** | [`waveshareteam/ESP32-S3-Touch-LCD-1.69`](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.69/tree/f24f10d53d4cff5c2e2ac47a2e23da39a82454a6) | Apache-2.0 | [Waveshare 1.69 docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.69) |
| Revisions / errata | **Mirrored** | Earlier [`ESP32-S3-Touch-LCD-1.69.pdf`](source/ESP32-S3-Touch-LCD-1.69.pdf) preserved alongside `V2.1` | Exact PCB revision on the two OpenToy bench boards still needs visual verification | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.69/Resources-And-Documents) |

## I2C connections & bus map

**Sources:** [`ESP32-S3-Touch-LCD-1.69_V2.1.pdf`](source/ESP32-S3-Touch-LCD-1.69_V2.1.pdf) and OpenToy firmware probe (`Curious` / `Gravity Water`).

- **Internal shared `3.3 V` bus:** **`GPIO 11` (`SDA`)** and **`GPIO 10` (`SCL`)** (pull-ups shown as `10 kΩ` in `V2.1` schematic vector notes; verify resistor placement on physical rev).
- **Occupied 7-bit addresses:**
  - `0x15` — `CST816T` capacitive touch (**Observed on OpenToy bench**; reset `GPIO 13`, IRQ `GPIO 14`).
  - `0x6B` — `QMI8658C` 6-axis IMU (`SAO=VCC3V3` in `V2.1` schematic; `0x6A` also probed in OpenToy firmware, `WHO_AM_I=0x05`, **Verified on bench**, `INT1=GPIO 38`).
  - `0x51` — `PCF85063` RTC (`INT=GPIO 39`, **Datasheet / schematic**; not enabled by current OpenToy firmware).
- **External access:** Edge expansion pads expose header pins rather than a Qwiic/Grove socket (`pinout.webp`).

## Connectors & cables

See [CABLES.md](../CABLES.md#4-battery--unknown-connectors-summary).

- **Main rechargeable LiPo & RTC battery:** Vendor-labeled `1.25 mm` 2-pin main battery receptacle (`"MX1.25"`, exact maker/series `Unknown` — distinct from `2.00 mm` `JST PH`) + dedicated RTC battery header (verify polarity against board markings before mating).
- **USB:** `USB Type-C` (`GPIO 19/20` native USB).

## Coordinate frame & full hardware mapping

<details>
<summary>Expand GPIO table, STL glass coordinate frame, and timestamped provenance (sources.json)</summary>

| Function | Manufacturer mapping |
| --- | --- |
| Display | `ST7789V2`, `240 × 280`; SPI CLK `6`, MOSI `7`, CS `5`, DC `4`, RST `8`, BL `15` |
| Power & IO | PWR sense `40`, hold `41`; battery ADC `1` (3:1 divider); buzzer `42`; BOOT `0`, RST `CHIP_PU` |

- Glass measures `33.13 × 41.13 mm` (`Y = -1.273 mm`, front toward `+Z`, buttons on `+X` at `Y = -9.758 / -0.846 / 8.065 mm`, `Z = -3.2 mm`).
- `BoardAxes.h` in `0.2.1-dev` maps `(ax, ay)` to screen-down `(ay, -ax)`; physical tilt recheck remains pending. PLA enclosure CAD in historical OpenToy checkpoint `836d5ff` is not ported here.
- Full timestamps and hashes live in [`sources.json`](sources.json) and [Apache-2.0](LICENSE-Waveshare.txt).

</details>
