# Waveshare ESP32-S3-LCD-1.47B

[← Hardware gallery](../README.md) · [OpenToy 1.47B app suite](../../projects/waveshare-1.47b/README.md) · [Interactive 3D viewer](https://yury-g.github.io/OpenToy-Coursework/devices/waveshare-1.47b/) · [Verification record](../../projects/waveshare-1.47b/RESULT.md) · [Cables & connectors](../CABLES.md#1-connector-family-matrix--verified-outer-dimensions) · [Timestamped manifest (`sources.json`)](sources.json)

**`ESP32-S3-LCD-1.47B`** (`ESP32-S3R8`, `1.47"` `172 × 320` non-touch ST7789 display + `QMI8658` IMU + RGB LED). Distinct from the non-B `LCD-1.47` (no IMU), `Touch-LCD-1.47`, and `Touch-LCD-1.69`. Checked **2026-12-03**. [Waveshare 1.47B docs](https://docs.waveshare.com/ESP32-S3-LCD-1.47B)

<img src="previews/product.jpg" width="260" alt="Waveshare ESP32-S3-LCD-1.47B product photograph"> [<img src="../../projects/waveshare-1.47b/previews/waveshare-1.47b-tour.gif" width="330" alt="Simulated C++ Scene.h 320x172 6-app tour for Waveshare ESP32-S3-LCD-1.47B">](https://yury-g.github.io/OpenToy-Coursework/devices/waveshare-1.47b/)

*Left: manufacturer photograph (`Apache-2.0`). Right: simulated `320 × 172` C++ `Scene.h` renderer preview; [open simplified mm-scale Three.js viewer](https://yury-g.github.io/OpenToy-Coursework/devices/waveshare-1.47b/) ([viewer guide](../../devices/README.md)).*

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Linked-only** (+ photo mirrored) | [`product.jpg`](previews/product.jpg) mirrored; [`ESP32-S3-LCD-1.47B_20260204.zip` (`2.98 MB`, `.stp`/`.dwg`/`.pdf`)](https://files.waveshare.com/wiki/ESP32-S3-LCD-1.47B/ESP32-S3-LCD-1.47B_20260204.zip) | Photo Apache-2.0 (`waveshareteam@61051c7a`); file-server CAD ZIP has no explicit license (linked-only) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-LCD-1.47B/Resources-And-Documents) |
| Schematics / PCB / pinouts | **Mirrored** | [`ESP32-S3-LCD-1.47B-Schematic-V1.2.pdf`](source/ESP32-S3-LCD-1.47B-Schematic-V1.2.pdf) | Apache-2.0 ([license](LICENSE-Waveshare.txt)), [`waveshareteam@61051c7a`](https://github.com/waveshareteam/ESP32-S3-LCD-1.47B/tree/61051c7abe6c07e7559f4dcb481eee2c569871ac) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-LCD-1.47B/Resources-And-Documents) |
| Datasheets | **Linked-only** | [`1.47inch_LCD_Datasheet.pdf`](https://files.waveshare.com/wiki/ESP32-S3-LCD-1.47B/1.47inch_LCD_Datasheet.pdf), [`esp32-s3_datasheet_en.pdf`](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf) | Vendor PDFs (linked-only) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-LCD-1.47B/Resources-And-Documents) |
| Official SDK / examples | **Linked-only** | [`waveshareteam/ESP32-S3-LCD-1.47B`](https://github.com/waveshareteam/ESP32-S3-LCD-1.47B/tree/61051c7abe6c07e7559f4dcb481eee2c569871ac) | Apache-2.0 | [Waveshare 1.47B docs](https://docs.waveshare.com/ESP32-S3-LCD-1.47B) |
| Revisions / errata | **Documented** | `V1.2` schematic mirrored (`2026-02-04` file-server schematic copy linked); `GPIO 1` `BAT_ADC` unqualified | Check hardware before enabling battery telemetry | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-LCD-1.47B/Resources-And-Documents) |

## I2C connections & bus map

**Sources:** [`ESP32-S3-LCD-1.47B-Schematic-V1.2.pdf`](source/ESP32-S3-LCD-1.47B-Schematic-V1.2.pdf) and live OpenToy check on `2026-12-02`.

- **Internal `3.3 V` I2C bus:** **`GPIO 48` (`SDA`)** and **`GPIO 47` (`SCL`)** (internal pull-ups in `V1.2` schematic).
- **Occupied 7-bit address:**
  - `0x6B` — `QMI8658` 6-axis IMU (**Verified live on OpenToy bench** `2026-12-02`: `WHO_AM_I=0x05`, `0` errors; `0x6A` also probed; schematic `INT1=GPIO 12`, `INT2=GPIO 13`).
- **No external Qwiic / Grove port:** No dedicated external I2C connector is present on the board. Absent hardware: no touch controller, no RTC, no speaker/mic, no battery fuel gauge.

## Connectors & cables

See [CABLES.md](../CABLES.md#1-connector-family-matrix--verified-outer-dimensions).

- **USB:** `USB Type-C` (`USB_N=GPIO 19`, `USB_P=GPIO 20` native USB). Requires a data-capable USB-C cable for flashing/serial.
- **No external battery plug:** `ETA6098` + `BAT_ADC` (`GPIO 1`) exist in `V1.2` schematic, **unqualified** in OpenToy (`BAT --`).

## Hardware mapping & timestamped archive

<details>
<summary>Expand GPIO mapping, live check summary, and timestamped provenance (sources.json)</summary>

| Function | Manufacturer mapping |
| --- | --- |
| Display | `ST7789`, `172 × 320` (`320 × 172` `rotation(1)`); SPI `SCLK 40` / `MOSI 45` / `CS 42` / `DC 41` / `RST 39` / `BL 46` (col offset `34`, row `0`) |
| App button (exception) | `BOOT` (`GPIO 0`, active LOW, `10 kΩ` pull-up); `RESET` is hardware-only |
| RGB LED | `WS2812B-0807` on `GPIO 38` (kept OFF by OpenToy) |

- [File-server schematic copy](https://files.waveshare.com/wiki/ESP32-S3-LCD-1.47B/ESP32-S3-LCD-1.47B_schematic_diagram.pdf) · [`sources.json`](sources.json) · [Apache-2.0](LICENSE-Waveshare.txt).

</details>
