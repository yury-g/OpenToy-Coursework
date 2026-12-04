# XIAO 5-Eye Faceplate — adjustable open-back faceplate (`R1`)

[3D printed designs](../README.md) · [All projects](../../README.md) · [XIAO + Qwiic SH1106 OLED firmware](../../xiao-qwiic-oled/README.md) · [Orange Face concept reference](../orange-face/README.md) · [Provenance (`sources.json`)](sources.json)

Flat rounded open-back faceplate for the XIAO ESP32-S3 five-eye I2C OLED rig (`3 × 1.30"` `SH1106` + `2 × 0.96"` `GME12864-11` `SSD1306`, all at `0x3C` behind a SparkFun `BOB-16784` `TCA9548A` Qwiic mux). Reuses the [Orange Face](../orange-face/README.md) concept — flat exterior printed face-down at `Z = 0`, clean front display windows with zero front lettering, open protective rear rim, and rear board loading — with newly authored parametric OpenSCAD geometry, `2.80 mm` deep front display pockets, discrete `S04`/`S08` Z-shims, `MW1` Mux spacers, and replaceable slotted bare-corner clamps.

**Digital CAD, 3D Manifold Boolean & Headless Bambu A1 mini + Snapmaker U1 CLI Slicing PASS (`R1`) · Physical print, grip, thread feel & live rig fit: Not tested**

