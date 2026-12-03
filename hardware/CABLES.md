# OpenToy Cables, Connectors, and I2C Bus Reference

[← Manufacturer hardware gallery](README.md) · [Hardware-to-mockup guide](../docs/HARDWARE-TO-MOCKUP.md)

This reference documents every verified cable, board receptacle, pitch, pin order, outer body envelope (where verified), voltage rail, and USB port role across the OpenToy hardware family. Unverified housing families, mating-face orientations, and manufacturer series are stated explicitly as unknown rather than inferred from footprint strings or schematic symbol numbers. Checked **2026-12-03**.

> [!WARNING]
> **Connector pitch, vendor footprint names, and schematic symbol pin numbers do not establish electrical or mechanical compatibility.**
> - `4-pin 2.00 mm HY2.0-4P` ("Grove") carries **5V** on M5Stack Tab5/StickS3 Port A and Nesso N1 `J2`, **3.3V I2C** on CrowPanel `J13`, and **3.3V UART** on CrowPanel `J2`.
> - Schematic symbol pin numbers (`Pin 1` vs `Pin 2`) from different vendor libraries **cannot** establish physical mating-face polarity on 2-pin battery housings. Always inspect the PCB pad geometry and silkscreen `+`/`-` markings directly before connecting any LiPo pack.
> - Diagrams below are **logical signal-to-signal wiring tables**, not dimensioned mechanical drawings or verified left-to-right mating-face views unless an official mechanical drawing is cited.

---

## 1. Connector family matrix & verified outer dimensions

