# Enclosures — visual development record

[Design gallery](README.md) · [Build pipeline](../../docs/HARDWARE-TO-MOCKUP.md) · [Pick the next task](../../docs/PIPELINE.md)

Follow the experiments from a shape on screen to a printed part that fits. Each revision keeps its own models, print files and evidence. The pictures below are CAD renders or viewer captures, **not photographs of successful physical tests**. Status recorded December 3, 2026; each project guide carries later updates.

## On the bench: parts that can move between enclosures

[![ModMount tolerance feet, removable clips and comparison pieces](modular-accessory-mounts/images/01-first-print-coupons.png)](modular-accessory-mounts/README.md)

**ModMount v0.1:** three clearances test the same keyed foot and replaceable release clip. The goal is to move a component carrier between Retro Mini and ditherCam without redesigning the carrier.

[First-print plate](modular-accessory-mounts/print/first-print-coupons.3mf) · [Individual models](modular-accessory-mounts/print/) · [Editable OpenSCAD](modular-accessory-mounts/cad/modmount.scad) · [Source dimensions and licenses](modular-accessory-mounts/sources.json) · [Validation and reproduction](modular-accessory-mounts/verification/geometry-verification.json) · [Physical test sheet](modular-accessory-mounts/ACCEPTANCE.md)

