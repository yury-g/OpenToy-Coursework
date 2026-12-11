# SG90 Three-Servo Neck & Eyebrow Prototype — Result (`R2`)

**Date:** December 11, 2026
**Revision:** `R2` (correction round resolving coordinator & focused CAD review findings)
**Source:** Parametric CAD and reproduction commands are included in this project.
**Status:** CAD-verified, Snapmaker U1 `Generic PLA` sliced & G-code-audited, Blender-rendered, and browser/Pages-export tested. **Not yet 3D-printed or physically fitted.**

---

## 1. Deliverables & Key Paths

| Category | Exact Repo Paths |
|---|---|
| Parametric CAD | `cad/sg90_params.scad`, `cad/sg90_neck_fit.scad`, `cad/mono_label.scad` |
| Fit plate (print first) | Saved U1 slice: `print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf`<br>Portable geometry-only: `print/fit-plate-r2.3mf`<br>7 individual STLs: `print/fit_pockets.stl` (`PKT R2`), `print/shim_wedge_s1.stl` (`S1 R2`), `print/shim_wedge_s2.stl` (`S2 R2`), `print/fit_horns.stl` (`HRN R2`), `print/fit_pip_pivot.stl` (`PIP R2`), `print/fit_duplo_base.stl` (`DB2 R2`), `print/fit_duplo_plate.stl` (`DP2 R2`) |
| Full prototype (after fit check) | Saved U1 slice: `print/u1-sliced/prototype-full-r2-u1-generic-pla.gcode.3mf`<br>Portable geometry-only: `print/prototype-full-r2.3mf`<br>5 structural STLs + 4 separate shims (`9` plate objects): `print/m1a_base.stl` (`B1 R2`), `print/m1b_yaw_turn.stl` (`Y1 R2`), `print/m2a_neck_yoke.stl` (`N1 R2`), `print/m2b_pitch_carrier.stl` (`P1 R2`), `print/m3_face_brow_pip.stl` (`F1 R2`, `3` print-in-place bodies), plus `2 × S1 R2` and `2 × S2 R2` |
| Slicer manifest & toolpath audits | `print/u1-sliced/u1-sliced-manifest.json`, `verification/slicer-verification.json`, `verification/u1-gcode-fit-plate-layers.png`, `verification/u1-gcode-prototype-pip-and-bridges.png` |
| Geometry, provenance & engineering reports | `verification/geometry-verification.json`, `verification/dimensions-and-sources.json`, `verification/engineering-results.json` |
| Reproducible build/check scripts | `source/build_and_verify.py`, `source/slice_verify.py`, `source/render_previews.py` |
| Visuals (actual CAD meshes) | `images/01-assembled-front.png`, `images/02-assembled-rear.png`, `images/03-exploded-modules.png`, `images/04-fit-plate.png`, `images/05-print-plate-full.png`, `images/06-motion-sweep.gif` |
| Interactive 3D viewer & Pages export | `viewer/index.html`, `viewer/app.js`, `viewer/assets/asm_*.stl` (`16` actual CAD/reference STLs); registered in `tools/build_interactive_viewers.py`, `.github/workflows/publish-viewers.yml`, `docs/INTERACTIVE-VIEWERS.md` |
| User guides & index | `PRINT-FIRST.md`, `README.md`, `projects/3d-printed-designs/README.md` |

All paths above are under `projects/3d-printed-designs/sg90-neck-fit/` unless a repo-root path is shown. **Zero reference servo/horn meshes appear on any print plate.**

---

## 2. Chosen Architecture & `R2` Mechanical Changes

- **3 functional modules across 5 structural printed pieces (+ 4 removable shims):**
  1. **Module 1 — Yaw Base:** `B1 R2` (`m1a_base.stl`) + `Y1 R2` (`m1b_yaw_turn.stl`), joined by a tool-free bayonet twist-lock ring (`+90°` drop-in, axially retained across `±55°`).
  2. **Module 2 — Neck & Pitch Carrier:** `N1 R2` (`m2a_neck_yoke.stl`) + `P1 R2` (`m2b_pitch_carrier.stl`), snapping onto `Y1 R2` via the established `16 mm` 2×2 DUPLO-style interface (`cfinke/LEGO.scad`, MIT) and holding `P1 R2` in outboard double-D keyed C-cup trunnion bearings (`+90°` drop-in, axially retained across `±40°`).
  3. **Module 3 — Face & Linked Eyebrows:** `F1 R2` (`m3_face_brow_pip.stl`), snapping onto `P1 R2` via a vertical 2×2 DUPLO-style interface and printing `3` captive bodies in place (faceplate + `BROW_L` + `BROW_R` with `0.45 mm` radial / `0.60 mm` = 3-layer axial bearing clearance and radial fork-and-pin coupling).
