# Retro Mini Modular Faceplate Interface Specification (`v0.1`)

[Modular faceplates README](README.md) · [Machine-readable spec (`interface-spec.json`)](interface-spec.json) · [Retro Mini enclosure](../README.md) · [Accessories layout (`v0.1`)](../proposals/accessories-v0.1/README.md)

**Interface ID:** `opentoy-retro-mini-modular-faceplate-interface` (`v0.1`, recorded `2026-12-03`)
**Status:** **CAD-verified, unprinted.** Physical snap force, multi-cycle PLA fatigue life, and seated tolerances require printed qualification on the owner's `07` unibody.

---

## 1. Architectural intent & unchanged `07` baseline

Instead of a single L-shaped front cover (`08`), `v0.1` splits the Retro Mini front enclosure into **two physical, independently removable, interchangeable modules** mounted on the **unmodified `07` `Retro-Mini-Original-Unibody-Rounded`** base (`SHA-256` `710243468fe371c1...`):

1. **Screen Faceplate Slot (`60°` plane):** Conceals the RLCD PCB perimeter, corner screw bosses, and side rails during play while framing the full `84.8 × 63.6 mm` active pixel area and leaving right-edge microSD/USB-C and top buttons accessible. Removing **only** the Screen Faceplate exposes the display slide rails for board removal without disturbing the control deck.
2. **Lower Control / Interface Faceplate Slot (`12°` plane):** Conceals the center chassis bridge and right-side SparkFun Qwiic Joystick PCB/cables while opening the **entire `#5743` gamepad module, `CONN3` JST-SH connector, and finger travel envelope**. Different lower modules (e.g., [`Retro-Mini-Lower-Control-Cover-v0.1`](README.md) with console legends vs [`Retro-Mini-Lower-Control-Cover-Dev-Blank-v0.1`](README.md), or future alternate controller faceplates) swap onto `07` without redesigning or reprinting the Screen Faceplate or base.

No demonstrated chassis interference required modifying `07`; both `07` and historical `08` remain untouched and recoverable.

---

## 2. Shared coordinate datum & inter-module seam

All interface dimensions are defined in millimeters (`mm`) in the canonical `07` assembled frame:

| Datum / Frame | Origin `(X, Y, Z)` (`mm`) | Orientation | Role |
| --- | --- | --- | --- |
| **Case global frame** | `(0.0, 0.0, 0.0)` | `+X` right, `+Y` rear, `+Z` up | Desk bottom at `Z = 0.00 mm`; open `Zone R` accessory floor top at `Z = 4.20 mm`. |
| **Lower Deck local frame** | `(0.0, 3.0, 28.0)` | Rotated `+12.0°` about `+X` | `Z_deck = 0.00 mm` outer cover surface; `Z_deck = -2.60 mm` (`13 × 0.20 mm` layers) inner cover surface; `#5743` seat at `-7.10 mm`; `COM-15168` seat at `-15.60 mm`. |
| **Screen local frame** | `(0.0, 61.6889, 40.4747)` | Rotated `+60.0°` about `+X` | `Z_scr = 0.00 mm` outer bezel surface; `Z_scr = -2.60 mm` inner bezel surface; `07` rail front face at `-17.60 mm`; `07` rail rear face at `-23.00 mm`. |
| **Inter-module crease seam** | `Y_deck ≤ 57.60` vs `Y_scr ≥ 2.00` | `> 4.0 mm` 3D clearance gap | Prevents module-to-module contact and supports the sampled independent cover paths; clip deflection and physical removal remain unverified. |

---

## 3. Slot mating geometry, retention & service corridors

### A. Screen Faceplate Slot (`Retro-Mini-Screen-Cover-v0.1`)