| Revision / experiment | Question | Recorded result | Next test |
| --- | --- | --- | --- |
| v0.1 T1 / T2 / T3 | Which per-side clearance works: 0.12 / 0.20 / 0.28 mm? | Mesh and U1 slicing checks passed; **physical fit not tested**. | Seat, release and compare play on the actual printer/material. |
| v0.1 replaceable clip | Can the carrier hold upside down and still release by hand? | Modeled pinch-release path checked; holding force and PLA life unknown. | Insulated dummy mass over a soft surface, then cycling and dwell; no electronics needed for the first test. |
| v0.1 case sections | Can the same carrier fit both platforms? | Two case-derived coupon designs published. | Print both sections and cross-fit the same carrier. Retrofit attachment to the existing Retro Mini case remains unresolved. |
| [v0.2 / R2 identified parts and fit dashboard](modular-accessory-mounts/revisions/v0.2/README.md) | Can each printed specimen be identified and its result recorded? | Twelve labeled meshes, unchanged mating interface, [U1/A1 mini slice and glyph checks](modular-accessory-mounts/revisions/v0.2/verification/), and a local specimen log. **Physical fit: Not tested.** | [Print the R2 coupons](modular-accessory-mounts/revisions/v0.2/print/first-print-coupons-v02.3mf), follow the [bench dashboard](https://yury-g.github.io/OpenToy-Coursework/modmount/), and export exact specimen results. |

[![R2 adds physical part codes while preserving v0.1 mating geometry](modular-accessory-mounts/revisions/v0.2/images/01-first-print-coupons-v02.png)](modular-accessory-mounts/revisions/v0.2/README.md)

R2 adds readable design codes and specimen records; the original v0.1 files above remain available. [Choose a reproduction stage](modular-accessory-mounts/PIPELINE.md) for CAD, checks, slicing, print files, viewer deployment or physical acceptance.

## Retro Mini: a fit problem leads to separate covers

| Separate screen and control covers | Larger control opening |
| --- | --- |
| [![Exploded independent covers on the retained Retro Mini base](retro-mini/modular-covers-v0.1/outputs/02-separated-exploded-modules-annotated.png)](retro-mini/modular-covers-v0.1/README.md) | [![Control cutout and printed console labels](retro-mini/modular-covers-v0.1/outputs/04-lower-cover-cutout-and-labels-annotated.png)](retro-mini/modular-covers-v0.1/README.md) |

1. **December 2 — base 07 and cover 08 printed and assembled.** The [frozen STEP files and provenance](retro-mini/README.md#frozen-editable-baseline-cad-reference-mm) preserve that starting point. Earlier 01–06 fit experiments remain described as history, not the active case.
2. **December 3 — owner fit report on 08:** incomplete seating, X/Y/A/B too flush, and smaller buttons needing a tool. Connector/body interference is suspected, not a confirmed diagnosis. [Recorded report](retro-mini/README.md).
3. **December 3 — modular covers v0.1:** screen and controls become independently removable parts; the control opening clears the whole gamepad area. The original 07 base remains unchanged. CAD checks passed; **new covers are unprinted**. The lower attachment is friction-fit, not a qualified snap latch.
4. **Next — test the covers and accessory mounts separately.** A good carrier fit does not prove the cover fits, or that the tray is secured to the case.

[Cover STLs](retro-mini/modular-covers-v0.1/print/) · [Editable design and instructions](retro-mini/modular-covers-v0.1/README.md) · [CAD validation report](retro-mini/modular-covers-v0.1/outputs/covers-validation-report.json) · [Shared cover interface](retro-mini/modular-covers-v0.1/INTERFACE.md) · [Internal accessory layout study](retro-mini/proposals/accessories-v0.1/README.md)

## ditherCam: keep the captive flip, add interchangeable components

| Captive flip enclosure | Shared-mount case study |
| --- | --- |
| [![ditherCam captive pod flipping](ditherCam/images/ditherCam-flip.gif)](ditherCam/README.md) | [![ditherCam mount section and motion keepouts](modular-accessory-mounts/images/04-dithercam-vertical-sole-and-keepouts.png)](modular-accessory-mounts/README.md) |

The [23-image visual history](../ditherCam/docs/visual-history.md) and [development log](../ditherCam/docs/DEVELOPMENT-LOG.md) preserve earlier camera mockups and design decisions. The current enclosure has an owner print/fit attempt; that is not a hinge-fatigue or retention qualification. The modular mount section is a separate experiment and does not replace the existing print-in-place camera body.

[Camera print and assembly files](ditherCam/README.md#print) · [Editable CAD and geometry checks](ditherCam/README.md#cad--verification) · [Owner fit notes](ditherCam/README.md#owner-fit--honest-limitations) · [Interactive assembly](https://yury-g.github.io/OpenToy-Coursework/dithercam/assembly/) · [New case-section coupons](modular-accessory-mounts/print/case-section-coupons.3mf)

Test carrier interchangeability, release access, cables and each SD socket while preserving the camera pod's full motion. Camera firmware and stored photos are a separate hardware track.

## December 4 — Orange Face layout becomes a five-eye XIAO study

| Five-window front | Rear-loaded electronics |
| --- | --- |
| [![XIAO five-eye faceplate front, CAD render](xiao-five-eye-faceplate/images/01-front-exterior.png)](xiao-five-eye-faceplate/README.md) | [![XIAO five-eye rear mounting study, CAD render](xiao-five-eye-faceplate/images/02-rear-assembled-electronics.png)](xiao-five-eye-faceplate/README.md) |

The owner chose adjustable mounts because the three large OLED modules do not yet have measured PCB geometry. The new design follows the Orange Face flat front and open back, with a three-large/two-small window arrangement and replaceable screw clamps. A separate coupon reproduces one large and one small display bay before committing to the full plate.

**R1 is unprinted.** Its guide separates source dimensions, representative hardware, modeled clearances and slicer evidence from the physical tests still needed. Initial review found that broad adjustment claims exceeded the glass clearance and that the lower mux washer arrangement needed correction; final supported limits and assembly details belong in the linked guide.

[First-fit coupon](xiao-five-eye-faceplate/print/first-fit-coupon-plate.3mf) · [Full plate, BOM and physical checklist](xiao-five-eye-faceplate/README.md) · [Editable OpenSCAD](xiao-five-eye-faceplate/cad/xiao_five_eye_faceplate.scad) · [Geometry and slicer evidence](xiao-five-eye-faceplate/verification/) · [XIAO firmware and wiring](../xiao-qwiic-oled/README.md)

## December 8 — Six-screen XIAO faceplate adds paired 0.91-inch mouths

| Six-window front (`ch7` omitted in CAD) | Rear clamps, `CMN1` mouth mounts & mux |
| --- | --- |
| [![XIAO six-screen faceplate front, CAD render](xiao-six-screen-faceplate/images/01-front-exterior.png)](xiao-six-screen-faceplate/README.md) | [![XIAO six-screen rear mounting study, CAD render](xiao-six-screen-faceplate/images/02-rear-assembled-electronics.png)](xiao-six-screen-faceplate/README.md) |

Derived from the reviewed five-eye `R1` pipeline as a separate sibling folder, `X6F R1` (`172 × 204 × 16 mm`, Snapmaker U1 `270 × 270 mm` target) arranges two `1.30"` SH1106 eyes (`ch0`/`ch5`), two `0.96"` GME12864-11 eyes (`ch1`/`ch6`), and two `0.91"` Hosyond `0.91 OLED V1.6` / `MC091GW` `128×32` mouths (`ch4`/`ch2`) above the SparkFun `BOB-16784` mux (`9` usable ports via upper `MAIN` `J3`) and side-serviceable XIAO ESP32-S3. Dedicated `CMN1` clamps grip only bare FR-4 outside the `30.0 × 11.5 mm` glass, `4-pin` header shroud, and front hot-bar FPC fold, while `CLG1`, `CSM1`, `CXO1`, `MW1`, `S04`, and `S08` remain geometrically identical to five-eye `R1`. **`R1` is unprinted; physical `0.91"` `V1.6` and `1.30"` boards remain experimental (`measure-before-use`).**

[Portable faceplate `.3mf`](xiao-six-screen-faceplate/print/xiao-six-screen-faceplate-plate.3mf) · [Portable hardware `.3mf` (`40` pcs)](xiao-six-screen-faceplate/print/six-screen-clamps-and-shims-plate.3mf) · [Saved U1 `Generic PLA` `.gcode.3mf`](xiao-six-screen-faceplate/print/u1-sliced/) · [Optional tri-bay coupon (`C6N R1`)](xiao-six-screen-faceplate/print/mouth-and-eye-fit-coupon-plate.3mf) · [Superseded `R1` guide](xiao-six-screen-faceplate/README.md) · [Editable OpenSCAD](xiao-six-screen-faceplate/cad/xiao_six_screen_faceplate.scad) · [Geometry and U1 slicer evidence](xiao-six-screen-faceplate/verification/)

### December 8 (Owner correction → `R2`) — One-piece six-screen faceplate (`X6F R2`) eliminates all loose screws and clamps

| One-piece rear assembly (`0` screws / `0` loose parts) | Long-span planar XY springs & 3D close-up |
| --- | --- |
| [![XIAO six-screen one-piece R2 rear assembly with integral planar springs, CAD render](xiao-six-screen-faceplate/r2-one-piece/images/02-rear-assembled-onepiece.png)](xiao-six-screen-faceplate/r2-one-piece/README.md) | [![XIAO six-screen one-piece R2 empty mesh, 3D spring closeup, and hold/release cutaway](xiao-six-screen-faceplate/r2-one-piece/images/03-onepiece-clips-and-release.png)](xiao-six-screen-faceplate/r2-one-piece/README.md) |

Following the owner's correction rejecting loose clamps, shims, spacers, and screws (*"just one piece ... these things just fit inside"*), [`r2-one-piece/`](xiao-six-screen-faceplate/r2-one-piece/README.md) (`X6F R2`, `172 × 204 × 16 mm`, `1` connected shell, `1` sliced Snapmaker U1 object) replaces all `17` screws and `17` loose printed parts from `R1` with `15` integral long-span (`34.2–35.6 mm`, `t = 0.86 mm` 2-wall) planar XY bridge springs over `1.00 mm` nominal CAD air trenches (`5` unextruded `0.20 mm` G-code layers `Z_gcode = 1.40..2.20 mm`, first bridge pass at `Layer 12, Z_gcode = 2.40 mm`), `4` tapered Mux locating pins, and `2` tilt-relieved bare-corner XIAO toe hoods (`13–14.5°` staged tilt route). Mechanical review of the initial `R2` drafts closed fixed-guided + axial bending strain (`L_eff = 29.8–31.0 mm`, `0.60%–0.76%` nominal centered, `0.885%–0.933% <= 1.00%` worst drift-to-wall & trajectory screening demand, `<= 1.17%` at `0.84 mm` backstops), max-thickness lip clearances (`>= z_pcb_top_max + 0.06 mm`), widened glass pockets so bare PCB stops engage first under combined translation and yaw, densely pose-sampled insertion/removal checks with retained 3D deformed-spring manifolds ([`REVIEW-CLOSURE.md`](xiao-six-screen-faceplate/r2-one-piece/verification/REVIEW-CLOSURE.md)), and saved single-object U1 `Generic PLA` G-code (`3h 23m 5s`, `120.64 g`, `0` supports, `0` brim). **All `R1` files remain preserved; `R2` is unprinted and physical bridge freedom, snap holding force, creep, fatigue, and live board fit are Not tested.**

[Saved U1 `Generic PLA` `.gcode.3mf` (`1` object)](xiao-six-screen-faceplate/r2-one-piece/print/u1-sliced/xiao-six-screen-onepiece-u1-generic-pla.gcode.3mf) · [Portable `.3mf` (`1` object)](xiao-six-screen-faceplate/r2-one-piece/print/xiao-six-screen-onepiece-plate.3mf) · [Single-part STL](xiao-six-screen-faceplate/r2-one-piece/print/xiao_six_screen_onepiece.stl) · [One-piece `R2` guide](xiao-six-screen-faceplate/r2-one-piece/README.md) · [Editable OpenSCAD](xiao-six-screen-faceplate/r2-one-piece/cad/xiao_six_screen_onepiece.scad) · [Strain, drift & G-code evidence](xiao-six-screen-faceplate/r2-one-piece/verification/)

## December 11 — Retro Command Deck (`R1` · 7-inch touch desk console)

| Perspective preview (`R1`) | Exploded rear-load display & extraction routes |
| --- | --- |
| [![Retro Command Deck R1 perspective CAD render](retro-command-deck/images/01-deck-perspective-preview.png)](retro-command-deck/README.md) | [![Retro Command Deck R1 exploded rear-load assembly CAD render](retro-command-deck/images/04-deck-exploded-assembly.png)](retro-command-deck/README.md) |

Built around the manufacturer-sourced Waveshare `ESP32-S3-Touch-LCD-7` VER1.2 (SKU `27078`) touch cover glass (`192.96 × 110.76 mm`, `R7.89`) and `18.40 mm` STEP-placed rear depth (not the incomplete `8.50 mm` PDF note), [`retro-command-deck/`](retro-command-deck/README.md) pairs a separately removable 5-piece rear-loading rounded screen pod (`1× SP1 R1` shell + `2× SP2L R1` + `2× SP2R R1` designed metal-standoff M3 clamp bars) with an open `6`-station `opentoy-modmount-v0.1` control tray (`TR1 R1`, `260 × 240 × 54 mm`, no fixed perforated faceplate) holding `3×` portrait Arduino `ABX00107` knobs (`KNC R1`), `1×` Adafruit `#5743` Gamepad QT (`PAD R1`), a translucent future SparkFun `COM-15168` (`25.4 × 50.8 mm`) reservation at `Station J`, and a `132 × 44 × 39 mm` open rear accessory bus / `3.3 V` distribution bay (electrical isolation & `H1` crossover pending; zero servos inside). Independent reviews caught an obstructed rear-loading path in the early draft, overhanging carrier decks, coplanar carrier STL degeneracies, and fail-open CSG checks; `R1` resolved all of these via a full-width rear cavity (modeled discrete-sampled `0.000 mm³` display-envelope insertion across `6` poses + `843`-leaf STEP AABB cavity check), flat-printed `SP2L/SP2R` clamp bars, clean non-coplanar carrier solids (`0` degenerate triangles across all `11` print STLs), fail-closed CSG regressions, and flat-printed carrier landing feet so all `5` Snapmaker U1 `Generic PLA` plates slice **100% Supports OFF, Brim OFF** (Stage 1A `17.43 g`, Stage 1B `80.28 g`, Stage 2A `TR1` `344.98 g`, Stage 2B `SP1+4×SP2` `112.74 g`, Stage 2C Carriers/Clips `30.54 g`). **`R1` is unprinted; physical fit, standoff thread depth/glass stress, real `ABX00107` shaft/cap Z heights, and A1 mini split joints (dimension assessment only, no A1 slices) remain pending.** Earlier `v0.1` preview renders & CAD source from commit `1983542` are preserved in [`revisions/v0.1-preview/`](retro-command-deck/revisions/v0.1-preview/).

[Print First](retro-command-deck/PRINT-FIRST.md) · [Stage 1A U1 `.gcode.3mf`](retro-command-deck/print/u1-sliced/fit-carriers-r1-u1-generic-pla.gcode.3mf) · [Stage 1B U1 `.gcode.3mf`](retro-command-deck/print/u1-sliced/fit-screen-saddle-r1-u1-generic-pla.gcode.3mf) · [Full U1 `.gcode.3mf` plates](retro-command-deck/print/u1-sliced/) · [Interactive 3D Viewer](https://yury-g.github.io/OpenToy-Coursework/retro-command-deck/) · [Editable OpenSCAD](retro-command-deck/cad/retro_command_deck.scad) · [Geometry & U1 slice evidence](retro-command-deck/verification/)

## December 11 — Retro Command Deck (`R2` · lightweight folding mini-laptop)

| Open `110°` perspective (`R2`) | True STL closed-clearance & PIP trunnion section |
| --- | --- |
| [![Folding Command Deck R2 open 110 deg perspective CAD render](retro-command-deck/revisions/r2-folding/images/01-r2-open-perspective.png)](retro-command-deck/revisions/r2-folding/README.md) | [![Folding Command Deck R2 true STL cross-sections showing closed clearance and PIP trunnions](retro-command-deck/revisions/r2-folding/images/04-r2-closed-clearance-and-hinge-section.png)](retro-command-deck/revisions/r2-folding/README.md) |

Following the owner's December 11 lightweight folding revision direction ([`DESIGN-GUIDELINES.md`](DESIGN-GUIDELINES.md)), [`revisions/r2-folding/`](retro-command-deck/revisions/r2-folding/README.md) preserves `R1` intact while replacing the fixed-angle solid case (`488.26 g` / `13h 24m 50s`) with a thin-shell folding mini-laptop (`242.62 g` / `8h 28m 27s`, **`-50.3%` PLA** and **`-36.8%` print time** on the exact same stock Snapmaker U1 `0.20mm Standard` `Generic PLA` profile, **`enable_support = 0` / `0` support extrusions, Brim OFF**). Two broad-attached localized print-in-place captured-trunnion hinges (`2× H2 R2` at `X = ±88 mm`, `154 mm` open inter-hinge corridor, short integral `45°` conical trunnions on both ends, zero separate pins or full axle) connect thin-shell `TB1 R2` (`139.22 g`) and `SL1 R2` (`72.86 g` w/ hinges & `4× SB1L/R` straps), with outer perimeter closed-stop landing ears designed to carry travel loads around the screen (`+7.38 mm` bezel / `+8.58 mm` glass modeled clearance over tallest illustrative `ABX00107` caps; future `COM-15168` reservation has only `+1.58 mm` bezel clearance and is unqualified for folded fit). Stage 1 fit coupons (`42.59 g`: `H1/H2/H3 R2` `0.25/0.35/0.45 mm` radial gap study with flush-debossed IDs, `LC1 R2` broad lip corner, `HS1 R2` hinge socket, reusable `SB1L R2`) passed raw `trimesh`/`manifold3d` checks, sampled 6-axis (`±2.0 mm`) capture, `0°..110°` sweep, staged paired-axis hinge install/removal + `Ø7×80 mm` driver clearance, open + stationary folded USB-C checks, parameterized internal cable keepout sweep, and modeled G-code gap estimates (`0.24 / 0.34 / 0.45 mm` from centerline minus `0.42 mm` bead width). **`R2` is unprinted; physical fit, PIP breakaway torque/force, hinge wear, glass stress, thread engagement, real cable flex/pinch, and real `ABX00107` cap Z remain Not tested.** (No separate `R2` interactive browser viewer was created; the preserved `R1` viewer remains linked as reference.)

[R2 Guide](retro-command-deck/revisions/r2-folding/README.md) · [R2 Print First](retro-command-deck/revisions/r2-folding/PRINT-FIRST.md) · [Stage 1 Coupons U1 `.gcode.3mf`](retro-command-deck/revisions/r2-folding/print/u1-sliced/r2-fit-coupons-u1-generic-pla.gcode.3mf) · [R1 vs R2 Comparison](retro-command-deck/revisions/r2-folding/MATERIAL-COMPARISON.md) · [Editable OpenSCAD](retro-command-deck/revisions/r2-folding/cad/folding_deck.scad) · [Verification & G-code Evidence](retro-command-deck/revisions/r2-folding/verification/)

## December 11 (Owner replacement → `R3`) — Simple Stand-Style Command Deck (`SH1 R3` + `BS1 R3`, zero hinges, full primary part first)

| Assembled stand (`116°` nominal) | Plate 1 first print: standalone `SH1 R3` (`59.03 g`) |
| --- | --- |
| [![Stand-Style Command Deck R3 assembled 116 deg perspective CAD render](retro-command-deck/revisions/r3-stand/images/01-r3-stand-assembled-perspective.png)](retro-command-deck/revisions/r3-stand/README.md) | [![Plate 1 first print SH1 R3 one-piece standalone 7-inch screen holder front and back CAD render](retro-command-deck/revisions/r3-stand/images/02-r3-sh1-front-and-back-standalone.png)](retro-command-deck/revisions/r3-stand/README.md) |

Per the owner's explicit replacement direction favoring a simple two-part stand and a **useful complete primary part as the very first print** (no hinges, pins, axles, trunnions, loose straps, or coupon-first detour; `R1` and `R2` preserved intact), [`revisions/r3-stand/`](retro-command-deck/revisions/r3-stand/README.md) pairs ONE-PIECE standalone top-loading screen holder **`SH1 R3`** (`204 × 24.4 × 117.5 mm`, **`59.03 g` / `2h 20m 38s`**, `enable_support = 0`, `4× M3 × 8 mm` into factory metal standoffs via four integral rear bosses) with thin-shell open control base **`BS1 R3`** (`246 × 202 × 51 mm`, **`157.48 g` / `4h 41m 16s`**, `6` designed `opentoy-modmount-v0.1` stations, `128 × 74 mm` open central rear bus bay, and 3 stepped laptop-like rest seats at `108° / 116° / 124°`). Full 3-plate total (`247.05 g` / `8h 40m 36s`, zero coupons) cuts **`-49.4%` PLA** vs `R1` (`488.26 g`) on the identical stock Snapmaker U1 `Generic PLA` profile (`3` walls, `15%` infill, `0.2/0.2` layers, `Textured PEI Plate`). **`R3` is unprinted; physical fit, glass stress, factory standoff thread depth, and touch-tap stability remain Not tested.**

[R3 Guide & Acceptance](retro-command-deck/revisions/r3-stand/README.md) · [Plate 1 `SH1 R3` U1 `.gcode.3mf`](retro-command-deck/revisions/r3-stand/print/u1-sliced/r3-plate1-sh1-screen-holder-u1-generic-pla.gcode.3mf) · [Plate 2 `BS1 R3` U1 `.gcode.3mf`](retro-command-deck/revisions/r3-stand/print/u1-sliced/r3-plate2-bs1-base-stand-u1-generic-pla.gcode.3mf) · [Editable OpenSCAD](retro-command-deck/revisions/r3-stand/cad/stand_deck.scad) · [Verification & G-code Evidence](retro-command-deck/revisions/r3-stand/verification/)

## December 12 (Owner direction → `R5`) — DUPLO Folding Saddle (`SB1 R5` + `HL1/HR1 R5` + `DK1/DP1 R5`, reuses printed `SH1 R3`)

| Open `110°` perspective (`R5` DUPLO Saddle) | True STL folded clearance & 1:1 DUPLO clutch cuts |
| --- | --- |
| [![Retro Command Deck R5 DUPLO Folding Saddle open 110 deg perspective CAD render](retro-command-deck/revisions/r5-duplo/images/01-r5-duplo-open-perspective.png)](retro-command-deck/revisions/r5-duplo/README.md) | [![Retro Command Deck R5 DUPLO Folding Saddle true STL cross-sections for folded clearance and DUPLO clutch](retro-command-deck/revisions/r5-duplo/images/04-r5-duplo-clutch-and-folded-section.png)](retro-command-deck/revisions/r5-duplo/README.md) |

Following the owner's December 12 direction selecting the `R4` folding Saddle architecture while rejecting custom mounting grids in favor of **pure `16.00 mm` LEGO DUPLO-compatible clutch**, [`revisions/r5-duplo/`](retro-command-deck/revisions/r5-duplo/README.md) preserves `R1`–`R4` intact and directly reuses the owner's already-printed `SH1 R3` screen holder (`59.03 g`, completed Dec 12 `00:23` on Snapmaker U1 — no screen reprint). Thin-shell base **`SB1 R5`** (`238 × 172 × 48.2 mm`, `12 × 7 = 84` hollow `Ø9.40/Ø6.50 × 4.50 mm` DUPLO studs with open underside vents, hollow `45°` arched pedestals, and outer front closed-stop pillars at `X = ±99.5, Z = 46.80 mm`) pairs with unchanged localized captive PIP hinges **`HL1 R5` / `HR1 R5`** (`0.45 mm` radial / `0.60 mm` axial, printed upright at `98°`, zero inserted pins, debossed `S5`) on **Plate 1** (`152.08 g` / `5h 57m 10s`, `+18.24 g` vs `R4` Saddle Plate 1 `133.84 g` / `4h 27m 58s` on the exact same stock Snapmaker U1 `Generic PLA` profile, `enable_support = 0`, `Brim OFF`, all `110` hinge bearing layers `>= 0.435 mm` est. wall gap). **Plate 2** (`25.94 g` / `1h 2m 23s`, `enable_support = 0`) prints `3× DK1 R5` (`2×3` DUPLO `ABX00107` carriers) and `1× DP1 R5` (`4×2` DUPLO Adafruit `#5743` carrier) with sourced [`LEGO.scad`](modular-accessory-mounts/source/vendor/LEGO.scad) (Christopher Finke, MIT) `1.57 mm` inner wall splines and `Ø13.10 mm` clutch tubes (`0.000 mm³` seated clash, `3.47–6.10 mm³` engagement at `±0.25 mm`, five empty-carrier `16 mm` relocation checks pass, `+9.00 mm` knob / `+21.53 mm` `#5743` / `+1.00 mm` reserved future `COM-15168` folded bezel clearance). **The R5 primary base-and-hinges job was started December 12; completion and physical DUPLO clutch force, stock-LEGO compatibility, PIP hinge breakaway, screw retention, and cable flex remain Not tested** (the owner's positive report on printed `SH1 R3` does not prove the new `R5` DUPLO clutch or hinges).

[R5 Guide & Acceptance](retro-command-deck/revisions/r5-duplo/README.md) · [Plate 1 Base+Hinges U1 `.gcode.3mf`](retro-command-deck/revisions/r5-duplo/print/u1-sliced/r5-plate1-base-hinges-u1-generic-pla.gcode.3mf) · [Plate 2 Carriers U1 `.gcode.3mf`](retro-command-deck/revisions/r5-duplo/print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf) · [Editable OpenSCAD](retro-command-deck/revisions/r5-duplo/cad/r5_duplo_saddle.scad) · [Verification & G-code Evidence](retro-command-deck/revisions/r5-duplo/verification/)

## Other designs to explore

| Preview | Evolution and files |
| --- | --- |
| [<img src="cyd-trifold/folded.png" width="260" alt="Folded A6 three-screen frame CAD">](cyd-trifold/README.md) | **CYD tri-fold:** [original A through A6, including rejected A3](cyd-trifold/README.md#design-history), editable source, print plates and hinge comparisons. A6 digital fold checks passed; physical fit and fatigue remain untested. |
| [<img src="orange-face/images/02-Electronics-Held-in-Faceplate.png" width="260" alt="Orange Face electronics behind the faceplate CAD">](orange-face/README.md) | **Orange Face:** [design, source, print and clip-release guide](orange-face/README.md). One-piece faceplate with exposed rear electronics; digital checks and slicing are separate from the pending physical fit test. |
| [<img src="../../companions/nearby-buddy/main/enclosure/images/exploded-studio.png" width="260" alt="Nearby Buddy enclosure exploded CAD render">](../../companions/nearby-buddy/main/enclosure/README.md) | **Nearby Buddy:** [shell, carrier, sliding lid, locking key and joint coupon](../../companions/nearby-buddy/main/enclosure/README.md). A useful small assembly study; physical enclosure fit remains untested. |

## Keep the next revision readable

Add a dated entry to the affected project's history, then link it here. Keep earlier files available, including rejected designs and failed tests; mark historical print files clearly instead of silently replacing them.

Each entry needs:

- **Part ID, revision and compatible interface**, matching the code on the print where possible.
- **What changed and why**, with a comparable render or labeled photograph. Identify simulation, CAD and physical evidence.
- **Files:** editable source, exported model, print plate, source hashes, tool versions and reproduction commands. Note any missing generator or upstream asset.
- **Test record:** date, exact revision/specimen, printer, nozzle, layer height, material, method, result and supporting image/report. Record not-tested, pass, bind, loose, crack or other observed outcome; a pass applies to that specimen and setup.
- **Next decision:** keep, change, reject, or test again. Separate CAD clearance, successful slicing, actual print quality and real retention.

Keep private device backups and raw personal imagery out of the public history. A browser fit-test export remains local until someone deliberately chooses to share it.
