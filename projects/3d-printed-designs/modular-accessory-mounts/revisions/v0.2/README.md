# ModMount v0.2 (`R2`) — Physically Identified Parts, Dual-Printer Plates & Fit Dashboard

[ModMount Home](../../README.md) · [Interactive `/modmount/` Fit Dashboard](https://yury-g.github.io/OpenToy-Coursework/modmount/) ([offline source](../../viewer/index.html)) · [Part-ID & Hash Manifest](part-ids.json) · [Interface Spec](../../SPEC.md) · [Physical Acceptance Sheet](../../ACCEPTANCE.md)

`ModMount v0.2` advances all **12 printable designs** to **part revision `R2`** with deterministic, OS-font-independent monoline block-stroke physical IDs (`SUB R2`, `FT1 R2`, `FT2 R2`, `FT3 R2`, `CLP R2`, `DB2 R2`, `DP2 R2`, `RMS R2`, `DCS R2`, `IMU R2`, `HAP R2`, `BLK R2`), re-centers all three credential-free Open3MF plates inside `[22..150] × [22..148] mm` to fit **both Bambu Lab A1 mini (`180 × 180 mm`) and Snapmaker U1 (`270 × 270 mm`)**, and pairs them with the modular offline/Pages Three.js fit-test workbench (`viewer/`).

> [!IMPORTANT]
> **Compatibility & verification boundary (`2026-12-03`):**
> - **Mating interface compatibility:** Retained at **`opentoy-modmount-v0.1`** (`< 0.0001 mm³` geometric delta across all protected boss, corner-socket, V-rail, cantilever-beam, and PCB standoff zones; cross-mating `v0.2 ↔ v0.1` verified in [`verification/geometry-verification.json`](verification/geometry-verification.json)). Prior `v0.1` files in root `cad/`, `print/`, and `verification/` remain untouched as archived `R1` history and do **not** carry `R2` markings.
> - **Dual-printer CLI slicing & character toolpaths:** **PASS** in both `Snapmaker_Orca-01.10.01.50` (`Snapmaker U1 0.4 nozzle`) and `BambuStudio-02.08.02.61` (`Bambu Lab A1 mini 0.4 nozzle`) at `0.20 mm` PLA, `4` walls, **Supports OFF**, **Brim OFF** ([`verification/slicer-verification.json`](verification/slicer-verification.json), [`verification/text-legibility-and-toolpaths.json`](verification/text-legibility-and-toolpaths.json)).
> - **Unproven until physically printed:** Visual surface legibility of `R2` markings on printed PLA, actual clutch/detent force, `45°` V-detent cam-out margin under inverted load, `25`/`100`-cycle & `24 h` dwell behavior, physical breakout outlines/revisions, and **Retro Mini `07` floor insert attachment** (`0` floor holes in `07` — loose `RMS R2` tray is **not** retained).

---

## Visual overview (`v0.2` · `R2` meshes)

| Stage 1 (`R2`) — First-print coupons & `16 mm` comparator | Stage 3 (`R2`) — Candidate carriers & open blank |
| --- | --- |
| ![Stage 1 v0.2 R2 tolerance coupons, CLP R2 clip, and DB2/DP2 R2 comparator](images/01-first-print-coupons-v02.png) | ![Stage 3 v0.2 R2 exploded and seated IMU R2, BLK R2, and HAP R2 carriers](images/02-carriers-exploded-and-seated-v02.png) |
| **Stage 2A (`R2`) — Retro Mini `RMS R2` section & two-leg exit** | **Stage 2B (`R2`) — `ditherCam` vertical-print `DCS R2` sole** |
| ![Retro Mini RMS R2 staggered section, Z=32.01 mm crossbar, and dz=16 -> Y=150 mm removal](images/03-retromini-staggered-and-removal-v02.png) | ![ditherCam vertical-print DCS R2 sole showing both interior bay and exterior ID faces](images/04-dithercam-vertical-sole-and-keepouts-v02.png) |

*Blender `5.1.1` CAD simulations of exact `revisions/v0.2/print/*.stl` files — not photographs of printed parts or live hardware.*

---

## 1. Dual-printer Open3MF plates (`A1 mini 180×180` + `Snapmaker U1 270×270`)

All three `.3mf` archives contain pure millimeter mesh geometry (`0` G-code, `0` account/printer tokens) and slice with `--arrange 0`, `0.4 mm` nozzle, `0.20 mm` initial/normal layers, `4` wall loops, `20%` infill, **Supports OFF**, **Brim OFF**:

| Neutral Plate (`.3mf`) | Objects | Placed XY Span (`mm`) | Snapmaker U1 (`0.20 mm` PLA) | Bambu A1 mini (`0.20 mm` PLA) | Stage & Gate |
| --- | --- | --- | --- | --- | --- |
| [`print/first-print-coupons-v02.3mf`](print/first-print-coupons-v02.3mf?raw=true) | `9` (`SUB R2`, `FT1..3 R2`, `3× CLP R2`, `DB2 R2`, `DP2 R2`) | `[22.0..149.8] × [22.0..147.9]` | `51` layers · `18.95 g` · `52m 47s` · `0` support | `51` layers · `19.73 g` · `52m 55s` · `0` support | **Print first** & record in `/modmount/` or [`ACCEPTANCE.md`](../../ACCEPTANCE.md) |
| [`print/case-section-coupons-v02.3mf`](print/case-section-coupons-v02.3mf?raw=true) | `2` (`RMS R2` + vertical `DCS R2`) | `[45.5..134.5] × [36.0..130.5]` | `138` layers · `16.05 g` · `33m 06s` · `0` support/overhang | `138` layers · `16.60 g` · `37m 35s` · `0` support/overhang | Print after Stage 1 (`RMS R2` attachment in `07` unqualified) |
| [`print/candidate-carriers-v02.3mf`](print/candidate-carriers-v02.3mf?raw=true) | `6` (`IMU R2`, `HAP R2`, `BLK R2`, `3× CLP R2`) | `[31.4..148.6] × [51.4..129.2]` | `58` layers · `11.25 g` · `39m 07s` · `0` support | `58` layers · `11.72 g` · `39m 53s` · `0` support | Candidate `#4503` / `ROB-17590` + open `BLK R2` (`BMP390` breakout SKU unknown) |

*(Note: In `BambuStudio-02.08.02.61`, internal solid-infill anchor perimeters inside `2.20 mm` slabs are tagged `; FEATURE: Floating vertical shell` — equivalent to OrcaSlicer's `;TYPE:Internal Bridge`, not detached shells; every exported STL has `shells == 1`.)*

---

## 2. Physical `R2` Part-ID, Lettering & Dual-Slicer Toolpath Summary

Stock `0.20 mm Standard` profiles in both Snapmaker Orca and Bambu Studio default to `wall_generator = "classic"`, `detect_thin_wall = "0"`, and `outer_wall_line_width = 0.42 mm`. Nominal embossed bar widths are **0.86–0.90 mm**. Including diagonal primitives, conservative minimum stroke bounds are **0.774 mm** for `BLK R2`, **0.8096 mm** for `RMS R2`, and **0.828 mm** for `IMU R2`; other codes retain their listed bar width. Debossed grooves are **0.72–0.80 mm**. These dimensions alone do not guarantee slicer survival: the linked dual-profile checks and toolpath previews verify the actual generated paths. [U1 centerline preview](verification/glyph-toolpaths-snapmaker_u1.png) · [A1 mini centerline preview](verification/glyph-toolpaths-bambu_a1_mini.png). Physical legibility remains untested. Full SHA-256 mappings live in [`part-ids.json`](part-ids.json).

| Molding Code | STL File | Relief & Non-Mating Surface | Cap Height (`mm`) | Min Stroke Bound / Groove (`mm`) | Relief Depth (`mm`) | Residual Wall (`mm`) | U1 / A1M Label `E` (`mm`) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **`SUB R2`** | [`print/coupon_substrate_3x3.stl`](print/coupon_substrate_3x3.stl?raw=true) | Embossed on outer South apron (`Z = 2.20 mm`) | `3.40` | `0.88` | `+0.60` | `2.20` | `7.83` / `7.86` |
| **`FT1 R2`** | [`print/coupon_foot_T1_tight.stl`](print/coupon_foot_T1_tight.stl?raw=true) | Embossed on top deck (`Z = 6.20 mm`, w/ `0.12`) | `4.20` | `0.90` | `+0.60` | `1.45` | `7.48` / `7.58` |
| **`FT2 R2`** | [`print/coupon_foot_T2_nominal.stl`](print/coupon_foot_T2_nominal.stl?raw=true) | Embossed on top deck (`Z = 6.20 mm`, w/ `0.20`) | `4.20` | `0.90` | `+0.60` | `1.45` | `8.19` / `8.30` |
| **`FT3 R2`** | [`print/coupon_foot_T3_loose.stl`](print/coupon_foot_T3_loose.stl?raw=true) | Embossed on top deck (`Z = 6.20 mm`, w/ `0.28`) | `4.20` | `0.90` | `+0.60` | `1.45` | `8.14` / `8.25` |
| **`CLP R2`** | [`print/modmount_clip.stl`](print/modmount_clip.stl?raw=true) | Embossed on rigid central spine (`|X| ≤ 1.80 mm`, `≥ 7.7 mm` off beams) | `3.60` | `0.86` | `+0.40` | `2.10` | `2.03` / `2.06` |
| **`DB2 R2`** | [`print/duplo_comparator_base_2x2.stl`](print/duplo_comparator_base_2x2.stl?raw=true) | Debossed underneath (`Z = 0..0.40 mm`; mating deck untouched) | `5.20` | `0.72` | `-0.40` | `2.20` | `7.28` / `9.53` |
| **`DP2 R2`** | [`print/duplo_comparator_plate_2x2.stl`](print/duplo_comparator_plate_2x2.stl?raw=true) | Embossed on smooth top roof (`Z = 9.60 mm`, w/ `16MM`) | `4.60` | `0.90` | `+0.60` | `1.80` | `10.17` / `10.22` |
| **`RMS R2`** | [`print/section_retromini_staggered.stl`](print/section_retromini_staggered.stl?raw=true) | Embossed in aft-center open aisle (`Z = 2.20 mm`) | `3.80` | `0.8096` | `+0.60` | `2.20` | `8.59` / `8.68` |
| **`DCS R2`** | [`print/section_dithercam_rear_sole.stl`](print/section_dithercam_rear_sole.stl?raw=true) | Debossed on vertical exterior face (`Y_print = 104.50 mm`) | `6.00` | `0.80` | `-0.40` | `2.00` | `27.32` / `22.74` |
| **`IMU R2`** | [`print/carrier_imu_4503.stl`](print/carrier_imu_4503.stl?raw=true) | Embossed on recessed deck (`Z = 6.20 mm`, `2.0 mm` below PCB) | `4.20` | `0.828` | `+0.60` | `1.45` | `8.32` / `8.42` |
| **`HAP R2`** | [`print/carrier_haptic_rob17590.stl`](print/carrier_haptic_rob17590.stl?raw=true) | Embossed on recessed deck (`Z = 6.20 mm`, clear of LRA/slot/M1) | `4.20` | `0.90` | `+0.60` | `1.45` | `8.53` / `8.63` |
| **`BLK R2`** | [`print/carrier_pressure_blank_open.stl`](print/carrier_pressure_blank_open.stl?raw=true) | Embossed on open deck (`Z = 6.20 mm`, `1.0 mm` below `7.8 mm` rim) | `4.00` | `0.774` | `+0.60` | `1.45` | `7.91` / `8.01` |

*Identical replaceable clips share molded design ID **`CLP R2`**; use the dashboard's **Specimen Copy Label** (`Clip #1`, `Clip #2`, `Clip #3`) or mark the non-mating `+Y` tab edge to track individual test copies.*

---

## 3. Electronic Detection Context (`Suite 0.2.9`, December 3, 2026)

Per [`projects/waveshare-rlcd-4.2/docs/ACCESSORIES.md`](../../../../waveshare-rlcd-4.2/docs/ACCESSORIES.md), live RLCD I2C discovery confirmed:
- `0x6A` — compatible ST IMU (`WHO_AM_I = 0x6A`),
- `0x77` — Bosch **`BMP390`** (`CHIP_ID = 0x60`),
- `0x4A` — Dialog **`DA7280`** (`CHIP_REV = 0xBA`).

Register chip IDs do **not** establish breakout vendor SKU, PCB outline, mounting-hole positions, Qwiic connector locations, LRA can dimensions, or barometric vent geometry. **`BLK R2` therefore remains an open `3 × 3` blank reservation (`0` pins/standoffs)** rather than claiming verified Adafruit `#4816` fit, and `#4503` / `ROB-17590` carriers remain gated on dry physical inspection before mounting live boards.

---

## 4. Re-run commands (from repository root)

See the [selectable pipeline and exact tool versions](../../PIPELINE.md) for prerequisites, outputs and publication/physical gates.

```sh
uv run --offline --with trimesh --with scipy --with manifold3d --with numpy \
  python3 projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/source/build_and_verify_v02.py
uv run --offline --with trimesh --with scipy --with numpy --with pillow \
  python3 projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/source/slice_verify_v02.py
python3 projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/source/sync_viewer_provenance.py
uv run --offline --with pillow \
  python3 projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/source/render_previews_v02.py
python3 -m unittest discover -s tests -p modmount_dashboard_test.py
```

## Independent release review

[Review evidence](verification/independent-review.json) records zero change throughout the DUPLO upper mating deck/studs and zero clip/substrate overlap across 141 pinch-assisted descent poses. Regression tests cover early clip release, denied storage access, specimen/setup restoration, and loading the Three.js core dependency. These corrections were completed before the first public R2 release. Deployed browser checks are recorded separately from physical testing.

### Bench guide 0.2.1

Hands-on review of the first deployment found that the comparator and case sections inherited coupon-only instructions. Guide 0.2.1 gives coupons eight tests, the friction comparator three applicable tests, and each case section three later-stage tests. JSON exports include the guide version and only the displayed tests; older unrelated test IDs are not treated as passes for the new instructions. Physical R2 parts and their hashes are unchanged. ID highlights now use manifest bounds, including DB2 R2 underneath, and release highlights follow the moving carrier.
