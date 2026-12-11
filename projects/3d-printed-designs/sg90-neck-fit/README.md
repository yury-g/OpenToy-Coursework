# Three-SG90 Roomy-Pocket Desktop Face Prototype (`R2`)

[← 3D printed designs](../README.md) · [Print First Guide](PRINT-FIRST.md) · [Engineering & Verification Result](RESULT.md) · [Independent review](verification/REVIEW.md) · [Interactive 3D Viewer (GitHub Pages)](https://yury-g.github.io/OpenToy-Coursework/sg90-neck-fit/) ([local HTML](viewer/index.html))

A lightweight desktop expressive head using **three owner-owned blue/gold-label Beffkkip SG90 9g micro servos** — **Yaw** (`±45°`), **Pitch** (`±25°`), and **symmetric print-in-place linked eyebrows** (`±25°` determined V ↔ neutral ↔ curious arch) — coupled strictly to the owner's **original supplied white single-arm stock horns** (`H1`, `H2`, `H3`). No display, camera, printed spline, or servo case screws are used.

> [!IMPORTANT]
> **Verification boundary (`2026-12-11`):** **CAD, scoped mate masks (`0.00 mm³` outside bounds), `338`-check operating sweep, dense drop/twist/rotation/horn/full-plug servicing routes, `4/4` negative blocker controls, and saved Snapmaker U1 `Generic PLA` `.gcode.3mf` slicing + G-code layer/bridge/label checks PASSED. Physical PLA printing, Beffkkip clone dimensions, `16 mm` DUPLO clutch force, PLA friction/creep, and live powered motion are NOT YET TESTED.** Start with [`PRINT-FIRST.md`](PRINT-FIRST.md).

## Visual Overview (High-Contrast Blender CAD Simulations & Saved G-Code Inspection)

| Assembled Front (`R2`) | Assembled Rear (`R2`) |
| --- | --- |
| ![Assembled front R2 CAD render](images/01-assembled-front.png) | ![Assembled rear R2 CAD render](images/02-assembled-rear.png) |
| **Exploded 3 Functional Modules (5 Structural Prints)** | **Coordinated Motion Sweep (`R2`)** |
| ![Exploded modules R2 CAD render](images/03-exploded-modules.png) | ![Coordinated motion sweep R2 GIF](images/06-motion-sweep.gif) |
| **First-Print Fit Plate (`R2`)** | **Full Prototype Plate (`R2`)** |
| ![First-print fit plate R2 CAD render](images/04-fit-plate.png) | ![Full prototype plate R2 CAD render](images/05-print-plate-full.png) |
| **Saved U1 Generic PLA G-Code — Fit Plate Layers & Labels** | **Saved U1 Generic PLA G-Code — Prototype PIP Air Gaps & Bridges** |
| ![Saved U1 G-code fit plate layers](verification/u1-gcode-fit-plate-layers.png) | ![Saved U1 G-code prototype PIP and bridges](verification/u1-gcode-prototype-pip-and-bridges.png) |

*Top 6 visuals are headless Blender CAD simulations of exact exported STLs (colors distinguish parts; print in one PLA filament). Bottom 2 sheets are actual nozzle centerlines parsed from the saved `.gcode.3mf` files on disk. None are photographs of printed parts.*

---

## Functional Modules vs. Actual Printed Pieces

To keep assembly minimal while achieving **`0` supports and `0` breakaway ties** on every part, the design organizes into **3 functional modules** built from **5 structural PLA prints** (`F1 R2` prints `3` captive bodies in place) plus **4 separate removable wedge shims** (`9` total printable objects on the full plate; **`0` reference horn meshes** on any print plate):

1. **Module 1 — Yaw Base (`B1 R2` + `Y1 R2`):**
   - `B1 R2` ([`m1a_base.stl`](print/m1a_base.stl)) has an **open-bottom roomy Servo 1 cradle (`+0.75 mm/side`)** with `45°` internal ear stops, an `11.2 mm` open-bottom rear plug corridor, and lower external hot-glue windows.
   - `Y1 R2` ([`m1b_yaw_turn.stl`](print/m1b_yaw_turn.stl)) drops onto `B1 R2` at `+90°` and twists to `0°` under `45°` bayonet ledges (axially captive across `±55°`; **no fixed mechanical hard stop at `±45°`** so `+90°` disassembly stays open; travel limited in software/manual testing). Rides on a `Ø54 mm` thrust track designed to carry vertical/radial loads once seated, reducing load on the SG90 shaft. Top carries `2×2` `16 mm` DUPLO male studs and a `Ø6.0 mm` screwdriver bore.
2. **Module 2 — Pitch Neck (`N1 R2` + `P1 R2`):**
   - `N1 R2` ([`m2a_neck_yoke.stl`](print/m2a_neck_yoke.stl)) snaps onto `Y1 R2`'s `2×2` DUPLO studs and carries dual keyed C-cup pitch bearings plus an outboard `45°` open-top Pitch Servo cradle with an `11.4 × 11.2 mm` bottom plug chute.
   - `P1 R2` ([`m2b_pitch_carrier.stl`](print/m2b_pitch_carrier.stl)) carries outboard double-D keyed trunnions (drop-in at `+90°` nose-up, axially captive across `±40°`; **no fixed mechanical stop at `±25°`**; dual-sided support bearings opposite the driven horn carry head weight once seated to reduce shaft cantilever load), an **open-top vertical single-arm horn slot**, a straight-through `Ø6.4 mm` screwdriver bore, and front `2×2` `16 mm` DUPLO male studs.
3. **Module 3 — Print-in-Place Expressive Face (`F1 R2`):**
   - `F1 R2` ([`m3_face_brow_pip.stl`](print/m3_face_brow_pip.stl)) prints **face-down as 1 combined print-in-place object containing `3` watertight bodies (`FACE_BODY` + `BROW_L` + `BROW_R`)** with `Supports OFF` and `0` breakaway ties.
   - Both brows pivot in full `360°` captive `45°` chevron bearings (`0.45 mm` radial / `0.60 mm` 3-layer axial clearance) linked by a symmetric radial fork-and-pin nose coupler. Rear carries a `2×2` `16 mm` DUPLO socket and an open-back Expression Servo cradle.

---

## Print Files & Saved Snapmaker U1 `Generic PLA` Slices (`0.4 mm` Nozzle, `0.20 mm` Layers)

Sliced headlessly with `Snapmaker_Orca-01.10.01.50` using stock **`Generic PLA @U1 0.4 nozzle`** (`220 °C` nozzle, `65 °C` Textured PEI Plate, `12 mm³/s` max volumetric speed), `3` walls, `15%` infill, **Supports OFF**, **Brim OFF** (no printer send performed; stock advisory `bed_temperature_too_high_than_filament` preserved unmodified):

| Plate | Saved U1 `.gcode.3mf` | Neutral Geometry `.3mf` | Objects | Layers | Generic PLA | Est. Time | Supports |
| --- | --- | --- | ---: | ---: | ---: | ---: | --- |
| **Fit Plate (`R2`)** *(Print First)* | [`fit-plate-r2-u1-generic-pla.gcode.3mf`](print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf) | [`fit-plate-r2.3mf`](print/fit-plate-r2.3mf) | `7` | `114` | **`52.81 g`** (`17.71 m`) | **`1h 49m 31s`** | `0.0 mm` |
| **Full Prototype (`R2`)** | [`prototype-full-r2-u1-generic-pla.gcode.3mf`](print/u1-sliced/prototype-full-r2-u1-generic-pla.gcode.3mf) | [`prototype-full-r2.3mf`](print/prototype-full-r2.3mf) | `9` (`5` structural + `4` shims) | `366` | **`149.18 g`** (`50.02 m`) | **`4h 52m 14s`** | `0.0 mm` |

Individual structural STLs (all flat at `Z = 0`, Supports OFF): [`m1a_base.stl`](print/m1a_base.stl) (`55.01 g`, `1h 27m 46s`) · [`m1b_yaw_turn.stl`](print/m1b_yaw_turn.stl) (`14.90 g`, `30m 44s`) · [`m2a_neck_yoke.stl`](print/m2a_neck_yoke.stl) (`35.87 g`, `1h 22m 57s`) · [`m2b_pitch_carrier.stl`](print/m2b_pitch_carrier.stl) (`10.62 g`, `22m 58s`) · [`m3_face_brow_pip.stl`](print/m3_face_brow_pip.stl) (`30.98 g`, `1h 8m 43s`, **do not split!**) · [`shim_wedge_s1.stl`](print/shim_wedge_s1.stl) (`0.45 g`) · [`shim_wedge_s2.stl`](print/shim_wedge_s2.stl) (`0.61 g`).

---

## Minimal Non-Printed Parts Inventory

- **3× SG90 9g micro servos** (owner's blue/gold-label Beffkkip units; exact clone dimensions unmeasured)
- **3× original supplied white single-arm stock horns** (`H1` Yaw, `H2` Pitch, `H3` Linked Eyebrows — **never printed**)
- **3× original supplied servo center spline screws (typically ~M2)** — **disclosed explicitly:** while the printed capture channels require zero wing bolts/nuts and zero case screws, **each servo's supplied center spline screw remains recommended/necessary for positive axial spline retention**.
- **Optional:** removable hot-glue tack strictly at the lower external glue windows if preferred over the printed `S1 R2`/`S2 R2` wedge shims.

---

## Zero-Spline-Twist Assembly & Servicing Sequence

1. **Free `F1 R2` print-in-place brows by hand (unpowered)** until both `360°` chevron pivots and the nose fork-and-pin coupler move smoothly across `±25°`.
2. **Assemble the empty 3-module frame first (no servos installed yet):**
   - Drop `Y1 R2` at `+90°` onto `B1 R2` and twist to `0°`; verify smooth spin.
   - Snap `N1 R2` onto `Y1 R2`'s `2×2` DUPLO studs.
   - Tilt `P1 R2` `+90°` nose-up, drop its double-D trunnions into `N1 R2`'s keyed C-cups, level to `0°`, and verify smooth pitch.
   - Snap `F1 R2` onto `P1 R2`'s front `2×2` DUPLO studs.
3. **Center servos on the bench & attach supplied single-arm horns BEFORE insertion:**
   - Power all three SG90 servos from a **separate regulated `5 V` supply** sharing **common GND** with your chosen microcontroller (controller & supply unselected; verify `3.3 V` vs `5 V` PWM logic threshold on your units). Command neutral center (`90° / 1500 µs`).
   - Attach one supplied **single-arm stock horn** to each servo pointing **straight back over the servo body** and tighten its center spline screw in open air.
4. **Straight-line servo + horn insertion (zero spline twisting; reversible without disassembling the frame):**
   - **Yaw (Servo 1 + `H1`):** Thread 3-pin plug out `B1 R2`'s open rear tunnel and slide Servo 1 + `H1` straight **UP (`+Z`)** through `B1 R2`'s open bottom pocket until the ears seat against the `45°` stops and `H1` enters `Y1 R2`'s underside slot. Snug with `S1 R2`/`S2 R2` or lower external glue tack. (In-place screw access also exists via `Y1 R2`'s top `Ø6.0 mm` bore with `N1 R2` unsnapped.)
   - **Pitch (Servo 2 + `H2`):** Thread 3-pin plug straight down through `N1 R2`'s bottom chute and lower Servo 2 + `H2` straight **DOWN (`-Z`)** into `N1 R2`'s open-top cradle while `H2` slides down into `P1 R2`'s open-top vertical horn slot. (Straight-through `Ø6.4 mm` axis bore also clears a `Ø4.8 mm` screwdriver with `N1`/`P1`/`F1` assembled.)
   - **Expression (Servo 3 + `H3`):** Thread 3-pin plug out `F1 R2`'s `+X` rear slot and slide Servo 3 + `H3` straight **FORWARD (`+Y`)** into `F1 R2`'s open-back cradle while `H3` seats in Left Brow's rear `+X` crank. (Front `Ø5.4 mm` bore clears a screwdriver through Left Brow with all modules assembled.)
   - Leave loose wire service loops between `F1 → N1 → B1`.
5. **Limited-motion bench trial:** Begin with `±10°` software limits and slow ramps, verify zero cable drag or binding, then widen gradually toward conservative targets: **Yaw `±45°`**, **Pitch `±25°`**, **Eyebrows `±25°`**.

---

## Re-Run Verification, Slicing & Renders

```sh
uv run --offline --with trimesh --with scipy --with manifold3d --with numpy \
  python3 projects/3d-printed-designs/sg90-neck-fit/source/build_and_verify.py
uv run --offline --with trimesh --with scipy --with numpy --with pillow \
  python3 projects/3d-printed-designs/sg90-neck-fit/source/slice_verify.py
uv run --offline --with trimesh --with scipy --with manifold3d --with numpy \
  python3 projects/3d-printed-designs/sg90-neck-fit/source/build_and_verify.py
uv run --offline --with pillow \
  python3 projects/3d-printed-designs/sg90-neck-fit/source/render_previews.py
```

## Sources & Third-Party Licenses

- **`16 mm` DUPLO connector:** Unmodified `LEGO.scad` by Christopher Finke (MIT, [`licenses/LEGO.scad-MIT.txt`](licenses/LEGO.scad-MIT.txt)).
- **3D Viewer runtime:** Vendored Three.js `0.185.1` + `OrbitControls` (MIT, [`licenses/THREE-LICENSE.txt`](licenses/THREE-LICENSE.txt)).
- **Per-parameter SG90 provenance:** [`verification/dimensions-and-sources.json`](verification/dimensions-and-sources.json) and [`RESULT.md`](RESULT.md).
