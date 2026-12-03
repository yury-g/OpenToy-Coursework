# ESP32-2432S028 CYD (Dual-Port) hardware

[← Hardware gallery](../README.md) · [CYD tri-fold A6 print design](../../projects/3d-printed-designs/cyd-trifold/README.md) · [Battery Faces hardware notes](../../companions/battery-faces/main/hardware/BOARDS.md) · [Cables & connectors](../CABLES.md#4-battery--unknown-connectors-summary) · [Timestamped manifest (`sources.json`)](sources.json)

| Connector identification | CYD tri-fold A6 CAD frame |
| --- | --- |
| [<img src="../../docs/images/projects/cyd-ports.svg" width="260" alt="Connector identification diagram for the dual-port CYD">](../../docs/images/projects/cyd-ports.svg) | [<img src="../../projects/3d-printed-designs/cyd-trifold/preview.png" width="260" alt="CYD tri-fold A6 CAD viewer">](../../projects/3d-printed-designs/cyd-trifold/README.md) |

**`ESP32-2432S028` (`CYD2USB`, dual micro-USB + USB-C, `2.8"` `240 × 320` ST7789 resistive touch).** Generic “CYD” boards vary by controller (`ST7789` vs `ILI9341`), USB ports, and GPIO assignments. No single manufacturer SKU or official STEP solid is verified; inspect physical hardware before fabrication. Checked **2026-12-03**. [`witnessmenow/ESP32-Cheap-Yellow-Display@0564a140`](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/tree/0564a140c76de76ef34a8b7115044e7c6c852695)

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Unavailable** (official STEP absent) | Tri-fold envelope `50 × 86 × 1.5 mm` PCB in OpenToy [`metadata.json`](../../projects/3d-printed-designs/cyd-trifold/CYD%20Trifold%20A6/metadata.json); [Sunton `Dimensions.png`](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/0564a140c76de76ef34a8b7115044e7c6c852695/OriginalDocumentation/3-Structure_Diagram/Dimensions.png) linked | Generic clone hardware has no vendor STEP CAD | [`witnessmenow` repo](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) |
| Schematics / PCB / pinouts | **Mirrored** (community) + vendor linked | [`cyd-community-pins.md`](source/cyd-community-pins.md); vendor JPGs [`MCU.jpg`](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/0564a140c76de76ef34a8b7115044e7c6c852695/OriginalDocumentation/5-Schematic/ESP32-2432S028-MCU.jpg) · [`LCM.jpg`](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/0564a140c76de76ef34a8b7115044e7c6c852695/OriginalDocumentation/5-Schematic/ESP32-2432S028-LCM.jpg) | Community Markdown MIT ([license](licenses/MIT-witnessmenow.txt)); vendor JPGs lack license (linked-only) | [`witnessmenow` repo](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) |
| Datasheets | **Linked-only** | [`ESP32-2432S028 Specifications-EN.pdf`](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/0564a140c76de76ef34a8b7115044e7c6c852695/OriginalDocumentation/2-Specification/ESP32-2432S028%20Specifications-EN.pdf), [`JC2432A028N.pdf`](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/0564a140c76de76ef34a8b7115044e7c6c852695/OriginalDocumentation/4-Driver_IC_Data_Sheet/JC2432A028N.pdf), [`ESP32-WROOM-32.PDF`](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/0564a140c76de76ef34a8b7115044e7c6c852695/OriginalDocumentation/4-Driver_IC_Data_Sheet/ESP32-WROOM-32.PDF) | Sunton / Espressif PDFs without explicit repo license | [`witnessmenow` repo](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) |
| Official SDK / examples | **Mirrored** (community config) | [`cyd2usb-display-config.h`](source/cyd2usb-display-config.h) (`TFT_eSPI` `CYD2USB` ST7789 setup) | MIT ([license](licenses/MIT-witnessmenow.txt)), `@0564a140` | [`witnessmenow` repo](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) |
| Revisions / errata | **Documented** | Multiple `ESP32-2432S028` clone revisions exist (single USB vs dual micro-USB + USB-C; ST7789 vs ILI9341) | Match physical board silkscreen before wiring | [`cyd-community-pins.md`](source/cyd-community-pins.md) |

## I2C connections & bus map

**Source:** [`cyd-community-pins.md`](source/cyd-community-pins.md) (`PINS.md`).

- **No Qwiic / STEMMA QT connector and no dedicated I2C peripherals** on standard dual-USB `CYD`:
  - `CN1` (`4-pin 1.25 mm` expansion header): commonly exposes `GND`, `GPIO 22`, `GPIO 27` (shared backlight or GPIO — varies across revisions!), `3.3 V`.
  - `P3` (`4-pin 1.25 mm` header): commonly exposes `3.3 V`, `GPIO 35`, `GPIO 22`, `GPIO 21` (note `GPIO 21` is backlight on single-USB boards vs `GPIO 27`/variants on dual-USB — verify with multimeter & sketch!).
- **Pull-ups & bus status:** **`Unknown`** / unpopulated on `CN1`/`P3`; external I2C devices connected to `CN1`/`P3` require external pull-ups and board-specific GPIO verification. No occupied internal I2C addresses (touch uses SPI `XPT2046`).

## Connectors & cables

See [CABLES.md](../CABLES.md#4-battery--unknown-connectors-summary) and [`docs/images/projects/cyd-ports.svg`](../../docs/images/projects/cyd-ports.svg).

- **Expansion headers (`CN1` / `P3` / `P1`):** `4-pin 1.25 mm` pitch housings (`exact housing manufacturer SKU unverified`; commonly accept `1.25 mm` Molex PicoBlade-compatible plugs, verify polarity and GPIO assignments on PCB before powering).
- **USB:** Dual USB (`USB-C` + `Micro-USB`) routed through a USB-to-UART bridge (`CH340`); no battery connector (`USB-only` companion in OpenToy).

<details>
<summary>Timestamped manifest reference (sources.json)</summary>

- All mirrored community file hashes (`cyd-community-pins.md`, `cyd2usb-display-config.h`), UTC `retrieved_at` / `checked_at` timestamps, and vendor link statuses are recorded in [`sources.json`](sources.json).

</details>
