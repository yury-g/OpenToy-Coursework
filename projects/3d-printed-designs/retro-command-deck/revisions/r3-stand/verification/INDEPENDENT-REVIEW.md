# Independent artifact review — December 11, 2026

Reviewed the native-generated R3 source, actual assembly renders, saved G-code layer sheets and final print containers.

- **Fixed:** neutral and saved SH1 meshes initially collapsed tiny near-coincident edges into zero-area triangles during serialization/placement. Revised CSG joins eliminate those slivers. The generator now rejects bad topology before Boolean comparisons and has a regression with an intentionally collapsed mesh.
- **Fixed:** initial resolved settings differed from the documented baseline (two walls, Cool Plate, 0.25 mm first layer). All three plates were regenerated with explicit U1 0.4 mm / 0.20 mm Standard / Generic PLA settings: three walls, 15% infill, 0.20 mm first layer, Textured PEI, supports/brim/prime tower off. The saved archive is checked against those values.
- **Final independent readback:** all six neutral/sliced archives have watertight positive-volume bodies and exactly matching placed STL triangle connectivity; solid symmetric difference is zero. Saved G-code MD5s pass. See [container audit](independent-container-audit.json). Primary slice SHA-256: `6958aee2116b2f66f4e5125f92a0e20177cd1a1039133911b47111ea62624784`.
- **Visual layer review:** inspected the primary holder's foot and underside ID, lower/upper screw ports, USB opening, 45-degree corbel/tie web and open top channels. Inspected the base's thin floor, stations, stepped seats and rounded backrests. These are plots of saved G-code, not photographs or a claim of live GUI inspection.
- **Reuse:** knob carrier, gamepad carrier and clip solids match R2 (zero Boolean difference). R1/R2 files are preserved; only the parent R1 guide gains the current-revision link.
- **Claims corrected:** the glass channel is bare PLA clearance, not cushioning. Insertion tests are discrete samples; vendor-vertex checks do not prove continuous full-surface clearance. CG is assumed. M3x8 usable thread depth is unverified; nominal penetration is approximately 4.4 mm after the modeled gap.
- **Repository:** hardware inventory passes (251 files); local R3 Markdown links and text privacy checks pass; diff whitespace checks pass. Existing viewer tests passed in the native source round (36 tests, one skipped); R3 adds no new viewer.

## Dispatch and physical limits

First print is one complete SH1 R3 holder: **59.03 g, 2h 20m 38s**, 587 layers, no supports/brim. The companion base is 157.48 g / 4h 41m 16s; carriers/clips are 30.54 g / 1h 38m 42s. Total 247.05 g / 8h 40m 36s, 49.4% less than R1 on the aligned profile.

No print has been sent or started. Live U1 idle state, loaded PLA/tool mapping and clear Textured PEI bed still need inspection before dispatch. Physical fit, glass stress, standoff screw depth, stability, retention and long-term creep remain **Not tested**.