- **Planar seating stop (`-Z_scr`):** Four standoff pads (`Z_scr = -17.55 mm`, `0.05 mm` nominal clearance to `07`'s `Z_scr = -17.60 mm` rail/crossbar face) at `(±52.0, 76.2)` and `(±22.0, 6.8) mm` in `screen_local`.
- **Snap-hook candidate (`4` elastic spring jaws; unprinted):**
  - **Upper outer-rail pair (`X_scr = ±53.55..±55.65`, `Y_scr = 74.20..78.20 mm`):** `2.10 mm` (`5`-wall) arms flex `0.35 mm` outward along `±X` over `07`'s `5.40 mm` upper rail bar and hook behind `Z_scr = -23.00 mm` inside `07`'s upper side windows. Placed strictly above `Y_scr = 74.0 mm` so the right-side microSD corridor (`Y_scr = 55.0..74.0 mm`) is unobstructed.
  - **Lower crossbar pair (`X_scr = ±22.00`, `Y_scr = 1.30..3.40 mm`):** `2.10 mm` arms pass cleanly beneath `07`'s freestanding `Y_scr = 3.50..15.50 mm` crossbar (`X ∈ [-35, +35]`) and hook upward behind `Z_scr = -23.00 mm` (`Z_case ≈ 29.2 mm`, `> 25 mm` above the `Z = 4.20 mm` rear floor and forward of `Zone R`).
- **Linear installation / removal path:** Install along `(0, +0.866, -0.500)`; remove straight outward perpendicular to the `60°` display face along **`+Z_scr = (0, -0.866, +0.500)`** by gently flexing the two upper side tabs outward (`±X`) and lifting off. Sampled from `t = 0..40 mm` with `0.000 mm³` collision against an installed Lower Control Cover.
- **Preserved display & service keepouts:**
  - **Active pixels:** `91.0 × 69.4 mm` (`6 mm` quintic corner) window clears `84.8 × 63.6 mm` across `±1.60 mm` X / `±0.65 mm` Y (`0.000 mm³` occlusion).
  - **Right-edge (`+X`) microSD (`idx 255`) & USB-C (`idx 502`):** Zero side skirt along `Y_scr ∈ [2.0, 74.2] mm`, plus a `1.0 mm` rear-wing thumb bevel at `X_scr > 57.5, Y_scr ∈ [38..73] mm` (`0.000 mm³` overlap with `+X` card travel and plug keepouts).
  - **Top buttons (`BOOT`, `PWR`, `KEY` at `Y_scr = 76.2..79.9 mm`):** Top bezel height trimmed to `Y_scr = 88.6 mm` (`0.000 mm³` overlap with rear-top finger press zone).

### B. Lower Control / Interface Faceplate Slot (`Retro-Mini-Lower-Control-Cover-*`)

- **Underlying PCB support:** Unmodified `07` supports `#5743` (`Z_deck = -7.10 mm`, perimeter walls to `-4.75 mm`) and `COM-15168` (`Z_deck = -15.60 mm`, `Rz(+90°)` tray).
- **Friction-fit candidate (`4` outer tray spring legs; no under-lip hook):** Left (`X_deck = -59.60`, `seat = -7.10`) and right (`X_deck = +58.60`, `seat = -15.60`) jaws at `Y_deck = 23.0` and `40.0 mm`, tuned with `+0.20 mm` axial shoulder clearance (`seat + 2.55 mm` vs `07`'s `seat + 2.35 mm` guide tabs) and printed flat (`Z_deck = 0` on bed) as a proposed print orientation.
- **Linear installation / removal path:** Press straight down along `-Z_deck = (0, +0.208, -0.978)`; remove straight up along **`+Z_deck = (0, -0.208, +0.978)`** by spreading the left/right outer clip legs slightly (`±X`). Sampled from `t = 0..40 mm` with `0.000 mm³` collision against an installed Screen Cover, `#5743` + mated JST-SH plug, and `COM-15168`.
- **Rear accessory isolation:** Rear-most point of Lower Cover is `Y_case ≤ 59.9 mm` (`29.2 mm` forward of `Zone R` `Y ≥ 89.1 mm`; `0.000 mm³` rear-bay intrusion).

---

## 4. Mix-and-match compatibility matrix

| Base | Screen Slot | Lower Control Slot | Compatible? | Independent Install/Remove (Any Order)? | Notes |
| --- | --- | --- | --- | --- | --- |
| **`07` Unibody** | `Screen-Cover-v0.1` | `Lower-Control-Cover-v0.1` (Labeled) | **Yes** (CAD-verified) | **Yes** | Standard configuration: conceals electronics, exposes full `#5743` + verified console labels. |
| **`07` Unibody** | `Screen-Cover-v0.1` | `Lower-Control-Cover-Dev-Blank-v0.1` | **Yes** (CAD-verified) | **Yes** | Clean unlabeled lower deck sharing the exact `v0.1` interface datum. |
| **`07` Unibody** | `Screen-Cover-v0.1` | *(Removed / Open)* | **Yes** (CAD-verified) | **Yes** | Open controller development & Qwiic harness service with RLCD bezel installed. |
| **`07` Unibody** | *(Removed / Open)* | `Lower-Control-Cover-v0.1` or `Dev-Blank` | **Yes** (CAD-verified) | **Yes** | Open RLCD rail slide-out / rear service with control deck installed. |
| **`07` Unibody** | *(Removed / Open)* | *(Removed / Open)* | **Yes** | N/A | Full bare-chassis bench development access. |
| **`07` Unibody** | Historical `08` One-Piece Cover | *(Integral to `08`)* | Historical baseline only | No (single L-shell) | Cannot combine simultaneously with `v0.1` modules; `2026-12-03` owner report noted incomplete seating and flush/tool-only `#5743` buttons. |

## Review limits and retention qualification

The lower cover has four spring legs with nominal **0.185 mm lateral interference** against the existing tray guides. Its nibs sit alongside the guides and do **not** hook underneath them. This is a CAD-only friction-fit candidate. Holding force, PLA creep, repeated removal, and retention during handling remain unverified. A positive snap attachment requires a revised design and printed qualification: the existing guide overhang is only 0.10 mm, and the right-front flare restricts the space underneath.

The screen hooks have nominal 0.30 mm upper-rail and 0.25 mm lower-crossbar engagement. These dimensions establish geometric undercuts, not safe flexure strain, acceptable force, or fatigue life.

Removal checks sample nine rigid poses per module. Only explicitly retained nib solids may intersect the chassis; intersections elsewhere fail the build. Selected RLCD solids (19 of 854), control hardware and service envelopes are checked along these sampled paths. Continuous motion, elastic deformation, cable motion, and actual hand access are not simulated. The compatibility matrix describes this CAD candidate, not physically accepted installation.
