# One-Piece Six-Screen Faceplate (`X6F R2`) — Mechanical & Slicer Review Closure Record

[One-piece `R2` guide](../README.md) · [Geometry verification (`JSON`)](geometry-verification.json) · [Strain & clearance report (`JSON`)](strain-and-clearance-report.json) · [Slicer verification (`JSON`)](slicer-verification.json) · [SHA-256 manifest](sha256.json)

This public verification note records closure of the mechanical review items (`M1–M4` and follow-up `C1`, `C2`, and G-code bridge-layer Z consistency) on the single-piece **`X6F R2`** faceplate (`cad/xiao_six_screen_onepiece.scad`, `172.0 × 204.0 × 16.0 mm`, `1` connected watertight shell, `0` screws, `0` loose clamps or shims). Physical print quality, under-beam bridge freedom, snap holding force, long-term PLA creep, cyclic fatigue, and live board fit remain **Not tested**.

---

## 1. Closed review items (`M1–M4`) preserved by automated regressions

- **`M1` → `C1` (Doubly anchored planar XY bridge-spring boundary conditions & screening target):**
  - Replaced cantilever/overshoot beam assumptions with the fixed-guided half-span formula plus rigid-anchor axial membrane extension:
    $$\varepsilon_{\text{total}}(\delta) = \frac{12\,t\,\delta}{L_{\text{eff}}^2} + 2.4\left(\frac{\delta}{L_{\text{eff}}}\right)^2, \quad L_{\text{eff}} = L_{\text{span}} - 2\,r_{\text{root}} - w_{\text{mid}}$$
    excluding both `r_root = 1.20 mm` outward root fillets and the `w_mid = 1.80–2.20 mm` central jaw/paddle neck.
  - Pinned a negative regression against the initial `R2` draft parameters (`17.6 / 16.0 / 15.6 mm` spans, `t = 1.05 mm`), confirming those earlier spans yield `2.38%–4.07%` strain and are rejected.
- **`M2` (Lip underside clearance across maximum PCB thickness):**
  - Every retaining lip polygon starts at `(v = +0.02 mm, Z = z_pcb_top_max + 0.06 mm)` and rises outward/upward across `v <= 0`, keeping `Z >= z_pcb_top_max + 0.078 mm` everywhere over the PCB (`0.000000 mm³` interference at `1.38 mm` OLED, `1.72 mm` Mux, and `1.36 mm` XIAO thickness ceilings; `0.00 mm` nominal seated deflection).
- **`M3` (Glass/FPC pocket margins under combined rigid-body drift and yaw):**
  - Widened the central front pockets (`sm_pad_y_in = 10.35 mm` + widened `Z < 4.20 mm` X glass arm on `0.96"` bays; `13.60 mm` central Y glass pocket with bare-end `±Y` guides placed outside `[-14.15 .. +18.72] mm` on `0.91"` mouth bays) so bare PCB edges contact rigid PCB stops before glass, front FPC folds, or header solder pins can touch plastic across all `297` sampled `(W, H, T, dx, dy, yaw)` poses per bay.
- **`M4` (XIAO max-length rear rest clearance & tilt-relieved bare-corner toe hoods):**
  - Moved the unstressed rear `+X` rest face to `X = -61.68 mm` (`+0.12 mm` clear of a `21.05 mm` max-length XIAO seated against `X = -82.85 mm`) and relieved the two `0.76 mm` bare-corner `-X` toe hoods (`-0.38 mm` inner relief pocket starting at `Z = 6.44 mm`, `Z_clear = 7.72 mm`) to admit a `13–14.5°` rear-up staged tilt.

---

## 2. Final closure items (`C1`, `C2`, and G-code bridge-layer Z consistency)

### `C1` — Maximum required flex demand (`trajectory` + `zero-wall-buffer drift`) within `<= 1.00%` project screening target

