# Six-Screen Faceplate (`R1`) — Mechanical & Slicing Review Closure

- **Date:** `2026-12-08`
- **Project:** `projects/3d-printed-designs/xiao-six-screen-faceplate/`
- **Digital Status:** **PASS** (OpenSCAD single-shell watertight STLs, 3D `manifold3d` boolean/bearing/moat/STEP/EAGLE/removal checks, and `Snapmaker_Orca-01.10.01.50` `Generic PLA @U1 0.4 nozzle` saved `.gcode.3mf` read-back verification)
- **Physical Status:** **Not tested (unprinted)**; owner's Hosyond `B09MZ8DW4R` (`0.91 OLED V1.6`) mouth modules and `1.30"` `SH1106` large-eye modules remain physically unmeasured (**experimental / measure-before-use**).

## Closed Findings

1. **Floor label `CH6 CH1` relocation & moat isolation (`CLOSED`):**
   - Moved `CH6 CH1` on `xiao_six_screen_faceplate.scad` from `(0.00, +26.00 mm)` (where its final digit `'1'` merged with `CH1`'s inner boss flare at `(+9.30, +28.40 mm)`) to open floor clearing **`(0.00, +40.00 mm)`** (`> 5.9 mm` clear of `CH1` boss flare and `> 3.5 mm` below the `(0.00, +48.00 mm)` tie arch).
   - Added 3D CAD perimeter moat + overhead separation checks across all `9` parts / `18` labels in [`../source/build_and_verify.py`](../source/build_and_verify.py) (`0.00000 mm³` overlap; negative regression rejects the old `(0, +26)` coordinate with `2.59 mm³` moat and `27.80 mm³` overhead collision) plus G-code moat-ring intrusion checks (`0` intruding extrusion segments) in [`../source/slice_verify.py`](../source/slice_verify.py).
   - Visually verified in [`glyph-toolpaths-snapmaker_u1.png`](glyph-toolpaths-snapmaker_u1.png) and [`u1-layer-preview-closeup-mouth-and-labels.png`](u1-layer-preview-closeup-mouth-and-labels.png). All `6` reused `R1` clamps/spacers/shims (`CLG1, CSM1, CXO1, MW1, S04, S08`) and `CMN1` / `C6N R1` remain unchanged.

2. **M1 `0.91"` mouth header collision (`CLOSED` — full keepouts retained):**
   - `81`-pose coupled mouth checks (`37.8/38.0/38.2 × 11.8/12.0/12.2 mm` across `dx, dy ∈ {-0.40, 0.00, +0.40} mm`) retain full front header solder, rear header/plug corridor, `30.40 × 11.70 × 2.15 mm` glass, photo-estimated front FPC (`+17.45 mm`), rear SMD, substrate, and optical envelopes with `0.0000 mm³` collision and `>= 12.98 / 5.90 mm²` front bare-FR-4 ledge + `>= 6.56 / 3.14 mm²` rear `CMN1` bearing.

3. **M2 `< 1.20 mm` mouth thickness exclusion, stale comment fixes & honest extrema (`CLOSED`):**
   - Explicitly excluded `< 1.20 mm` mouth PCBs in [`../cad/parameters.json`](../cad/parameters.json), [`../README.md`](../README.md), [`../sources.json`](../sources.json), and `docs/superpowers/{specs,plans}/` (mouth bays forbid `7.3 mm` corner-seat shims on the `1.10 / 2.19 mm` ledges, so `< 1.20 mm` would require a negative boss shim; do not tighten `CMN1` across a gap).
   - Updated SCAD/JSON comments to actual `1.10 mm` Ledge 1 width (`[-15.04, -13.94] mm`) and `0.92 × 7.70 mm` `CMN1` contact foot (`0.96 × 7.90 mm` root).
   - Explicitly reported tight sampled digital extrema (`~0.05 mm` glass-to-Ledge-1 at `dx = -0.40 mm`, `~0.15 mm` FPC-to-Ledge-2 and rear-header-to-spine at `dx = +0.40 mm`), separated printed vendor drawing dimensions from photo-estimated FPC/SMD study envelopes, and removed any force/bending qualification claims.

4. **Stock `Generic PLA @U1 0.4 nozzle` saved `.gcode.3mf` deliverables & multi-layer toolpath previews (`CLOSED`):**
   - Preserved portable geometry-only `.3mf` plates (`print/*.3mf`) and exported privacy-audited, read-back-verified machine-specific `Snapmaker_Orca-01.10.01.50` `.gcode.3mf` packages under [`../print/u1-sliced/`](../print/u1-sliced/) using `Snapmaker U1 (0.4 nozzle)`, `0.20mm Standard @Snapmaker U1 (0.4 nozzle)` (`0.20 mm` layers, `4` walls, `20%` infill, `0` supports, `0` brim), and `Generic PLA @U1 0.4 nozzle` on `Textured PEI Plate` (`65 °C` bed, `220 °C` nozzle, `12 mm³/s` max volumetric speed):
     - `xiao-six-screen-faceplate-u1-generic-pla.gcode.3mf`: `80` layers · `114.51 g` PLA · `3h 10m 16s`
     - `six-screen-clamps-and-shims-u1-generic-pla.gcode.3mf` (`40` pcs): `27` layers · `15.60 g` PLA · `57m 18s`
     - `mouth-and-eye-fit-coupon-u1-generic-pla.gcode.3mf` (`15` pcs): `50` layers · `43.61 g` PLA · `1h 27m 46s`
   - Verified actual boss radial wall thicknesses and concentric extruded path counts (`OLED boss: 2.18 mm wall -> 5 rings`; `Mux post: 1.40 mm wall -> 3 rings`), explicit print-to-installed clamp flip/rotation guidance, `"Unscrew & remove both clamps -> lift +Z"` diagram wording on [`../images/03-faceplate-and-dimensions.png`](../images/03-faceplate-and-dimensions.png), and multi-layer G-code sheets [`u1-layer-preview-faceplate.png`](u1-layer-preview-faceplate.png), [`u1-layer-preview-closeup-mouth-and-labels.png`](u1-layer-preview-closeup-mouth-and-labels.png), and [`u1-layer-preview-hardware.png`](u1-layer-preview-hardware.png).
   - Added [`../source/update_manifests.py`](../source/update_manifests.py) (`--check` verified across [`sha256.json`](sha256.json) and [`../print/u1-sliced/u1-sliced-manifest.json`](../print/u1-sliced/u1-sliced-manifest.json)).
