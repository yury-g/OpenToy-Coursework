# M5Stack StickS3 hardware

[← Hardware gallery](../README.md) · [Battery Faces hardware notes](../../companions/battery-faces/main/hardware/BOARDS.md) · [Cables & connectors](../CABLES.md#3-hy20-4p-grove-200-mm-4-pin--board-specific-pin-orders) · [Timestamped manifest (`sources.json`)](sources.json) · [Manufacturer documentation](https://docs.m5stack.com/en/core/StickS3)

[<img src="previews/sticks3-model.png" width="360" alt="Neutral Blender render of M5Stack StickS3 enclosure STL parts">](originals/StickS3.stl)

**M5Stack StickS3 (`K150`)** — `ESP32-S3-PICO-1`, `135 × 240` `ST7789P3` portrait display, `M5PM1` PMIC (`0x6E`), `BMI270` IMU (`0x68`). Companion reference only (not an OpenToy Eyes/Water firmware target). Like `Tab5.stl`, `StickS3.stl` lays out separated parts side-by-side (`138.53 × 48.00 × 15.00` source units assuming mm) rather than a single assembled body. Checked **2026-12-03**.

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Mirrored** (STL) + drawing linked | [`StickS3.stl`](originals/StickS3.stl) (`734,884` B, `14,696` triangles); [`K150-sticks3.pdf`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1207/K150-sticks3.pdf) · [`_page_01.png`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1207/K150-sticks3_page_01.png) | MIT ([license](licenses/M5_Hardware-MIT.txt)), [`M5_Hardware@98f478a2`](https://github.com/m5stack/M5_Hardware/blob/98f478a296bf1cd28f1adf86e13a711c9ebe02fa/Products/K150_StickS3/Structures/StickS3.stl) | [M5Stack StickS3 docs](https://docs.m5stack.com/en/core/StickS3) |
| Schematics / PCB / pinouts | **Linked-only** | [`K150_Stick_S3_PRJ_V0.6...pdf`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1207/K150_Stick_S3_PRJ_V0.6_20251111_2025_11_17_16_10_24.pdf) | M5Stack CDN PDF without redistribution license | [M5Stack StickS3 docs](https://docs.m5stack.com/en/core/StickS3) |
| Datasheets | **Linked-only** | [`StickS3.pdf`](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/static/pdf/static/en/core/StickS3.pdf), [`M5PM1_Datasheet_EN.pdf`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1207/M5PM1_Datasheet_EN.pdf) | M5Stack CDN PDFs | [M5Stack StickS3 docs](https://docs.m5stack.com/en/core/StickS3) |
| Official SDK / examples | **Linked-only** | `m5stack/M5Unified` / StickS3 examples on docs page | Vendor docs | [M5Stack StickS3 docs](https://docs.m5stack.com/en/core/StickS3) |
| Revisions / errata | **Documented** | Schematic PDF marked `V0.6` (`2025-11-11`); STL carries no rev label | Verify against unit | [M5Stack StickS3 docs](https://docs.m5stack.com/en/core/StickS3) |

## I2C connections & bus map

**Sources:** [`docs.m5stack.com/en/core/StickS3`](https://docs.m5stack.com/en/core/StickS3) and [`K150_Stick_S3_PRJ_V0.6...pdf`](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1207/K150_Stick_S3_PRJ_V0.6_20251111_2025_11_17_16_10_24.pdf).

- **Two separate buses:**
  1. **Internal `3.3 V` peripheral bus (`GPIO 47 = SDA`, `GPIO 48 = SCL`):**
     - `0x68` — `BMI270` 6-axis IMU (**Datasheet / schematic**).
     - `0x6E` — `M5PM1` power controller (**Datasheet / schematic**).
  2. **External `Port A` (`HY2.0-4P`, `2.00 mm` 4-pin):** `GPIO 9` / `GPIO 10` (`3.3 V` GPIO logic) with **`5 V` supply on Pin 2** (`Pin 1=GND, Pin 2=5V, Pin 3=G9, Pin 4=G10`). Pull-up values for external `Port A` depend on connected Grove device unless enabled internally (`check V0.6 PDF` before un-pulled slave connection). Do **not** wire `3.3 V`-only Qwiic modules directly to Pin 2 (`5 V`).

```text
LOGICAL SCHEMATIC NETS ONLY (physical mating-face orientation requires PCB inspection)
StickS3 Port A (HY2.0-4P / Grove 2.00 mm receptacle)
Pin 1 : GND
Pin 2 : +5V  (5 V supply — NOT 3.3 V Qwiic power!)
Pin 3 : G9   (3.3 V GPIO)
Pin 4 : G10  (3.3 V GPIO)
```

## Connectors & cables

See [CABLES.md — M5Stack Port A](../CABLES.md#3-hy20-4p-grove-200-mm-4-pin--board-specific-pin-orders).

- **`Port A`:** `HY2.0-4P` `2.00 mm` 4-pin latched Grove receptacle (`5 V` on Pin 2).
- **HAT header:** Top `2.54 mm` female header (`M5StickC` HAT footprint).
- **USB:** `USB Type-C` (`requires data-capable USB-C cable`).

<details>
<summary>Timestamped archive inventory (sources.json)</summary>

- Full timestamps, SHA-256 digest of [`StickS3.stl`](originals/StickS3.stl), and license notice reside in [`sources.json`](sources.json) and [MIT license](licenses/M5_Hardware-MIT.txt).

</details>