[Print files & first-coupon workflow](#1-print-files--first-coupon-workflow) · [Layout & provenance](#2-five-eye-layout--hardware-provenance) · [Coupled XY, discrete Z & BOM](#3-coupled-adjustability-discrete-z-stacks--bom) · [Assembly & removal](#4-rear-assembly-adjustment--removal) · [Molded IDs & toolpath sheets](#5-molded-part-ids--sliced-toolpath-verification) · [Manual fit checklist](#6-manual-first-fit-acceptance-checklist) · [Reproduce checks](#7-reproduce-cad-slicing--renders)

<table>
<tr>
<td width="50%" valign="top">

**Front — complete upright exterior (`Z = 0` on bed)**

![Complete upright exterior front view of XIAO 5-eye faceplate showing 3 large SH1106 windows above 2 small GME12864-11 windows](images/01-front-exterior.png)

</td>
<td width="50%" valign="top">

**Back — clamps, `MW1` Mux spacers, `S04` shims & illustrative wiring**

![Complete open-back rear view of XIAO 5-eye faceplate with CLG1/CSM1/CXO1 clamps, 4x MW1 Mux spacers, S04 boss shims on CH7, and illustrative Qwiic routing via upper MAIN J3](images/02-rear-assembled-electronics.png)

</td>
</tr>
</table>

*Headless Blender CAD simulations of the exported `print/*.stl` meshes driven directly from [`cad/parameters.json`](cad/parameters.json) — not photographs of a physical print or live electrical test. Orange PLA color, eye graphics, and dark Qwiic cable tubes are illustrative.*

---

## 1. Print files & first-coupon workflow

### Print `first-fit-coupon-plate.3mf` (`CPN R1`) before the full faceplate

Because the exact vendor SKU and PCB outline of the owner's `1.30"` `SH1106` breakouts are unverified in [`hardware/qwiic-oled/README.md`](../../../hardware/qwiic-oled/README.md), **always print and dry-fit the First-Fit Dual-Eye Coupon (`CPN R1`) before printing the full `168 × 157 mm` faceplate**:

1. Slice and print [`print/first-fit-coupon-plate.3mf`](print/first-fit-coupon-plate.3mf) (`~57 min`, `~30 g` PLA, `0` supports).
2. Measure one physical `1.30"` `SH1106` module and one `0.96"` `GME12864-11` module with calipers (`PCB W × H × T`, front protrusion from bare PCB face, header/FPC position) and compare against [`cad/parameters.json`](cad/parameters.json).
3. Test `M3 × 8 mm` thread formation on the coupon's standalone test boss (`X = +46.0, Y = -25.5 mm`) and verify `MW1` hole clearance before driving screws near electronics.
4. Dry-fit both displays on `CPN R1` with `CLG1` / `CSM1` clamps (and `S04` / `S08` shims if needed per Section 3). Only proceed to [`print/xiao-five-eye-faceplate-plate.3mf`](print/xiao-five-eye-faceplate-plate.3mf) after confirming bare-corner seating, front pocket clearance, and centered active windows. If the unknown `1.30"` PCB differs from the `35.40 × 33.50 mm` candidate beyond the checked range, update `lg_*` scalars in [`cad/xiao_five_eye_faceplate.scad`](cad/xiao_five_eye_faceplate.scad) and re-run `build_and_verify.py` first.

![First-fit dual-eye coupon CPN R1 and all R1 coded hardware parts CLG1, CSM1, CXO1, MW1, S04, and S08](images/04-first-fit-coupon-and-clamps.png)

All STLs rest **flat on `Z = 0`** and slice with **zero supports and zero brim**. All three `.3mf` plates are credential-free Open3MF millimeter archives (`0` embedded G-code, `0` machine/account tokens) pre-arranged inside `[6.0..174.0] × [11.5..168.5] mm` to fit **both Bambu Lab A1 mini (`180 × 180 mm`) and Snapmaker U1 (`270 × 270 mm`)** with `--arrange 0`.

| Stage / Print target | Download | Placed XY span (`mm`) | Bambu A1 mini (`0.20 mm` PLA, `4` walls) | Snapmaker U1 (`0.20 mm` PLA, `4` walls) | Molded non-mating `R1` IDs |
| --- | --- | --- | --- | --- | --- |
| **1. First-fit coupon kit (`12` pcs — print first)** | [`print/first-fit-coupon-plate.3mf`](print/first-fit-coupon-plate.3mf) | `[20.9..147.0] × [17.0..157.65]` | `50` layers · `30.47 g` · `56m 51s` · `0` support | `50` layers · `29.55 g` · `57m 05s` · `0` support | `CPN R1` (`LG SM`), `2× CLG1`, `2× CSM1`, `1× MW1`, `4× S04`, `2× S08` |
| **2. Full 5-eye faceplate (`1` pc)** | [`print/xiao-five-eye-faceplate-plate.3mf`](print/xiao-five-eye-faceplate-plate.3mf) · [STL](print/xiao_five_eye_faceplate.stl) | `[6.0..174.0] × [11.5..168.5]` (`168 × 157 × 16 mm`) | `80` layers · `91.01 g` · `2h 14m 05s` · `0` support | `80` layers · `88.38 g` · `2h 14m 10s` · `0` support | `X5F R1`, `CH0`, `CH7`, `CH5`, `CH1`, `CH6`, `MUX`, `XIAO` (all on rear floor) |
| **3. Production hardware & spares (`29` pcs)** | [`print/faceplate-clamps-and-shims-plate.3mf`](print/faceplate-clamps-and-shims-plate.3mf) | `[18.9..159.0] × [21.6..153.65]` | `27` layers · `12.81 g` · `42m 18s` · `0` support | `27` layers · `12.35 g` · `44m 14s` · `0` support | `6× CLG1`, `4× CSM1`, `2× CXO1`, `5× MW1`, `8× S04`, `4× S08` |

Individual part STLs:
- [`print/xiao_five_eye_faceplate.stl`](print/xiao_five_eye_faceplate.stl) (`X5F R1` — `168.0 × 157.0 × 16.0 mm`)
- [`print/fit_coupon_dual_eye.stl`](print/fit_coupon_dual_eye.stl) (`CPN R1` — `114.0 × 66.0 × 10.0 mm`, `1:1` Large + Small bays + standalone M3 test boss + strap arch)
- [`print/clamp_large_oled.stl`](print/clamp_large_oled.stl) (`CLG1` — `12.90 × 37.20 × 5.40 mm`, slotted twin-corner clamp for `1.30"` bays)
- [`print/clamp_small_oled.stl`](print/clamp_small_oled.stl) (`CSM1` — `13.65 × 31.85 × 5.40 mm`, slotted twin-corner clamp for `0.96"` bays)
- [`print/clamp_xiao.stl`](print/clamp_xiao.stl) (`CXO1` — `27.79 × 8.80 × 3.80 mm`, slotted flat-bearing rear-face clamp for XIAO ESP32-S3)
- [`print/spacer_mux_2p6mm.stl`](print/spacer_mux_2p6mm.stl) (`MW1` — `9.95 × 6.80 × 2.60 mm`, stepped `2.60 mm` spacer washer required on all `4` Mux M3 posts)
- [`print/shim_corner_0p4mm.stl`](print/shim_corner_0p4mm.stl) (`S04` — `14.30 × 9.15 × 1.70 mm`, `0.40 mm` blade L-handle forked Z-shim)
- [`print/shim_corner_0p8mm.stl`](print/shim_corner_0p8mm.stl) (`S08` — `14.30 × 9.15 × 1.70 mm`, `0.80 mm` blade L-handle forked Z-shim)

**Print settings (verified in both headless CLI slicers):** `0.4 mm` nozzle, `0.20 mm` initial and standard layers, `4` wall loops (`>= 1.68 mm` solid boss perimeter around `Ø 2.82 mm` M3 pilot bores), `20%` infill, **Supports OFF**, **Brim OFF** (preserves the `6.0 mm` X-margin on the `180 × 180 mm` A1 mini bed). Do not auto-orient or scale parts.

---

## 2. Five-eye layout & hardware provenance

![Orthographic front and rear engineering drawing with 2.80 mm pocket Z-stackup and coupled envelope summary](images/03-faceplate-and-dimensions.png)

### Front-to-rear coordinate convention (`viewer left` vs `rear left`)

Because the exterior front face prints flat on `Z = 0` (`+Y` = top edge), turning the plate upright to face the **exterior front** mirrors `X`:
- **Exterior front view (`Z = 0` facing viewer, `+Y` up):**
  - **Upper large row (`1.30"` `SH1106`, `Y = +47.0 mm`):** left-to-right **`ch0` (`LEFT`, `X_print = +52.0`)** → **`ch7` (`THIRD`, `X_print = 0.0`)** → **`ch5` (`RIGHT`, `X_print = -52.0`)**.
  - **Lower small row (`0.96"` `GME12864-11`, `Y = +6.8 mm`):** left-to-right **`ch1` (`FOURTH`, `X_print = +28.2`)** → **`ch6` (`FIFTH`, `X_print = -28.2`)**.
- **Open-back rear loading view (`+Z` facing installer, `+Y` up):**
  - Molded interior floor labels read **`CH5` · `CH7` · `CH0`** (top row) and **`CH6` · `CH1`** (middle row).
  - Mounting SparkFun `BOB-16784` at `(0.0, -43.80 mm)` rotated `180°` in `XY` places mux channels **`0..3` on `+X_print`** (feeding `CH0` and `CH1`) and **`4..7` on `-X_print`** (feeding `CH5`, `CH6`, and `CH7`).

### Verified vs. assumed dimensions (`2026-12-04`)

Full URLs, SHA-256 digests, and dates are recorded in [`sources.json`](sources.json).

| Component | Source & date checked | Verified dimensions (`mm`) | Assumed / unverified & checked CAD bounds |
| --- | --- | --- | --- |
| **2× Small OLED (`ch1` FOURTH, `ch6` FIFTH)**<br>GoldenMorning `GME12864-11` (`0.96"`, `128×64`, white `SSD1306`, `0x3C`) | [GME12864-11 datasheet PDF](https://robu.in/wp-content/uploads/2019/12/GME12864-11.pdf) (Ver `0`, `2014-08-20`; checked `2026-12-04`, SHA-256 `12da2d56…`) | PCB `27.50 ± 0.50 × 27.80 ± 0.20`, nominal printed PCB `1.20` (no `±` PCB Z tolerance printed on page 5); **max module thickness `3.50` excl. pins**; glass `26.70 × 19.26` (`4.27` from top); viewing area `23.744 × 12.864`; active `21.744 × 10.864` (`+2.098` Y-offset toward top header). | Page 5 gives `3.50 mm` max total envelope minus `1.20 mm` nominal PCB = **`2.30 mm` front protrusion**; we also add a separate **`-0.15 mm` OpenToy study allowance** (`1.05 mm` min PCB -> **`2.45 mm`** conservative front protrusion). Without assuming the front maximum is glass alone, the **`2.80 mm` deep pocket (`Z = 1.40..4.20 mm`)** clears `2.30–2.45 mm` by **`0.50–0.35 mm`** at zero shims across all `81` coupled `(W, H, dx, dy)` poses (`dx, dy ∈ [-0.50, +0.50] mm`). |
| **3× Large OLED (`ch0` LEFT, `ch7` THIRD, `ch5` RIGHT)**<br>`1.30"` `128×64` `SH1106` (`0x3C`) | Exact owner SKU/CAD **unknown** ([`hardware/qwiic-oled/README.md`](../../../hardware/qwiic-oled/README.md)). Candidate reference: [LCDWiki `SKU:MC130GX`](https://www.lcdwiki.com/1.3inch_IIC_OLED_Module_SKU%3AMC130GX), [drawing](https://www.lcdwiki.com/images/d/d5/1.3OLED_Size.png), & `OLED130W` Ver `1.0` (`2019-08-12`; checked `2026-12-04`). | Candidate `MC130GX` / `OLED130W`: PCB `35.40 × 33.50`; glass `34.50 × 23.00 × 1.40` (`1.85` max panel+polarizer+tape stack); viewing area `31.42 × 16.70`; active `29.42 × 14.70` (`+2.05` Y-offset); bottom FPC cutout `14.0 × 3.0`. | **Assumed candidate (`measure-before-use`):** `35.40 × 33.50 × 1.20 mm` PCB and `+2.05 mm` active offset are unverified on owner's physical boards. Checked `manifold3d` grid verifies **coupled `±0.50 mm` X & Y alignment** at nominal `1.20 mm` (`0.0000 mm³` interference, `>= 22.78 mm²` front and `>= 6.54 mm²` rear contact per corner, rectangular PCB proxy). Centered wider/narrower capacity (`33.4..37.4 mm` W at `dx = dy = 0`) is an estimate — **unknown `1.30"` boards must be measured on `CPN R1` before tightening**. |
| **I2C Multiplexer**<br>SparkFun Qwiic Mux `BOB-16784` (`TCA9548A`, `0x70`) | Mirrored [`hardware/qwiic-oled/source/Qwiic_Mux.brd`](../../../hardware/qwiic-oled/source/Qwiic_Mux.brd) (`@9548c6af`) + [`Qwiic_Mux_Dimensions.pdf`](https://cdn.sparkfun.com/assets/5/4/1/3/9/Qwiic_Mux_Dimensions.pdf) (`2020-05-22`). | PCB `35.56 × 54.61 × 1.60`; `4× Ø 3.302` holes at `30.48 × 49.53` pitch; `8` side (`ch0..ch7`) + `2` end (`J2`, `J3` `MAIN`) `JST-SH` sockets (`x ∈ [-3.0, +3.0], y ∈ [-4.60, -0.35]` in EAGLE local `R0`, body center `y = -2.475`); `D2` `LED-0603` `5.24 mm` from `H3`. | **9 usable Qwiic ports in-place:** `8` side ports + **`1` upper `MAIN` `J3`** (mouth at `Y = -16.975 mm` opening into `7.80 mm` `+Y` central aisle). **Lower `MAIN` `J2` (`Y = -70.625 mm` mouth) is blocked by the `-75.70 mm` bottom rim.** Component Z heights (`3.00/1.20/0.95 mm`) and `14.5 mm` mouth-originating plug/bend corridors are declared study assumptions. Orient `MW1` flags outward (`180°` on `-X` posts, `0°` on `+X` posts; `270°` is disallowed/blocked by `J10`/`J23`). |
| **Microcontroller**<br>Seeed Studio XIAO ESP32-S3 (`113991114`) | Third-party community [Printables model `1344060`](https://www.printables.com/model/1344060-3d-model-for-seeed-studio-xiao-esp32-s3/files) mirrored at [`hardware/xiao/source/xiao-esp32s3-base-v3.step`](../../../hardware/xiao/source/xiao-esp32s3-base-v3.step) (`CC BY-SA 4.0`, SHA-256 `15032919…`, pre-existing in `fcdaca4`, author unrecorded in STEP header & [`hardware/xiao/sources.json`](../../../hardware/xiao/sources.json)). | Reference STEP (`38` solids): overall `22.482 × 17.780 × 4.460`; PCB `20.955 × 17.780 × 1.250`; USB-C `7.30 × 8.94 × 3.21` (`1.527` overhang); RF shield `3.643 mm` from bare end; `U.FL` on `-Y` half. | **Third-party reference CAD (not manufacturer-certified Seeed CAD or measured owner board).** Both the PCB substrate (`0.000000 mm³` penetration, `69.50 mm²` rail bearing at `Z = 6.20 mm`, `16.60 mm²` flat `CXO1` rear-face bearing at `Z = 7.45 mm`) and all `37` component solids have `0.0000 mm³` collision. **Inspect user-soldered pins/wires on `D4/D5/3V3/GND` before tightening `CXO1`.** |

---

## 3. Coupled adjustability, discrete Z stacks & BOM

### Coupled XY constraints (not independent rectangular travel)

PCB width, PCB height, screen-to-PCB offset, glass pocket walls, window bevels, and bare-corner contact pads are **coupled geometric constraints**. Sliding a module near maximum Y offset simultaneously reduces corner pad overlap and corner clearance. Rather than claiming uncoupled clamp-slot travel as display adjustment:
- **Checked coupled alignment envelope:** **`dx ∈ [-0.50, +0.50] mm` and `dy ∈ [-0.50, +0.50] mm` simultaneously** is boolean-verified (`0.0000 mm³` collision with PCB, front display envelope, active optical cone, top `4-pin` header, bottom FPC ribbon, and rear SMDs, plus positive front-seat and rear-clamp contact on **each of the 4 individual corners**) on both the `35.40 × 33.50` Large candidate and across the full `27.00..28.00 × 27.60..28.00 mm` `GME12864-11` manufacturing tolerance.
- **Measure-before-use gate for unknown `1.30"` boards:** Measure the actual `1.30"` PCB, glass panel, and active offset on `CPN R1` before clamping; never force a board whose glass or components approach the `Z = 4.20 mm` corner pads.

### Discrete Z-adjustment stacks (`boss_shim - seat_shim = t_pcb - 1.20 mm`)

Each `CLG1` and `CSM1` clamp has a fixed `1.20 mm` corner-pad drop below its boss mounting face (`oled_boss_z = 6.60 mm`, `pcb_seat_z = 4.20 mm`). Simultaneous flat clamp seating and flat corner contact — without bending the PCB or tilting the clamp — requires:

$$\text{boss\_shim} - \text{seat\_shim} = t_{\text{pcb}} - 1.20\text{ mm}$$

With `S04` (`0.40 mm`) and `S08` (`0.80 mm`) forked shims, the supported **discrete** stacks — verified at **centered nominal poses (`dx = 0, dy = 0`, nominal PCB width/height)** for both `0.0000 mm³` handle/screw interference and positive finite bearing area across every interface (`blade-to-seat >= 25.67 mm²`, `blade-to-PCB >= 7.38 mm²`, `boss-to-shim >= 21.16 mm²`, `shim-to-clamp >= 23.18 mm²`, `PCB-to-clamp-foot >= 7.46 mm²`; combined XY-shifted + shimmed poses are not jointly verified) — are:

| Stack ID | Supported PCB `t_pcb` | Corner-seat shims (`4` corners/bay) | Clamp-boss shims (`2` bosses/bay) | Effective front pocket depth | `M3 × 8 mm` thread bite | Screw tip `Z` (`blind floor = 1.60 mm`) |
| --- | --- | --- | --- | --- | --- | --- |
| **`Z1`** *(default)* | **`1.20 mm`** | None (`0.00 mm`) | None (`0.00 mm`) | **`2.80 mm`** | `3.80 mm` | `Z = 2.80 mm` (`1.20 mm` clear) |
| **`Z1+`** *(extra front depth)* | **`1.20 mm`** | `4× S04` (`0.40 mm`) | `2× S04` (`0.40 mm`) | **`3.20 mm`** | `3.40 mm` | `Z = 3.20 mm` (`1.60 mm` clear) |
| **`Z2`** | **`1.60 mm`** | None (`0.00 mm`) | `2× S04` (`0.40 mm`) | **`2.80 mm`** | `3.40 mm` | `Z = 3.20 mm` (`1.60 mm` clear) |
| **`Z2+`** *(extra front depth)* | **`1.60 mm`** | `4× S04` (`0.40 mm`) | `2× S08` (`0.80 mm`) | **`3.20 mm`** | `3.00 mm` | `Z = 3.60 mm` (`2.00 mm` clear) |
| **`Z3`** | **`2.00 mm`** | None (`0.00 mm`) | `2× S08` (`0.80 mm`) | **`2.80 mm`** | `3.00 mm` | `Z = 3.60 mm` (`2.00 mm` clear) |

- **Custom shim route for intermediate PCB thicknesses (`1.00, 1.40, 1.80, 2.20 mm`, etc.):** Discrete `0.40/0.80 mm` shims do **not** provide continuous `1.0..2.2 mm` flat contact on their own. If caliper measurement finds an intermediate PCB thickness (e.g. `1.40 mm` -> needs `0.20 mm` boss shim; or `1.00 mm` -> needs `0.20 mm` corner-seat shim with `0.00 mm` boss shim), export `part="shim_custom"` from [`cad/xiao_five_eye_faceplate.scad`](cad/xiao_five_eye_faceplate.scad):
  ```sh
  openscad -o /tmp/xiao-shim-0p60.stl -D 'part="shim_custom"' -D 'custom_shim_t=0.60' \
    projects/3d-printed-designs/xiao-five-eye-faceplate/cad/xiao_five_eye_faceplate.scad
  ```
  Never rely on over-tightening screws to bend a PCB or tilt a clamp across an unmatched Z gap. (`part="shim_custom"` is verified for single-shell watertight STL generation at `0.60 mm`; custom thicknesses are not universally pre-qualified and must be dry-fit per measured board.)

### Exact bill of materials (BOM)

| Item | First-fit coupon (`CPN R1`) | Full 5-eye faceplate (`X5F R1`) | Required pose / fastener rules |
| --- | --- | --- | --- |
| Printed base | `1× fit_coupon_dual_eye.stl` (`CPN R1`) | `1× xiao_five_eye_faceplate.stl` (`X5F R1`) | Flat on `Z = 0`; PLA or PETG (`0.20 mm`, `4` walls) |
| Large `1.30"` clamps (`CLG1`) | `2×` | **`6×`** (`2` per bay × `3` bays) | Identical part on `-X` (`0°`) and `+X` (`180°` XY) bosses |
| Small `0.96"` clamps (`CSM1`) | `2×` | **`4×`** (`2` per bay × `2` bays) | Identical part on `-X` (`0°`) and `+X` (`180°` XY) bosses |
| XIAO bare-end clamp (`CXO1`) | — | **`1×`** (`2×` on hardware plate) | Grips bare rear FR-4 margin; inspect user wiring first |
| **Mux `2.60 mm` stepped spacers (`MW1`)** | `1×` (test fit) | **`4×` REQUIRED** (`5×` on hardware plate) | Stepped `Ø 5.6 mm` collar down against Mux PCB; **orient `MW1` flags outward (`180°` on `-X` posts, `0°` on `+X` posts; `270°` is blocked by upper `J10`/`J23` sockets)**. **Never omit `MW1` with `M3 × 8 mm` screws!** |
| Forked Z-shims (`S04` `0.40 mm`, `S08` `0.80 mm`) | `4× S04`, `2× S08` | `8× S04`, `4× S08` included on plate | Sample quantities; print extra copies for the selected stack. Use the base-specific handle directions below. |
| **Machine screws (single SKU)** | **`4× M3 × 8 mm`** pan/button head (`+1` for test boss) | **`15× M3 × 8 mm`** pan/button head (`10` OLED + `4` Mux + `1` XIAO) | **Thread shank length must be `7.5–8.0 mm` (`<= 8.0 mm` max).** See blind-floor stop rules below. |
| Cable ties (strain relief) | `1×` (`2.5 mm` wide) | `5–7×` (`2.5 mm` wide nylon zip-ties) | Thread through `45°` rear tie-down arches |

No shims are needed for the nominal `Z1` stack. The supplied shim quantities do not cover every stack on every bay: `Z1+` needs **6× S04 per bay** (12 for both coupon bays, 30 for all five faceplate bays). Count the selected stack before printing additional copies of the individual shim STL.

**Corner-shim handle directions, viewed from the open back with `+Y` up:** on the full faceplate, top-left points `+Y`, top-right and bottom-right point `+X`, and bottom-left points `-X`. On the coupon, both top handles point `+Y` and both bottom handles point `-Y`. Boss-shim handles point `+Y` on the `-X` boss and `-Y` on the `+X` boss on both bases. These are the centered poses checked by the geometry script.

---

## 4. Rear assembly, adjustment & removal

### Blind-floor screw depth & torque stop conditions (read before driving screws)

Every M3 pilot bore (`Ø 2.82 mm`) ends above a **`1.60 mm` solid PLA front floor (`Z = 0.00 .. 1.60 mm`)**. **A `1.60 mm` PLA blind floor will NOT physically stop an over-long, un-shimmed, or over-torqued metal screw from dimpling or breaking through the exterior face:**
1. **Verify screw shank length (`<= 8.0 mm` under head)** with calipers before installation. Never substitute `M3 × 10 mm` or `M3 × 12 mm` screws.
2. **Never install an `M3 × 8 mm` screw into a Mux post (`Z = 6.00 mm`) without both the `1.60 mm` Mux PCB AND the `2.60 mm` `MW1` spacer (`10.20 mm` stack -> tip at `Z = 2.20 mm`).** Omitting `MW1` drives an `M3 × 8 mm` tip to `Z = -0.40 mm` (straight through the `Z = 0` front face). Similarly, never drive an `M3 × 8 mm` screw all the way down into an **empty** boss without its `4.20 mm` clamp (`CLG1`/`CSM1`) or `3.80 mm` `CXO1` clamp installed.
3. **Stop condition:** Pre-thread unloaded bosses **at most `3.5` turns (`~1.75 mm` depth)** and back out. During final assembly, turn until the screw head lightly seats against the clamp or `MW1` flange (**finger-snug, two-finger hex/driver grip — stop immediately on seating; never continue turning once seated**).

### Step-by-step rear assembly

1. **Unplug USB power** and work on a clean, lint-free mat with the open back (`+Z`) facing up.
2. **Qualify on `CPN R1` first** (Section 1): measure both OLED modules, verify paper-strip clearance between the front display envelope and the `Z = 1.40 mm` pocket floor, and select the matching discrete Z-stack (`Z1..Z3` or `shim_custom`).
3. **Install the 5 OLEDs into `X5F R1` (`CH5`, `CH7`, `CH0` top; `CH6`, `CH1` middle):**
   - If using corner-seat shims (`Z1+` / `Z2+`), place `S04` shims on the `4` bare-PCB corner pads first (`TL` handle `+Y`, `TR`/`BR` handles `+X`, `BL` handle `-X`).
   - Lower each OLED into its bay (`4-pin` header toward `+Y` top) so **only** the `4` bare FR-4 corners rest on the `Z = 4.20 mm` seats (`+ shim`).
   - Place boss shims if required (`+Y` handle on `-X` boss, `-Y` handle on `+X` boss). **Turn the OLED clamps over from their print orientation:** the two raised corner feet face the PCB; the flat bed-facing surface faces you. Set both clamps onto the bosses and thread `2× M3 × 8 mm` screws until barely touching. The unshimmed nominal `1.20 mm` stack has the checked `±0.50 mm` alignment range. Keep shimmed stacks centered; a shifted shimmed pose needs its own clearance and bearing check. Confirm the active window and lightly snug both screws.
4. **Mount SparkFun `BOB-16784` Qwiic Mux (`MUX`):**
   - Seat the Mux (`180°` rotated: `ch0..3` facing `+X`, `ch4..7` facing `-X`, **active `MAIN` `J3` facing `+Y` central aisle**; lower `MAIN` `J2` against `-Y` rim stays unused).
   - Place **`4× MW1` stepped spacers** (`Ø 5.6 mm` collar down against the PCB, `MW1` side flags pointing outward `-X` on left posts and `+X` on right posts) and secure with **`4× M3 × 8 mm` screws** (`tip_z = 2.20 mm`).
5. **Mount XIAO ESP32-S3 (`XIAO`):**
   - **Inspect-before-tighten gate:** Check any user-soldered pins or wires on `D4/D5/3V3/GND` to verify they lie cleanly inside the `4.20 mm` deep underside pin trenches (`Y = -48.0 ± [6.30..8.89] mm`) and clear the `CXO1` clamp arm on the rear `+Y`-biased bare FR-4 edge.
   - Seat the XIAO on the `Z = 6.20 mm` rails (`USB-C` extending into the side rim U-port against the `X = -80.85 mm` shoulder stops). Turn `CXO1` over from its print orientation so its flat bed-facing surface faces you, place its short arm on the bare rear FR-4 margin (`1.19 mm` clear of the RF shield and `4.68 mm` clear of `U.FL`), and lightly snug `1× M3 × 8 mm` screw.
6. **Connect Qwiic leads & strain relief (`9` usable ports):**
   - Plug `XIAO` I2C into **upper `MAIN` `J3`** (`+Y` edge of Mux; do **not** attempt to use lower `MAIN` `J2` in-place).
   - Plug `CH0` (`ch0`), `CH1` (`ch1`) on the `+X` Mux edge and `CH5` (`ch5`), `CH6` (`ch6`), `CH7` (`ch7`) on the `-X` Mux edge (leaving `ch2`, `ch3`, `ch4` open on the sides for external Qwiic peripherals exiting via the open back or `Z = 10.5..16.0 mm` rear-rim notches).
   - Secure cable slack gently through the `7` `45°` tie-down arches with `2.5 mm` zip-ties without pinching insulation or `JST-SH` latches.

### Safe OLED & board removal sequence

**Why loosening alone is insufficient:** Nominal `CLG1` / `CSM1` corner jaw overlap is **`~3.10 mm` per side**, which is larger than the **`1.50 mm` outward slot slide** (`remaining overlap ~1.60 mm`, verified in [`verification/geometry-verification.json`](verification/geometry-verification.json) as `54.39 / 65.07 mm³` sweep interference if clamps remain on the bosses). Trying to lift or pry a PCB out with clamps still attached risks Levering against the PCB or glass.

To remove any OLED module cleanly (`0.0000 mm³` vertical lift obstruction once clamps are off):
1. **Unplug USB-C power** and release or unplug the module's header / Qwiic lead.
2. **Completely unthread and remove both `M3 × 8 mm` screws** on that bay and **lift off both `CLG1` / `CSM1` clamps** (plus any boss shims).
3. **Lift the OLED PCB straight up (`+Z`)** by its bare outer FR-4 edges — never pry under the glass or pull on the FPC ribbon.

---

## 5. Molded part IDs & sliced toolpath verification

Every printed part carries a raised (`0.55–0.60 mm`) monoline code on a **non-mating rear/outboard surface** that maps uniquely to revision **`R1`** ([`verification/part-ids.json`](verification/part-ids.json); any future geometry revision must bump printed codes, e.g. `R2`, `CLG2`, `CSM2`, `CXO2`, `MW2`):

- **Stroke geometry bounds (corrected):** Orthogonal CAD bar widths are **`0.58 mm`** on the compact `2.90 mm` `CLG1` / `CSM1` clamp spines (sized so `G` and `S` retain open horizontal counters) and **`0.82–0.90 mm`** on `X5F R1`, `CPN R1`, `CXO1`, `MW1`, `S04`, `S08`, and the rear floor labels (`MUX` enlarged to `4.20 × 2.65 mm`, `sw = 0.90 mm` at `Z = 2.00..2.60 mm`, `3.40 mm` clear below the `Z = 6.00 mm` Mux PCB). Diagonal segments (`M`, `W`, `N`, `R`, `X`) scale by `0.92`, giving a minimum geometric stroke bound of **`0.534 mm`** on `CSM1` `'M'` (`0.754–0.828 mm` on larger parts). Thus **not** all strokes are `>= 0.88 mm` or guaranteed two perimeter walls; Arachne (`0.40 mm` nozzle) extrudes single-wall variable-width strokes on narrower bars and diagonals, while all four diagonal arms of every `'X'` (`X5F R1`, `MUX`, `XIAO`, `CXO1`) resolve in both slicers.
- **Per-character G-code verification & centerline sheets:** [`source/slice_verify.py`](source/slice_verify.py) checks **every individual character** of every molded code at its raised label-only Z layers across all `8` individual STLs and all `42` placed `.3mf` plate instances in both slicers ([`verification/text-legibility-and-toolpaths.json`](verification/text-legibility-and-toolpaths.json)), and exports actual G-code nozzle centerline previews:
  - Bambu Lab A1 mini centerline sheet: [`verification/glyph-toolpaths-bambu_a1_mini.png`](verification/glyph-toolpaths-bambu_a1_mini.png)
  - Snapmaker U1 centerline sheet: [`verification/glyph-toolpaths-snapmaker_u1.png`](verification/glyph-toolpaths-snapmaker_u1.png)

---

## 6. Manual first-fit acceptance checklist

Physical status of every item below is **`Not tested`** (digital CAD, STEP/EAGLE keepouts, and headless CLI slicing PASS only):

- [ ] **Print & part-code inspection:** Record printer (`A1 mini` or `U1`), filament, nozzle (`0.4 mm`), and `0.20 mm` layer profile; verify flat `Z = 0` exterior face, clean `45°` tie-arch tunnels, and physical legibility of `CPN R1`, `X5F R1`, `CLG1`, `CSM1`, `CXO1`, `MW1`, `S04`, `S08`.
- [ ] **Fastener & `MW1` stop-rule check:** Measure `M3 × 8 mm` shank length (`<= 8.0 mm`), test `3.5`-turn pre-threading on the `CPN R1` standalone test boss without front-face dimpling, and confirm `4× MW1` spacers (`2.60 mm`) are staged for the Mux.
- [ ] **Coupon unknown `1.30"` `SH1106` gate (`CPN R1` `LG` bay):** Measure actual `1.30"` PCB `W × H × T`, glass envelope, and active offset with calipers; confirm all `4` bare FR-4 corners seat on the pads, confirm paper-strip clearance, and select the matching Z-stack. Check the `30.80 × 16.10 mm` active window using the unshimmed alignment range or centered shimmed pose as specified above. Test full clamp removal (`unthread both screws -> lift clamps -> lift PCB straight up`).
- [ ] **Coupon verified `0.96"` `GME12864-11` check (`CPN R1` `SM` bay):** Measure actual `GME12864-11` total thickness (`<= 3.50 mm` spec) and PCB thickness (`~1.20 mm`), confirm paper-strip clearance inside the `2.80 mm` deep pocket, and confirm active pixels center inside the `23.10 × 12.20 mm` window.
- [ ] **Retention and repeat removal:** With power disconnected, first use an insulated dummy board or mass over a soft surface. Gently invert the assembly and check for movement. After dry fit succeeds, repeat assembly/removal five times, recording cracks, loose threads, clamp marks, board movement and glass clearance. Stop on damage or PCB bending; this is a specimen-specific observation, not a measured holding-force rating.
- [ ] **Full faceplate rear electronics & `9`-port Qwiic check (`X5F R1`):** Seat `BOB-16784` with `4× MW1` spacers (flags outward `±X`) + `4× M3 × 8 mm` screws; verify unobstructed `JST-SH` insertion on **upper `MAIN` `J3`** plus side channels `0, 1, 5, 6, 7` (confirm lower `MAIN` `J2` is left unused); inspect user-soldered XIAO wires/pins before tightening `CXO1`; verify USB-C cable overmold seats fully in the `15.6 × 11.6 mm` side U-port and `BOOT`/`RESET` remain accessible.
- [ ] **Live channel-to-window test (separate firmware worktree):** Power via USB-C and confirm exterior front left-to-right eye order matches `ch0 LEFT` / `ch7 THIRD` / `ch5 RIGHT` (top) and `ch1 FOURTH` / `ch6 FIFTH` (bottom).

---

## 7. Reproduce CAD, slicing & renders

Run from the repository root (`OpenSCAD 2026.03.16`, `FreeCAD 1.1.1`, `Blender 5.1.1`, `BambuStudio 02.08.02.61`, `Snapmaker_Orca 01.10.01.50`, cached offline `uv` packages):

The scripts use the installed macOS application paths recorded in their source. On a fresh machine, install those tools and allow `uv` to fetch the listed packages once by omitting `--offline`; subsequent runs can use the commands below. See the [shared pipeline](../../../docs/PIPELINE.md) and [hardware-to-mockup setup](../../../docs/HARDWARE-TO-MOCKUP.md).

```sh
export PATH="$HOME/.local/bin:/opt/homebrew/bin:$PATH"

# 1. Verify 1:1 SCAD/JSON scalars, export 8 STLs, and run coupled XY/Z, STEP, EAGLE & removal checks
uv run --offline --no-project --with trimesh --with manifold3d --with scipy --with numpy \
  python3 -B projects/3d-printed-designs/xiao-five-eye-faceplate/source/build_and_verify.py

# 2. Build Open3MF plates, slice in Bambu A1 mini + Snapmaker U1 CLIs, and verify per-glyph toolpaths
uv run --offline --no-project --with trimesh --with scipy --with numpy --with pillow \
  python3 -B projects/3d-printed-designs/xiao-five-eye-faceplate/source/slice_verify.py

# 3. Render all 4 upright annotated inspection & dimension PNGs from cad/parameters.json
uv run --offline --no-project --with pillow \
  python3 -B projects/3d-printed-designs/xiao-five-eye-faceplate/source/render_previews.py

# 4. After reviewing regenerated assets and updating the guide, refresh and check hashes
python3 projects/3d-printed-designs/xiao-five-eye-faceplate/source/update_manifest.py
python3 projects/3d-printed-designs/xiao-five-eye-faceplate/source/update_manifest.py --check
```

Verification artifacts:
- [Independent review and final verification scope](verification/REVIEW.md).
- [`verification/geometry-verification.json`](verification/geometry-verification.json) — `53` single-source scalar checks, watertightness, coupled `±0.50 mm` XY + tolerance grids, assembled `S04`/`S08` Z-stack checks, `MW1` + `Qwiic_Mux.brd` `45`-component & `9`-port corridor checks, `xiao-esp32s3-base-v3.step` `38`-solid checks, and removal sweep checks.
- [`verification/part-ids.json`](verification/part-ids.json) — `R1` molded part-code manifest, stroke bounds, Z ranges, and STL SHA-256 mapping.
- [`verification/slicer-verification.json`](verification/slicer-verification.json) — Bambu Lab A1 mini & Snapmaker U1 headless CLI slice metrics (`0` supports, `0` brim/raft).
- [`verification/text-legibility-and-toolpaths.json`](verification/text-legibility-and-toolpaths.json) — per-character G-code segment & extrusion verification + [`glyph-toolpaths-bambu_a1_mini.png`](verification/glyph-toolpaths-bambu_a1_mini.png) & [`glyph-toolpaths-snapmaker_u1.png`](verification/glyph-toolpaths-snapmaker_u1.png).
- [`verification/sha256.json`](verification/sha256.json) — SHA-256 manifest for all files in this design directory.
- [License (`CC BY-SA 4.0`)](licenses/CC-BY-SA-4.0.txt) · [Attribution](licenses/ATTRIBUTION.md)
