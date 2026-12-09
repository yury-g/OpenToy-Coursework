# XIAO Six-Screen Faceplate — adjustable open-back faceplate (`R1`, superseded by one-piece `R2`)

> [!IMPORTANT]
> **Superseded by One-Piece `R2` (`X6F R2`):** For the recommended single-piece print with **zero screws and zero loose clamps, spacers, or shims**, open **[`r2-one-piece/README.md`](r2-one-piece/README.md)** (`1` connected part, `1` sliced U1 object). All `R1` multi-piece files below remain preserved as historical reference.

[3D printed designs](../README.md) · [All projects](../../README.md) · [One-piece `R2` (`X6F R2`)](r2-one-piece/README.md) · [XIAO eyes and mouths (`0.6.0`)](../../xiao-qwiic-oled/README.md) · [XIAO 5-eye faceplate (`R1`)](../xiao-five-eye-faceplate/README.md) · [Orange Face concept reference](../orange-face/README.md) · [Provenance (`sources.json`)](sources.json)

Flat rounded open-back faceplate for a six-screen XIAO ESP32-S3 I2C OLED arrangement (`2 × 1.30"` `SH1106` eyes + `2 × 0.96"` `GME12864-11` `SSD1306` eyes + `2 × 0.91"` Hosyond `0.91 OLED V1.6` / `MC091GW` `128×32` `SSD1306` mouths, all at `0x3C` behind a SparkFun `BOB-16784` `TCA9548A` Qwiic mux). Follows the [Orange Face](../orange-face/README.md) concept — flat exterior printed face-down on `Z = 0` with zero front lettering, clean visible display windows, open protective rear rim, and rear board loading — derived from the reviewed [XIAO 5-Eye Faceplate (`R1`)](../xiao-five-eye-faceplate/README.md) pipeline with newly authored three-row `172.0 × 204.0 × 16.0 mm` Snapmaker U1 geometry and dedicated `CMN1` bare-FR-4 mouth clamps.

**Digital CAD, 3D Manifold Boolean & Headless Snapmaker U1 `Generic PLA` Slicing PASS (`R1`) · Physical print, grip, thread feel & live six-display fit: Not tested**

