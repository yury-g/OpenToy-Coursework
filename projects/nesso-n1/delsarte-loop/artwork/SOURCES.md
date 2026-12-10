# Nesso N1 Delsarte Nine-Gaze Giant Eye (`v2.0.0`) — Sources & Shared Master Reuse

Renders **one giant stationary 1886 eyeball** rim-to-rim directly from the canonical *Chart VIII: Attitudes of the Eyeball* plate (`delsarte-1886-eyeball-plate.jpg`, Genevieve Stebbins, *Delsarte System of Dramatic Expression*, New York: Edgar S. Werner, 1886; public domain; **illustrator uncertain / undocumented**) at native `240 × 135` using the shared registered master (`tools/delsarte_giant_eye_master.py`, identical to E1002).

- Zero cascaded scaling: `240 × 135` renders directly from the 1886 plate at 2× supersampling.
- Registered invariant: `0` pixel differences outside the fixed sclera aperture across all 9 packed frames (`outside_mask_diff_pixels == 0`).
- Reuses portable 9-gaze metadata from E1002 `manifest.json` (`--e1002-manifest`) and bundles `timeline-export.json`.
