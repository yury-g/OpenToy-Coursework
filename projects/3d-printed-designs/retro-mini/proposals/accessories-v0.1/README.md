# Retro Mini — Internal I2C Accessories Layout Proposal (`v0.1`)

[Retro Mini enclosure reference](../../README.md) · [Modular faceplates (`v0.1`)](../../modular-covers-v0.1/README.md) · [3D printed designs](../../../README.md) · [Waveshare RLCD 4.2 project](../../../../waveshare-rlcd-4.2/README.md) · [Qwiic/STEMMA cables](../../../../../hardware/CABLES.md)

**Status (`2026-12-03`):** **CAD-only, unprinted reference/candidate layout (`v0.1`).** No production `.stl`, `.3mf`, or `.gcode` support parts are published here.

> [!IMPORTANT]
> **Hardware verification & mount-system integration gates (`2026-12-03`):**
> - **Owner-confirmed fact:** On `2026-12-03`, the hardware owner confirmed that the SparkFun haptic motor is **factory-attached** (matching the standard `ROB-17590` integrated `G1040003D` coin LRA, not a separately wired external motor).
> - **Still unverified on the physical unit:** Exact installed PCB revisions, mounting orientations, sensor axes, Qwiic cable lengths, battery cell/pack wiring, RLCD spacer revision (`V1` `13.50 mm` vs `V2` `14.10 mm`), and the exact vendor/SKU of the pressure board (owner noted `"MP BPM 3090"`, possibly a `BMP390` breakout).
> - **Mount-system ownership:** The separate accessory-mount design task owns the reusable pop-in accessory grid, per-board carriers, tolerance coupons, and cross-platform interface specification (comparing `16 mm` DUPLO-like vs `8 mm` compact pitches across Retro Mini and `ditherCam`). The split sleds in [`retro-mini-accessories-v0.1-layout.step`](outputs/retro-mini-accessories-v0.1-layout.step) are **reference/candidate clearance envelopes only**, not a competing production mount standard.

---

## Annotated CAD reference views (`mm`)

Generated deterministically from [`source/extract_board_geometry.py`](source/extract_board_geometry.py) → [`source/build_layout.py`](source/build_layout.py) (headless FreeCAD `1.1.1`) → [`source/render_layout.py`](source/render_layout.py) (headless Blender `5.1.1` + exact orthographic 3D-to-2D SVG projection).

![Top / rear floor plan — annotated](outputs/01-top-rear-plan-annotated.png)

![Open rear bay elevation (-Y view) — annotated](outputs/02-rear-elevation-annotated.png)

![Rear-right 3/4 oblique cutaway — annotated](outputs/03-oblique-cutaway-annotated.png)

Editable vector SVG overlays and raw studio renders: [`01-top-rear-plan-annotated.svg`](outputs/01-top-rear-plan-annotated.svg) ([raw PNG](outputs/01-top-rear-plan.png)), [`02-rear-elevation-annotated.svg`](outputs/02-rear-elevation-annotated.svg) ([raw PNG](outputs/02-rear-elevation.png)), [`03-oblique-cutaway-annotated.svg`](outputs/03-oblique-cutaway-annotated.svg) ([raw PNG](outputs/03-oblique-cutaway.png)).

---

## Candidate & reference board geometry (`mm`)

All dimensions below are extracted directly from official EAGLE `.brd` XML files via [`source/extract_board_geometry.py`](source/extract_board_geometry.py) (output in [`outputs/extracted-board-geometry.json`](outputs/extracted-board-geometry.json); provenance and retained licenses in [`sources.json`](sources.json) and [`licenses/`](licenses/)). Only intended mechanical mounting holes are extracted; signal headers (`JP1`, `J4`, `M1`), component locator holes (`JOY2`), and signal `<via>` elements are excluded.

