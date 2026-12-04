# R1 digital review — December 4, 2026

**Ready for a first-fit print study; physical fit remains Not tested.** Start with the [coupon and assembly guide](../README.md), not the full plate.

A separate review agent inspected the mechanical source and verification logic. After its findings were corrected, the publishing agent independently reran all three documented CAD, slicer and render commands and inspected all four final illustrations and both glyph toolpath sheets. No hardware, firmware or printer operation was performed.

Reviewed OpenSCAD SHA-256: `c81a34df051dd40fe1ab027e8970352d3570bb33cb8b8c494aade743dbc92af9`. The [file manifest](sha256.json) records the rest of this publication set.

## Findings closed before publication

| Finding | Correction and evidence |
| --- | --- |
| Broad adjustment claims exceeded glass clearance | The checked XY grid is limited to ±0.50 mm with nominal 1.20 mm unshimmed PCB thickness and the stated board envelopes. Unknown large OLEDs remain measure-before-use. |
| Small display depth was based on an unsupported thinner stack | The pocket is 2.80 mm deep. It protects the source-derived 2.30 mm front envelope and a separately labeled 2.45 mm conservative study envelope. |
| Mux retainers collided with the rim | Dedicated 2.60 mm MW1 spacers and required outward flag orientations replace the original retainers. Screw reach is checked with the complete PCB/spacer stack. |
| Socket checks used pad-anchor centers | EAGLE package offsets are now transformed from their actual local bounds. Insertion corridors start at socket mouths. Eight side ports and upper MAIN J3 are checked; lower MAIN J2 remains blocked. |
| XIAO clamp entered the PCB despite clearing its components | CXO1 now bears flat on the rear PCB face. Both the actual reference substrate and its box envelope are checked. A negative regression restores the former lowered-foot volume and detects the collision. |
| Shim clearance was mistaken for support | Every centered nominal stack now has positive blade/seat/PCB/boss/clamp bearing checks. Shifted shimmed poses are explicitly outside the jointly verified scope. |
| Extrusion counts concealed unreadable small letters | CLG1/CSM1 use open glyphs; CXO1 text was moved clear of taller plastic; the MUX X was enlarged. Actual centerline previews were inspected in both slicers. Printed readability still needs a physical check. |
| Sliding clamps outward did not clear the OLED | The guide requires removing both clamps and screws before lifting the PCB. |

## Final checks

- Eight exported STLs are watertight, positive-volume, single-shell meshes resting on Z=0. Source/parameter consistency, contact areas, screw depths, component clearances and removal checks pass in [geometry-verification.json](geometry-verification.json).
- Three geometry-only 3MF plates contain 12, 1 and 29 placed pieces. Both the Bambu A1 mini and Snapmaker U1 CLI profiles slice the individual parts and plates at 0.4 mm nozzle / 0.20 mm PLA, with supports and brim disabled. See [slicer-verification.json](slicer-verification.json).
- Per-character extrusion checks and both inspected preview sheets are linked from [text-legibility-and-toolpaths.json](text-legibility-and-toolpaths.json). This establishes digital toolpaths, not physical readability or printer calibration.
- The source-linked hardware inventory remains unchanged: 241 files pass its checksum check.

## Limits of this evidence

Large SH1106 breakout identity, actual cable bends, solder/header placement, printed dimensions, screw holding strength, retention and PLA creep remain unobserved. XIAO geometry comes from the attributed third-party reference model, not a measurement of the owner's board. Mux component heights and plug volumes are declared assumptions. OLED contact areas use rectangular PCB proxies and do not subtract mounting holes or establish bare-corner details on unknown boards. A custom 0.60 mm shim export is checked for mesh validity; arbitrary custom thicknesses are not universally qualified.

The physical checklist records specimen-specific observations. No digital result here is a global physical pass.
