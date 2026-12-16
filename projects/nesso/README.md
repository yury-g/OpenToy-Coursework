# Nesso projects

These target **Arduino Nesso N1 (ESP32-C6)**, with its built-in display, motion
sensor and touchscreen.

[All projects](../README.md) · [Feather](../feather/README.md) · [3D printed designs](../3d-printed-designs/README.md) · [Archive](../../archive/README.md)

## [Heartbeat Up](../nesso-n1/heartbeat-up/README.md)

Tune speed, intensity and fade for a two-part pulse. Save a favorite and explore battery draw. Version 1.2.0 runs on the Nesso with a SparkFun haptic and a Modulino Vibro. Press A or B to pause and wake the screen.

## Animatronic Eyes 1 — touch puppetry

![Nesso eyes behavior animation](../animatronic-eyes/docs/images/nesso-eyes-behavior.gif)

*Firmware simulation, not hardware video.*

Automatic glances and independently timed blinks when untouched. Larger original eye shapes with continuous upright rotation and local touchscreen reactions. The poked eye closes and gets angrier than its neighbor; each eye trembles and recovers on separate timing. [Source, controls and build](../animatronic-eyes/NESSO.md).

## Gravity Water

[![Gravity Water simulated preview](../../docs/images/projects/gravity-water.png)](https://github.com/yury-g/OpenToy-Coursework/blob/main/projects/gravity-water/README.md)

Tilt and shake particles, hold the heat button, push them with your finger and
hear generated sound. [Visual guide](https://github.com/yury-g/OpenToy-Coursework/blob/main/projects/gravity-water/README.md) · [Nesso installation](https://github.com/yury-g/OpenToy-Coursework/blob/main/projects/gravity-water/INSTALL.md) · [Saved source release](https://github.com/yury-g/OpenToy-Coursework/tree/gravity-water-v0.3.0)

## Delsarte Giant Eye — Smooth-Gaze + Modulino Knob (`v2.3.0`)

[<img src="../nesso-n1/delsarte-loop/previews/nesso-device-framed-center.png" width="420" alt="Manufacturer-proportioned Nesso N1 and Modulino Knob mockup showing Center Delsarte eye">](../nesso-n1/delsarte-loop/README.md)

*Manufacturer-proportioned device mockup (`48 × 24 mm` black Nesso N1 + `41 × 25.36 mm` Modulino Knob) framing exact `240 × 135` archival RGB565 output — not a hardware photo.*

One giant stationary 1886 Stebbins eyeball with `120 ms` saccadic touch/knob retargeting and `480 ms` clockwise autoplay inside the fixed sclera mask (`outside_mask_diff_pixels == 0`). [Guide & bench evidence](../nesso-n1/delsarte-loop/README.md) · [Interactive browser simulator](https://yury-g.github.io/OpenToy-Coursework/delsarte-eye/nesso-simulator/) · [Three-device family](../delsarte-eye/README.md).

## Nesso Face

Touch zones, gravity-driven face orientation, shake reactions and shade buttons.
[Project guide and source](https://github.com/yury-g/OpenToy-Coursework/blob/main/projects/nesso-n1/README.md)

## Related: Battery Faces

The [Battery Faces gamepad-branch hardware table](https://github.com/yury-g/OpenToy-Coursework/tree/main/companions/battery-faces/feature/seesaw-gamepad#current-family)
lists Nesso as the Pink role. That guide distinguishes prepared changes from
changes installed on available hardware; it is a separate project from Nesso Face.
