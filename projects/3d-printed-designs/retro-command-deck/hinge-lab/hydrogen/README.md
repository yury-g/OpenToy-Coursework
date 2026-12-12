# Hydrogen Biconical PIP Folding Command Deck

Independent hinge-lab redesign of the Retro Command Deck for the Waveshare `ESP32-S3-Touch-LCD-7` V1.2 (SKU `27078`) as a lightweight rounded folding laptop (`246 × 182 × 70.4 mm` closed, `110°` open).

> [!NOTE]
> **Verification Status:** Offline CAD, mesh topology, kinematic sweep, 6-axis capture, removal-vector, and driver/port corridor checks pass on the exported production STLs ([`verification/verification.json`](verification/verification.json)). The [common U1 comparison](../README.md) adds production slicing and a finer gamepad installation check. Physical fit, breakaway and fatigue remain untested.

---

## 1. Real Design Changes vs. R2

| Subsystem | R2 (`r2-folding`) | Hydrogen (`hinge-lab/hydrogen`) |
| --- | --- | --- |
| **PIP Pivot Joint** | `H2 R2`: Single-cheek `45°` trunnions with flat horizontal annular gap ceilings (`Z = 5.5` and `17.0 mm`), 1× M3 screw per leaf. | **`H-BI` Biconical Captured-Core Sleeve:** Both inner biconical core (Lid) and `229.25°` outer C-sleeve (Base) start flat on `Z = 0` (`1.39 mm` Layer-1 & top-layer air gaps) with **`<= 45°` conical bearing flanks and zero flat horizontal overhangs**, built-in `110°` open hard stop, and **2× M3 × 8 mm wide-stance screws per leaf** (`4×` per hinge). |
| **Screen Loading** | Rear-loading closed frame requiring **4 loose printed clamp straps** (`2× SB1L`, `2× SB1R`) and 8 screws (`4` into plastic). | **Strapless Top-Drop-In U-Channel (`SL1`):** Screen slides straight down (`-Z_scr`) from the open top past 4 integral `3.4 mm` rear M3 bosses and fastens with **only 4× M3 × 8 mm screws** directly into the Waveshare factory metal bracket standoffs (**0 loose straps, 0 screws into plastic**). Prints upright with `45°` flared closed-stop ears (`Supports OFF`). |
| **Base Electronics Loading** | `6` ModMount stations requiring **4 separate carriers (`KNC`/`PAD`) + 6 loose clips (`CLP R2`)**; high Z stack (`COM-15168` `+1.58 mm` folded margin). | **Integral Tool-Less Grounded Cantilever Snap Cradles (`TB1`):** Zero separate carriers and zero loose clips. `16 mm` horizontal-flexing PLA cantilever arms (`1.20 mm` thick, `~0.49%` elastic strain at `0.70 mm` deflection) sit in open floor windows on `Z = 0` (`Supports OFF`) with `45°` snap teeth and outward finger-release tabs. Low `5.0–5.4 mm` PCB seating gives the `32 mm` `COM-15168` reservation with **`+7.40 mm` folded bezel clearance**. |
| **Printed Parts & Plates** | `12+` STL types / `16+` pieces across 3 plates (`242.62 g` + `42.59 g` coupons). | **3 STL files / 4 printed pieces** across **2 plates**: `print/base.stl` (`102.63 cm³`), `print/lid.stl` (`77.21 cm³`), `2× print/hinge.stl` (`16.41 cm³` each; `212.65 cm³` total CAD volume). |

---

## 2. Nominal Gaps & Print Orientation

Target profile: **Snapmaker U1 (`270 × 270 mm` bed), Generic PLA, `0.4 mm` nozzle, `0.20 mm` layers, `3` walls, `15%` infill, Supports OFF, Brim OFF** ([saved results](slices.json)).

- **Nominal Hinge Gaps (`print/hinge.stl`):**
  - `radial`: **`0.35 mm`** on the `Ø20.0 mm` central cylindrical journal (`r_core = 10.00 mm`, `r_sleeve_in = 10.35 mm`).
  - `axial`: **`0.50 mm`** Z-clearance (`0.354 mm` perpendicular normal clearance) along both `45°` upper and lower biconical flanks.
  - Layer-1 (`Z = 0.2 mm`) & Top-layer (`Z = 23.8 mm`) radial air gap: **`1.39 mm`** (`1.40 mm` nominal between `r = 4.00 mm` stem and `r = 5.40 mm` collar).
  - Open capture: `229.25°` C-sleeve wrap (`130.75°` window chord = `18.80 mm` < `20.00 mm` core OD = `1.20 mm` radial geometric interference).
- **Nominal Display Glass Gap (`print/lid.stl`):**
  - `glass`: **`0.50 mm` per side** radial channel clearance around the `192.96 × 110.76 mm` (`R7.89`) cover lens, `3.0 mm` broad front retaining lip (`+0.20 mm` forward gap to cover glass face).
- **Plates (`scene.json`):**
  - **Plate 1 — Base:** `print/base.stl` (`246.0 × 182.0 × 46.0 mm`) at bed center `(135, 135)`.
  - **Plate 2 — Lid and Hinges:** `print/lid.stl` (`242.0 × 24.4 × 123.0 mm`) at `(135, 45)`, plus `2× print/hinge.stl` (`33.0 × 41.16 × 24.0 mm`) at `(80, 145)` and `(190, 145)`.

