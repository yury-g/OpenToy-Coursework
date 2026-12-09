# Six-screen one-piece R2 Implementation Plan

**Goal:** One printable faceplate holds all eight boards, with no separate mounting parts.
**Architecture:** Reuse R1 source-qualified hardware bounds, window layout and checked U1 export pipeline. Replace screw/clamp architecture with integral compliant retention and version artifacts as R2.
**Tech stack:** OpenSCAD, Python/trimesh/manifold3d, Blender, Snapmaker Orca.
**Spec:** ../specs/2026-12-08-xiao-six-screen-onepiece-design.md

## Task 1 — Integral retention geometry
- [x] Read the spec, R1 params/geometry tests and original Orange Face finger design as mechanism reference with license distinction.
- [x] Create r2-one-piece/cad and source builders. Record nominal board ranges, seat planes, all eight retention/release mechanisms, flex direction/length/thickness/travel and conservative estimated strain.
- [x] Verify one connected manifold solid; no loose components; positive PCB retention/lip overlap; modeled insertion/release envelopes clear components, glass and connectors; release accessible. Regression must reject zero-retention pockets or unresolved clip/PCB collision.
- [x] Produce actual assembled front/back views and a release closeup; label assumed hardware geometry and expressions. Notify preview ready before finishing downstream docs.

## Task 2 — One-object U1 output
- [x] Export one primary STL/geometry3MF and one saved native Gcode3MF with source hashes. No hardware plate or coupon in primary build.
- [x] Verify actual saved profile, object count=1, bed bounds, Gcode checksum, slot/toolpath/label survival, support/bridge behavior and actual time/material. Inspect first/seat/clip/top layers. Fix printability problems before final output.

## Task 3 — Review and publication
- [x] Concise R2 README with ONE main download, front/back images, insertion/release steps and physical acceptance. Make R1 explicitly superseded; preserve its source/print files and refresh any changed-doc manifest.
- [ ] Independent mechanical/source review and targeted correction checks; manifests/privacy/links/hardware inventory. Public PR and exact-head reviewed merge; public file hash verification. Save restart/worker release, no successor.