| Role | Board / SKU | Status on unit | PCB outline (`mm`) | Intended mounting holes (`(x, y)` in board `mm`, drill) | Default 7-bit I2C | Key mechanical & electrical notes |
| --- | --- | --- | --- | --- | --- | --- |
| **Candidate IMU** | Adafruit `LSM6DS3TR-C` (`#4503`) | Candidate; SKU/rev/pose unverified | `25.40 × 17.78` (`R2.54` corners) | `2 × Ø2.50` plated (`U$1=(2.54, 15.24)`, `U$17=(22.86, 15.24)`, `20.32` pitch) | `0x6A` (`0x6B` via `AD0`) | Bottom corners have `JP1` `Ø1.016` signal pads (`y=1.27`), **not** mounting holes. OpenToy file `projects/orange-face/mechanical/lsm6ds3tr-c-4503.step` is an OpenToy-derived `CC-BY-SA-3.0` model, not an Adafruit vendor STEP. |
| **Candidate Haptic + LRA** | SparkFun Qwiic `DA7280` (`ROB-17590`) | Factory-attached motor confirmed; rev/pose unverified | `25.40 × 29.21` (milled slot `x=8.50..17.00`, `y=12.33..16.00`) | `3 × Ø3.048` unplated `<hole>` (`H4=(2.54, 2.54)`, `H2=(2.54, 22.86)`, `H1=(22.86, 22.86)`) | `0x4A` (fixed) | **No 4th hole** at `(22.86, 2.54)` (`J4` header). Factory-soldered Jinlong `G1040003D` Z-axis coin LRA (`Ø10.0 × 4.05 mm`, `f0=170 ± 5 Hz`, `≤ 0.5 kgf` max press, internal magnet) on `M1` tongue (`(12.70, 23.09)`). |
| **Unknown Pressure** | Owner note `"MP BPM 3090"` (`BMP390`?) | **Unknown SKU** (`#4816` hypothesis only) | Unknown (`#4816` hypothesis: `25.40 × 17.78`) | Unknown (`0` pins modeled; `#4816` hypothesis: `2 × Ø2.50`) | `0x77` (`0x76` via `SDO`) | Rendered strictly as a **`NOT-TO-SCALE` octagonal placeholder** in [`retro-mini-accessories-v0.1-layout.step`](outputs/retro-mini-accessories-v0.1-layout.step); metric collision claims omitted. Never seal or press top MEMS port. |
| **Left Deck Control (Ref)** | Adafruit Mini Gamepad (`#5743`) | Installed; `08` cover seating/button fault reported `2026-12-03` | `50.80 × 22.86` | `4 × Ø2.50` (`(2.54, 2.54)..(48.26, 20.32)`) | `0x50` | Addressed by the enlarged full-module cutout in [`modular-covers-v0.1`](../../modular-covers-v0.1/README.md). |
| **Right Deck Control (Ref)** | SparkFun Qwiic Joystick (`COM-15168`) | Installed; `Rz(+90°)` tray pose verified | `25.40 × 50.80` | `6 × Ø3.302` (`4` corner + `2` mid) | `0x20` | Mapped into `07` right tray by `(56 - y, 20 + x)` (`Rz(+90°)` + translate `(56, 20, -15.6)`); `0.0 mm³` overlap with `07` and `08`. |

---

## Comparison of mounting approaches

| Approach | Description | Pros | Cons / Risks | Status |
| --- | --- | --- | --- | --- |
| **1. Integrated fixed posts on a reprinted `07` base** | Modify `07` floor to add fixed board standoffs and through-hole pins directly on the unibody slab. | Zero carrier height overhead; rigid LRA coupling into base slab. | Forces immediate `130 × 128 × 107 mm` unibody reprint before unknown `"MP BPM 3090"` dimensions exist; locks hole pattern to single SKUs. | Not recommended now. |
| **2. Custom fixed-post split sleds on unchanged `07` floor** | Separate removable IMU, pressure, and haptic floor sleds retained to `07` rear upright edges or reversible adhesive, using board-specific hole pins. | Preserves `07` shell; isolates IMU island from LRA island; validates pin/shoulder clearances now. | Sled footprint is Retro-Mini-specific and cannot swap directly into `ditherCam` or other OpenToy shells. | Captured here as **non-production `v0.1` reference geometry**. |
| **3. Proposed (Integration-Gated): Shared pop-in grid insert + pinned per-board carriers** | Thin retrofit grid plate on unchanged `07` rear floor (plus optional integrated grid in a future base version) accepting small reusable carriers that pin boards through their actual mounting holes with snap/cap retainers. | Preserves existing `07` print; lets IMU, pressure, and haptic carriers swap across Retro Mini and `ditherCam`; isolates unknown pressure carrier until measured. | Requires printed coupon qualification (`16 mm` DUPLO-like vs `8 mm` pitch) and strict carrier-width budgeting (`90 mm` rear bay). | **Proposed direction** — grid/carrier spec owned by separate accessory-mount design task. |

---

## Measured unchanged-`07` rear-floor datum & keepouts (for mount-system integration)

All coordinates below are measured directly from unmodified [`Retro-Mini-Original-Unibody-Rounded.step`](../../reference/cad/Retro-Mini-Original-Unibody-Rounded.step) (`SHA-256` `710243468fe371c1...`) and canonical Waveshare `RLCD-4.2` V2 CAD (`SHA-256` `ab85e39730fd467f...`), exported in [`outputs/layout-clearance-report.json`](outputs/layout-clearance-report.json):

