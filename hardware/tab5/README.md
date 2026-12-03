# M5Stack Tab5 — manufacturer hardware

[← Hardware gallery](../README.md) · [OpenToy Tab5 project](../../projects/tab5/README.md) · [Cables & connectors](../CABLES.md#3-hy20-4p-grove-200-mm-4-pin--board-specific-pin-orders) · [Timestamped manifest (`sources.json`)](sources.json)

**Tab5 `C145` / kit `K145` (ESP32-P4).** OpenToy’s enrolled display is `ST7123` (`720 × 1280` MIPI-DSI + `0x55` touch); schematic previews identify `B08`, while the separated-parts STL carries no mechanical revision label (`128 × 556.44 × 12` source units — not the assembled tablet footprint). Checked **2026-12-03**. [Official M5Stack Tab5 docs](https://docs.m5stack.com/en/core/Tab5)

| View A | View B |
| --- | --- |
| [![Tab5 original mesh, view A](previews/Tab5-front.png)](originals/Tab5.stl) | [![Tab5 original mesh, view B](previews/Tab5-back.png)](originals/Tab5.stl) |

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Mirrored** + size linked | [`Tab5.stl`](originals/Tab5.stl) (`1,702,084` B); [`C145_Model_Size_page_01.png`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/C145_Model_Size_page_01.png) (CDN) | MIT ([license](licenses/M5_Hardware-MIT.txt)), [`M5_Hardware@d3ae864f`](https://github.com/m5stack/M5_Hardware/blob/d3ae864f161167af3f9698214012e1d135adc357/Products/C145_Tab5/Structures/Tab5.stl); CDN image linked-only | [M5Stack Tab5 docs](https://docs.m5stack.com/en/core/Tab5) |
| Schematics / PCB / pinouts | **Linked-only** | [`Tab5_Schematics_PDF.pdf`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf), [`C145_Pinmap_Overview.png`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/C145_Pinmap_Overview.png), 5× CDN `.webp` sheets | Redistribution rights not established for M5Stack CDN assets; no editable EDA files in `M5_Hardware` | [M5Stack Tab5 docs](https://docs.m5stack.com/en/core/Tab5) |
| Datasheets | **Linked-only** | [`Tab5.pdf`](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/static/pdf/static/en/core/Tab5.pdf), [`esp32-p4_datasheet_en.pdf`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/esp32-p4_datasheet_en.pdf), [`INA226.pdf`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/INA226.pdf), [`ES8388.pdf`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1141/ES8388.pdf), [`ES7210.PDF`](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/datasheet/core/K128%20CoreS3/ES7210.PDF), [`BMI270.PDF`](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/products/app/Stamp%20Fly/BMI270.PDF) | Vendor/chip CDN PDFs (linked-only) | [M5Stack Tab5 docs](https://docs.m5stack.com/en/core/Tab5) |
| Official SDK / examples | **Linked-only** | [`m5stack/M5Unified`](https://github.com/m5stack/M5Unified) | MIT | [M5Stack Tab5 docs](https://docs.m5stack.com/en/core/Tab5) |
| Revisions / errata | **Documented** | Schematic files labeled `B08`; touch/camera controller variants exist (`ST7123` `0x55` vs `GT911` `0x5D`/`0x14`) | Match installed unit before hardware design | [M5Stack Tab5 docs](https://docs.m5stack.com/en/core/Tab5) |

## I2C connections & bus map

**Sources:** [`docs.m5stack.com/en/core/Tab5`](https://docs.m5stack.com/en/core/Tab5) and [`Tab5_Schematics_PDF.pdf`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf).

- **Two separate I2C buses (`3.3 V` logic on both, different power pin voltage on `Port A`):**
  1. **Internal peripheral bus (`GPIO 31 = SDA`, `GPIO 32 = SCL`, `3.3 V`):**
     - `0x55` — `ST7123` capacitive touch (**Observed on OpenToy** unit; alternate display panel revs use `GT911` at `0x5D` / `0x14`).
     - `0x41` — `INA226` power monitor (**Datasheet / schematic**; M5Stack probe flags `0x2260`).
     - `0x10` — `ES8388` audio codec (**Datasheet / schematic**).
     - `0x40` — `ES7210` microphone ADC (**Datasheet / schematic**).
     - `0x68` — `BMI270` 6-axis IMU (**Datasheet / schematic**).
     - `0x32` — `RX8130` RTC (**Datasheet / schematic**).
     - `0x43`, `0x44` — `PI4IOE5V6408` IO expanders (**Datasheet / schematic**).
     - `0x36` — `SC202CS` camera SCCB (**Datasheet / schematic**).
  2. **External `Port A` (`GPIO 53 = SDA`, `GPIO 54 = SCL`, `3.3 V` GPIO, `5 V` VCC power pin):** Isolated from internal touch/audio/IMU bus. Do **not** connect un-regulated `3.3 V`-only breakouts to `Port A` Pin 2 (`5 V`) without a regulator (`Unknown` external pull-up values on Port A schematic sheet without full sheet readout).

```text
LOGICAL SCHEMATIC NETS ONLY (physical mating-face orientation requires PCB inspection)
Tab5 Port A (HY2.0-4P / Grove 2.00 mm receptacle)
Pin 1 : GND
Pin 2 : +5V  (5 V supply — NOT 3.3 V Qwiic power!)
Pin 3 : SDA  (GPIO 53, 3.3 V logic)
Pin 4 : SCL  (GPIO 54, 3.3 V logic)
```

## Connectors & cables

See [CABLES.md — M5Stack Port A (`HY2.0-4P`)](../CABLES.md#3-hy20-4p-grove-200-mm-4-pin--board-specific-pin-orders).

- **External I2C (`Port A`):** `HY2.0-4P` (`2.00 mm` 4-pin latched Grove receptacle), `5 V` on Pin 2, `GPIO 53/54` (`3.3 V` I/O).
- **USB:** `USB Type-C` (flash/power) + `USB Type-A` (USB Host).

## Vendor schematic & drawing gallery (linked CDN)

<details>
<summary>Expand manufacturer CDN schematic previews, block diagram, and timestamped provenance</summary>

### Overall design block diagram

[![Overall design block diagram](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Overall_Design_Block_Diagram.webp)](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Overall_Design_Block_Diagram.webp)

### Schematic B08 — sheets 1 to 5

- [![Schematic B08 — sheet 1 of 5](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_01.webp)](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_01.webp)
- [![Schematic B08 — sheet 2 of 5](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_02.webp)](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_02.webp)
- [![Schematic B08 — sheet 3 of 5](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_03.webp)](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_03.webp)
- [![Schematic B08 — sheet 4 of 5](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_04.webp)](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_04.webp)
- [![Schematic B08 — sheet 5 of 5](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_05.webp)](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_05.webp)

### Manufacturer dimension drawing

[![Manufacturer dimension drawing](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/C145_Model_Size_page_01.png)](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/C145_Model_Size_page_01.png)

- Machine-readable records: [`sources.json`](sources.json) (`retrieved_at: null`, `retrieved_date_legacy: "2026-11-17"` for `Tab5.stl`), [`provenance.json`](provenance.json), and [`render-metadata.json`](previews/render-metadata.json).

</details>
