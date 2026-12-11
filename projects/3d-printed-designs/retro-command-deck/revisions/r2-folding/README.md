# Retro Command Deck (`R2` — Lightweight Folding Mini-Laptop)

[← Retro Command Deck `R1` (Preserved)](../../README.md) · [Print First & Acceptance](PRINT-FIRST.md) · [R1 vs R2 Material Comparison](MATERIAL-COMPARISON.md) · [Part-ID Manifest](part-ids.json) · [Preserved `R1` 3D Viewer *(R1 fixed console; no separate R2 browser viewer)*](https://yury-g.github.io/OpenToy-Coursework/retro-command-deck/) · [Printable Enclosure Defaults](../../../DESIGN-GUIDELINES.md) · [Waveshare 7" Hardware Guide](../../../../../hardware/waveshare-7/README.md) · [ModMount v0.1 Spec](../../../modular-accessory-mounts/SPEC.md)

> [!IMPORTANT]
> **Verification & Release Boundary (`2026-12-11` · Revision `R2`):**
> - **R1 Preservation:** Published fixed-angle `R1` CAD, STLs, U1 slices, and interactive Three.js browser viewer at `projects/3d-printed-designs/retro-command-deck/` remain intact and unmodified (`R2` does not create a separate interactive browser viewer; the link above points to the preserved `R1` reference viewer).
> - **Offline CAD, raw `trimesh`/`manifold3d` topology (`0` zero-area triangles across all 12 print STLs; exact `2` watertight moving bodies per PIP hinge), fail-closed CSG regressions, sampled 6-axis (`±2.0 mm` translation) trunnion capture check, `0°..110°` sweep, staged paired-axis hinge install/removal + `Ø7×80 mm` driver clearance, closed perimeter stop contact check, open + stationary folded USB-C / `H1` / `SD1` plug routes, parameterized internal cable keepout sweep, and saved Snapmaker U1 `Generic PLA` CLI slices:** **PASS** ([`verification/coupon-verification.json`](verification/coupon-verification.json), [`verification/geometry-verification.json`](verification/geometry-verification.json), [`verification/motion-clearance.json`](verification/motion-clearance.json), [`verification/slicer-verification.json`](verification/slicer-verification.json)).
> - **Same-Profile Material Reduction vs R1 (coupons excluded):** R1 full 3 plates = **`488.26 g` / `13h 24m 50s`** → R2 full 3 plates = **`242.62 g` / `8h 28m 27s`** (**`-245.64 g` / `-50.3%` PLA**, **`-36.8%` print time**, using the exact same stock `0.20mm Standard @Snapmaker U1`, `3` walls, `15%` infill, `Generic PLA`, **`enable_support = 0` / `0` support extrusions, Brim OFF**). See [MATERIAL-COMPARISON.md](MATERIAL-COMPARISON.md).
> - **Physical fit, PIP breakaway torque/force, hinge wear, glass stress, thread engagement, real cable flex/pinch, & electrical integration: `Not tested` (unprinted).** Zero hardware, USB/port, firmware, servo, or printer actions were performed. Screen display artwork is explicitly neutral CAD simulation (no new firmware).

| Open `110°` Laptop Perspective | Folded `0°` Travel Clamshell |
| --- | --- |
| [![Folding Command Deck R2 open 110 deg perspective CAD render](images/01-r2-open-perspective.png)](images/01-r2-open-perspective.png) | [![Folding Command Deck R2 folded 0 deg travel clamshell CAD render](images/02-r2-folded-travel-perspective.png)](images/02-r2-folded-travel-perspective.png) |
| **Top Control Layout & Hinge Axis Endpoints** | **True STL Cross-Sections: Closed Clearance & PIP Trunnion** |
| [![Folding Command Deck R2 top control layout and hinge axis endpoints](images/03-r2-top-control-layout.png)](images/03-r2-top-control-layout.png) | [![Folding Command Deck R2 true STL cross-sections showing closed clearance and PIP trunnions](images/04-r2-closed-clearance-and-hinge-section.png)](images/04-r2-closed-clearance-and-hinge-section.png) |

*Blender `5.1.1` studio renders and exact `trimesh.section()` planar cuts of exported `R2` STLs + official Adafruit `#5743` STL + dimension-based reference envelopes — not photographs of printed parts or live hardware.*

---

## 1. Localized Captured-Trunnion PIP Hinges & Print-Orientation Architecture

### Why Broad-Attached PIP Subassemblies (`2× H2 R2`) Were Chosen Over Monolithic Print Orientations
The hinge axis runs conventionally across the deck width (`Y = 158.0 mm`, `Z = 57.0 mm`), localized at two endpoints (`X = -88.0 mm` Left and `X = +88.0 mm` Right, `22.0 mm` axial width each) with **`154.0 mm` of open space** between them for internal cable routing, the rear accessory bus bay, and finger access. Each hinge uses **short integral `45°` rounded-tip conical trunnions captured in matching sockets on both ends of the knuckle** — **no separate pins, needles, rods, full-width axle, living hinge, or `360°` mechanism**.

Evaluating practical Snapmaker U1 (`270 × 270 mm`) monolithic print orientations favored separate broad-attached PIP hinge modules:
1. **Flat-open monolithic orientation (`180°`):** `~246 × 295+ mm` exceeds the `270 mm` U1 bed axis-aligned without shrinking real hardware (forbidden).
2. **Folded monolithic orientation (`0°`):** Suspends a `193 × 111 mm` lid roof `47 mm` above the ModMount control bay, requiring extensive internal support material directly over all six ModMount lock stations.
3. **Selected Architecture (`TB1 R2` + `SL1 R2` + `2× H2 R2` PIP modules + `4× SB1L/R` straps):** Printing `2× H2 R2` sideways (hinge axis vertical `Z_print`) keeps the trunnions and sockets circularly concentric, avoids steep unsupported overhangs (`45°` conical trunnions + `<11 mm` C-cradle upper chord bridge), uses **`enable_support = 0`** (`0` support extrusions in saved G-code), maintains modeled `1.91 mm` Layer-1 and `1.53 mm` Top-layer body separation, and keeps **Supports OFF and Brim OFF across every plate**. Each `H2 R2` prints captive in-place (zero inserted pivot pins) and mounts into broad pockets on `TB1 R2` and `SL1 R2` with `2× M3 × 8 mm` screws (reusing the same screw size already used on the Waveshare standoffs) — also letting you test/swap hinge clearances (`H1/H2/H3 R2`) without reprinting either shell.

### Envelopes, Clearances & Bed Assessment

| Pose / Part (`R2` / reused `R1` ID) | Actual Exported Bounds (`W × D × H mm`) | Snapmaker U1 (`270 × 270 mm`) | Bambu Lab A1 mini (`180 × 180 mm`, **dimension assessment only — no A1 slices**) |
| --- | --- | --- | --- |
| **Open Laptop (`110°` starting point)** | **`246.00 × 217.48 × 191.01`** | Prints across 3 supportless U1 plates | Exceeds `180 mm` unsplit (split deferred) |
| **Folded Travel (`0°`)** | **`246.00 × 170.39 × 72.42`** | Non-flush protective gap (`+7.38 mm` bezel / `+8.58 mm` glass above illustrative knob caps) | Exceeds `180 mm` unsplit (split deferred) |
| **Thin-Shell Base** (`TB1 R2`, [`base_shell.stl`](print/base_shell.stl)) | **`246.00 × 168.00 × 47.00`** (`137.08 cm³` vs R1 `839.11 cm³`) | **Fits UNSPLIT** · `139.22 g` · `Supports OFF` | Exceeds `180 mm` (no A1 slice) |
| **Thin-Shell Lid** (`SL1 R2`, [`lid_shell.stl`](print/lid_shell.stl)) | **`242.00 × 127.50 × 23.10`** (`61.93 cm³` vs R1 `187.84 cm³`) | **Fits UNSPLIT** w/ `2× H2 R2` + `4× SB1` on ONE plate (`72.86 g`) · `Supports OFF` | Exceeds `180 mm` (no A1 slice) |
| **PIP Hinges** (`H1/H2/H3 R2`, `2` moving bodies) | **`30.39 × 38.69 × 22.00`** (`12.13 cm³`, flush debossed ID) | Prints flat on Stage 1 & Stage 2B · `Supports OFF` | Dimension `≤ 180 mm` (no A1 slice) |
| **Reused Carriers & Clips** (`KNC R1`, `PAD R1`, `CLP R2`) | `29.8×45.0×14.0` / `55.2×27.3×11.8` / `29.2×22.7×2.5` | Prints flat on Stage 2C (`30.54 g`) · `Supports OFF` | Dimension `≤ 180 mm` (no A1 slice) |

### Key Load Paths, Clearances, Folded Travel & Open Uncertainties
- **Designed Closed Perimeter Stops (Physical Force & Fit Pending):** `SL1 R2`'s top-left and top-right rounded ears (`X = ±100..±121 mm`) are designed to land on `TB1 R2`'s outer side-wall stop towers (`X = ±119 mm`, `Y = 18..32 mm`, `Z = 47.0 mm`) so nominal closing loads bypass the cover glass and control caps. Modeled over-close check (`-1.5°`) confirms geometric contact occurs at the perimeter stop towers (`0.000 mm³` modeled overlap on illustrative knob caps or cover glass; physical stop stiffness and real cap heights remain pending).
  - **Installed controls folded clearance (modeled):** **`+7.38 mm`** bezel (`+8.58 mm` glass) above tallest illustrative `ABX00107` caps (`Z = 39.62 mm`, unmeasured Z); **`+22.11 mm`** above official Adafruit `#5743` STL (`Z = 24.89 mm`).
  - **Future `COM-15168` reservation folded clearance (DISCLOSURE — UNQUALIFIED):** The translucent future `COM-15168` reservation (`32 mm` reserved height above PCB, top `Z = 45.42 mm`) has only **`+1.58 mm` bezel (`+2.78 mm` glass) modeled clearance**, tighter than the `4.0 mm` initial target. **Future `COM-15168` folded fit is NOT qualified** — do not install a tall thumbstick cap in `Station J` and close the lid without measuring actual cap height and verifying physical clearance.
- **Designed Display Standoff Load Path (`SL1 R2` + `4× SB1L/R`):** Full-size `193.96 × 111.76 mm` (`R8.39`) open rear-loading cavity with `3.0 mm` broad front retaining lip (`0.000 mm³` modeled discrete-sampled insertion across `6` poses `0..85 mm`; all `843` vendor STEP leaf AABBs verified inside the cavity with `2.9 mm` margin to the `20.5 mm` rear bumper rim). Four slim `3.4 mm` straps (`2× SB1L R2`, `2× SB1R R2`) establish a designed load path from the Waveshare rear metal bracket standoffs (`4× M3 × 8 mm`) to `SL1 R2`'s perimeter walls (`4× M3 × 10 mm`). **Actual cover-glass stress, factory standoff thread depth, and physical fit remain pending — stop physical testing immediately if cover glass is stressed or screws bottom out.**
- **Staged Paired-Axis Hinge Service & Driver Access (CSG Verified):** Both `H2 R2` modules drop vertically (`-Z_deck`) into `TB1 R2`'s open-top rear towers (Base Flange `M3 × 8 mm` screw at `Y_deck = 144.2 mm` clears a vertical `Ø7.0 × 80 mm` driver at `110°` open with `0.000 mm³`), and `SL1 R2` slides straight onto BOTH aligned Lid Feet together at `~75°` upright (`0.000 mm³` across `5` poses `0..40 mm`; Lid Foot `M3 × 8 mm` screws clear `Ø7.0 × 80 mm` drivers at `<= 75°` upright and `0°` folded with `0.000 mm³`). **Removal requires unbolting and sliding `SL1 R2` off both hinges together at `~75°` before removing either hinge from `TB1 R2` — never pry a single hinge sideways while `SL1 R2` is attached.**
- **Open Controls, Serviceability, Folded Travel & Electrical Boundaries:** Preserves `6` designed `opentoy-modmount-v0.1` lock stations (`J`, `K1`, `K2`, `K3`, `SP`, `GP`; unchanged interface & `CLP R2`), `56 mm` knob pitch, `24.1 mm` `#5743`-to-`K2` corridor, `146 × 44 × 26 mm` open rear bus bay, and modeled discrete-sampled `0.000 mm³` extraction routes for dual USB-C (`-X`, conservative assumed `41 mm` plug envelope in both `110°` open and `0°` stationary bench pose), `H1 HY2.0` (`+Y`), and `SD1` microSD card+finger (`-Z`).
  - **Folded travel cable procedure:** **Disconnect all external USB-C cables before folding or carrying the deck.** Route internal `H1`/bus harness slack through the `154 mm` open central inter-hinge corridor behind the chin into `SL1 R2`'s open bottom-rear arch (`0.000 mm³` modeled geometric clearance for a conservative parameterized cable/slack keepout across `0°..110°`; **real cable stiffness, minimum bend radius, pinch resistance, and flex fatigue are NOT modeled and must be physically tested**).
  - **Electrical architecture pending:** Isolation for `3` same-address `ABX00107` knobs (`TCA9548A` does not isolate upstream `CH422G` `0x38–0x3B` writes) and `H1` vs `JST-SH` power-pair crossover (`H2 = 3.3 V`) remain pending. **No servo motors inside deck.**

---

## 2. Saved Snapmaker U1 G-Code Layer Audit (`enable_support = 0`)

| Stage 1 PIP Hinge Gap Study & Lip Coupons (`42.59 g`) | Stage 2 Full Folding R2 Console (`242.62 g` total) |
| --- | --- |
| [![Saved U1 G-code audit for Stage 1 R2 PIP hinge gap study and broad lip coupons](verification/u1-gcode-r2-coupons.png)](verification/u1-gcode-r2-coupons.png) | [![Saved U1 G-code audit for Stage 2 full R2 base, lid, hinges and straps](verification/u1-gcode-r2-full-console.png)](verification/u1-gcode-r2-full-console.png) |

Direct 2D spatial proximity inspection on the saved Snapmaker U1 G-code (`0.42 mm` modeled bead width; **estimated toolpath air gap = centerline distance minus `0.42 mm`, NOT a physically measured printed outcome**) confirms that **Body A** and **Body B** slice as **`2` disconnected islands** on Layer 1 (`1.91 mm` modeled gap) and Top Layer (`1.53 mm` modeled gap) with **`0` support extrusions (`enable_support = 0`)** and progressive annular trunnion gap estimates tracking CAD: `H1 R2` = `0.24 mm` (`0.25 mm` CAD), **`H2 R2` = `0.34 mm` (`0.35 mm` CAD — recommended nominal first-print candidate; physical breakaway Not tested)**, and `H3 R2` = `0.45 mm` (`0.45 mm` CAD). Every neutral `.3mf` and saved `.gcode.3mf` passed independent `Manifold3D` placed-solid verification (`0.0000 mm³` symmetric difference) and MD5/privacy audit.

---

## 3. Source Provenance, Uncertainty & Reproduction (From Repo Root)

Hardware dimensions, hashes, and licenses are reused directly from published `R1` ([`../../README.md`](../../README.md#3-provenance-manufacturer-sourced-dimensions--assumptions) and [`hardware/waveshare-7/sources.json`](../../../../../hardware/waveshare-7/sources.json)); unlicensed raw Waveshare touch STEP stays outside Git. `ABX00107` total shaft height, `Ø22 × 13.5 mm` cap geometry, `41 mm` USB-C plug envelope, and internal cable flex remain explicitly unmeasured/illustrative pending physical bench verification.

### Prerequisites & Commands
- **Python `3.11+`** with `numpy`, `scipy`, `trimesh`, `manifold3d`, `Pillow` (e.g. `uv run --with numpy --with scipy --with trimesh --with manifold3d --with pillow python3 ...`).
- **OpenSCAD `2026.03.16`**, **Snapmaker Orca `2.2.4`**, and **Blender `5.1.1`**.

```sh
# 1. Stage 1 coupons only (trimesh + manifold3d + sampled 6-axis capture + 0..110 deg sweep)
uv run --with numpy --with scipy --with trimesh --with manifold3d python3 \
  projects/3d-printed-designs/retro-command-deck/revisions/r2-folding/source/build_and_verify.py --coupons-only

# 2. Full R2 export + motion, staged hinge/driver, closed-stop, rear-load, cable & plug checks
#    (add --waveshare-json <local.json> optionally for 843-leaf STEP AABB check)
uv run --with numpy --with scipy --with trimesh --with manifold3d python3 \
  projects/3d-printed-designs/retro-command-deck/revisions/r2-folding/source/build_and_verify.py

# 3. Slice all 4 U1 Generic PLA plates, verify Manifold3D archive readback, audit PIP G-code gaps & compare vs R1
uv run --with numpy --with scipy --with trimesh --with manifold3d --with pillow python3 \
  projects/3d-printed-designs/retro-command-deck/revisions/r2-folding/source/slice_verify.py

# 4. Render open/folded/top Blender studio views + exact trimesh STL cross-sections
uv run --with numpy --with scipy --with trimesh --with pillow python3 \
  projects/3d-printed-designs/retro-command-deck/revisions/r2-folding/source/render_views.py
```