- **Supplied stock single-arm horns (`H1`, `H2`, `H3`) on all 3 axes — zero spline twist, straight-line servicing:**
  - `B1 R2` opens at the bottom (`45°` internal ear stops at `Z = 20.0 mm`, `11.2 mm` rear plug corridor) so pre-centered Servo 1 + pre-mounted `H1` (`-Y`) slide straight UP (`+Z`) into seated `Y1 R2`.
  - `P1 R2` has an open-top vertical horn slot (`H2` `-Z`) and outboard-only trunnions (eliminating an `R1` hidden `216.18 mm³` central trunnion clash with `F1 R2`'s DUPLO wall), so Servo 2 + `H2` slide straight DOWN (`-Z`) into seated `N1 R2` + `P1 R2` + `F1 R2`.
  - `F1 R2`'s `BROW_L` rear crank sits at `+X` over Servo 3's body with a `45°`-vaulted side relief, so Servo 3 + `H3` (`+X`) slide straight FORWARD (`+Y`) from the open back while `F1 R2` stays snapped onto `P1 R2`.
- **Roomy screwless servo pockets (`+0.75 mm/side` default):** Designed for wedge shims (`S1 R2`, `S2 R2`) or small external lower hot-glue tack zones isolated from shafts, horns, servo case seams, and PIP moving gaps. No case-mounting screws.
- **Stock horn center screw disclosure:** Printed horn slots transfer torque around the arm, but **each servo's own stock center spline screw remains recommended/necessary for positive axial retention**. Do not claim secure screwless horn retention.
- **Truthful stops & load paths:** Yaw (`±45°`) and Pitch (`±25°`) have **no fixed mechanical hard stops** at operating limits so `+90°` tool-free assembly stays open; limits are enforced by software/manual control while bearings stay axially captive through `±55°` / `±40°`. Bearing rings/trunnions are the **intended** primary load path once properly seated and aligned, not a proven zero-shaft-load guarantee prior to physical print testing.

---

## 3. Commands Run & Verified Results (`R2`)

| Check | Command | Result |
|---|---|---|
| OpenSCAD build + watertightness + scoped mate masks + sampled sweep + dense routes + negative controls + CG/inertia | `uv run --offline --with trimesh --with scipy --with manifold3d --with numpy python3 projects/3d-printed-designs/sg90-neck-fit/source/build_and_verify.py` | **PASS (exit 0)** — `28/28` watertight positive-volume STLs (`1` component single parts, `3` components `PIP R2` & `F1 R2`, all print parts grounded at `z_min = 0`). Outside scoped mate masks: `0.0000 mm³` (both DUPLO joints `0.0000 mm³` total). Sampled sweep: `0/338` collisions. Dense drop/twist routes (`29` + `47` Yaw steps; `27` + `41` Pitch steps): `0` hits. Straight-line pre-mounted servo+horn servicing (`25` steps × 3 axes with neighbors): `0` hits. Full `8.2 × 3.0 × 14.5 mm` 3-pin plug routes (3 axes): `0` hits. Screwdriver `Ø4.8 mm` probes: `0.0 mm³` (3 axes). Negative blocker controls: `4/4` detected (`52.121`, `40.0`, `64.0`, `128.0 mm³`). |
| Snapmaker U1 Generic PLA slicing + neutral `.3mf` + saved `.gcode.3mf` + privacy/MD5/toolpath audit | `uv run --offline --with trimesh --with scipy --with numpy --with pillow python3 projects/3d-printed-designs/sg90-neck-fit/source/slice_verify.py` | **PASS (exit 0)** — `Snapmaker_Orca-01.10.01.50`, `Snapmaker U1 (0.4 nozzle)`, `0.20mm Standard @Snapmaker U1 (0.4 nozzle)`, `Generic PLA @U1 0.4 nozzle` (`GFSL991`, `220 °C` / `65 °C` Textured PEI, `12 mm³/s`, 3 walls, 15% infill, Supports OFF, Brim OFF). Stock advisory preserved: `bed_temperature_too_high_than_filament`. Privacy audit: `0` `/Users/` leaks, MD5 verified, `--info` passed. G-code audit confirmed `0` segments in 3-layer PIP air gap (`Z = 3.80..4.20 mm`), `31` bridge segments at `Z = 4.40 mm`, `0` segments closing `B1 R2` bottom (`Z = 0.20 mm`), `151` `PKT R2` label segments at `Z = 3.00 mm`. |
| High-contrast Blender stills + 36-frame motion GIF | `/Applications/Blender.app/Contents/MacOS/Blender --background --python projects/3d-printed-designs/sg90-neck-fit/source/render_previews.py` | **PASS (exit 0)** — Generated `01..05.png` (slate backdrop, `exposure = -0.35`, title + color/ID legend) and `06-motion-sweep.gif` (`1926.9 KB`). Visually inspected all 5 PNGs and both G-code audit PNGs. |
| Existing Pages viewer export + live loopback HTTP check | `TMP=$(mktemp -d) && python3 tools/build_interactive_viewers.py --output "$TMP"` + loopback `http.server` fetch | **PASS (exit 0)** — `Exported 20 viewer pages; local links passed.`; `13/13` `/sg90-neck-fit/` viewer, asset, and download URLs returned HTTP `200`. |

---

## 4. First-Print & Full-Plate Slicer Metrics (Snapmaker U1, Generic PLA, 0.4 mm / 0.20 mm)

| Plate (Saved Machine-Specific `.gcode.3mf`) | Objects | Layers / Max Z | Filament | Est. Time | Supports / Brim |
|---|---:|---:|---:|---:|---|
| **First print:** `print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf` (`52.81 g` / `1h 49m 31s`) | `7` | `114` / `22.8 mm` | **`52.81 g`** (`17.71 m`) | **`1h 49m 31s`** | OFF (`0.0 mm`) / OFF |
| **Full prototype:** `print/u1-sliced/prototype-full-r2-u1-generic-pla.gcode.3mf` | `9` (`5` structural + `4` shims) | `366` / `73.2 mm` | **`149.18 g`** (`50.02 m`) | **`4h 52m 14s`** | OFF (`0.0 mm`) / OFF |

Individual U1 Generic PLA sliced masses: `fit_pockets.stl` `24.87 g` (`48m 18s`), `shim_wedge_s1.stl` `0.45 g` (`2m 27s`), `shim_wedge_s2.stl` `0.61 g` (`3m 1s`), `fit_horns.stl` `8.71 g` (`16m 39s`), `fit_pip_pivot.stl` `11.35 g` (`25m 36s`), `fit_duplo_base.stl` `3.31 g` (`8m 55s`), `fit_duplo_plate.stl` `3.79 g` (`10m 40s`); structural prints `m1a_base.stl` `55.01 g` (`1h 27m 46s`), `m1b_yaw_turn.stl` `14.90 g` (`30m 44s`), `m2a_neck_yoke.stl` `35.87 g` (`1h 22m 57s`), `m2b_pitch_carrier.stl` `10.62 g` (`22m 58s`), `m3_face_brow_pip.stl` `30.98 g` (`1h 8m 43s`).

---

## 5. Sensitivity-Bounded CG & Torque Summary (Planning Heuristics Only)

Using geometry-derived inertia (`trimesh.moment_inertia` + parallel-axis theorem), explicit servo/horn/wire offsets, and plain-bearing friction sensitivity (`μ = 0.20..0.50` + `0.08 kg·cm` unmeasured startup reserve):

| Sensitivity Case | Yaw / Pitch / Brow Stage Mass | Pitch CG rel. axis `(X, Y, Z)` / `r_yz` | Planning Budget at `μ = 0.50` `[Yaw, Pitch, Brow]` |
|---|---|---|---|
| 100%-solid PLA + `12 g` servo (`B07MLR1498` table) + `1.5 g` horn + `4 g` wire @ `+15 mm` fwd | `201.28 / 86.20 / 3.56 g` | `(-3.90, +2.25, +1.67) mm` / `2.80 mm` | `[0.3802, 0.1308, 0.0817] kg·cm` |
| 100%-solid PLA + `12 g` servo + wire @ `-15 mm` rear | `201.28 / 86.20 / 3.56 g` | `(-3.90, +0.86, +1.67) mm` / `1.87 mm` | `[0.3802, 0.1200, 0.0817] kg·cm` |
| Saved U1 Generic PLA sliced mass + `12 g` servo + wire @ `+15 mm` fwd | `127.38 / 60.61 / 2.77 g` | `(-4.54, +0.95, +3.16) mm` / `3.30 mm` | `[0.2701, 0.1124, 0.0814] kg·cm` |
| Saved U1 Generic PLA sliced mass + `9 g` TowerPro ref + `1 g` horn + `3 g` wire @ `-8 mm` | `118.38 / 55.61 / 2.27 g` | `(-4.02, +0.51, +2.17) mm` / `2.23 mm` | `[0.2565, 0.1052, 0.0811] kg·cm` |

Reference stall figures (`manuals.plus/asin/B07MLR1498` table: `1.2–1.4 kg·cm` stall, `12 g`; `towerpro.com.tw/product/sg90-7/`: `1.8 kg·cm` stall at `4.8 V`, `9 g`) are **not** continuous safe operating ratings. CAD cannot certify real PLA friction, creep, wire drag, or clone motor continuous torque.

---

## 6. Unresolved Physical Measurements & Acceptance Steps

**Unverified until physical test with owner's actual Beffkkip blue/gold-label SG90 units (no calipers required):**
- Actual servo body envelope, ear flange span/thickness/height, shaft diameter/offset/height, supplied single-arm horn width/thickness/boss diameter, and 3-pin plug width/thickness (`verification/dimensions-and-sources.json` logs exact source vs assumption per parameter).
- Actual PLA print-in-place eyebrow breakaway (`PIP R2`, `F1 R2`), `16 mm` 2×2 DUPLO clutch force (`DB2 R2` + `DP2 R2`), wedge shim retention (`S1 R2`/`S2 R2`), and smooth hand-rotated joint motion.

**Manual acceptance sequence (unpowered first; zero hardware touched by this worker):**
1. Slice or print `fit-plate-r2-u1-generic-pla.gcode.3mf` (`52.81 g`, `1h 49m 31s`) in ordinary PLA.
2. Check actual servo + 3-pin plug insertion without forcing in `PKT R2` (`P.40`, `P.75`, `P1.1`), wedge with `S1 R2`/`S2 R2` (or note if lower external hot-glue tack is preferred), and confirm zero glue risk near shaft/seams.
3. Test supplied white single-arm horn fit and removal in `HRN R2` (`S.40`, `S.60`).
4. Break free `PIP R2` by hand and confirm smooth coupled brow swing; snap/unsnap `DB2 R2` + `DP2 R2` over a soft surface.
5. Only after the fit plate passes (or `sg90_params.scad` is adjusted for any pocket/horn delta), print the full prototype plate, verify every joint by hand unpowered, center all 3 servos on a separately rated `5 V` supply with common ground before mounting horns, and test slow limited motion within `Yaw ±45°`, `Pitch ±25°`, `Brow ±25°`.

---

## 7. Key Artifact SHA-256 Hashes (`R2`)

| File | SHA-256 |
|---|---|
| `cad/sg90_params.scad` | `c318a68e8fa657f57bef6a965a3518c18e0ff9911d2c0ff8be9c326320214212` |
| `cad/sg90_neck_fit.scad` | `86aa25c288c89c0f20df712ea9fe5ed35fc482fc73fd6ad56a819b3fb5982ae2` |
| `source/build_and_verify.py` | `a39c413789313a9bafdac4083c9803564be3f6ec225ef47a0e7388640450e873` |
| `source/slice_verify.py` | `810f7d8ac5c2b7c8f231b50ce0d5c1de4ea9b78d1aa10100276a17e9cde9dd63` |
| `print/fit-plate-r2.3mf` | `323a41a85ecd7943aaf2f26678ee5750b2097e13ec00033a13bd5ab1d39920e4` |
| `print/prototype-full-r2.3mf` | `b48389ffb9d87bb6cd6008e318dec442251ec27cc16f0249d14034e6c0ccf903` |
| `print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf` | `f93af5a8716ae5ba2ac7277e8adc907e57da675b25f2add2ae536d3a4661ca35` |
| `print/u1-sliced/prototype-full-r2-u1-generic-pla.gcode.3mf` | `a0a19d76f53d4c2f9110593a59d0a865d35271b703c2e793a8ecdce0d7cf7653` |
| `verification/u1-gcode-fit-plate-layers.png` | `d5fc35511ec0eb7ee03dc887ceb4445fa9c4c7169d24b93ff799fa89a0cdefff` |
| `verification/u1-gcode-prototype-pip-and-bridges.png` | `3ba8eeadfa6538521eaf23c9d7414d0459cd2f5ded7b3a1ccf21372fa5d11f39` |
| `viewer/index.html` | `1c3e7699766eef87fdaedbea04d9ad45885071ed9eed57c04e1ced5d3c04be30` |
| `viewer/app.js` | `8fce45b518a96e5ff3722866cfbbb7f1320d0767cd8c95c9e5dfb92d59257d60` |

---

## 8. Process State

- **Hardware / printer / USB / firmware actions:** NONE.
- **Review:** See [independent review and browser checks](verification/REVIEW.md).
- **Background jobs:** None running; all locks released.
