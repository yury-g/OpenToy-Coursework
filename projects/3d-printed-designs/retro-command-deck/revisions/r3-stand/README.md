# Retro Command Deck (`R3` — Simple Stand-Style Two-Part Console)

[← Retro Command Deck `R1` (Preserved)](../../README.md) · [Folding `R2` History (Preserved)](../r2-folding/README.md) · [Part-ID Manifest](part-ids.json) · [Independent review](verification/INDEPENDENT-REVIEW.md) · [Printable Enclosure Defaults](../../../DESIGN-GUIDELINES.md) · [Waveshare 7" Hardware Guide](../../../../../hardware/waveshare-7/README.md) · [ModMount v0.1 Spec](../../../modular-accessory-mounts/SPEC.md) · [Preserved `R1` 3D Viewer *(R1 fixed console)*](https://yury-g.github.io/OpenToy-Coursework/retro-command-deck/)

> [!IMPORTANT]
> **Owner-Authorized Stand-Style Direction (`2026-12-11` · Revision `R3`):**
> - **Replaces Hinge `R2`:** Simple lightweight **TOP screen holder (`SH1 R3`)** + **BOTTOM open control base (`BS1 R3`)**. **NO hinges, NO pins, NO axles, NO trunnions, NO latches, NO loose printed straps, and NO coupon-first workflow.** `SH1 R3` rests freely at **3 selectable laptop-like angles (`108°`, `116°` nominal, `124°`)** inside `BS1 R3` and lifts straight out with one hand.
> - **Useful Complete First Print FIRST (Plate 1 = `SH1 R3` ONLY):** Prints ONE complete, independently useful standalone 7-inch screen holder upright on its flat `204 × 24.4 mm` desk foot (**`59.03 g` PLA · `2h 20m 38s`**, `587` layers, **`enable_support = 0`**, **Brim OFF** on stock Snapmaker U1 `0.4/0.20 Generic PLA`, `3` walls, `Textured PEI Plate`).
> - **Same-Profile Full 3-Plate Total (`247.05 g` / `8h 40m 36s`, zero coupons):** **`-49.4%` PLA** vs preserved `R1` (`488.26 g` / `13h 24m 50s`) and `-38.16 g` less total PLA than `R2` (`242.62 g` + `42.59 g` coupons) on the exact same stock U1 `Generic PLA` profile (`3` walls, `15%` infill, `0.2/0.2` layers, `enable_support = 0`, `Brim OFF`, `Prime Tower OFF`, `Textured PEI Plate`).
> - **Physical fit, glass stress, factory standoff thread depth, & desk touch stability: `Not tested` (unprinted).** Preserved `R1` and `R2` revisions remain intact. Neutral simulated display artwork (no new firmware).

| Assembled Stand Console (`116°` Nominal) | Plate 1 First Print: Standalone `SH1 R3` (Front & Back) |
| --- | --- |
| [![Stand-Style Command Deck R3 assembled 116 deg perspective CAD render](images/01-r3-stand-assembled-perspective.png)](images/01-r3-stand-assembled-perspective.png) | [![Plate 1 first print SH1 R3 one-piece standalone 7-inch screen holder front and back CAD render](images/02-r3-sh1-front-and-back-standalone.png)](images/02-r3-sh1-front-and-back-standalone.png) |
| **Top Control Layout & 3-Step Stand Cradles** | **True STL Sections: 3 Angles & Integral M3 Retention** |
| [![Stand-Style Command Deck R3 top control layout and 3-step stand cradles](images/03-r3-top-control-layout.png)](images/03-r3-top-control-layout.png) | [![Stand-Style Command Deck R3 true STL cross-sections for 3 angles and integral M3 retention](images/04-r3-three-angle-section-and-insertion.png)](images/04-r3-three-angle-section-and-insertion.png) |

*Blender `5.1.1` studio renders and exact `trimesh.section()` planar cuts of exported `R3` STLs + official Adafruit `#5743` STL + dimension-based reference envelopes — not photographs of printed parts or live hardware.*

---

**Print dispatch status:** files are prepared; no print has been sent or started. Live printer state, loaded material and bed still require inspection.

## 1. Staged Snapmaker U1 Print Plates (`0.4 mm` / `0.20 mm Standard` / `Generic PLA`)

| Plate | Role | Saved U1 Slice (`.gcode.3mf`) | Portable Geometry (`.3mf`) | Objects (`R3` / reused `R1`/`R2` IDs) | Layers | Est. PLA | Est. Time | Supports / Brim |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **Plate 1 *(Print First)*** | Complete standalone 7" screen holder | [`r3-plate1-sh1-screen-holder-u1-generic-pla.gcode.3mf`](print/u1-sliced/r3-plate1-sh1-screen-holder-u1-generic-pla.gcode.3mf) | [`r3-plate1-sh1-screen-holder.3mf`](print/r3-plate1-sh1-screen-holder.3mf) | `1`: **`SH1 R3`** (`204.0 × 24.4 × 117.5 mm`, `70.54 cm³`) | `587` | **`59.03 g`** | **`2h 20m 38s`** | **OFF / OFF** |
| **Plate 2** | Companion open control base & 3-angle stand | [`r3-plate2-bs1-base-stand-u1-generic-pla.gcode.3mf`](print/u1-sliced/r3-plate2-bs1-base-stand-u1-generic-pla.gcode.3mf) | [`r3-plate2-bs1-base-stand.3mf`](print/r3-plate2-bs1-base-stand.3mf) | `1`: **`BS1 R3`** (`246.0 × 202.0 × 51.0 mm`, `142.81 cm³`) | `255` | **`157.48 g`** | **`4h 41m 16s`** | **OFF / OFF** |
| **Plate 3** | Reused ModMount v0.1 carriers & clips | [`r3-plate3-carriers-clips-u1-generic-pla.gcode.3mf`](print/u1-sliced/r3-plate3-carriers-clips-u1-generic-pla.gcode.3mf) | [`r3-plate3-carriers-clips.3mf`](print/r3-plate3-carriers-clips.3mf) | `10`: `3× KNC R1`, `1× PAD R1`, `6× CLP R2` | `70` | **`30.54 g`** | **`1h 38m 42s`** | **OFF / OFF** |

*Every neutral `.3mf` and saved `.gcode.3mf` passed fail-closed `trimesh` (`is_watertight`, `is_volume`, `is_winding_consistent`, `0` zero-area triangles, exact triangle-index equivalence) AND `Manifold3D` placed-solid readback (`0.0000 mm³` symmetric difference). Saved G-code archives additionally passed MD5 checks, `--info` verification, and zero-support (`enable_support = 0`) layer inspection ([`verification/slicer-verification.json`](verification/slicer-verification.json)). Bambu Lab A1 mini (`180 × 180 mm`) dimension assessment only: both `SH1 R3` (`204 mm`) and `BS1 R3` (`246 × 202 mm`) exceed `180 mm` unsplit (no A1 mini slices generated).*

| Plate 1 Saved U1 G-Code Audit (`SH1 R3` · `59.03 g`) | Plate 2 Saved U1 G-Code Audit (`BS1 R3` · `157.48 g`) |
| --- | --- |
| [![Saved U1 G-code audit for Plate 1 SH1 R3 one-piece screen holder](verification/u1-gcode-r3-plate1-sh1.png)](verification/u1-gcode-r3-plate1-sh1.png) | [![Saved U1 G-code audit for Plate 2 BS1 R3 open control base and 3-angle stand](verification/u1-gcode-r3-plate2-bs1.png)](verification/u1-gcode-r3-plate2-bs1.png) |

---

## 2. Mechanical Design, Retention, Stability & Serviceability

- **One-Piece Top-Loading Screen Holder (`SH1 R3`, Zero Loose Straps):**
  - The Waveshare `ESP32-S3-Touch-LCD-7` VER1.2 (SKU `27078`) slides **straight down (`-Z_scr`)** from the open top into a PLA clearance channel (no cushioning material is included) (`+0.50 mm/side` radial clearance, `3.0 mm` broad front lip sitting `+0.20 mm` clear of the front cover glass face; `16.0 mm` L/R and `10.0 mm` B clear of the `154.88 × 86.72 mm` viewing area).
  - Because every manufacturer STEP feature outside the central PCB (`X < -56` and `X > +53`) has depth `y_scr <= 7.70 mm`, the sampled model clears **four integral `3.4 mm`-thick rear M3 mounting bosses** (`y_scr = 7.90..11.30 mm`, verified `0.000 mm³` across `6` CSG poses `0..120 mm` AND `0` vertex penetrations across `4` slide poses of the `157,789`-vertex / `843`-leaf vendor STEP mesh, with `+3.8 mm` rear bumper margin behind the `17.60 mm` tallest rear connectors).
  - Secured with **ONLY `4× M3 × 8 mm` screws** straight into the Waveshare's existing factory metal bracket M3 standoffs (`Ø7.0 × 80 mm` screwdriver access verified `0.000 mm³` through two coaxial `Ø8.2 mm` teardrop access ports in the Left Rear Offset Spine + wide-open Right side). **Zero screws into plastic on `SH1 R3`.**
  - **Self-supporting upright print (`enable_support = 0`):** Prints upright on its flat `204 × 24.4 mm` desk foot (`SH1 R3` flush-debossed on the underside), using a `45°` forward corbel and `45°` upper-left triangular tie web to keep dual USB-C (`-X`), `H1 HY2.0` (`+Y`), top `BOOT/RESET/SW1` (`+Z`), and bottom `SD1` microSD (`-Z`) wide open (`0.000 mm³` modeled extraction).
- **Three-Angle Open Control Base (`BS1 R3`, Zero Hinges):**
  - Preserves `6` designed `opentoy-modmount-v0.1` lock stations (`3× ABX00107` knobs at `56 mm` pitch, `1×` Adafruit `#5743` Gamepad QT, reserved future elongated SparkFun `COM-15168` at `Station J`, spare `Station SP`) plus a **`128 × 74 mm` wide-open central rear accessory bus & cable bay** (electrical isolation for `3` same-address knobs and `H1` `3.3 V` crossover remain pending; zero servos inside).
  - Left & Right 3-step stand cradles (`X = ±64..±106 mm`) catch `SH1 R3`'s front-bottom toe with `3.5 mm` front stop lips (`58.8–71.9 mm³` engagement at `-2 mm`) while leaning its flat rear bumper against a smooth `R3.0` rounded rear backrest (`25.5–30.0 mm³` engagement at `+1.5°`) at **`108°`**, **`116°`** (nominal laptop), and **`124°`** (reclined touch) — all with the assumed CG (`y_scr = 6 mm`, height `58.5 mm` above the foot; not measured) strictly behind the toe (`+26.6..+40.2 mm`) and inside the `202 mm` base footprint (`+12.9..+19.5 mm` rear margin).

---

The insertion/removal results above are discrete CAD samples. Vertex-containment checks supplement simplified solid checks; they do not prove continuous collision-free movement of every vendor surface. Actual fit, screw depth, glass stress and stability require the printed specimen.

## 3. Minimal Hardware BOM & Physical Acceptance (`Not tested`)

| Qty | Fastener | Purpose |
| --- | --- | --- |
| `4` | `M3 × 8 mm` pan / SHCS | Fastens Waveshare 7" factory metal bracket M3 standoffs to `SH1 R3`'s 4 integral rear bosses (`3.4 mm` seat + `0.2 mm` modeled gap → approximately `4.4 mm` nominal screw penetration; usable thread depth is unverified; **stop immediately if any screw bottoms or glass feels stress**) |
| `12` (`6` min) | `M3 × 6 mm` pan | Fastens `3×` Arduino `ABX00107` knobs to `KNC R1` (`4` per knob; `6` minimum if using `2` diagonal) |
| `4` | `M2.5 × 6 mm` pan | Fastens Adafruit `#5743` Gamepad QT to `PAD R1` |

### Physical Acceptance Checklist (All Default: `Not tested`)
1. **Plate 1 (`SH1 R3` — Print & Test First):** Inspect flat bottom desk foot (`SH1 R3` ID readable), verify clean `45°` upper-left corbel/tie web and open USB-C / `SD1` slots, slide Waveshare 7" VER1.2 gently straight down from the open top (**stop immediately if cover glass binds or flexes**), start all `4× M3 × 8 mm` screws gently by hand (**stop if any screw bottoms**), verify standalone upright desk balance and USB-C / `H1` / `SD1` / `BOOT` / `RESET` / `SW1` access.
2. **Plate 2 & 3 (`BS1 R3` + Carriers/Clips):** Seat `SH1 R3` into `108°`, `116°`, and `124°` cradles; verify smooth one-hand lift-out, touch-tap stability, desk friction, real `ABX00107` cap clearances, and `CLP R2` pinch release.

---

## 4. Source Provenance & Reproduction (From Repo Root)

Hardware sources, hashes, and licenses are inherited unchanged from [`../../README.md`](../../README.md#3-provenance-manufacturer-sourced-dimensions--assumptions) and [`hardware/waveshare-7/sources.json`](../../../../../hardware/waveshare-7/sources.json); unlicensed raw Waveshare STEP stays outside Git. Requires Python `3.11+` (`numpy`, `scipy`, `trimesh`, `manifold3d`, `rtree`, `Pillow`), OpenSCAD `2026.03.16`, Snapmaker Orca CLI build `01.10.01.50` (upstream version `2.2.4`), and Blender `5.1.1`.

```sh
# 1. Export raw print STLs + run topology, top-slide, 3-angle stability & plug checks
uv run --with numpy --with scipy --with trimesh --with manifold3d --with rtree python3 \
  projects/3d-printed-designs/retro-command-deck/revisions/r3-stand/source/build_and_verify.py

# 2. Slice all 3 Snapmaker U1 Generic PLA plates, verify Manifold3D readback & audit G-code
uv run --with numpy --with scipy --with trimesh --with manifold3d --with pillow python3 \
  projects/3d-printed-designs/retro-command-deck/revisions/r3-stand/source/slice_verify.py

# 3. Render Blender studio views + exact trimesh STL cross-sections
uv run --with numpy --with scipy --with trimesh --with pillow python3 \
  projects/3d-printed-designs/retro-command-deck/revisions/r3-stand/source/render_views.py
```
