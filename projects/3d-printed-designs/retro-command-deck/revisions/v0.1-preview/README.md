# Retro Command Deck — Parametric CAD Proposal (`v0.1` Preview Milestone)

Archived preview, superseded by the [R1 first-fit deliverable](../../README.md). Source files preserve their original project-relative imports; reproduce this historical layout from commit `c0dcab74373c59bf942fd1d8e80f0a9e8688460c` at the original project path, not directly inside this archive.

[← 3D Printed Designs](../../../README.md) · [Waveshare 7-inch Hardware Reference](../../../../../hardware/waveshare-7/README.md) · [OpenToy ModMount v0.1 Interface](../../../modular-accessory-mounts/SPEC.md) · [Hardware-to-Mockup Workflow](../../../../../docs/HARDWARE-TO-MOCKUP.md)

> [!WARNING]
> **Preview milestone only — physical fit NOT TESTED:** These editable parametric OpenSCAD sources and Blender CAD renders show an initial shallow desk console proposal (`32°` screen tilt, open `ModMount v0.1` control tray). Dimensions and angles are reversible CAD proposals, not frozen owner dimensions. Print meshes, tolerance coupons, U1/A1 mini slicing, layer inspection, and interactive browser viewer are pending the next milestone. Screen artwork is explicitly simulated neutral reference art (no new firmware). No servo motors or motor power are routed inside the deck.

| Perspective Preview (Assembled Proposal) | Top Control Layout & Service Corridors (Orthographic) |
| --- | --- |
| ![Retro Command Deck perspective CAD proposal](images/01-deck-perspective-preview.png) | ![Retro Command Deck top control layout CAD proposal](images/02-deck-top-control-layout.png) |

*Blender `5.1.1` studio renders (`1 BU = 1 m`, STL `× 0.001 mm`) of actual parametric OpenSCAD shells/carriers (`cad/retro_command_deck.scad`) plus official Adafruit `#5743` STL (`hardware/qwiic-oled/source/5743-mini-gamepad-qt.stl`) and dimension-based reference envelopes.*

---

## 1. Envelope, Parts & Printer Bed Implications

No hardware component is shrunk to fit a printer bed.

| Assembly / Part | Nominal Extents (`W × D × H mm`) | Snapmaker U1 (`270 × 270 mm`) | Bambu Lab A1 mini (`180 × 180 mm`) |
| --- | --- | --- | --- |
| **Assembled Console** (`control_tray` + `screen_pod`) | **`260.00 × 250.08 × 146.37`** | Prints as two separate main parts | Requires mechanical splits |
| **Control Tray & Rear Saddle** (`control_tray`) | **`260.00 × 224.00 × 54.00`** | **Fits UNSPLIT on one plate** (`10 mm` X, `46 mm` Y margin) | **Requires planned split** (`260 > 180`, `224 > 180`) |
| **Removable 7" Screen Pod** (`screen_pod`) | **`216.00 × 145.50 × 38.20`** *(incl. saddle tongues; bezel `216 × 134 × 38.2`)* | **Fits UNSPLIT on one plate** (`54 mm` X margin) | **Requires planned 2-piece split** (`192.96 mm` glass `> 180 mm`) |
| **Open Reconfigurable Control Bay** | **`240.0 × 112.0 mm`** (`8 mm` ModMount grid, no fixed faceplate) | Integrated in `control_tray` | Split along planned seam in next round |
| **Reserved Rear Accessory Bus / 3.3 V Bay** | **`140.0 × 58.0 × 46.0 mm`** (`X∈[-70,70], Y∈[156,214], Z∈[6,52]`) | Integrated under/behind screen | Split along planned seam in next round |

---

## 2. Provenance, Verified Dimensions & Explicit Assumptions