- **Finding closed:** An intermediate check evaluated release strain at the *centered* max-size board gap while allowing boards to drift to `0.000–0.015 mm` from the opposite stop wall (`> 1.00%` on Mouth and Mux) and while using `0.660 mm` rear-latch travel along XIAO's staged-tilt trajectory.
- **Resolution:** Lengthened the five spring spans to **`34.20–35.60 mm`** (`L_eff = 29.80–31.00 mm`, `t = 0.86 mm` two-wall ribbon) and tuned `mn_lip_ext = 0.60 mm`, `mux_lip_ext = 0.58 mm`, and `xiao_lip_ext = 0.60 mm` (preserving `>= +0.20 mm` min-board extreme-shift retention overlap on every bay). `source/build_and_verify.py` now sets
  $$\delta_{\text{worst}} = \max\!\big(\delta_{\text{trajectory}},\; \text{lip\_ext} + 0.08\text{ mm at } g_{\text{wall}} = 0.000\text{ mm}\big)$$
  and asserts `total_strain_pct(delta_worst) <= 1.00%` across all five families:

| Latch family (`count`) | Span / $L_{\text{eff}}$ (`mm`) | Lip (`mm`) | Nominal centered $\delta$ → strain | Worst drift (`g = 0`) / trajectory $\delta_{\text{worst}}$ → strain | `0.84 mm` physical backstop strain |
| --- | --- | --- | --- | --- | --- |
| **Large `1.30"` (`4×`)** | `34.60` / `30.00` | `0.62` | `0.505 mm` (`0.585` w/ `0.08`) → **`0.762%`** | `0.700 mm` → **`0.933%`** (`<= 1.00%`) | **`1.151%`** |
| **Small `0.96"` (`4×`)** | `35.60` / `31.00` | `0.66` | `0.530 mm` (`0.610` w/ `0.08`) → **`0.748%`** | `0.740 mm` → **`0.931%`** (`<= 1.00%`) | **`1.078%`** |
| **Mouth `0.91"` (`4×`)** | `34.20` / `30.00` | `0.60` | `0.480 mm` (`0.560` w/ `0.08`) → **`0.726%`** | `0.680 mm` → **`0.903%`** (`<= 1.00%`) | **`1.151%`** |
| **Qwiic Mux (`2×`)** | `34.40` / `29.80` | `0.58` | `0.465 mm` (`0.545` w/ `0.08`) → **`0.714%`** | `0.660 mm` → **`0.885%`** (`<= 1.00%`) | **`1.167%`** |
| **XIAO rear `+X` (`1×`)** | `34.40` / `29.80` | `0.60` | `0.385 mm` (`0.465` w/ `0.08`) → **`0.599%`** | `0.660` traj / `0.680 mm` (`g=0`) → **`0.885%` / `0.915%`** (`<= 1.00%`) | **`1.167%`** |

- **Screening disclaimer:** `1.00%` is an OpenToy analytical screening target for conservative PLA flexure sizing, **not** a certified universal PLA yield/fatigue limit or nonlinear FEA result.

### `C2` — Retained 3D deformed-retainer manifolds & densely pose-interpolated trajectories

