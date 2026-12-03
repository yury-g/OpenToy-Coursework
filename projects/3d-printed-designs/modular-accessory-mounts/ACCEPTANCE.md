# Physical Print & Bench Acceptance Sheet — OpenToy ModMount v0.1

- **Status:** **NOT YET EXECUTED ON PHYSICAL HARDWARE** (CAD, mesh, interference, and headless Snapmaker Orca U1 slicer checks completed `2026-12-03`; physical PLA print, retention cycling, and live bench tests remain pending).
- **Safety stop rule:** **Stop immediately** if any part forces a mating surface, causes stress whitening or layer delamination, contacts PCB solder joints/components, squeezes a battery pouch/cell, or presses on the `G1040003D` LRA motor can. Do **not** actuate motors or connect unverified hardware until dry mechanical checks pass.

---

## 1. Recorded Print Metadata (Fill In Before Inspection)

| Field | Target Reference | Actual Print Record |
| --- | --- | --- |
| **Date & Operator** | Sole authorized hardware operator | `____________________` |
| **Printer & Firmware** | Snapmaker U1 | `____________________` |
| **Nozzle & Layer Height** | `0.40 mm` nozzle · `0.20 mm` initial & normal layers | `____________________` |
| **Filament Brand / Type / Lot** | Ordinary PLA (note color, brand, dry state; [Prusa PLA limits](https://help.prusa3d.com/article/pla_2062)) | `____________________` |
| **Walls / Infill / Supports / Brim** | `4` wall loops · `20%` infill · **Supports OFF** · **Brim OFF** | `____________________` |
| **Ambient Lab Temp (`°C`)** | Room temperature (`~20–25 °C`; note PLA softens near `~55–60 °C`) | `____________________` |

---

## 2. Stage 1 — Mating Tolerance Coupons & Comparator (`Print First`)

Print [`print/first-print-coupons.3mf`](print/first-print-coupons.3mf) (or individual STLs: `coupon_substrate_3x3.stl`, `coupon_foot_T1_tight.stl`, `coupon_foot_T2_nominal.stl`, `coupon_foot_T3_loose.stl`, `3× modmount_clip.stl`, plus `duplo_comparator_base_2x2.stl` & `duplo_comparator_plate_2x2.stl`).

- [ ] **First-layer & mating edge inspection:** Confirm zero elephant-foot ridge inside the `45°` female corner sockets, `ModMount LockClip` T-slots, or `±X` V-keeper grooves; measure outer width of `coupon_substrate_3x3` (`target 32.00 ± 0.15 mm`) and `modmount_clip` arm thickness (`target 1.30 ± 0.08 mm`, height `2.10 ± 0.08 mm`).
- [ ] **Clip slide-in (`+Y_bay` North mouth) & pinch stroke check:** Slide `modmount_clip` into each foot coupon (`T1`, `T2`, `T3`) from **`+Y_bay`** until the central tongue nibs click into the captive dimples. Squeeze the `-Y` paddles inward (`~1.40 mm/side` release stroke → `0.60 mm/side` hook retraction; `1.84 mm/side` internal travel stop) and confirm smooth elastic return with **zero whitening or layer cracking**.
- [ ] **Orientation key rejection (`90° / 180° / 270°`):** Offer `T2` foot rotated `90°`, `180°`, and `270°` against `coupon_substrate_3x3` (`N ▲`). Confirm the North boss noses hold the foot proud (`> 1 mm` gap) and prevent latching without forcing.
- [ ] **Select best tolerance (`T1 = 0.12 mm`, `T2 = 0.20 mm`, `T3 = 0.28 mm` per-side):**
  - Seat each foot aligned `0°` (`▲` to `N ▲`). Record XY play at rest and seating/pinch-release feel:
    - `T1 (0.12 mm/side · 0.24 mm diametral)`: `[ ] Go  [ ] Binds  XY play: ______ mm`
    - `T2 (0.20 mm/side · 0.40 mm diametral)`: `[ ] Go  [ ] Loose  [ ] Binds  XY play: ______ mm`
    - `T3 (0.28 mm/side · 0.56 mm diametral)`: `[ ] Go  [ ] Loose  XY play: ______ mm`
  - **Force gauge measurement *(optional, if push/pull gauge available)*:** Straight push-in latch force `______ N`; unpinched `45°` V-detent pull-out threshold (stop before damage; note V-detent cams inward under high pull rather than deadbolting) `______ N`; pinched (`1.40 mm/side`) lift-out drag `______ N` (`target < 1 N`).
- [ ] **Side-by-side comparator (`cfinke/LEGO.scad` `duplo` `2 × 2`):** Measure mated height (`ModMount v0.1` `~8.4 mm` w/ `2.2 mm` slab vs `duplo` comparator `~12.2 mm`) and compare two-finger pinch release vs friction pry-off.

---

## 3. Stage 2 — Proposed Cycling, Dwell & Dummy-Mass Inversion Protocol

*(Proposed engineering evaluation tests — passing these bench checks does **not** certify ordinary PLA for elevated temperatures or long-term structural fatigue.)*

- [ ] **Dummy-mass inverted retention (`BEFORE live PCBs`):** Tape a non-conductive `15–25 g` dummy mass (e.g., coins/washers) onto the selected coupon foot, latch onto `coupon_substrate_3x3`, invert `180°` (`-Z_bay` down), and apply gentle handheld wrist shakes. Confirm zero unlatching and zero clip slip.
- [ ] **25-cycle seating & pinch-release check:** Perform `25` insert + pinch-remove cycles using **only** the `±X` carrier pinch paddles. Inspect clip root and V-groove apex under magnification for whitening, wear powder, or permanent set (`measure free span across hooks before/after: ______ mm → ______ mm`).
- [ ] **100-cycle extended wear & clip-swap check:** Continue to `100` cycles on the same `modmount_clip`. Verify positive inverted hold persists; then slide out `modmount_clip` and confirm a fresh clip restores initial feel without reprinting the carrier or substrate.
- [ ] **24-hour retained dwell:** Leave the dummy-loaded coupon latched inverted at room temperature for `24 hours`, then re-check XY play and pinch-release return (`unloaded-at-rest target: zero measurable creep loss`).

---

## 4. Stage 3 — Case-Section Coupons & Candidate Carrier Checks

Print [`print/case-section-coupons.3mf`](print/case-section-coupons.3mf) (`section_retromini_staggered.stl` + vertical `section_dithercam_rear_sole.stl`, **Supports OFF**) and [`print/candidate-carriers.3mf`](print/candidate-carriers.3mf).

- [ ] **Cross-case interchangeability:** Verify the **same** selected foot coupon and candidate carriers (`carrier_imu_4503`, `carrier_haptic_rob17590`, `carrier_pressure_blank_open`) seat and pinch-release cleanly on **both** `section_retromini_staggered` (horizontal print; check Slot C two-leg `dz = 16 mm → +Y` exit path) and `section_dithercam_rear_sole` (vertical supportless print).
- [ ] **Dry board fit (unpowered, after physical SKU & revision confirmation):**
  - **IMU (`#4503` candidate):** Confirm physical PCB matches EAGLE `25.40 × 17.78 mm` outline & `2× Ø2.50 mm` holes; tuck bare `+X_bay` FR4 edge (`y_pcb = 0`) under lip, fasten `2× M2 × 4 mm` screws into blind pilots without flexing PCB, and verify `≥ 2.0 mm` air gap below all `JP1`/`JP2` PTH pins and `SJ1`.
  - **Haptic (`ROB-17590` candidate):** Confirm physical PCB revision, `3× Ø3.048 mm` holes (`H1/H2/H4`), `8.50 × 3.67 mm` isolation slot, and factory `G1040003D` LRA; fasten `3× M2.5 × 4 mm` screws into blind pilots, confirm **zero contact with the LRA motor can** and `M1` PTH solder joints, and confirm flat support at the 4th hole-less corner.
  - **Pressure (`"BMP3090"`):** Keep `carrier_pressure_blank_open` (`PRESS ID? / BLANK ▲`) installed as an empty placeholder until the actual vendor SKU, mounting holes, and barometric port position are identified and measured.
- [ ] **Connector, cable & MicroSD service check:** Plug `100 mm` Qwiic cables (`Adafruit #4210`) into `+Y_bay` / `-Y_bay` receptacles (on `ditherCam` with an `18650` cell installed, populate **rear `+Y_bay` port `CONN3`/`J1` only**); verify finger pinch access on `±X_bay` paddles remains unobstructed, cable loops stay clear of `ditherCam`'s `0..180°` pod sweep and optical/OLED cones, and every individual MicroSD socket (`RLCD SD1` in `body`, plus `XIAO Sense SD` and `Expansion Base J3` on the camera XIAO stack in `pod`) inserts and ejects without removing a carrier or straining a board.
- [ ] **Later authorized live bench checks *(separate hardware session — NOT part of CAD job)*:**
  - Verify IMU `1g` gravity vector & gyro sign repeatability across `5` remove/reseat cycles (`yaw repeatability`).
  - Measure haptic vibration transfer through the `ROB-17590` `H1/H2/H4` standoffs vs false motion/tap triggers on the `#4503` IMU across slots.
  - After identifying the pressure/temperature SKU, measure ambient response time and ESP32-S3 / battery self-heating offset before claiming a vented enclosure mount.