- **Shared case frame:** Millimeters (`mm`), **`+X_case` right**, **`+Y_case` rear**, **`+Z_case` vertical insertion lift** (`Z = 0.00 mm` desk bottom; **`Z = 4.20 mm` flat interior rear floor datum**; `0` existing floor holes).
- **Usable `Zone R` floor boundary:**
  - **Width (`X`):** `X ∈ [-45.00, +45.00] mm` between `07`'s rear uprights (`90.00 mm` wall-to-wall; **`89.0 mm` nominal clear width** with `0.5 mm` side margin). Uprights occupy `X ∈ [-55.0, -45.0]` and `[+45.0, +55.0] mm` for `Y ∈ [60.80, 131.00] mm`.
  - **Depth (`Y`):** `Y ∈ [89.10, 131.00] mm` aft of the lower screen crossbar (`41.90 mm` between uprights; **`32.0 mm` conservative carrier strip** leaving front/rear Qwiic cable bend margin before the `Y = 133.00 mm` rear base edge). Floor also continues forward under the `Z = 32.01 mm` crossbar (`Y ∈ [60.80, 89.10] mm`) for cable routing.
  - **Carrier width budget constraint:** **`3 × 32.0 mm = 96.0 mm > 90.0 mm` (`89.0 mm` clear).** Three `32 mm`-wide carriers **cannot** sit three-across in `Zone R`. Either use narrower single-axis carrier widths (`≤ 26–28 mm` per module with shared gap cells) or stagger one carrier forward/aft while preserving finger-removal and JST-SH plug-bend clearances.
- **Overhead & peripheral service keepouts (case `mm`):**
  - **`18650` battery holder + cell (`idx 843`):** `X ∈ [-43.50, +43.50]`, `Y ∈ [76.26, 99.98]`, **`Z ∈ [42.42, 68.29] mm`** (`38.22 mm` vertical clearance above `Z = 4.20 mm` floor; `31.56 mm` min 3D clearance to reference candidate boards).
  - **`2.54 mm` GPIO / I2C header (`idx 850`, `GPIO 13` SDA / `GPIO 14` SCL):** `X ∈ [-10.60, +10.40]`, `Y ∈ [89.32, 99.67]`, `Z ∈ [68.83, 78.16] mm` (`Z ≥ 61.44 mm` with `22 mm` jumper-plug allowance).
  - **Right-edge USB-C port (`idx 481/502`):** `X ∈ [+38.74, +46.27]`, `Y ∈ [88.21, 96.28]`, `Z ∈ [70.45, 80.28] mm` (`57.56 mm` above right haptic board).
  - **Right-edge microSD / TF socket (`idx 255`) & card corridor:** Socket at `X ∈ [+30.21, +45.22]`, `Y ∈ [96.75, 106.36]`, **`Z ∈ [85.25, 99.53] mm`** (`screen_local` `X ∈ [30.21, 45.22]`, `Y ∈ [56.60, 72.70]`, `Z ∈ [-9.70, -7.25] mm`). Card insertion/ejection travels outward along **`+X` (to the right)** above `07`'s `Z_scr = -12.68 mm` rail (`67.24 mm` clear of Zone R floor boards; preserved in both Zone R and [`modular-covers-v0.1`](../../modular-covers-v0.1/README.md)). Physical finger access remains pending printed check.

---

## Mechanical, thermal, acoustic/vibration & I2C integration notes

