# Retro Command Deck (`R1`) — Print First & Physical Acceptance Guide

[← Project README](README.md) · [3D Interactive Viewer](https://yury-g.github.io/OpenToy-Coursework/retro-command-deck/) ([offline source](viewer/index.html)) · [Waveshare 7" Hardware Guide](../../../hardware/waveshare-7/README.md)

> [!IMPORTANT]
> **Physical status: `Not tested` (unprinted).** All five Snapmaker U1 `Generic PLA` plates are sliced headlessly (`0.4 mm` nozzle, `0.20 mm` layers, **100% Supports OFF, Brim OFF, Raft OFF**). Print Stage 1A (`17.43 g`) and Stage 1B (`80.28 g`) first and verify physical fit before committing `~488 g` of PLA to Stage 2.
> **Stop physical fit testing immediately** if the Waveshare cover glass experiences pressure/bending or if any `M3 × 8 mm` standoff screw bottoms out before seating cleanly; factory standoff thread depth is not physically confirmed yet.

---

## 1. Staged Snapmaker U1 Print Plates (`Generic PLA @U1 0.4 nozzle`)

All saved `.gcode.3mf` files carry full Snapmaker Orca profiles, verified MD5 hashes, and zero private paths. Neutral geometry-only `.3mf` files are provided beside them for manual reslicing.

| Stage | Saved U1 Slice (`.gcode.3mf`) | Portable Geometry (`.3mf`) | Objects (`R1` / `R2` IDs) | Layers | Est. PLA | Est. Time | Supports / Brim |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **Stage 1A (Print First)** | [`fit-carriers-r1-u1-generic-pla.gcode.3mf`](print/u1-sliced/fit-carriers-r1-u1-generic-pla.gcode.3mf) | [`fit-carriers-r1.3mf`](print/fit-carriers-r1.3mf) | `5`: `MM1 R1`, `2× CLP R2`, reusable `KNC R1`, reusable `PAD R1` | `70` | **`17.43 g`** | **`55m 3s`** | **OFF / OFF** |
| **Stage 1B (Print Second)** | [`fit-screen-saddle-r1-u1-generic-pla.gcode.3mf`](print/u1-sliced/fit-screen-saddle-r1-u1-generic-pla.gcode.3mf) | [`fit-screen-saddle-r1.3mf`](print/fit-screen-saddle-r1.3mf) | `5`: `SC1 R1`, `2×` reusable `SP2L R1`, `SD1 R1`, `ST1 R1` | `273` | **`80.28 g`** | **`2h 16m 1s`** | **OFF / OFF** |
| **Stage 2A (Full Base)** | [`u1-control-tray-r1-u1-generic-pla.gcode.3mf`](print/u1-sliced/u1-control-tray-r1-u1-generic-pla.gcode.3mf) | [`u1-control-tray-r1.3mf`](print/u1-control-tray-r1.3mf) | `1`: `TR1 R1` (`260 × 240 × 54 mm` unsplit) | `270` | **`344.98 g`** | **`8h 25m 43s`** | **OFF / OFF** |
| **Stage 2B (5-Piece Pod)** | [`u1-screen-pod-r1-u1-generic-pla.gcode.3mf`](print/u1-sliced/u1-screen-pod-r1-u1-generic-pla.gcode.3mf) | [`u1-screen-pod-r1.3mf`](print/u1-screen-pod-r1.3mf) | `5`: `SP1 R1` + `2× SP2L R1` + `2× SP2R R1` | `194` | **`112.74 g`** | **`3h 20m 27s`** | **OFF / OFF** |
| **Stage 2C (Full Carriers)** | [`u1-carriers-clips-r1-u1-generic-pla.gcode.3mf`](print/u1-sliced/u1-carriers-clips-r1-u1-generic-pla.gcode.3mf) | [`u1-carriers-clips-r1.3mf`](print/u1-carriers-clips-r1.3mf) | `10`: `3× KNC R1`, `1× PAD R1`, `6× CLP R2` | `70` | **`30.54 g`** | **`1h 38m 40s`** | **OFF / OFF** |

*Note on Bambu Lab A1 mini (`180 × 180 mm`, **dimension assessment only — no A1 mini slices generated**): Stage 1A, Stage 1B, and Stage 2C footprints fall within `180 × 180 mm` by dimension, whereas full `TR1 R1` (`260 × 240 mm`) and `SP1 R1` (`216 × 145.5 mm`) exceed `180 mm` unsplit and require planned split joints (deferred/pending).*

---

## 2. Hardware Fastener BOM (Drop-In Captive Nuts, No Heat-Set Inserts)

| Qty | Fastener | Purpose & Designed Engagement Stack |
| --- | --- | --- |
| `4` | `M3 × 8 mm` SHCS / pan screw | Clamps `SP2L R1` / `SP2R R1` (`5.0 mm`, `1.4 mm` c'bore → `3.6 mm` seat) into Waveshare 7" metal bracket factory M3 standoffs (`4.4 mm` designed engagement; actual thread depth unconfirmed — stop if screw bottoms or glass feels stress) |
| `4` | `M3 × 12 mm` pan / SHCS screw | Fastens `SP2L R1` / `SP2R R1` outer ends (`5.0 mm`) into `SP1 R1` perimeter wall `Ø2.75 mm` blind thread-forming bosses (`7.0 mm` designed engagement inside `11 mm` wall) |
| `2` | `M3 × 16 mm` SHCS / thumb screw | Removable side cheek lock bolts through `TR1 R1` rear cheeks (`6.0 mm`) + `0.5 mm` slip + `SP1 R1` wall (`5.0 mm`) + captive M3 nut (`2.4 mm`) + `2.1 mm` blind relief |
| `2` | `M3` standard hex nut (`5.5 mm` AF) | Drop-in captive nuts in `SP1 R1` left/right side wall slots (`X_scr = ±101.5 mm`, outside rear glass cavity) |
| `12` | `M3 × 6 mm` pan screw | `4` per `ABX00107` Modulino Knob into `KNC R1` `Ø2.75 mm` blind bosses (`2` diagonal minimum) |
| `4` | `M2.5 × 6 mm` pan screw | Secures Adafruit `#5743` Gamepad QT into `PAD R1` `Ø2.20 mm` blind bosses |

---

## 3. Physical Acceptance Checklist (All Default: `Not tested`)

| Step | Specimen | Physical Check | Default Status |
| --- | --- | --- | --- |
| **1** | `MM1 R1` + `CLP R2` + `KNC R1` + `PAD R1` | Slide `CLP R2` from `+Y` into `KNC R1` and `PAD R1`; verify captive tongue click, upright snap-in seating on `MM1 R1`, play/retention feel, `1.40 mm/side` pinch release, and `90°/180°/270°` poka-yoke rejection. | `Not tested` |
| **2** | `KNC R1` + `ABX00107` | Seat real Arduino Modulino Knob; verify `4× M3 × 6 mm` hole alignment, underside solder clearance (`4.2 mm` standoffs), unobstructed `±Y` JST-SH plugs, and measure real encoder shaft height & knob cap Z (update `parameters.json` if needed). | `Not tested` |
| **3** | `PAD R1` + `#5743` | Seat real Adafruit Mini I2C Gamepad QT; verify `4× M2.5 × 6 mm` hole alignment, underside pin clearance (`3.6 mm` standoffs), `+Y` `CONN3` JST-SH plug insertion, and front-lower `CLP R2` pinch reach. | `Not tested` |
| **4** | `SC1 R1` + `2× SP2L R1` | Dry-fit Waveshare 7" Touch VER1.2 top-left `R7.89` glass corner from the rear into `SC1 R1`; verify clearance (`0.50 mm` nominal), no active-area occlusion, `2× SP2L R1` rear bar seating + `M3 × 8 mm` standoff thread depth + `M3 × 12 mm` wall screw engagement, and BOTH real USB-C plug overmolds (`Type_C1` & `Type_C2`). **Stop immediately if glass is stressed or screws bottom out.** | `Not tested` |
| **5** | `SD1 R1` + `ST1 R1` | Drop `M3` hex nut into `ST1 R1` rear slot; slide `ST1 R1` tongue into `SD1 R1` cheek pocket; thread `M3 × 16 mm` bolt from outside cheek and verify coaxial pull-out lock & smooth removal. | `Not tested` |
| **6** | `SP1 R1` + `4× SP2` + `TR1 R1` | Rear-load Waveshare 7" display into `SP1 R1`, bolt `2× SP2L R1` + `2× SP2R R1` (confirming standoff thread depth without bottoming or glass load), check `K1 RESET / K2 BOOT / SW1`, `H1` / `H2 (3.3 V)`, and downward `SD1` microSD card + finger ejection, then lock the 5-piece pod onto `TR1 R1` with `2× M3 × 16 mm` bolts and verify pod removal with controls + Qwiic plugs seated. | `Not tested` |
