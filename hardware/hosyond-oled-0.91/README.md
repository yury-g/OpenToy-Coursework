# Hosyond 0.91-inch white I2C OLED

[Hardware gallery](../README.md) · [XIAO eyes and mouths](../../projects/xiao-qwiic-oled/README.md) · [Source manifest](sources.json)

<img src="https://hosyond.com/wp-content/uploads/2022/10/200px-0.91-oled-1-1.jpg?w=200" width="250" alt="Hosyond manufacturer photograph of the 0.91-inch OLED module">

One accessory model, two physical units in the XIAO rig. Owner identified the white Hosyond module, [ASIN B09MZ8DW4R](https://www.amazon.com/dp/B09MZ8DW4R), with board marking `0.91 OLED V1.6`. [Hosyond](https://hosyond.com/) links its 0.91-inch module to the [MC091GX documentation](https://www.lcdwiki.com/0.91inch_IIC_OLED_Module_SSD1306_SKU:MC091GX). This is a display peripheral, not another ESP32.

## Specifications and mounting

| Item | Evidence / qualification |
| --- | --- |
| Controller / resolution | Vendor specifies SSD1306, monochrome `128×32`; white variant `MC091GW` |
| Interface / supply | I2C; vendor supply `3.3–5 V`. This rig uses `3.3 V` throughout |
| PCB / active area | Vendor nominal PCB `38 × 12 mm`; active area `22.384 × 5.584 mm`. Actual units not measured |
| Mounting | PCB thickness, component clearance, retention and any hole geometry remain unqualified. No dimensioned mount or fit claim |
| Revision | Owner marking `V1.6`; vendor schematic is dated 2019-07-24. Exact PCB-revision equivalence is unverified |
| Controller identification | Configured from vendor evidence; an I2C ACK at `0x3C` does not identify controller silicon |

## Mux wiring and roles

Use the printed signal labels, not an assumed left-to-right view of the board.

| OLED label | Qwiic breakout wire | Connection |
| --- | --- | --- |
| `GND` | Black | Ground |
| `VCC` | Red | `3V3` |
| `SCK` / `SCL` | Yellow | I2C clock |
| `SDA` | Blue | I2C data |

XIAO `D4/GPIO5` SDA and `D5/GPIO6` SCL connect to mux MAIN. The observed TCA9548A address is `0x70`; each display is `0x3C` on its isolated channel. **Mouth 1 is ch4; Mouth 2 is ch2.** They share one model entry and the same smile → frown → confused → smile animation with offset timing. Eyes remain on ch0/ch5/ch7/ch1/ch6. Never enable multiple same-address display channels together.

## Resource coverage

| Resource | Availability |
| --- | --- |
| Specifications / pin labels | [Vendor module guide](https://www.lcdwiki.com/0.91inch_IIC_OLED_Module_SSD1306_SKU:MC091GX) |
| Schematic | [Vendor PDF](https://www.lcdwiki.com/res/MC091GX/0.91inch_OLED_Schematic.pdf), linked only; exact V1.6 equivalence unverified |
| Dimension drawing | [Vendor link](https://www.lcdwiki.com/zh/images/4/4f/0.91_size.png); automated image fetch unavailable on 2026-12-05 |
| Controller datasheet | [Solomon Systech SSD1306 Rev 1.5](https://www.lcdwiki.com/res/MC091GX/SSD1306-Revision%201.5.pdf) |
| STEP / enclosure CAD | No qualified module CAD archived; existing five-eye faceplate does not establish a mouth mount |

Sources checked **2026-12-05**. Vendor artwork/PDFs remain linked because redistribution permission was not established; the manufacturer photograph is hosted upstream, not copied. Public metadata contains no personal order or account details.

## Tested support

The enrolled XIAO scan confirmed both added endpoints alongside the five existing eyes. Firmware `0.6.0` is installed. Both mouths and all five eye screens passed live frame-ACK checks with zero transfer errors; mouth telemetry confirms the full loop and 3.1-second offset. Physical appearance and mounting remain unverified. The [project verification record](../../projects/xiao-qwiic-oled/MOUTH-RESULT.md) is the source of installed-state evidence.