1. **Sled-to-own-board & underside electrical isolation:** Reference supports hold PCBs `2.50 mm` above the sled deck (`Z_pcb = 9.50 mm`) on shoulders surrounding only intended mounting holes (`Ø2.20 mm` pins in `#4503` `Ø2.50 mm` holes; `Ø2.74 mm` pins in `ROB-17590` `Ø3.048 mm` holes) plus a `1.10 mm` bare-edge ledge (`#4503`) and flat unpinned 4th-corner rest (`ROB-17590`). Automated boolean checks confirm **`0.000000 mm³` interference** against cut FR4 holes, top components, and underside PTH solder cones/jumpers (`JP1`, `J4`, `M1`, `SJ1/2`, `JP1–3`).
2. **Ventilation, heat & barometric exposure:** `07`'s open rear bay exposes `Zone R` directly to ambient room air while keeping the center pressure bay **`72.90 mm` away from the `ESP32-S3-WROOM-1` module (`idx 213`)** and `> 31.5 mm` below the `18650` holder, intended to reduce heat exposure; temperature/pressure drift remains unmeasured (`BMP390` temperature sensitivity requires free convective exchange and zero mechanical contact on the metal lid vent).
3. **IMU coordinate mapping (`#4503` candidate):**
   - From ST `LSM6DS3TR-C` datasheet (`DocID030071 Rev 3`, Fig. 1 p. 18, Fig. 15 p. 45, Fig. 17 p. 111) and `4503-lsm6ds3tr-c.brd` (`U1` `LGA-14L` at `(12.70, 8.89) mm`, `rot=R0`, Pin 1 top-left), silicon sense axes align with `#4503` PCB axes (`R_pcb_from_silicon = I_3`: `+X` right, `+Y` up, `+Z` out of top).
   - Under the reference `+90°` CCW Zone R left-island pose, **`candidate_R_case_from_pcb = [[0, -1, 0], [1, 0, 0], [0, 0, 1]]`** (`+X_pcb → +Y_case` rear, `+Y_pcb → -X_case` left, `+Z_pcb → +Z_case` up). **Do not treat this as an installed calibration** until physical SKU, mount pose, and live `+1g` / gyro sign checks are verified.
4. **Factory-attached `ROB-17590` LRA coupling vs IMU crosstalk:** Standard `ROB-17590` mounts its `G1040003D` `170 Hz` Z-axis coin LRA beyond an `8.50 × 3.67 mm` milled PCB slot (`M1`). The right reference sled supports the LRA tongue directly beneath the drum (`X = 33.2..42.4 mm`, clearing `M1` PTH solder tails at `X = 31.02 mm`) adjacent to `07`'s stiff `+X = 45.0 mm` upright while separating the IMU island by **`35.02 mm`** across a split floor gap. Firmware motion/tap detection should still gate or notch-filter `~170 Hz` windows during active haptic playback (note only; no firmware modified here).
5. **Logical `3.3V` I2C bus & pull-up budget (`GPIO 13` SDA / `GPIO 14` SCL):**
   - **Addresses:** RLCD onboard (`0x18` `ES8311`, `0x40` `ES7210`, `0x51` `PCF85063`, **`0x70` `SHTC3` — conflicts with default `0x70` `PCA9548A` mux**), deck controls (`0x50` `#5743`, `0x20` `COM-15168`), and candidate accessories (`0x6A` `#4503`, `0x4A` `ROB-17590`, `0x77` `BMP390`) have **zero 7-bit address collisions** without a mux.
   - **Pull-ups:** Parallel breakouts (`2.2 kΩ` on `COM-15168` `JP7`, `4.7 kΩ` on `ROB-17590` `JP3`, `10 kΩ` on `#5743`/`#4503`/hypothesis `#4816`, plus RLCD onboard pull-ups) lower combined `R_eq` below `~1 kΩ` (`> 3.3 mA` sink at `3.3 V`). Verify waveform rise/low-level margin on hardware and open `ROB-17590` `JP3` (`I2C_PU`) or `COM-15168` `JP7` if sink current is excessive. Keep total Qwiic daisy-chain length compact (`100–200 mm` segments per [`hardware/CABLES.md`](../../../../../hardware/CABLES.md)).

---

## Explicit digital limitations & staged verification roadmap

- **Simplified CAD scope:** Component packages on `#4503`, `ROB-17590`, and `COM-15168` are simplified bounding solids from EAGLE/datasheet dimensions; JST-SH/USB-C/GPIO/microSD service blocks are assumed clearance envelopes; direct RLCD solid checks cover `19` structural/connector/battery/port solids (out of `854` total STEP solids).
- **Stage 1 — Hardware owner ID handoff (pending):** Confirm `I2C` scan addresses + exact pressure board marking/dimensions/holes, IMU & haptic board revisions, RLCD `V1`/`V2` spacer height, and `18650`/cable routing.
- **Stage 2 — Reusable mount-system coupon & carrier design (separate accessory-mount design task):** Consume [`extracted-board-geometry.json`](outputs/extracted-board-geometry.json) and [`layout-clearance-report.json`](outputs/layout-clearance-report.json) to qualify `16 mm` vs `8 mm` pop-in grid coupons and printable per-board carriers across Retro Mini and `ditherCam`.
- **Stage 3 — Physical fit & live acceptance:** Print qualified retrofit insert + carriers, verify microSD/USB-C/battery access, check `3.3 V` I2C pull-up margin, calibrate installed IMU axes, and measure LRA-to-IMU vibration coupling during haptics.
