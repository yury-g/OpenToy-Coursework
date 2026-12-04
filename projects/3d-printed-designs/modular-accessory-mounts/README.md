# Modular accessory mounts (`ModMount v0.2` · `R2` Parts) — Retro Mini + ditherCam

[Choose a pipeline stage: source → checks → slices → print → viewer → physical results](PIPELINE.md)

[3D printed designs](../README.md) · [**Interactive `/modmount/` Fit Dashboard**](https://yury-g.github.io/OpenToy-Coursework/modmount/) ([offline source](viewer/index.html)) · [**v0.2 (`R2`) Release & Dual-Printer Plates**](revisions/v0.2/README.md) · [Part-ID Manifest](revisions/v0.2/part-ids.json) · [Retro Mini](../retro-mini/README.md) · [ditherCam](../ditherCam/README.md) · [RLCD 4.2](../../waveshare-rlcd-4.2/README.md) · [Interface spec](SPEC.md) · [Comparison](COMPARISON.md) · [Acceptance sheet](ACCEPTANCE.md) · [Roadmap](../../../docs/ROADMAP.md#december-3--modular-mounts-retro-mini--dithercam)

Interchangeable snap-in carriers (`opentoy-modmount-v0.1` mating interface) keep wired I2C breakouts on a repeatable **`8.0 mm` minor / `16.0 mm` major grid** across **Retro Mini** and **ditherCam**, separating board standoffs and `±Y` Qwiic cable corridors from a flat-printed, replaceable `±X` pinch-release `V`-detent clip.

> [!IMPORTANT]
> **Current release & verification boundary (`2026-12-03`):**
> - **Current recommended print set (`v0.2` · part revision `R2`):** [`revisions/v0.2/`](revisions/v0.2/README.md) adds deterministic monoline block-stroke physical IDs (`SUB R2`, `FT1..3 R2`, `CLP R2`, `DB2 R2`, `DP2 R2`, `RMS R2`, `DCS R2`, `IMU R2`, `HAP R2`, `BLK R2`) and neutral `.3mf` plates sized for **both Bambu Lab A1 mini (`180 × 180 mm`) and Snapmaker U1 (`270 × 270 mm`)**, retaining identical **`opentoy-modmount-v0.1`** mating geometry.
> - **Interactive Three.js workbench:** [`/modmount/`](https://yury-g.github.io/OpenToy-Coursework/modmount/) ([`viewer/`](viewer/index.html)) inspects the exact `R2` print STLs, animates source-backed insertion / `1.40 mm/side` pinch release / removal routes, separates **Designed CAD State** from **Observed Physical Result** (`Not tested` default), and exports per-specimen JSON bench logs locally.
> - **Offline CAD, mesh & dual-slicer checks:** **PASS** ([`revisions/v0.2/verification/geometry-verification.json`](revisions/v0.2/verification/geometry-verification.json), [`slicer-verification.json`](revisions/v0.2/verification/slicer-verification.json), [`text-legibility-and-toolpaths.json`](revisions/v0.2/verification/text-legibility-and-toolpaths.json)).
> - **Unproven on physical hardware:** Printed PLA clutch/detent force, visual surface legibility of `R2` markings, `45°` V-detent cam-out resistance, `25`/`100`-cycle & `24 h` dwell behavior, **Retro Mini `07` floor attachment** (`0` floor holes in `07` — loose `RMS R2` tray is **not** retained), and physical breakout outlines/revisions (`Suite 0.2.9` I2C register IDs in [`ACCESSORIES.md`](../../waveshare-rlcd-4.2/docs/ACCESSORIES.md) confirm `0x6A` IMU, `0x77` `BMP390` `0x60`, and `0x4A` `DA7280` `0xBA`, which do **not** identify breakout PCB outline, holes, or barometric vent).
> - **Archived `v0.1` (`R1`) release:** Preserved byte-for-byte in root [`cad/`](cad/), [`print/`](print/), and [`verification/`](verification/) (`U1`-centered plates; prior parts do **not** carry `R2` codes).

---

## Visual overview (`v0.2` · `R2` physically identified parts)

| Stage 1 (`R2`) — First-print coupons & comparator | Stage 3 (`R2`) — Candidate carriers & open blank |
| --- | --- |
| ![Stage 1 v0.2 R2 tolerance coupons, replaceable CLP R2 LockClip, and MIT LEGO.scad DUPLO 2x2 comparator](revisions/v0.2/images/01-first-print-coupons-v02.png) | ![Exploded and seated v0.2 R2 candidate #4503 IMU carrier, open pressure blank, and ROB-17590 haptic carrier](revisions/v0.2/images/02-carriers-exploded-and-seated-v02.png) |
| **Stage 2A (`R2`) — Retro Mini `RMS R2` section & two-leg removal** | **Stage 2B (`R2`) — ditherCam vertical-print `DCS R2` sole** |
| ![Retro Mini RMS R2 staggered floor section, Z=32.01 mm crossbar, and Slot C two-leg pinched removal path](revisions/v0.2/images/03-retromini-staggered-and-removal-v02.png) | ![ditherCam vertical-print DCS R2 rear-sole section coupon and full tabletop keepout view](revisions/v0.2/images/04-dithercam-vertical-sole-and-keepouts-v02.png) |

*Blender `5.1.1` CAD simulations (`1 BU = 1 m`, STL `× 0.001 mm`) of exact `v0.2` (`R2`) print STLs — not photographs of printed parts or live hardware.*

---

## 1. Print first — Stage 1 `R2` mating & comparator coupons (`A1 mini` + `Snapmaker U1`)

Print Stage 1 before printing case sections or board carriers, then walk through Steps `1–5` in [`/modmount/`](https://yury-g.github.io/OpenToy-Coursework/modmount/) or [`ACCEPTANCE.md`](ACCEPTANCE.md).

- **Target setup:** Snapmaker U1 (`270 × 270 mm`) **or** Bambu Lab A1 mini (`180 × 180 mm`) · `0.4 mm` nozzle · ordinary PLA · `0.20 mm` first & normal layers · `4` wall loops · `20%` infill · **Supports OFF** · **Raft OFF** · **Brim OFF**.
- **Combined `v0.2` (`R2`) plate (recommended, credential-free Open3MF):** [`revisions/v0.2/print/first-print-coupons-v02.3mf`](revisions/v0.2/print/first-print-coupons-v02.3mf?raw=true) (`9` objects inside `[22..150] × [22..148] mm` · `51` layers · **U1:** `19.00 g` / `52m 49s` · **A1 mini:** `19.78 g` / `52m 51s` · `0.0 mm` support/brim).

| Molded Code | `v0.2` (`R2`) STL | Qty | Extents (`W × D × H mm`) | Purpose |
| --- | --- | --- | --- | --- |
| **`SUB R2`** | [`revisions/v0.2/print/coupon_substrate_3x3.stl`](revisions/v0.2/print/coupon_substrate_3x3.stl?raw=true) | `1` | `32.0 × 32.0 × 6.85` | Common `3 × 3` counterpart (`N ▲` directional bosses + `±X` `45°` V-detent rails) |
| **`FT1 R2`** | [`revisions/v0.2/print/coupon_foot_T1_tight.stl`](revisions/v0.2/print/coupon_foot_T1_tight.stl?raw=true) | `1` | `23.6 × 23.6 × 6.80` | Tight mating foot (`c_per_side = 0.12 mm` · `0.24 mm` diametral) |
| **`FT2 R2`** | [`revisions/v0.2/print/coupon_foot_T2_nominal.stl`](revisions/v0.2/print/coupon_foot_T2_nominal.stl?raw=true) | `1` | `23.6 × 23.6 × 6.80` | **Default** nominal mating foot (`c_per_side = 0.20 mm` · `0.40 mm` diametral) |
| **`FT3 R2`** | [`revisions/v0.2/print/coupon_foot_T3_loose.stl`](revisions/v0.2/print/coupon_foot_T3_loose.stl?raw=true) | `1` | `23.6 × 23.6 × 6.80` | Loose mating foot (`c_per_side = 0.28 mm` · `0.56 mm` diametral) |
| **`CLP R2`** | [`revisions/v0.2/print/modmount_clip.stl`](revisions/v0.2/print/modmount_clip.stl?raw=true) | `3` | `29.22 × 22.65 × 2.50` | Flat-printed replaceable `V`-detent clip (`+0.40 mm` ID on rigid spine; label copies `Clip #1..#3` in dashboard) |
| **`DB2 R2`** | [`revisions/v0.2/print/duplo_comparator_base_2x2.stl`](revisions/v0.2/print/duplo_comparator_base_2x2.stl?raw=true) | `1` | `31.8 × 31.8 × 7.10` | MIT [`cfinke/LEGO.scad`](https://github.com/cfinke/LEGO.scad/tree/d717ca8e29dbb62f271bf351b35179060eaa744e) `brand="duplo"` `2 × 2` comparator base (`0.40 mm` underside recess, whole mating deck and studs untouched) |
| **`DP2 R2`** | [`revisions/v0.2/print/duplo_comparator_plate_2x2.stl`](revisions/v0.2/print/duplo_comparator_plate_2x2.stl?raw=true) | `1` | `31.8 × 31.8 × 10.20` | MIT `LEGO.scad` `height=1/2` comparator plate (`12.20 mm` mated stack before roof ID vs `8.40 mm` `ModMount`) |

---

## 2. Stage 2 case-derived sections & Stage 3 candidate carriers (`R2`)

Print after qualifying Stage 1. Both case sections share the identical `opentoy-modmount-v0.1` bay so every carrier swaps directly between them:

- **Stage 2 plate:** [`revisions/v0.2/print/case-section-coupons-v02.3mf`](revisions/v0.2/print/case-section-coupons-v02.3mf?raw=true) (`138` layers · **U1:** `16.05 g` / `33m 06s` · **A1 mini:** `16.60 g` / `37m 35s` · `0.0 mm` support/overhang):
  - **`RMS R2`** — [`section_retromini_staggered.stl`](revisions/v0.2/print/section_retromini_staggered.stl?raw=true) (`89.0 × 60.0 × 6.85 mm`, horizontal print): Represents `X_case ∈ [-44.5, +44.5]`, `Y_case ∈ [68.0, 128.0] mm` on Retro Mini's `Z = 4.20 mm` floor (`Slot L (-24, 112)`, `Slot R (+24, 112)`, forward `Slot C (0, 80)` under `Z = 32.01 mm` crossbar). **Attachment unqualified:** Existing printed `07` bases have **`0` floor holes**, so a loose `RMS R2` insert is **not** mechanically retained in an existing case.
  - **`DCS R2`** — [`section_dithercam_rear_sole.stl`](revisions/v0.2/print/section_dithercam_rear_sole.stl?raw=true) (`35.5 × 10.0 × 27.5 mm`, **vertical print pose** matching `ditherCam` `Z_print` up with **Supports OFF**): Exact L-section of `ditherCam`'s Right Rear Foot-Sole (`-0.40 mm` debossed `DCS R2` on exterior face, `2.00 mm` residual wall, `0.00 mm` envelope growth), placing the bay at `(X_use = +33.0, Y_use = 45.5, Z_use = 2.40 mm)` clear of the RLCD `18650` and `181`-pose captive cone hinge sweep.
- **Stage 3 plate:** [`revisions/v0.2/print/candidate-carriers-v02.3mf`](revisions/v0.2/print/candidate-carriers-v02.3mf?raw=true) (`6` objects incl. `3× CLP R2` · `58` layers · **U1:** `11.25 g` / `39m 07s` · **A1 mini:** `11.72 g` / `39m 53s`):
  - **`IMU R2`** — [`carrier_imu_4503.stl`](revisions/v0.2/print/carrier_imu_4503.stl?raw=true) (`4 × 4` cells = `32 × 32 mm`; `4 × 6` w/ dual plugs): Candidate **Adafruit `#4503` LSM6DS3TR-C** (`+X_bay` bare-FR4 tuck lip + `2× M2 × 4 mm` blind screws, `2.60 mm` underside PTH clearance; `Suite 0.2.9` detected `0x6A` IMU, physical board outline/holes still gated).
  - **`HAP R2`** — [`carrier_haptic_rob17590.stl`](revisions/v0.2/print/carrier_haptic_rob17590.stl?raw=true) (`4 × 4` cells = `32 × 32 mm`; `4 × 6` w/ dual plugs): Candidate **SparkFun `ROB-17590` DA7280 + factory-attached LRA** (`3× M2.5 × 4 mm` blind screws at `H1/H2/H4` + flat 4th-corner pad, `2.60 mm` recess under `M1` & isolation slot, **zero contact on LRA motor can**; `Suite 0.2.9` detected `0x4A` `DA7280`, physical revision unverified).
  - **`BLK R2`** — [`carrier_pressure_blank_open.stl`](revisions/v0.2/print/carrier_pressure_blank_open.stl?raw=true) (`4 × 3` cells = `32 × 24 mm`): Open-top placeholder (`BLK R2 / ID?`, **zero pins or holes**). `Suite 0.2.9` detected Bosch **`BMP390`** (`CHIP_ID 0x60` at `0x77`), which does **not** identify breakout vendor, outline, mounting holes, or barometric vent (do **not** assume Adafruit `#4816`).

---

## 3. Assembly, pinch-release removal & cable/SD keepouts

1. **Install `CLP R2`:** With the carrier off the grid, slide `CLP R2` straight into the **`+Y_bay` (`North ▲`)** slot until its central tongue nibs click into the captive dimples (`0.3585 mm³` bounded detent).
2. **Dry coupon checks before electronics:** Follow Steps `1–5` in [`ACCEPTANCE.md`](ACCEPTANCE.md) (including `90°/180°/270°` zero-force orientation rejection and `180°` inversion over a soft pad using an **insulated non-conductive `15–25 g` dummy mass — never bare coins/washers and zero electronics**).
3. **Pinch-release removal routes:**
   - **ditherCam (`DCS R2`):** Squeeze `-Y_bay` paddles inward **`1.40 mm/side`** (`0.60 mm/side` hook retraction; `1.84 mm/side` internal stop) and lift straight `+Z_use`. When an `18650` cell is installed, connect Qwiic to the **rear `+Y_bay` port (`CONN3` / `J1`) only**.
   - **Retro Mini (`RMS R2` Slots `L / R / C`):** Squeeze paddles **`1.40 mm/side`**, lift **`dz = +16.0 mm`** (`Z_datum = 22.40 mm`, keeping forward `Slot C` `BLK R2` top at `30.20 mm < 32.01 mm` crossbar; note `dz = 18 mm` collides), then slide straight rearward (**`+Y_case → 150 mm`**) out the open back.
4. **Per-board MicroSD keepouts:** Linked to [`docs/LOCAL-STORAGE.md`](../../../docs/LOCAL-STORAGE.md). On `ditherCam`, stationary `body` houses RLCD `SD1` (`+X`), while rotating `pod` houses the **camera XIAO stack's two separate sockets** (`XIAO Sense` MicroSD at `-X` and `Expansion Base` `J3` at `+X`).

---

## 4. Archived `v0.1` (`R1`) Assets & Portable Re-Run Commands

Original PR #25 `v0.1` sources and U1-centered print files remain intact at [`cad/modmount.scad`](cad/modmount.scad), [`print/first-print-coupons.3mf`](print/first-print-coupons.3mf), and [`verification/`](verification/). For current `v0.2` (`R2`) regeneration and dashboard tests, see [`revisions/v0.2/README.md#4-portable-re-run-commands-from-repository-root`](revisions/v0.2/README.md#4-portable-re-run-commands-from-repository-root).

Original ModMount geometry, scripts, and viewer modules use the [repository MIT license](../../../LICENSE). Manufacturer reference assets and vendored Three.js (`0.185.1`, MIT) retain their own licenses: [`sources.json`](sources.json) · [`licenses/`](licenses/) · [`viewer/vendor/THIRD-PARTY.md`](viewer/vendor/THIRD-PARTY.md).
