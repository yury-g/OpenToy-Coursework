# Retro Command Deck (`R5`) — DUPLO Folding Saddle

[← 3D Printed Designs](../../../README.md) · [Visual Development Log](../../../DEVELOPMENT.md) · [Preserved `R4` Hinge Lab](../../hinge-lab/README.md) · [Preserved `R3` Stand (`SH1 R3` source)](../r3-stand/README.md) · [Preserved `R2` Folding](../r2-folding/README.md) · [Preserved `R1` Console](../../README.md) · [Waveshare 7" Hardware Guide](../../../../../hardware/waveshare-7/README.md)

> [!IMPORTANT]
> **Status (`2026-12-12` · Revision `R5` · Digital CAD & U1 Slice Verified / Physical Fit `Not tested`):**
> - **Reuses already-printed `SH1 R3` (`59.03 g`, completed `2026-12-12 00:23` on Snapmaker U1) directly — NO screen holder reprint.**
> - **Pure `16.00 mm` LEGO DUPLO-compatible clutch ONLY:** `12 × 7 = 84` hollow DUPLO studs (`Ø9.40 / Ø6.50 × 4.50 mm`) on `SB1 R5`, mated to removable `DK1 R5` (`2×3`) and `DP1 R5` (`4×2`) carriers with genuine `LEGO.scad` inner wall splines (`1.57 mm`) and `Ø13.10 mm` clutch tubes. **No ModMount, no custom grid, no cosmetic studs, no mixed systems.**
> - **Offline verification PASS:** raw `trimesh`/`manifold3d`/`float32` topology (`5/5` STLs watertight, `0` zero-area triangles), fail-closed CSG (`5/5`) & topology gate regressions, DUPLO clutch engagement (`0.000 mm³` seated, `3.47–6.10 mm³` at `±0.25 mm`), `5/5` alternate `16 mm` carrier relocations, `56`-pose `0°..110°` fold sweep, hinge 6-axis capture + `51`-step drop-in + `Ø7 mm` driver, `46`-step `SH1 R3` lift-out, open `110°` plug/SD/Qwiic clearance + negative blocker (`332.9 mm³`), and saved Snapmaker U1 `Generic PLA` `.gcode.3mf` slices (**`enable_support = 0`, `Brim OFF`, `0.0 mm` support extrusion**, all `110` hinge bearing layers `>= 0.435 mm` est. wall gap).
> - **Physical fit is `Not tested` (unprinted):** physical DUPLO clutch force, stock-LEGO brick fit, PIP hinge breakaway/wear, screw thread engagement, and real cable flex are **not** proven. The owner's positive report on the printed `SH1 R3` screen holder does **not** prove the new `R5` DUPLO clutch or hinges. Zero hardware, USB, firmware, servo, or printer actions were performed.

| Open `110°` Laptop Perspective (`R5`) | Folded `0°` Travel Clamshell (`R5`) |
| --- | --- |
| [![R5 DUPLO Folding Saddle open 110 deg perspective CAD render](images/01-r5-duplo-open-perspective.png)](images/01-r5-duplo-open-perspective.png) | [![R5 DUPLO Folding Saddle folded 0 deg travel CAD render](images/02-r5-duplo-folded-travel.png)](images/02-r5-duplo-folded-travel.png) |
| **Top `12 × 7` DUPLO Control Grid (`84` Hollow Studs)** | **True STL Cross-Sections: Folded Clearance & 1:1 DUPLO Clutch** |
| [![R5 DUPLO Folding Saddle top 12x7 DUPLO layout CAD render](images/03-r5-duplo-top-layout.png)](images/03-r5-duplo-top-layout.png) | [![R5 DUPLO Folding Saddle true STL cross-sections for folded clearance and 1:1 DUPLO clutch](images/04-r5-duplo-clutch-and-folded-section.png)](images/04-r5-duplo-clutch-and-folded-section.png) |

*Blender `5.1.1` renders (`1 BU = 1 m`, STL `× 0.001 mm`) and exact `trimesh.section()` planar cuts of exported `R5` STLs + reused `SH1 R3` STL + official Adafruit `#5743` STL + dimension-based reference envelopes (`ABX00107`, Waveshare 7", reserved future `COM-15168`). Screen artwork is simulated CAD only (no new firmware).*

---

## 1. Snapmaker U1 Print Plates & Order (`Supports OFF` · `Brim OFF`)

Print **Plate 1 FIRST** (complete useful DUPLO folding bottom + both captive PIP hinges — no coupon detour), then **Plate 2** (all four removable DUPLO control carriers). **Do not reprint `SH1 R3`** — drop your already-printed `SH1 R3` (`59.03 g`) straight into the two rotating saddle cups.

| Print Order | Plate & Parts Included (Physical IDs) | Saved Snapmaker U1 `.gcode.3mf` (`0.4` / `0.20 mm` `Generic PLA`) | Neutral Geometry `.3mf` | Raw STLs | U1 Filament & Time | Supports / Brim |
| --- | --- | --- | --- | --- | --- | --- |
| **1 (Print First)** | **Complete DUPLO Base + Both Captive PIP Hinges**<br>`1× SB1 R5` (`238 × 172 × 48.2 mm`) + `1× HL1 R5` + `1× HR1 R5` (`S5`) | [`r5-plate1-base-hinges-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate1-base-hinges-u1-generic-pla.gcode.3mf) | [`r5-plate1-base-hinges.3mf`](print/r5-plate1-base-hinges.3mf) | [`base.stl`](print/base.stl) · [`left.stl`](print/left.stl) · [`right.stl`](print/right.stl) | **`152.08 g`** · **`5h 57m 10s`** (`241` layers) | **`OFF` (`0.0 mm`)** / `OFF` |
| **2 (Carriers)** | **Removable DUPLO Control Carriers (`4` pcs)**<br>`3× DK1 R5` (`2×3`, `ABX00107`) + `1× DP1 R5` (`4×2`, `#5743`) | [`r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf) | [`r5-plate2-duplo-carriers.3mf`](print/r5-plate2-duplo-carriers.3mf) | [`dk1_knob_carrier.stl`](print/dk1_knob_carrier.stl) · [`dp1_gamepad_carrier.stl`](print/dp1_gamepad_carrier.stl) | **`25.94 g`** · **`1h 2m 23s`** (`61` layers) | **`OFF` (`0.0 mm`)** / `OFF` |
| *Reused* | **Screen Holder (`SH1 R3`)** *(already printed Dec 12)* | *Skip — reuse existing printed `SH1 R3`* | [`../r3-stand/print/r3-plate1-sh1-screen-holder.3mf`](../r3-stand/print/r3-plate1-sh1-screen-holder.3mf) | [`../r3-stand/print/screen_holder.stl`](../r3-stand/print/screen_holder.stl) | *`59.03 g` already printed* | `OFF` / `OFF` |

**Exact U1 Slicer Profile (identical to `R1`–`R4`):** `Snapmaker Orca 2.2.4` (`Snapmaker_Orca-01.10.01.50`), `Snapmaker U1 (0.4 nozzle)`, `0.20mm Standard @Snapmaker U1 (0.4 nozzle)`, `Generic PLA @U1 0.4 nozzle`, `Textured PEI Plate`, `3` walls, `15%` infill, `0.20 / 0.20 mm` layers, `enable_support = 0`, `brim_type = no_brim`, `enable_prime_tower = 0`. All saved `.gcode.3mf` archives passed MD5 verification, zero-leak privacy audit, and exact triangle-index + `0.00000 mm³` solid readback checks against the raw STLs ([`verification/slicer-verification.json`](verification/slicer-verification.json), [`print/u1-sliced/u1-sliced-manifest.json`](print/u1-sliced/u1-sliced-manifest.json)).

**Bambu Lab A1 mini (`180 × 180 mm`) Dimension Assessment (no A1 mini slices):** `SB1 R5` (`238 × 172 mm`) exceeds the `180 mm` bed unsplit; `HL1/HR1 R5` (`38 × 55 mm`) and `DK1/DP1 R5` (`31.8 × 47.8` / `63.8 × 31.8 mm`) fit within `180 × 180 mm` dimensionally, but no A1 mini split or slice is produced in `R5`.

---

## 2. Same-Profile Material & Time Comparison (`R4` Saddle vs `R5` DUPLO)

Both revisions were sliced with the exact same stock Snapmaker U1 `Generic PLA` profile (no silent infill/wall reductions):

| Build | Plate 1 (`Base + 2 Hinges`) | Plate 2 (`Carriers`) | New Filament to Print | Full Console (incl. Reused `59.03 g` `SH1 R3`) | Notes |
| --- | --- | --- | --- | --- | --- |
| **`R4` Saddle** ([`hinge-lab/codex`](../../hinge-lab/README.md)) | `133.84 g` · `4h 27m 58s` | *None (fixed screw stations)* | `133.84 g` | `192.87 g` | Fixed board screw bosses only; no removable carriers |
| **`R5` DUPLO Saddle** *(this revision)* | **`152.08 g`** · **`5h 57m 10s`** (`+18.24 g`, `+13.6%`) | **`25.94 g`** · **`1h 2m 23s`** (`4` carriers) | **`178.02 g`** · **`6h 59m 33s`** | **`237.05 g`** (`-51.5%` vs `R1` `488.26 g`) | Adds `84` full-height hollow DUPLO studs, `+2 mm` headroom pedestals/stops (`Z=59` axis), and `4` relocatable DUPLO carriers |

---

## 3. Saved U1 G-Code Layer & Hinge Bearing Audit

| Plate 1 Saved G-Code Audit (`SB1 R5 + HL1/HR1 R5`) | Plate 2 Saved G-Code Audit (`3× DK1 R5 + 1× DP1 R5`) |
| --- | --- |
| [![Saved U1 G-code audit for R5 Plate 1 base and hinges](verification/u1-gcode-r5-plate1-base-hinges.png)](verification/u1-gcode-r5-plate1-base-hinges.png) | [![Saved U1 G-code audit for R5 Plate 2 DUPLO carriers](verification/u1-gcode-r5-plate2-carriers.png)](verification/u1-gcode-r5-plate2-carriers.png) |

[![Captive PIP hinge HL1 R5 saved U1 wall-path separation across all 110 layers](verification/u1-gcode-r5-hinge-walls.png)](verification/u1-gcode-r5-hinge-walls.png)

- **Plate 1 (`241` layers, `X[16.21..253.79]`, `Y[11.21..252.26]` mm on `270 × 270` bed):** Open hollow underside vents + `84` open `Ø6.50 mm` stud bores save PLA and act as underside cable-tie passages; `SB1 R5 DUPLO` and debossed `S5` IDs print cleanly away from mating surfaces; self-supporting `45°` arched pedestals require `0` supports; all `110` layers of both `HL1 R5` and `HR1 R5` keep Body A and Body B separated (`Layer 1 = 3.226 mm`, tightest bearing layer `Z = 19.40 mm = 0.435 mm` est. wall gap, mid-height `Z = 11.20 mm = 0.992 mm`; [`verification/hinge-walls.json`](verification/hinge-walls.json)).
- **Plate 2 (`61` layers, `X[58.31..185.69]`, `Y[91.31..189.69]` mm):** Prints skirt-down with exact `1.60 mm` walls, `1.57 mm` inner wall splines, and `Ø13.10 mm` clutch tubes directly on the Textured PEI Plate; at `Z = 6.40 mm` the center clutch tubes divide the internal roof into short straight `<= 7.75 mm` bridges (`+1.70 mm` above the `4.50 mm` stud tops, `Supports OFF`).

---

## 4. Functional `16 mm` DUPLO Clutch, Relocation & Mechanical Clearances

- **Geometry & Attribution:** All `16.00 mm` DUPLO stud, wall, inner spline (`1.57 mm`), and clutch tube (`Ø13.10 mm`) dimensions are directly generated from [`modular-accessory-mounts/source/vendor/LEGO.scad`](../../../modular-accessory-mounts/source/vendor/LEGO.scad) by **Christopher Finke (MIT License)** (`stud_spacing = 16.00 mm`, `stud_diameter = 9.40 mm`, `hollow_stud_inner_diameter = 6.50 mm`, `stud_height = 4.50 mm`, `wall_play = 0.10 mm`, `stud_play = 0.03 mm`, `stud_rescale = 1.00`). *LEGO® and DUPLO® are trademarks of the LEGO Group, which does not sponsor, authorize, or endorse this project; stock-LEGO physical clutch qualification is `Not tested`.*
- **Clutch Engagement Verification ([`verification/motion-clearance.json`](verification/motion-clearance.json)):**
  - `DK1 R5` (`2×3`) at `K1 (-32, 84)` and `DP1 R5` (`4×2`) at `GP (32, 28)` both show **`0.000 mm³`** nominal seated interference (`+1.70 mm` stud-top air gap).
  - Translating `±0.25 mm` laterally triggers symmetric stud-to-spline/tube clutch interference (`DK1 R5`: `±X = 4.37 mm³`, `±Y = 3.47 mm³`; `DP1 R5`: `±X = 4.32 mm³`, `±Y = 6.10 mm³`), confirming genuine mechanical engagement rather than cosmetic clearance.
  - **`5/5` Alternate `16 mm` Relocations PASS (`0.000 mm³`):** Moving `DK1 R5` (`-80, 84`, `-48, 84`, `+80, 84`) or `DP1 R5` (`-64, 28`, `+48, 92`) clears `SB1 R5`, front stop pillars, and the folded `0°` `SH1 R3` lid.
- **Folded `0°` Headroom & `56`-Pose Sweep (`0°..110°` every `2°`):** Raising the hinge axis `+2.0 mm` over `R4` (`Y = 158, Z = 59.0 mm`; unchanged `HL1/HR1` hinge geometry) seats `SH1 R3`'s outer frame on two hollow front closed-stop pillars (`X = ±99.5`, `Z = 46.80 mm`) located outside the `12`-column (`X ∈ [-96, +96]`) DUPLO field:
  - **Installed controls (modeled):** `3× ABX00107` illustrative caps (`Z = 37.80 mm`) clear the folded bezel by **`+9.00 mm`** (`+11.20 mm` to cover glass); official Adafruit `#5743` STL (`Z = 25.27 mm`) clears by **`+21.53 mm`**.
  - **Reserved future SparkFun `COM-15168` (`2×4` DUPLO footprint at `(-80, 60)`, `25.4 × 50.8 mm` 6-hole EAGLE PCB + `Ø46 mm` thumb sweep, NOT installed):** `32.0 mm` modeled envelope clears folded bezel by **`+1.00 mm`** (`+3.20 mm` to glass) — physical thumbstick cap height remains unmeasured and unqualified for folded fit.
  - **Overtravel & Overclose Stops:** `+113°` hits both hinge rear hard stops (`2` hits); `-0.8°` overclose contacts `SB1 R5` front stops against `SH1 R3` outer frame ONLY (`0` contact with glass, knobs, or `#5743`).
- **Serviceability & Cable Boundaries:**
  - Open `110°` discrete-sampled insertion/extraction checks pass (`0.000 mm³`) for `HL1/HR1 R5` (`51`-step vertical drop + `Ø7 mm` driver), `SH1 R3` (`46`-step lift-out from saddle cups), all `4` carriers (`26`-step drop), dual USB-C (`54 mm`), `H1 HY2.0` (`25 mm`), `SD1` (`20 mm`), and all `4` Qwiic JST-SH plugs (`14 mm`); oversized USB-C negative blocker triggers `332.9 mm³`.
  - **Inherited `SH1 R3` Port Caveat ([`hinge-lab/CABLES.md`](../../hinge-lab/CABLES.md)):** Because `R5` reuses printed `SH1 R3` unchanged, rear-spine ribs around `USB-C2` (`native USB/CAN`) and `H3` (`UART2`) remain tighter for oversized plug overmolds; use compact/right-angle plugs and **unplug external rear cables before folding** (no travel latch — secure shell or lift out `SH1 R3` for transport).
  - **Electrical Pending (Zero Servos Inside):** Open rear bus bay (`117 mm` rear notch + hollow underside wire-tie bores) reserves space for pending accessory isolation (`3` same-address `ABX00107` knobs require isolation; `TCA9548A` does **not** isolate upstream `CH422G` `0x38–0x3B` writes) and verified `H1` `HY2.0` (`1=VCC, 2=GND, 3=SDA, 4=SCL`) to Qwiic `JST-SH` (`1=GND, 2=3V3, 3=SDA, 4=SCL`) `3.3 V` crossover.

---

## 5. Hardware BOM, Assembly & First-Fit Physical Acceptance (`Not tested`)

**Minimal Fastener BOM (in addition to `4× M3 × 8 mm` already in `SH1 R3`):**
- `2× M3 × 8 mm` machine screws — drop `HL1 R5` and `HR1 R5` straight into `SB1 R5` rear pedestals (`Z = 42.0 mm`) and fasten vertically from above (`Ø7 mm` driver clearance verified).
- `12× M3 × 6 mm` screws (`6` minimum diagonal) — mount `3× ABX00107` knobs onto `3× DK1 R5` (`2.80 mm` solder standoffs; `4.3 mm` blind pilots never pierce the DUPLO clutch cavity; `6 mm` max screw length to avoid bottoming).
- `4× M2.5 × 6 mm` screws (`2` minimum diagonal) — mount Adafruit `#5743` onto `DP1 R5` (`2.80 mm` solder standoffs; open rear `CONN3` Qwiic clearance).

**First-Fit Physical Acceptance Checklist (Record observed outcome on printed parts — currently ALL `Not tested`):**
1. **`HL1 R5` & `HR1 R5` PIP Breakaway (`Not tested`):** Confirm both hinges free cleanly by hand without cracking the `45°` conical trunnions, rotate smoothly `0°..110°`, and hold `SH1 R3` without unintended axial pop-out.
2. **Reused `SH1 R3` Drop-In & Folded Front Stops (`Not tested`):** Drop already-printed `SH1 R3` into both rotating cups, close slowly to `0°`, and confirm `SH1 R3` outer frame lands squarely on both front stop pillars (`X = ±99.5`) with clear daylight above knob caps and `#5743` before applying pressure.
3. **`DK1 R5` / `DP1 R5` DUPLO Clutch & Relocation (`Not tested`):** Seat each carrier onto `SB1 R5` hollow studs across at least 3 different `16 mm` stations; confirm repeatable hand-removable retention without cracking `1.6 mm` walls or splines. (Optional check against a stock DUPLO brick may be logged separately; stock-LEGO fit is not guaranteed.)
4. **Board Mounting & Cable Routing (`Not tested`):** Dry-fit `ABX00107` and `#5743` on their carriers before driving `6 mm` screws (stop immediately if a screw bottoms or flexes a PCB); verify Qwiic JST-SH plugs clear the adjacent carrier row and unplug rear USB-C/H1 cables prior to folding.

---

## 6. Part IDs, SHA-256 Hashes & Reproduction Commands

| Physical ID | File | Bounds (`mm`) | Volume (`cm³`) | Bodies | SHA-256 (`first 16 hex`) |
| --- | --- | --- | --- | --- | --- |
| **`SB1 R5`** | [`print/base.stl`](print/base.stl) | `238.0 × 172.0 × 48.2` | `119.46` | `1` | `a594812364337cc8` |
| **`HL1 R5`** (`S5`) | [`print/left.stl`](print/left.stl) | `38.0 × 55.0 × 22.0` | `16.41` | `2` | `3d7e85e8c9fa0f23` |
| **`HR1 R5`** (`S5`) | [`print/right.stl`](print/right.stl) | `38.0 × 55.0 × 22.0` | `16.41` | `2` | `0bbdc9b4d9ce459b` |
| **`DK1 R5`** | [`print/dk1_knob_carrier.stl`](print/dk1_knob_carrier.stl) | `31.8 × 47.8 × 12.2` | `5.16` | `1` | `f904256473db7eaa` |
| **`DP1 R5`** | [`print/dp1_gamepad_carrier.stl`](print/dp1_gamepad_carrier.stl) | `63.8 × 31.8 × 12.2` | `6.24` | `1` | `8b54a397f74adf02` |
| **Plate 1 U1** | [`print/u1-sliced/r5-plate1-base-hinges-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate1-base-hinges-u1-generic-pla.gcode.3mf) | `X[16.2..253.8] Y[11.2..252.3]` | `152.08 g` | `3` objs | `eecfb01a4ae78090` |
| **Plate 2 U1** | [`print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf) | `X[58.3..185.7] Y[91.3..189.7]` | `25.94 g` | `4` objs | `98f2ab4817374101` |

**Tools Used:** `OpenSCAD 2026.02.27` (`--backend=Manifold --hardwarnings`), `Snapmaker Orca 2.2.4` (`Snapmaker_Orca-01.10.01.50`), `Blender 5.1.1`, Python via `uv` (`numpy`, `scipy`, `trimesh`, `manifold3d`, `shapely`, `pillow`, `rtree`, `networkx`).

```sh
# 1. Build STLs, scene meshes, fail-closed CSG regressions, DUPLO clutch, relocation & fold/port checks
uv run --with numpy --with scipy --with trimesh --with manifold3d --with shapely --with pillow --with rtree --with networkx \
  python3 projects/3d-printed-designs/retro-command-deck/revisions/r5-duplo/source/build_and_verify.py

# 2. Build neutral 3MFs, slice on local Snapmaker U1 Generic PLA CLI, verify readback & hinge bearing layers
uv run --with numpy --with scipy --with trimesh --with manifold3d --with shapely --with pillow \
  python3 projects/3d-printed-designs/retro-command-deck/revisions/r5-duplo/source/slice_verify.py

# 3. Render Blender 5.1.1 studio views & exact trimesh.section() cross-sections
uv run --with numpy --with scipy --with trimesh --with pillow \
  python3 projects/3d-printed-designs/retro-command-deck/revisions/r5-duplo/source/render_views.py
```

**Source & Parameter Files:** [`cad/parameters.json`](cad/parameters.json) · [`cad/r5_duplo_saddle.scad`](cad/r5_duplo_saddle.scad) · [`part-ids.json`](part-ids.json) · [`verification/geometry-verification.json`](verification/geometry-verification.json) · [`verification/motion-clearance.json`](verification/motion-clearance.json) · [`verification/slicer-verification.json`](verification/slicer-verification.json) · [`verification/hinge-walls.json`](verification/hinge-walls.json).
