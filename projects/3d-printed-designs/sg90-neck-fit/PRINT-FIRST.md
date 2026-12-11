# Print First — SG90 Neck & Expression Fit Plate (`R2`)

Print [`print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf`](print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf) (Snapmaker U1 `Generic PLA`) or neutral [`print/fit-plate-r2.3mf`](print/fit-plate-r2.3mf) **before** printing the full prototype. No calipers are required. Because the owner's blue/gold-label Beffkkip SG90 units have not been measured, this compact fit plate tests roomy motor pockets, separate wedge shims, full 3-pin plug clearance, supplied stock horn capture, print-in-place linked brow release, and the `16 mm` DUPLO connector on your exact printer and PLA.

![First-print fit plate R2 CAD render](images/04-fit-plate.png)
*High-contrast Blender CAD render of exact `R2` fit-plate STLs — not a photograph of printed PLA. Zero non-printed horn reference meshes are included on any print plate.*

## Saved Snapmaker U1 Generic PLA Slice (`0.4 mm` Nozzle, `0.20 mm` PLA)

- **Saved U1 machine-specific slice:** [`print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf`](print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf) (privacy-audited, MD5-verified, `--info` accepted; manifest in [`u1-sliced-manifest.json`](print/u1-sliced/u1-sliced-manifest.json))
- **Neutral geometry-only archive:** [`print/fit-plate-r2.3mf`](print/fit-plate-r2.3mf) (`0` G-code, `0` credentials)
- **Measured in `Snapmaker_Orca-01.10.01.50` (`Snapmaker U1 (0.4 nozzle)` · `0.20mm Standard` · stock `Generic PLA @U1 0.4 nozzle` [`220 °C` nozzle, `65 °C` Textured PEI Plate, `12 mm³/s` max volumetric flow] · `3` walls · `15%` infill · Supports OFF · Brim OFF):**
  - **`7` objects** · **`114` layers** (`max Z = 22.8 mm`) · **`52.81 g` (`17.71 m`) PLA** · **`1h 49m 31s`** · **`0.0 mm` support**
  - Preserved stock slicer advisory: `bed_temperature_too_high_than_filament` (`65 °C` Textured PEI > `45 °C` PLA vitrification, unmodified from stock Generic PLA profile).
  - Saved G-code layer/bridge/label inspection sheet: [`verification/u1-gcode-fit-plate-layers.png`](verification/u1-gcode-fit-plate-layers.png) (confirms `0` segments across the 3 empty `0.60 mm` air-gap layers `Z = 3.80..4.20 mm` above the `PIP R2` brows and anchored straight bridges at `Z = 4.40 mm`).

| Molded ID | STL File | Purpose & Clearances | U1 Generic PLA Mass | U1 Time |
| --- | --- | --- | ---: | ---: |
| **`PKT R2`** | [`fit_pockets.stl`](print/fit_pockets.stl) | 3 roomy SG90 pockets (`P.40/T.8`, **`P.75/T1.5` default**, `P1.1/T2.2`), `11.2 mm` rear plug slot, lower external glue windows, optional gentle ear tab on `P.75` (`1.02%` analytical strain) | `24.87 g` | `48m 18s` |
| **`S1 R2` / `S2 R2`** | [`shim_wedge_s1.stl`](print/shim_wedge_s1.stl) · [`shim_wedge_s2.stl`](print/shim_wedge_s2.stl) | Separate drop-in tapered wedge shims (`0.6–1.2 mm`, `1.0–1.8 mm`) to snug undersized clones without glue | `1.06 g` | `5m 28s` |
| **`HRN R2`** | [`fit_horns.stl`](print/fit_horns.stl) | Supplied stock single-arm (`S.40`, `S.60` per side — primary R2 horn!) & double-arm (`D.55`) capture channels + `Ø5.8 mm` center screw bores | `8.71 g` | `16m 39s` |
| **`PIP R2`** | [`fit_pip_pivot.stl`](print/fit_pip_pivot.stl) | 3-body print-in-place dual `360°` chevron pivot + radial fork-and-pin brow coupler (`G.45 R2` = `0.45 mm` radial / `0.60 mm` axial gap) | `11.35 g` | `25m 36s` |
| **`DB2 R2` / `DP2 R2`** | [`fit_duplo_base.stl`](print/fit_duplo_base.stl) · [`fit_duplo_plate.stl`](print/fit_duplo_plate.stl) | Unmodified `cfinke/LEGO.scad` (MIT) `2×2` `16 mm` DUPLO stud & socket comparator | `7.10 g` | `19m 35s` |

## Nominal Design Envelope & Per-Side vs. Total Clearances (Owner Units Unverified)

Design nominal body is `23.0 × 12.5 mm` (spanning TowerPro `23.0 × 12.2 mm` and Manuals.plus `B07MLR1498` `12.7 mm` width; see [`verification/dimensions-and-sources.json`](verification/dimensions-and-sources.json) for per-parameter provenance):
- **`P.40` (`T.8`):** `+0.40 mm/side` (`+0.80 mm` total → `23.80 × 13.30 mm`)
- **`P.75` (`T1.5` — default in full prototype):** `+0.75 mm/side` (`+1.50 mm` total → `24.50 × 14.00 mm`)
- **`P1.1` (`T2.2`):** `+1.10 mm/side` (`+2.20 mm` total → `25.20 × 14.70 mm`)

## Manual Physical Acceptance Checklist (Unpowered / Soft Surface)

1. **Case, plug & shim fit (`PKT R2` + `S1 R2`/`S2 R2`):** Thread your SG90's full 3-pin plug through the `11.2 mm` rear slot and seat the motor into `P.75` without forcing or crushing the case. Try snugging it with `S1 R2` or `S2 R2`, and verify clear access to the lower external hot-glue windows well below the gearhead seam and shaft. If `P.75` is tight, test `P1.1` and adjust `pocket_c_default` in [`cad/sg90_params.scad`](cad/sg90_params.scad).
2. **Supplied stock horn capture (`HRN R2`):** Test your **original supplied white single-arm horn** (used on all three axes in `R2`) in `S.40` and `S.60` (and double-arm in `D.55`). Confirm reversible insertion/removal without trimming the horn, low play, and clear screwdriver access for the servo's own center spline screw.
3. **Print-in-place pivot release (`PIP R2`):** Over a soft surface, gently wiggle Left & Right arms until both `360°` chevron pivots break free cleanly (`0` supports, `0` breakaway ties) and move symmetrically across `±25°` via the nose fork-and-pin coupler.
4. **Large connector feel (`DB2 R2` + `DP2 R2`):** Snap `DP2 R2` onto `DB2 R2` and check hold/separation force over a soft surface.
5. **Proceed gate:** Only after steps 1–4 pass by hand should you print [`print/u1-sliced/prototype-full-r2-u1-generic-pla.gcode.3mf`](print/u1-sliced/prototype-full-r2-u1-generic-pla.gcode.3mf) (`149.18 g`, `4h 52m 14s`, Supports OFF). Do **not** power servos until every assembled joint moves freely by hand; when ready, use a separate regulated `5 V` supply with common GND, center all 3 servos (`90° / 1500 µs`) before attaching horns, and begin limited motion trials at `±10°`.
