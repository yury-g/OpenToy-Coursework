# Review record — six-screen faceplate R1

Reviewed December 8, 2026. This is an unprinted first-fit study. Review and slicing do not establish physical retention, screw torque, material behavior or fit to the owner's unmeasured boards.

## Findings resolved

- The initial mouth clamp intersected its modeled rear header at an extreme alignment pose. The revised CMN1 retains the header, glass, flex-cable and component keepouts and passes the sampled cases with positive PCB contact areas. See [geometry checks](geometry-verification.json).
- Mouth boards below 1.20 mm thickness are explicitly excluded. Their boss-only shim arrangement cannot compensate with a negative shim. Eye-bay shim guidance is separate.
- The CH6 CH1 floor label initially merged with a neighboring boss in the actual slice. It now sits at (0,40) mm. Geometry and toolpath separation checks pass; a regression check rejects the old position.
- The slicer report reader missed Orca's `filament used [mm]` header and reported zero meters. A saved-file regression reproduced the issue, the parser now converts millimeters to meters, and all three saved archives agree with their actual length headers. Positive mass and length are required.

## Independent checks

A separate read-only mechanical review checked the mouth contact geometry, screw stacks, XIAO substrate, mux socket-origin corridors and clamp-removed removal scope. An independent archive inspection compared all 56 placed objects against source meshes: portable meshes matched within 0.000005 mm and native 3MF transforms/vertices/faces within 0.000004 mm. All embedded G-code MD5 checks passed. Source references and dimensional assumptions remain in [sources.json](../sources.json) and [parameters](../cad/parameters.json).

Final slicing uses the installed Snapmaker U1 0.4 mm / Generic PLA / Textured PEI profiles, 0.20 mm layers, four requested wall loops, 20% infill, supports off and brim off. Actual boss paths are geometry-limited: the narrow mux posts do not have four full wall loops. The stock 65°C bed versus 45°C filament-vitrification advisory is retained and disclosed in the [saved-slice manifest](../print/u1-sliced/u1-sliced-manifest.json).

Actual saved G-code layer sheets show the six open windows, pocket and header-trench clearances, thin supports and shims, sealed blind-bore floors, open bore tops, USB opening and separated physical IDs. These are nozzle-centerline views with labeled CAD keepout overlays, not photographs or proof of printed tolerances. The tightest sampled glass-to-ledge clearance is approximately 0.05 mm; begin centered and inspect the real board before clamping.

Reproduction and final cross-file SHA-256/MD5/privacy verification are documented in the [project guide](../README.md#7-reproduce-cad-slicing-renders--manifests). The [manifest](sha256.json) identifies the published source and artifacts. No firmware, port, hardware, upload or printer-start action was performed.
