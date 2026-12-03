# Modular accessory mounts (`ModMount v0.1`) — Retro Mini + ditherCam

[3D printed designs](../README.md) · [Retro Mini](../retro-mini/README.md) · [ditherCam enclosure](../ditherCam/README.md) · [RLCD 4.2](../../waveshare-rlcd-4.2/README.md) · [Interface spec](SPEC.md) · [System comparison](COMPARISON.md) · [Physical acceptance sheet](ACCEPTANCE.md) · [Roadmap](../../../docs/ROADMAP.md#december-3--modular-mounts-retro-mini--dithercam)

Interchangeable snap-in carriers (`opentoy-modmount-v0.1`) keep wired I2C breakouts on a repeatable **`8.0 mm` minor / `16.0 mm` major grid** across **Retro Mini** and **ditherCam**, separating board standoffs and `±Y` Qwiic cable corridors from a flat-printed, replaceable `±X` pinch-release `V`-detent clip.

> [!IMPORTANT]
> **Current verification boundary (`2026-12-03`):**
> - **Released for first physical print:** **Stage 1 tolerance & comparator coupon plate** ([`print/first-print-coupons.3mf`](print/first-print-coupons.3mf)).
> - **Host CAD, mesh, interference & Snapmaker U1 CLI slicing:** **PASS** ([`verification/geometry-verification.json`](verification/geometry-verification.json), [`verification/slicer-verification.json`](verification/slicer-verification.json)).
> - **Unproven on physical hardware:** Printed PLA clutch/detent force, reseat yaw repeatability, `25`/`100`-cycle & `24 h` dwell behavior, retrofit attachment to existing printed cases (`0` floor holes in Retro Mini `07`), and physical accessory SKUs/revisions (`#4503`, `ROB-17590`, and unidentified `"BMP3090"` pressure sensor).

---

## Visual overview

| Stage 1 — First-print coupons & comparator | Stage 3 — Candidate carriers & open blank |
| --- | --- |
| ![Stage 1 tolerance coupons, replaceable LockClip, and MIT LEGO.scad DUPLO 2x2 comparator](images/01-first-print-coupons.png) | ![Exploded and seated candidate #4503 IMU carrier, open pressure blank, and ROB-17590 haptic carrier](images/02-carriers-exploded-and-seated.png) |
| **Stage 2A — Retro Mini staggered section & removal route** | **Stage 2B — ditherCam vertical-print rear-sole section** |
| ![Retro Mini staggered 3-slot floor section, overhead keepouts, and Slot C two-leg pinched removal path](images/03-retromini-staggered-and-removal.png) | ![ditherCam vertical-print rear-sole section coupon and full tabletop keepout view](images/04-dithercam-vertical-sole-and-keepouts.png) |

*Blender `5.1.1` CAD simulations (`1 BU = 1 m`, STL `× 0.001 mm`) with baked labels — not photographs of printed parts or live hardware.*

---

## 1. Print first — Stage 1 mating & comparator coupons

Print Stage 1 before printing case sections or board carriers, then record measurements in [`ACCEPTANCE.md`](ACCEPTANCE.md).

- **Target setup:** Snapmaker U1 · `0.4 mm` nozzle · ordinary PLA (`Snapmaker PLA SnapSpeed @U1 0.4 nozzle`) · `0.20 mm` first & normal layers · `4` wall loops · `20%` infill · **Supports OFF** · **Raft OFF** · **Brim OFF**.
- **Combined plate (recommended, credential-free Open3MF):** [`print/first-print-coupons.3mf`](print/first-print-coupons.3mf?raw=true) (`9` objects · `51` layers · `18.70 g` PLA · `1h 29m 31s` U1 normal mode · `0.0 mm` support/brim).

| Individual STL | Qty on Plate | Extents (`W × D × H mm`) | U1 Slice (`g` / time) | Purpose |
| --- | --- | --- | --- | --- |
| [`coupon_substrate_3x3.stl`](print/coupon_substrate_3x3.stl?raw=true) | `1` | `32.0 × 32.0 × 6.85` | `2.75 g` · `10m 04s` | Common `3 × 3` counterpart (`N ▲` directional bosses + `±X` `45°` V-detent rails) |
| [`coupon_foot_T1_tight.stl`](print/coupon_foot_T1_tight.stl?raw=true) | `1` | `23.6 × 23.6 × 6.75` | `2.54 g` · `15m 25s` | Tight mating foot (`c_per_side = 0.12 mm` · `0.24 mm` diametral) |
| [`coupon_foot_T2_nominal.stl`](print/coupon_foot_T2_nominal.stl?raw=true) | `1` | `23.6 × 23.6 × 6.75` | `2.54 g` · `15m 25s` | Nominal mating foot (`c_per_side = 0.20 mm` · `0.40 mm` diametral) |
| [`coupon_foot_T3_loose.stl`](print/coupon_foot_T3_loose.stl?raw=true) | `1` | `23.6 × 23.6 × 6.75` | `2.53 g` · `15m 23s` | Loose mating foot (`c_per_side = 0.28 mm` · `0.56 mm` diametral) |
| [`modmount_clip.stl`](print/modmount_clip.stl?raw=true) | `3` | `29.22 × 22.65 × 2.10` | `0.50 g` · `3m 11s` ea | Flat-printed replaceable in-layer `V`-detent clip (shared across feet & carriers) |
| [`duplo_comparator_base_2x2.stl`](print/duplo_comparator_base_2x2.stl?raw=true) | `1` | `31.8 × 31.8 × 7.10` | `3.48 g` · `11m 45s` | MIT [`cfinke/LEGO.scad`](https://github.com/cfinke/LEGO.scad/tree/d717ca8e29dbb62f271bf351b35179060eaa744e) `brand="duplo"` `2 × 2` comparator base (`16 mm` pitch) |
| [`duplo_comparator_plate_2x2.stl`](print/duplo_comparator_plate_2x2.stl?raw=true) | `1` | `31.8 × 31.8 × 10.10` | `3.71 g` · `13m 57s` | MIT `LEGO.scad` `height=1/2` comparator plate (`12.20 mm` mated stack vs `8.40 mm` `ModMount`) |

---

## 2. Stage 2 case-derived sections & Stage 3 candidate carriers

Print after selecting `T1`/`T2`/`T3` on Stage 1. Both case sections use the identical `ModMount v0.1` bay so every carrier swaps directly between them:

- **Stage 2 plate:** [`print/case-section-coupons.3mf`](print/case-section-coupons.3mf?raw=true) (`138` layers · `16.05 g` · `54m 14s` · **`0.0 mm` support, `0.0 mm` bridge, `0.0 mm` overhang wall**):
  - [`section_retromini_staggered.stl`](print/section_retromini_staggered.stl?raw=true) (`89.0 × 60.0 × 6.85 mm`, horizontal print): Represents `X_case ∈ [-44.5, +44.5]`, `Y_case ∈ [68.0, 128.0] mm` on Retro Mini's `Z = 4.20 mm` floor (`Slot L (-24, 112)`, `Slot R (+24, 112)`, forward `Slot C (0, 80)` under the `Z = 32.01 mm` crossbar). *Note:* Integrated floor bosses belong to a future case variant; existing printed `07` bases have **`0` floor holes**, so securing a drop-in insert requires separately qualified attachment points.
  - [`section_dithercam_rear_sole.stl`](print/section_dithercam_rear_sole.stl?raw=true) (`35.5 × 10.0 × 28.0 mm`, **vertical print pose** matching `ditherCam` `Z_print` up with **Supports OFF**): Exact L-section of `ditherCam`'s Right Rear Foot-Sole (`X_print ∈ [18.5, 54.0]`, `Y_print ∈ [94.5, 104.5]`, `Z_print ∈ [30.5, 58.0] mm`), placing the bay at `(X_use = +33.0, Y_use = 45.5, Z_use = 2.40 mm)` behind the RLCD `18650` envelope (`Z_print ≤ 29.65 mm`) without altering the captive cone hinge (`0.00 mm³` collision across `181` flip poses).
- **Stage 3 plate:** [`print/candidate-carriers.3mf`](print/candidate-carriers.3mf?raw=true) (`6` objects incl. `3× modmount_clip` · `58` layers · `11.06 g` · `1h 07m 40s`):
  - [`carrier_imu_4503.stl`](print/carrier_imu_4503.stl?raw=true) (`4 × 4` cells = `32 × 32 mm` mounting; `4 × 6` w/ dual plugs): Candidate **Adafruit `#4503` LSM6DS3TR-C** (`+90°` CCW pose; `+X_bay` bare-FR4 tuck lip + `2× M2 × 4 mm` blind screws at `Ø2.50 mm` holes, `2.60 mm` underside PTH clearance; **never** snap `2.5 mm` pins into `2.5 mm` holes).
  - [`carrier_haptic_rob17590.stl`](print/carrier_haptic_rob17590.stl?raw=true) (`4 × 4` cells = `32 × 32 mm` mounting; `4 × 6` w/ dual plugs): Candidate **SparkFun `ROB-17590` DA7280 + factory-attached LRA** (owner-confirmed attachment; vendor source specifies `G1040003D`, physical motor marking unverified). Carrier: (`-90°` CW pose; `3× M2.5 × 4 mm` blind screws at `H1/H2/H4` + flat 4th-corner pad, `2.60 mm` recess under `M1` solder joints & `8.50 × 3.67 mm` isolation slot, **zero contact on LRA motor can**).
  - [`carrier_pressure_blank_open.stl`](print/carrier_pressure_blank_open.stl?raw=true) (`4 × 3` cells = `32 × 24 mm` w/ clip paddles): Conspicuous open-top placeholder (`PRESS ID? / BLANK ▲`, **zero pins or holes**) for spoken `"BMP3090"` until physical SKU, holes, and barometric vent are verified.

---

## 3. Assembly, pinch-release removal & cable/SD keepouts

1. **Install the replaceable `LockClip`:** With the carrier off the grid, slide `modmount_clip` straight into the **`+Y_bay` (`North ▲`)** slot until its central tongue nibs click into the captive dimples (`0.3585 mm³` bounded detent; slides back out `+Y_bay` if replacement is ever needed).
2. **Mount a PCB (candidate `#4503` / `ROB-17590`):**
   - `#4503`: Slide the bare `y_pcb = 0` (`+X_bay`) FR4 edge `0.80 mm` beneath the `+X_bay` keeper lip, rest the two `Ø2.50 mm` holes on the `Ø4.60 mm` standoffs, and thread `2× M2 × 4 mm` screws gently without flexing the PCB.
   - `ROB-17590`: Seat `H1`, `H2`, and `H4` (`Ø3.048 mm`) onto the three `Ø5.00 mm` standoffs (4th hole-less corner rests on the flat pad clear of `J4`), thread `3× M2.5 × 4 mm` screws, and verify the `G1040003D` LRA drum and interior isolation slot remain completely free.
3. **Seat on substrate:** Align carrier **`▲`** with substrate **`N ▲`** (`90°`/`180°`/`270°` rotations are mechanically blocked by the North boss noses) and press straight down (`-Z_bay`) **by the carrier rim**, never pressing on the PCB or LRA can, until the hooks snap into the `±X` V-grooves.
4. **Pinch-release removal:**
   - **ditherCam (`Right Rear Sole`):** Squeeze the `-Y_bay` side paddles inward (`~1.40 mm/side` → `0.60 mm/side` hook retraction; internal wall stops travel at `1.84 mm/side`) and lift straight up (`+Z_use`). When an `18650` cell is installed in `ditherCam`, connect the Qwiic cable to the **rear `+Y_bay` port (`CONN3` / `J1`) only** (a straight forward `-Y_bay` plug encroaches `2.78 mm³` into the `18650` envelope).
   - **Retro Mini (`Slots L / R / C`):** Squeeze paddles `1.40 mm/side`, lift **`dz = +16.0 mm`** (`Z_datum = 22.40 mm`, keeping forward `Slot C` at `Z_top = 30.20 mm < 32.01 mm` crossbar and `1.50 mm` above seated `Slot L`/`R` modules), then slide straight rearward (`+Y_case → 150 mm`) out the open back.
5. **Per-board MicroSD & storage keepouts:** Linked to [`docs/LOCAL-STORAGE.md`](../../../docs/LOCAL-STORAGE.md). Retro Mini's RLCD `SD1` (`Z = 82..102 mm`) sits `> 45 mm` above lifted carriers. On `ditherCam`, the stationary `body` houses the RLCD controller's `SD1` (`+X` portal `Z_use = 30.5..72.0 mm`), while the rotating `pod` houses the **camera XIAO stack's two separate sockets** (`XIAO ESP32-S3 Sense` daughterboard MicroSD at `-X` and `Expansion Base` `J3` MicroSD at `+X`) — keep rear sensor cables clear of all three side portals, and withhold installed finger-clearance claims on the unmeasured `pod` sockets.

---

## 4. Evidence vs. open unknowns & kit module roadmap

- **Verified offline (`2026-12-03`):** `12` watertight single-shell STLs + `3` credential-free `.3mf` plates; `6` negative OpenSCAD parameter assertions; `0.00 mm³` unintended collisions across `1.0 mm`-sampled pinched removal routes, FreeCAD `1.1.1` OCCT swept B-reps (with `220 mm³` & `0.209 mm³` deliberate-penetration negative controls), and `181` `ditherCam` flip poses; headless `Snapmaker_Orca-01.10.01.50` U1 PLA slicing (`0.0 mm` support/brim across all `15` targets). Note that Retro Mini RLCD checks test `19` major solids of `854` STEP solids (`~835` small passives omitted) and use assumed plug/header/SD finger blocks (`layout-clearance-report.json`).
- **Open physical gates:** Actual printed `T1`/`T2`/`T3` fit, `45°` V-detent cam-out resistance under inverted dummy mass & `170 Hz` LRA vibration, `25`/`100`-cycle & `24 h` PLA dwell checks, physical `#4503` / `ROB-17590` board revisions, `"BMP3090"` SKU identification + barometric vent/thermal drift proof, and Retro Mini `07` retrofit tray attachment.
- **Future kit carrier roadmap (same `ModMount v0.1` `8/16 mm` foot):**
  1. Identified pressure/temperature breakout (once physical SKU & vent port are measured).
  2. SparkFun Qwiic Mux `BOB-16784` (`TCA9548A`, `4 × 4` / `5 × 4` cell multi-cable hub carrier).
  3. SparkFun Qwiic Button & Adafruit MPR121 `#4830` touch breakout carriers (with touch/actuator front access keepouts).
  4. Shared bench test fixtures for `#5743` Mini Gamepad QT, `COM-15168` Qwiic Joystick, and `1.3"` I2C OLED modules.

---

## 5. Re-run commands (portable from repository root)

```sh
uv run --with trimesh --with manifold3d --with numpy --with scipy --with networkx \
  python3 projects/3d-printed-designs/modular-accessory-mounts/source/build_and_verify.py
uv run --with trimesh --with numpy \
  python3 projects/3d-printed-designs/modular-accessory-mounts/source/slice_verify.py
uv run --with pillow \
  python3 projects/3d-printed-designs/modular-accessory-mounts/source/render_previews.py
```

Original ModMount geometry and scripts use the [repository MIT license](../../../LICENSE). Manufacturer reference assets retain their own licenses; see [reuse obligations](COMPARISON.md#carrier-geometry-and-manufacturer-reference-terms).

Third-party licenses and provenance: [`sources.json`](sources.json) · [`licenses/`](licenses/) (`LEGO.scad` MIT Christopher Finke; Adafruit `#4503` CC BY-SA 3.0 / MIT; SparkFun `ROB-17590` CC BY-SA 4.0; LEGO and DUPLO are trademarks of the LEGO Group, not affiliated with OpenToy).
