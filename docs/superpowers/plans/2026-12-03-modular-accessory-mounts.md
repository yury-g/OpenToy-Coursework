# Modular Accessory Mounts — Finite Native Implementation Plan

- **Date:** `2026-12-03`
- **Branch:** `cad/modular-accessory-mounts-v01` (rebased/fast-forwarded on public `main` `86cecfd` after PR #24)
- **Target directory:** `projects/3d-printed-designs/modular-accessory-mounts/`
- **Scope:** CAD, mesh, interference, and headless Snapmaker U1 slicer verification plus printable Stage 1 fit coupons, Stage 2 case-derived sections, and Stage 3 candidate carriers for **Retro Mini** (`ESP32-S3-RLCD-4.2`) and **ditherCam** (`ESP32-S3-RLCD-4.2` + camera-side `XIAO ESP32-S3 Sense` + `Expansion Base`). No USB, firmware, motor/camera actuation, or physical-fit certification.

## 1. Selected Architecture & Rationale (Designer Decision)

Evaluating the canonical Retro Mini handoff (`projects/3d-printed-designs/retro-mini/proposals/accessories-v0.1/outputs/layout-clearance-report.json`, `extracted-board-geometry.json`, `reference/cad/Retro-Mini-Original-Unibody-Rounded.step`) and canonical `ditherCam` CAD (`projects/3d-printed-designs/ditherCam/cad/Camera.scad`, `parameters.json`, `body.stl`, `pod.stl`, `hw_rlcd.stl`):

- **Selected cross-platform interface:** **`OpenToy ModMount v0.1`** (`8.00 mm` minor grid subdivision / `16.00 mm` major repeat, `23.60 × 23.60 mm` (`3 × 3` foot; `4 × 3` bay occupancy w/ `±X` rails/paddles), `4`-corner `45°` directional North-keyed tapered seats, `±X` `45°` V-detent keeper lugs, and flat-printed replaceable `ModMount LockClip`).
- **Why selected over stock systems (with printable MIT `LEGO.scad` DUPLO comparator included):**
  1. **`ditherCam` rear-sole depth & supportless vertical print pose:** Behind the RLCD `18650` envelope (`Z_print = 29.65 mm` param / `29.35 mm` mesh), the `58.0 mm` sole leaves `28.35 mm` total depth (`27.5 mm` usable at `Z_print ∈ [30.5, 58.0] mm`). Stock `42 mm` Gridfinity (`0` cells) and `2 × 2` DUPLO (`31.8 mm > 28.35 mm`) overhang or collide. Moreover, `ditherCam`'s sole wall (`Y_print = 102.1 mm`) prints **vertically** with **Supports OFF** to protect the captive cone hinge; `ModMount v0.1` slices on Snapmaker U1 with `0.0 mm` support, `0.0 mm` bridge, and `0.0 mm` overhang wall in both horizontal and vertical poses.
  2. **Stack height & two-leg crossbar extraction (`8.40 mm` vs `12.20 mm`):** Mated `ModMount v0.1` coupon (`2.20 mm` slab + `6.20 mm` carrier deck) stands at **`8.40 mm`** (`6.20 mm` integrated), vs **`12.20 mm`** for `cfinke/LEGO.scad` `brand="duplo"` (`2.60 mm` baseplate + `9.60 mm` half-plate). In Retro Mini's forward staggered Slot C (`(0, 80)` under the `Z = 32.01 mm` crossbar), pinching `1.40 mm/side` and lifting `dz = 16.0 mm` (`Z_top = 30.20 mm < 32.01 mm`) clears both `20.90 mm` aft carriers for a clean rearward `+Y → 150 mm` slide out the open back.
  3. **Non-magnetic V-detent & replaceable clip:** Avoids magnets near the `G1040003D` permanent-magnet LRA and battery cells; `ModMount LockClip` (`L_paddle = 18.10 mm`, `L_hook = 10.80 mm`, `t = 1.30 mm`, `1.84 mm` internal over-travel stop) sits with `0.00 mm³` substrate contact at upright rest and swaps tool-free via the `+Y` mouth if worn.
  4. **Side-by-side physical comparator:** Includes `duplo_comparator_base_2x2.stl` and `duplo_comparator_plate_2x2.stl` generated from `cfinke/LEGO.scad` (`d717ca8e`, MIT) on `print/first-print-coupons.3mf`.

## 2. Deliverables & Verification Scripts (`projects/3d-printed-designs/modular-accessory-mounts/`)

1. **Documentation & Manifests:** `README.md`, `SPEC.md`, `COMPARISON.md`, `ACCEPTANCE.md`, `sources.json`, and `licenses/`.
2. **Parametric CAD & Print Files:** `cad/parameters.json`, `cad/modmount.scad`, `12` individual binary STLs in `print/`, and `3` vendor-neutral, credential-free `.3mf` plates (`first-print-coupons.3mf`, `case-section-coupons.3mf`, `candidate-carriers.3mf`).
3. **Reproducible Portable Verification & Rendering:**
   - `source/build_and_verify.py` → `verification/geometry-verification.json` (OpenSCAD `2026.03.16` Manifold exports, 6 negative-assertion checks, watertight/single-shell checks, poka-yoke orientation checks, bounded `0.3585 mm³` captive-tongue detent check, pinched `1.40 mm` `1.0 mm`-sampled removal routes, FreeCAD `1.1.1` OCCT swept B-rep + deliberate-penetration negative controls, `181`-pose `ditherCam` hinge sweep, and frozen baseline SHA-256 checks).
   - `source/slice_verify.py` → `verification/slicer-verification.json` (headless `Snapmaker_Orca-01.10.01.50` slicing of all `12` STLs + `3` `.3mf` plates with `Snapmaker U1 (0.4 nozzle)`, `0.20 mm`, `4` walls, `20%` infill, `Supports OFF`, `Brim OFF`).
   - `source/render_previews.py` → `images/01..04-*.png` (headless Blender `5.1.1` + Pillow standalone labeled PNGs).
4. **Repository Links:** Narrow updates in `projects/3d-printed-designs/README.md`, `projects/3d-printed-designs/ditherCam/README.md`, `projects/waveshare-rlcd-4.2/README.md`, and `docs/ROADMAP.md` (linking `docs/LOCAL-STORAGE.md`).
