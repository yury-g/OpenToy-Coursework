# Independent release review — December 11, 2026

R1 is ready for an initial physical fit print, not fit-proven. Review used the generated files, actual saved U1 G-code layers and a real Chrome WebGL session.

- **Meshes/containers:** All 11 raw printable STL types are watertight positive volumes in an independent trimesh check. All 10 portable/sliced 3MF archives match the placed STL solids (maximum numerical symmetric-difference residual 0.000462 mm³); archive transforms, object counts, U1 profiles and saved G-code MD5 checked. See [container readback](independent-container-audit.json).
- **Layers:** Visually inspected saved toolpaths for first layers, carrier bridges, clip slots, embossed IDs, screen lip, rear cavity, clamp holes, captive nut slots and tray saddles. Supports and brim are disabled in all five U1 slices. No physical bridging/adhesion result is claimed.
- **Browser:** Loaded 30 CAD meshes, exercised both fit plates, part selection, pinch/lift and screw-release gates, rear display removal, automatic service animation and seated reset. No captured JS errors/warnings. Downloaded Stage 1A through the actual link and matched SHA-256 to the saved archive. See [browser record](independent-browser-review.json).
- **Review fixes:** Closed blocked rear display loading, carrier mesh degeneracy, overly broad fastener motion, unreleased clip lifting, and overstatements of glass loading/continuous clearance. CAD error handling now rejects syntax errors, failed assertions, unknown modules and missing includes; intentional empty intersections remain accepted. Negative blocker geometry is detected by the clearance suite.
- **Limits:** Display routes use dimension-based hardware envelopes at sampled poses; the separate 843-leaf vendor check compares bounding boxes. Physical thread depth, glass stress, knob height, plug overmolds, retention force, fatigue and fit are untested. A1 mini assessment is dimensional only; full tray/pod split and A1 slices remain pending.

Start with [PRINT-FIRST](../PRINT-FIRST.md), then record actual specimen/printer/material results before committing to the full console.
