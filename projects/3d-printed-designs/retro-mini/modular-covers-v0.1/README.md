# Retro Mini — Modular Faceplates (`v0.1`)

[Retro Mini enclosure](../README.md) · [Interface specification (`INTERFACE.md`)](INTERFACE.md) · [Internal I2C accessories proposal (`v0.1`)](../proposals/accessories-v0.1/README.md) · [3D printed designs](../../README.md) · [Waveshare RLCD 4.2 project](../../../waveshare-rlcd-4.2/README.md)

**Status (`2026-12-03`):** **CAD-verified, unprinted successor modules (`v0.1`).** Authorized printable `.stl` and editable `.step` exports are provided below for physical qualification on the owner's unchanged **`07` `Retro-Mini-Original-Unibody-Rounded`** base. No `.gcode` or slicer dispatch has been run.

> [!IMPORTANT]
> **Dated CAD state checkpoint (`2026-12-03`):**
> - **Baseline owner physical report (`2026-12-03`):** On the earlier one-piece `08` cover (printed `2026-12-02`), the cover does not fully seat, `X/Y/A/B` sit flush with the enclosure without adequate finger access/travel, and the smaller buttons (`Start`/`Select`) require a tool (gamepad connector/body interference is suspected, not confirmed). Both `07` and `08` remain untouched and recoverable under [`../reference/`](../README.md).
> - **Digital / CAD checks completed (`2026-12-03`):** Single valid B-rep solid per module; closed watertight manifold `.stl` print meshes; `0.0 mm³` active-pixel occlusion across `±1.60 mm` X / `±0.65 mm` Y display tolerances; `0.0 mm³` collision against `#5743` + mated `CONN3` JST-SH plug/bend, `COM-15168` (`Rz(+90°)` + swept cap), RLCD `19` structural/port solids, right-edge microSD/USB-C corridors, top buttons, and `Zone R` rear floor; `0.0 mm³` cover-to-cover clash along sampled linear removal vectors (`t = 0..40 mm`); procedural label strokes verified `≥ 0.96 mm` (`> 2 × 0.42 mm` archived line width). Browser HTML viewer review: not applicable (headless FreeCAD `1.1.1` + Blender `5.1.1` workflow).
> - **Retention review:** Screen hooks are geometric snap candidates; the lower cover is a friction-fit candidate with 0.185 mm nominal lateral interference and no under-lip hook. Holding force, creep and repeatable retention are unresolved; see [review limits](INTERFACE.md#review-limits-and-retention-qualification).
> - **Pending physical acceptance:** New `v0.1` modules are **unprinted**. Physical seating on `07`, repeatable screen-hook and lower friction-fit holding force and multi-cycle PLA fatigue life, tool-free reach and full press/release travel on all buttons/sticks, physical STEMMA QT & microSD service access, and corner pixel visibility must be confirmed on a physical test print before claiming hardware qualification.

---

## Studio renders & configuration views

Generated from [`source/build_covers.py`](source/build_covers.py) → [`source/render_covers.py`](source/render_covers.py) (headless FreeCAD `1.1.1` + Blender `5.1.1` Cycles).

### 1. Assembled modular faceplates on unchanged `07` base
![Assembled modular covers v0.1](outputs/01-assembled-modular-covers-annotated.png)

### 2. Separated modules & independent linear removal paths
![Separated / exploded modular covers v0.1](outputs/02-separated-exploded-modules-annotated.png)

### 3. Interchangeable mix-and-match configurations (`Screen-Only`, `Control-Only`, `Dev-Blank`)
![Interchangeable modular configurations](outputs/03-interchangeable-configurations-annotated.png)

### 4. Lower Control Cover close-up: enlarged `#5743` bay, `CONN3` JST-SH alcove & verified labels
![Lower control cover cutout and labels close-up](outputs/04-lower-cover-cutout-and-labels-annotated.png)

Editable vector SVG overlays and raw renders: [`01-assembled-modular-covers-annotated.svg`](outputs/01-assembled-modular-covers-annotated.svg) ([raw](outputs/01-assembled-modular-covers.png)), [`02-separated-exploded-modules-annotated.svg`](outputs/02-separated-exploded-modules-annotated.svg) ([raw](outputs/02-separated-exploded-modules.png)), [`03-interchangeable-configurations-annotated.svg`](outputs/03-interchangeable-configurations-annotated.svg) ([raw](outputs/03-interchangeable-configurations.png)), [`04-lower-cover-cutout-and-labels-annotated.svg`](outputs/04-lower-cover-cutout-and-labels-annotated.svg) ([raw](outputs/04-lower-cover-cutout-and-labels.png)).

---

## Printable individual exports (`print/`) vs assembled CAD (`cad/`)

Individual `.stl` files in [`print/`](print/) are oriented **front-face down (`Z_min = 0.0 mm`)** for flat-bed printing on a `180 × 180 mm` bed without front-surface supports. Assembled-pose `.step` files in [`cad/`](cad/) share the canonical `07` coordinate system (`mm`) and are kept strictly separate from print meshes. Full metrics and hashes are recorded in [`outputs/covers-validation-report.json`](outputs/covers-validation-report.json).

| Module / File | Print STL (`Z_min = 0` flat bed) | Print envelope (`X × Y × Z`, `mm`) | Editable STEP (assembled `07` pose) | Role |
| --- | --- | --- | --- | --- |
| **Screen Faceplate (`v0.1`)** | [`Retro-Mini-Screen-Cover-v0.1.stl`](print/Retro-Mini-Screen-Cover-v0.1.stl) (`2,288` facets) | `129.0 × 87.3 × 24.4` | [`Retro-Mini-Screen-Cover-v0.1.step`](cad/Retro-Mini-Screen-Cover-v0.1.step) | `60°` RLCD bezel (`91.0 × 69.4` window), 4-point rail/crossbar clips, open `+X` microSD & USB-C access. |
| **Lower Control Cover — Labeled (`v0.1`)** | [`Retro-Mini-Lower-Control-Cover-v0.1.stl`](print/Retro-Mini-Lower-Control-Cover-v0.1.stl) (`20,508` facets) | `129.0 × 58.6 × 18.6` | [`Retro-Mini-Lower-Control-Cover-v0.1.step`](cad/Retro-Mini-Lower-Control-Cover-v0.1.step) | `12°` control cover: full `#5743` + `CONN3` JST-SH cutout, concealed center bridge, `Ø32.4/34.4` joystick port, procedural console labels. |
| **Lower Control Cover — Dev-Blank (`v0.1`)** | [`Retro-Mini-Lower-Control-Cover-Dev-Blank-v0.1.stl`](print/Retro-Mini-Lower-Control-Cover-Dev-Blank-v0.1.stl) (`2,758` facets) | `129.0 × 58.6 × 18.6` | [`Retro-Mini-Lower-Control-Cover-Dev-Blank-v0.1.step`](cad/Retro-Mini-Lower-Control-Cover-Dev-Blank-v0.1.step) | Optional unlabeled lower module sharing the exact `v0.1` slot interface (`labels=False`). |
| **Assembled Preview (`07 + v0.1` modules)** | *(Do not print as one piece)* | `130.0 × 131.0 × 117.2` (posed) | [`Retro-Mini-Modular-Covers-Assembly-v0.1.step`](cad/Retro-Mini-Modular-Covers-Assembly-v0.1.step) | Multi-body clearance/inspection compound (`07` + `Screen v0.1` + `Lower Labeled v0.1`). |

---

## Print settings basis & single-color label geometry

Prior archived `.3mf` project files for Prints `07` (`SHA-256` `78531c3487e2a134...`) and `08` (`SHA-256` `c98e19b66f113248...`) specify the following Bambu Studio parameters (**archived project reference, not confirmation of current machine calibration**):

| Parameter | Archived `07`/`08` `.3mf` value | `modular-covers-v0.1` design choice & rationale |
| --- | --- | --- |
| **Printer / nozzle** | Bambu Lab A1 mini, `0.40 mm` nozzle | Both `129.0 × 87.3 mm` and `129.0 × 58.6 mm` modules fit flat on the `180 × 180 mm` bed. |
| **Layer / first-layer height** | `0.20 mm` / `0.20 mm` | Plate thickness = **`2.60 mm` (`13` exact layers)**; deboss depth = **`0.60 mm` (`3` exact layers)** leaving `2.00 mm` (`10` solid layers) backing. |
| **Outer / inner wall width** | `0.42 mm` outer/nominal, `0.45 mm` inner (`4` walls, Generic PLA) | Minimum 2-wall stroke = `2 × 0.42 = 0.84 mm`. Chosen procedural capsule strokes = **`0.96 mm`** (`START`/`SELECT`) and **`1.00 mm`** (`X/Y/A/B` & `^ v < >` chevrons), i.e., `2.29–2.38` outer-wall widths with zero acute sub-nozzle tips. |
| **Font / license provenance** | N/A | 100% procedural rounded-capsule geometry in [`source/build_covers.py`](source/build_covers.py) (`MIT`); zero external font files required. Multi-color AMS inlays remain a future roadmap item only. |
| **Verified button names** | Verified in [`5743-mini-gamepad-qt.brd`](../../../../hardware/qwiic-oled/source/5743-mini-gamepad-qt.brd) (`layer 172`) | Diamond: **`X`** top, **`Y`** left, **`A`** right, **`B`** bottom. Small buttons: **`START`** left (`SW7`, `X_deck=-33.25`), **`SELECT`** right (`SW6`, `X_deck=-27.41`), with `1.00 mm` pointer ticks aimed at each switch. |

---

## Changelog (`modular-covers-v0.1` vs historical `08`)

1. **Split one-piece L-shell into two independent modules** (`Screen-Cover-v0.1` + `Lower-Control-Cover-v0.1`) separated by a **`4.02 mm` 3D bevel-crease gap** ([`INTERFACE.md`](INTERFACE.md)), eliminating the `48°` mid-air overhang support requirement of `08` and providing independently sampled cover paths (elastic release remains unverified).
2. **Replaced tight individual `#5743` button holes with an enlarged full-module open cutout** (`52.80 × 25.40 mm` bay + `16.00 × 14.00 mm` `CONN3` STEMMA QT plug/bend/pinch alcove + `10.0 × 9.0 × 1.6 mm` rear underside cable-exit channel):
   - In `08`, `X/Y/A/B` caps (`Z_deck = -0.53 mm`) sat sunken inside `Ø7.0 mm` wells, `Start`/`Select` (`Z_deck = -3.63 mm`) sat `3.63 mm` down `Ø3.8 mm` holes requiring a tool, and the `-2.70 mm` solid deck sat directly over the mated JST-SH plug zone (`Y_deck > 43.3 mm`).
   - In `v0.1`, 100% of the `#5743` PCB (`50.80 × 22.86 mm`) and `CONN3` plug/cable envelope are unobstructed from above while `07`'s `-7.10 mm` tray seat continues supporting `#5743` underneath.
3. **Candidate tray friction legs & screen rail hooks:** Added `+0.20 mm` axial shoulder clearance on the 4 lower tray clips (`seat + 2.55 mm` vs `07`'s `seat + 2.35 mm` guide tabs) and created 4 dedicated 5-wall (`2.10 mm`) rail/crossbar clips on `Screen-Cover-v0.1` clearing the right-edge microSD (`idx 255`) and USB-C (`idx 502`) service corridors.
4. **Added single-color debossed console arrows & verified `#5743` labels** outside finger/clip surfaces, plus the interchangeable `Dev-Blank` lower cover variant.

---

## Physical print acceptance & service checklist

- [ ] **Print orientation:** Slice [`Retro-Mini-Screen-Cover-v0.1.stl`](print/Retro-Mini-Screen-Cover-v0.1.stl) and [`Retro-Mini-Lower-Control-Cover-v0.1.stl`](print/Retro-Mini-Lower-Control-Cover-v0.1.stl) flat on `Z = 0` (`0.40 mm` nozzle, `0.20 mm` layer, `0.42 mm` outer wall, PLA). Confirm `START`/`SELECT`, `X/Y/A/B`, and `^ v < >` grooves preview cleanly at layer `1–3`.
- [ ] **Independent seating & removal:** Seat `Lower-Control-Cover-v0.1` onto `07` alone, verify flush seating against all 4 tray guides, then snap `Screen-Cover-v0.1` on and remove each module in both orders (`Screen` first, then `Lower` first) without prying tools or module contact.
- [ ] **All-button & joystick travel:** Confirm bare-finger reach and full press/release travel on `#5743` `X`, `Y`, `A`, `B`, `Start` (left), `Select` (right), left mini-joystick, and right SparkFun `COM-15168` stick sweep + push-click.
- [ ] **Connector & microSD service:** Plug/unplug the `#5743` `CONN3` STEMMA QT cable through the rear alcove and insert/eject a microSD card along `+X` on the right RLCD edge with both covers installed.
- [ ] **Full active-area check:** Verify all four corners and borders of the `84.8 × 63.6 mm` RLCD active area (including the shared app status overlay) remain 100% visible without bezel clipping.

For SD storage plans, see the [offline storage roadmap](../../../../docs/LOCAL-STORAGE.md). This revision only preserves the socket and service space.
