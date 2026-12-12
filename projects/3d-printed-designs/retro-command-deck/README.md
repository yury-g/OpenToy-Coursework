# Retro Command Deck (`R1`) — Checked First-Fit CAD & Snapmaker U1 Deliverable

[**`R5` DUPLO Folding Saddle (Current — `16 mm` DUPLO clutch + reused printed `SH1 R3`)**](revisions/r5-duplo/README.md) · [`R4` folding deck comparison](https://yury-g.github.io/OpenToy-Coursework/hinge-lab/) ([`hinge-lab` docs](hinge-lab/README.md)) · Physical fit untested

[← 3D Printed Designs](../README.md) · [**`R5` DUPLO Saddle**](revisions/r5-duplo/README.md) · [Stand-Style `R3` (`SH1 R3` printed)](revisions/r3-stand/README.md) · [Folding `R2` (Preserved)](revisions/r2-folding/README.md) · [Print First & Acceptance](PRINT-FIRST.md) · [**Interactive 3D Assembly & Service Viewer (`R1`)**](https://yury-g.github.io/OpenToy-Coursework/retro-command-deck/) ([offline source](viewer/index.html)) · [Part-ID Manifest](part-ids.json) · [Independent review](verification/INDEPENDENT-REVIEW.md) · [Waveshare 7" Hardware Guide](../../../hardware/waveshare-7/README.md) · [ModMount v0.1 Spec](../modular-accessory-mounts/SPEC.md) · [Development Log](../DEVELOPMENT.md)

> [!IMPORTANT]
> **Verification & Release Boundary (`2026-12-11` · Revision `R1`):**
> - **Offline CAD, raw watertight STL manifold topology (`0` degenerate/zero-area triangles across all 11 print STLs), fail-closed CSG runner regressions, canonical ModMount Boolean equivalence, discrete-sampled display rear-insertion routes, plug/SD1/multi-station checks, negative blocker controls, and saved Snapmaker U1 `Generic PLA` CLI slices:** **PASS** ([`verification/geometry-verification.json`](verification/geometry-verification.json), [`verification/slicer-verification.json`](verification/slicer-verification.json), [`print/u1-sliced/u1-sliced-manifest.json`](print/u1-sliced/u1-sliced-manifest.json)).
> - **100% Supports OFF, Brim OFF across ALL 5 Snapmaker U1 plates:** Stage 1A Carriers/Clips (`17.43 g`), Stage 1B Screen/Saddle (`80.28 g`), Stage 2A Control Tray (`344.98 g`), Stage 2B 5-Piece Screen Pod + 4 Rear Clamp Bars (`112.74 g`), Stage 2C Full Carriers/Clips (`30.54 g`).
> - **Physical fit & electrical integration: `Not tested` (unprinted).** Zero hardware, USB/port, firmware, servo, or printer actions were performed. Screen display artwork is explicitly neutral CAD simulation (no new firmware). Earlier `v0.1` preview renders & source are preserved in [`revisions/v0.1-preview/`](revisions/v0.1-preview/).

| Perspective Preview (`R1` Assembled) | Top Control Layout & 6 Designed Lock Stations |
| --- | --- |
| [![Retro Command Deck R1 perspective CAD render](images/01-deck-perspective-preview.png)](images/01-deck-perspective-preview.png) | [![Retro Command Deck R1 top control layout CAD render](images/02-deck-top-control-layout.png)](images/02-deck-top-control-layout.png) |
| **Rear Serviceability & Designed Standoff Retention** | **Illustrative Exploded Rear-Load & Extraction View** |
| [![Retro Command Deck R1 rear serviceability CAD render](images/03-deck-rear-service-view.png)](images/03-deck-rear-service-view.png) | [![Retro Command Deck R1 exploded rear-load and extraction CAD render](images/04-deck-exploded-assembly.png)](images/04-deck-exploded-assembly.png) |

*Blender `5.1.1` studio renders (`1 BU = 1 m`, STL `× 0.001 mm`) of exact exported `R1` STLs + official Adafruit `#5743` STL + dimension-based reference envelopes — not photographs of printed parts or live hardware.*

---

## 1. Architecture, Envelopes & Printer Bed Assessment

No hardware component is shrunk to fit a printer bed. The `32°` screen tilt and shallow console footprint are a reversible CAD proposal (`cad/parameters.json` is the single authoritative parameter source).

| Assembly / Part (`R1` / `R2` ID) | Actual Exported Bounds (`W × D × H mm`) | Snapmaker U1 (`270 × 270 mm`, primary) | Bambu Lab A1 mini (`180 × 180 mm`, **dimension assessment only — no A1 slices**) |
| --- | --- | --- | --- |
| **Assembled Console** (`TR1` + `SP1` + `4× SP2`) | **`260.00 × 250.45 × 146.90`** | Prints across 3 supportless U1 plates | Exceeds `180 mm` unsplit; split design pending |
| **Control Tray** (`TR1 R1`, [`control_tray.stl`](print/control_tray.stl)) | **`260.00 × 240.00 × 54.00`** | **Fits UNSPLIT** (`X[5.5..265.5]`, `Y[16..256]`) · `Supports OFF` | **Exceeds `180 mm`** (split pending; no A1 slice) |
| **5-Piece Screen Pod Shell** (`SP1 R1`, [`screen_pod.stl`](print/screen_pod.stl)) | **`216.00 × 145.50 × 38.80`** *(incl. tongues & ID; `216 × 134` bezel body)* | **Fits UNSPLIT** w/ all 4 `SP2L/R` bars on one plate · `Supports OFF` | **Exceeds `180 mm`** (`192.96 mm` glass; split pending; no A1 slice) |
| **Rear M3 Clamp Bars** (`2× SP2L R1` + `2× SP2R R1`) | **`49.6 × 15.6 × 5.6`** / **`46.6 × 15.6 × 5.6`** | Prints flat on Stage 2B & Stage 1B · `Supports OFF` | Dimension `≤ 180 × 180 mm` (no A1 slice) |
| **Control Carriers & Clips** (`KNC R1`, `PAD R1`, `CLP R2`) | `29.8×45.0×14.0` / `55.2×27.3×11.8` / `29.2×22.7×2.5` | Prints flat on Stage 1A & Stage 2C · `Supports OFF` | Dimension `≤ 180 × 180 mm` (no A1 slice) |

### Key Mechanical Load & Serviceability Paths (Modeled in CAD; Physical Fit Pending)
1. **5-Piece Rear-Loading Screen Pod (`1× SP1 R1` + `2× SP2L R1` + `2× SP2R R1`) & Designed Metal-Standoff Load Path:** `SP1 R1` has an unobstructed full-size `193.96 × 111.76 mm` (`R8.39`) rear cavity (`+0.50 mm/side` modeled clearance around the `192.96 × 110.76 mm` touch cover glass) backed by a `3.0 mm` front protective lip (`186.96 × 104.76 mm` opening; `16.0 mm` L/R, `8.0 mm` T, `10.0 mm` B clear of the `154.88 × 86.72 mm` active area). Using the dimension-based cover-glass + rear-PCB envelope, modeled discrete-sampled rear insertion along `-Y_scr` reports `0.000 mm³` overlap across `6` poses (`0..85 mm`); separately, an axis-aligned bounding-box (AABB) check confirms all `843` placed vendor STEP leaves fall inside the open rear cavity (`18.4 mm` rear plenum margin). After seating the display, `2× SP2L R1` + `2× SP2R R1` drop into indexed rear perimeter ledges (`0.000 mm³` modeled across `5` poses `0..50 mm`), establishing a designed metal-standoff-to-perimeter load path (`4× M3 × 8 mm` into factory bracket standoffs; `4× M3 × 12 mm` into `SP1 R1` `11 mm` outer walls). **Actual cover-glass stress, factory standoff thread depth/engagement, and physical fit remain pending — stop physical testing immediately if cover glass is stressed or screws bottom out.**
2. **Independently Removable Screen Pod Lock:** Flat-printed bottom tongues (`X = ±86 mm`) engage `TR1 R1`'s `32°` saddle pockets (`+0.40 mm/side` slip), positively locked against pull-out by `2× M3 × 16 mm` side cheek bolts threading coaxially (`0.000 mm` offset) into `2×` drop-in captive `M3` hex nuts in `SP1 R1`'s side walls (`X_scr = ±101.5 mm`, no heat-set tool required). Modeled discrete-sampled rigid pod extraction along `+Z_scr` clears `TR1 R1` + all controls, knob caps, `#5743` STL, and Qwiic plugs (`0.000 mm³` across `7` poses `0..140 mm`).
3. **Truthful 6-Station `opentoy-modmount-v0.1` Reconfiguration:** `TR1 R1` directly reuses canonical `modmount_v02.scad` geometry (`0.000 mm³` solid-Boolean difference on `CLP R2` clip, `MM1 R1` `3×3` bay features, and `KNC R1` / `PAD R1` central mating feet). Positive V-detent clip locking is designed at **6 designed lock stations** (physical PLA retention/qualification pending): `Station J` (`-88, 56`, reserved for future `COM-15168`), `K1` (`-24, 88`), `K2` (`+32, 88`), `K3` (`+88, 88`), `Station SP` (`-24, 32`, spare designed lock station fitting `≤ 32 mm` wide carriers when `PAD R1` occupies `GP`), and `Station GP` (`+32, 32`). Interstitial `8.0 mm` North-keyed bosses provide alignment/indexing only and do not lock a carrier without V-keeper lugs.
4. **Full Serviceability & Electrical Boundaries (Electrical design PENDING):**
   - **Modeled discrete-sampled plug/card clearances (`0.000 mm³`, not continuous collision or physical cable proof):** Dual USB-C (`Type_C1` UART1 + `Type_C2` native USB, conservative assumed `41 × 12.4 × 6.8 mm` plug + strain relief along `-X`, `0..45 mm`); `H1` `HY2.0-4P` rear plug (`10.5 × 6.5 × 20 mm` along `+Y`, `0..22 mm`); `SD1` microSD card (`11.5 × 1.4 × 15 mm`) + `16 × 9 × 20 mm` finger pinch block along `-Z` (`0..18 mm`); top-rear `K1 RESET / K2 BOOT / SW1` slot; and all 4 `+Y` `JST-SH` Qwiic plugs (`6.2 × 8.0 × 3.8 mm`, `0..15 mm`) behind `K1..K3` and `#5743` `CONN3`.
   - **Reserved Rear Accessory Bus / `3.3 V` Distribution Bay (`132 × 44 × 39 mm` behind pod + `132 × 48 × 7 mm` under-pod cable plenum):** Three same-address `ABX00107` knobs require isolation (`TCA9548A` does **not** isolate upstream `CH422G` `0x38–0x3B` writes); `H1` `HY2.0` (`1=VCC, 2=GND, 3=SDA, 4=SCL`) vs Qwiic `JST-SH` (`1=GND, 2=3V3, 3=SDA, 4=SCL`) power-pair crossover requires a verified adapter with `H2 = 3.3 V`. **No servo motors inside deck; no motor power through Qwiic/display rails.**

---

## 2. Saved U1 G-Code Layer Inspection & Verification

| Stage 1A & 1B Saved U1 G-Code Audit (`Supports OFF`) | Stage 2 Full Console Saved U1 G-Code Audit (`Supports OFF`) |
| --- | --- |
| [![Saved U1 G-code nozzle-centerline audit for Stage 1A and Stage 1B fit plates](verification/u1-gcode-fit-plates.png)](verification/u1-gcode-fit-plates.png) | [![Saved U1 G-code nozzle-centerline audit for Stage 2 full U1 TR1 and SP1+SP2 plates](verification/u1-gcode-prototype-plates.png)](verification/u1-gcode-prototype-plates.png) |

All five `.gcode.3mf` archives in [`print/u1-sliced/`](print/u1-sliced/) were sliced with `Snapmaker Orca` (`Snapmaker U1 (0.4 nozzle)` · `0.20mm Standard @Snapmaker U1 (0.4 nozzle)` · `Generic PLA @U1 0.4 nozzle`), audited for MD5 integrity, zero private path leaks, and raw STL triangle/solid manifoldness, verified via `--info`, and read back directly from disk (`d3D = 0.21 mm` exact half-nozzle match to 3D STL bounds, `0.0 mm` support & brim extrusion, embossed `R1`/`R2` label toolpaths verified on every plate). See [`verification/slicer-verification.json`](verification/slicer-verification.json).

---

## 3. Provenance, Manufacturer-Sourced Dimensions & Assumptions

| Component | Source, Revision & License | Manufacturer-Sourced Dimensions (`mm`) | Explicit Assumptions / Unresolved Physical Gaps |
| --- | --- | --- | --- |
| **Waveshare `ESP32-S3-Touch-LCD-7` VER1.2 (SKU `27078`)** *(NOT 7B/7C, NOT bare LCD)* | [`hardware/waveshare-7/sources.json`](../../../hardware/waveshare-7/sources.json) · Touch ZIP (`SHA-256 d0d947c6...`) is **linked-only** (no embedded license; kept outside Git). Public repo uses dimension-based envelopes; optional local STEP leaf AABB check verified all `843` leaves. | Cover lens `192.96 × 110.76` (`4× R7.89`); active `154.88 × 86.72`; bracket `165.40 × 97.60`; rear PCB `106.02 × 73.02 × 1.60`; **STEP-placed total depth `18.40 mm`** (not `8.50 mm` PDF note); 4× asymmetric outer M3 standoffs `(-61.61/+64.59, +32.78/-32.87)`. | Vendor touch STEP lacks embedded PCB revision string vs physical `VER1.2`; glass tolerance, real connector overmolds, and factory M3 standoff thread depth remain **untested physically**. |
| **3× Arduino Modulino Knob (`ABX00107`)** | Official [ABX00107 datasheet p.9](https://docs.arduino.cc/resources/datasheets/ABX00107-datasheet.pdf) (`SHA-256 9482a5c4...`, linked-only). | PCB `41.00 × 25.36 × 1.60 (±0.2)`, `4× Ø3.2` holes (`32 × 16` centers), shaft center `(20.50, 12.68)`, `Ø6.00`, D-flat `4.50`, tip `5.00`, PCB-to-shoulder `4.50`, dual `±41 mm` JST-SH ports. | Datasheet p.9 omits total shaft height and cap size; encoder body (`6.5 mm`), shaft (`18.0 mm`), and `Ø22 × 13.5 mm` caps are **explicitly illustrative** pending physical measurement. |
| **Adafruit Mini I2C Gamepad QT (`#5743`)** | Mirrored official [`5743-mini-gamepad-qt.step`](../../../hardware/qwiic-oled/source/5743-mini-gamepad-qt.step), `.stl`, `.brd`. | PCB `50.80 × 22.86 × 1.57`, STEP height `13.07` (nominal `14.5`), `4× Ø2.5` holes (`45.72 × 17.78`), `+Y` `CONN3` JST-SH. | Underside pin clearance (`3.6 mm` standoffs) & front-lower clip pinch feel remain **untested physically**. |
| **Future SparkFun `COM-15168`** *(RESERVED ONLY)* | Official EAGLE [`Qwiic_Joystick.brd`](../retro-mini/proposals/accessories-v0.1/source/vendor/Qwiic_Joystick.brd) (`blob 192ada42...`). | Full elongated PCB `25.40 × 50.80 × 1.60`, `6× Ø3.302` holes (`x=2.54/22.86`, `y=2.54/27.94/48.26`), joystick `(12.70, 12.70)`, `±X` Qwiic `J1/J4` at `y=38.10`. | Translucent reservation ONLY (`Ø25` cap, `Ø46` sweep, `Ø54` halo, `±14 mm` side plugs); not installed hardware. |
| **ModMount Interface (`opentoy-modmount-v0.1`)** | Canonical [`modmount_v02.scad`](../modular-accessory-mounts/revisions/v0.2/cad/modmount_v02.scad) (MIT). | `8.0 / 16.0 mm` grid, `0.000 mm³` solid-Boolean equivalence on `CLP R2`, `MM1 R1` bay, and `KNC`/`PAD` feet. | Physical PLA clutch force, wear, and cycling fatigue remain **Not tested**. |

---

## 4. Portable Reproduction Pipeline & Prerequisites (From Repository Root)

### Verified Tool & Python Prerequisites
- **Python `3.11+`** with `numpy` (`1.26+`) and `Pillow` (`10+`) — e.g. `python3 -m pip install numpy pillow` (or via `uv run --with numpy --with pillow ...`).
- **OpenSCAD `2026.03.16`** (or compatible `2024+` Manifold-enabled CLI) on `PATH` (`openscad`).
- **Snapmaker Orca `2.2.4` (`Snapmaker_Orca` CLI)** installed with stock `Snapmaker U1 (0.4 nozzle)` and `Generic PLA @U1 0.4 nozzle` profiles (for `slice_verify.py`).
- **Blender `5.1.1`** (or compatible `4.x/5.x` headless CLI) on `PATH` (`blender`, for `render_views.py`).
- **Optional independent container manifold check:** `trimesh`, `manifold3d`, `scipy` (e.g. `uv run --with trimesh --with manifold3d --with scipy ...`).
- **Optional local Waveshare STEP AABB check (`--waveshare-json`):** The raw vendor `ESP32-S3-touch-lcd-7.stp` carries no embedded license and is kept outside Git. Running `build_and_verify.py` without `--waveshare-json` executes all public CAD, mesh, ModMount, display-envelope route, plug/card, station, and fail-closed CSG regression checks cleanly; passing `--waveshare-json <local-placed-leaves.json>` additionally runs the `843`-leaf STEP AABB bounds check against `SP1 R1`'s open rear cavity.

```sh
# 1. Sync authoritative parameters.json -> parameters_gen.scad, export all 11 print STLs + 21 sim STLs,
#    and run full P1/P2 topology, fail-closed CSG, ModMount Boolean equivalence, display-envelope & plug checks
python3 projects/3d-printed-designs/retro-command-deck/source/build_and_verify.py
# Optional (if you extracted a local waveshare_7_placed.json from the vendor STEP outside Git):
# python3 projects/3d-printed-designs/retro-command-deck/source/build_and_verify.py --waveshare-json /path/to/waveshare_7_placed.json

# 2. Build neutral .3mf plates, slice & save Snapmaker U1 Generic PLA .gcode.3mf plates,
#    read back & audit saved G-code layers, and render G-code inspection sheets
python3 projects/3d-printed-designs/retro-command-deck/source/slice_verify.py

# 3. Render all 4 annotated Blender 5.1.1 studio views
python3 projects/3d-printed-designs/retro-command-deck/source/render_views.py

# 4. Build offline GitHub Pages viewer bundle and inspect locally on loopback (127.0.0.1)
VIEWERS_DIR=$(mktemp -d)
python3 tools/build_interactive_viewers.py --output "$VIEWERS_DIR"
python3 -m http.server 8768 --bind 127.0.0.1 --directory "$VIEWERS_DIR"
# Open http://127.0.0.1:8768/retro-command-deck/
```
