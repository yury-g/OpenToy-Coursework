# Physical Print & Bench Acceptance Sheet — OpenToy ModMount (`v0.2` · `R2` Parts)

- **Status:** **NOT YET EXECUTED ON PHYSICAL HARDWARE** (CAD, mesh, interference, `R2` character toolpaths, and headless CLI slicing on both **Snapmaker U1** and **Bambu Lab A1 mini** completed `2026-12-03`; physical PLA print, visual text legibility, retention cycling, and dry board checks remain pending).
- **Interactive companion:** Record per-specimen bench results locally and export JSON in the [3D Fit-Test Dashboard (`/modmount/`)](https://yury-g.github.io/OpenToy-Coursework/modmount/) ([offline source](viewer/index.html) · [`revisions/v0.2/part-ids.json`](revisions/v0.2/part-ids.json)). Every physical test starts **Not tested**; a pass applies **only** to the recorded specimen, exact `R2` part revision/STL hash, printer profile, and PLA lot.
- **Safety stop rule:** **Stop immediately** if any part forces a mating surface, causes stress whitening or layer delamination, contacts PCB solder joints/components, squeezes a battery pouch/cell, or presses on the `G1040003D` LRA motor can. Complete dry coupon tests before any live-board fit; **never** actuate motors or run firmware actions during mechanical fit checks.

---

## 1. Recorded Print & Specimen Metadata (Fill In Before Inspection)

| Field | Target Reference | Actual Print Record |
| --- | --- | --- |
| **Date & Operator** | Sole authorized hardware operator | `____________________` |
| **Part Revision & Interface** | `R2` parts (`revisions/v0.2/`) · interface `opentoy-modmount-v0.1` | `____________________` |
| **Printer & Profile** | Snapmaker U1 (`270×270`) **or** Bambu Lab A1 mini (`180×180`) | `____________________` |
| **Nozzle & Layer Height** | `0.40 mm` nozzle · `0.20 mm` initial & normal layers | `____________________` |
| **Filament Brand / Type / Lot** | Ordinary PLA (record brand, color, spool/lot, dry state; [Prusa PLA limits](https://help.prusa3d.com/article/pla_2062)) | `____________________` |
| **Walls / Infill / Supports / Brim** | `4` wall loops · `20%` infill · **Supports OFF** · **Brim OFF** | `____________________` |
| **Specimen Copy ID** | Distinguish `3× CLP R2` copies (`Clip #1` / `Clip #2` / `Clip #3`) | `____________________` |
| **Ambient Lab Temp (`°C`)** | Room temperature (`~20–25 °C`; ordinary PLA softens near `~55–60 °C`) | `____________________` |

---

## 2. Primary — Stage 1 First-Print Tolerance Coupons & Comparator (`Print First`)

Print [`revisions/v0.2/print/first-print-coupons-v02.3mf`](revisions/v0.2/print/first-print-coupons-v02.3mf) (`SUB R2`, `FT1 R2`, `FT2 R2`, `FT3 R2`, `3× CLP R2`, `DB2 R2`, `DP2 R2` — fits both `180 × 180 mm` A1 mini and `270 × 270 mm` U1).

- [ ] **Step 1 — First-layer, mating edge & `R2` ID inspection:** Confirm molded codes (`SUB R2`, `FT1..3 R2`, `CLP R2`, `DB2 R2`, `DP2 R2`) are present without detached fragments, and confirm zero elephant-foot ridge inside the `45°` female corner sockets, `CLP R2` T-slots, or `±X` V-keeper grooves. Measure `SUB R2` outer width (`target 32.00 ± 0.15 mm`) and `CLP R2` spring beam thickness (`target 1.30 ± 0.08 mm`, central spine `2.10 mm` + `0.40 mm` ID).
- [ ] **Step 2 — `CLP R2` slide-in (`+Y_bay` North mouth) & pinch stroke check:** Slide `CLP R2` (`Clip #1`) into each foot coupon (`FT1 R2`, `FT2 R2`, `FT3 R2`) from **`+Y_bay`** until the central tongue nibs click into the captive dimples. Squeeze the `-Y` paddles inward (`~1.40 mm/side` release stroke → `0.60 mm/side` hook retraction; `1.84 mm/side` internal travel stop) `5` times and confirm smooth elastic return with **zero whitening or layer cracking**.
- [ ] **Step 3 — Orientation key rejection (`90° / 180° / 270°`, zero force):** Lightly offer `FT2 R2` rotated `90°`, `180°`, and `270°` onto `SUB R2` (`N ▲`) **without pressing hard**. Confirm the North boss noses hold the foot proud (`> 1 mm` gap) and prevent V-hook latching.
- [ ] **Step 4 — Select best tolerance (`FT1 R2 = 0.12 mm`, `FT2 R2 = 0.20 mm`, `FT3 R2 = 0.28 mm` per-side) & compare `16 mm` comparator:**
  - Seat each foot aligned `0°` (`▲` to `N ▲`) pressing by the outer rim. Record XY play at rest and two-finger pinch lift-out feel:
    - `FT1 R2 (0.12 mm/side · 0.24 mm diametral)`: `[ ] Not tested  [ ] Pass  [ ] Fail/Binds  XY play: ______ mm`
    - `FT2 R2 (0.20 mm/side · 0.40 mm diametral, default)`: `[ ] Not tested  [ ] Pass  [ ] Fail  XY play: ______ mm`
    - `FT3 R2 (0.28 mm/side · 0.56 mm diametral)`: `[ ] Not tested  [ ] Pass  [ ] Fail/Loose  XY play: ______ mm`
  - **Force gauge measurement *(optional, if push/pull gauge available)*:** Straight push-in latch force `______ N`; unpinched `45°` V-detent pull-out threshold (stop before damage; note `45°` V-detent faces cam inward under high pull rather than deadbolting) `______ N`; pinched (`1.40 mm/side`) lift-out drag `______ N` (`target < 1 N`).
  - **Side-by-side comparator (`DB2 R2` + `DP2 R2`):** Measure mated height (`ModMount` `~8.4 mm` w/ `2.2 mm` slab vs `duplo` comparator `~12.2 mm`) and compare two-finger pinch release vs friction pry-off.
- [ ] **Step 5 — Insulated dummy-mass `180°` inversion (`DRY COUPONS ONLY — ZERO ELECTRONICS`):** Tape an **insulated, non-conductive `15–25 g` dummy mass** (e.g., plastic block or fully Kapton/tape-encapsulated weight — **never bare exposed metal coins or washers, which are electrically conductive, and never live PCBs or batteries**) onto the selected foot coupon, latch onto `SUB R2`, invert `180°` (`-Z_bay` down) **over a soft padded surface**, and apply gentle handheld wrist shakes. Confirm zero unlatching and zero clip slip.

---

## 3. Secondary — Extended Cycling, Dwell & Case/Carrier Qualification

*(Secondary engineering checks — passing bench checks on one PLA specimen does **not** certify ordinary PLA for elevated temperatures or long-term fatigue, and does **not** qualify Retro Mini `07` floor attachment.)*

- [ ] **Step 6 — `25`-cycle seating & pinch-release check:** Perform `25` straight-seat + `1.40 mm/side` pinch-remove cycles on `Clip #1` using **only** the `±X` pinch paddles. Inspect clip root and V-groove apex under light for whitening, wear powder, or permanent set (`hook span before/after: ______ mm → ______ mm`).
- [ ] **Step 7 — `100`-cycle extended wear & `CLP R2` swap check:** Continue to `100` cycles on `Clip #1`, re-check insulated dummy-mass inverted hold over soft padding, then slide `Clip #1` out `+Y_bay` and confirm fresh `Clip #2` (`CLP R2`) restores initial feel without reprinting the carrier or substrate.
- [ ] **Step 8 — `24`-hour room-temperature inverted dwell:** Leave the insulated dummy-loaded coupon latched inverted over a soft pad at `20–25 °C` for `24 hours`, then re-check XY play and pinch-release return for ordinary-PLA creep.
- [ ] **Step 9 — Case-section coupons (`RMS R2` / `DCS R2`), dry SKU check & cable/SD corridors:**
  - Print [`revisions/v0.2/print/case-section-coupons-v02.3mf`](revisions/v0.2/print/case-section-coupons-v02.3mf) and [`revisions/v0.2/print/candidate-carriers-v02.3mf`](revisions/v0.2/print/candidate-carriers-v02.3mf) (**Supports OFF**).
  - **Retro Mini (`RMS R2`):** Test the verified two-leg removal path on forward `Slot C` (`BLK R2`) and aft `Slots L/R`: squeeze paddles `1.40 mm/side` → lift **`dz = +16.0 mm`** (`BLK R2` top `30.20 mm < 32.01 mm` crossbar; note `dz = 18 mm` collides) → slide rearward **`+Y_case → 150 mm`**. **Attachment gate:** Existing Retro Mini `07` floor has **`0` holes**; `RMS R2` is a loose geometry coupon whose case attachment remains **unqualified**.
  - **ditherCam (`DCS R2`):** Verify vertical supportless print (`Z_print` up) and straight `+Z_use` pinch removal; when an `18650` cell is installed, populate **rear `+Y_bay` Qwiic port (`CONN3`/`J1`) only**.
  - **Dry board fit (unpowered only, after physical breakout verification; see [`ACCESSORIES.md`](../../waveshare-rlcd-4.2/docs/ACCESSORIES.md)):**
    - `IMU R2` (`#4503` candidate; `Suite 0.2.9` saw compatible ST IMU `0x6A` at `0x6A`): Confirm physical board outline (`25.40 × 17.78 mm`) & `2× Ø2.50 mm` holes before threading `2× M2 × 4 mm` screws; verify `≥ 2.0 mm` air gap below `JP1`/`JP2`/`SJ1`.
    - `HAP R2` (`ROB-17590` candidate; `Suite 0.2.9` saw `DA7280` `0xBA` at `0x4A`): Confirm physical PCB revision, `3× Ø3.048 mm` holes (`H1/H2/H4`), isolation slot, and attached LRA; verify **zero contact with the LRA motor can** and `M1` PTH leads.
    - `BLK R2` (unidentified `BMP390` breakout; `Suite 0.2.9` saw `BMP390` `CHIP_ID 0x60` at `0x77`): Chip ID does **not** identify breakout vendor, outline, holes, or vent — keep `BLK R2` empty until the physical board is measured (do **not** assume Adafruit `#4816`).
  - **Later authorized live bench checks *(separate hardware session — NOT part of CAD/dashboard work)*:** IMU `1g`/gyro reseat repeatability, haptic-to-IMU crosstalk, and barometric self-heating/vent verification.
