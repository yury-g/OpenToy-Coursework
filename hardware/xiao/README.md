# Seeed Studio XIAO ESP32-S3, Sense, and Expansion Base

[← Hardware gallery](../README.md) · [Qwiic SH1106 OLED project](../../projects/xiao-qwiic-oled/README.md) · [ditherCam project](../../projects/ditherCam/README.md) · [Cables & connectors](../CABLES.md#3-hy20-4p-grove-200-mm-4-pin--board-specific-pin-orders) · [Timestamped manifest (`sources.json`)](sources.json)

The **XIAO ESP32-S3 base (`113991114`)** and **Sense (`113991115`)** pair an ESP32-S3 stamp PCB with an optional removable camera/microphone/microSD daughterboard (`OV2640` / `OV3660`). OpenToy uses the base board in `xiao-qwiic-oled` and plugs the Sense board into the **Seeed XIAO Expansion Base** in `ditherCam`. Checked **2026-12-03**. [Seeed XIAO ESP32-S3 guide](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/)

| XIAO ESP32-S3 base | XIAO ESP32-S3 Sense assembly |
| --- | --- |
| [![Two views of the base-board STEP file](previews/base-model-thumb.png)](previews/base-model.png) | [![Two views of the assembled Sense STEP file](previews/sense-model-thumb.png)](previews/sense-model.png) |
| [Open base STEP](source/xiao-esp32s3-base-v3.step) · [Enlarge both views](previews/base-model.png) | [Open Sense STEP](source/xiao-esp32s3-sense.step) · [Enlarge both views](previews/sense-model.png) |

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & source | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Mirrored** (+ DXF linked) | [`xiao-esp32s3-base-v3.step`](source/xiao-esp32s3-base-v3.step), [`xiao-esp32s3-sense.step`](source/xiao-esp32s3-sense.step); [Base v1.1 DXF](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/XIAO_ESP32S3_v1.1_Dimensioning.dxf) | CC BY-SA 4.0 ([license](licenses/CC-BY-SA-4.0.txt)); Printables / Seeed wiki | [Seeed XIAO guide](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/) |
| Schematics / PCB / pinouts | **Mirrored** (KiCad) + Base v1.0 linked | Base `v1.3` KiCad sheets (`source/base-v1.3/`), Sense `v1.51` KiCad sheets (`source/sense-v1.51/`); [Sense Ext Board v1.0 ZIP](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/XIAO_ESP32S3_ExpBoard_v1.0_SCH%26PCB_230324.zip); [XIAO Expansion Base v1.0 `.pdf`/`.sch`/`.brd`](https://files.seeedstudio.com/wiki/Seeeduino-XIAO-Expansion-Board/document/Seeeduino%20XIAO%20Expansion%20board_v1.0_SCH_200824.pdf) | Mainboards CC BY-SA 4.0; Expansion Base & daughterboard linked-only (no license notice) | [Expansion Base wiki](https://wiki.seeedstudio.com/Seeeduino-XIAO-Expansion-Board/) |
| Datasheets | **Linked-only** | [`Seeed_Studio_XIAO_ESP32-S3_Series_Datasheet-26.11.3.pdf` (`29.7 MB`)](https://files.seeedstudio.com/wiki/XIAO/Seeed_Studio_XIAO_ESP32-S3_Series_Datasheet-26.11.3.pdf), [`OV2640`](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/OV2640_datasheet.pdf), [`OV3660`](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/OV3660_datasheet.pdf) | Vendor PDFs (>25 MB / no explicit PDF grant) | [Seeed XIAO guide](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/) |
| Official SDK / examples | **Linked-only** | Documented at Seeed XIAO ESP32-S3 & Expansion Base wiki pages | Seeed wiki examples | [Seeed XIAO guide](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/) |
| Revisions / errata | **Documented** | Base `v1.3` vs mislabeled wiki “base v1.4” (actually Sense v1.5); camera sensor `OV2640` vs `OV3660` | Check module silkscreen before building firmware | [Archived `wiki-documents@e40fa9e306`](https://github.com/Seeed-Studio/wiki-documents/blob/e40fa9e306/sites/en/docs/Sensor/SeeedStudio_XIAO/SeeedStudio_XIAO_ESP32S3/XIAO_ESP32S3_Getting_Started.md) |

## I2C connections & bus map

**Sources:** [`source/base-v1.3/03 ESP32S3.kicad_sch`](source/base-v1.3/03%20ESP32S3.kicad_sch) and [`Seeeduino XIAO Expansion board_v1.0_SCH_200824.pdf`](https://files.seeedstudio.com/wiki/Seeeduino-XIAO-Expansion-Board/document/Seeeduino%20XIAO%20Expansion%20board_v1.0_SCH_200824.pdf).

- **XIAO ESP32-S3 Base / Sense (`3.3 V` logic):**
  - Default I2C pins: **`D4` (`GPIO 5` = `SDA`)** and **`D5` (`GPIO 6` = `SCL`)** on standard `2.54 mm` edge castellations/headers.
  - **Pull-ups:** None on the standalone Base `v1.3` schematic; relies on Expansion Base or external Qwiic/QT breakout pull-ups. Camera SCCB on the removable Sense board uses its separate B2B header pins rather than `D4/D5`.
- **XIAO Expansion Base v1.0 (`ditherCam`):**
  - Routes `D4/D5` (`3.3 V`) with **`4.7 kΩ` pull-ups** (`3.3 V`) to onboard OLED, RTC, and `HY2.0-4P` Grove I2C socket(s) (`Pin 1=GND`, `Pin 2=3V3` or `5V` — verify exact `J1`/`J4`/`J5`/`J6` net on schematic before plugging `3.3 V`-only hardware).
  - Occupied 7-bit addresses on Expansion Base:
    - `0x3C` — Onboard `0.96"` `128 × 64` `ZJY-2864KSWPG01` OLED (**Observed on OpenToy `ditherCam`**).
    - `0x51` — `PCF8563T` RTC (**Datasheet / schematic**).
- **`xiao-qwiic-oled` wiring (`D4/D5` -> external mux):** Connects XIAO `3V3/GND/D4/D5` to a SparkFun `BOB-16784` TCA9548A Qwiic Mux (`0x70` + `4.7 kΩ` pull-ups); see [qwiic-oled/README.md](../qwiic-oled/README.md).

## Connectors & cables

See [CABLES.md](../CABLES.md#3-hy20-4p-grove-200-mm-4-pin--board-specific-pin-orders).

- **XIAO Base / Sense:** `2.54 mm` edge pins (`3.3 V`); `USB Type-C` (`5.1 kΩ` CC1/CC2, native USB data); rear solder pads for LiPo battery (no factory battery receptacle on base board).
- **XIAO Expansion Base v1.0:** `4× HY2.0-4P` (`2.00 mm` Grove connectors), `J2` `JST-2P-SMD` `2.00 mm` LiPo battery socket, microSD slot, buzzer, onboard button.

## KiCad schematic sheets & Sense daughterboard

<details>
<summary>Expand Base v1.3, Sense v1.51 KiCad sheets, daughterboard reference, and attribution</summary>

### Base-board schematic · v1.3

| Schematic sheets | Schematic sheets |
| --- | --- |
| [![Base sheet 1, Hierarchy](previews/base-sheet-1-thumb.png)](previews/base-sheet-1.svg)<br>**Hierarchy** · [KiCad sheet](source/base-v1.3/XIAO%20ESP32S3_V1.3.kicad_sch) | [![Base sheet 2, Revision history](previews/base-sheet-2-thumb.png)](previews/base-sheet-2.svg)<br>**Revision history** · [KiCad sheet](source/base-v1.3/01%20Descriptions.kicad_sch) |
| [![Base sheet 3, Block diagram](previews/base-sheet-3-thumb.png)](previews/base-sheet-3.svg)<br>**Block diagram** · [KiCad sheet](source/base-v1.3/02%20Block%20Digram.kicad_sch) | [![Base sheet 4, Circuit schematic](previews/base-sheet-4-thumb.png)](previews/base-sheet-4.svg)<br>**Circuit schematic** · [KiCad sheet](source/base-v1.3/03%20ESP32S3.kicad_sch) |

### Sense mainboard schematic · v1.51

- [Seeed’s v1.51 KiCad release](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/XIAO_ESP32S3-Sense_V1.51_SCH%26PCB_260611.zip) · [PDF schematic](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/new-res/202003753_XIAO%20ESP32S3%20Sense_V1.51_SCH_260611.pdf)

| Schematic sheets | Schematic sheets |
| --- | --- |
| [![Sense sheet 1, Hierarchy](previews/sense-sheet-1-thumb.png)](previews/sense-sheet-1.svg)<br>**Hierarchy** · [KiCad sheet](source/sense-v1.51/XIAO%20ESP32S3_V1.51.kicad_sch) | [![Sense sheet 2, Revision history](previews/sense-sheet-2-thumb.png)](previews/sense-sheet-2.svg)<br>**Revision history** · [KiCad sheet](source/sense-v1.51/01%20Descriptions.kicad_sch) |
| [![Sense sheet 3, Block diagram](previews/sense-sheet-3-thumb.png)](previews/sense-sheet-3.svg)<br>**Block diagram** · [KiCad sheet](source/sense-v1.51/02%20Block%20Diagram.kicad_sch) | [![Sense sheet 4, Circuit schematic](previews/sense-sheet-4-thumb.png)](previews/sense-sheet-4.svg)<br>**Circuit schematic** · [KiCad sheet](source/sense-v1.51/03%20XIAO%20ESP32-S3-Sense.kicad_sch) |

### Removable Sense expansion board

<a href="https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/img/33.png"><img src="https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/img/33.png" width="260" alt="Seeed's photograph of the detached XIAO ESP32S3 expansion board marked v1.0"></a>

- [v1.2 PDF schematic](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/XIAO_ESP32S3_Exp_Board_v1.2_SCH_PDF_260810.pdf) · [Seeed card-slot note](https://wiki.seeedstudio.com/xiao_esp32s3_sense_filesystem/#card-slot-circuit-design-for-expansion-boards) · [Maurice1995 community model origin](https://github.com/Seeed-Studio/wiki-documents/discussions/124#discussioncomment-6018598) · [Base v1.3 archive](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/XIAO_ESP32S3_V1.3_SCH%26PCB_260115.7z) · [Sense STEP ZIP](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/seeed-studio-xiao-esp32s3-sense-3d_model.zip) · [`sources.json`](sources.json) · [CC BY-SA 4.0](licenses/CC-BY-SA-4.0.txt).

</details>