[Print files & U1 next-print set](#1-print-files-portable-3mf-vs-saved-u1-sliced-outputs) · [Layout & provenance](#2-six-screen-layout-ch7-omission--hardware-provenance) · [Coupled XY, discrete Z & BOM](#3-coupled-adjustability-discrete-z-stacks--bom) · [Clamp flip guide, stop rules & removal](#4-blind-floor-stop-rules-clamp-orientation--removal) · [Sliced layer & glyph previews](#5-molded-part-ids--multi-layer-gcode-toolpath-previews) · [Insulated-dummy & fit checklist](#6-insulated-dummy-pre-flight--manual-fit-checklist) · [Reproduce pipeline](#7-reproduce-cad-slicing-renders--manifests)

<table>
<tr>
<td width="50%" valign="top">

**Front — upright six-window exterior (`Z = 0` on bed)**

![Upright exterior front view of XIAO six-screen faceplate showing 2 large SH1106 windows, 2 small GME12864-11 windows, and 2 lower 0.91-inch 128x32 mouth windows](images/01-front-exterior.png)

</td>
<td width="50%" valign="top">

**Back — `CLG1`/`CSM1`/`CMN1`/`CXO1` clamps, `MW1` spacers & Mux**

![Open-back rear view of XIAO six-screen faceplate with 6 installed OLEDs, CMN1 mouth clamps, CLG1/CSM1 eye clamps, CXO1 XIAO clamp, 4x MW1 Mux spacers, and illustrative Qwiic tubes](images/02-rear-assembled-electronics.png)

</td>
</tr>
</table>

*Headless Blender CAD simulations of the exported `print/*.stl` meshes driven directly from [`cad/parameters.json`](cad/parameters.json) — not photographs of a physical print or live electrical test. Orange PLA color, eye/mouth screen graphics (`ch4` smile, `ch2` `+3.1 s` wavy confused), and dark Qwiic harness tubes are illustrative (no whole-harness collision check is claimed); only the `14.5 mm` Mux socket-mouth insertion corridors, `12.0 mm` mouth header approach corridors, and perimeter `USB-C` U-port are boolean-checked.*

---

## 1. Print files: portable `.3mf` vs. saved U1 sliced outputs

### Primary print target: Snapmaker U1 (`270 × 270 mm` bed)

Stacking three paired OLED rows (`1.30"` + `0.96"` + `0.91"`) above the `54.61 mm`-tall SparkFun Qwiic Mux while preserving collision-free `S04`/`S08` shim handles and unobstructed `14.5 mm` Qwiic socket corridors yields a **`172.0 × 204.0 × 16.0 mm`** faceplate (`49.0 mm` X and `33.0 mm` Y bed margin per side on **Snapmaker U1**). The full faceplate does **not** cramp mounts to fit a `180 × 180 mm` Bambu A1 mini bed.

- **Complete first-fit print set (Plates 1 + 2 — prioritized next print, `~4h 08m` / `130.11 g` PLA total):** print Plate 1 (`1× X6F R1` faceplate, `3h 10m 16s` / `114.51 g`) + Plate 2 (`40` pcs: all required clamps, `MW1` Mux spacers, spares, and `S04`/`S08` shims for all `6` screens, Mux, and XIAO, `57m 18s` / `15.60 g`). Physical acceptance remains pending until printed and checked against Section 6.
- **Optional tri-bay trial coupon (Plate 3 — does not replace full plate):** `15` pcs (`C6N R1` with `1:1` Large `1.30"` + Small `0.96"` + Mouth `0.91"` bays, standalone M3 thread-test boss, and sample clamps/shims; `1h 27m 46s` / `43.61 g`). Optional bench coupon if you want to dry-fit an unmeasured `0.91 OLED V1.6` or `1.30"` board before running the `3h 10m` full faceplate.

![Optional tri-bay fit coupon C6N R1 and complete six-screen hardware family CLG1, CSM1, CMN1, CXO1, MW1, S04, and S08](images/04-tri-bay-coupon-and-clamps.png)

### Portable geometry-only `.3mf` vs. machine-specific U1 `.gcode.3mf`

Two distinct artifact formats are provided for each plate (all parts flat on `Z = 0`, **Supports OFF**, **Brim OFF**, `--arrange 0`):
1. **Portable geometry-only `.3mf` (`print/*.3mf`):** credential-free Open3MF millimeter meshes (`0` embedded G-code, `0` printer/material presets). Load these into any slicer when tuning for a specific filament brand, alternate build plate (`Cool Plate` `35 °C`, etc.), or custom process settings.
2. **Machine-specific Snapmaker U1 sliced `.gcode.3mf` (`print/u1-sliced/*.gcode.3mf` + [`u1-sliced-manifest.json`](print/u1-sliced/u1-sliced-manifest.json)):** native `Snapmaker_Orca-01.10.01.50` sliced packages containing `Metadata/plate_1.gcode`, `plate_1.gcode.md5`, `project_settings.config`, `slice_info.config`, and placed 3D objects, sliced for **`Snapmaker U1 (0.4 nozzle)`** + **`Generic PLA @U1 0.4 nozzle`** on **`Textured PEI Plate`** and read-back verified from disk (zero private paths, hostnames, or tokens).

| Print plate | Portable geometry-only `.3mf` & STL | Saved machine-specific U1 (`Generic PLA @U1 0.4 nozzle`) | Placed U1 XY bounds (`mm`) | U1 `Generic PLA` slice (`0.20 mm`, `4` walls, `20%` infill, `0` support/brim) | Molded non-mating `R1` IDs |
| --- | --- | --- | --- | --- | --- |
| **1. Full six-screen faceplate (`1` pc — next-print primary)** | [`print/xiao-six-screen-faceplate-plate.3mf`](print/xiao-six-screen-faceplate-plate.3mf) · [STL](print/xiao_six_screen_faceplate.stl) | [`print/u1-sliced/xiao-six-screen-faceplate-u1-generic-pla.gcode.3mf`](print/u1-sliced/xiao-six-screen-faceplate-u1-generic-pla.gcode.3mf) | `[49.0..221.0] × [33.0..237.0]` (`172 × 204 × 16 mm`) | `80` layers · **`114.51 g`** · **`3h 10m 16s`** | `X6F R1`, `CH0`, `CH5`, `CH6 CH1`, `CH4`, `CH2`, `MUX`, `XIAO` |
| **2. Six-screen hardware & spares (`40` pcs — next-print companion)** | [`print/six-screen-clamps-and-shims-plate.3mf`](print/six-screen-clamps-and-shims-plate.3mf) | [`print/u1-sliced/six-screen-clamps-and-shims-u1-generic-pla.gcode.3mf`](print/u1-sliced/six-screen-clamps-and-shims-u1-generic-pla.gcode.3mf) | `[64.9..207.0] × [59.6..215.65]` (`>= 4.8 mm` part gap) | `27` layers · **`15.60 g`** · **`57m 18s`** | `5× CLG1`, `5× CSM1`, `5× CMN1`, `2× CXO1`, `5× MW1`, `12× S04`, `6× S08` |
| **3. Optional tri-bay fit coupon kit (`15` pcs — optional trial)** | [`print/mouth-and-eye-fit-coupon-plate.3mf`](print/mouth-and-eye-fit-coupon-plate.3mf) · [Coupon STL](print/fit_coupon_six_screen.stl) | [`print/u1-sliced/mouth-and-eye-fit-coupon-u1-generic-pla.gcode.3mf`](print/u1-sliced/mouth-and-eye-fit-coupon-u1-generic-pla.gcode.3mf) | `[49.0..221.0] × [62.0..205.65]` (`172 × 68 × 10 mm` coupon) | `50` layers · **`43.61 g`** · **`1h 27m 46s`** | `C6N R1` (`LG SM`, `MN`), `2× CLG1`, `2× CSM1`, `2× CMN1`, `1× MW1`, `4× S04`, `3× S08` |

Individual flat `Z = 0` part STLs (`print/`):
- [`print/xiao_six_screen_faceplate.stl`](print/xiao_six_screen_faceplate.stl) (`X6F R1` — `172.0 × 204.0 × 16.0 mm`, new six-screen faceplate)
- [`print/fit_coupon_six_screen.stl`](print/fit_coupon_six_screen.stl) (`C6N R1` — `172.0 × 68.0 × 10.0 mm`, optional `1:1` Large + Small + `0.91"` Mouth tri-bay coupon)
- [`print/clamp_mouth_oled.stl`](print/clamp_mouth_oled.stl) (`CMN1` — `8.82 × 18.90 × 5.40 mm`, new slotted bare-FR-4 clamp for `0.91"` `38 × 12 mm` mouth bays)
- [`print/clamp_large_oled.stl`](print/clamp_large_oled.stl) (`CLG1` — `12.90 × 37.20 × 5.40 mm`, geometrically identical to five-eye `R1`)
- [`print/clamp_small_oled.stl`](print/clamp_small_oled.stl) (`CSM1` — `13.65 × 31.85 × 5.40 mm`, geometrically identical to five-eye `R1`)
- [`print/clamp_xiao.stl`](print/clamp_xiao.stl) (`CXO1` — `27.79 × 8.80 × 3.80 mm`, flat-bearing rear-face clamp for XIAO ESP32-S3, geometrically identical to five-eye `R1`)
- [`print/spacer_mux_2p6mm.stl`](print/spacer_mux_2p6mm.stl) (`MW1` — `9.95 × 6.80 × 2.60 mm`, stepped `2.60 mm` Mux spacer, geometrically identical to five-eye `R1`)
- [`print/shim_corner_0p4mm.stl`](print/shim_corner_0p4mm.stl) (`S04` — `14.30 × 9.15 × 1.70 mm`, `0.40 mm` blade forked Z-shim, geometrically identical to five-eye `R1`)
- [`print/shim_corner_0p8mm.stl`](print/shim_corner_0p8mm.stl) (`S08` — `14.30 × 9.15 × 1.70 mm`, `0.80 mm` blade forked Z-shim, geometrically identical to five-eye `R1`)

### Exact U1 PLA profile assumptions & actual boss wall loop geometry

- **Stock profile inheritance ([`print/u1-sliced/u1-sliced-manifest.json`](print/u1-sliced/u1-sliced-manifest.json)):**
  - *Machine:* `Snapmaker U1 (0.4 nozzle)` (`fdm_klipper` -> `fdm_toolchanger` -> `fdm_U1`; stock `default_bed_type = "Textured PEI Plate"`, explicitly set as `curr_bed_type` during headless export so bed commands emit `M140/M190 S65` rather than Orca CLI's unconfigured `35 °C` Cool Plate default).
  - *Process:* `0.20mm Standard @Snapmaker U1 (0.4 nozzle)` (`0.20 mm` initial/standard layers, `4` wall loops, `classic` wall generator, `0.42 mm` outer / `0.45 mm` inner wall width, `20%` sparse infill, **Supports OFF**, **Brim OFF**).
  - *Filament:* **`Generic PLA @U1 0.4 nozzle`** (`setting_id: GFSL991`, inherits `Generic PLA @U1 base` -> `fdm_filament_pla_category` -> `fdm_filament_common`): **`220 °C` initial/subsequent nozzle** (range `190–240 °C`), **`65 °C` Textured PEI / Hot Plate bed**, **`12 mm³/s` max volumetric flow** (conservative stock generic PLA cap), `1.24 g/cm³`, `0.98` flow ratio. *Note:* The owner's physical PLA spool brand has **not** been observed or calibrated; if your spool or build sheet requires lower bed/nozzle temperatures (stock Orca flags informational warning `1000C001` because `65 °C > 45 °C` PLA softening threshold), re-slice the portable `print/*.3mf` plates.
- **Actual boss wall thickness vs. `4`-wall setting:** Setting `wall_loops = 4` caps maximum wall loops in wide regions; it does **not** guarantee `8` lines (`4` inner + `4` outer) inside narrow annular walls. Around the `Ø 2.82 mm` M3 pilot bores (`Ø 3.20 mm` top chamfer), saved G-code ray measurements ([`verification/slicer-verification.json`](verification/slicer-verification.json)) confirm:
  - *OLED clamp bosses (`Ø 8.20` base -> `Ø 7.00 mm` top at `Z = 6.60 mm`):* `2.18 mm` radial geometric wall at `Z = 5.80 mm` (`1.90 mm` at chamfer rim) -> **`5` concentric extruded rings** (`2` outer walls + `2` inner walls + `1` gap-fill ring; `100%` solid wall).
  - *Mux standoff posts (`Ø 6.80` base -> `Ø 5.40 mm` top at `Z = 6.00 mm`, narrowed for `JST-SH` socket clearance):* `1.40 mm` radial geometric wall at `Z = 5.40 mm` (`1.10 mm` at chamfer rim) -> **`3` concentric extruded rings** (`2` outer walls + `1` gap-fill ring; `100%` solid wall, fewer loops due to narrow radial width).

---

## 2. Six-screen layout, `ch7` omission & hardware provenance

![Orthographic front and rear engineering drawing with 0.91-inch mouth bare-FR4 ledge Z-section and clamp-released +Z removal](images/03-faceplate-and-dimensions.png)

### Front-to-rear coordinate convention & `ch7` CAD-only omission

Because the exterior front face prints flat on `Z = 0` (`+Y` = top edge), turning the plate upright to face the **exterior front** mirrors `X` (`viewer_left = +X_print`, `viewer_right = -X_print`):
- **Row 1 — Upper large eyes (`1.30"` `SH1106`, `Y = +71.5 mm`):** viewer left **`ch0` (`LEFT`, `X_print = +34.0`)** · viewer right **`ch5` (`RIGHT`, `X_print = -34.0`)**.
- **Row 2 — Middle small eyes (`0.96"` `GME12864-11`, `Y = +26.0 mm`):** viewer left **`ch1` (`FOURTH`, `X_print = +28.5`)** · viewer right **`ch6` (`FIFTH`, `X_print = -28.5`)**.
- **Row 3 — Lower mouths (`0.91"` Hosyond `V1.6` / `MC091GW`, `Y = -15.0 mm`):** viewer left **`ch4` (`MOUTH1`, `X_print = +28.5`)** · viewer right **`ch2` (`MOUTH2`, `X_print = -28.5`)**.
- **Open-back rear floor map (`+Z` facing installer, `+Y` up):** non-mating floor labels read `CH5` / `CH0` (top), `CH6 CH1` (centered at `(0.0, +40.0 mm)` in open floor clearing above the small-bay bosses), `CH2` / `CH4` (mouth row), `MUX`, `XIAO`, and `X6F R1`.
- **Seven-display firmware `0.6.0` relationship (zero firmware changes):** the owner's live bench rig currently runs `7` OLEDs under [`XiaoQwiicOled` `0.6.0`](../../xiao-qwiic-oled/MOUTH-RESULT.md) (`HeptaOled`: `5` eyes `{0, 5, 7, 1, 6}` + `2` mouths `{4, 2}`). **`ch7` (`THIRD` eye) is intentionally omitted from this six-screen faceplate CAD study only** — firmware is untouched. Current `0.6.0` discovery expects all `5` eyes when mouths are active, and spare Mux port `ch7` (`J26`, `-X` top side socket) remains unobstructed on the rear deck.

### Dimensioned source facts vs. photo-estimated study envelopes (`2026-12-08`)

Full upstream URLs, dates, and SHA-256 digests are recorded in [`sources.json`](sources.json) (linked only; zero third-party datasheets or images copied into Git).

| Component | Source & date checked | Explicitly dimensioned source facts (`mm`) | Photo-estimated / assumed envelopes & unmeasured limits |
| --- | --- | --- | --- |
| **2× Lower Mouths (`ch4` MOUTH1, `ch2` MOUTH2)**<br>Hosyond `0.91"` white `128×32` `SSD1306` (`0x3C`, ASIN `B09MZ8DW4R`, board silkscreen `0.91 OLED V1.6`) | [`hardware/hosyond-oled-0.91/`](../../../hardware/hosyond-oled-0.91/README.md); Hosyond-linked [LCDWiki `SKU:MC091GX`](https://www.lcdwiki.com/0.91inch_IIC_OLED_Module_SSD1306_SKU:MC091GX), [`0.91_size.png`](https://www.lcdwiki.com/images/4/4f/0.91_size.png) (`2720bcac…`), & [`SPEC_LED091W_V1.0.pdf`](https://www.lcdwiki.com/res/MC091GX/SPEC_LED091W_V1.0.pdf) (`2019-07-24`, checked `2026-12-08`, `5b188379…`). | Printed on `0.91_size.png` / `SPEC_LED091W_V1.0.pdf`: PCB **`38.00 × 12.00`** (`0` holes); glass **`30.0 ± 0.2 × 11.5 ± 0.2 × 1.2 ± 0.1`** (`+0.20` polarizer, `+0.15` film; `5.00` from header end, `3.00` from FPC end); viewing `24.384 × 7.584`; active **`22.384 × 5.584`** (`7.10` from header end, `8.52` from FPC end, `2.43` from `SDA` top edge -> center offset `(-0.712, +0.778)`); `4-pin` `2.54` header at `1.50` from left edge (`2.19` outer Y margins); bare-panel FPC ribbon width `9.0 ± 0.2`. | **Photo-estimated (not dimensioned on drawings):** front hot-bar FPC fold reach (`~1.40 mm` past glass on `3.00 mm` right tab, modeled to `x_pcb = +17.45 mm`) and central rear SMD cluster (`x_pcb ∈ [-6.5, +5.0] mm`, `1.50 mm` height assumed, estimated visually from `0.91-OLED-2pin.jpg`).<br>**Unmeasured (`experimental`):** equivalence of owner's `0.91 OLED V1.6` PCB to `2019-07-24` `MC091GX`, PCB thickness (`1.20` assumed; **`< 1.20 mm` unsupported**), PCB XY tolerances (`±0.20` study allowance), and front stack (`2.15` inside `2.80` pocket). At sampled `81`-pose extrema (`±0.40 mm` XY across `37.8..38.2 × 11.8..12.2 mm`), digital residuals narrow to **`~0.05 mm` (glass-to-Ledge-1)** and **`~0.15 mm` (FPC-to-Ledge-2 & header-to-spine)** — **not** validated FDM fit tolerances; assemble centered first! |
| **2× Middle Small Eyes (`ch1` FOURTH, `ch6` FIFTH)**<br>GoldenMorning `GME12864-11` (`0.96"`, `128×64`, white `SSD1306`, `0x3C`) | [GME12864-11 PDF](https://robu.in/wp-content/uploads/2019/12/GME12864-11.pdf) (Ver `0`, `2014-08-20`; checked `2026-12-04`, `12da2d56…`). | PCB `27.50 ± 0.50 × 27.80 ± 0.20`, nominal printed PCB `1.20` (no `±` Z tolerance printed); max thickness `3.50` excl. pins; glass `26.70 × 19.26`; active `21.744 × 10.864` (`+2.098` Y-offset). | Added `-0.15 mm` study PCB Z allowance (`1.05 mm` min PCB -> `2.45 mm` front protrusion vs `2.80 mm` pocket = `0.35–0.50 mm` margin). Coupled `±0.50 mm` XY alignment verified across all `81` `(W, H, dx, dy)` poses. |
| **2× Upper Large Eyes (`ch0` LEFT, `ch5` RIGHT)**<br>`1.30"` `128×64` `SH1106` (`0x3C`) | Exact owner SKU/CAD **unknown** ([`hardware/qwiic-oled/README.md`](../../../hardware/qwiic-oled/README.md)). Candidate: [LCDWiki `SKU:MC130GX`](https://www.lcdwiki.com/1.3inch_IIC_OLED_Module_SKU%3AMC130GX) / `OLED130W` (`2019-08-12`). | Candidate `MC130GX`: PCB `35.40 × 33.50`; glass `34.50 × 23.00 × 1.40` (`1.85` max front stack); active `29.42 × 14.70` (`+2.05` Y-offset). | **Experimental (`measure-before-use`):** `35.40 × 33.50 × 1.20 mm` outline is unverified on owner's physical boards. Coupled `±0.50 mm` XY alignment verified on candidate; qualify actual module before tightening `CLG1`. |
| **I2C Multiplexer**<br>SparkFun Qwiic Mux `BOB-16784` (`TCA9548A`, `0x70`) | Mirrored [`hardware/qwiic-oled/source/Qwiic_Mux.brd`](../../../hardware/qwiic-oled/source/Qwiic_Mux.brd) (`@9548c6af`) + [`Qwiic_Mux_Dimensions.pdf`](https://cdn.sparkfun.com/assets/5/4/1/3/9/Qwiic_Mux_Dimensions.pdf). | PCB `35.56 × 54.61 × 1.60`; `4× Ø 3.302` holes at `30.48 × 49.53` pitch; `8` side + `2` end `JST-SH` sockets (`x ∈ [-3.0, +3.0], y ∈ [-4.60, -0.35]` in EAGLE local `R0`). | **9 usable Qwiic ports in-place:** `6` active display ports (`ch0, ch1, ch2` on `+X`; `ch4, ch5, ch6` on `-X`), `2` accessible spare side ports (`ch3`, `ch7`), + **`1` upper `MAIN` `J3`** (`13.96 mm` central `+Y` aisle). **Lower `MAIN` `J2` is blocked by the `-99.20 mm` bottom rim.** Component Z heights and `14.5 mm` mouth-originating corridors are study assumptions. Orient `MW1` flags outward (`±X`; `270°` blocked by `J10`/`J23`). |
| **Microcontroller**<br>Seeed Studio XIAO ESP32-S3 (`113991114`) | Community [Printables model `1344060`](https://www.printables.com/model/1344060-3d-model-for-seeed-studio-xiao-esp32-s3/files) mirrored at [`hardware/xiao/source/xiao-esp32s3-base-v3.step`](../../../hardware/xiao/source/xiao-esp32s3-base-v3.step) (`CC BY-SA 4.0`, `15032919…`). | Reference STEP (`38` solids): PCB `20.955 × 17.780 × 1.250`; USB-C `7.30 × 8.94 × 3.21` (`1.527` overhang). | Third-party reference CAD (not Seeed-certified or owner-measured). Verified `0.000000 mm³` penetration across PCB substrate (`69.50 mm²` rail support, `16.60 mm²` flat `CXO1` bearing) and all `37` component solids. Inspect user-soldered pins/wires before clamping. |

---

## 3. Coupled adjustability, discrete Z stacks & BOM

### Coupled XY constraints & bare-FR-4 mouth clamping

1. **Eye bays (`ch0/ch5` Large `CLG1`, `ch1/ch6` Small `CSM1`):** support the PCB at its `4` bare corners (`Z = 4.20 mm`, `2.80 mm` front pocket), checked across coupled `dx, dy ∈ [-0.50, +0.50] mm`.
2. **Mouth bays (`ch4/ch2` `0.91"` `CMN1`):** because `11.50 mm`-tall glass spans nearly the full `12.00 mm` height in the middle of a `38.00 × 12.00 mm` strip, each mouth bay seats and clamps **only on two bare-FR-4 zones**:
   - **Ledge 1 (`-X` header silkscreen bridge, `1.10 mm` wide at `Z = 4.20 mm`, `x_bay ∈ [-15.04, -13.94] mm`):** sits between the front `4-pin` header solder pads and the `30.0 mm` glass edge, leaving a `2.80 mm`-deep front pin trench and a `12.0 mm` unobstructed `-X` rear header/plug corridor.
   - **Ledge 2 (`+X` outer bare-FR-4 tip shelf, `2.19 mm` wide at `Z = 4.20 mm`, `x_bay ∈ [+18.71, +20.90] mm`):** supports the outer `~1.0 mm` bare PCB tip outside the modeled front hot-bar FPC fold (`x_pcb <= +17.45 mm`) and glass (`x_pcb <= +16.20 mm`).
   - **Two `180°`-symmetric `CMN1` clamps (`0.92 × 7.70 mm` contact foot)** mount on `+Y` and `-Y` M3 bosses above/below the strip, bearing geometrically over Ledge 1 and Ledge 2 across the `y_pcb = 0` centerline while offsetting their `5.60 × 4.20 mm` spines inboard clear of the `4-pin` header shroud. *(Positive 2D contact area and zero boolean overlap verify geometric alignment only, not clamping force, torque, or retention strength; start assembly centered at `dx = dy = 0`.)*

### Discrete Z-adjustment stacks (`boss_shim - seat_shim = t_pcb - 1.20 mm`)

Checked at **centered nominal poses (`dx = 0, dy = 0`, nominal PCB outline)** for `0.0000 mm³` collision and positive finite 2D load-bearing area across every interface (combined XY-shifted + shimmed poses are not jointly verified):

| Stack ID | Supported bays | Supported PCB `t_pcb` | Front-seat shims | Clamp-boss shims (`2`/bay) | Effective front pocket | `M3 × 8 mm` thread bite | Screw tip `Z` (`blind floor = 1.60 mm`) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **`Z1`** *(default)* | **All `6` bays** (`1.30"`, `0.96"`, `0.91"`) | **`1.20 mm`** | None (`0.00 mm`) | None (`0.00 mm`) | **`2.80 mm`** | `3.80 mm` | `Z = 2.80 mm` (`1.20 mm` clear) |
| **`Z1+`** *(extra front depth)* | **Eye bays only** (`1.30"`, `0.96"`) | **`1.20 mm`** | `4× S04` (`0.40 mm`) | `2× S04` (`0.40 mm`) | **`3.20 mm`** | `3.40 mm` | `Z = 3.20 mm` (`1.60 mm` clear) |
| **`Z2`** | **All `6` bays** (`1.30"`, `0.96"`, `0.91"`) | **`1.60 mm`** | None (`0.00 mm`) | `2× S04` (`0.40 mm`) | **`2.80 mm`** | `3.40 mm` | `Z = 3.20 mm` (`1.60 mm` clear) |
| **`Z2+`** *(extra front depth)* | **Eye bays only** (`1.30"`, `0.96"`) | **`1.60 mm`** | `4× S04` (`0.40 mm`) | `2× S08` (`0.80 mm`) | **`3.20 mm`** | `3.00 mm` | `Z = 3.60 mm` (`2.00 mm` clear) |
| **`Z3`** | **All `6` bays** (`1.30"`, `0.96"`, `0.91"`) | **`2.00 mm`** | None (`0.00 mm`) | `2× S08` (`0.80 mm`) | **`2.80 mm`** | `3.00 mm` | `Z = 3.60 mm` (`2.00 mm` clear) |

- **Mouth `< 1.20 mm` exclusion & front-ledge rule:** Never place `7.3 mm`-wide `S04`/`S08` blades on the narrow `0.91"` mouth front ledges (`1.10 / 2.19 mm` wide). Because mouth bays use **boss shims only** (`boss_shim = t_pcb - 1.20 mm`), **mouth boards thinner than `1.20 mm` are NOT supported by the current mount — do not tighten `CMN1` across a gap** (thinner mouth PCBs require a revised jaw drop or separately qualified narrow seat support). For mouth boards `>= 1.20 mm`, only centered `1.20 / 1.60 / 2.00 mm` stacks are digitally checked; other `>= 1.20 mm` thicknesses require exporting `part="shim_custom"` (`-D custom_shim_t=<t_pcb - 1.20>`) as a boss shim and performing a custom fit check.
- **Eye-bay intermediate PCB thicknesses (`1.00 .. 2.20 mm`):** Corner-pad `1.30"` and `0.96"` eye bays can use `part="shim_custom"` (`-D custom_shim_t=<mm>`) in matched corner-seat + boss pairs satisfying `boss_shim - seat_shim = t_pcb - 1.20 mm`, subject to per-board dry-fit verification.
- **Checked shim-handle directions (keep `S04`/`S08` upright as printed, viewed from open back, `+Y` up):**
  - *Eye boss shims:* `+Y` on `-X` boss, `-Y` on `+X` boss.
  - *Mouth boss shims:* **outboard `±X`** (`-X` `180°` on `+Y/-X` Boss A; `+X` `0°` on `-Y/+X` Boss B).
  - *Eye corner-seat shims (`Z1+`/`Z2+` only):* `TL` `+Y`, `TR` & `BR` `+X`, `BL` `-X`.

### Exact bill of materials (BOM)

| Item | Optional tri-bay coupon (`C6N R1`) | Full six-screen faceplate (`X6F R1`) | Supplied on `six-screen-clamps-and-shims-plate.3mf` | Notes & installation rules |
| --- | --- | --- | --- | --- |
| Printed base | `1× fit_coupon_six_screen.stl` (`C6N R1`) | `1× xiao_six_screen_faceplate.stl` (`X6F R1`) | *(Separate Plate 1)* | Flat on `Z = 0`; PLA (`0.20 mm`, `4` walls, `0` supports) |
| Large `1.30"` clamps (`CLG1`) | `2×` | **`4×`** (`2`/bay × `2` bays) | **`5×`** (`+1` spare) | Flip upside-down from print pose; `0°` on `-X` boss, `180°` on `+X` boss |
| Small `0.96"` clamps (`CSM1`) | `2×` | **`4×`** (`2`/bay × `2` bays) | **`5×`** (`+1` spare) | Flip upside-down from print pose; `0°` on `-X` boss, `180°` on `+X` boss |
| Mouth `0.91"` clamps (`CMN1`) | `2×` | **`4×`** (`2`/bay × `2` bays) | **`5×`** (`+1` spare) | Flip upside-down from print pose; `0°` on `+Y/-X` Boss A, `180°` on `-Y/+X` Boss B |
| XIAO bare-end clamp (`CXO1`) | — | **`1×`** | **`2×`** (`+1` spare) | Flip upside-down from print pose (`Z = 7.45 mm` flat face down); inspect wiring first |
| **Mux `2.60 mm` spacers (`MW1`)** | `1×` (test) | **`4×` REQUIRED** | **`5×`** (`+1` spare) | Flip upside-down (collar down against Mux PCB; **flags outward `±X`, `270°` blocked**). **Never omit `MW1` with `M3 × 8 mm`!** |
| Forked Z-shims (`S04`, `S08`) | `4× S04`, `3× S08` | Stack-dependent (`0` for `Z1`) | **`12× S04`**, **`6× S08`** | Do **not** flip (`S04`/`S08` code faces `+Z` up); covers `Z2` across all `6` bays |
| **Machine screws (single SKU)** | **`6× M3 × 8 mm`** (`+1` test boss) | **`17× M3 × 8 mm`** (`12` OLED + `4` Mux + `1` XIAO) | *(User hardware)* | Pan or button head; **shank length `7.5–8.0 mm` (`<= 8.0 mm` max)** |
| Cable ties (strain relief) | `1×` (`2.5 mm` wide) | `6–9×` (`2.5 mm` wide nylon zip-ties) | *(User hardware)* | Thread through `9×` `45°` rear tie-down arches |

---

## 4. Blind-floor stop rules, clamp orientation & removal

### Blind-floor screw depth & torque stop conditions (read before driving screws)

Every M3 pilot bore (`Ø 2.82 mm`) terminates above a **`1.60 mm` solid PLA front floor (`Z = 0.00 .. 1.60 mm`)**, which will **not** stop an over-long, un-spaced, or over-torqued metal screw from dimpling or piercing the exterior face:
1. **Measure screw shank length (`<= 8.0 mm` under head)** with calipers first. Never substitute `M3 × 10 mm` or `M3 × 12 mm`.
2. **Never drive an `M3 × 8 mm` screw into a `Z = 6.00 mm` Mux post without both the `1.60 mm` Mux PCB AND the `2.60 mm` `MW1` spacer (`10.20 mm` stack -> tip at `Z = 2.20 mm`).** Omitting `MW1` drives the tip to `Z = -0.40 mm` straight through the `Z = 0` front face. Likewise, never bottom an `M3 × 8 mm` screw into an unloaded boss without its `4.20 mm` OLED clamp or `3.80 mm` `CXO1` clamp.
3. **Finger-snug stop rule:** Pre-tap unloaded bosses **at most `3.5` turns (`~1.75 mm`)** and back out. During assembly, turn with a two-finger grip and **stop immediately when the screw head lightly seats** against the clamp or `MW1` flange.

### Print-bed (`Z_print = 0`) -> installed part flip & rotation guide

All clamps and `MW1` spacers print **upside-down on the bed (`Z_print = 0` = top screw-head face)** so they slice with **zero supports**. Before installing onto the open-back faceplate (`+Z` facing you, `+Y` top edge up), orient each part explicitly as verified in [`source/build_and_verify.py`](source/build_and_verify.py):

| Part ID | As printed on bed (`Z_print = 0` down) | Step 1: Flip? | Step 2: In-plane rotation (`rot_z`, viewed from open back `+Z`) | Verified bearing check |
| --- | --- | --- | --- | --- |
| **`CLG1` / `CSM1`** | Flat screw face on bed; `2` stepped corner jaws & `CLG1`/`CSM1` spine code face **UP** | **YES — flip upside-down (`180°` about X)** so stepped jaws point **DOWN (`-Z`)** | **`0°`** on bay's **`-X` (left) boss** (`jaws point +X inward`); **`180°`** on bay's **`+X` (right) boss** (`jaws point -X inward`) | Flat ear (`4.20 mm` thick) seats on boss/shim; `2` stepped jaws contact bare PCB corners (`CLG1`/`CSM1` code faces `-Z` outside PCB) |
| **`CMN1`** | Flat screw face on bed; `0.92 × 7.70 mm` stepped foot & `CMN1` spine code face **UP** | **YES — flip upside-down (`180°` about X)** so stepped foot points **DOWN (`-Z`)** | **`0°`** on **Boss A (`-X` header end, `+Y` upper boss)**: foot reaches `-Y` over Ledge 1, spine sits `+X` inboard away from header;<br>**`180°`** on **Boss B (`+X` FPC end, `-Y` lower boss)**: foot reaches `+Y` over Ledge 2, spine sits `-X` inboard | Narrow `0.92 × 7.70 mm` foot presses directly above Ledge 1 / Ledge 2; `5.60 mm` spine hovers `1.20 mm` above rear FR-4 |
| **`CXO1`** | Flat screw face on bed; `Z_print = 3.80 mm` plateau & `CXO1` stepped tail face **UP** | **YES — flip upside-down (`180°` about X)** so `3.80 mm` flat plateau faces **DOWN (`-Z`)** | **`0°`** on XIAO boss `(-55.15, -68.50)`: short jaw reaches **`-X`** onto XIAO bare rear FR-4; stepped `CXO1` tail projects **`+X` outboard** | Coplanar `Z = 7.45 mm` boss top and XIAO rear FR-4 meet flat `CXO1` plateau (`16.60 mm²` PCB bearing) |
| **`MW1`** | Flat screw face on bed; cylindrical collar (`Z_print = 2.60 mm`) & `MW1` flag face **UP** | **YES — flip upside-down (`180°` about X)** so cylindrical collar points **DOWN (`-Z`)** | Point side flag **outward `±X`** (`180°` / `-X` on left Mux holes, `0°` / `+X` on right Mux holes; **never `270°` `-Y`**) | Collar rests directly on Mux PCB; `1.00 mm` side flag sits `1.60 mm` above Mux PCB clearing SMDs |
| **`S04` / `S08`** | Flat underside on bed; forked blade & raised `S04`/`S08` grip tab face **UP** | **NO — keep upright as printed** (`S04`/`S08` readable from `+Z` rear) | Eye boss: `+Y` (`-X` boss) / `-Y` (`+X` boss); Mouth boss: **outboard `±X`** (`-X` on Boss A, `+X` on Boss B) | Flat forked blade sandwiches cleanly between boss top and flipped clamp ear |

### Rear assembly & clamp-released `+Z` removal

1. **Complete Section 6 dummy-card pre-flight first** with all USB/power disconnected.
2. **Load the 6 OLEDs centered (`dx = dy = 0`) into `X6F R1` (`CH5`/`CH0` top, `CH6`/`CH1` middle, `CH2`/`CH4` lower mouths):**
   - Orient `CH4` and `CH2` mouth modules with their `4-pin` headers on the `-X` (header-trench) end (`SDA` toward `+Y` top, `GND` toward `-Y` bottom — verify printed board silkscreen per [`hardware/hosyond-oled-0.91/README.md`](../../../hardware/hosyond-oled-0.91/README.md)).
   - Flip and place `CLG1`, `CSM1`, and `CMN1` clamps (plus selected `S04`/`S08` boss shims), check centered active-area framing inside the front windows before using small alignment adjustments, and lightly finger-snug the `12× M3 × 8 mm` screws.
3. **Mount SparkFun `BOB-16784` Mux & Seeed `XIAO ESP32-S3`:**
   - Seat the Mux (`180°` XY so upper `MAIN` `J3` faces `+Y`), flip **`4× MW1` spacers collar-down with flags pointing outward `±X`**, and install `4× M3 × 8 mm` screws.
   - Slide the XIAO `USB-C` shell into the `-X` perimeter U-port against the shoulder stops, verify user wiring clears the flipped `CXO1` rear-FR-4 foot, and lightly finger-snug `1× M3 × 8 mm` screw.
   - Connect `MAIN` `J3` to XIAO and the `6` display leads (`ch0, ch1, ch2` on `+X`; `ch4, ch5, ch6` on `-X`; leave `J2` unused), securing slack softly to the `45°` arches without sharp bends.
4. **Removal procedure (sliding clamps outward is NOT enough — remove BOTH clamps):** `CLG1`, `CSM1`, and `CMN1` jaws retain positive PCB overlap even at maximum outward slot travel (`54.4 / 65.1 / 192.4 mm³` vertical sweep overlap). To remove any OLED, **disconnect/free its header cable, fully unthread both `M3 × 8 mm` screws, lift off BOTH clamps completely, and support the PCB while lifting straight `+Z` out the open back** (`0.0000 mm³` centered PCB prism sweep obstruction verified with both clamps removed).

---

## 5. Molded part IDs & multi-layer G-code toolpath previews

Every printed part carries a raised (`0.60 mm`) non-mating `R1` code (`X6F R1`, `C6N R1`, `CMN1`, `CLG1`, `CSM1`, `CXO1`, `MW1`, `S04`, `S08`) mapped with SHA-256 digests, `0.00000000 mm³` five-eye reused-part equivalence, and 3D perimeter moat + overhead separation checks (`>= 1.00 mm` floor moat; negative regression rejects the old `(0, +26 mm)` `CH6 CH1` boss merge) in [`verification/part-ids.json`](verification/part-ids.json) and [`verification/geometry-verification.json`](verification/geometry-verification.json).

All toolpath preview sheets below are rendered directly from the **saved** `print/u1-sliced/*.gcode.3mf` G-code extrusion centerlines (`Generic PLA @U1 0.4 nozzle`, `0.20 mm` layers — never CAD renders relabeled as slicer views):

1. **Full faceplate multi-layer G-code sheet — [`verification/u1-layer-preview-faceplate.png`](verification/u1-layer-preview-faceplate.png):**
   - `Z = 0.20 mm` (Layer 1): proves continuous bed contact, unbroken exterior skin (zero front lettering), `6` open window bevels, and solid blind-floor base.
   - `Z = 1.60 mm` (Layer 8): proves all `17` functional + `4` rig M3 boss blind floors remain sealed solid at `1.60 mm` while `2.80 mm` display pockets open.
   - `Z = 2.40 mm` (Layer 12): proves all `Ø 2.82 mm` M3 pilot bores open above `1.60 mm` and all floor codes (`CH5, CH0, CH6 CH1` at `(0, +40)`, `CH2, CH4, XIAO, MUX, X6F R1`) slice cleanly with `>= 1.15 mm` G-code moat isolation.
   - `Z = 4.20 mm` (Layer 21): proves `4`-corner eye seats and `1.10 mm` / `2.19 mm` mouth bare-FR-4 ledges receive solid extrusion while glass/FPC pockets and header trenches stay `100%` open.
   - `Z = 6.00 & 6.60 mm` (Layers 30 & 33) and `Z = 16.00 mm` (Layer 80): prove flat Mux/OLED boss tops, open `-X` `USB-C` U-port, and open rear Qwiic rim notches.
2. **High-zoom mouth ledges, `CMN1` foot, `CH6 CH1` & boss wall loops — [`verification/u1-layer-preview-closeup-mouth-and-labels.png`](verification/u1-layer-preview-closeup-mouth-and-labels.png):**
   - Overlays nominal CAD PCB/glass/header/photo-estimated FPC keepout boxes onto Layer 21 (`Z = 4.20 mm`) mouth G-code, zooms `CMN1` (`Z = 4.00 / 4.60 / 5.40 mm` `0.92 × 7.70 mm` stepped foot), zooms relocated `CH6 CH1` (`> 5.9 mm` clear of `CH1` boss flare), and compares actual concentric nozzle rings on OLED bosses (`5` rings) vs Mux standoffs (`3` rings).
3. **40-piece hardware plate G-code sheet — [`verification/u1-layer-preview-hardware.png`](verification/u1-layer-preview-hardware.png):**
   - Verifies Layer 1 bed layout (`>= 4.8 mm` spacing, `0` brim/support), `S04` (`0.40 mm` Layer 2) & `S08` (`0.80 mm` Layer 4) thin forked shim blades with open M3 slots, `MW1` (`Z = 1.40 mm`), `CXO1` (`Z = 2.60 & 3.80 mm`), and `CLG1`/`CSM1`/`CMN1` top contact jaws/feet (`Z = 4.60 & 5.40 mm`).
4. **Per-character raised-layer glyph sheet — [`verification/glyph-toolpaths-snapmaker_u1.png`](verification/glyph-toolpaths-snapmaker_u1.png)** & [`verification/text-legibility-and-toolpaths.json`](verification/text-legibility-and-toolpaths.json).

*What G-code toolpath checks prove vs. physical limits:* Saved G-code centerlines prove slicer feature survival, open cutouts/bores, temperature commands (`220 °C` / `65 °C`), zero support/brim generation, and unmerged label toolpaths at `0.40 mm` nozzle resolution. They do **not** establish PLA shrinkage, elephant-foot corner swell, self-tapping screw torque, or fit against unmeasured `0.91 OLED V1.6` / `1.30"` boards.

---

## 6. Insulated-dummy pre-flight & manual fit checklist

Because physical printing and live module dimensions on the owner's `0.91 OLED V1.6` mouths and unknown `1.30"` `SH1106` boards are **Not tested**, complete Phase A **without any live electronics** before Phase B:

### Phase A — Print inspection & insulated-dummy pre-flight (no electronics!)

- [ ] **1. Bed flatness & molded IDs:** Confirm the `Z = 0` exterior face is flat, window bevels and `1.10 mm` mouth Ledge 1 bridges are free of stringing/burrs, and `X6F R1`, `CH6 CH1`, `CMN1`, `CLG1`, `CSM1`, `CXO1`, `MW1`, `S04`, `S08` are legible with zero bumps on mating faces.
- [ ] **2. Screw-shank & isolated thread test:** Verify `M3 × 8 mm` screw shanks measure `<= 8.0 mm` with calipers. Test self-threading on a spare rig boss (`<= 3.5` turns) or `C6N R1` test boss and verify smooth `MW1` / clamp slot slip fit; inspect the `Z = 0` front face for zero witness marks.
- [ ] **3. Cut insulated dummy cards (`1.2 mm` cardstock / styrene — zero glass risk):**
  - Cut a **`38.0 × 12.0 × 1.2 mm`** mouth dummy card marking the `30.0 × 11.5 mm` glass zone (`5.0 mm` from left, `3.0 mm` from right), `4-pin` header zone (`0..2.8 mm` left), and front FPC zone (`35.0..36.45 mm` from left).
  - Cut a **`35.4 × 33.5 × 1.2 mm`** large-eye dummy card marking its `34.5 × 23.0 mm` glass zone.
  - Seat both dummy cards **centered** in `X6F R1` and clamp with flipped `CMN1` and `CLG1`. Verify visually from front and back that plastic seats and clamp feet contact **only** the bare perimeter outside every marked glass, header, and FPC rectangle, and slide a `0.10 mm` paper strip freely inside the `2.80 mm` front pocket.

### Phase B — Unpowered caliper check & live board dry-fit

- [ ] **4. Caliper gate on unpowered modules (USB unplugged):** Measure actual `PCB W × H × T`, glass position, front stack height, front FPC fold reach, and rear SMD/header positions on one `0.91 OLED V1.6` mouth, one `1.30"` `SH1106`, and one `0.96"` `GME12864-11`. **Stop and update [`cad/xiao_six_screen_faceplate.scad`](cad/xiao_six_screen_faceplate.scad) before clamping if any mouth PCB measures `< 1.20 mm` thick, if any glass/FPC/solder joint encroaches on the `Z = 4.20 mm` seats, or if front protrusion exceeds `2.50 mm` without eye-bay seat shims.**
- [ ] **5. Discrete centered Z-stack match:** Select `Z1` (`1.20 mm`), `Z2` (`1.60 mm` w/ `2× S04` boss shims), `Z3` (`2.00 mm` w/ `2× S08` boss shims), or export `part="shim_custom"` (`>= 1.20 mm` on mouths) so flipped clamps sit flat without spanning an unsupported gap.
- [ ] **6. Mux `MW1`, XIAO `USB-C` & gentle cable bend check:** Confirm all `4× MW1` spacers are installed collar-down on the Mux (`flags outward ±X`), `USB-C` seats cleanly through the `-X` U-port, and all Qwiic/DuPont leads route without strain on glass or FPC tails before connecting USB power.

---

## 7. Reproduce CAD, slicing, renders & manifests

From the repository root (offline, zero hardware or printer connection):

```sh
# 1. Export all 9 flat Z=0 STLs and run 3D manifold, label-moat, bearing, STEP, EAGLE & removal checks
uv run --offline --no-project --with trimesh --with manifold3d --with scipy --with numpy \
  python3 projects/3d-printed-designs/xiao-six-screen-faceplate/source/build_and_verify.py

# 2. Build portable .3mf plates, slice with Generic PLA @U1 0.4 nozzle, save & read-back verify
#    print/u1-sliced/*.gcode.3mf, and render multi-layer & glyph G-code preview sheets
uv run --offline --no-project --with trimesh --with numpy --with pillow \
  python3 projects/3d-printed-designs/xiao-six-screen-faceplate/source/slice_verify.py

# 3. Render all 4 annotated headless Blender + Pillow inspection sheets
uv run --offline --no-project --with pillow \
  python3 projects/3d-printed-designs/xiao-six-screen-faceplate/source/render_previews.py --stage final

# 4. Regenerate verification/sha256.json and run cross-manifest hash, MD5 & privacy verification
python3 projects/3d-printed-designs/xiao-six-screen-faceplate/source/update_manifests.py
python3 projects/3d-printed-designs/xiao-six-screen-faceplate/source/update_manifests.py --check
```

License: [CC BY-SA 4.0](licenses/CC-BY-SA-4.0.txt) · [Attribution notes](licenses/ATTRIBUTION.md) · [Review closure (`verification/mechanical-review-closure.md`)](verification/mechanical-review-closure.md) · [SHA-256 manifest](verification/sha256.json)

[Independent review and resolved findings](verification/REVIEW.md).
