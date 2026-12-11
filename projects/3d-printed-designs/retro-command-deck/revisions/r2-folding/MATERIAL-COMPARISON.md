# Retro Command Deck — R1 vs Folding R2 Same-Profile Material & Print-Time Comparison

Both `R1` and `R2` were sliced with the **exact same stock Snapmaker U1 profile** so that 100% of the recorded savings come from **thin-shell CAD redesign**, not from silently lowering infill, wall loops, or layer height:

- **Slicer CLI:** `Snapmaker Orca 2.2.4`
- **Machine:** `Snapmaker U1 (0.4 nozzle)`
- **Process:** `0.20mm Standard @Snapmaker U1 (0.4 nozzle)` (`0.20 mm` layer height, **`3` wall loops**, **`15%` sparse infill**, **`enable_support = 0` (`0` support extrusions)**, **Brim OFF**, **Raft OFF**)
- **Filament:** `Generic PLA @U1 0.4 nozzle`

---

## Full 3-Plate Console Comparison (Coupons Excluded From Both Totals)

| Console Revision | Plate 2A (Base) | Plate 2B (Screen Pod / Lid + Hinges + Straps) | Plate 2C (Carriers & Clips) | **Full Console Total PLA** | **Full Console Print Time** |
| --- | --- | --- | --- | --- | --- |
| **R1 Fixed-Angle Baseline** *(preserved)* | `TR1 R1`: `344.98 g` (`8h 25m 43s`) | `SP1 R1 + 4× SP2`: `112.74 g` (`3h 20m 27s`) | `3× KNC + PAD + 6× CLP`: `30.54 g` (`1h 38m 40s`) | **`488.26 g`** | **`13h 24m 50s`** |
| **R2 Folding Mini-Laptop** *(new)* | `TB1 R2`: `139.22 g` (`4h 13m 15s`) | `SL1 R2 + 2× H2 R2 + 4× SB1`: `72.86 g` (`2h 36m 32s`) | `3× KNC + PAD + 6× CLP`: `30.54 g` (`1h 38m 40s`) | **`242.62 g`** | **`8h 28m 27s`** |
| **Measured Delta (`R2 - R1`)** | **`-205.76 g` (`-59.6%`)** | **`-39.88 g` (`-35.4%`)** | `0.00 g` *(reused unchanged)* | **`-245.64 g` (`-50.3%`)** | **`-4h 56m 23s` (`-36.8%`)** |

## Separate First-Fit Coupon Comparison (Not Included Above)

| Revision | First-Fit Coupon Plate(s) | Coupon PLA | Coupon Time | Supports / Brim |
| --- | --- | --- | --- | --- |
| **R1** | Stage 1A (`17.43 g` / `55m 3s`) + Stage 1B (`80.28 g` / `2h 16m 1s`) | `97.71 g` | `3h 11m 4s` | OFF / OFF |
| **R2** | Stage 1 (`H1/H2/H3 R2` gap study + `LC1 R2` + `HS1 R2` + `SB1L R2`) | **`42.59 g`** | **`1h 40m 33s`** | OFF / OFF |

## Where the `-245.64 g` Reduction Came From (Design vs Slicer)
- **Slicer setting changes:** **NONE** (`3` walls, `15%` infill, `0.20 mm` layers, `Generic PLA`, `enable_support = 0`, `Brim OFF` — identical).
- **Base shell (`-205.76 g` / `-59.6%`):** Replaced R1's `260 × 240 mm` solid `6.0 mm` floor and `54 mm` tall solid rear saddle cheeks (`839.11 cm³` solid volume) with `TB1 R2`'s `246 × 168 mm` thin-shell tub (`1.6 mm` walls, `2.0 mm` ModMount bay floor, `1.6 mm` relieved rear bus floor, hollow rear hinge towers with driver-accessible `Y = 144.2 mm` base flange bosses, hollow side closed-stop towers — `137.08 cm³` solid volume).
- **Screen lid & hinges (`-39.88 g` / `-35.4%`):** Replaced R1's deep `38.8 mm` rear-enclosing `SP1 R1` pod + `5.0 mm` bars (`187.84 cm³`) with `SL1 R2`'s thin-shell `22.5 mm` open-rear frame (`61.93 cm³`) + `4×` slim `3.4 mm` straps + `2× H2 R2` PIP hinges (`12.13 cm³` each), all fitting on ONE supportless U1 plate.

*Physical stiffness, deflection under hand load, and drop/travel durability of the thin-shell R2 structure remain **Not tested** until printed.*
