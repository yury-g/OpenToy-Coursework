# Retro Command Deck (`R5`) — DUPLO Folding Saddle

[← 3D Printed Designs](../../../README.md) · [Visual Development Log](../../../DEVELOPMENT.md) · [Preserved `R4` Hinge Lab](../../hinge-lab/README.md) · [Preserved `R3` Stand (`SH1 R3` source)](../r3-stand/README.md) · [Preserved `R2` Folding](../r2-folding/README.md) · [Preserved `R1` Console](../../README.md) · [Waveshare 7" Hardware Guide](../../../../../hardware/waveshare-7/README.md)

The R5 bottom replaces fixed board stations with a 12 × 7 field on **16 mm DUPLO pitch**. Removable carriers use the sourced wall-spline and tube geometry. Keep the existing **SH1 R3** screen holder; the owner confirms that specimen printed and fits well.

**December 12 status:** CAD and saved U1 toolpaths reviewed. One primary base-and-hinges job was accepted by the U1 and entered startup. Completion, new hinge breakaway and DUPLO clutch fit remain **Not tested**. Plate 2 has not been sent. The reused SH1 result does not qualify the new parts.

**December 13 update (Three-Control Carrier Plate):** The owner has printed the `SB1 R5` base and `SH1 R3` screen holder (neither is altered or reprinted). The earlier four-carrier Plate 2 (`3× DK1 + 1× DP1`) was never uploaded and is preserved as history. A new combined **3-object** carrier plate prints `1× DK1 R5` (unchanged), `1× DP1 R5` (unchanged), and **`1× DJ1 R5`** (new `2×4` DUPLO carrier for SparkFun `COM-15168` Qwiic Joystick from manufacturer EAGLE blob `192ada42`) in **White PLA** (`21.24 g` / `51m 43s`, `62` layers, `Supports OFF`, `Brim OFF`, logical `T0`). **One white three-carrier job was accepted December 13; completion and physical fit are pending. Printed `SB1 R5` base completion does not prove new carrier clutch fit or stock-LEGO compatibility.**

**December 13 update (Screwless DUPLO Hinge-Foot Retainers — `HF1L R5` + `HF1R R5`):** To retain the already-printed `HL1 R5` / `HR1 R5` hinge feet on `SB1 R5` with **zero screws, zero pins, zero glue, and zero base/screen/hinge/carrier reprints**, **Plate 3** prints only two small mirror-symmetric side-printed clips (`HF1L R5` + `HF1R R5`, **`19.93 g` / `6.682 m` / `56m 14s`**, `257` layers, `Supports OFF`, `Brim OFF`, logical `T0`) that snap straight down onto Row 6 (`Y = 116 mm`) DUPLO studs (Cols `0–1` left, `10–11` right), clamp the existing `HL1/HR1` flanges + `Ø6.2 mm` counterbores, and lock underneath the `SB1 R5` pedestal `45°` arch peaks (`Z = 32.8 mm`) while leaving `DJ1 (-80, 76)`, `DK1 (+16, 84)`, `DP1 (+32, 28)`, and the `117 mm` rear cable bay untouched. **Physical snap strength, PLA creep/fatigue, and DUPLO clutch tightness remain `Not tested` (unprinted).**

The stud dimensions come from Christopher Finke's independently authored [MIT-licensed generator](https://github.com/cfinke/LEGO.scad/tree/d717ca8e29dbb62f271bf351b35179060eaa744e). This is a nominal compatibility target; fit with commercial bricks and printed carriers still needs testing. See the [independent review](REVIEW.md).

| Open `110°` Laptop Perspective (`R5`) | Folded `0°` Travel Clamshell (`R5`) |
| --- | --- |
| [![R5 DUPLO Folding Saddle open 110 deg perspective CAD render](images/01-r5-duplo-open-perspective.png)](images/01-r5-duplo-open-perspective.png) | [![R5 DUPLO Folding Saddle folded 0 deg travel CAD render](images/02-r5-duplo-folded-travel.png)](images/02-r5-duplo-folded-travel.png) |
| **Top `12 × 7` DUPLO Control Grid (`84` Hollow Studs)** | **STL Cross-Sections: Folded Clearance & 1:1 DUPLO Clutch** |
| [![R5 DUPLO Folding Saddle top 12x7 DUPLO layout CAD render](images/03-r5-duplo-top-layout.png)](images/03-r5-duplo-top-layout.png) | [![R5 DUPLO Folding Saddle true STL cross-sections for folded clearance and 1:1 DUPLO clutch](images/04-r5-duplo-clutch-and-folded-section.png)](images/04-r5-duplo-clutch-and-folded-section.png) |

*Blender `5.1.1` renders (`1 BU = 1 m`, STL `× 0.001 mm`) and exact `trimesh.section()` planar cuts of exported `R5` STLs + reused `SH1 R3` STL + official Adafruit `#5743` STL + dimension-based reference envelopes (`ABX00107`, Waveshare 7", reserved future `COM-15168`). Screen artwork is simulated CAD only (no new firmware).*

---

## 1. Snapmaker U1 Print Plates & Order (`Supports OFF` · `Brim OFF`)

For a new build, Plate 1 makes the bottom and hinges. For the owner’s already-printed base, use the **current three-control Plate 2 only**: one knob, one SparkFun joystick and one Adafruit gamepad carrier. **Do not reprint `SH1 R3`** — drop your already-printed `SH1 R3` (`59.03 g`) straight into the two rotating saddle cups.

| Print Order | Plate & Parts Included (Physical IDs) | Saved Snapmaker U1 `.gcode.3mf` (`0.4` / `0.20 mm` `Generic PLA`) | Neutral Geometry `.3mf` | Raw STLs | U1 Filament & Time | Supports / Brim |
| --- | --- | --- | --- | --- | --- | --- |
| **1 (Printed)** | **Complete DUPLO Base + Both Captive PIP Hinges**<br>`1× SB1 R5` (`238 × 172 × 48.2 mm`) + `1× HL1 R5` + `1× HR1 R5` (`S5`) | [`r5-plate1-base-hinges-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate1-base-hinges-u1-generic-pla.gcode.3mf) | [`r5-plate1-base-hinges.3mf`](print/r5-plate1-base-hinges.3mf) | [`base.stl`](print/base.stl) · [`left.stl`](print/left.stl) · [`right.stl`](print/right.stl) | **`152.08 g`** · **`5h 57m 10s`** (`241` layers) | **`OFF` (`0.0 mm`)** / `OFF` |
| **2 (Current 3-Control Plate)** | **Combined 3-Control DUPLO Carriers (`3` pcs · White PLA)**<br>`1× DK1 R5` (unchanged) + **`1× DJ1 R5`** (`2×4`, `COM-15168`) + `1× DP1 R5` (unchanged) | [`r5-plate2-three-controls-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate2-three-controls-u1-generic-pla.gcode.3mf) | [`r5-plate2-three-controls.3mf`](print/r5-plate2-three-controls.3mf) | [`dk1_knob_carrier.stl`](print/dk1_knob_carrier.stl) · [`dj1_joystick_carrier.stl`](print/dj1_joystick_carrier.stl) · [`dp1_gamepad_carrier.stl`](print/dp1_gamepad_carrier.stl) | **`21.24 g`** · **`51m 43s`** (`62` layers) | **`OFF` (`0.0 mm`)** / `OFF` |
| **3 (Screwless Hinge Feet)** | **Screwless DUPLO Hinge-Foot Retainers (`2` pcs · White PLA)**<br>**`1× HF1L R5`** + **`1× HF1R R5`** (captures existing `HL1/HR1 R5` on `SB1 R5`; zero screws/glue) | [`r5-plate3-hinge-feet-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate3-hinge-feet-u1-generic-pla.gcode.3mf) | [`r5-plate3-hinge-feet.3mf`](print/r5-plate3-hinge-feet.3mf) | [`hf1l_hinge_foot.stl`](print/hf1l_hinge_foot.stl) · [`hf1r_hinge_foot.stl`](print/hf1r_hinge_foot.stl) | **`19.93 g`** (`6.682 m`) · **`56m 14s`** (`257` layers) | **`OFF` (`0.0 mm`)** / `OFF` |
| *2 (Preserved History)* | *Earlier 4-Carrier Plate (never uploaded; superseded)*<br>`3× DK1 R5` (`2×3`, `ABX00107`) + `1× DP1 R5` (`4×2`, `#5743`) | [`r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf) | [`r5-plate2-duplo-carriers.3mf`](print/r5-plate2-duplo-carriers.3mf) | [`dk1_knob_carrier.stl`](print/dk1_knob_carrier.stl) · [`dp1_gamepad_carrier.stl`](print/dp1_gamepad_carrier.stl) | `25.94 g` · `1h 2m 23s` (`61` layers) | `OFF` (`0.0 mm`) / `OFF` |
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

| Plate 1 Saved G-Code Audit (`SB1 R5 + HL1/HR1 R5`) | Historical Four-Carrier Plate 2 Audit (`3× DK1 R5 + 1× DP1 R5`; superseded) |
| --- | --- |
| [![Saved U1 G-code audit for R5 Plate 1 base and hinges](verification/u1-gcode-r5-plate1-base-hinges.png)](verification/u1-gcode-r5-plate1-base-hinges.png) | [![Saved U1 G-code audit for R5 Plate 2 DUPLO carriers](verification/u1-gcode-r5-plate2-carriers.png)](verification/u1-gcode-r5-plate2-carriers.png) |

[![Captive PIP hinge HL1 R5 saved U1 wall-path separation across all 110 layers](verification/u1-gcode-r5-hinge-walls.png)](verification/u1-gcode-r5-hinge-walls.png)

- **Plate 1 (`241` layers, `X[16.21..253.79]`, `Y[11.21..252.26]` mm on `270 × 270` bed):** Open hollow underside vents + `84` open `Ø6.50 mm` stud bores save PLA and act as underside cable-tie passages; `SB1 R5 DUPLO` and debossed `S5` IDs remain resolved in the saved toolpaths away from mating surfaces; self-supporting `45°` arched pedestals require `0` supports; all `110` layers of both `HL1 R5` and `HR1 R5` keep Body A and Body B separated (`Layer 1 = 3.226 mm`, tightest bearing layer `Z = 19.40 mm = 0.435 mm` est. wall gap, mid-height `Z = 11.20 mm = 0.992 mm`; [`verification/hinge-walls.json`](verification/hinge-walls.json)).
- **Plate 2 — Current Three-Control Plate (`62` layers, `21.24 g` / `51m 43s`, `X[66.31..229.69]`, `Y[96.31..159.69]` mm, `T0`, `220°C / 65°C`, `Supports OFF`, `Brim OFF`):** Prints `1× DK1 R5` (unchanged SHA `f9042564`), `1× DJ1 R5` (new), and `1× DP1 R5` (unchanged SHA `8b54a397`) skirt-down with exact `LEGO.scad` `1.60 mm` walls, `1.57 mm` inner splines, `Ø13.10 mm` clutch tubes (`2`/`3`/`3`), `Z = 6.40 mm` short straight underside roof bridges (`<= 7.75 mm`), resolved `DK1 R5 / DJ1 R5 / DP1 R5` glyphs, and all `14` board pilot holes (`4× M3`, `6× M3`, `4× M2.5`). See [`verification/three-controls-verification.json`](verification/three-controls-verification.json).

| Three-Control Plate Trio & `DJ1 R5` Exact Cross-Section | Fitted Three-Control Deck Concept (Source-Limited) |
| --- | --- |
| [![R5 three-control carrier plate trio, inverted DUPLO clutch tubes, and DJ1 R5 STL cross-section](images/05-r5-three-controls-plate-preview.png)](images/05-r5-three-controls-plate-preview.png) | [![R5 fitted three-control deck concept with COM-15168 on DJ1 R5, ABX00107 on DK1 R5, and #5743 on DP1 R5](images/06-r5-three-controls-fitted-deck.png)](images/06-r5-three-controls-fitted-deck.png) |

[![Saved U1 G-code audit for R5 three-control carrier plate](verification/u1-gcode-r5-three-controls.png)](verification/u1-gcode-r5-three-controls.png)

- **Historical Plate 2 (`61` layers, `X[58.31..185.69]`, `Y[91.31..189.69]` mm, preserved):** Earlier `3× DK1 R5 + 1× DP1 R5` plate never uploaded; exact files preserved in [`print/r5-plate2-duplo-carriers.3mf`](print/r5-plate2-duplo-carriers.3mf) and [`print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf).
- **Plate 3 — Screwless DUPLO Hinge-Foot Retainers (`257` layers, `19.93 g` / `6.682 m` / `56m 14s`, `X[71.78..198.22]`, `Y[115.16..154.84]` mm, `T0`, `220°C / 65°C`, `Supports OFF`, `Brim OFF`):** Prints `1× HF1L R5` + `1× HF1R R5` side-on (`Z_print = 0` on flat outboard riser face) so continuous XY-plane extrusions run unbroken through the riser, broad top retaining arm (`9.6 × 5.8 mm`, `+1.55 mm` clear of rotating `L1`/`R1` across `0°..110°`), and compliant cantilever arch snap-latch (`t = 1.35 mm`, `L = 23.4 mm`, `~0.78%` modeled bending strain). Layer 1 carries properly mirrored bottom-debossed `HF1L R5` / `HF1R R5` IDs; `Z = 21.80 mm` forms the peaked `45°` arch barb + `Ø5.6/Ø5.0` counterbore locating boss; `Z = 27.60..49.00 mm` forms both `9.46 mm` inscribed Row 6 DUPLO stud cavities (`1.57 mm` splines + wall-flex notches + `<= 2.82 mm` `45°`-arched peak closures). See [`verification/hinge-feet-verification.json`](verification/hinge-feet-verification.json).

| `HF1L R5` & `HF1R R5` Detail + Exact STL Cross-Section | Installed Screwless Retainers with Existing `HL1/HR1`, `SH1 R3` & 3 Controls |
| --- | --- |
| [![R5 screwless DUPLO hinge-foot retainers HF1L and HF1R detail and STL retention section](images/07-r5-hinge-feet-detail-and-section.png)](images/07-r5-hinge-feet-detail-and-section.png) | [![R5 assembled deck with HF1L and HF1R retainers capturing existing HL1/HR1 feet while preserving DJ1, DK1, and DP1](images/08-r5-hinge-feet-assembled-deck.png)](images/08-r5-hinge-feet-assembled-deck.png) |

[![Saved U1 G-code audit for R5 Plate 3 screwless DUPLO hinge-foot retainers](verification/u1-gcode-r5-hinge-feet.png)](verification/u1-gcode-r5-hinge-feet.png)

---

## 4. Functional `16 mm` DUPLO Clutch, Relocation & Mechanical Clearances

**Current three-control layout:** carrier centers are DJ1 **`(-80, 76)`**, DK1 **`(+16, 84)`**, DP1 **`(+32, 28)`**, in the CAD base datum (+Y toward the hinges). DJ1 is one 16 mm row toward the hinges from the old `(-80, 60)` reservation. **Do not use that old reservation for the installed joystick:** its modeled thumb sweep overlaps the front stop by `21.948 mm³`. The current layout and sampled connector checks are in [three-control verification](verification/three-controls-verification.json). Check full stick travel with the lid open; remove DJ1 before folding unless the actual cap height and clearance have been checked. Current modeled folded headroom is only `0.8 mm` to the bezel, using an illustrative cap envelope.

The original four-control checks below are preserved as dated design history; they do not replace the current three-control placement above.

- **Geometry & Attribution:** Stud dimensions are reproduced from the source parameters; carrier walls, inner splines (`1.57 mm`) and clutch tubes (`Ø13.10 mm`) are generated with [`modular-accessory-mounts/source/vendor/LEGO.scad`](../../../modular-accessory-mounts/source/vendor/LEGO.scad) by **Christopher Finke (MIT License)** (`stud_spacing = 16.00 mm`, `stud_diameter = 9.40 mm`, `hollow_stud_inner_diameter = 6.50 mm`, `stud_height = 4.50 mm`, `wall_play = 0.10 mm`, `stud_play = 0.03 mm`, `stud_rescale = 1.00`). *LEGO® and DUPLO® are trademarks of the LEGO Group, which does not sponsor, authorize, or endorse this project; stock-LEGO physical clutch qualification is `Not tested`.*
- **Clutch Engagement Verification ([`verification/motion-clearance.json`](verification/motion-clearance.json)):**
  - `DK1 R5` (`2×3`) at `K1 (-32, 84)` and `DP1 R5` (`4×2`) at `GP (32, 28)` both show **`0.000 mm³`** nominal seated interference (`+1.70 mm` stud-top air gap).
  - Translating `±0.25 mm` laterally triggers symmetric stud-to-spline/tube clutch interference (`DK1 R5`: `±X = 4.37 mm³`, `±Y = 3.47 mm³`; `DP1 R5`: `±X = 4.32 mm³`, `±Y = 6.10 mm³`), confirming lateral geometric constraint; this does not measure vertical retention force.
  - **Five empty-carrier relocation checks pass (`0.000 mm³`):** Moving `DK1 R5` (`-80, 52`, `+80, 84`, `-32, 52`) or `DP1 R5` (`-48, 28`, `+16, 92`) clears `SB1 R5`, front stop pillars, and the folded `0°` `SH1 R3` lid. These checks omit the carried boards and neighboring controls; the populated default layout has its own fold check.
- **Folded `0°` Headroom & `56`-Pose Sweep (`0°..110°` every `2°`):** Raising the hinge axis `+2.0 mm` over `R4` (`Y = 158, Z = 59.0 mm`; unchanged `HL1/HR1` hinge geometry) seats `SH1 R3`'s outer frame on two hollow front closed-stop pillars (`X = ±99.5`, `Z = 46.80 mm`) located outside the `12`-column (`X ∈ [-96, +96]`) DUPLO field:
  - **Installed controls (modeled):** `3× ABX00107` illustrative caps (`Z = 37.80 mm`) clear the folded bezel by **`+9.00 mm`** (`+11.20 mm` to cover glass); official Adafruit `#5743` STL (`Z = 25.27 mm`) clears by **`+21.53 mm`**.
  - **Historical uninstalled reservation — not the current DJ1 position:** SparkFun `COM-15168` (`2×4` DUPLO footprint at `(-80, 60)`, `25.4 × 50.8 mm` 6-hole EAGLE PCB + `Ø46 mm` thumb sweep, NOT installed):** `32.0 mm` modeled envelope clears folded bezel by **`+1.00 mm`** (`+3.20 mm` to glass) — physical thumbstick cap height remains unmeasured and unqualified for folded fit.
  - **Overtravel & Overclose Stops:** `+113°` hits both hinge rear hard stops (`2` hits); `-0.8°` overclose contacts `SB1 R5` front stops against `SH1 R3` outer frame ONLY (`0` contact with glass, knobs, or `#5743`).
- **Serviceability & Cable Boundaries:**
  - Open `110°` discrete-sampled insertion/extraction checks pass (`0.000 mm³`) for `HL1/HR1 R5` (`51`-step vertical drop + `Ø7 mm` driver), `SH1 R3` (`46`-step lift-out from saddle cups), all `4` carriers (sampled drop), dual USB-C (`54 mm`), `H1 HY2.0` (`25 mm`), `SD1` (`20 mm`), and all `4` Qwiic JST-SH plugs (`14 mm`); oversized USB-C negative blocker triggers `332.9 mm³`.
  - **Inherited `SH1 R3` Port Caveat ([`hinge-lab/CABLES.md`](../../hinge-lab/CABLES.md)):** Because `R5` reuses printed `SH1 R3` unchanged, rear-spine ribs around `USB-C2` (`native USB/CAN`) and `H3` (`UART2`) remain tighter for oversized plug overmolds; use compact/right-angle plugs and **unplug external rear cables before folding** (no travel latch — secure shell or lift out `SH1 R3` for transport).
  - **Electrical Pending (Zero Servos Inside):** Open rear bus bay (`117 mm` rear notch + hollow underside wire-tie bores) reserves space for pending accessory isolation (`3` same-address `ABX00107` knobs require isolation; `TCA9548A` does **not** isolate upstream `CH422G` `0x38–0x3B` writes) and verified `H1` `HY2.0` (`1=VCC, 2=GND, 3=SDA, 4=SCL`) to Qwiic `JST-SH` (`1=GND, 2=3V3, 3=SDA, 4=SCL`) `3.3 V` crossover.

---

## 5. Hardware BOM, Assembly & First-Fit Physical Acceptance (`Not tested`)

**Minimal Fastener BOM (in addition to `4× M3 × 8 mm` already in `SH1 R3`):**
- `2× M3 × 8 mm` machine screws *(OR zero screws using Plate 3 **`HF1L R5` + `HF1R R5`** screwless DUPLO hinge-foot retainers below!)* — drop `HL1 R5` and `HR1 R5` straight into `SB1 R5` rear pedestals (`Z = 42.0 mm`) and either fasten vertically from above (`Ø7 mm` driver clearance verified) or snap `HF1L R5` / `HF1R R5` straight down over the flanges and Row 6 DUPLO studs (no screws, pins, or glue).
- `4× M3 × 5 mm` screws (`2` minimum diagonal) — mount the one `ABX00107` knob onto `DK1 R5` (`2.80 mm` solder standoffs; `4.3 mm` blind pilots never pierce the DUPLO clutch cavity; nominal 5 mm screws leave about 0.9 mm bottom clearance through a 1.6 mm PCB; verify real screw length).
- `4× M2.5 × 5 mm` screws (`2` minimum diagonal) — mount Adafruit `#5743` onto `DP1 R5` (`2.80 mm` solder standoffs; open rear `CONN3` Qwiic clearance).
- `4× M3 × 5 mm` screws at H1–H4 (the two pairs away from the stick) — mount SparkFun `COM-15168` (`25.4 × 50.8 × 1.6 mm`, six `Ø3.302 mm` holes at `x = 2.54/22.86`, `y = 2.54/27.94/48.26 mm` from manufacturer EAGLE [`Qwiic_Joystick.brd`](../../../retro-mini/proposals/accessories-v0.1/source/vendor/Qwiic_Joystick.brd), blob `192ada4285d81558d03dc56e868513e83b40377f`) onto **`DJ1 R5`** (`3.00 mm` open standoffs + `0.50 mm` recessed `S1` solder pocket = `3.50 mm` under thumbstick retaining legs; `4.40 mm` blind `Ø2.75 mm` pilots terminate at `Z = 6.40 mm`, `+0.20 mm` above the `6.20 mm` DUPLO clutch ceiling; side alignment rails cover the gimbal half only so `J1` `-X` and `J4` `+X` Qwiic connectors stay open; `DJ1 R5` ID remains visible at `Y = +28.4 mm` with the PCB installed). Recommended default `SB1 R5` station `(-80, 76)` clears the front stop pillar by `+7.8 mm` for the illustrative `Ø46 mm` thumb sweep and leaves `+0.80 mm` bezel (`+3.00 mm` glass) headroom over the conservative `32 mm` cap estimate — **verify actual thumbstick cap height physically before closing the lid**.

**Joystick fastener clearance:** H5/H6 nearest the stick have only about 2.84 mm from screw axis to the adjacent mechanism outline in EAGLE. A Ø6 mm head can foul; leave those two supported holes unused initially. Optional screws there need heads no wider than Ø5 mm and a physical movement check. Use 5 mm screw length: through the assumed 1.6 mm board, this leaves about 1.0 mm bottom clearance in the 4.4 mm blind pilot. A 6 mm screw has no nominal bottom allowance. Board thickness, solder protrusion and mechanism height are reference assumptions, not measurements of the owner’s specimen.

**First-Fit Physical Acceptance Checklist (Record observed outcome on printed parts — currently ALL `Not tested`):**
1. **`HL1 R5` & `HR1 R5` PIP Breakaway (`Not tested`):** Confirm both hinges free cleanly by hand without cracking the `45°` conical trunnions, rotate smoothly `0°..110°`, and hold `SH1 R3` without unintended axial pop-out.
2. **Reused `SH1 R3` Drop-In & Folded Front Stops (`Not tested`):** Drop already-printed `SH1 R3` into both rotating cups, close slowly to `0°`, and confirm `SH1 R3` outer frame lands squarely on both front stop pillars (`X = ±99.5`) with clear daylight above knob caps and `#5743` before applying pressure. Remove DJ1 first unless its actual stick/cap has been qualified for this motion; the illustrative `0.8 mm` headroom is not a physical clearance guarantee.
3. **`DK1 R5` / `DJ1 R5` / `DP1 R5` DUPLO Clutch & Relocation (`Not tested`):** Test empty carriers on the studs first; install populated controls only at the current layout above, then check any relocation for board, finger and cable clearance; confirm repeatable hand-removable retention without cracking `1.6 mm` walls or splines. (Optional check against a stock DUPLO brick may be logged separately; stock-LEGO fit is not guaranteed.)
4. **Board Mounting & Cable Routing (`Not tested`):** Dry-fit `ABX00107`, SparkFun `COM-15168`, and `#5743` on their carriers before driving the recommended `5 mm` screws (stop immediately if a screw bottoms or flexes a PCB); verify both SparkFun Qwiic connectors and the other plugs clear neighboring carriers. Exercise full joystick travel with the lid OPEN. Unplug rear USB-C/H1 cables and remove the joystick carrier before folding until actual cap clearance is confirmed.
5. **Screwless `HF1L R5` / `HF1R R5` Fitting & Removal (`Not tested`):** Seat existing `HL1 R5` / `HR1 R5` inside `SB1 R5` rear pedestals (`Y = 158, Z = 59` axis unchanged). Align `HF1L R5` (left, Cols `0–1`, `Y = 116`) and `HF1R R5` (right, Cols `10–11`, `Y = 116`) straight above the Row 6 studs and press straight down (`-Z`) until the DUPLO foot seats flush at `Z = 1.6 mm`, the locating boss drops into the `Ø6.2 mm` counterbore, and the peaked arch barb clicks under the `Z = 32.8 mm` pedestal arch roof (stop immediately if excessive force is needed). Verify `0°..110°` screen swing clears both top arms and arch latches, and verify `DJ1 (-80, 76)`, `DK1 (+16, 84)`, `DP1 (+32, 28)` and rear cables remain clear. To remove without tools, pinch the exposed outboard thumb release tab `~2.2 mm` forward (`-Y`) to clear the arch peak and lift straight up (`+Z`). **Physical snap force, PLA creep/fatigue, and DUPLO clutch tightness on printed `SB1 R5` are unknown until tested.**

---

## 6. Part IDs, SHA-256 Hashes & Reproduction Commands

| Physical ID | File | Bounds (`mm`) | Volume (`cm³`) | Bodies | SHA-256 (`first 16 hex`) |
| --- | --- | --- | --- | --- | --- |
| **`SB1 R5`** | [`print/base.stl`](print/base.stl) | `238.0 × 172.0 × 48.2` | `119.46` | `1` | `a594812364337cc8` |
| **`HL1 R5`** (`S5`) | [`print/left.stl`](print/left.stl) | `38.0 × 55.0 × 22.0` | `16.41` | `2` | `3d7e85e8c9fa0f23` |
| **`HR1 R5`** (`S5`) | [`print/right.stl`](print/right.stl) | `38.0 × 55.0 × 22.0` | `16.41` | `2` | `0bbdc9b4d9ce459b` |
| **`DK1 R5`** | [`print/dk1_knob_carrier.stl`](print/dk1_knob_carrier.stl) | `31.8 × 47.8 × 12.2` | `5.16` | `1` | `f904256473db7eaa` |
| **`DJ1 R5`** *(new)* | [`print/dj1_joystick_carrier.stl`](print/dj1_joystick_carrier.stl) | `31.8 × 63.8 × 12.4` | `6.35` | `1` | `dfd3d442de549551` |
| **`DP1 R5`** | [`print/dp1_gamepad_carrier.stl`](print/dp1_gamepad_carrier.stl) | `63.8 × 31.8 × 12.2` | `6.24` | `1` | `8b54a397f74adf02` |
| **`HF1L R5`** *(new)* | [`print/hf1l_hinge_foot.stl`](print/hf1l_hinge_foot.stl) | `52.9 × 40.1 × 51.5` | `11.57` | `1` | `b373138197f5d267` |
| **`HF1R R5`** *(new)* | [`print/hf1r_hinge_foot.stl`](print/hf1r_hinge_foot.stl) | `52.9 × 40.1 × 51.5` | `11.57` | `1` | `445caf19ef85f16b` |
| **Plate 1 U1** | [`print/u1-sliced/r5-plate1-base-hinges-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate1-base-hinges-u1-generic-pla.gcode.3mf) | `X[16.2..253.8] Y[11.2..252.3]` | `152.08 g` | `3` objs | `eecfb01a4ae78090` |
| **Plate 2 U1 (3-Control)** | [`print/u1-sliced/r5-plate2-three-controls-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate2-three-controls-u1-generic-pla.gcode.3mf) | `X[66.3..229.7] Y[96.3..159.7]` | `21.24 g` | `3` objs | `f56c7d095d861562` |
| **Plate 3 U1 (Hinge Feet)** | [`print/u1-sliced/r5-plate3-hinge-feet-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate3-hinge-feet-u1-generic-pla.gcode.3mf) | `X[71.8..198.2] Y[115.2..154.8]` | `19.93 g` | `2` objs | `72e0be1fe73a861f` |
| *Plate 2 U1 (History)* | [`print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf`](print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf) | `X[58.3..185.7] Y[91.3..189.7]` | `25.94 g` | `4` objs | `98f2ab4817374101` |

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

# 4. Build, verify, slice & render the combined 3-control plate (1x DK1 R5 + 1x DJ1 R5 + 1x DP1 R5)
uv run --with numpy --with scipy --with trimesh --with manifold3d --with shapely --with pillow --with rtree --with networkx \
  python3 projects/3d-printed-designs/retro-command-deck/revisions/r5-duplo/source/build_three_controls.py

# 5. Build, verify, render & slice the 2-piece screwless DUPLO hinge-foot retainers (HF1L R5 + HF1R R5)
uv run --with numpy --with scipy --with trimesh --with manifold3d --with shapely --with pillow --with rtree --with networkx \
  python3 projects/3d-printed-designs/retro-command-deck/revisions/r5-duplo/source/build_hinge_feet.py
```

**Source & Parameter Files:** [`cad/parameters.json`](cad/parameters.json) · [`cad/r5_duplo_saddle.scad`](cad/r5_duplo_saddle.scad) · [`cad/dj1_joystick_carrier.scad`](cad/dj1_joystick_carrier.scad) · [`cad/hf1_hinge_feet.scad`](cad/hf1_hinge_feet.scad) · [`part-ids.json`](part-ids.json) · [`verification/geometry-verification.json`](verification/geometry-verification.json) · [`verification/motion-clearance.json`](verification/motion-clearance.json) · [`verification/slicer-verification.json`](verification/slicer-verification.json) · [`verification/hinge-walls.json`](verification/hinge-walls.json) · [`verification/three-controls-verification.json`](verification/three-controls-verification.json) · [`verification/hinge-feet-verification.json`](verification/hinge-feet-verification.json).
