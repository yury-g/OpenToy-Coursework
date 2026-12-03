# Qwiic SH1106 OLED, TCA9548A Mux, and QT/Qwiic Accessories

[← Hardware gallery](../README.md) · [XIAO + Qwiic SH1106 OLED project](../../projects/xiao-qwiic-oled/README.md) · [Orange Face print design](../../projects/3d-printed-designs/orange-face/README.md) · [Cables & connectors](../CABLES.md#2-qwiic--stemma-qt-jst-sh-100-mm-4-pin--logical-signal-wiring) · [Timestamped manifest (`sources.json`)](sources.json)

Hardware references for OpenToy’s `1.00 mm` `JST SH` (Qwiic / STEMMA QT) `3.3 V` I2C peripherals used with `xiao-qwiic-oled`, `feather`, and companion controllers. Checked **2026-12-03**.

<img src="previews/5743-gamepad-model.png" width="320" alt="Neutral Blender CAD render of Adafruit Mini I2C Gamepad #5743">

*Neutral Blender CAD render derived from Adafruit’s `#5743` STEP model (`50.80 × 22.86 × 13.07 mm`).*

## Resource coverage matrix & peripheral inventory

| Part / Module | 7-bit I2C addr & bus | Pull-ups / Level shift | Mirrored open-licensed files | Linked upstream docs & datasheets |
| --- | --- | --- | --- | --- |
| **1.30" `128 × 64` `SH1106` Qwiic OLED** | `0x3C` / `0x3D` (`SA0`); **Observed on OpenToy** (`400 kHz` on Mux ch `0/5/7`) | `3.3 V`-only; onboard pull-ups **`Unknown`** (verify module) | None (generic SKU/CAD **unavailable**) | `Sh1106MuxController`; distinct from XIAO Expansion Base `0.96"` OLED ([`ditherCam/cad/parameters.json`](../../projects/3d-printed-designs/ditherCam/cad/parameters.json)) |
| **SparkFun Qwiic Mux `BOB-16784` (`V1.1`, `TCA9548A`)** | `0x70` default (`0x70..0x77` via `A0..A2`); `8×` `1.00 mm` channels | `4.7 kΩ` to `3.3 V` on main + channels `0..7` (cuttable jumpers) | [`.sch`](source/Qwiic_Mux.sch) · [`.brd`](source/Qwiic_Mux.brd) ([CC BY-SA 4.0](licenses/SparkFun-CC-BY-SA-4.0.md), [`@9548c6af`](https://github.com/sparkfun/Qwiic_Mux_TCA9548A/tree/9548c6af9c1a74b11904dc5b28cc3f25f7cf2ecd)) | [Product page](https://www.sparkfun.com/sparkfun-qwiic-mux-breakout-8-channel-tca9548a.html) · [Hookup guide](https://learn.sparkfun.com/tutorials/qwiic-mux-hookup-guide) · [`Qwiic_Mux_Schematic.pdf`](https://cdn.sparkfun.com/assets/7/2/f/c/6/Qwiic_Mux_Schematic.pdf) · [`Qwiic_Mux_Dimensions.pdf`](https://cdn.sparkfun.com/assets/5/4/1/3/9/Qwiic_Mux_Dimensions.pdf) · [`TCA9548A.pdf`](https://cdn.sparkfun.com/assets/parts/1/2/2/5/2/TCA9548A_I2C_Multiplexer.pdf) |
| **SparkFun Qwiic Button (`BOB-15932` / `BOB-16842`)** | `0x6F` default (jumper strapping) | `2.2 kΩ` to `3.3 V` (`JP3`) | [`.sch`](source/Qwiic_Button.sch) · [`.brd`](source/Qwiic_Button.brd) ([CC BY-SA 4.0](licenses/SparkFun-CC-BY-SA-4.0.md), [`@e89a82fe`](https://github.com/sparkfun/Qwiic_Button/tree/e89a82fe2ddb293bfe0d6d9f63ccf4782a77c359)) | [SparkFun Qwiic Button repo](https://github.com/sparkfun/Qwiic_Button) |
| **SparkFun Qwiic Haptic Driver (`ROB-17590`, `DA7280`)** | `0x4A` (**Datasheet**) | External vendor repo/library | **Linked-only** | [`SparkFun_Qwiic_Haptic_Driver_DA7280_Arduino_Library`](https://github.com/sparkfun/SparkFun_Qwiic_Haptic_Driver_DA7280_Arduino_Library) · [Product page](https://www.sparkfun.com/sparkfun-qwiic-haptic-driver-da7280.html) |
| **Adafruit Mini I2C Gamepad (`#5743`, seesaw)** | `0x50` default (`0x51..0x53`) | `10 kΩ` (`R6`) to `3.3 V` | [STEP](source/5743-mini-gamepad-qt.step) · [STL](source/5743-mini-gamepad-qt.stl) ([MIT](licenses/Adafruit-CAD-MIT.txt), [`@9f2a89f3`](https://github.com/adafruit/Adafruit_CAD_Parts/tree/9f2a89f3d5c3491886d58cb7fe83385417563cf4/5743%20Mini%20Gamepad%20STEMMA%20QT)) · [`.sch`](source/5743-mini-gamepad-qt.sch) · [`.brd`](source/5743-mini-gamepad-qt.brd) ([CC BY-SA 3.0](licenses/Adafruit-PCB-CC-BY-SA-3.0.txt), [`@f214e3c4`](https://github.com/adafruit/Adafruit-Mini-I2C-Gamepad-PCB/tree/f214e3c4c4cc4926375d8748b2b136e1991acdf8)) · [Notice](licenses/Adafruit-5743-PCB-notice.txt) | [Shop `#5743`](https://www.adafruit.com/product/5743) · [`gamepad-qt.pdf`](https://cdn-learn.adafruit.com/downloads/pdf/gamepad-qt.pdf) · [`ATtiny816-Datasheet.pdf`](https://cdn-learn.adafruit.com/assets/assets/000/118/838/original/ATtiny816-Datasheet.pdf?1677164075) |
| **Adafruit `LSM6DS3TR-C` IMU (`#4503`)** | `0x6A` default (`0x6B` `DO/SAO` alt) | `10 kΩ` (`R2/R3`) + level shifter (`3.3–5 V` safe) | [`.sch`](source/4503-lsm6ds3tr-c.sch) · [`.brd`](source/4503-lsm6ds3tr-c.brd) ([MIT](licenses/Adafruit-4503-MIT.txt) / [CC BY-SA 3.0](licenses/Adafruit-PCB-CC-BY-SA-3.0.txt), [`@9bf02b72`](https://github.com/adafruit/Adafruit-LSM6DS3TR-C-PCB/tree/9bf02b7214d35f2699bfd24737865511e4f9f114)); no STEP in `Adafruit_CAD_Parts` | [Shop `#4503`](https://www.adafruit.com/product/4503) · [Guide PDF](https://cdn-learn.adafruit.com/downloads/pdf/adafruit-lsm6ds3tr-c-6-dof-accel-gyro-imu.pdf) · [`4503_LSM6DS3TR-C_datasheet.pdf`](https://cdn-shop.adafruit.com/product-files/4503/4503_LSM6DS3TR-C_datasheet.pdf) |
| **Adafruit `MPR121` 12-Key Gator (`#4830`)** | `0x5A` default (`0x5B..0x5D`) | `10 kΩ` (`R8`) + level shifter (`3.3–5 V` safe) | [`.sch`](source/4830-mpr121-gator.sch) · [`.brd`](source/4830-mpr121-gator.brd) ([CC BY-SA 3.0](licenses/Adafruit-PCB-CC-BY-SA-3.0.txt), [`@d1e18d5e`](https://github.com/adafruit/Adafruit-MPR121-PCB/tree/d1e18d5ea07d596006c414746e8c1ac4c8230e1f)); no STEP in `Adafruit_CAD_Parts` | [Shop `#4830`](https://www.adafruit.com/product/4830) · [Guide PDF](https://cdn-learn.adafruit.com/downloads/pdf/adafruit-mpr121-gator.pdf) · [`MPR121.pdf`](http://www.adafruit.com/datasheets/MPR121.pdf) |

## I2C bus sharing, pull-ups & Qwiic/QT cabling

See [CABLES.md — Qwiic / STEMMA QT](../CABLES.md#2-qwiic--stemma-qt-jst-sh-100-mm-4-pin--logical-signal-wiring).

- **Standard Qwiic / STEMMA QT `1.00 mm` `JST SH` 4-pin (`1:1` cable `#4210`):** `1=GND (Black)`, `2=3.3V VCC (Red)`, `3=SDA (Blue)`, `4=SCL (Yellow)`.
- **Voltage warning:** SparkFun Qwiic breakouts (`BOB-16784`, `Qwiic Button`, `DA7280`) and generic `SH1106` Qwiic OLEDs are **`3.3 V` only** (unlike level-shifted Adafruit `#4503` / `#4830`). Never power Qwiic breakouts from M5Stack `Port A` (`5 V` on Pin 2) without a `3.3 V` regulator.
- **Parallel pull-up budget:** Notice `Qwiic_Mux` places `4.7 kΩ` on main and on every channel `0..7` (`JPR` solder jumpers can be cut if many pull-up boards are daisy-chained onto one bus).

<details>
<summary>Timestamped provenance & license archive (sources.json)</summary>

- Every mirrored `.sch`, `.brd`, `.step`, `.stl`, and preview hash plus `retrieved_at` / `checked_at` UTC timestamp is recorded in [`sources.json`](sources.json).

</details>
