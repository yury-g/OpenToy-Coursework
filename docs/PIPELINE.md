# OpenToy pipeline and next steps

[← OpenToy](../README.md) · [Roadmap](ROADMAP.md) · [December 3 checkpoint](CHECKPOINT-2026-12-03.md) · [Working in public](../CONTRIBUTING.md)

Choose one track below. Each links to its source, reproduction instructions and evidence; the repository is the working library, not just a collection of finished demos.

## Pick a track

| Track | Start here | Next useful step / current limit |
| --- | --- | --- |
| Print and swap components | [Modular mounts](../projects/3d-printed-designs/modular-accessory-mounts/README.md) · [fit tests](../projects/3d-printed-designs/modular-accessory-mounts/ACCEPTANCE.md) | Test the small tolerance coupons before fitting electronics. [R2 labeled parts](../projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/README.md) and the [fit dashboard](https://yury-g.github.io/OpenToy-Coursework/modmount/) are published and digitally checked. CAD and slicer checks do not establish physical retention. |
| Change the enclosure | [Retro Mini covers](../projects/3d-printed-designs/retro-mini/README.md) · [ditherCam CAD](../projects/3d-printed-designs/ditherCam/README.md) | Separate screen/control covers and shared accessory interfaces; preserve the original case files. Button access, printed fit and retrofit attachment still need physical checks. |
| Explore visual techniques | [Playable Vibes app](https://yury-g.github.io/OpenToy-Coursework/vibes/) · [library](../library/visual-techniques/README.md) · [maintainer commands](../library/visual-techniques/MAINTAINER.md) | Reuse an engine or add a sourced study. Keep provenance and distinguish browser, compiled and installed support. |
| Improve RLCD performance | [Offline candidate report](../projects/waveshare-rlcd-4.2/docs/performance/OFFLINE-RENDER-030.md) · [device measurements](../projects/waveshare-rlcd-4.2/docs/RENDER-PERFORMANCE.md) | Experimental source/browser changes are published; physical Suite **0.2.9** is unchanged. Host gains are not target FPS. Dither differences, the remaining 12 FPS failures and optical checks stay explicit. |
| Work with sensors and haptics | [Accessory guide and evidence](../projects/waveshare-rlcd-4.2/docs/ACCESSORIES.md) | IMU, BMP390 and DA7280 chip discovery and bounded electronic tests are recorded. Breakout dimensions, mounting axes and physical/tactile response remain separate questions. |
| Add offline content | [Small browser pilot plan](LOCAL-CONTENT-PACK-PILOT.md) · [SD/storage plan](LOCAL-STORAGE.md) | **Parked at the plan stage.** Start with bounded local image packs; SD drivers, logging and firmware installation are later tracks. No new card functionality is claimed. |
| Qualify updates | [OTA readiness](OTA-READINESS.md) · [bench record](OTA-BENCH-RECORD.md) | Preparation exists; recovery and interrupted-update tests need a separately authorized device session. |
| Resume the camera | [ditherCam project](../projects/ditherCam/README.md) · [verification](../projects/ditherCam/docs/VERIFICATION.md) | Enroll the actual boards and preserve camera firmware/photos before changes. Connecting it or flashing it is not part of the current stopping checkpoint. |

[Visual enclosure development record](../projects/3d-printed-designs/DEVELOPMENT.md) shows the revisions, failed fits, downloadable models and test status side by side.

## How the pieces are made

### Manufacturer reference → model → print

1. Find the exact board/revision in the [hardware library](../hardware/README.md), including [I2C and cables](../hardware/CABLES.md). Preserve manufacturer originals with source URLs, retrieval dates, hashes and reuse terms. Check the live source for newer revisions; a timestamped archive is not a claim that it is current.
2. Follow the [hardware-to-mockup pipeline](HARDWARE-TO-MOCKUP.md): headless FreeCAD imports STEP and extracts dimensions; OpenSCAD or FreeCAD creates the design; Blender renders derived meshes; Three.js shows the assembly. Millimeters and screen pixels are distinct coordinate systems.
3. Use each [printed design's](../projects/3d-printed-designs/README.md) generation and validation scripts. Check solids, dimensions, interference, release paths and source hashes. Keep part revision, compatible interface version and printed specimen identity separate.
4. Slice for the actual printer/nozzle/material. A geometry-only 3MF is not a guaranteed printer profile. Inspect lettering and toolpaths, then print the small fit study and record its result before a full enclosure. Preserve earlier revisions.

### Shared app source → browser → device

1. Start from current public `main` in an isolated task branch. Keep device adapters separate from shared rendering/input code.
2. Run isolated native tests and sanitizers, deterministic frame comparisons and applicable input checks. After engine edits, defer the full Vibes check (which includes WASM source/output hashes) until the next step. The [visual-techniques maintainer guide](../library/visual-techniques/MAINTAINER.md) has the exact catalog, C++, WASM and browser commands; the [RLCD candidate report](../projects/waveshare-rlcd-4.2/docs/performance/OFFLINE-RENDER-030.md) records its compiler and comparison method.
3. Rebuild WASM when its source dependencies change, then run the full host/source-hash and export gates. Check actual browser controls and native-size output, not only screenshots. Compile the target with recorded toolchain/source identity and an explicit optimization setting (`--opt O3` for the recorded RLCD candidate). The pinned old/new comparison needs both Git commits; a shallow source ZIP is insufficient. A compiled image is not an installed image.
4. Only a separately authorized, exclusive device operator installs and measures hardware, preserving recovery and checking readback. Report content-update rates, latency and physical display/audio/input observations separately. Host timing cannot establish panel FPS or remove an optical flicker concern.

### Reviewed source → GitHub Pages

[Interactive viewer instructions](INTERACTIVE-VIEWERS.md) describe the exporter and [deployment workflow](../.github/workflows/publish-viewers.yml). Edit the checked-in source, export to a temporary directory, check links and browser interactions, then review the PR. Eligible changes merged to `main` deploy through Pages; `source.json` records the export commit. Workflow path filters mean not every docs/firmware PR triggers a Pages build. No second editable website copy is needed.

## Research, evidence and restart rules

- Public manufacturer snapshots, derived CAD, source manifests, comparison reports and reproducible scripts stay beside their project. [Hardware inventory checks](HARDWARE-TO-MOCKUP.md#quickstart-commands-from-repo-root) verify the archive without downloading new material.
- Private recovery images, device identities, raw logs and machine-specific operator handoffs remain local and outside Git. Public reports link sanitized evidence; the local restart index points to the originals.
- One task owns a changed source area, one operator owns a physical device, and shared build workers have explicit handoffs. At a stop, save the exact source revision, commands/results, unresolved findings and next action. A queued idea does not authorize starting it after the owner stops.
- **December 3 stopping point:** the modular mount/fit-guide revision is published, its worker is released and no successor is queued. All feature implementation is now parked; physical tests await the owner. The public [roadmap](ROADMAP.md) remains available for choosing the next session. Publication alone never resumes hardware.
