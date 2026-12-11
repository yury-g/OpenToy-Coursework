# Independent release review — December 11, 2026

Physical status: **Not tested**. This review covers digital artifacts and sampled geometry, not printed retention, strength or fatigue.

The review found and closed a protruding hinge-ID/pocket interference and blocked base-screw driver access. The final hinge uses a flush debossed ID and a relocated attachment screw. Lid screws require the documented 75° service pose or folded pose; remove the lid from both hinge feet together before lifting either hinge out of the base.

Final independent checks:

- All eight neutral/sliced 3MF archives reproduce the final placed STL vertices, triangles and solids; solid symmetric difference was zero. Saved U1 machine/PLA settings and G-code MD5 matched.
- An additional five-position assembled-lid removal check included the display reference, straps and installed control envelopes at 75°; no volumetric overlap was found at the sampled positions.
- Final coupon and full-case G-code images were inspected for hinge gaps, bridges, first/top layers, screw access, pockets and printed IDs. The four CAD views were checked; section labels were reflowed and unsupported force claims removed.
- All 78 original R1 artifact files remain byte-identical. Only its README link changed. The hardware inventory retains 251 verified files; local R2 documentation links and text privacy checks pass.

See [geometry](geometry-verification.json), [motion and service](motion-clearance.json), [slicer readback](slicer-verification.json), [coupon layers](u1-gcode-r2-coupons.png) and [full-case layers](u1-gcode-r2-full-console.png).

Important limits: the motion and service checks sample discrete poses; cable space is an assumed corridor rather than a flexible cable simulation. Toolpath gap estimates use a nominal bead width. Knob cap height is illustrative. The future COM-15168 reservation has only 1.58 mm bezel clearance and is unqualified for folded fit. Follow the [physical acceptance guide](../PRINT-FIRST.md) before assembling electronics or relying on the case for travel.