Note: Official JST PDFs ([`eSH.pdf`](https://www.jst-mfg.com/product/pdf/eng/eSH.pdf), [`eXH.pdf`](https://www.jst-mfg.com/product/pdf/eng/eXH.pdf), [`ePH.pdf`](https://www.jst-mfg.com/product/pdf/eng/ePH.pdf)) returned `HTTP 403` to automated host requests; not all connector families or cable plugs have verified outer housing dimensions in this repository. Where measured below, millimeter extents come directly from OpenToy's mirrored manufacturer STEP/PCB files (`freecadcmd`).

| Family / Vendor Footprint | Nominal Pitch | Contacts | Verified Outer Body Envelope (`W × D × H`) | Gender & Keying | OpenToy Boards Using It | Voltage / Compatibility Notes |
| --- | --- | --- | --- | --- | --- | --- |
| **JST SH** ([`eSH.pdf`](https://www.jst-mfg.com/product/pdf/eng/eSH.pdf) — Qwiic / STEMMA QT) | `1.00 mm` | `4` | Board RA receptacle solid in `#5743` STEP: `6.00 × 4.95 × 2.96 mm` (`#5691` STEP: `6.00 × 4.30 × 2.90–3.60 mm`); mating plug (`SHR-04V-S-B`) outer dimensions: check `eSH.pdf` in browser | Board: shrouded SMD receptacle (`RA` / `VERT`)<br>Cable: `SHR-04V-S-B` plug (housing vs board view distinct) | Feather `#5691` (`CONN1`), Nesso N1 (`J3`), UNO Q (`QWIIC1`), SparkFun Mux `BOB-16784`, Qwiic Button, Adafruit `#5743`/`#4503`/`#4830` | `3.3V` nominal (`#4503`/`#4830` level-shift `3.3–5V`; `#5691` `VSENSOR` switched by `GPIO 7`). Verified **1:1** SKU: [Adafruit `#4210`](https://www.adafruit.com/product/4210). |
| **HY2.0-4P** ("Grove") | `2.00 mm` | `4` | Outer housing dimensions not yet verified against vendor CAD/drawing (`Unknown`) | Board: shrouded `HY2.0-4P` receptacle<br>Cable: latched `HY2.0-4P` plug | CrowPanel (`J13`, `J2`), Nesso N1 (`J2`), Tab5 (`Port A`), StickS3 (`Port A`), XIAO Expansion Base (`J1/J4/J5/J6`) | **Pin order, protocol, and VCC vary (`3.3V` vs `5V`, I2C vs UART vs GPIO).** Check board table in Section 3. |
| **JST PH** (`JSTPH2_BATT`, [`ePH.pdf`](https://www.jst-mfg.com/product/pdf/eng/ePH.pdf)) | `2.00 mm` | `2` | Board RA receptacle solid `JSTPH2_BATT002` in `#5691` STEP: `7.90 × 7.60 × 4.80 mm` (`8.60 mm` w/ leads) | Board: shrouded 2-pin receptacle<br>Cable: `PHR-2` plug (verify ePH.pdf) | Feather `#5691` (`X1` LiPo; `+`/`-` silkscreen verified in `.brd`), XIAO Expansion Base (`J2`) | Check PCB `+`/`-` markings; reversed 2-pin LiPo cables destroy charging hardware. |
| **Unverified `PH2.0WT` vendor footprint** (`CrowPanel J3`) | `~2.00 mm` (implied) | `2` | Outer dimensions & genuine JST PH mating compatibility **`Unknown`** | Vendor PCB footprint `"PH2.0WT-2PIN"` | CrowPanel (`J3` battery, `J4`/`J6` speaker) | Do **not** assume genuine JST PH (`ePH.pdf`) mating clearance or polarity equivalence from footprint name `"PH2.0WT-2PIN"`. |
| **Unverified `MX1.25` / `PH1.25` vendor labels** | `1.25 mm` | `2` / `4` | Outer dimensions & exact maker/series **`Unknown`** | Vendor-labeled `1.25 mm` housings (distinct from `2.00 mm` JST PH) | Waveshare `1.85C` (battery), `1.69` (main + RTC battery), `RLCD 4.2` (`MX1.25` speaker, RTC cell), `CYD` (`CN1`/`P3`/`P1` 4P) | `"MX1.25"` / `"PH1.25"` are vendor pitch labels, not a verified Molex/JST family SKU. Verify role (`3.7V LiPo` vs speaker) and PCB polarity before connecting. |
| **Unverified `"XH2.54"` vendor footprint** ([official JST XH is `2.50 mm`](https://www.jst-mfg.com/product/index.php?lang=2&series=277)) | **`2.50 mm` (official JST XH)** vs `2.54 mm` string | `4` | Outer dimensions & genuine maker **`Unknown`** (see [`eXH.pdf`](https://www.jst-mfg.com/product/pdf/eng/eXH.pdf) in browser) | Vendor PCB footprint `"XH2.54-4P-SMT"` (unverified maker) | CrowPanel (`J10` UART3 + `+5V_IN`) | **Genuine JST XH is `2.50 mm`, NOT `2.54 mm`.** Do not infer genuine JST XH from `"XH2.54"` or force-mate headers without measuring. |
| **FPC ZIF (`0.50 mm`)** | `0.50 mm` | `6` / `24` | Connector-specific (`AFC24-S24FIA-00` on `FPC3`) | Flip/slide actuator | CrowPanel (`FPC2` touch, `FPC3` CSI camera), Tab5 (internal DSI/CSI) | Top-vs-bottom contact side and Pin-1 order must match schematic sheet. |
| **Internal Mezzanine B2B (`AXE510127D` / `AXE512127D`)** | fine-pitch (per Panasonic AXE5 datasheet) | `10` / `12` (+4 MP) | Verify Panasonic `AXE5*` datasheet | Internal board-to-FPC mezzanine | Nesso N1 `J4` (`10P`, HAT routing via FPC) and `J5` (`12P`, `LCD&TP`) | **Internal B2B connectors**, not external user-exposed HAT sockets. |
| **External HAT / Breakout Headers** | `2.54 mm` (standard UNO/M5StickC pitch; unverified on Nesso enclosure w/o measurement) | varies | Unkeyed unless shrouded by enclosure | Pin header / socket / castellation | `XIAO`, `Waveshare 1.69`/`1.47B`/`RLCD`, Nesso 8-pin HAT port, `Tab5`, `StickS3`, `UNO Q` | Orient strictly by PCB/enclosure labels and check domain voltage (`1.8V` MPU on `UNO Q JMISC`). |
| **USB Type-C & Micro-USB B** | `0.50 mm` dual-row / `0.65 mm` | `16/24` / `5` | Standard USB receptacles | Reversible Type-C / trapezoid Micro-B | All family boards | **Data-capable cable required** (`D+`/`D-` wired). CrowPanel `J1` = CH340 UART0 vs `J16` = native USB. |

---

## 2. Qwiic / STEMMA QT (`JST SH`, `1.00 mm`, 4-pin) — Logical Signal Wiring

Verified from mirrored EAGLE schematics (`5691-reverse-tft-feather.sch`, `Qwiic_Mux.sch`, `Qwiic_Button.sch`, `5743-mini-gamepad-qt.sch`, `4503-lsm6ds3tr-c.sch`, `4830-mpr121-gator.sch`) and Arduino `TPX00227` / `ABX00162` datasheets:

```text
LOGICAL PIN-TO-PIN SIGNAL DIAGRAM (NOT a mechanical mating-face view!)
Check official JST SH drawing (eSH.pdf) for housing vs board pin-1 orientation.

  Board A (4-pin JST SH)            1:1 Cable (#4210)            Board B (4-pin JST SH)
  Pin 1 : GND    <--------------- Black wire --------------->  Pin 1 : GND
  Pin 2 : VCC    <--------------- Red wire   --------------->  Pin 2 : VCC (3.3V nominal)
  Pin 3 : SDA    <--------------- Blue wire  --------------->  Pin 3 : SDA
  Pin 4 : SCL    <--------------- Yellow wire -------------->  Pin 4 : SCL
```

- **Separate housing vs board mechanical views:** On `#5691` (`5691-reverse-tft-feather.brd` `JST_SH4_RA`), SMD solder pads looking down from the top face run `1 (x=+1.5 mm), 2 (+0.5 mm), 3 (-0.5 mm), 4 (-1.5 mm)` along the solder edge (`y=+0.924 mm`), opposite the mating opening (`y=-2.248 mm`). Always consult the official JST SH drawing ([`eSH.pdf`](https://www.jst-mfg.com/product/pdf/eng/eSH.pdf)) when crimping plugs (`SHR-04V-S-B`) vs inspecting side-entry/vertical board headers (`SM04B-SRSS-TB`), rather than guessing left-to-right mating face orientation from logical schematic symbols.
- **Verified cable SKU:** [Adafruit `#4210`](https://www.adafruit.com/product/4210) (`100 mm` STEMMA QT / Qwiic JST SH 4-pin 1:1). Generic 4-pin `1.00 mm` cables are **not** guaranteed 1:1 and can invert pin `1↔4`.
- **No automatic bus equivalence:** Feather `#5691` switches `CONN1` pin `2` (`VSENSOR`) and its `10 kΩ` pull-ups via `GPIO 7`. Nesso N1 `J3` shares `SYS_SDA`/`SYS_SCL` with internal `BMI270`/`BQ27220`/`FT6336U`/`AW32001A`/`PI4IOE5V6408`. UNO Q `QWIIC1` connects to STM32 `I2C4` (`PD13`/`PD12`), separate from QRB2210 `1.8V` `CCI_I2C`.

---

## 3. HY2.0-4P ("Grove", `2.00 mm`, 4-pin) — Board-Specific Pin Orders

Physical connector mating-face left-to-right orientation is not depicted from schematic symbols alone; verify Pin-1 marking on the PCB/enclosure before inserting a latch plug.

| Board / Port | Pin 1 | Pin 2 | Pin 3 | Pin 4 | Logic / Power Warning | Source |
| --- | --- | --- | --- | --- | --- | --- |
| **CrowPanel V1.0 `J13` (I2C)** | `I2C1_SCL_3V3` | `I2C1_SDA_3V3` | `VDD_3V3` | `GND` | **`3.3V` power & logic** (shared with `J11`, touch, `ES8311`) | [`ESP32-P4 Display 9.0 inch V1.0.sch`](crowpanel/README.md) |
| **CrowPanel V1.0 `J2` (UART1)** | `RXD1` (`GPIO48`) | `TXD1` (`GPIO47`) | `VDD_3V3` | `GND` | **UART, not wired to I2C1** — identical `HY2.0-4P` socket as `J13` | [`ESP32-P4 Display 9.0 inch V1.0.sch`](crowpanel/README.md) |
| **Arduino Nesso N1 `J2`** | `GND` | `INT_5VOUT` (`5V`) | `GROVE_IO1_O` (`GPIO5`) | `GROVE_IO2_I` (`GPIO4`) | **`5V` boost on Pin 2, `3.3V`-only I/O (not 5V tolerant).** Not wired to default shared `SYS_SDA/SYS_SCL` bus; peripheral/software I2C on `GPIO 4/5` possible only if firmware configures it. | [`TPX00227-schematics.pdf`](nesso-n1/originals/TPX00227-schematics.pdf) · [`nesso-n1/README.md`](nesso-n1/README.md) |
| **M5Stack Tab5 `Port A`** | `GND` | `5V` | `G53` (`SDA`) | `G54` (`SCL`) | **`5V` power on Pin 2, `3.3V` IO**; separate from internal `G31/G32` bus | [`Tab5 docs`](tab5/README.md) |
| **M5Stack StickS3 `Port A`** | `GND` | `5V` | `G9` | `G10` | **`5V` power on Pin 2, `3.3V` IO**; separate from internal `G47/G48` bus | [`StickS3 docs`](sticks3/README.md) |
| **XIAO Expansion Base `J1/J4/J5/J6`** | `SCL` / `IO` (per port) | `SDA` / `IO` (per port) | `VCC` (`3.3V`) | `GND` | Check specific socket net/silkscreen (`I2C` vs `UART` vs `A0/D0`) | [`xiao/README.md`](xiao/README.md) |

---

## 4. Battery & Unknown Connectors Summary

- **Feather `#5691` `X1` (`JSTPH2_BATT`, `2.00 mm`):** Schematic symbol pin `1 = GND`, pin `2 = VBAT`; `.brd` pad geometry places pad `1` (`-` silkscreen) at `x=-1.0 mm` and pad `2` (`+` silkscreen) at `x=+1.0 mm`. Physical polarity verified from [`5691-reverse-tft-feather.brd`](feather/source/5691-reverse-tft-feather.brd).
- **CrowPanel V1.0 `J3` (vendor footprint `"PH2.0WT-2PIN"`):** Schematic symbol numbers pin `1 = VBAT`, pin `2 = GND`; exact physical mating-face orientation and genuine JST PH mechanical equivalence are **unverified** (`do not infer physical polarity relative to Feather X1 from schematic symbol numbers alone — inspect board +/- silkscreen`).
- **Waveshare `1.85C` & `1.69` (`MX1.25`, `1.25 mm` 2-pin):** Vendor label only; exact maker/series unknown. Confirm Pin `1`/`2` polarity on the supplied battery lead and PCB before connecting replacement cells.
- **Waveshare `RLCD 4.2` (`18650` cell holder + `MX1.25` speaker + `PH1.25` RTC battery):** Speaker uses `1.25 mm` 2-pin; keep `1.25 mm` speaker/RTC headers distinct from `2.00 mm` JST PH LiPo packs.
- **SH1106 1.30-inch OLED (`projects/xiao-qwiic-oled`), `CYD CN1/P3`, & UNO Q 2.8-inch TFT shield:** Exact module connector housings, SKUs, outer dimensions, and schematic pull-ups remain **unverified**; inspect physical PCB silkscreen before ordering cables or designing enclosures.
