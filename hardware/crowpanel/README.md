# Elecrow CrowPanel Advanced 9-inch (`DHE04209D`)

[← Hardware gallery](../README.md) · [OpenToy CrowPanel guide](../../projects/crowpanel/README.md) · [V1.0 wiring evidence](../../projects/crowpanel/HARDWARE.md) · [Cables & connectors](../CABLES.md#3-hy20-4p-grove-200-mm-4-pin--board-specific-pin-orders) · [Timestamped manifest (`sources.json`)](sources.json)

**`DHE04209D` · `ESP32-P4` · `V1.0` electronics (`1024 × 600` IPS touch).** Elecrow quotes `222 × 130 × 16 mm` for the display assembly; the `2025-12-30` STEP model includes projecting ribbon cables. Upstream `V1.1` and `V1.2` swap wireless/SDIO pins (`IO14..17` / `IO53..54`); OpenToy targets **`V1.0`**. Checked **2026-12-03**. [Product repo (`342a4071`)](https://github.com/Elecrow-RD/CrowPanel-Advanced-9inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/blob/342a40719c98601fbd282f72e7fc2cd413133dd8/readme.md)

![Elecrow product photograph of the 9-inch CrowPanel](https://github.com/user-attachments/assets/5ad7ebe3-a61a-4cc0-80e8-25f7fbd75b5b)

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Linked-only** | [`ESP32-P4-9_0-inch-20251230.stp`](https://raw.githubusercontent.com/Elecrow-RD/CrowPanel-Advanced-9inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/342a40719c98601fbd282f72e7fc2cd413133dd8/3D%20file/ESP32-P4-9_0-inch-20251230.stp) | No top-level license in repo (`342a4071`); linked-only | [Elecrow wiki](https://media-cdn.elecrow.com/wiki/CrowPanel_Advanced_9inch_ESP32-P4_HMI_AI_Display_1024x600_IPS.html) |
| Schematics / PCB / pinouts | **Linked-only** + SVG map | [`V1.0.sch`](https://github.com/Elecrow-RD/CrowPanel-Advanced-9inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/blob/342a40719c98601fbd282f72e7fc2cd413133dd8/Eagle_SCH%26PCB/1.0/ESP32-P4%20Display%209.0%20inch%20V1.0.sch), [`V1.0-PDF.pdf`](https://github.com/Elecrow-RD/CrowPanel-Advanced-9inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/blob/342a40719c98601fbd282f72e7fc2cd413133dd8/Eagle_SCH%26PCB/1.0/ESP32-P4%20Display%209.0%20inch%20V1.0-PDF.pdf), [`V1.0.brd`](https://github.com/Elecrow-RD/CrowPanel-Advanced-9inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/blob/342a40719c98601fbd282f72e7fc2cd413133dd8/Eagle_SCH%26PCB/1.0/ESP32-P4%20Display%209.0%20inch%20V1.0.brd); local [SVG map](previews/electronics.svg) | No top-level license (embedded SparkFun library CC notice in EAGLE files); linked-only | [Elecrow GitHub (`342a4071`)](https://github.com/Elecrow-RD/CrowPanel-Advanced-9inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/tree/342a40719c98601fbd282f72e7fc2cd413133dd8) |
| Datasheets | **Linked-only** | [`esp32-p4_datasheet_en.pdf`](https://documentation.espressif.com/esp32-p4_datasheet_en.pdf) | Espressif documentation | [Elecrow wiki](https://media-cdn.elecrow.com/wiki/CrowPanel_Advanced_9inch_ESP32-P4_HMI_AI_Display_1024x600_IPS.html) |
| Official SDK / examples | **Linked-only** | Examples inside Elecrow `342a4071` repo | Vendor repository (linked-only) | [Elecrow GitHub (`342a4071`)](https://github.com/Elecrow-RD/CrowPanel-Advanced-9inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/tree/342a40719c98601fbd282f72e7fc2cd413133dd8) |
| Revisions / errata | **Documented** | `V1.0` vs `V1.1` (C6 SDIO `IO14..17` <-> `IO17..14`) vs `V1.2` (`IO53/54` <-> `IO27/28`) | OpenToy targets `V1.0` | [Elecrow revision notes](https://github.com/Elecrow-RD/CrowPanel-Advanced-9inch-ESP32-P4-HMI-AI-Display-1024x600-IPS-Touch-Screen/blob/342a40719c98601fbd282f72e7fc2cd413133dd8/readme.md) |

## I2C connections & bus map

**Source:** `ESP32-P4 Display 9.0 inch V1.0.sch` (`342a4071`).

- **`I2C1` (main level-shifted `1.8 V` <-> `3.3 V` peripheral bus):**
  - ESP32-P4 **`GPIO 45` (`SDA`) / `GPIO 46` (`SCL`)** on the `1.8 V` domain (`4.7 kΩ` pull-ups `R98/R97`) cross **`Q8/Q9` MOSFET level shifters** to the **`3.3 V` (`VDD_3V3`)** domain (`4.7 kΩ` pull-ups `R94/R93`).
  - Shared across: external **`J13`** (`HY2.0-4P`), expansion header **`J11`** (`Pin 2=SCL`, `Pin 3=SDA`), capacitive touch **`FPC2`** (`6-pin 0.50 mm`), and **`IC6` (`ES8311`)** audio codec (`0x18` **Datasheet / schematic**).
- **`I2C2` (CSI camera SCCB bus, level-shifted `1.8 V` <-> `3.3 V`):**
  - `CSI_SDA` / `CSI_SCL` via `Q6/Q7` (`4.7 kΩ` pull-ups `R56/R62` and `R22/R59`) to **`FPC3`** (`AFC24-S24FIA-00`, `24-pin 0.50 mm`).

```text
LOGICAL SCHEMATIC NETS ONLY (physical mating-face orientation requires PCB inspection)
CrowPanel V1.0 · J13 (HY2.0-4P 2.00 mm receptacle)
Pin 1 : SCL      (GPIO 46 via Q8/Q9 3.3 V level shifter, R93 4.7k — Note: Pin 1 is SCL!)
Pin 2 : SDA      (GPIO 45 via Q8/Q9 3.3 V level shifter, R94 4.7k)
Pin 3 : VDD_3V3  (3.3 V supply)
Pin 4 : GND
Check Pin-1 marking physically; differs from M5Stack/Seeed HY2.0-4P (1=GND, 2=VCC, 3=SDA, 4=SCL).
```

## Connectors & cables

See [CABLES.md — HY2.0-4P & Unverified Vendor Footprints](../CABLES.md#3-hy20-4p-grove-200-mm-4-pin--board-specific-pin-orders) and [HARDWARE.md](../../projects/crowpanel/HARDWARE.md).

- **`J13` (`HY2.0-4P` `2.00 mm` I2C):** `1=SCL, 2=SDA, 3=3V3, 4=GND`. Never plug a passive Seeed/M5Stack Grove cable blindly without repinning.
- **`J2` (`HY2.0-4P` UART1):** `GPIO 48/47` (`3.3 V`).
- **`J10` (vendor library string `"XH2.54-4P-SMT"`, `UART3`):** Includes **`+5V_IN`**. Exact connector maker/series is **`Unknown`** (official `JST XH` is **`2.50 mm`** per [`eXH.pdf`](https://www.jst-mfg.com/product/pdf/eng/eXH.pdf), not `2.54 mm`); measure physically rather than assuming genuine JST XH.
- **`J3` (vendor footprint string `"PH2.0WT-2PIN"` battery):** Schematic symbol numbers `Pin 1=VBAT`, `Pin 2=GND`. Exact housing maker/genuine JST PH (`ePH.pdf`) compatibility and physical mating-face polarity are **`Unknown`** (`do not compare schematic symbol pin numbers across different vendor CAD libraries to infer physical polarity — check PCB +/- pads directly`).
- **USB:** **`J1` USB-C** (`CH340K` UART0) vs **`J16` USB-C** (native ESP32-P4 USB).

## Vendor diagrams & schematic gallery

<details>
<summary>Expand schematic SVG map, Elecrow details, and timestamped provenance (sources.json)</summary>

![OpenToy functional map of the Elecrow V1.0 single-sheet schematic](previews/electronics.svg)

- ![Elecrow schematic detail for the 9-inch MIPI display connector](https://github.com/user-attachments/assets/14d8b3da-db86-4533-960c-bf63af6d708e)
- ![Elecrow schematic detail for amplifier and audio outputs](https://github.com/user-attachments/assets/e5e242f5-5073-43ac-ae80-d2c0de651ffa)
- ![Elecrow's annotated rear board view](https://media-cdn.elecrow.com/wiki/assets/images/CrowPanel_Advanced_9inch_ESP32-P4_HMI_AI_Display_1024x600_IPS_Screen_with_WiFi6_Compatible_with_ArduinoLVGL/advance%20P4-9.webp)
- Full timestamps and upstream URLs in [`sources.json`](sources.json).

</details>