---

## 3. Installation & Removal Procedure

1. **Break Free PIP Hinges (`2× print/hinge.stl`):** Flex each hinge gently between `0°` and `110°` to confirm smooth concentric rotation without forcing past the `110°` open stop.
2. **Mount Hinges to Base (`TB1`):** Seat both Base Flanges onto the Base rear towers (`X = ±88 mm`) inside the U-shaped locating shoulders and fasten with **`4× M3 × 8 mm`** screws straight down from above (`+Z`).
3. **Mount Lid (`SL1`) to Hinges:** Close both hinge arms to `0°`, slide `SL1`'s lower chin pockets (`X = ±88 mm`) onto both Lid Feet, and fasten with **`4× M3 × 8 mm`** screws straight down from the top (`0°` closed) or from behind (`110°` open).
4. **Install / Remove Waveshare 7" V1.2:** With the lid open (`~90–110°`), slide the display **straight down (`-Z_scr`)** from the open top until seated (`0.000 mm³` interference with rear M3 bosses). Fasten with **`4× M3 × 8 mm`** screws straight into the factory metal bracket standoffs (Left side accessed through the `Ø8.2 mm` spine ports). Reverse to lift straight out (`out = [0, -135, 0]` in closed coords).
5. **Install / Remove Base Electronics:**
   - **`3× ABX00107` Knobs (`K1–K3`) & Reserved `COM-15168` (`J`):** Align PCB over the 4 corner pads and press straight down until the twin `16 mm` snap-flex arms click over the board edges. To remove, deflect both tabs outward by `~0.7 mm` and lift straight up (`+Z`).
   - **`1× Adafruit #5743` Gamepad (`PAD`):** Tuck the front PCB edge under the two front `45°` locating lips, press the rear edge straight down past the twin rear snap-flex arms, and reverse by flexing both rear tabs back, lifting the rear 14°, sliding the board 0.9 mm rearward and lifting out.
   - Optional M3 (`ABX00107`/`COM-15168`) and M2.5 (`#5743`) screw pilots are provided in all corner pads if permanent retention is desired.

---

## 4. Offline Verification Summary (`verification/verification.json`)

- **Watertightness & Topology:** `base.stl`, `lid.stl`, `hinge.stl` (exact `2` watertight shells), and all CAD-generated `scene/*.stl` parts report `0` zero-area triangles and pass `trimesh` + `manifold3d` volume checks. (`scene/pad.stl` preserves the vendor `#5743` STL mesh directly.)
- **Hinge Capture & Sweep:** `0.000 mm³` print-pose overlap; `0.000 mm³` collision at sampled poses across `0°..110°` sweep; `16.52 mm³` stop engagement at `110.8°`; all 6 sampled translational escape tests (`±1.5 mm` in `X, Y, Z`) blocked (`45.7–253.3 mm³` overlap).
- **Assembly, Stops & Clearances:**
  - Closed (`0°`) & Open (`110°`) moving-vs-fixed and moving-vs-controls overlaps: **`0.000 mm³`**.
  - Over-close (`-1.5°`): **`465.18 mm³`** engagement strictly on the front perimeter stop towers; `0.000 mm³` on screen glass, knobs, gamepad, and `COM-15168` reservation.
  - Folded bezel clearances: **`+15.00 mm`** above `ABX00107` illustrative caps, **`+27.93 mm`** above `#5743` gamepad, **`+7.40 mm`** above `32 mm` `COM-15168` reservation.
  - Open `110°` balance check: assumed screen+lid CG (`Y = 171.55 mm`) remains **`10.45 mm` inside** the `182.0 mm` base rear edge.
- **Removal & Service Access.** Coarse sampled removal along `out` omits the initial clip interference. See [shared check](checks.json) for the gamepad tilt and tab contact. The author also screened all `12×` `Ø7 × 80 mm` screwdriver corridors (`4` base hinge, `4` lid hinge, `4` screen M3), dual USB-C (`-X`), `H1` (`+Y_scr`), and `SD1` (`-Z_scr`) report **`0.000 mm³`** collision.

---

## 5. Limitations

1. **Unprinted.** Actual bridging, elephant's foot welding on the `0.35 / 0.50 mm` biconical surfaces, and physical breakaway torque are **not tested**.
2. **Snap-Flex Fatigue & Creep:** The `1.20 mm` PLA cantilever snap arms are analyzed only for static elastic strain (`~0.49%` at `0.70 mm` deflection); repeated cycling, PLA creep, and retention under drop loads require physical testing.
3. **Illustrative & Simplified Envelopes:** `ABX00107` shaft/cap heights (`25.6 mm` above PCB bottom), `COM-15168` `32 mm` joystick height, and simplified Waveshare rear envelopes follow repository reference values rather than physical measurement of the specific unit in hand.
4. **Cables & Electrical Isolation:** Internal `HY2.0 ↔ JST-SH` harness routing/bend radius and `I2C` address isolation for `3× ABX00107` knobs are not modeled or verified here; external USB-C cables must be unplugged before closing.

---

## 6. Reproduction (From Repo Root)

```sh
uv run --with trimesh --with numpy --with scipy --with manifold3d --with rtree --with shapely \
  python3 projects/3d-printed-designs/retro-command-deck/hinge-lab/hydrogen/source/build_and_verify.py
```
