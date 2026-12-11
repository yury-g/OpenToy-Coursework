# Lightweight folding Command Deck R2 design

Status: owner-authorized revision, December 11, 2026. Physical fit untested. R1 is preserved.

## Owner requirements

Build a simple mini-retro laptop/cyberdeck: folded for travel and open at a comfortable traditional laptop angle. A flush clamshell closure is unnecessary; keep protective clearance above the actual screen, knobs and gamepad. Flat mode is secondary, not a reason for a 360-degree hinge.

Use localized print-in-place hinges at the two ends of the joint: short rounded nipples/trunnions captured in matching sockets. Keep open space between them. No separate pins, needles, rods or full-width axle. Short integral pivot nubs are explicitly intended. Prefer broad retaining lips and roomy component openings over fragile tall mounting posts, with as few assembly steps as practical.

Default to minimum plastic for early prototypes: thin shells, localized ribs and reinforcement only where stiffness, retention or printability needs them. This is not permission to make glass support or moving joints arbitrarily thin.

Retain the exact Waveshare ESP32-S3-Touch-LCD-7 VER1.2 / SKU27078, three Arduino Modulino Knob ABX00107, Adafruit gamepad #5743, and future SparkFun COM-15168 reservation in an open reconfigurable control area. No powered hardware, firmware, USB/port or printer action. No requests for caliper measurements.

## Design choices delegated to the builder

- Interpret the two ends as the endpoints of a conventional laptop hinge axis across the deck width; label the axis and endpoints in the preview so orientation is unambiguous.
- Begin at 110 degrees between the base and opened screen assembly, adjustable as a parameter. This is a builder starting point, not a measured owner preference.
- Folded standoffs/stops carry closing loads around the screen perimeter; neither control caps nor glass are structural stops. Use at least 4 mm modeled clearance above the tallest reference controls initially, clearly qualifying the illustrative knob cap/shaft height.
- Start with approximately 1.6 mm shell walls and 1.2–1.6 mm panels where feasible for a 0.4 mm nozzle; adapt locally to actual paths, unsupported spans, hinge loads and deflection. Record selected values and material/time; do not hide solid-filled R1 blocks beneath a thin cosmetic skin.
- Assess a small 0.25/0.35/0.45 mm gap study or a comparably bounded coupon set; distinguish radial clearance from total diametral clearance. Select the first-print recommendation from actual slice inspection, not invented physical breakaway force.

## Approaches and selection

The owner selected localized captured-nub PIP joints. A living hinge is not the requested mechanism, and separate pinned barrels/full-width axles are excluded. Prefer integration into the two shell halves when it can print within the U1 bed with accessible support removal and open joint gaps. If the full shell geometry makes that impractical, use the minimum number of broad-attached PIP hinge subassemblies; each pivot remains printed captive and needs no inserted pin. Explain the assembly and material tradeoff with actual models before calling it print-ready. Do not assume a complete folded enclosure can bridge its screen-sized roof without supports.

## Source and preservation boundaries

Use the published R1 manufacturer-derived geometry and source references; do not redo hardware identification. R1 has full 192.96 × 110.76 mm touch glass, 18.40 mm placed STEP depth, asymmetric bracket mounts, connector/service envelopes and explicit knob-height uncertainty. COM-15168 is 25.4 × 50.8 mm, not square. Keep private unlicensed vendor CAD outside Git.

Keep R1 source/prints/viewer recoverable. Place new geometry and evidence under `projects/3d-printed-designs/retro-command-deck/revisions/r2-folding/`. Use new physically printed R2 part IDs; do not relabel canonical unchanged CLP R2 or change the ModMount interface version unless its actual mating geometry changes.

## Acceptance

First deliver an actual U1 PLA hinge and retaining-lip coupon, with labeled meshes, slice and layer inspection. Check connected components: both moving bodies remain distinct, trunnions captured geometrically, minimum printable gaps, no unintended joining at bottom/top layers, no trapped support. Include retention and intentional release/removal instructions without claiming physical force or fatigue results.

Then deliver actual assembled open/folded CAD previews and a section showing control/glass clearance, connector/cable bend paths and hinge sweep. Sample motion, stops, assembly and removal; report sample spacing and intentional mates separately. Include positive collision controls and fail-closed CAD checks.

Publish revised print geometry/slices when those checks pass. Compare full R2 to R1's three full-console plates (488.26 g, 13h24m50s, same U1 PLA profile), separately from coupons. Distinguish first-fit-ready from physically proven. Preserve editable source, neutral 3MF vs machine-specific slices, actual renders, hashes, assembly guide and review evidence. GitHub READMEs remain home; existing Pages infrastructure hosts any interactive motion viewer.
