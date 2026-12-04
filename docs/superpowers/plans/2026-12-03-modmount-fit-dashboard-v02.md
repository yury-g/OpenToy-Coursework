# ModMount v0.2 — Physically Identified Parts & Interactive Fit-Test Dashboard Plan

- **Date:** `2026-12-03`
- **Branch:** `feature/modmount-fit-dashboard-v02` (from public `main` `f18e9bb6e75f9af9c1f5449b0934dac2d8468d72`, preserving PR #25 `v0.1` assets untouched)
- **Target paths:**
  - `projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/` (ID-labeled `R2` CAD, STLs, A1 mini + U1 `.3mf` plates, part-ID manifest, renders, dual-printer slicer & geometry/text reports)
  - `projects/3d-printed-designs/modular-accessory-mounts/viewer/` (modular offline Three.js `0.185.1` fit-test dashboard exported to `/modmount/` via `tools/build_interactive_viewers.py`)
- **Scope:** Local CAD/mesh/dual-slicer verification, physical part identification, and offline/Pages Three.js bench-test workbench. Zero USB, serial, network listeners, firmware, motor/camera controls, or physical-fit claims.

## 1. Versioning, Electronic Status & Physical Part-ID Decisions

1. **Part revision (`R2`) separated from mating-interface compatibility (`opentoy-modmount-v0.1`):**
   - Mating geometry (`8.00 mm` minor / `16.00 mm` major grid, `4`-corner `45°` North-keyed bosses/sockets, `T1=0.12 / T2=0.20 / T3=0.28 mm/side` offsets, `±X` `45°` V-detent rails, and `18.10 mm` `LockClip` cantilevers) is **unchanged**, so interface compatibility remains **`opentoy-modmount-v0.1`** (verified by cross-mating `v0.2` parts against frozen `v0.1` STLs in `build_and_verify_v02.py`).
   - All `12` printable designs advance to **part revision `R2`** under `revisions/v0.2/` with deterministic monoline block short codes (`SUB R2`, `FT1 R2`, `FT2 R2`, `FT3 R2`, `CLP R2`, `DB2 R2`, `DP2 R2`, `RMS R2`, `DCS R2`, `IMU R2`, `HAP R2`, `BLK R2`) mapped in `revisions/v0.2/part-ids.json` to exact source/STL SHA-256 digests and generation timestamps.
   - Frozen `v0.1` root `cad/`, `print/`, `source/`, and `verification/` files remain byte-for-byte intact.
2. **Lettering geometry & dual-slicer toolpath proof:**
   - Replace OS-dependent font rendering on ID codes with a deterministic OpenSCAD monoline block-stroke generator (`stroke_w = 0.68–0.76 mm ≥ 1.6×` `0.4 mm` nozzle, `cap_h = 2.8–4.5 mm`, relief `ΔZ = +0.40 / +0.60 mm` or `-0.40 mm` exact `0.20 mm` layer multiples, residual wall `1.45–2.60 mm`).
   - On `modmount_clip.stl` (`CLP R2`), place `+0.40 mm` raised block strokes strictly on the rigid central anti-rotation tongue (`|X| ≤ 1.30 mm, Y ∈ [-3.0, +8.4] mm`, `> 8.0 mm` off the `|X| ≥ 9.50 mm` flexing beams, clearing the carrier slot gable roof at `Z_bay = 5.19 mm` with `0.000 mm³` collision and zero reduction of the `2.10 mm` tongue section).
   - Size all `3` neutral Open3MF plates (`first-print-coupons-v02.3mf`, `case-section-coupons-v02.3mf`, `candidate-carriers-v02.3mf`) within `[26..162] × [26..154] mm` (`≤ 136 × 128 mm`), fitting **both** Bambu Lab A1 mini (`180 × 180 mm`) and Snapmaker U1 (`270 × 270 mm`), and verify extruded G-code toolpaths inside every label bounding box in **both** `Snapmaker_Orca-01.10.01.50` and `BambuStudio-02.08.02.61`.
3. **Electronic status (`projects/waveshare-rlcd-4.2/docs/ACCESSORIES.md`) & safety wording (`ACCEPTANCE.md`):**
   - Reflect December 3 RLCD `Suite 0.2.9` I2C detection (`0x6A` ST IMU `WHO_AM_I 0x6A`, `0x77` Bosch `BMP390` `CHIP_ID 0x60`, `0x4A` `DA7280` `CHIP_REV 0xBA`) while keeping `BLK R2` an open blank because chip IDs do not establish breakout PCB outline, mounting holes, connector placement, or barometric vent path (do not claim verified Adafruit `#4816`).
   - Correct `ACCEPTANCE.md` dummy-mass inversion wording to specify an **insulated non-conductive dummy weight** over a padded surface with zero electronics installed (never bare coins/washers).

## 2. Modular `/modmount/` Three.js Dashboard & Test Suite

- `viewer/{index.html,styles.css,bench-data.js,bench-state.js,storage.js,stl-loader.js,scene-controller.js,app.js}` + vendored MIT Three.js `0.185.1` (`viewer/vendor/`):
  - Loads byte-identical `v0.2` print STLs + source-generated deflected clip STLs (`0.00`, `0.70`, `1.40 mm` paddle squeeze).
  - Defaults to **First-Print `T2` (`FT2 R2` + `SUB R2` + `CLP R2`)**; switches exact meshes, tolerances, and record keys on `T1`/`T3`, `16 mm` DUPLO comparator, or Retro Mini (`two-leg dz=16 → +Y=150`, with explicit `Attachment Unqualified` status) / `ditherCam` case sections.
  - Keeps **Designed CAD State** strictly separate from **Observed Physical Result** (`Not tested` default; `Pass` / `Fail` / `Stopped` scoped to exact `(printerProfile, materialLot, specimenLabel, assemblyVariant, partRevisionHash, testId)` with localStorage persistence, graceful unavailable-storage handling, XSS-safe plain-text notes, and downloadable JSON export).
- Export `/modmount/` in `tools/build_interactive_viewers.py`, add workflow triggers & test step in `.github/workflows/publish-viewers.yml`, add `docs/INTERACTIVE-VIEWERS.md` entry, and validate via `tests/modmount_dashboard_test.py` (Python static/provenance/baseline checks + JS unit suite via `node` / `jsc -m`).