| Component | Source & License Status | Verified Measured Dimensions (`mm`) | Explicit Assumptions / Unresolved Gaps |
| --- | --- | --- | --- |
| **Waveshare `ESP32-S3-Touch-LCD-7` VER1.2 (SKU `27078`)** *(NOT 7B/7C, NOT bare non-touch LCD)* | [`hardware/waveshare-7/sources.json`](../../../../../hardware/waveshare-7/sources.json) · Touch mechanical ZIP (`SHA-256 d0d947c6...`) is **linked-only** (no embedded license; kept outside Git). Public repo uses clean dimension-based envelope cross-checked against all `843` placed STEP leaves. | Cover lens **`192.96 × 110.76`** (`4 × R7.89`); viewing area **`154.88 × 86.72`** (insets `19.04 L/R`, `11.00 T`, `13.04 B`); bracket **`165.40 × 97.60`**; rear PCB **`106.02 × 73.02 × 1.60`**; **real assembled STEP depth `18.40 mm`** (NOT the incomplete `8.50 mm` PDF note); 4× asymmetric outer M3 standoffs at `(-61.61/+64.59, +32.78/-32.87)` (`126.20 × 65.65` span). | Physical glass edge tolerance, real V1.2 board silkscreen vs STEP connector exact heights, rear USB-C/HY2.0 plug overmolds, and M3 thread engagement remain **untested physically**. |
| **3× Arduino Modulino Knob (`ABX00107`)** *(installed in proposal)* | Official [ABX00107 datasheet p.9](https://docs.arduino.cc/resources/datasheets/ABX00107-datasheet.pdf) (`SHA-256 9482a5c4...`, linked-only). No official STEP mirrored; simplified dimension-based envelope used. | PCB **`41.00 × 25.36 × 1.60 (±0.2)`**, 4× `Ø3.2` holes on **`32.0 × 16.0`** centers, shaft center `(20.50, 12.68)`, shaft **`Ø6.00`**, D-flat **`4.50`**, flat tip **`5.00`**, PCB-to-shoulder **`4.50`**, dual JST-SH Qwiic headers on `±41 mm` ends. Placed portrait on `56.0 mm` center pitch (`34.0 mm` cap-to-cap gap). | Datasheet p.9 does **not** dimension total shaft height or knob cap. Encoder body height (`6.5 mm`), shaft height (`18.0 mm`), and `Ø22 × 13.5 mm` caps are **explicitly illustrative** pending physical measurement. |
| **Adafruit Mini I2C Gamepad QT (`#5743`)** *(installed in proposal)* | Mirrored official [`5743-mini-gamepad-qt.step`](../../../../../hardware/qwiic-oled/source/5743-mini-gamepad-qt.step), `.stl`, and `.brd` in `hardware/qwiic-oled/source/`. | Full PCB **`50.80 × 22.86 × 1.57`** (STEP assembled height **`13.07 mm`**, nominal **`14.5 mm`**), 4× `Ø2.5` holes on `45.72 × 17.78` centers, thumbstick at `(11.43, 11.43)`, 4 buttons around `(39.94, 11.43)`, `CONN3` Qwiic exits `+Y` into `24.1 mm` rear corridor. | Physical underside solder pin clearance (`3.0 mm` carrier standoffs) and plug strain relief remain **untested physically**. |
| **Future SparkFun Qwiic Joystick (`COM-15168`)** *(RESERVED ONLY — NOT installed)* | Official EAGLE [`Qwiic_Joystick.brd`](../../../retro-mini/proposals/accessories-v0.1/source/vendor/Qwiic_Joystick.brd) ([upstream blob `192ada42...`](https://github.com/sparkfun/Qwiic_Joystick/blob/master/Hardware/Qwiic%20Joystick_Eagle/Qwiic%20Joystick.brd)). | Full elongated PCB **`25.40 × 50.80 × 1.60`** (NOT an approximate square board), **6× `Ø3.302` holes** at `x=2.54/22.86`, `y=2.54/27.94/48.26`, joystick `S1` at `(12.70, 12.70)`, dual Qwiic `J1/J4` at `y=38.10` exiting `±X`. | Shown strictly in translucent orange as a future reservation (`Ø25` cap, `Ø46` tilt sweep, `Ø54` finger halo, `±14 mm` side Qwiic corridors); no carrier or installed hardware claimed. |
| **Modular Mount Interface** | Canonical [`opentoy-modmount-v0.1`](../../../modular-accessory-mounts/SPEC.md) (`8.0 mm` minor / `16.0 mm` major grid). | Directional `45°` North-keyed bosses (`H=1.80 mm`) + `±X` V-detent rails + replaceable flat-printed `LockClip` (`c_per_side = 0.20 mm` default). | Designed engagement only; PLA clutch force, wear, and carrier screw fit remain **unproven on physical prints**. |

---

## 3. Serviceability & Electrical Architecture Boundaries

- **Waveshare 7" service access:** Left `-X` portal clears both `Type_C1` (`UART1` CH343P) and `Type_C2` (native `USB`/CAN) for straight-in plug extraction; top-rear `+Z` slot exposes `K1 RESET`, `K2 BOOT`, and `SW1` (`UART1/UART2`); open rear cavity (`18.4 mm` behind deepest `Y = 17.60 mm` headers) exposes `H1` (`HY2.0` I2C), `H2` (`3V3/5V` jumper — must verify `3.3 V`), `J3/J6/J7/J8`, and downward `SD1` microSD ejection.
- **Accessory bus & power boundaries (electrical design PENDING):**
  - Three same-address `ABX00107` knobs require isolation; a `TCA9548A` multiplexes knob channels but **does NOT isolate upstream `CH422G` `0x38–0x3B` writes** from a selected knob. No hub or secondary controller is frozen yet; the `140 × 58 × 46 mm` rear bay reserves space for an isolatable branch / separate accessory bus + `3.3 V` distribution.
  - **`H1` vs Qwiic crossover:** `H1` (`HY2.0-4P`) is `1=VCC, 2=GND, 3=SDA, 4=SCL`, whereas `JST-SH` Qwiic is `1=GND, 2=3V3, 3=SDA, 4=SCL` (power pair swapped; `H2` must be `3.3 V`).
  - **No servo motors inside deck** and **no motor current through Qwiic/display rails**.

---

## 4. Automated Preview Checks & Regeneration

From repository root:

```sh
python3 projects/3d-printed-designs/retro-command-deck/source/build_preview.py
```

Preview-milestone host checks (`8 / 8` OpenSCAD 3D CSG interference checks `PASS` with `0` overlap: tray vs screen pod, screen pod vs glass, screen pod vs rear module, tray vs carriers, carriers vs knob PCBs, screen pod vs knob caps, future COM-15168 reservation vs knobs & tray walls; `843 / 843` placed Waveshare STEP leaves verified inside `screen_pod` rear plenum with `18.4 mm` depth margin and `0` violations).
