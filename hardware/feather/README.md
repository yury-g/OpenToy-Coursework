# Adafruit ESP32-S3 Reverse TFT Feather

[← Hardware gallery](../README.md) · [OpenToy Feather projects](../../projects/animatronic-eyes/README.md) · [Cables & connectors](../CABLES.md#2-qwiic--stemma-qt-jst-sh-100-mm-4-pin--logical-signal-wiring) · [Timestamped manifest (`sources.json`)](sources.json)

**Product `#5691`** combines an ESP32-S3 module with a back-mounted `1.14"` (`240 × 135`) ST7789 TFT display and three buttons (`D0/BOOT`, `D1`, `D2`) on one face, plus USB-C, STEMMA QT, `MAX17048` battery gauge, and LiPo battery connector on the PCB side. Checked **2026-12-03**. [Official downloads page](https://learn.adafruit.com/esp32-s3-reverse-tft-feather/downloads)

| Mechanical model | Circuit schematic |
| --- | --- |
| [![Reverse TFT Feather STEP, both sides](previews/feather-model-thumb.png)](previews/feather-model.png) | [![Adafruit circuit schematic, full sheet](previews/feather-schematic.png)](previews/feather-schematic.png) |
| [STEP assembly](source/5691-reverse-tft-feather.step) · [STL mesh](source/5691-reverse-tft-feather.stl) · [Enlarge both views](previews/feather-model.png) | [EAGLE `.sch`](source/5691-reverse-tft-feather.sch) · [EAGLE `.brd`](source/5691-reverse-tft-feather.brd) · [Pinout PDF](source/Adafruit_ESP32-S3_Reverse_TFT_Feather_Pinout.pdf) · [PrettyPins PDF](source/PrettyPins_Reverse_TFT_Feather_Display-Side_Pinout.pdf) |

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Mirrored** | [STEP](source/5691-reverse-tft-feather.step), [STL](source/5691-reverse-tft-feather.stl) | MIT ([license](licenses/CAD-MIT.txt)), [`Adafruit_CAD_Parts@88494a13`](https://github.com/adafruit/Adafruit_CAD_Parts/tree/88494a13f8677b72da95d128aa12269fca0b3b18/5691%20Feather%20ESP32%20S3%20Reverse%20TFT) | [Adafruit downloads](https://learn.adafruit.com/esp32-s3-reverse-tft-feather/downloads) |
| Schematics / PCB / pinouts | **Mirrored** | [`.sch`](source/5691-reverse-tft-feather.sch), [`.brd`](source/5691-reverse-tft-feather.brd), [Pinout PDF](source/Adafruit_ESP32-S3_Reverse_TFT_Feather_Pinout.pdf), [PrettyPins PDF](source/PrettyPins_Reverse_TFT_Feather_Display-Side_Pinout.pdf) | CC BY-SA 3.0 ([license](licenses/PCB-CC-BY-SA-3.0.txt), [notice](licenses/Adafruit-PCB-notice.txt)), [`Adafruit-ESP32-S3-Reverse-TFT-Feather-PCB@633459d7`](https://github.com/adafruit/Adafruit-ESP32-S3-Reverse-TFT-Feather-PCB/tree/633459d74623227a18f7c4b1594db0840ba5592d) | [Adafruit pinouts](https://learn.adafruit.com/esp32-s3-reverse-tft-feather/pinouts) |
| Datasheets | **Linked-only** | [Guide PDF (`25.3 MB`)](https://cdn-learn.adafruit.com/downloads/pdf/esp32-s3-reverse-tft-feather.pdf), [ESP32-S3 datasheet](https://cdn-learn.adafruit.com/assets/assets/000/119/042/original/esp32-s3_datasheet_en.pdf), [ESP32-S3 TRM](https://cdn-learn.adafruit.com/assets/assets/000/119/043/original/esp32-s3_technical_reference_manual_en.pdf) | Vendor CDN PDFs (>25 MB / Espressif docs); not mirrored | [Adafruit downloads](https://learn.adafruit.com/esp32-s3-reverse-tft-feather/downloads) |
| Official SDK / examples | **Linked-only** | [Adafruit Reverse TFT Feather Guide](https://learn.adafruit.com/esp32-s3-reverse-tft-feather) · [Pinouts](https://learn.adafruit.com/esp32-s3-reverse-tft-feather/pinouts) | Adafruit Learning System guide | [Adafruit downloads](https://learn.adafruit.com/esp32-s3-reverse-tft-feather/downloads) |
| Revisions / errata | **Documented** | Single shared PCB release; `BME280` footprint on `.sch` is unpopulated | Verified against `5691-reverse-tft-feather.sch` | [Adafruit downloads](https://learn.adafruit.com/esp32-s3-reverse-tft-feather/downloads) |

## I2C connections & bus map

**Source:** [`5691-reverse-tft-feather.sch`](source/5691-reverse-tft-feather.sch) (`633459d7`).

- **Single shared bus (`3.3 V` logic & power):** `GPIO 3` (`SDA`) and `GPIO 4` (`SCL`), routed to both the internal sensors and external STEMMA QT receptacle `CONN1`.
- **Switched power & pull-ups (`I2CTFT_POWER`):** `U5` AP2112K LDO enables `VSENSOR` (`3.3 V`) under `GPIO 7`. Both `CONN1` Pin 2 (`VSENSOR`) and the **`10 kΩ` pull-up pack (`R13`)** tie to `VSENSOR`, so firmware must keep `GPIO 7` HIGH for I2C and STEMMA QT peripherals to operate.
- **Occupied 7-bit addresses on the shared bus:**
  - `0x36` — `MAX17048` LiPo fuel gauge (**Datasheet / schematic**).
  - `0x77` / `0x76` — `BME280` footprint shown on schematic is **unpopulated** on `#5691` (**Datasheet / schematic**).
- **Exposed `CONN1` (`STEMMA_I2C_QTRA`, `JST_SH4_RA` `1.00 mm` 4-pin):** Physical compatibility with Qwiic/STEMMA QT `1.00 mm` cables does not change that Pin 2 is `VSENSOR` (switched by `GPIO 7`) rather than an always-on `3.3 V` rail.

```text
LOGICAL SCHEMATIC NETS ONLY (housing vs PCB mating-face orientation: check eSH.pdf & .brd)
5691-reverse-tft-feather.sch · CONN1 (JST_SH4_RA, 1.00 mm 4-pin; PCB pads 1..4 at x=+1.5,+0.5,-0.5,-1.5 mm)
Pin 1 : GND      (#4210 Black wire)
Pin 2 : VSENSOR  (#4210 Red wire — 3.3 V switched by U5 / GPIO 7 I2CTFT_POWER; also pulls up R13 10k)
Pin 3 : SDA      (#4210 Blue wire — GPIO 3)
Pin 4 : SCL      (#4210 Yellow wire — GPIO 4)
```

## Connectors & cables

See [CABLES.md — Qwiic / STEMMA QT & LiPo connectors](../CABLES.md#2-qwiic--stemma-qt-jst-sh-100-mm-4-pin--logical-signal-wiring) for full mating rules.

- **STEMMA QT / Qwiic (`CONN1`):** `4-pin 1.00 mm` `JST SH` right-angle PCB receptacle (`Pin 1=GND, Pin 2=VSENSOR, Pin 3=SDA, Pin 4=SCL`). Mates with 1:1 `4-pin 1.00 mm` `JST SH` cables (e.g. Adafruit `#4210`).
- **LiPo Battery (`X1`):** `2-pin 2.00 mm` `JST PH` surface-mount receptacle (`JSTPH2_BATT`: `7.90 × 7.60 × 4.80 mm` housing body in `#5691` STEP; `.brd` pad `1` = `GND` / `-` silkscreen at `x=-2.35 mm`, pad `2` = `VBAT` / `+` silkscreen at `x=+2.35 mm`). Verify battery plug polarity visually against PCB `+`/`-` markings before connecting.
- **USB (`X3`):** `USB Type-C` (`CUSB31-CFM2AX-01-X`), native ESP32-S3 USB data (`GPIO 19/20`) + `5.1 kΩ` CC1/CC2 resistors (`requires data-capable USB-C cable`).

<details>
<summary>Complete timestamped archive inventory & upstream references (see sources.json)</summary>

- All SHA-256 digests, byte counts, `retrieved_at` UTC timestamps (newly fetched `2026-12-03` artifacts vs legacy `fcdaca4` assets with `retrieved_at: null`), `checked_at` timestamps, and HTTP headers are recorded in [`sources.json`](sources.json).
- [Original schematic image (CDN PNG)](https://cdn-learn.adafruit.com/assets/assets/000/119/046/original/adafruit_products_schem.png?1677680378) · [MIT CAD license](licenses/CAD-MIT.txt) · [CC BY-SA 3.0 PCB license](licenses/PCB-CC-BY-SA-3.0.txt) · [Adafruit notice](licenses/Adafruit-PCB-notice.txt).

</details>
