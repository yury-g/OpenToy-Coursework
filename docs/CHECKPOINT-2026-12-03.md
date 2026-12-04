# December 3 checkpoint — Retro Mini, Vibes and modular hardware

This round is saved in the public repository. **Retro Mini Suite 0.2.9 is installed and USB-tested; performance and physical acceptance remain unfinished.** Other devices were not updated by this round. The [November checkpoint](CHECKPOINT-2026-11-17.md) preserves earlier device stopping points.

| Sensors/controls — host preview | Modular mounts — CAD preview |
| --- | --- |
| [![Simulated sensor page, not live measurements](../projects/waveshare-rlcd-4.2/docs/images/accessory-sensors-0.png)](../projects/waveshare-rlcd-4.2/docs/ACCESSORIES.md) | [![CAD fit coupons and DUPLO-style comparator, not printed parts](../projects/3d-printed-designs/modular-accessory-mounts/images/01-first-print-coupons.png)](../projects/3d-printed-designs/modular-accessory-mounts/README.md) |

## What is running

The enrolled RLCD runs **Suite 0.2.9, source `057a8a2-O3`**. Four apps remain available: Eyes, RoadChase, Dither Gallery and Vibes. Larger user text, full-screen content, a persistent actual/target FPS indicator and the static-lenticular dither fix are included. Small developer diagnostics remain small. [Build and controls](../projects/waveshare-rlcd-4.2/firmware/RlcdSuite/README.md).

[Accessory acceptance](../projects/waveshare-rlcd-4.2/docs/ACCESSORIES.md) records live IMU, BMP390 and DA7280 identification; 134 final-build health snapshots; stationary tilt with no parameter drift; modal pages and four-app switching. One conservative finite haptic request passed electronic status checks and output was returned **off**. Optional tilt/haptics default off. Exact breakout revisions, mounting axes and tactile response are still unverified. Battery voltage is available when valid; percentage and charging/discharging state remain unknown.

App-image readback, padding and untouched flash regions passed. Prior recovery images remain preserved privately. All serial/model jobs for this round are closed; the existing RLCD operator retains device ownership.

## What passed, and what did not

| Track | Evidence / remaining work |
| --- | --- |
| Rendering and input | [Performance record](../projects/waveshare-rlcd-4.2/docs/RENDER-PERFORMANCE.md): host/sanitizer, browser and live scene checks passed. The 0.2.6 sweep reached 12 FPS in **11/17** continuously animated configurations; six missed it. Those measurements are not a fresh full 0.2.9 sweep. |
| Current accessory overhead | [0.2.9 measurements](../projects/waveshare-rlcd-4.2/docs/accessories/057a8a2-o3-summary.json): Plasma about 10.6 FPS, Lissajous about 12.1, RoadChase **title** about 25 with tilt off/on. These are completed-content submission rates, not optical refresh or a guarantee for every gameplay scene. |
| Vibes browser | [Play the shared-core browser app](https://yury-g.github.io/OpenToy-Coursework/vibes/). All 108 scene/algorithm combinations and browser controls checked. Browser results do not prove panel behavior. |
| Physical display/audio | Gradient flicker, optical cadence, physical control handoff, tactile strength and audible output remain unqualified. Retained startup/configuration failures and subsequent recovery evidence are linked in the device records. |
| Printed hardware | [Separate screen/control covers](../projects/3d-printed-designs/retro-mini/README.md) and [ModMount](../projects/3d-printed-designs/modular-accessory-mounts/README.md) are published. CAD/mesh checks and mount slicing passed; new parts remain unprinted. The lower cover is a friction-fit candidate, not a proven snap latch. |

## Later offline work and stopping scope

[Pipeline and next-step index](PIPELINE.md) links the reproducible workflows and selectable workstreams. PR31 published an [experimental offline rendering candidate](../projects/waveshare-rlcd-4.2/docs/performance/OFFLINE-RENDER-030.md) and updated browser artifacts; it did **not** change installed Suite 0.2.9. Target speed and optical acceptance remain pending. The [local content-pack pilot](LOCAL-CONTENT-PACK-PILOT.md) is a saved plan, with implementation parked. The modular mount finish is now published through PR34–36: [R2 parts and dual-printer evidence](../projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/README.md), [reproduction pipeline](../projects/3d-printed-designs/modular-accessory-mounts/PIPELINE.md), and [live fit-test dashboard](https://yury-g.github.io/OpenToy-Coursework/modmount/). Browser controls, assembly-specific test steps, local records/export and downloaded part hashes were checked. Physical fit, retention and case attachment remain untested. The shared worker is released, no successor is queued, and all feature work is parked.

## Next useful steps

1. **Print the small [fit-test plate](../projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/print/first-print-coupons-v02.3mf)** before carriers or case integration. About 53 minutes / 19–20 g PLA in the documented U1/A1 mini slicer estimates; the 3MF contains geometry, not a guaranteed printer profile. Record fit/retention in the [acceptance sheet](../projects/3d-printed-designs/modular-accessory-mounts/ACCEPTANCE.md). Existing-case attachment and exact pressure-board geometry remain open.
2. **Continue measured rendering work:** meet the 12 FPS floor across continuous modes, pursue 24–30, and check actual gradient/flicker behavior. Preserve intended art and distinguish digital tests from optical observations.
3. **Later device/storage work:** enroll ditherCam separately after this performance track, preserving its camera firmware/photos. [SD storage and offline app delivery](LOCAL-STORAGE.md), Raspberry Pi enrollment, [OTA recovery](OTA-READINESS.md) and [personal educational meme studies](ROADMAP.md#december-3--personal-educational-meme-studies) remain roadmap items.

Continue in this public repository from current `main`, with separate task branches and one operator per device. The historical private repository is not a second publishing destination. [Full roadmap](ROADMAP.md) · [Contribution workflow](../CONTRIBUTING.md).
