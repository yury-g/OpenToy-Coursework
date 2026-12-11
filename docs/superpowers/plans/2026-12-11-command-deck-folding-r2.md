# Command Deck Folding R2 Implementation Plan

> **For agentic workers:** Use the owner-selected saved Antigravity conversation and `superpowers:executing-plans` task-by-task. No parallel implementation worker or duplicate native job. Steps use checkbox syntax for tracking.

**Goal:** Produce a lightweight two-position deck with localized captured-nub PIP hinges, starting with a sliced fit coupon and actual open/folded preview.

**Architecture:** Preserve the published R1. New R2 parametric parts, reports, slices and views live in `projects/3d-printed-designs/retro-command-deck/revisions/r2-folding/`; reuse manufacturer reference geometry and qualified ModMount mating geometry where appropriate. Broad shell lips and local ribs replace unnecessary blocks/posts.

**Tech Stack:** Existing OpenSCAD/FreeCAD geometry, Python mesh/3MF checks, Snapmaker Orca U1 PLA CLI, Blender renders, optional existing Three.js viewer.

**Spec:** [Folding R2 design](../specs/2026-12-11-command-deck-folding-r2-design.md).

## Global constraints

- No hardware, ports, firmware, servo or printer actions.
- Owner selected short captured PIP trunnions at two ends; no separate pins or full-width axle.
- Thin shells/minimum plastic by default, reinforced only as needed for load and printability.
- Folded protection plus a laptop opening angle; no required flush closure or 360-degree motion.
- Preserve exact hardware footprints, three knobs, gamepad, future joystick, open control area and cable/service access.
- All physical fits, breakaway/retention force and fatigue remain Not tested.

## Review focus

- PIP socket/trunnion fusing at first/top layers or supports trapped inside socket: inspect actual slice gaps and support paths in Task 1.
- Shell/lip contacts loading glass, solder or components: check source-backed contact surfaces and insertion in Tasks 1–2.
- Folded lid colliding with tall illustrative caps, gamepad or plugged cables: section and sampled sweep with explicit uncertainty in Task 2.
- Thin shells becoming unsupported roofs, flexing spans or unstable stops: inspect cross sections, print orientation, local load path and actual sliced material in Tasks 2–3.
- Accidental overwriting of R1 or misleading physical proof: baseline hash comparison and release review in Task 3.

### Task 1: Localized hinge and broad retaining-lip coupon

**Files:** Create `revisions/r2-folding/cad/parameters.json`, `cad/folding_deck.scad`, `source/build_and_verify.py`, `source/slice_verify.py`, `print/`, `verification/`, and `PRINT-FIRST.md` beneath the deck project.

- [x] Record hinge axis, short trunnion/socket dimensions, radial/axial clearances, retaining overlap, broad lip contacts and selected print orientation as parameters.
- [x] Generate bounded hinge/lip coupons, with distinct physically printed IDs and removable moving bodies captured in their sockets.
- [x] Verify raw meshes, separate components, static/motion interference, intentional retention exclusions, negative blockers and fail-closed CAD errors.
- [x] Slice on the actual U1 .4/.2 Generic PLA profile; read back geometry/placements, inspect gaps, overhangs, first/top layers, labels and any support removal path. Record actual time/grams and physical acceptance steps.
- [x] Save a `COUPON-READY.json` milestone and send coupon/render paths to the coordinating chat; no approval dependency.

### Task 2: Thin open/folded assembly preview

**Files:** Extend the same parameter/CAD source; create `images/`, `verification/motion-clearance.json`, `MATERIAL-COMPARISON.md` and a small assembly/viewer manifest as needed.

- [x] Build thin base/screen shells with local reinforcement and broad releasable retention using existing exact hardware references. Preserve plug extraction, cable bends and open reconfiguration.
- [x] Evaluate print orientation and whether hinge integration fits U1; choose minimal broad-attached PIP modules only if needed. No hidden pins or full axle.
- [x] Check both final poses and sampled travel against hardware, controls, screen/glass, cables and stops. Include a closed section and explicit cap-height allowance.
- [x] Render actual open perspective, folded perspective, top layout and hinge section; show part count and assembly steps. Save `PREVIEW-READY.json` with paths immediately.

### Task 3: Checked full first-fit set and publication

**Files:** Complete R2 `README.md`, sources, print exports, slice manifests and review evidence. Update deck root README/history/viewer links and reusable `projects/3d-printed-designs/DESIGN-GUIDELINES.md`.

- [x] Export all printable parts and compare raw mesh volumes with geometry-only/sliced 3MFs. Regenerate affected slices after each geometry fix.
- [x] Visually inspect actual U1 layers; compare full R2 grams/time to the unchanged R1 488.26 g / 13h24m50s baseline using the same profile.
- [x] Independent root review closes mesh, insertion/motion, source/license, slice and browser findings. All physical outcomes remain Not tested. *(Note: preserved R1 interactive Three.js browser viewer remains linked as reference; no separate R2 browser viewer created.)*
- [x] Verify unchanged R1 artifact hashes (except permitted root documentation links), privacy, links, inventory and applicable viewer checks.
- [ ] Publish reviewed PR, verify deployed viewer/downloads if updated, save public/local restart and release the finite native job. No unrelated successor.
