# Retro Command Deck (`R2` Folding) — Print First & Physical Acceptance Guide

[← R2 README](README.md) · [Material Comparison vs R1](MATERIAL-COMPARISON.md) · [Preserved R1 Guide](../../PRINT-FIRST.md) · [Preserved `R1` 3D Viewer *(R1 fixed console)*](https://yury-g.github.io/OpenToy-Coursework/retro-command-deck/)

> [!IMPORTANT]
> **Physical status: `Not tested` (unprinted).** All four Snapmaker U1 `Generic PLA` plates use the exact same stock profile as R1 (`0.4 mm` nozzle, `0.20 mm Standard`, `3` walls, `15%` sparse infill, **`enable_support = 0` / `0` support extrusions, Brim OFF, Raft OFF**).
> Print **Stage 1 Fit Coupons (`42.59 g`)** FIRST and physically verify PIP hinge breakaway/play, pocket fit, driver access, and Waveshare corner lip clearance before printing Stage 2 (`242.62 g`).
> **Stop physical fit testing immediately** if the Waveshare cover glass experiences pressure/bending or if any `M3 × 8 mm` standoff screw bottoms out before seating cleanly; factory standoff thread depth, real `ABX00107` cap heights, and PLA breakaway torque are not physically proven yet.

---

## 1. Staged Snapmaker U1 Print Plates (`Generic PLA @U1 0.4 nozzle`)

| Stage | Saved U1 Slice (`.gcode.3mf`) | Portable Geometry (`.3mf`) | Objects (`R2` / reused `R1` IDs) | Layers | Est. PLA | Est. Time | Supports / Brim |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **Stage 1 (Print First — Coupons)** | [`r2-fit-coupons-u1-generic-pla.gcode.3mf`](print/u1-sliced/r2-fit-coupons-u1-generic-pla.gcode.3mf) | [`r2-fit-coupons.3mf`](print/r2-fit-coupons.3mf) | `6`: `H1 R2` (`0.25`), `H2 R2` (`0.35`), `H3 R2` (`0.45`), `LC1 R2`, `HS1 R2`, reusable `SB1L R2` | `110` | **`42.59 g`** | **`1h 40m 33s`** | **OFF / OFF** |
| **Stage 2A (Full Base)** | [`r2-u1-base-shell-u1-generic-pla.gcode.3mf`](print/u1-sliced/r2-u1-base-shell-u1-generic-pla.gcode.3mf) | [`r2-u1-base-shell.3mf`](print/r2-u1-base-shell.3mf) | `1`: `TB1 R2` (`246 × 168 × 47 mm` thin-shell base) | `235` | **`139.22 g`** | **`4h 13m 15s`** | **OFF / OFF** |
| **Stage 2B (Lid + Hinges + Straps)** | [`r2-u1-lid-hinges-straps-u1-generic-pla.gcode.3mf`](print/u1-sliced/r2-u1-lid-hinges-straps-u1-generic-pla.gcode.3mf) | [`r2-u1-lid-hinges-straps.3mf`](print/r2-u1-lid-hinges-straps.3mf) | `7`: `SL1 R2`, `2× H2 R2`, `2× SB1L R2`, `2× SB1R R2` | `116` | **`72.86 g`** | **`2h 36m 32s`** | **OFF / OFF** |
| **Stage 2C (Carriers & Clips)** | [`r2-u1-carriers-clips-u1-generic-pla.gcode.3mf`](print/u1-sliced/r2-u1-carriers-clips-u1-generic-pla.gcode.3mf) | [`r2-u1-carriers-clips.3mf`](print/r2-u1-carriers-clips.3mf) | `10`: `3× KNC R1`, `1× PAD R1`, `6× CLP R2` | `70` | **`30.54 g`** | **`1h 38m 40s`** | **OFF / OFF** |

*Stage 2 full console total (excluding Stage 1 coupons): **`242.62 g` / `8h 28m 27s`** (`-50.3%` PLA vs R1's `488.26 g` / `13h 24m 50s` on the identical U1 profile).*

### PIP Hinge Gap Study (`H1 R2` / `H2 R2` / `H3 R2`)
| Coupon ID | Radial Clearance | Diametral Clearance | `45°` Cone Normal Gap | Flat Cheek Z Gap | Modeled G-Code Gap Est. (`Z=18.0`, centerline − `0.42 mm` bead) | Role |
| --- | --- | --- | --- | --- | --- | --- |
| **`H1 R2`** | `0.25 mm` | `0.50 mm` | `0.177 mm` | `0.40 mm` (`2.0` layers) | `0.24 mm` | Tight lower bound (higher friction/fusing risk) |
| **`H2 R2`** | **`0.35 mm`** | **`0.70 mm`** | **`0.247 mm`** | **`0.50 mm` (`2.5` layers)** | **`0.34 mm`** | **Recommended nominal first-print candidate** (based on slice gap estimate; physical breakaway Not tested) |
| **`H3 R2`** | `0.45 mm` | `0.90 mm` | `0.318 mm` | `0.60 mm` (`3.0` layers) | `0.45 mm` | Easy-breakaway / looser play bound |

*Modeled G-code gap estimates are computed from saved toolpath centerlines minus nominal `0.42 mm` bead width — they are NOT physically measured printed clearances or proof of hand breakaway.*

---

## 2. Minimal Fastener BOM (Zero Separate Hinge Pins, Zero Heat-Set Inserts)

| Qty | Fastener | Purpose & Designed Engagement |
| --- | --- | --- |
| `4` | `M3 × 8 mm` SHCS / pan screw | Secures `2× H2 R2` broad hinge flanges (`2` vertical into `TB1 R2` rear towers at `Y = 144.2 mm`, `2` into `SL1 R2` lower chin pockets — `Ø2.75 mm` blind thread-forming bosses, `~4.4 mm` designed thread engagement) |
| `4` | `M3 × 8 mm` SHCS / pan screw | Clamps `2× SB1L R2` + `2× SB1R R2` (`3.4 mm` thick) into Waveshare rear metal bracket factory M3 standoffs (`4.6 mm` designed engagement; stop if screw bottoms or glass feels stress) |
| `4` | `M3 × 10 mm` (or `M3 × 12 mm`) pan/SHCS | Fastens outer ends of `SB1L`/`SB1R R2` into `SL1 R2` perimeter wall `Ø2.75 mm` blind bosses (`6.6 mm` designed engagement) |
| `12` (`6` min) | `M3 × 6 mm` pan screw | Secures `3×` Arduino `ABX00107` knobs to `KNC R1` (`12` total for `4` per knob; `6` minimum if using `2` diagonal screws per knob) |
| `4` | `M2.5 × 6 mm` pan screw | Secures Adafruit `#5743` Gamepad QT to `PAD R1` |

---

## 3. Staged Assembly, Service & Intentional Removal Instructions

1. **Break-in & Select Hinge Coupon (Stage 1):** Let `H1 R2`, `H2 R2`, `H3 R2` cool completely on the build plate before removing. Gently flex the Lid Leaf back toward the `110°` hard stop and forward toward `0°` by hand; **do not pry with metal levers inside the socket**. Select the coupon with clean motion and minimal axial play (`H2 R2` is staged on Stage 2B; swap to `H1 R2` or `H3 R2` in `slice_verify.py` if physical testing prefers tighter or looser clearance).
2. **Display Rear-Loading & Removal (`SL1 R2`):** Slide the Waveshare 7" display straight forward into `SL1 R2`'s open `193.96 × 111.76 mm` rear cavity until the cover glass seats lightly against the `3.0 mm` broad front lip. Seat `2× SB1L R2` and `2× SB1R R2` into the indexed rear ledges; start the `4× M3 × 8 mm` standoff screws gently by hand (**stop immediately if any screw bottoms out or loads the glass**), then snug `4× M3 × 10 mm` perimeter wall screws. **To remove:** reverse the 8 screws, lift out the 4 straps, and slide the display straight rearward.
3. **Staged Paired-Axis Hinge Attachment & Removal (`2× H2 R2` — Verified for `Ø7.0 × 80 mm` Driver):**
   - **Stage 1 (Mount both hinges to `TB1 R2`):** Drop both `H2 R2` modules straight down (`-Z_deck`) into `TB1 R2`'s open-top rear hinge tower pockets (`X = ±88 mm`). Swing both Lid Leaves open to `110°` and drive the `2× M3 × 8 mm` Base Flange screws straight down from above (`Y_deck = 144.2 mm`; vertical driver clears C-cradle and `TB1 R2`).
   - **Stage 2 (Mount `SL1 R2` onto both aligned hinges together):** Pivot both Lid Leaves together to **`~75°` upright** so both Lid Feet are coplanar. Slide `SL1 R2` straight down onto BOTH aligned Lid Feet simultaneously along `+Y_scr` until seated, then drive the `2× M3 × 8 mm` Lid Foot screws straight in from the rear (`<= 75°` upright) — or fold the lid to `0°` and drive straight down from the top (note: Body A's `110°` hard-stop shoulder intentionally blocks the Lid Foot screw at full `110°`).
   - **Removal (Strictly Reverse Paired Sequence):** Back out the `2× M3 × 8 mm` Lid Foot screws (at `~75°` upright or `0°` folded), slide `SL1 R2` straight off BOTH Lid Feet together at `~75°`, and only then unbolt the `2× M3 × 8 mm` Base Flange screws and lift either `H2 R2` vertically (`+Z_deck`) out of `TB1 R2`. **Never pry or force a single hinge sideways out of its tower while `SL1 R2` is bolted across both hinges.**
4. **Control Carrier Insertion & Release:** Slide canonical `CLP R2` from `+Y` into `KNC R1` / `PAD R1` until the captive tongue clicks; press straight down onto any of the `6` designed ModMount stations on `TB1 R2`. **To release:** pinch both `±X` paddles inward (`1.40 mm/side`) and lift straight up.
5. **Folded Travel Cable Procedure & Future `COM-15168` Notice:**
   - **Disconnect all external USB-C cables before folding or transporting the deck.** Stationary bench USB-C access is modeled at `0°` (`41 mm` conservative plug envelope), but external plugs are not protected during travel.
   - Route internal `H1`/bus harness slack through the `154 mm` open central corridor behind the chin into `SL1 R2`'s open bottom-rear arch (modeled geometric keepout clears `0°..110°`; physical wire stiffness, bend radius, and pinch resistance must be checked by hand during the first slow fold).
   - **Future `COM-15168` bay (`Station J`) is unqualified for folded fit** (`+1.58 mm` modeled bezel clearance with a `32 mm` placeholder envelope vs `4.0 mm` initial target). Do not close the lid over an installed joystick without physically verifying cap height clearance.

---

## 4. Physical Acceptance Checklist (All Default: `Not tested`)

| Step | Specimen | Physical Check | Default Status |
| --- | --- | --- | --- |
| **1** | `H1 R2`, `H2 R2`, `H3 R2` | Verify zero Layer-1 / Top-layer fusing, clean hand breakaway, smooth `0°..110°` swing, solid `110°` stop feel, and captive trunnion retention under gentle pull in all 3 axes. Record winning clearance (`0.25` / `0.35` / `0.45`). | `Not tested` |
| **2** | `HS1 R2` + winning `H# R2` | Drop Base Flange into `HS1 R2` pocket (confirm flush-debossed `H# R2` ID clears pocket wall), drive `M3 × 8 mm` screw straight down with standard driver into `Ø2.75 mm` blind boss, verify rigid seating and clean vertical removal. | `Not tested` |
| **3** | `LC1 R2` + `SB1L R2` | Dry-fit Waveshare 7" top-left `R7.89` glass corner from the rear into `LC1 R2`; verify `+0.50 mm` glass clearance, zero active-area occlusion, `SB1L R2` standoff alignment, dual USB-C plug entry, and `1.6 mm` thin-shell corner stiffness. **Stop if glass is stressed or `M3 × 8 mm` bottoms.** | `Not tested` |
| **4** | `TB1 R2` + `SL1 R2` + `2× H# R2` | Assemble using the staged paired-axis sequence (`75°` upright lid slide); install `3×` knobs and `#5743`; measure actual `ABX00107` cap height vs folded bezel (`+7.38 mm` modeled), verify perimeter stop ears land cleanly without touching glass/caps, check internal harness slack during slow `110° → 0°` fold (zero wire pinch), verify `110°` open stability, and test open + stationary bench USB-C, `SD1`, and `H1` access. | `Not tested` |
