# XIAO Six-Screen One-Piece Faceplate (`X6F R2`) — zero screws, zero loose clamps

[3D printed designs](../../README.md) · [Visual development history](../../DEVELOPMENT.md) · [XIAO eyes and mouths (`0.6.0`)](../../../xiao-qwiic-oled/README.md) · [Superseded multi-piece `R1`](../README.md) · [Orange Face concept reference](../../orange-face/README.md) · [Review closure](verification/REVIEW-CLOSURE.md) · [Provenance (`sources.json`)](sources.json) · [Attribution & license](licenses/ATTRIBUTION.md)

**One single printed part** holds all **eight electronics boards** from the open back — **zero screws, zero loose clamps, zero spacers, zero shims, and no separate hardware plate**:
- **Row 1 (`ch0` LEFT, `ch5` RIGHT):** `2 × 1.30"` `128×64` `SH1106` I2C OLED eyes (`0x3C`)
- **Row 2 (`ch1` FOURTH, `ch6` FIFTH):** `2 × 0.96"` [`GME12864-11`](https://robu.in/wp-content/uploads/2019/12/GME12864-11.pdf) `128×64` `SSD1306` I2C OLED eyes (`0x3C`)
- **Row 3 (`ch4` MOUTH1, `ch2` MOUTH2):** `2 × 0.91"` [Hosyond `0.91 OLED V1.6`](https://www.amazon.com/dp/B09MZ8DW4R) / [`MC091GX`](https://www.lcdwiki.com/0.91inch_IIC_OLED_Module_SSD1306_SKU:MC091GX) `128×32` `SSD1306` I2C OLED mouths (`0x3C`)
- **Lower bay (`MUX` + `XIAO`):** `1 ×` SparkFun [`BOB-16784`](https://cdn.sparkfun.com/assets/5/4/1/3/9/Qwiic_Mux_Dimensions.pdf) `TCA9548A` 8-channel Qwiic Mux (`9` usable ports via upper `MAIN J3`) + `1 ×` Seeed Studio `XIAO ESP32-S3` with side `USB-C` access (`ch7` third eye is omitted in faceplate CAD only; firmware is unmodified)

**Digital CAD, Single-Shell Manifold, Rigid-Body Drift/Strain & Snapmaker U1 `Generic PLA` Slicing PASS (`R2`) · Physical print, bridge under-gap freedom, snap holding force, creep, fatigue & live board fit: Not tested**

[Print this one file](#1-print-one-object-zero-loose-pieces) · [Mechanism & strain screening](#2-single-piece-planar-xy-spring-architecture--strain-screening) · [Board fit windows & provenance](#3-declared-board-fit-windows--provenance) · [Install & remove boards](#4-board-installation--removal-including-xiao-staged-tilt) · [Saved U1 G-code layer inspections](#5-saved-u1-g-code-layer-spring-bridge--glyph-inspections) · [Dummy-card pre-flight checklist](#6-post-print--insulated-dummy-card-checklist-before-any-electronics) · [Reproduce pipeline](#7-reproduce-cad-verification-slicing--renders)

<table>
<tr>
<td width="50%" valign="top">

**Front — unbroken smooth `Z = 0` exterior**

![Unbroken flat exterior front view of XIAO Six-Screen One-Piece R2 showing 2 large SH1106 windows, 2 small GME12864-11 windows, and 2 lower 0.91-inch 128x32 mouth windows](images/01-front-exterior.png)

</td>
<td width="50%" valign="top">

**Back — all 8 boards retained by integral planar springs**

![Open-back rear assembly of XIAO Six-Screen One-Piece R2 holding 6 OLEDs, SparkFun Qwiic Mux on 4 tapered pins, and Seeed XIAO ESP32-S3 with zero screws or loose clamps](images/02-rear-assembled-onepiece.png)

</td>
</tr>
</table>

*Headless Blender renders of the exported [`print/xiao_six_screen_onepiece.stl`](print/xiao_six_screen_onepiece.stl) mesh driven from [`cad/parameters.json`](cad/parameters.json) — not photographs of a physical print. Orange PLA color, eye/mouth pixel expressions, and dark Qwiic cable tubes are illustrative (no whole-harness collision check is claimed); only the `14.5 mm` Mux socket-mouth corridors (`9` usable ports), `12.0 mm` mouth header approach corridors, and side `USB-C` U-channel are boolean-checked.*

---

## 1. Print: one object, zero loose pieces

Print **flat exterior face down on `Z = 0`, open back facing upward**, as oriented in all three files below. Do not add supports (automatic supports inside the `1.00 mm` under-beam air trenches would fuse the planar springs rigid), and do not scale the part to alter board fit. Nothing has been sent to a printer.

| Artifact | Download / path | Contents & when to use |
| --- | --- | --- |
| **Snapmaker U1 ready-to-print sliced package (`Generic PLA`)** | [`print/u1-sliced/xiao-six-screen-onepiece-u1-generic-pla.gcode.3mf`](print/u1-sliced/xiao-six-screen-onepiece-u1-generic-pla.gcode.3mf) · [Manifest](print/u1-sliced/u1-sliced-manifest.json) | **1 object** · native `Snapmaker_Orca-01.10.01.50` `.gcode.3mf` (`Metadata/plate_1.gcode` + verified MD5 + config) for **`Snapmaker U1 (0.4 nozzle)`** + stock **`Generic PLA @U1 0.4 nozzle`** on **`Textured PEI Plate`** (`220 °C` nozzle, `65 °C` bed, `12 mm³/s` max volumetric speed, `0.20 mm` layers, `4` walls, `20%` infill, **Supports OFF**, **Brim OFF**). |
| **Portable geometry-only `.3mf`** | [`print/xiao-six-screen-onepiece-plate.3mf`](print/xiao-six-screen-onepiece-plate.3mf) | **1 object** centered at `(135, 135) mm` · credential-free Open3MF (`0` embedded G-code or machine presets). Use when slicing for a calibrated filament brand, `Cool Plate` (`35 °C`), or another `>= 210 × 210 mm` printer. |
| **Single-part flat `Z = 0` STL** | [`print/xiao_six_screen_onepiece.stl`](print/xiao_six_screen_onepiece.stl) | **1 connected watertight shell** (`172.0 × 204.0 × 16.0 mm`, `112,891.9 mm³`). Molded non-mating interior floor ID **`X6F R2`** + channel map (`CH0`, `CH5`, `CH6 CH1`, `CH4`, `CH2`, `MUX`, `XIAO`). |

| Verified U1 `Generic PLA` slice metric | Read-back value from saved `.gcode.3mf` |
| --- | --- |
| Placed objects / connected shells | **`1` object / `1` shell** (`0` loose clamps, `0` shims, `0` fasteners) |
| Placed U1 bed bounds (`270 × 270 mm` bed) | **`[49.00 .. 221.00] × [33.00 .. 237.00] mm`** (`49.0 mm` X & `33.0 mm` Y bed margin per side; does not fit `180 × 180 mm` A1 mini) |
| Layers / height | **`80` layers · `16.00 mm`** (`0.20 mm` initial & subsequent layers) |
| Estimated PLA & print time | **`120.64 g` (`40.448 m`) · `3h 23m 5s`** |
| Supports / brim / raft | **`0.00 mm` support · `0.00 mm` brim/raft** |
| Profile & advisory notes | Uses stock `Generic PLA @U1 0.4 nozzle` (`220 °C` / `65 °C` `Textured PEI Plate`, `12 mm³/s` flow cap); owner's physical spool brand has not been observed or calibrated. Stock Snapmaker Orca records informational warning `1000C001` (`bed_temperature_too_high_than_filament`: `65 °C > 45 °C` PLA vitrification threshold). |

---

## 2. Single-piece planar XY spring architecture & strain screening

![Single-piece mesh, zoomed 3D perspective close-up of CH1 and CH4 planar XY bridge springs, and cross-section hold/release mechanics](images/03-onepiece-clips-and-release.png)

- **Unbroken front face + planar XY bending:** All `15` spring relief cavities start above a solid `Z_cad = 0.00..1.20 mm` exterior skin (`G-code Layers 1–6`, `Z_gcode = 0.20..1.20 mm`), keeping the `Z = 0` front face completely smooth with zero front slots. Each spring beam underside sits at `Z_cad = 2.20 mm` above a **`1.00 mm` nominal vertical CAD air gap (`Z_cad = 1.20..2.20 mm`)**, which slices as **`5` consecutive unextruded `0.20 mm` G-code layers (`Layers 7–11`, `Z_gcode = 1.40..2.20 mm`)** before the **first extruded `;TYPE:Overhang wall` bridge pass at `Layer 12` (`Z_gcode = 2.40 mm`, depositing nominal CAD slab `Z_cad = 2.20..2.40 mm`)** forms a `t = 0.86 mm` (`2`-perimeter-wall) horizontal ribbon so bending acts along continuous XY filament strands rather than across Z layer bonds.
- **Zero nominal seated deflection:** Every retaining lip underside begins at `(v = +0.02 mm, Z = z_pcb_top_max + 0.06 mm)` before sloping upward at `~45°` over the bare PCB edge (`Z >= z_pcb_top_max + 0.078 mm` everywhere inside `v <= 0`). Seated boards within the declared thickness windows impose **`0.00 mm` nominal sustained spring deflection**, reducing one driver of static PLA creep (long-term creep, inversion holding force, and cyclic fatigue remain **Not tested**).
- **Fixed-guided half-span + axial screening strain (`verification/strain-and-clearance-report.json`):** Because both ends of each bridge are anchored (`r_root = 1.20 mm` outward root fillets) and the central jaw/paddle neck (`w_mid = 1.80–2.20 mm`) constrains mid-span rotation, each half-beam acts as a fixed-guided flexure of length $L_{\text{half}} = L_{\text{eff}}/2$, where $L_{\text{eff}} = L_{\text{slot}} - 2\,r_{\text{root}} - w_{\text{mid}}$. Small-deflection outer-fiber bending strain $\varepsilon_{\text{bend}} = 12\,t\,\delta / L_{\text{eff}}^2$ and rigid-anchor finite-deflection axial membrane extension $\varepsilon_{\text{axial}} = 2.4\,(\delta / L_{\text{eff}})^2$ are evaluated up to $\delta_{\text{worst}} = \max(\delta_{\text{trajectory}},\, \text{lip\_ext} + 0.08\text{ mm at } g_{\text{wall}} = 0.000\text{ mm})$ (full drift-to-wall release plus insertion/removal trajectory demand; `0.84 mm` solid outer walls act as physical over-travel backstops):

| Latch family (`count`) | Slot span / $L_{\text{eff}}$ (`mm`) | Ribbon $t$ (`mm`) | Lip / worst $\delta_{\text{worst}}$ (`mm`) | Nominal centered release (`bend + axial = total`) | Worst drift (`g=0`) / trajectory total (`<= 1.00%` target) | Hard `0.84 mm` backstop total |
| --- | --- | --- | --- | --- | --- | --- |
| **Large `1.30"` eyes (`4×`)** | `34.60` / `30.00` | `0.86` | `0.62` / `0.700` | `0.671% + 0.091% =` **`0.762%`** | `0.803% + 0.131% =` **`0.933%`** | **`1.151%`** |
| **Small `0.96"` eyes (`4×`)** | `35.60` / `31.00` | `0.86` | `0.66` / `0.740` | `0.655% + 0.093% =` **`0.748%`** | `0.795% + 0.137% =` **`0.931%`** | **`1.078%`** |
| **Mouth `0.91"` OLEDs (`4×`)** | `34.20` / `30.00` | `0.86` | `0.60` / `0.680` | `0.642% + 0.084% =` **`0.726%`** | `0.780% + 0.123% =` **`0.903%`** | **`1.151%`** |
| **Qwiic Mux `BOB-16784` (`2×`)** | `34.40` / `29.80` | `0.86` | `0.58` / `0.660` | `0.633% + 0.080% =` **`0.714%`** | `0.767% + 0.118% =` **`0.885%`** | **`1.167%`** |
| **XIAO `ESP32-S3` rear (`1×`)** | `34.40` / `29.80` | `0.86` | `0.60` / `0.680` (`0.660` traj) | `0.540% + 0.058% =` **`0.599%`** | **`0.885%` traj / `0.915%` (`g=0`)** | **`1.167%`** |

*Analytical beam screening estimates only (`1.00%` is a project screening assumption, not a certified universal PLA limit, nonlinear FEA, or physical test); local root notch concentration, print anisotropy, and cyclic wear are excluded.*

---

## 3. Declared board fit windows & provenance

Because `R2` eliminates loose shims and slotted screw clamps, board compatibility is bounded to the explicit unstressed windows verified across combined rigid-body translation `(dx, dy)` and yaw rotation in [`verification/strain-and-clearance-report.json`](verification/strain-and-clearance-report.json). Widened central glass pockets ensure **bare PCB edges reach rigid PCB stops before glass, FPC folds, or header solder joints can contact plastic**:

| Board (`qty`) | Bays & channel IDs | Provenance status | Verified R2 PCB XY window (`mm`) | Verified R2 PCB thickness (`mm`) | Front seat & retention summary |
| --- | --- | --- | --- | --- | --- |
| **`1.30"` `SH1106` `128×64` (`2×`)** | `ch0` (`+34.0, +71.5`), `ch5` (`-34.0, +71.5`) | Candidate [`MC130GX`](https://www.lcdwiki.com/1.3inch_IIC_OLED_Module_SKU%3AMC130GX); **owner SKU unmeasured (experimental)** | `35.20..35.60 × 33.35..33.65` | `1.15 .. 1.38` | `4` bare-corner seats (`Z = 4.20 mm`, `2.80 mm` front pocket) + `2` diagonal `34.6 mm` XY springs (`TL` / `BR`). Measure board before inserting. |
| **`0.96"` `GME12864-11` (`2×`)** | `ch1` (`+28.5, +26.5`), `ch6` (`-28.5, +26.5`) | Verified [datasheet](https://robu.in/wp-content/uploads/2019/12/GME12864-11.pdf) XY; thickness window is added study allowance | `27.00..28.00 × 27.60..28.00` (full datasheet XY) | `1.05 .. 1.38` | `4` bare-corner seats (`pad_y_in = 10.35 mm` -> `+0.72 mm` Y glass margin; widened `Z < 4.20` X pocket) + `2` diagonal `35.6 mm` XY springs. |
| **`0.91"` Hosyond `V1.6` / `MC091GX` (`2×`)** | `ch4` (`+29.0, -12.5`), `ch2` (`-29.0, -12.5`) | Vendor [`0.91_size.png`](https://www.lcdwiki.com/images/4/4f/0.91_size.png) & [`LED091W`](https://www.lcdwiki.com/res/MC091GX/SPEC_LED091W_V1.0.pdf); **FPC/SMDs photo-estimated; owner `V1.6` unmeasured (experimental)** | `37.85..38.15 × 11.85..12.15` | `1.15 .. 1.38` *(boards `< 1.15` or `> 1.38 mm` excluded)* | `1.10 mm` bare-FR-4 Ledge 1 (`[-15.25..-14.15]`) & `2.19 mm` Ledge 2 (`>= +18.72`), widened `13.60 mm` central Y glass pocket (`>= +0.61 mm` Y glass margin), `12 mm` `-X` plug corridor + `2` `34.2 mm` XY springs (`0.92`/`1.05 mm` jaws). |
| **SparkFun Qwiic Mux `BOB-16784` (`1×`)** | `MUX` (`0.0, -65.4`, `R180`) | Verified [`Qwiic_Mux.brd`](../../../../hardware/qwiic-oled/source/Qwiic_Mux.brd) (`CC BY-SA 4.0`) | `35.40..35.72 × 54.46..54.76` | `1.50 .. 1.72` | `4` corner posts (`Z = 5.40 mm`) with tapered `Ø 2.92 -> 2.30 mm` pins (`<= 0.191 mm` radial play in `Ø 3.302 mm` holes) + `2` `34.4 mm` XY springs (`Z <= 6.75 mm` anchor clears `Z >= 7.05 mm` upper `MAIN J3`; lower `MAIN J2` blocked by bottom rim). |
| **Seeed `XIAO ESP32-S3` (`1×`)** | `XIAO` (`-82.85..-61.68, -70.0`) | Third-party Printables [`xiao-esp32s3-base-v3.step`](../../../../hardware/xiao/source/xiao-esp32s3-base-v3.step) (`38` solids; **owner board unmeasured**) | `20.85..21.05 × 17.63..17.93` | `1.15 .. 1.36` | `2` cradle rails (`Z = 6.20 mm`) + `-X` shoulder stops + `2` tilt-relieved `0.76 mm` bare-corner toe hoods (`Z_clear = 7.72 mm`) + rear `+X` `34.4 mm` XY spring at `X = -61.68 mm`. |

---

## 4. Board installation & removal (including XIAO staged tilt)

**Always disconnect USB power and unplug Qwiic / header leads from a board before inserting or releasing it. Press only on bare PCB edges or release paddles — never on OLED glass, ribbon cables, chips, or sockets.**

1. **Six OLED displays (`ch0, ch5, ch1, ch6, ch4, ch2`):**
   - *Install:* Align the display face-down over its bare-FR-4 corner pads (or `Ledge 1` / `Ledge 2` on `0.91"` mouths, with the `4-pin` header pointing `-X` left). Use the reverse of the single-finger sequential prop route below (flex one paddle outward `~0.7 mm`, seat the opposite bare PCB edge under its lip, lower flat, and release), or gently flex both diagonal paddles while seating flat on the bare-FR-4 pads.
   - *Remove (single-finger 5-stage sequential prop-and-release — zero two-latch gymnastics):* Flex **only the first paddle** outward (`~0.68–0.74 mm`) and lift the adjacent bare PCB edge upward until it clears that lip's top ramp (`+Y` edge up `~6.1°` on `1.30"` / `~7.4°` on `0.96"` eyes; left `-X` bare header end up `~7.1°` around the right `+X` bare end on `38 × 12 mm` mouths), then **release the first paddle** so its top ramp props the raised bare edge hands-free. Move your single finger to the second paddle, flex it outward (`~0.68–0.74 mm`), and lift the board straight `+Z` clear (pose-sampled across `48` poses/bay with retained deformed springs and full glass/header/FPC/SMD keepouts; discrete pose sampling, not continuous swept-volume proof).
2. **SparkFun Qwiic Mux (`BOB-16784`):**
   - *Install:* Orient `MAIN J3` upward (`+Y`, toward the mouths; lower `MAIN J2` faces the bottom rim and is not used in-place). Flex the top-left and bottom-right paddles outward (`~0.66 mm`), lower the `4` corner holes straight `-Z` onto the `4` tapered locating pins at `Z = 5.40 mm`, and release both paddles. Connect XIAO I2C to **upper `MAIN J3`** and the six displays to `ch0, ch5, ch1, ch6, ch4, ch2` (`ch3` and `ch7` side ports remain unobstructed spares; `9` usable ports total).
   - *Remove:* Unplug Qwiic cables, flex both Mux paddles outward (`~0.66 mm`, pushing the bottom-right paddle outward `-Y` from its top inboard face), and lift straight `+Z` (`~2.0 mm` pin exit, sampled at `0.25 mm` steps to `+7.0 mm`) off the `4` tapered pins.
3. **Seeed Studio XIAO ESP32-S3 (staged `13–14.5°` rear-up tilt route):**
   - *Install:* Hold XIAO at a **`~13–14.5°` rear-up tilt** (`USB-C` pointing `-X` left). Hold the rear `+X` release paddle (`X = -61.7, Y = -68.2 mm`) flexed `~0.66 mm` toward `+X` (toward Mux), lower the front bare corners onto `Z = 6.20 mm` just right of the two `-X` toe hoods, slide `-X` (`~1.1 mm`) to tuck the bare USB-end corners under the tilt-relieved toe hoods (`USB-C` shell enters the side U-channel clear of `BOOT`/`RESET`), pivot the rear end flat onto the cradle rails (`81` pose-interpolated steps checked against all `38` STEP solids and the retained deformed rear spring), and release the `+X` paddle.
   - *Remove:* Unplug `USB-C` and I2C leads, hold the rear `+X` paddle flexed `~0.66 mm` toward `+X`, lift XIAO's bare rear `+X` edge upward `~4.5 mm` (`~13–14.5°`), slide `+X` (`~1.1 mm`) out from under the front toe hoods, and lift clear.

---

## 5. Saved U1 G-code layer, spring-bridge & glyph inspections

All three toolpath sheets below are rendered directly from the saved [`print/u1-sliced/xiao-six-screen-onepiece-u1-generic-pla.gcode.3mf`](print/u1-sliced/xiao-six-screen-onepiece-u1-generic-pla.gcode.3mf) nozzle centerlines (not relabeled CAD renders):

![Full-plate saved U1 G-code layer preview across Z=0.20, 2.00, 2.40, 2.80, 4.20, and 6.20/10.20 mm](verification/u1-layer-preview-onepiece.png)

![Zoomed saved U1 G-code closeups of CH1 5-layer air gap vs Z=2.40 straight anchored bridge, CH4 mouth ledges and lips, Mux tapered pins and clear J3 corridor, and XIAO toe hoods](verification/u1-layer-preview-springs-and-lips.png)

![Zoomed saved U1 G-code nozzle centerlines for X6F R2 and all 7 floor channel/board labels at Z=2.60-3.00 mm](verification/glyph-toolpaths-snapmaker_u1.png)

- **What the G-code layers prove:** `6` display windows and the `-X` `USB-C` U-channel stay `100%` open across all `80` layers; `Layers 1–6` (`Z_gcode = 0.20..1.20 mm`, matching `Z_cad = 0.00..1.20 mm`) form an unbroken exterior skin beneath every spring; **`Layers 7–11` (`Z_gcode = 1.40, 1.60, 1.80, 2.00, 2.20 mm` — `5` consecutive unextruded `0.20 mm` G-code layers representing the `1.00 mm` nominal CAD under-beam air gap `Z_cad = 1.20..2.20 mm`)** contain **`0` extrusions** inside all `15` spring cavities; **`Layer 12` (`Z_gcode = 2.40 mm`, `;TYPE:Overhang wall` depositing nominal CAD slab `Z_cad = 2.20..2.40 mm`)** extrudes the **first anchored two-line perimeter-bridge pass** across all `15` springs with open `0.84 mm` flex slots; and all `30` characters across `8` floor labels extrude with `>= 1.15 mm` G-code moat isolation.
- **What G-code cannot prove (physical first-print gate):** Slicer toolpath clearance does not guarantee zero hot-PLA bridge sag or stringing across a `31.8–33.2 mm` free post-fillet bridge span (`34.2–35.6 mm` slot span) over a `1.00 mm` air gap. Perform Step 1 of Section 6 immediately after plate cooldown.

---

## 6. Post-print & insulated dummy-card checklist (before any electronics)

1. **Inspect spring freedom before touching any PCB:** After the plate cools completely on the PEI sheet, remove it without bending the rim. Slide a `0.5 mm` card or thin plastic feeler under each of the `15` spring spans (`Z = 1.20..2.20 mm` air trench) and down each `0.84 mm` outward slot to clear any wisps, then gently flex each release paddle outward `~0.6 mm` with a fingertip to confirm smooth elastic return without scraping or cracking.
2. **Caliper-check unmeasured boards (`1.30"` & Hosyond `0.91 OLED V1.6`):** Measure actual PCB `W × H × T`, glass envelope, front FPC fold reach (`<= +17.45 mm` from PCB center on mouths), and rear header/solder pin heights against the Section 3 table. Do **not** force any board thicker than `1.38 mm` (OLEDs), `1.72 mm` (Mux), or `1.36 mm` (XIAO), or wider/taller than the declared stops.
3. **Dry-fit insulated dummy cards first:** Cut `1.20 mm` card/plastic blanks matching `35.4 × 33.5 mm`, `27.5 × 27.8 mm`, `38.0 × 12.0 mm`, and `20.95 × 17.78 mm`. Verify flat seating, zero corner rock, positive lip overlap, and smooth single-finger release before loading live glass modules.
4. **Live dry-fit & gentle inversion check:** Install XIAO (via the `13–15°` staged tilt), Mux (checking `USB-C` plug seating and upper `MAIN J3` access), and the six OLEDs. Hold the assembly `5 cm` above a soft padded surface and invert gently to confirm retention before routing leads through the `9` tie-down arches.

---

## 7. Reproduce CAD, verification, slicing & renders

Run from the repository root (requires `OpenSCAD`, `FreeCAD`, `Blender`, `Snapmaker_Orca`, and `uv`):

```bash
# 1. Export print/xiao_six_screen_onepiece.stl and run 1-shell, drift/yaw, 38-solid XIAO STEP tilt & strain checks
uv run --with trimesh --with manifold3d --with numpy --with scipy python3 -B \
  projects/3d-printed-designs/xiao-six-screen-faceplate/r2-one-piece/source/build_and_verify.py

# 2. Build 1-object portable .3mf, slice saved U1 Generic PLA .gcode.3mf, audit G-code & render 3 layer sheets
uv run --with trimesh --with numpy --with scipy --with pillow python3 -B \
  projects/3d-printed-designs/xiao-six-screen-faceplate/r2-one-piece/source/slice_verify.py

# 3. Render headless Blender front, rear-assembled, and 3D spring close-up PNGs
uv run --with pillow python3 -B \
  projects/3d-printed-designs/xiao-six-screen-faceplate/r2-one-piece/source/render_previews.py --stage final

# 4. Regenerate and verify verification/sha256.json, cross-report hashes, MD5, and zero private paths
python3 -B projects/3d-printed-designs/xiao-six-screen-faceplate/r2-one-piece/source/update_manifests.py
python3 -B projects/3d-printed-designs/xiao-six-screen-faceplate/r2-one-piece/source/update_manifests.py --check
```
