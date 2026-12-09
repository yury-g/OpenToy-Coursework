# 3D printed designs

[Visual development history](DEVELOPMENT.md)

[XIAO six-screen adjustable faceplate (eyes + mouths)](xiao-six-screen-faceplate/README.md) · [XIAO five-eye adjustable faceplate and first-fit coupon](xiao-five-eye-faceplate/README.md)

[Retro Mini enclosure & modular covers](retro-mini/README.md) · [ditherCam captive flip enclosure](ditherCam/README.md) · [Modular accessory mounts (`v0.2` · `R2`)](modular-accessory-mounts/README.md) · [CYD tri-fold A6 and design history](cyd-trifold/README.md)

[All projects](../README.md) · [Feather projects](../feather/README.md) · [Nesso projects](../nesso/README.md) · [Home](../../README.md)

Choose a design, check its hardware and test status, then open its print and
assembly guide. Editable CAD and Blender files live with the design.

| Preview | Design | Hardware and status |
| --- | --- | --- |
| [<img src="orange-face/images/01-Front.png" width="340" alt="Orange Face front with flush touch pads">](orange-face/README.md) | **[Orange Face — one-piece faceplate](orange-face/README.md)**<br>One printed part with flexible board grips, a flush touch surface and an open back.<br>[Print files](orange-face/README.md#print) · [Assembly and removal](orange-face/README.md#assemble-and-remove-the-boards) · [Editable models](orange-face/README.md#edit-the-design) | Reverse TFT Feather #5691 + MPR121 #4830 + LSM6DS3TR-C #4503.<br>**First-fit prototype:** CAD and slicing checked; physical fit not yet tested. |
| [<img src="ditherCam/images/ditherCam-hero.png" width="340" alt="ditherCam captive top-flip enclosure in standing Selfie pose">](ditherCam/README.md) | **[ditherCam — captive top-flip enclosure](ditherCam/README.md)**<br>Print-in-place teal body and pivoting 180° orange pod with stepped lens/OLED faceplate.<br>[Print files](ditherCam/README.md#print) · [Assembly GIFs](ditherCam/README.md#assembly) · [3D flip viewer](ditherCam/index.html) · [Assembly guide](ditherCam/assembly/index.html) | Waveshare ESP32-S3-RLCD-4.2 + XIAO ESP32-S3 Sense + Expansion Base.<br>**Printed prototype; owner fit attempt:** not a formal clip-life, hinge-fatigue, or Snapmaker U1 slice qualification. |
| [<img src="retro-mini/modular-covers-v0.1/outputs/01-assembled-modular-covers.png" width="340" alt="Retro Mini unchanged 07 base with modular Screen and Lower Control faceplates v0.1">](retro-mini/README.md) | **[Retro Mini — RLCD 4.2 desk console & modular faceplates](retro-mini/README.md)**<br>Frozen `07` rounded unibody base + interchangeable `v0.1` Screen and Lower Control faceplates (`#5743` full-module bay, verified console labels) and internal I2C layout study.<br>[Modular covers (`v0.1`)](retro-mini/modular-covers-v0.1/README.md) · [Interface spec](retro-mini/modular-covers-v0.1/INTERFACE.md) · [I2C accessories proposal (`v0.1`)](retro-mini/proposals/accessories-v0.1/README.md) | Waveshare ESP32-S3-RLCD-4.2 + Adafruit #5743 + SparkFun COM-15168 (+ candidate I2C sensors).<br>**Base `07` printed (`2026-12-02`); `08` cover seating/button fault reported (`2026-12-03`); `v0.1` modular covers & I2C layout are CAD-only / unprinted.** |
| [<img src="modular-accessory-mounts/revisions/v0.2/images/01-first-print-coupons-v02.png" width="340" alt="ModMount v0.2 R2 physically identified tolerance coupons, CLP R2 LockClip, and 16 mm DUPLO comparator">](modular-accessory-mounts/README.md) | **[Modular accessory mounts (`ModMount v0.2` · `R2`) — Retro Mini + ditherCam](modular-accessory-mounts/README.md)**<br>Physically identified `R2` carriers (`opentoy-modmount-v0.1` interface), replaceable `±X` pinch-release `V`-detent clip, `16 mm` comparator, and interactive Three.js fit workbench.<br>[3D Fit Dashboard](https://yury-g.github.io/OpenToy-Coursework/modmount/) · [v0.2 (`R2`) plates](modular-accessory-mounts/revisions/v0.2/README.md) · [Interface spec](modular-accessory-mounts/SPEC.md) · [Acceptance sheet](modular-accessory-mounts/ACCEPTANCE.md) | Candidate Adafruit #4503 IMU + SparkFun ROB-17590 DA7280 LRA + open blank (`BMP390` chip `0x60` at `0x77`; breakout SKU unknown).<br>**`R2` coupons & toolpaths verified in Snapmaker U1 + Bambu A1 mini CLI; physical PLA fit & case attachment unproven.** |

## XIAO five-eye faceplate

[![Five rectangular display windows in the flat XIAO faceplate, CAD render](xiao-five-eye-faceplate/images/01-front-exterior.png)](xiao-five-eye-faceplate/README.md)

Three large SH1106 displays and two GME12864-11 displays load from the back, with adjustable corner clamps, a Qwiic mux and XIAO USB access. **R1 is an unprinted first-fit candidate.** Large-display PCB identity and actual cable fit remain to be measured.

[First-fit coupon plate](xiao-five-eye-faceplate/print/first-fit-coupon-plate.3mf) · [Full plate and assembly guide](xiao-five-eye-faceplate/README.md) · [Editable source](xiao-five-eye-faceplate/cad/xiao_five_eye_faceplate.scad) · [Digital checks](xiao-five-eye-faceplate/verification/)

## XIAO six-screen faceplate (two eye rows + two 0.91-inch mouths)

[![Six rectangular display windows in the flat XIAO six-screen faceplate, CAD render](xiao-six-screen-faceplate/images/01-front-exterior.png)](xiao-six-screen-faceplate/README.md)

Two `1.30"` SH1106 eyes (`ch0`/`ch5`), two `0.96"` GME12864-11 eyes (`ch1`/`ch6`), and two `0.91"` Hosyond `V1.6` `128×32` mouths (`ch4`/`ch2`) load from the open back with bare-FR-4 clamps (`CLG1`, `CSM1`, `CMN1`), `MW1` Qwiic mux spacers, and side XIAO USB-C access (`ch7` omitted in CAD only; `172 × 204 mm` for Snapmaker U1). **`R1` is CAD- and U1-slicer-checked; physical print and live module fit are Not tested.**

[Portable faceplate `.3mf`](xiao-six-screen-faceplate/print/xiao-six-screen-faceplate-plate.3mf) · [Portable clamps & shims `.3mf`](xiao-six-screen-faceplate/print/six-screen-clamps-and-shims-plate.3mf) · [Saved U1 `Generic PLA` `.gcode.3mf`](xiao-six-screen-faceplate/print/u1-sliced/) · [Optional tri-bay coupon](xiao-six-screen-faceplate/print/mouth-and-eye-fit-coupon-plate.3mf) · [Guide and BOM](xiao-six-screen-faceplate/README.md) · [Editable source](xiao-six-screen-faceplate/cad/xiao_six_screen_faceplate.scad) · [Digital checks](xiao-six-screen-faceplate/verification/)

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
