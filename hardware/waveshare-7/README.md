# Waveshare 7-inch touch LCD (`ESP32-S3-Touch-LCD-7`)

[← Hardware gallery](../README.md) · [OpenToy 7-inch project](../../projects/waveshare-7/README.md) · [Cables & connectors](../CABLES.md) · [Timestamped manifest (`sources.json`)](sources.json)

**`ESP32-S3-Touch-LCD-7` · SKU `27078` · Schematic `V1.2` / PCB silkscreen `VER1.2`** pairs a 7.0-inch `800 × 480` 16-bit RGB parallel display (`ST7262`) and 5-point capacitive touch (`GT911`) with `CH422G` I/O expansion, dual USB-C ports (`UART1` CH343P + native `ESP32-S3 USB`), CAN (`TJA1051T/3/1J`), RS485 (`SP3485EN`), microSD, battery charger (`CS8501`), `HY2.0-4P` `I2C` header (`H1`), `3V3`/`5V` jumper (`H2`), and `3.3 V` ADC header (`J8`). Do **not** confuse with **`ESP32-S3-Touch-LCD-7B`** (`1024 × 600`) or **`7C-BOX`** (enclosed variant). Checked **2026-12-10**. [Waveshare docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7) · [Resources](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7/Resources-And-Documents) · [Product page (SKU 27078)](https://www.waveshare.com/esp32-s3-touch-lcd-7.htm?sku=27078)

| Schematic (`V1.2`) | PCB Silkscreen (`VER1.2`) | Non-Touch LCD Cross-Ref (`165.40 × 97.60 mm`) |
| --- | --- | --- |
| [<img src="previews/schematic-v1.2.png" alt="ESP32-S3-Touch-LCD-7 V1.2 schematic sheet" width="280">](previews/schematic-v1.2.png) | [<img src="previews/pcb-silkscreen-v1.2.png" alt="ESP32-S3-Touch-LCD-7 VER1.2 silkscreen layout" width="280">](previews/pcb-silkscreen-v1.2.png) | [<img src="previews/dimensions-pdf.png" alt="ESP32-S3-LCD-7 front, side, and rear non-touch LCD mechanical drawing" width="280">](previews/dimensions-pdf.png) |

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical (Touch SKU `27078`) | **Linked-only** (unclear ZIP license) | [`ESP32-S3-Touch-LCD-7.zip`](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-7/ESP32-S3-Touch-LCD-7.zip) (`6.77 MB`, SHA-256 `d0d947c6a53e482f...`; contains STEP `26.47 MB`, DXF `8.72 MB`, PDF `191 KB`), retained locally outside Git | No embedded redistribution notice inside ZIP | [Dimensions](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7#dimensions) |
| CAD / mechanical (Non-touch LCD cross-ref) | **Mirrored** PDF + **linked-only** STEP/DWG | [`ESP32-S3-LCD-7.pdf`](source/ESP32-S3-LCD-7.pdf) (`165.40 × 97.60 mm` non-touch assembly cross-reference); [`ESP32-S3-LCD-7.stp`](https://raw.githubusercontent.com/waveshareteam/ESP32-S3-Touch-LCD-7/067da21f8a7f0db5855fb433a385e29b7de16edd/hardware/dimensions/ESP32-S3-LCD-7.stp) (`25.09 MB`) & `.dwg` (`2.13 MB`) retained locally outside Git | Apache-2.0 ([license](licenses/Apache-2.0.txt)), [`waveshareteam@067da21f`](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-7/tree/067da21f8a7f0db5855fb433a385e29b7de16edd) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7/Resources-And-Documents) |
| Schematics / PCB / pinouts | **Mirrored** | [`ESP32-S3-Touch-LCD-7-Sch.pdf`](source/ESP32-S3-Touch-LCD-7-Sch.pdf) (2 pages: V1.2 schematic + VER1.2 silkscreen) | Apache-2.0 ([license](licenses/Apache-2.0.txt)) | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7/Resources-And-Documents) |
| Datasheets | **Linked-only** (SHA-256 recorded in `sources.json`) | [`ST7262.pdf`](https://files.waveshare.com/wiki/common/ST7262.pdf), [`GT911_EN_Datasheet.pdf`](https://files.waveshare.com/wiki/common/GT911_EN_Datasheet.pdf), [`CH422DS1_EN.pdf`](https://files.waveshare.com/wiki/common/CH422DS1_EN.pdf), [`CH343DS1-en.pdf`](https://files.waveshare.com/wiki/common/CH343DS1-en.pdf), [`Esp32-s3-wroom-1`](https://files.waveshare.com/wiki/common/Esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf), [`TJA1051.pdf`](https://www.nxp.com/docs/en/data-sheet/TJA1051.pdf) | Vendor PDFs without embedded open redistribution notice | [Resources & Docs](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7/Resources-And-Documents) |
| Official SDK / examples | **Linked-only** (SHA-256 recorded in `sources.json`) | [`waveshareteam/ESP32-S3-Touch-LCD-7`](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-7/tree/067da21f8a7f0db5855fb433a385e29b7de16edd) ([exact ZIP](https://codeload.github.com/waveshareteam/ESP32-S3-Touch-LCD-7/zip/067da21f8a7f0db5855fb433a385e29b7de16edd), `113.95 MB`, SHA-256 `9fde4e3f...`) & [`ESP32-S3-LCD-7.zip`](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-7/ESP32-S3-LCD-7.zip) (`6.37 MB`, SHA-256 `3b5b69ce...`, server Last-Modified `2026-05-18`), both retained locally outside Git | Apache-2.0 (with upstream notices) / vendor demo ZIP | [Instructions](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7/Instructions-For-Use) |
| Revisions / flash errata | **Documented** | V1.2 schematic draws `ESP32-S3-WROOM-1-N8R8` (`8 MB` flash), whereas vendor product specs & the qualified unit under test carry **`16 MB` Quad flash + `8 MB` OPI PSRAM** (`Manufacturer 0x46 / Device 0x4018`) | Check physical flash size with `esptool flash-id` before partitioning | [FAQ](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7/FAQ) |

## Onboard vs. absent peripherals (verified from V1.2 schematic)

- **Present onboard:**
  - **Display (`J1`, 50-pin FPC):** `800 × 480` 16-bit RGB (`ST7262`), `HSYNC=GPIO46`, `VSYNC=GPIO3`, `DE=GPIO5`, `PCLK=GPIO7`, `D0..15={14,38,18,17,10,39,0,45,48,47,21,1,2,42,41,40}`, backlight boost `AP3032` enabled by `CH422G EXIO2` (`DISP`), panel voltage boost `AP3012` (`9.85 V` / `16 V` / `VGL` / `VCOM`) enabled by `CH422G EXIO6` (`LCD_VDD_EN`), panel reset `EXIO3`.
  - **Touch (`J2`, 6-pin FPC):** `GT911` capacitive touch on `GPIO8` (`SDA`), `GPIO9` (`SCL`), `GPIO4` (`CTP_IRQ`), reset `CH422G EXIO1` (`CTP_RST`); 7-bit address `0x5D` (`GPIO4=LOW` on reset) or `0x14`.
  - **I/O Expander (`U10`):** `CH422G` on shared `GPIO8`/`GPIO9` (`0x24` `WR_SET`, `0x38` `WR_IO`, `0x26`/`0x36` etc. register space); drives `EXIO1=CTP_RST`, `EXIO2=DISP`, `EXIO3=LCD_RST`, `EXIO4=SDCS`, `EXIO5=USB_SEL`, `EXIO6=LCD_VDD_EN`.
  - **USB & UART:** `Type_C1` (`UART1`) bridged through **`CH343P` (`U13`)** to `ESP_TXD`/`ESP_RXD` (auto-reset/boot `RTS`/`DTR`) when `SW1` is in `UART1` position (or routed to `H3` `UART2` header in `UART2` position); `Type_C2` (`USB`) routes native ESP32-S3 `GPIO19`/`GPIO20` (`USB_N`/`USB_P`) or `CAN` via `FSUSB42UMX` (`U9`) controlled by `CH422G EXIO5` (`USB_SEL`).
  - **Storage & Field Interfaces:** `SD1` microSD slot (`MOSI=11, SCK=12, MISO=13, SDCS=EXIO4`); `SP3485EN` RS-485 (`TXD=15, RXD=16`, terminal `J7`); `TJA1051T/3/1J` CAN (`CANTX=20, CANRX=19`, header `J6` shared via `USB_SEL`); Sensor ADC header `J8` (`GPIO6`, `ADC1_CH5`, `3V3`/`GND`); `CS8501` LiPo battery charger (`J3`).
  - **Radios:** ESP32-S3 Wi-Fi 2.4 GHz + Bluetooth 5 (LE).
- **Explicitly ABSENT on this board (never assume present):**
  - No onboard audio codec (`ES8311`/`ES7210`), microphone, or speaker output.
  - No hardware RTC (`PCF85063`), no IMU (`QMI8658`/`BMI270`), and no onboard user programmable GPIO buttons other than `K1 RESET` and `K2 BOOT` (`GPIO0`).

## I2C bus & external `H1` (`HY2.0-4P`) + `H2` (`3V3`/`5V`) warning

- **Internal 3.3 V bus (`GPIO8` SDA, `GPIO9` SCL, `4.7 kΩ` `R109`/`R110` pull-ups to `3V3`):**
  - `0x24` / `0x38` (plus CH422G internal control addresses) — `CH422G` I/O expander.
  - `0x5D` (fallback `0x14`) — `GT911` capacitive touch controller.
- **External `H1` (`HY2.0-4P`, 2.0 mm pitch) & `H2` (`I2C_VCC` 3-pin selector, level-shifted via `M1` `NDC7002N` with `4.7 kΩ` `R108`/`R111` to `I2C_VCC`):**
  - `H2` selects `I2C_VCC = 3V3` (`1–2`, default marked `默认贴 3V3`) or `5V` (`2–3`).
  - **`H1` silkscreen & schematic pin order (`1..4`):** **`1 = VCC (I2C_VCC)`, `2 = GND`, `3 = D_SDA`, `4 = D_SCL`**!
  - **CRITICAL:** Arduino Qwiic / Modulino Knob `ABX00107` uses `JST SH 1.0 mm` **`1 = GND`, `2 = 3V3`, `3 = SDA`, `4 = SCL`** (3.3 V ONLY, not 5 V tolerant). Both `VCC` and `GND` are **swapped** relative to `H1`. Do **not** plug a 1:1 cable between `H1` and Modulino — verify `H2 = 3V3` and use a custom signal-matched `HY2.0 ↔ JST-SH` adapter verified with a continuity tester before power-up.

## Dimensions (`ESP32-S3-Touch-LCD-7.zip` touch SKU vs. non-touch cross-reference)

- **Touch SKU `27078` front cover glass (`ESP32-S3-Touch-LCD-7.zip` PDF & [`Dimensions`](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7#dimensions)):**
  - **Overall front cover glass (`LENS OD`):** `192.96 ± 0.1 × 110.76 ± 0.1 mm`, `4 × R7.89` corners
  - **Lens viewing area (`LENS VA`):** `154.88 ± 0.2 × 86.72 ± 0.2 mm` (`19.04 mm` left/right inset, `11.00 mm` top inset, `13.04 mm` bottom inset)
  - **Depth profile:** `TP + LCD = 5.00 mm`, total thickness with rear PCB `8.50 mm`
  - **Rear PCB & mounting:** `106.01 × 65.65 mm`, `4 × M3.00` rear standoffs (`126.20 × 73.0 mm` span)
- **Non-touch bare LCD assembly cross-reference ([`ESP32-S3-LCD-7.pdf`](source/ESP32-S3-LCD-7.pdf)):**
  - `165.40 × 97.60 mm` frame, `164.00 × 97.00 mm` bare glass, `156.50 × 88.82 mm` bare active aperture (`800 × 480` native pixels)
