# Retro Mini — Waveshare RLCD 4.2 enclosure

[3D printed designs](../README.md) · [Waveshare RLCD 4.2 project](../../waveshare-rlcd-4.2/README.md) · [RLCD 4.2 hardware](../../../hardware/waveshare-rlcd/README.md) · [Modular faceplates (`v0.1`)](modular-covers-v0.1/README.md) · [Internal I2C accessories proposal (`v0.1`)](proposals/accessories-v0.1/README.md)

Enclosure CAD record and versioned successor modules for the **Retro Mini** desk console (`Waveshare ESP32-S3-RLCD-4.2`, Adafruit `#5743` mini gamepad, SparkFun `COM-15168` Qwiic joystick).

> [!IMPORTANT]
> **Dated physical & CAD state (`2026-12-03`):**
> - **Active printed base (`2026-12-02`):** **`07` `Retro-Mini-Original-Unibody-Rounded`** remains the current unibody base (`SHA-256` `710243468fe371c1...`, unmodified).
> - **Historical one-piece cover (`2026-12-02`) & `2026-12-03` owner physical report:** Print **`08` `Retro-Mini-Rounded-Front-Cover`** was printed and assembled on `2026-12-02`, but owner physical testing reported on **`2026-12-03`** established that `08` **does not fully seat**, **`X/Y/A/B` sit flush with the enclosure without adequate finger access/travel**, and **the smaller buttons (`Start`/`Select`) require a tool** (gamepad connector/body interference is a suspected contributor, not a confirmed physical diagnosis). `08` is preserved unchanged as a recoverable baseline; no print downloads are published for `08`.
> - **New modular faceplate architecture (`v0.1`, `2026-12-03`, CAD-only / unprinted):** [`modular-covers-v0.1/`](modular-covers-v0.1/README.md) proposes replacing the one-piece `08` cover with **two independent, interchangeable cover candidates** fitting the unchanged `07` base — [`Retro-Mini-Screen-Cover-v0.1`](modular-covers-v0.1/README.md) and [`Retro-Mini-Lower-Control-Cover-v0.1`](modular-covers-v0.1/README.md) (plus an unlabeled `Dev-Blank` lower cover variant) — with an enlarged open cutout clearing the entire `#5743` gamepad PCB, `CONN3` JST-SH connector, and finger travel envelope. Printable `.stl` exports are provided in [`modular-covers-v0.1/print/`](modular-covers-v0.1/print/) for physical qualification; **printed seating, clip retention/life, and control feel remain unverified until printed**.
> - **Historical fit gauges (`01`–`06` & `Retro-Mini-Hybrid-v01`):** Earlier test prints (`05` short pinned seats, `06` tall control through-pins, and the 6-part screw-assembled Hybrid v0.1) are superseded development tests, not current hardware.

---

## Frozen editable baseline CAD (`reference/`, `mm`)

All assembled coordinates are in millimeters (`+X` right, `+Y` rear, `+Z` up; desk base at `Z = 0.0 mm`, interior rear floor top at `Z = 4.20 mm`). Unmodified owner STEP files and provenance hashes are recorded in [`reference/sources.json`](reference/sources.json). **No `.stl`, `.3mf`, or `.gcode` files are published in `reference/`.**

| Part | File | Bounds (`X × Y × Z`, `mm`) | SHA-256 (first 16 hex) | Role and status (`2026-12-03`) |
| --- | --- | --- | --- | --- |
| **`07` Rounded original unibody** | [`Retro-Mini-Original-Unibody-Rounded.step`](reference/cad/Retro-Mini-Original-Unibody-Rounded.step) | `130.0 × 128.0 × 106.59` (`X -65..65`, `Y 5..133`, `Z 0..106.59`) | `710243468fe371c1` | **Active base.** Rail-mounted `60°` screen uprights, `12°` angled left/right control seats, `4.20 mm` base slab, `16 mm` base / `8 mm` upper quintic corners, open rear bay. |
| **`08` Curved front cover (historical)** | [`Retro-Mini-Rounded-Front-Cover.step`](reference/cad/Retro-Mini-Rounded-Front-Cover.step) | `129.0 × 106.40 × 102.94` (assembled pose) | `334da04cfbc19790` | **Frozen historical baseline.** `2026-12-03` owner report: incomplete seating, flush `X/Y/A/B`, tool-only small buttons. Retained for comparison/recovery; see [`modular-covers-v0.1/`](modular-covers-v0.1/README.md). |
| **`07 + 08` Assembled reference** | [`Retro-Mini-Rounded-Assembly.step`](reference/cad/Retro-Mini-Rounded-Assembly.step) | `130.0 × 129.87 × 119.28` (`2` solids) | `194c28973d0db78b` | Historical two-solid reference compound (`07 + 08`, electronics omitted; not a single print). |

### Construction provenance and regeneration limits of `07` / `08`

Treat the three STEP files in [`reference/cad/`](reference/cad/) as **frozen editable B-rep geometry**, not outputs of a portable generator in this repository:

- In the `2026-12-02` design session (`Open CASCADE STEP processor 7.8` / `FreeCAD`), Print `07` (`rounded-original/build.py`, SHA-256 `9a41b5ce...`) cut quintic corner transitions from an intermediate Print `03` solid (`Retro-Mini-Unibody-Fit-Test.step`) not archived on `main`.
- Print `08` (`rounded-original/front.py`, SHA-256 `61a69cf1...`) intersected control apertures from an earlier CadQuery `Retro_Mini_Hybrid.step` solid and checked static clearances against local copies of Adafruit `#5743` and Waveshare `RLCD-4.2` V2. Canonical public hardware mirrors live under [`hardware/qwiic-oled/`](../../../hardware/qwiic-oled/README.md) and [`hardware/waveshare-rlcd/`](../../../hardware/waveshare-rlcd/README.md).

---

## Versioned successor modules & internal proposals (CAD-only, unprinted)

- **[Modular Faceplate System `v0.1` (`modular-covers-v0.1/`)](modular-covers-v0.1/README.md)** — Parametric FreeCAD source, shared [`INTERFACE.md`](modular-covers-v0.1/INTERFACE.md) & [`interface-spec.json`](modular-covers-v0.1/interface-spec.json), reviewed CAD-only printable `.stl` and `.step` exports, and studio renders for the independent **Screen Faceplate** and **Lower Control Faceplate** (`Labeled` + `Dev-Blank`) fitting unchanged `07`.
- **[Internal I2C Accessories Layout Proposal `v0.1` (`proposals/accessories-v0.1/`)](proposals/accessories-v0.1/README.md)** — Source-backed EAGLE geometry extraction, reference/candidate Zone R clearance study (candidate `#4503` IMU, candidate `ROB-17590` with owner-confirmed factory-attached LRA, unknown `"MP BPM 3090"` pressure placeholder), right-edge microSD/USB-C service keepouts, and exact `Z = 4.20 mm` rear-floor datum for the separate reusable pop-in mount-system design task.
