# Delsarte Nine-Gaze Giant Eye (v2.0.0) — Sources & Reconstruction Provenance

This project renders **one giant stationary 1886 eyeball** filling the `800 × 480` Spectra 6 (`ED2208`) e-paper rim-to-rim with **exact nine gaze positions** (`3 × 3` Chart VIII attitudes), where only the pupil/iris moves inside the stationary eye linework (`0` pixels changed outside the registered sclera aperture across all 9 unpacked frames).

## Primary Source Plate

| Field | Value |
| --- | --- |
| **Title** | *Chart VIII: Attitudes of the Eyeball* |
| **Author / Book** | Genevieve Stebbins, *Delsarte System of Dramatic Expression* |
| **Publisher / Year** | New York: Edgar S. Werner, 1886 |
| **Illustrator / Engraver** | **Uncertain / undocumented** in the 1886 edition |
| **Rights** | Public domain (published 1886) |
| **Local File** | `artwork/delsarte-1886-eyeball-plate.jpg` (`582 × 765`, SHA-256 `529a3f0ca4e52d56ad4583c915ea7ee37dfbec19f887411217e8f34d0b223d57`) |

## Registered Reconstruction & Reconciliation (`slide 13/17`)

- **Stationary eye frame:** Derived directly from center cell `[1,1]` (`Normo-normal`, reconciling prior `slide 13/17` of the 17-slide deck). Eyelids, brow crease, caruncle, outer lash tail, crop, and scale stay pixel-identical across all 9 states.
- **Iris/pupil isolation & sclera reconstruction:** The authentic 1886 `Normo-normal` iris/pupil engraving is isolated at supersampled scale, its small upper sliver obscured by the upper eyelid is symmetrically reconstructed from the unobstructed shadow-free lower hemisphere of the same iris, and the small obscured sclera behind the original center iris is cleaned to archival white.
- **Nine registered gazes (`0..8`, row-major `3 × 3`):** Up-Left (`Excentro-excentric`, `09/17`), Up-Center (`Normo-excentric`, `10/17`), Up-Right (`Concentro-excentric`, `11/17`), Left (`Excentro-normal`, `12/17`), Center (`Normo-normal`, `13/17`), Right (`Concentro-normal`, `14/17`), Down-Left (`Excentro-concentric`, `15/17`), Down-Center (`Normo-concentric`, `16/17`), Down-Right (`Concentro-concentric`, `17/17`).
- **Layered SVG master:** `artwork/delsarte-peeking-master-reconstruction.svg` is explicitly labeled a **RECONSTRUCTED LAYERED MASTER** (not an original 1886 vector artifact).
