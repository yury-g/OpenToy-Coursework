# 3D printed designs

[**`R5` DUPLO Folding Saddle (Current)**](retro-command-deck/revisions/r5-duplo/README.md) · [R4 folding deck comparison](https://yury-g.github.io/OpenToy-Coursework/hinge-lab/) ([`hinge-lab`](retro-command-deck/hinge-lab/README.md)) · Physical fit untested

[Visual development history](DEVELOPMENT.md) · [Design defaults: lightweight prototypes and simple assembly](DESIGN-GUIDELINES.md)

[XIAO six-screen one-piece faceplate (`R2` · zero screws/clamps)](xiao-six-screen-faceplate/r2-one-piece/README.md) · [XIAO five-eye adjustable faceplate and first-fit coupon](xiao-five-eye-faceplate/README.md)

[Retro Mini enclosure & modular covers](retro-mini/README.md) · [ditherCam captive flip enclosure](ditherCam/README.md) · [Modular accessory mounts (`v0.2` · `R2`)](modular-accessory-mounts/README.md) · [SG90 neck & linked-eyebrow prototype (`R2`)](sg90-neck-fit/README.md) · [Retro Command Deck (`R5` DUPLO Saddle / `R4`–`R1` preserved)](retro-command-deck/revisions/r5-duplo/README.md) · [CYD tri-fold A6 and design history](cyd-trifold/README.md)

[All projects](../README.md) · [Feather projects](../feather/README.md) · [Nesso projects](../nesso/README.md) · [Home](../../README.md)

Choose a design, check its hardware and test status, then open its print and
assembly guide. Editable CAD and Blender files live with the design.

| Preview | Design | Hardware and status |
| --- | --- | --- |
| [<img src="orange-face/images/01-Front.png" width="340" alt="Orange Face front with flush touch pads">](orange-face/README.md) | **[Orange Face — one-piece faceplate](orange-face/README.md)**<br>One printed part with flexible board grips, a flush touch surface and an open back.<br>[Print files](orange-face/README.md#print) · [Assembly and removal](orange-face/README.md#assemble-and-remove-the-boards) · [Editable models](orange-face/README.md#edit-the-design) | Reverse TFT Feather #5691 + MPR121 #4830 + LSM6DS3TR-C #4503.<br>**First-fit prototype:** CAD and slicing checked; physical fit not yet tested. |
| [<img src="ditherCam/images/ditherCam-hero.png" width="340" alt="ditherCam captive top-flip enclosure in standing Selfie pose">](ditherCam/README.md) | **[ditherCam — captive top-flip enclosure](ditherCam/README.md)**<br>Print-in-place teal body and pivoting 180° orange pod with stepped lens/OLED faceplate.<br>[Print files](ditherCam/README.md#print) · [Assembly GIFs](ditherCam/README.md#assembly) · [3D flip viewer](ditherCam/index.html) · [Assembly guide](ditherCam/assembly/index.html) | Waveshare ESP32-S3-RLCD-4.2 + XIAO ESP32-S3 Sense + Expansion Base.<br>**Printed prototype; owner fit attempt:** not a formal clip-life, hinge-fatigue, or Snapmaker U1 slice qualification. |
| [<img src="retro-mini/modular-covers-v0.1/outputs/01-assembled-modular-covers.png" width="340" alt="Retro Mini unchanged 07 base with modular Screen and Lower Control faceplates v0.1">](retro-mini/README.md) | **[Retro Mini — RLCD 4.2 desk console & modular faceplates](retro-mini/README.md)**<br>Frozen `07` rounded unibody base + interchangeable `v0.1` Screen and Lower Control faceplates (`#5743` full-module bay, verified console labels) and internal I2C layout study.<br>[Modular covers (`v0.1`)](retro-mini/modular-covers-v0.1/README.md) · [Interface spec](retro-mini/modular-covers-v0.1/INTERFACE.md) · [I2C accessories proposal (`v0.1`)](retro-mini/proposals/accessories-v0.1/README.md) | Waveshare ESP32-S3-RLCD-4.2 + Adafruit #5743 + SparkFun COM-15168 (+ candidate I2C sensors).<br>**Base `07` printed (`2026-12-02`); `08` cover seating/button fault reported (`2026-12-03`); `v0.1` modular covers & I2C layout are CAD-only / unprinted.** |
| [<img src="modular-accessory-mounts/revisions/v0.2/images/01-first-print-coupons-v02.png" width="340" alt="ModMount v0.2 R2 physically identified tolerance coupons, CLP R2 LockClip, and 16 mm DUPLO comparator">](modular-accessory-mounts/README.md) | **[Modular accessory mounts (`ModMount v0.2` · `R2`) — Retro Mini + ditherCam](modular-accessory-mounts/README.md)**<br>Physically identified `R2` carriers (`opentoy-modmount-v0.1` interface), replaceable `±X` pinch-release `V`-detent clip, `16 mm` comparator, and interactive Three.js fit workbench.<br>[3D Fit Dashboard](https://yury-g.github.io/OpenToy-Coursework/modmount/) · [v0.2 (`R2`) plates](modular-accessory-mounts/revisions/v0.2/README.md) · [Interface spec](modular-accessory-mounts/SPEC.md) · [Acceptance sheet](modular-accessory-mounts/ACCEPTANCE.md) | Candidate Adafruit #4503 IMU + SparkFun ROB-17590 DA7280 LRA + open blank (`BMP390` chip `0x60` at `0x77`; breakout SKU unknown).<br>**`R2` coupons & toolpaths verified in Snapmaker U1 + Bambu A1 mini CLI; physical PLA fit & case attachment unproven.** |
| [<img src="sg90-neck-fit/images/01-assembled-front.png" width="340" alt="Three-SG90 desktop face prototype R2 CAD render showing yaw base, keyed pitch yoke, and print-in-place linked eyebrows">](sg90-neck-fit/README.md) | **[SG90 neck & linked-eyebrow prototype (`R2`)](sg90-neck-fit/README.md)**<br>3 functional modules (`5` support-free structural prints + `4` separate wedge shims) joined by `16 mm` DUPLO `2×2` connectors, roomy shim/glue motor pockets (`+0.75 mm/side`), straight-line supplied single-arm horn servicing, and print-in-place linked eyebrows.<br>[Print First](sg90-neck-fit/PRINT-FIRST.md) · [Saved U1 Fit `.gcode.3mf`](sg90-neck-fit/print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf) · [Neutral Fit `.3mf`](sg90-neck-fit/print/fit-plate-r2.3mf) · [3D Viewer](https://yury-g.github.io/OpenToy-Coursework/sg90-neck-fit/) | 3× SG90 9g micro servos (Beffkkip blue/gold-label; unmeasured) + 3× supplied single-arm white stock horns & center spline screws.<br>**CAD, scoped mate masks, dense servicing/plug routes, negative controls & saved Snapmaker U1 `Generic PLA` `.gcode.3mf` slices verified (`Supports OFF`); physical PLA fit & bench motion Not tested.** |
| [<img src="retro-command-deck/revisions/r5-duplo/images/01-r5-duplo-open-perspective.png" width="340" alt="Retro Command Deck R5 DUPLO Folding Saddle CAD render showing 84 hollow DUPLO studs, removable DUPLO carriers, captive PIP hinges, and reused SH1 R3">](retro-command-deck/revisions/r5-duplo/README.md) | **[Retro Command Deck (`R5` DUPLO Saddle · `R4`–`R1` preserved)](retro-command-deck/revisions/r5-duplo/README.md)**<br>Folding Saddle bottom (`SB1 R5` + `HL1/HR1 R5`, Plate 1 `152.08 g` / `5h 57m`, `enable_support=0`) reuses already-printed `SH1 R3` (`59.03 g`, Dec 12) directly and replaces fixed screw stations/custom grids with `12 × 7 = 84` true `16 mm` hollow DUPLO studs (`LEGO.scad` MIT) plus `4` removable DUPLO control carriers (`DK1/DP1 R5`, Plate 2 `25.94 g` / `1h 2m`).<br>[Plate 1 Base+Hinges U1 `.gcode.3mf`](retro-command-deck/revisions/r5-duplo/print/u1-sliced/r5-plate1-base-hinges-u1-generic-pla.gcode.3mf) · [Plate 2 Carriers U1 `.gcode.3mf`](retro-command-deck/revisions/r5-duplo/print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf) · [R5 Guide](retro-command-deck/revisions/r5-duplo/README.md) · [Preserved `R4` Hinge Lab](retro-command-deck/hinge-lab/README.md) · [Preserved `R3` Stand](retro-command-deck/revisions/r3-stand/README.md) · [Preserved `R2`/`R1`](retro-command-deck/README.md) | Waveshare `ESP32-S3-Touch-LCD-7` VER1.2 (SKU `27078`) + 3× Arduino `ABX00107` knobs + Adafruit `#5743` Gamepad QT + reserved future SparkFun `COM-15168` bay (not installed; zero servos inside).<br>**`R5` raw `trimesh`/`manifold3d` topology, DUPLO stud/spline/tube clutch, `5/5` relocations, `56`-pose fold sweep, `110`-layer hinge wall-gap & both `enable_support=0` U1 `.gcode.3mf` plates checked; physical DUPLO clutch, stock-LEGO fit & PIP hinge breakaway Not tested (A1 mini dimension assessment only).** |

## XIAO five-eye faceplate

[![Five rectangular display windows in the flat XIAO faceplate, CAD render](xiao-five-eye-faceplate/images/01-front-exterior.png)](xiao-five-eye-faceplate/README.md)

Three large SH1106 displays and two GME12864-11 displays load from the back, with adjustable corner clamps, a Qwiic mux and XIAO USB access. **R1 is an unprinted first-fit candidate.** Large-display PCB identity and actual cable fit remain to be measured.

[First-fit coupon plate](xiao-five-eye-faceplate/print/first-fit-coupon-plate.3mf) · [Full plate and assembly guide](xiao-five-eye-faceplate/README.md) · [Editable source](xiao-five-eye-faceplate/cad/xiao_five_eye_faceplate.scad) · [Digital checks](xiao-five-eye-faceplate/verification/)

## XIAO six-screen one-piece faceplate (`R2` — two eye rows + two 0.91-inch mouths, zero loose parts)

[![Six rectangular display windows in the flat XIAO six-screen one-piece R2 faceplate, CAD render](xiao-six-screen-faceplate/r2-one-piece/images/01-front-exterior.png)](xiao-six-screen-faceplate/r2-one-piece/README.md)

**One single printed part (`X6F R2`, `172 × 204 × 16 mm`, `1` connected shell on Snapmaker U1)** retains all eight electronics boards from the open back — two `1.30"` SH1106 eyes (`ch0`/`ch5`), two `0.96"` GME12864-11 eyes (`ch1`/`ch6`), two `0.91"` Hosyond `V1.6` `128×32` mouths (`ch4`/`ch2`), the SparkFun `BOB-16784` Qwiic mux (`4` tapered locating pins + `2` planar springs), and the side-serviceable XIAO ESP32-S3 — using `15` integral long-span planar XY bridge springs with **zero screws, zero loose clamps, and zero shims** (`ch7` omitted in CAD only). **`R2` is CAD-, strain-screening-, and U1-slicer-checked (`1` object, `3h 23m`, `121 g` PLA); physical print, holding force, creep, and live board fit are Not tested.** Earlier multi-piece [`R1`](xiao-six-screen-faceplate/README.md) remains preserved history.

[Saved U1 `Generic PLA` `.gcode.3mf` (`1` object)](xiao-six-screen-faceplate/r2-one-piece/print/u1-sliced/xiao-six-screen-onepiece-u1-generic-pla.gcode.3mf) · [Portable `.3mf` (`1` object)](xiao-six-screen-faceplate/r2-one-piece/print/xiao-six-screen-onepiece-plate.3mf) · [Single-part STL](xiao-six-screen-faceplate/r2-one-piece/print/xiao_six_screen_onepiece.stl) · [One-piece `R2` guide](xiao-six-screen-faceplate/r2-one-piece/README.md) · [Editable OpenSCAD](xiao-six-screen-faceplate/r2-one-piece/cad/xiao_six_screen_onepiece.scad) · [Digital & G-code checks](xiao-six-screen-faceplate/r2-one-piece/verification/) · [Superseded `R1` history](xiao-six-screen-faceplate/README.md)

## Inside the Orange Face design

[![The three boards and QT cables installed behind the one-piece faceplate](orange-face/images/02-Electronics-Held-in-Faceplate.png)](orange-face/README.md)

The guide shows the front, installed electronics, empty print, loose parts and
clip release close-up. All images are Blender/CAD renders; no physical
print or retention test is implied.

## Related designs in their existing locations

- **[Nearby Buddy enclosures](https://github.com/yury-g/OpenToy-Coursework/tree/main/companions/nearby-buddy/main/enclosure)** — in the separate Nearby Buddy repository; follow its own hardware and print notes.
- **[Earlier mechanical designs](../../archive/README.md#earlier-mechanical-experiments)** — Plant v0.2 and previous concepts remain in the archive with their original status and files.

## How designs are filed

Each design has its own folder and visual `README.md`, with `images/`, `print/`,
`cad/`, `blender/`, `source/`, `verification/` and `licenses/` as needed. Begin
with the README rather than guessing which model or printer file to use.
Printer-specific slices always identify the machine, nozzle, material and plate.
