# OpenToy ModMount v0.1 — Mechanical Interface Specification

- **Compatibility version:** `opentoy-modmount-v0.1` (`2026-12-03` — mating geometry retained unchanged across `v0.1` `R1` and [`revisions/v0.2/`](revisions/v0.2/README.md) `R2` physically identified parts)
- **Verification & release status:**
  - **CAD, mesh topology, interference & dual-printer (`Snapmaker U1` + `Bambu Lab A1 mini`) CLI slicing:** **PASS** ([`revisions/v0.2/verification/geometry-verification.json`](revisions/v0.2/verification/geometry-verification.json), [`slicer-verification.json`](revisions/v0.2/verification/slicer-verification.json), [`text-legibility-and-toolpaths.json`](revisions/v0.2/verification/text-legibility-and-toolpaths.json); archived `v0.1` reports in [`verification/`](verification/)).
  - **Released for first physical print:** **Stage 1 `R2` tolerance & comparator coupon set** ([`revisions/v0.2/print/first-print-coupons-v02.3mf`](revisions/v0.2/print/first-print-coupons-v02.3mf) + interactive [`/modmount/`](https://yury-g.github.io/OpenToy-Coursework/modmount/) workbench).
  - **Unproven pending physical PLA print & hardware check:** Physical clutch/detent force, visual surface legibility of `R2` codes, reseat yaw play, PLA cycling/dwell creep, **retrofit attachment to existing printed cases** (`0` floor holes in Retro Mini `07` — loose `RMS R2` tray is **not** retained), and physical accessory breakout outlines/revisions (`Suite 0.2.9` in [`ACCESSORIES.md`](../../waveshare-rlcd-4.2/docs/ACCESSORIES.md) detected `0x6A` IMU, `0x77` `BMP390` `0x60`, `0x4A` `DA7280` `0xBA`; chip IDs do **not** identify breakout vendor, holes, or vent).
- **Selection authority:** Designer engineering choice following source comparison ([`COMPARISON.md`](COMPARISON.md)) and December 3 Retro Mini / ditherCam CAD handoffs — not a purported owner interface selection. An actual MIT `cfinke/LEGO.scad` DUPLO-style `2 × 2` comparator pair is built alongside `ModMount v0.1` so tactile preference is evaluated physically.

---

## 1. Coordinate Frames, Grid Pitch, and Case Transforms

All dimensions are in **millimeters (`mm`)** in right-handed Cartesian coordinates.

### A. Canonical Bay / Carrier Frame `(X_bay, Y_bay, Z_bay)`

- **Origin `(0, 0, 0)`:** Center of a `3 × 3` boss array on the **substrate datum plane `Z_bay = 0.00 mm`** (top flat floor between grid bosses).
- **Axes:**
  - `+X_bay`: Right (`±X_bay` = side V-keeper lugs at `|X_bay| ∈ [12.00, 14.20] mm` and replaceable `LockClip` free-tip pinch paddles at `|X_bay| ≤ 14.61 mm`).
  - `+Y_bay`: **North / Keyed Reference (`N ▲`)** (`LockClip` slides into the carrier slot from `+Y_bay` when unmounted; Qwiic/STEMMA QT cable corridors exit along `+Y_bay` and `-Y_bay`, orthogonal to the `±X_bay` pinch paddles).
  - `+Z_bay`: **Insertion / Unlatch Normal** (`-Z_bay` = straight push-in snap seating; `+Z_bay` = lift after pinching `±X_bay` paddles inward).
- **Grid pitches:**
  - **Minor grid pitch (`P_minor`):** `8.00 mm` (placement & occupancy subdivision).
  - **Major grid repeat (`P_major`):** `16.00 mm` (`2 × P_minor`; the 4 corner locating seats lie on `(±8.00, ±8.00) mm`, matching the `16.00 mm` DUPLO center spacing while halving step overhang).

### B. Case-Specific Substrate Transforms & Validated Extraction Routes

| Pilot Case | Substrate Site & Attachment Gate | Rigid Transform `(X_bay, Y_bay, Z_bay) → Case / Print Space` | Substrate Print Pose & Sampled Removal Route |
| --- | --- | --- | --- |
| **Retro Mini** (`07_unibody` ref) | Rear interior floor `Z_case = 4.20 mm` (`X_case ∈ [-44.5, +44.5]`, `Y_case ∈ [68.0, 128.0] mm`). Staggered 3-bay layout: **Slot L** `(-24.0, 112.0)`, **Slot R** `(+24.0, 112.0)`, **Slot C** `(0.0, 80.0)`.<br>*Attachment gate:* Integrated variant puts `Z_bay = 0` at `Z_case = 4.20 mm`; standalone `2.20 mm` test slab puts `Z_bay = 0` at `Z_case = 6.40 mm` (`07_unibody` has `0` floor holes, so drop-in tray retention in an existing case remains gated on qualified attachment points). | `X_case = X_slot + X_bay`<br>`Y_case = Y_slot + Y_bay`<br>`Z_case = Z_datum + Z_bay`<br>(`Z_datum = 6.40 mm` checked as worst-height test slab; `4.20 mm` if integrated). | **Horizontal** (`+Z_bay = +Z_print`, `Supports OFF`, `0.0 mm` support/bridge/overhang in U1 slice).<br>**Two-leg pinched route (`1.0 mm` sampled + OCCT swept boxes):** Pinch paddles `1.40 mm/side` → lift `dz = 0 → 16.0 mm` (`Z_datum = 22.40 mm`; Slot C blank top `30.20 mm < 32.01 mm` crossbar) → slide rearward `+Y_case → 150.0 mm` out open back (`1.50 mm` above seated `20.90 mm` haptic LRA). |
| **ditherCam** (`Camera.scad` ref) | Right Rear Foot-Sole Bay (`X_use ∈ [+18.5, +49.1]`, `Y_use ∈ [30.5, 58.0]`, interior sole face `Z_use = 2.40 mm`), centered at `(X_slot, Y_slot) = (+33.0, 45.5) mm` (`0.00 mm³` overlap with sole gusset ribs, RLCD `18650`, and `181`-pose pod sweep). | **Tabletop Use Frame:**<br>`X_use = 33.0 + X_bay`<br>`Y_use = 45.5 + Y_bay`<br>`Z_use = 2.40 + Z_bay`<br>**`Camera.scad` Print Frame (`X_p = X_u, Y_p = 104.5 - Z_u, Z_p = Y_u`):**<br>`X_print = 33.0 + X_bay`<br>`Y_print = 102.10 - Z_bay`<br>`Z_print = 45.5 + Y_bay` | **Vertical sole wall** (`+Z_bay = -Y_print`, `+Y_bay = +Z_print` UP, **Supports OFF**; `0.0 mm` support/bridge/overhang in U1 slice).<br>**Pinched route (`1.0 mm` sampled):** Pinch `1.40 mm/side` → lift straight `+Z_use` (`dz = 0 → 35.0 mm`) into `71.6 mm` open rear bay; connect Qwiic to **rear `+Y_bay` port only** when `18650` cell is installed. |

---

## 2. Mating Datum Geometry & Unambiguous Clearance Definitions

1. **Directional `45°` North-Keyed Boss (`Substrate`):**
   - Repeated at `8.00 mm` centers `(i · 8.00, j · 8.00) mm`, height `H_boss = 1.80 mm` above `Z_bay = 0.00 mm`.
   - Base 5-gon at `Z_bay = 0.00 mm`: symmetric width `X ∈ [-2.60, +2.60] mm` (`5.20 mm`), South flat `Y = -2.40 mm`, side shoulders to `Y = +0.90 mm`, tapering at `45°` in XY to a **North key vertex at `(0.00, +3.50) mm`**.
   - Every lateral wall drafts inward at **exact `45.0°`** (`1.80 mm` horizontal inset over `1.80 mm` rise; `1.60 mm` top plateau width), keeping overhangs `≤ 45°` in both horizontal (`+Z_bay` up) and vertical (`+Y_bay` up) print orientations.
2. **Reduced-Contact 4-Corner Tapered Carrier Foot:**
   - Only the **4 outer corner sockets at `(±8.00, ±8.00) mm`** (`16.00 mm` span) use the close-fitting `c_per_side_mm` offset (`socket roof Z_bay = 2.15 mm` with `0.35 mm` bottom elephant-foot chamfer); the 5 interior/edge bosses at `(0, 0)`, `(±8, 0)`, `(0, ±8)` sit inside **`0.75 mm` per-side non-contact relief sockets** (`roof Z_bay = 2.30 mm`).
   - **Scope note (not a true kinematic coupling):** Four corner sockets reduce 9-boss FDM over-constraint but still form a finite-clearance planar fit rather than an exact-constraint kinematic coupling. Geometric worst-case planar yaw play before tapered seating is `±arctan(c_per_side_mm / 8.00 mm)` (`±0.86°` at `T1`, `±1.43°` at `T2`, `±2.00°` at `T3`); actual reseat repeatability must be measured on printed coupons.
   - **Orientation Poka-Yoke (`90° / 180° / 270°` Rejection):** Rotating any foot `90°`, `180°`, or `270°` produces **`1.96–7.57 mm³` hard interference** at `Z_bay = 0` (`geometry-verification.json`), holding the carrier proud of the V-grooves. Outer carrier corners are rounded (`R = 2.00 mm`) outside all mating datums.
3. **Clearance Parameter Definition (`c_per_side_mm` vs `c_diametral_mm`):**
   - **`c_per_side_mm` (planar / normal offset per mating wall):** Outward offset applied to each of the 5 walls of the 4 corner female sockets relative to the nominal male boss (`c_diametral_mm = 2 × c_per_side_mm` total across opposing `-X/+X` or `-Y/+Y` walls).

| Variant ID | `v0.1` Label | `v0.2` (`R2`) Code | `c_per_side_mm` (per wall) | `c_diametral_mm` (across pair) | Geometric Max Yaw Bound | Intended Coupon Role |
| --- | --- | --- | --- | --- | --- | --- |
| **`T1`** | `T1 0.12` | **`FT1 R2`** (`0.12`) | **`0.12 mm`** | **`0.24 mm`** | `±0.86°` | Tight fit bound |
| **`T2`** *(default)* | `T2 0.20` | **`FT2 R2`** (`0.20`) | **`0.20 mm`** | **`0.40 mm`** | `±1.43°` | Nominal standard-PLA target (`0.4 mm` nozzle) |
| **`T3`** | `T3 0.28` | **`FT3 R2`** (`0.28`) | **`0.28 mm`** | **`0.56 mm`** | `±2.00°` | Loose / high-flow PLA slip-fit bound |

---

## 3. Replaceable Retention Clip (`ModMount LockClip`) — V-Detent Mechanics & PLA Limits

- **Zero magnets:** Non-magnetic retention avoids biasing the `ROB-17590` `G1040003D` permanent-magnet LRA or attracting debris near batteries.
- **Substrate `±X_bay` Keeper Lugs:** Located at `|X_bay| ∈ [12.00, 14.20] mm`, centered at `Y_bay = -1.80 mm` (`top flat Y ∈ [-3.80, +0.20] mm`, `45°` Y-end ramps to `[-8.45, +4.85] mm` at `Z_bay = 0`, total height `rail_h = 4.65 mm`). Each inner face (`|X_bay| = 12.00 mm`) carries an inward-facing **`45°` V-detent groove** (`0.70 mm` deep, apex at `|X_bay| = 12.70 mm, Z_bay = 3.50 mm`, spanning `Z_bay ∈ [2.80, 4.20] mm`, with `0.35 mm` top `45°` lead-in).
- **Replaceable `ModMount LockClip` (`print/modmount_clip.stl`):**
  - Printed **flat on the bed** (`Z = 0..2.10 mm`, `10` layers, `0.50 g` PLA) so perimeter extrusions run continuously along both cantilevers.
  - Slides into the carrier base (`Z_bay ∈ [2.30, 4.75] mm` + `45°` self-supporting gable roof under the solid `Z_bay = 6.20 mm` carrier deck) from **`+Y_bay` (`North`)** when unmounted. Two central tongue nibs at `(±2.12, +3.50) mm` engage carrier keeper dimples inside the bounded `captive_tongue_detent_zone` (`|X| ≤ 2.90, Y ∈ [2.50, 4.50], Z ∈ [2.40, 4.60] mm`, verified overlap `0.3585 mm³`, **`0.0000 mm³` unintended collision everywhere else**).
  - **Spring-detent characterization (NOT a zero-angle deadbolt):**
    - Because both the V-groove roof and hook top bevel slope at `45°` for supportless printing, upward/inverted `+Z_bay` pull acts against a **`45°` twin-beam spring detent** (`0.50 mm/side` radial hook engagement at `|X_hook| = 12.50 mm`; unpinched `+0.80 mm` lift produces `0.9973 mm³` detent interference). Under heavy upward pull or shock, a `45°` V-detent can cam inward rather than deadbolting; inverted hold under real `15–25 g` module weight and `170 Hz` LRA vibration must be verified physically with dummy masses first ([`ACCEPTANCE.md`](ACCEPTANCE.md)).
    - **Reconciled Euler-Bernoulli strokes & analytical strains (`Y_root = +9.00 mm`, `t = 1.30 mm`, `b = 2.10 mm`):**
      - Hook at `Y = -1.80 mm` (`L_hook = 10.80 mm` from root); free-tip pinch paddle center at `Y = -9.10 mm` (`L_paddle = 18.10 mm` from root; deflection ratio `w_hook / w_paddle = u²(3 - u)/2 = 0.428` at `u = 10.80 / 18.10 = 0.597`).
      - **Upright seated rest (`w_paddle = 0.00 mm`):** `0.0000 mm³` contact between clip and substrate (`nominally unloaded at upright rest`; note that inverted hanging or dimensional tolerances still load the PLA arms, so zero nominal preload does not eliminate load-induced creep).
      - **Snap-in seating (`0.50 mm` direct inward camming at hook):** analytical outer-fiber strain `ε_seat = 3 · t · 0.50 / (2 · 10.80²) = 0.84%`.
      - **Nominal pinch release (`w_paddle = 1.40 mm/side` inward squeeze):** retracts hooks by **`0.60 mm/side`** to `|X_hook| = 11.90 mm < 12.00 mm` rail face (`0.0000 mm³` rail intersection across `dz = 0..16 mm`), `ε_release = 3 · t · 1.40 / (2 · 18.10²) = 0.83%`.
      - **Integral over-travel stop (`|X_wall| = 7.40 mm` inside carrier slot):** south arm tip contacts the inner wall at **`w_paddle = 1.84 mm/side`** (`w_hook = 0.79 mm/side`, `ε_stop = 1.10%`; verified `0.0000 mm³` at `1.78 mm` and `1.0488 mm³` wall stop contact at `2.00 mm`). Analytical strain estimates are design bounds, **not** ordinary-PLA fatigue certification ([Prusa PLA guide](https://help.prusa3d.com/article/pla_2062)).

---

## 4. Ceiling-Rounded `8.0 mm` Grid Occupancy vs. Service Envelopes

Every item's physical mounting occupancy rounds **up** (`ceil(extent_mm / 8.0)`) to whole `8.00 mm` minor cells, including substrate keeper rails (`28.40 mm` wide) and `LockClip` pinch paddles (`29.22 mm` wide):

| Part / Assembly | Foot Interface | Exact Outer Extents w/ Clip or Rails (`W_X × D_Y × H_Z mm`) | Rounded Mounting Occupancy (`8 mm` minor cells) | Additional Reserved Service Volume (Plugs, Bends & Pinch Fingers) | PCB Retention & Clearances |
| --- | --- | --- | --- | --- | --- |
| **Single Substrate Bay** *(bosses + `±X` rails)* | `3 × 3` bosses | `28.40 × 21.90 × 4.65 mm` above `Z_bay = 0` (`+2.20 mm` slab) | **`4 × 3` cells** (`32 × 24 mm`) | `≥ 4.5 mm` finger pinch access outside `|X_bay| = 14.61 mm` at `Y_bay ∈ [-11.5, -6.8] mm`. | Directional `45°` North-keyed bosses + `±X` V-detent lugs. |
| **`carrier_imu_4503`** *(Candidate Adafruit `#4503`)* | `3 × 3` foot | **`29.22 × 29.20 × 11.55 mm`** (`13.40 mm` w/ JST-SH; tray `23.60 × 29.20 mm`) | **`4 × 4` cells** (`32 × 32 mm`) | `+1` cell (`8.0 mm`) at `+Y_bay` and `-Y_bay` → **`4 × 6` cells (`32 × 48 mm`)** w/ dual `JST-SH` plugs (`6.2 × 8.0 × 3.2 mm`); two-leg lift `dz = 16 mm`. | `+90°` CCW pose; bare-FR4 `+X_bay` (`y_pcb = 0..0.80 mm`) tuck lip + `2× M2 × 4 mm` blind screws (`Ø1.85 mm` pilot in `Ø4.60 mm` standoffs at `Ø2.50 mm` holes), `2.60 mm` underside air gap (`0.00 mm³` PTH/jumper hit). |
| **`carrier_haptic_rob17590`** *(Candidate SparkFun `ROB-17590` + `G1040003D` LRA)* | `3 × 3` foot | **`31.40 × 28.80 × 10.50 mm`** (`14.50 mm` w/ `4.05 mm` LRA) | **`4 × 4` cells** (`32 × 32 mm`) | `+1` cell (`8.0 mm`) at `+Y_bay` and `-Y_bay` → **`4 × 6` cells (`32 × 48 mm`)** w/ dual plugs (`+Y_bay` rear port only on `ditherCam` w/ `18650`). | `-90°` CW pose; `3× M2.5 × 4 mm` blind screws (`Ø2.30 mm` pilot at `Ø3.048 mm` holes `H1/H2/H4`) + flat 4th-corner pad, `2.60 mm` underside recess clearing `M1` PTH solder joints & `8.50 × 3.67 mm` isolation slot; **zero LRA motor can contact**. |
| **`carrier_pressure_blank_open`** *(Unknown `"BMP3090"` reservation)* | `3 × 3` foot | **`29.22 × 23.60 × 7.80 mm`** w/ clip paddles (frame `23.60 × 23.60 mm`) | **`4 × 3` cells** (`32 × 24 mm`) | `+1` cell (`8.0 mm`) at `±Y_bay` reserved for future Qwiic plug; barometric vent & thermal isolation **unproven pending SKU ID**. | Open-top frame embossed **`PRESS ID? / BLANK ▲`** with **zero standoffs or holes** (no `#4816` fit claim). |

---

## 5. Candidate IMU Axis Chain (`#4503` Footprint & Silkscreen Verification)

Verified directly in mirrored [`hardware/qwiic-oled/source/4503-lsm6ds3tr-c.brd`](../../../hardware/qwiic-oled/source/4503-lsm6ds3tr-c.brd) (`SHA-256: 7a51838f...`, commit `9bf02b72`):
- **Footprint pad correspondence (`U1` `<package name="LGA-14L">` at `(12.70, 8.89) mm`, `rot = R0`):** `smd 1..4` run down `-X_pkg` (`x = -1.1625`, `y = +0.75 → -0.75`), `smd 5..7` along `-Y_pkg` (`y = -0.9125`, `x = -0.50 → +0.50`), `smd 8..11` up `+X_pkg` (`x = +1.1625`, `y = -0.75 → +0.75`), `smd 12..14` along `+Y_pkg` (`y = +0.9125`, `x = +0.50 → -0.50`), placing Pin 1 top-left (`(-1.1625, +0.75) mm`) in standard CCW top view.
- **Layer-21 silkscreen axis legend on `#4503` PCB:** Arrow polygon tips at `(8.894, 11.81) mm` (`+X_pcb` right, labeled `X`) and `(6.473, 14.225) mm` (`+Y_pcb` up, labeled `Y`) with circle/dot at `(6.481, 11.81) mm` (`+Z_pcb` out of top, labeled `Z`) match [ST LSM6DS3TR-C datasheet, DocID030071 Rev 3, Figure 4](https://www.st.com/resource/en/datasheet/lsm6ds3tr-c.pdf) → **`R_pcb_from_si = I_3`**.
- **Carrier (`+90°` CCW about `+Z_bay`) & Pilot Case Nominal Axes:**
  - **Carrier:** `+X_si → +Y_bay` (`North ▲`), `+Y_si → -X_bay` (`Left`), `+Z_si → +Z_bay` (`Up`).
  - **Retro Mini (`Slot L`):** `+X_si → +Y_case` (`Rear`), `+Y_si → -X_case` (`Left`), `+Z_si → +Z_case` (`Up`).
  - **ditherCam (`Right Rear Sole`, Use Pose):** `+X_si → +Y_use` (`Rear`), `+Y_si → -X_use` (`Left`), `+Z_si → +Z_use` (`Up`).
  - **Gate:** Physical IMU SKU, PCB revision, firmware sign mapping, and live `1g`/gyro checks remain unverified on hardware.

---

## 6. Per-Board MicroSD & Connector Keepout Matrix

Per [`docs/LOCAL-STORAGE.md`](../../../docs/LOCAL-STORAGE.md), each physical MicroSD socket is tracked individually without assuming shared storage across boards:

| Case | Controller Side & Specific Socket | Case / Print Coordinates | Service Route & Modular Mount Clearance | Qualification Status |
| --- | --- | --- | --- | --- |
| **Retro Mini** | **RLCD controller:** `Waveshare ESP32-S3-RLCD-4.2` right-edge TF socket (`SD1`, STEP `idx 255`) | Socket: `X ∈ [30.21, 45.22]`, `Y ∈ [96.75, 106.36]`, `Z ∈ [85.25, 99.53] mm`.<br>Card+finger corridor: `X ∈ [30.2, 68.0]`, `Y ∈ [94.21, 109.08]`, `Z ∈ [82.11, 101.66] mm`. | Inserts/ejects along `+X_case` above `X = +45.0 mm` rail. Both seated (`Z ≤ 20.9 mm`) and lifted (`Z ≤ 36.9 mm`) `Slot R` carriers stay **`> 45 mm` below** the card+finger corridor (`0.00 mm³` overlap). | CAD envelope checked (`19/854` RLCD solids); physical V1/V2 spacer & push-push stroke unmeasured. |
| **ditherCam** | **RLCD controller (`body`):** `Waveshare ESP32-S3-RLCD-4.2` (`SD1`) | Print pose: `X_p ∈ [31.81, 46.82]`, `Y_p ∈ [35.80, 51.90]`, `Z_p ∈ [9.45, 11.40] mm` (`Z_use ∈ [52.60, 68.70] mm`, `Y_use ∈ [9.45, 11.40] mm`). | Accessed via `body` `+X` side aperture (`Z_use ∈ [30.5, 72.0] mm`). Seated rear-sole carrier (`Z_use ≤ 16.9 mm`, `Y_use ∈ [31.1, 60.0] mm`) sits **`> 13.6 mm` below** the aperture lip and **`> 19 mm` aft** of `SD1` (`0.00 mm³` overlap). | CAD pocket/aperture checked; physical finger pinch with rear Qwiic harness unmeasured. |
| **ditherCam** | **Camera XIAO side (`pod`, Socket A):** `Seeed XIAO ESP32-S3 Sense` daughterboard MicroSD | Print pose: `-X_p` left side of `pod` (`Y_p ∈ [-40.8, -23.8]`, `Z_p ∈ [11.6, 36.4] mm`). | Accessed via `pod` Left (`-X_e`) portal. The `181` sampled pod poses have `0.00 mm³` overlap with the seated mount. Separation is primarily along `Y_print`; this does not establish card travel or finger clearance. | Community/linked Sense CAD; exact socket push/pull travel & finger access **unresolved**. |
| **ditherCam** | **Camera XIAO side (`pod`, Socket B):** `Seeed XIAO Expansion Base v1.0` underside MicroSD (`J3`, wired to same XIAO stack in `pod`, separate from RLCD MCU) | Print pose: `+X_p` right side of `pod` (`x_e ∈ [42.8, 57.8]`, protruding card to `60.2 mm`). | Accessed via `pod` Right (`+X_e`) portal after top-down stack seating. Rear-sole mount does not enter `pod` or its `0..180°` sweep (`0.00 mm³` overlap); keep any rear Grove/Qwiic loop clear of `+X_e` portal. | Vendor `.brd` unredistributed; exact card ejection finger envelope **unresolved**. |