- **Finding closed:** Earlier trajectory checks subtracted a relief box around a flexed catch instead of retaining the displaced catch/beam manifold, checked sparse keyframes, and tested `Ø 6.0 mm` finger probes only against the empty plate.
- **Resolution in `source/build_and_verify.py` (`build_deformed_latch_plate`):**
  1. **Zero deleted obstructions (`1` connected manifold throughout):** Anchored root fillets remain stationary on the plate while each active half-span is reconstructed as a `10`-segment (`20` segments per bridge) fixed-guided cubic S-curve ribbon ($w(\xi) = \delta(3\xi^2 - 2\xi^3)$) continuously joined to the exact OpenSCAD mid-span catch lip, stem, and flared release paddle translated by `+\delta`. All 15 latch configurations at the checked near-stop deflection are verified to remain **`1` connected 3D manifold** (`len(p_near.decompose()) == 1`).
  2. **Deformed-arm & `Ø 6.0 mm` finger-probe clearance against all `8` installed boards:** All `15` deformed spring arms pass `0.000000 mm³` interference at `0.82 mm` deflection against both the static plate/backstops and all `8` installed boards + component keepouts, positively engage their `0.84 mm` backstop walls when pushed past `0.84 mm`, and leave unobstructed `Ø 6.0 mm` fingertip/pick access cylinders with all `8` boards installed.
  3. **XIAO `162`-pose densely interpolated 38-solid STEP trajectory:** Linearly interpolates `8` substeps across each of `10` staged-tilt intervals (`81` poses for the nominal `38`-solid Printables STEP assembly + `81` poses for the synthetic max-tolerance `21.05 × 17.93 × 1.36 mm` envelope; max step `0.070 mm` X, `0.265 mm` Z, `0.375°` tilt) with `0.000000 mm³` interference against the retained deformed rear spring, plus an unflexed-latch block regression (`0.839 mm³` collision when unflexed).
  4. **Single-finger `5`-stage sequential OLED prop-and-release (`48` poses/bay × `3` families = `144` poses):** Strictly forbids simultaneous two-latch flexing (`assert not (d1 > 0 and d2 > 0)`), retains full substrate + max glass + header pins/shroud + front FPC + rear SMD keepouts at worst-case `1.38 mm` PCB thickness, verifies hands-free Stage-3 prop resting on unflexed Latch 1's top ramp (eyes tilting `+Y` around `-Y` at `~6.1°`/`7.4°`; horizontal `38 × 12 mm` mouths lifting `-X` around `+X` at `~7.1°`), then flexes Latch 2 alone and lifts clear (`0.000000 mm³` across all `144` poses).
  5. **Mux `37`-pose two-latch release & `0.25 mm` vertical pin-exit extraction:** Retains all `Qwiic_Mux.brd` sockets/SMDs and both deformed springs across `8` flex-open steps and `28` vertical `0.25 mm` extraction steps (`Z_lift = 0.00 .. 7.00 mm`) off the `4` tapered locating pins (`0.000000 mm³`), plus an unflexed-latch block regression (`0.532 mm³`).
- **Discrete-sampling scope limitation:** Dense discrete pose interpolation bounds rigid-body clearance at the sampled intervals; it is **not** a continuous analytical swept-volume proof or a substitute for physical dry-fit testing.

### Saved G-code under-beam air-gap & first bridge-layer Z consistency

- **Nominal CAD geometry:** The unbroken front skin beneath all `15` spring cavities spans `Z_cad = 0.00 .. 1.20 mm`, leaving a **`1.00 mm` nominal vertical CAD air gap (`Z_cad = 1.20 .. 2.20 mm`)** below the `Z_cad = 2.20 mm` spring beam underside.
- **Saved `0.20 mm` Snapmaker U1 G-code (`Metadata/plate_1.gcode` inside `print/u1-sliced/xiao-six-screen-onepiece-u1-generic-pla.gcode.3mf`):**
  - **`Layers 1–6` (`Z_gcode = 0.20 .. 1.20 mm`):** Solid exterior front skin ending with `;TYPE:Top surface` at `Z_gcode = 1.20 mm`.
  - **`Layers 7–11` (`Z_gcode = 1.40, 1.60, 1.80, 2.00, 2.20 mm`):** **`5` consecutive unextruded `0.20 mm` G-code layers** (`0` extruded segments inside all `15` under-beam cavities).
  - **`Layer 12` (`Z_gcode = 2.40 mm`):** **First extruded bridge pass** (`;TYPE:Overhang wall`, depositing the `0.20 mm` filament bead across nominal CAD slab `Z_cad = 2.20 .. 2.40 mm`), anchored into both end roots across all `15` springs.

## Independent final readback

After the corrections, a separate root verification regenerated CAD, saved U1 slicing, renders and manifests in the documented order; all relevant checks and the hardware inventory passed. The final saved layer and glyph sheets were visually inspected. An independent XML traversal compared both one-object 3MFs against the final STL, including native component/build transforms and every triangle: each contains one connected watertight positive-volume mesh. Maximum coordinate differences from serialization were 0.000007 mm for the portable file and 0.000011 mm for the native file. The embedded G-code MD5 matches, and actual saved headers report 120.64 g and 3h 23m 5s. Profile readback confirms U1 0.4 mm, Generic PLA, Textured PEI, 0.20 mm layers, no supports and no brim.

This confirms the published digital artifacts and sampled mechanical checks. It does not add a physical print, measured holding force, or a continuous-motion/FEA claim.
