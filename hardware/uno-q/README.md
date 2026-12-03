# Arduino UNO Q hardware

[← Hardware gallery](../README.md) · [OpenToy UNO Q project](../../projects/uno-q/README.md) · [Cables & connectors](../CABLES.md#2-qwiic--stemma-qt-jst-sh-100-mm-4-pin--logical-signal-wiring) · [Timestamped manifest (`sources.json`)](sources.json)

**Arduino `ABX00162`** pairs a Qualcomm `QRB2210` MPU (`1.8 V` I/O domain) with an `STM32U585` MCU (`3.3 V` I/O domain) on an UNO-form-factor PCB. OpenToy renders the preview from Arduino’s 128-solid STEP assembly (`2025-08-27`). Checked **2026-12-03**. [Arduino hardware page](https://docs.arduino.cc/hardware/uno-q/)

[<img src="previews/uno-model.png" alt="Angled view of the Arduino UNO Q simplified board model" width="520">](previews/uno-model.png)

> **Unidentified 2.8-inch TFT shield:** The separate 2.8-inch TFT shield used with UNO Q in OpenToy remains unidentified (`MAR2808`-style 8-bit `ILI9341`-compatible init works functionally, which does not identify the shield manufacturer, exact controller IC, pinout certification, or mechanical revision). No guessed shield CAD or compatibility claim is archived here.

## Resource coverage matrix

| Category | Status | Mirrored / linked assets | License & pinned upstream | Living landing page |
| --- | --- | --- | --- | --- |
| CAD / mechanical | **Mirrored** | [UNO-Q-simplified.stp](originals/UNO-Q-simplified.stp) (`128` solids) | CC BY-SA 4.0 ([notice](licenses/Arduino-hardware.txt)), [`ABX00162-step.zip`](https://docs.arduino.cc/resources/models/ABX00162-step.zip) (`733fec59`) | [Arduino UNO Q page](https://docs.arduino.cc/hardware/uno-q/) |
| Schematics / PCB / pinouts | **Mirrored** + CAD linked | [`ABX00162-schematics.pdf`](originals/ABX00162-schematics.pdf) (49 pp PNGs below); [Pinout PDF](https://docs.arduino.cc/resources/pinouts/ABX00162-full-pinout.pdf); [`ABX00162-cad-files.zip` (`9.9 MB`)](https://docs.arduino.cc/static/757d9262f8a7b1c02a77636ec1906780/ABX00162-cad-files.zip) | CC BY-SA 4.0, [`docs-content@733fec59`](https://github.com/arduino/docs-content/tree/733fec5999a248bf674fad9c51ec5376b2fef9b4/content/hardware/uno/boards/uno-q/downloads) | [Arduino UNO Q page](https://docs.arduino.cc/hardware/uno-q/) |
| Datasheets | **Linked-only** | [`ABX00162-datasheet.pdf`](https://docs.arduino.cc/resources/datasheets/ABX00162-datasheet.pdf), [`stm32u585ai.pdf`](https://www.st.com/resource/en/datasheet/stm32u585ai.pdf) | Arduino / STMicroelectronics PDFs | [Arduino UNO Q page](https://docs.arduino.cc/hardware/uno-q/) |
| Official SDK / examples | **Linked-only** | Documented at Arduino UNO Q software guides | Arduino docs | [Arduino UNO Q page](https://docs.arduino.cc/hardware/uno-q/) |
| Revisions / errata | **Gaps noted** | PDF contains two sets (`Sep 30` & `Oct 1, 2025`; blank rev); **2.8" TFT shield unavailable** | Compare sheet sets in table below | [Arduino UNO Q page](https://docs.arduino.cc/hardware/uno-q/) |

## I2C connections & bus map

**Sources:** [`ABX00162-datasheet.pdf`](https://docs.arduino.cc/resources/datasheets/ABX00162-datasheet.pdf) and [`ABX00162-schematics.pdf`](originals/ABX00162-schematics.pdf).

- **STM32U585 MCU buses (`3.3 V` logic & Qwiic supply):**
  - `QWIIC1` (`I2C4`): `PD13` (`SDA`), `PD12` (`SCL`), `+3V3 OUT`.
  - Header pins: `I2C2` on `D20 (PB11)` / `D21 (PB10)`, `I2C3` on `A4 (PC1)` / `A5 (PC0)`, and `JMISC` pins `16/18` (`PF14/PF15`).
  - Pull-up configuration and internal bridges span the schematic Level Shift / IO / ANX7625 sheets; check the relevant schematic PNGs before adding external pull-ups.
- **QRB2210 MPU domain (`1.8 V` logic — voltage hazard):**
  - `CCI_I2C_0` / `CCI_I2C_1` (`GPIO 22/23`, `GPIO 29/30`) on `JMISC` operate at **`1.8 V`**. Never connect `3.3 V` Qwiic/I2C modules or `3.3 V` pulled-up buses to `QRB2210` pins without bidirectional level shifting.
- **Occupied 7-bit addresses:** Onboard USB-C PD/bridge and PMIC chips (`ANX7625`, `PM4125`, etc.) sit on internal PM/MPU control paths documented in [`ABX00162-schematics.pdf`](originals/ABX00162-schematics.pdf); no OpenToy bench I2C probe run is logged for `QWIIC1`.

```text
LOGICAL SCHEMATIC NETS ONLY (physical mating-face orientation: check eSH.pdf & PCB)
ABX00162-datasheet.pdf · QWIIC1 (PH1.0-4P / JST SH 1.00 mm receptacle)
Pin 1 : GND      (#4210 Black wire)
Pin 2 : +3V3 OUT (#4210 Red wire — 3.3 V MCU rail)
Pin 3 : PD13     (#4210 Blue wire — STM32U585 I2C4_SDA, 3.3 V)
Pin 4 : PD12     (#4210 Yellow wire — STM32U585 I2C4_SCL, 3.3 V)
Caution: JMISC CCI_I2C pins are 1.8 V (QRB2210) — DO NOT connect to 3.3V Qwiic!
```

## Connectors & cables

See [CABLES.md — Qwiic & connector family matrix](../CABLES.md#2-qwiic--stemma-qt-jst-sh-100-mm-4-pin--logical-signal-wiring).

- **`QWIIC1` (`PH1.0-4P` / `1.00 mm` JST SH):** `3.3 V` STM32 `I2C4` (`1=GND, 2=+3V3, 3=PD13/SDA, 4=PD12/SCL`); 1:1 Qwiic cable.
- **UNO headers & `JMISC`:** `2.54 mm` pitch socket headers (`3.3 V` STM32 GPIO vs `1.8 V` `JMISC` MPU domains — check pinout before attaching shields).
- **USB Type-C:** Supports USB-C data, power, and DisplayPort Alt Mode via `ANX7625` (use a full-featured USB-C data cable).

## Circuit schematics (49 sheets in `ABX00162-schematics.pdf`)

<details>
<summary>Expand all 48 circuit sheets + license sheet (Sep 30 & Oct 1, 2025 sets)</summary>

| Circuit | September 30, 2025 · printed sheet | October 1, 2025 · printed sheet |
| --- | --- | --- |
| PM4125 - CDC | [<img src="previews/page-01.png" width="175" alt="PM4125 - CDC schematic, sheet 2 of 25">](schematics/page-01.png)<br>[Sheet 2 of 25](schematics/page-01.png) | [<img src="previews/page-25.png" width="175" alt="PM4125-CDC schematic, sheet 1 of 24">](schematics/page-25.png)<br>[Sheet 1 of 24](schematics/page-25.png) |
| PM4125 - CHG | [<img src="previews/page-02.png" width="175" alt="PM4125 - CHG schematic, sheet 3 of 25">](schematics/page-02.png)<br>[Sheet 3 of 25](schematics/page-02.png) | [<img src="previews/page-26.png" width="175" alt="PM4125-CHG schematic, sheet 2 of 24">](schematics/page-26.png)<br>[Sheet 2 of 24](schematics/page-26.png) |
| PM4125 - HK | [<img src="previews/page-03.png" width="175" alt="PM4125 - HK schematic, sheet 4 of 25">](schematics/page-03.png)<br>[Sheet 4 of 25](schematics/page-03.png) | [<img src="previews/page-27.png" width="175" alt="PM4125-HK schematic, sheet 3 of 24">](schematics/page-27.png)<br>[Sheet 3 of 24](schematics/page-27.png) |
| PM4125 - LDO | [<img src="previews/page-04.png" width="175" alt="PM4125 - LDO schematic, sheet 5 of 25">](schematics/page-04.png)<br>[Sheet 5 of 25](schematics/page-04.png) | [<img src="previews/page-28.png" width="175" alt="PM4125-LDO schematic, sheet 4 of 24">](schematics/page-28.png)<br>[Sheet 4 of 24](schematics/page-28.png) |
| PM4125 - UI | [<img src="previews/page-05.png" width="175" alt="PM4125 - UI schematic, sheet 6 of 25">](schematics/page-05.png)<br>[Sheet 6 of 25](schematics/page-05.png) | [<img src="previews/page-29.png" width="175" alt="PM4125-UI schematic, sheet 5 of 24">](schematics/page-29.png)<br>[Sheet 5 of 24](schematics/page-29.png) |
| PM4125 - VREG | [<img src="previews/page-06.png" width="175" alt="PM4125 - VREG schematic, sheet 7 of 25">](schematics/page-06.png)<br>[Sheet 7 of 25](schematics/page-06.png) | [<img src="previews/page-30.png" width="175" alt="PM4125-VREG schematic, sheet 6 of 24">](schematics/page-30.png)<br>[Sheet 6 of 24](schematics/page-30.png) |
| Level Shift | [<img src="previews/page-07.png" width="175" alt="Level Shift schematic, sheet 8 of 25">](schematics/page-07.png)<br>[Sheet 8 of 25](schematics/page-07.png) | [<img src="previews/page-31.png" width="175" alt="Level Shift schematic, sheet 7 of 24">](schematics/page-31.png)<br>[Sheet 7 of 24](schematics/page-31.png) |
| QRB2210 - Control | [<img src="previews/page-08.png" width="175" alt="QRB2210 - Control schematic, sheet 9 of 25">](schematics/page-08.png)<br>[Sheet 9 of 25](schematics/page-08.png) | [<img src="previews/page-32.png" width="175" alt="QRB2210-Control schematic, sheet 8 of 24">](schematics/page-32.png)<br>[Sheet 8 of 24](schematics/page-32.png) |
| QRB2210 - GPIO | [<img src="previews/page-09.png" width="175" alt="QRB2210 - GPIO schematic, sheet 10 of 25">](schematics/page-09.png)<br>[Sheet 10 of 25](schematics/page-09.png) | [<img src="previews/page-33.png" width="175" alt="QRB2210-GPIO schematic, sheet 9 of 24">](schematics/page-33.png)<br>[Sheet 9 of 24](schematics/page-33.png) |
| QRB2210 - EBI | [<img src="previews/page-10.png" width="175" alt="QRB2210 - EBI schematic, sheet 11 of 25">](schematics/page-10.png)<br>[Sheet 11 of 25](schematics/page-10.png) | [<img src="previews/page-34.png" width="175" alt="QRB2210-EBI schematic, sheet 10 of 24">](schematics/page-34.png)<br>[Sheet 10 of 24](schematics/page-34.png) |
| QRB2210 - MIPI | [<img src="previews/page-11.png" width="175" alt="QRB2210 - MIPI schematic, sheet 12 of 25">](schematics/page-11.png)<br>[Sheet 12 of 25](schematics/page-11.png) | [<img src="previews/page-35.png" width="175" alt="QRB2210-MIPI schematic, sheet 11 of 24">](schematics/page-35.png)<br>[Sheet 11 of 24](schematics/page-35.png) |
| QRB2210 - WLAN | [<img src="previews/page-12.png" width="175" alt="QRB2210 - WLAN schematic, sheet 13 of 25">](schematics/page-12.png)<br>[Sheet 13 of 25](schematics/page-12.png) | [<img src="previews/page-36.png" width="175" alt="QRB2210-WLAN schematic, sheet 12 of 24">](schematics/page-36.png)<br>[Sheet 12 of 24](schematics/page-36.png) |
| QRB2210 - PWR1 | [<img src="previews/page-13.png" width="175" alt="QRB2210 - PWR1 schematic, sheet 14 of 25">](schematics/page-13.png)<br>[Sheet 14 of 25](schematics/page-13.png) | [<img src="previews/page-37.png" width="175" alt="QRB2210-PWR1 schematic, sheet 13 of 24">](schematics/page-37.png)<br>[Sheet 13 of 24](schematics/page-37.png) |
| QRB2210 - PWR2 | [<img src="previews/page-14.png" width="175" alt="QRB2210 - PWR2 schematic, sheet 15 of 25">](schematics/page-14.png)<br>[Sheet 15 of 25](schematics/page-14.png) | [<img src="previews/page-38.png" width="175" alt="QRB2210-PWR2 schematic, sheet 14 of 24">](schematics/page-38.png)<br>[Sheet 14 of 24](schematics/page-38.png) |
| QRB2210 - PWR3 | [<img src="previews/page-15.png" width="175" alt="QRB2210 - PWR3 schematic, sheet 16 of 25">](schematics/page-15.png)<br>[Sheet 16 of 25](schematics/page-15.png) | [<img src="previews/page-39.png" width="175" alt="QRB2210-PWR3 schematic, sheet 15 of 24">](schematics/page-39.png)<br>[Sheet 15 of 24](schematics/page-39.png) |
| QRB2210 - GND | [<img src="previews/page-16.png" width="175" alt="QRB2210 - GND schematic, sheet 17 of 25">](schematics/page-16.png)<br>[Sheet 17 of 25](schematics/page-16.png) | [<img src="previews/page-40.png" width="175" alt="QRB2210-GND schematic, sheet 16 of 24">](schematics/page-40.png)<br>[Sheet 16 of 24](schematics/page-40.png) |
| eMMC | [<img src="previews/page-17.png" width="175" alt="eMMC schematic, sheet 18 of 25">](schematics/page-17.png)<br>[Sheet 18 of 25](schematics/page-17.png) | [<img src="previews/page-41.png" width="175" alt="eMMC schematic, sheet 17 of 24">](schematics/page-41.png)<br>[Sheet 17 of 24](schematics/page-41.png) |
| LPDDR4X | [<img src="previews/page-18.png" width="175" alt="LPDDR4X schematic, sheet 19 of 25">](schematics/page-18.png)<br>[Sheet 19 of 25](schematics/page-18.png) | [<img src="previews/page-42.png" width="175" alt="LPDDR4X schematic, sheet 18 of 24">](schematics/page-42.png)<br>[Sheet 18 of 24](schematics/page-42.png) |
| MCU | [<img src="previews/page-19.png" width="175" alt="MCU schematic, sheet 20 of 25">](schematics/page-19.png)<br>[Sheet 20 of 25](schematics/page-19.png) | [<img src="previews/page-43.png" width="175" alt="MCU schematic, sheet 19 of 24">](schematics/page-43.png)<br>[Sheet 19 of 24](schematics/page-43.png) |
| IO | [<img src="previews/page-20.png" width="175" alt="IO schematic, sheet 21 of 25">](schematics/page-20.png)<br>[Sheet 21 of 25](schematics/page-20.png) | [<img src="previews/page-44.png" width="175" alt="IO schematic, sheet 20 of 24">](schematics/page-44.png)<br>[Sheet 20 of 24](schematics/page-44.png) |
| LED | [<img src="previews/page-21.png" width="175" alt="LED schematic, sheet 22 of 25">](schematics/page-21.png)<br>[Sheet 22 of 25](schematics/page-21.png) | [<img src="previews/page-45.png" width="175" alt="LED schematic, sheet 21 of 24">](schematics/page-45.png)<br>[Sheet 21 of 24](schematics/page-45.png) |
| DC / DC | [<img src="previews/page-22.png" width="175" alt="DC / DC schematic, sheet 23 of 25">](schematics/page-22.png)<br>[Sheet 23 of 25](schematics/page-22.png) | [<img src="previews/page-46.png" width="175" alt="DC / DC schematic, sheet 22 of 24">](schematics/page-46.png)<br>[Sheet 22 of 24](schematics/page-46.png) |
| RF and wireless module | [<img src="previews/page-23.png" width="175" alt="RF & Module schematic, sheet 24 of 25">](schematics/page-23.png)<br>[Sheet 24 of 25](schematics/page-23.png) | [<img src="previews/page-47.png" width="175" alt="RF & WiFi Module schematic, sheet 23 of 24">](schematics/page-47.png)<br>[Sheet 23 of 24](schematics/page-47.png) |
| ANX7625 | [<img src="previews/page-24.png" width="175" alt="ANX7625 schematic, sheet 25 of 25">](schematics/page-24.png)<br>[Sheet 25 of 25](schematics/page-24.png) | [<img src="previews/page-48.png" width="175" alt="ANX7625 schematic, sheet 24 of 24">](schematics/page-48.png)<br>[Sheet 24 of 24](schematics/page-48.png) |

[<img src="previews/page-49.png" width="120" alt="Arduino hardware license page">](schematics/page-49.png) [License page accompanying both sets](schematics/page-49.png)

</details>

<details>
<summary>Timestamped provenance & checksums (see sources.json · checksums.json)</summary>

- Full provenance timestamps (`retrieved_at`, `checked_at`, HTTP headers, SHA-256) live in [`sources.json`](sources.json) and [`checksums.json`](checksums.json).
- [Arduino hardware CC BY-SA 4.0 notice](licenses/Arduino-hardware.txt) · [Original STEP archive](https://docs.arduino.cc/resources/models/ABX00162-step.zip).

</details>
