# Independent review — December 12, 2026

The saved primary plate contains the full 238 × 172 × 48.2 mm base and two separate captive hinge modules. Its reviewed U1 archive SHA-256 is `eecfb01a4ae780906e2efb7b042e8fe520cee101d0693b0cc1a7c50770c11b14`; extracted G-code SHA-256 is `5451c2fbfb51fbaf5e9c157d7d42396a14bcbfa815cdd333163a04fcc24565fd`. The model selects T0 only, 0.4 mm nozzle, 0.20 mm layers, PLA 220°C and textured PEI 65°C. Saved geometry agrees with the source STLs. Support and brim paths are absent.

Independent inspection covered the saved first-layer, stud-field, ID, pedestal and bearing toolpath sheets. Both hinge bodies remain separated in their orientations; the layer audit estimates a minimum in-plane wall gap of 0.435 mm. This excludes shrinkage, sag and extrusion variation. The library file was byte-compared with pinned upstream source and matched SHA-256 `b59f692bdf805602288fa306d8877e0e90f802909eab3b08219c9ce333361ed7`.

An independent manifold intersection check of all three knob carriers against each board, shaft and cap found zero overlap. These use the existing simplified knob hardware references; they do not prove solder or component clearance on an unmeasured board. The gamepad reference and its limits are identified in the motion report.

Review corrections: relocation claims now identify empty carriers; their five coordinates match the report. The over-close test is correctly labeled −0.8°, and lateral blocking is not described as measured clutch retention. Recommended carrier screws are 5 mm long: the earlier 6 mm suggestion could bottom in the 4.3 mm blind pilots through a nominal 1.6 mm board. No printable geometry or saved toolpath changed in these corrections. Both hinges physically carry the compact mark S5; left/right are distinguished by their opposite cup fences and filenames, not separate embossed L/R marks.

The owner confirmed the SH1 R3 specimen fits and the bed was ready. The sole printer operator checked live idle state, loaded PLA and the received job metadata, then uploaded and started only this primary plate once. At this review checkpoint the printer had accepted the job and entered startup. This is not a completed-print or fit claim. Plate 2 was not sent. New clutch fit, hinge release, loaded stability, real cable access and cycle life remain pending.

## December 13 — three-control addition

Independent review checked the pinned EAGLE hole locations, unchanged DK1/DP1 hashes, three-object geometry readback and saved U1 layer sheet. Direct G-code matches the saved archive byte-for-byte (SHA-256 `95c6deb1eb16d694a3ad0fc2011fa665817c2d66a179b3b12dabed08233dc0de`).

Review corrections: H5/H6 near the stick do not qualify for ordinary Ø6 mm screw heads; use H1–H4 initially and check optional narrow heads physically. Recommend M3 × 5 mm, since 6 mm length has no nominal bottom allowance. Filament-length metadata corrected to 7.12245 m from the saved G-code. These changes did not alter meshes or toolpaths.

Board thickness, solder protrusion, cap height and sweep are modeled assumptions. Printed fit, screw retention, cable handling and closed-screen clearance remain untested.

A second review caught stale placement guidance: current DJ1 is at (-80,76), one stud row toward the hinges from the old (-80,60) reservation, whose modeled thumb sweep contacts the front stop. The guide now identifies that old layout and layer sheet as history, includes DJ1 in dry-fit checks, and requires open-lid travel testing plus removal before folding until actual cap clearance is checked.
