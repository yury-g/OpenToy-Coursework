<div align="center">

# Gravity Water

**A particle display toy for Nesso and Feather.**

Arduino Nesso N1 + Adafruit Feather · 400 particles · MIT licensed

[**Nesso source release**](https://github.com/yury-g/OpenToy-Coursework/tree/gravity-water-v0.3.0) · [**Install on Nesso**](INSTALL.md) · [**Feather + gamepad guide**](FEATHER.md)

![Gravity Water on Nesso and Feather: matching particles, touch or gamepad, boiling, cooling, shaking and tilt](images/cross-platform-play.gif)

*Scripted preview from the shared particle model. Each device plays independently. Not camera footage; battery bars and audio are omitted.*

</div>

## Full-screen update · November 27, 2026

Water now runs edge-to-edge beneath the status text: Waveshare 1.69 `0.2.2-dev`, Nesso `0.3.1`, and Feather `0.3.0`. All three target builds and the host checks passed. Rainbow 1.69 is installed and USB-checked; the disconnected Feather and Nesso boards have not been updated. Physical screen/touch checks remain open. [1.69 preview and controls](../waveshare-1.69/README.md).

## Choose the build and parts

| Build | Parts for one device | Setup and evidence |
| --- | --- | --- |
| Nesso N1 | One Arduino Nesso N1; its screen, motion sensor, touch and buzzer are integrated. USB data connection for setup. | [Install](INSTALL.md) · [hardware archive](../../hardware/nesso-n1/README.md) · [bench results](BENCH.md) |
| Reverse TFT Feather | One Adafruit #5691, one LSM6DS3TR-C #4503 and a QT/Qwiic cable. Optional #5743 Mini I2C Gamepad on the same bus, with suitable cable routing. | [Parts, wiring, controls and build](FEATHER.md) · [Feather archive](../../hardware/feather/README.md) · [cables/pinouts](../../hardware/CABLES.md) |
| Waveshare 1.69 | One matching ESP32-S3 Touch-LCD-1.69 board with built-in IMU; USB data connection for setup. | [Exact board, suite and controls](../waveshare-1.69/README.md) |

Use the [enclosure development record](../3d-printed-designs/DEVELOPMENT.md) for printed experiments. A Feather motion sensor needs a fixed, checked orientation before screen-relative tilt can be evaluated; a loose wired sensor is not a qualified mount.

## Play on either device

**Gravity Water runs on Arduino Nesso N1 and Adafruit Feather ESP32-S3 Reverse TFT.**
Nesso puts touch, motion and sound in one device. Feather uses the kit's
LSM6DS3TR-C motion sensor, with an optional STEMMA QT gamepad for a virtual
fingertip. Both run the same 400-bead particle model and energy colors.

![Control map: touch on Nesso or joystick and buttons on Feather, with shared heat, cooling, shake and tilt](images/cross-platform-controls.png)

Nesso touch, heat, shake and sound have been owner-tested. Feather D1/D2 and
gamepad controls have also been owner-tested; its loose motion sensor still
needs a fixed mounting before screen-relative tilt direction is checked.
[Choose Nesso](INSTALL.md) · [Choose Feather](FEATHER.md)

## What it does

Tilt to move the particles, hold the heat button to make them boil, or shake
to scatter them. Touch the Nesso screen or use the Feather gamepad to push
particles aside. Color follows motion and heat; particles stop moving after
settling. On Nesso, generated sound also follows the activity.

![Six ways to play: tilt, hold, release, touch, shake and listen](images/feature-guide.png)

## Your hands are the controls

| Do this | Watch and listen |
| --- | --- |
| **Tilt** the Nesso | The beads tumble toward the lower physical edge. |
| **Hold the yellow button** | Boiling builds, and the beads warm from blue through teal and yellow to orange/red. |
| **Release the button** | Heat drops quickly. The remaining motion settles. |
| **Touch and drag** | Beads near your fingertip move away. |
| **Shake** | Particles scatter in a quick snow-globe burst. |
| **Leave it still** | The pool settles to a complete stop and the sound fades out. |

### Particle colors

**Blue → teal → yellow → orange → red.** Each bead's color follows its motion
and the shared heat. Fast beads can warm up even when the button isn't held.
These are playful energy colors, not readings from a temperature sensor.

### Generated sound on Nesso

Filtered noise and a low tone blend heat, motion and touch into one generated
texture. The sound is made as you play, without recordings to load. The Nesso's
small buzzer gives it a compact, grainy character; deep bass is limited.

### Other features

- **400 shaded beads**, with bright highlights and individual motion.
- **Quiet rest**: the simulation stops its tiny idle jitters after settling.
- **Near-flat behavior**: gravity eases down as the screen becomes horizontal.
- **A fixed battery bar and tiny face**: smile at high charge, neutral in the
  middle, frown near empty. The bar stays on the same screen edge as you turn.
- **Conserved particles**: shaking spreads the pool without adding or losing beads.
- **On-device play**: tilt, touch, the button and sound run on the Nesso itself.

## Meet the family

| Device | Motion | Controls | Touch / sound |
| --- | --- | --- | --- |
| **Arduino Nesso N1** | Built-in motion sensor | Yellow button: heat; shake: scatter | Screen repulsion + generated buzzer texture |
| **[Adafruit Reverse TFT Feather](FEATHER.md)** | Kit LSM6DS3TR-C breakout | D1: heat; D2: scatter; tilt and shake; optional gamepad fingertip | External IMU + optional QT gamepad; no speaker |
| **[Waveshare 1.69 touch](../waveshare-1.69/README.md)** | Built-in QMI8658 IMU | Tilt, shake, touch/drag; swipe L/R cycles `EYES1` ↔ `WATER` | `240x280` edge-to-edge water under 2-row overlay; buzzer kept quiet |

All three targets share the same 400-bead particle model and energy palette. On `main`, Nesso (`gravity-water-v0.3.1`), Feather (`gravity-water-feather-v0.3.0`), and Waveshare 1.69 (`0.2.2-dev`) render edge-to-edge under overlaid 2-row status text (with host-checked partial/dirty-row updates). The saved `v0.3.0` Nesso release and `v0.2.0` Feather notes remain preserved as historical installed/bench checkpoints.

## Get it onto a Nesso

**Recorded playtest Nesso checkpoint:** v0.3.0 was installed. Check the
[stopping-point record](STOPPING-POINT.md) before assuming a reused board still has it.
The owner has confirmed boiling, warm/cool colors, cooling, audible sound,
and responsive touch and shaking on the physical device.

For another Nesso, [download the v0.3.0 source release](https://github.com/yury-g/OpenToy-Coursework/tree/gravity-water-v0.3.0)
and follow the [installation guide](INSTALL.md). This is firmware for **Arduino
Nesso N1 (ESP32-C6)**, not a phone app or a universal one-click installer.
The release contains source and preview artwork; build the firmware locally.
OpenToy-Coursework is public. The linked release is source; it is not a prebuilt universal installer.

## Saved Nesso version

The recorded installed firmware was saved, verified and left running. The
[stopping-point note](STOPPING-POINT.md) records the exact version and what has
been checked. No new hardware changes are needed to keep playing.

The preview is a scripted demonstration, not a frame-rate measurement.
On the final bench build, settling measured about **24–38 frames/sec**, with
about **197 fresh motion samples/sec**. A short run completed without resets.
Long-term endurance and other devices remain untested; see the
[bench record](BENCH.md) for the measured results and their limits.

<details>
<summary><strong>For makers: code, tests and how it works</strong></summary>

This is a lightweight 2D particle toy with fixed-point motion, nearby-particle
collisions, bounded shake kicks and a generated PWM sound texture. It is a playful
approximation, not a calibrated water or temperature simulation.

- [Development guide](DEVELOPMENT.md): architecture, build commands and timing.
- [Firmware](firmware/GravityWaterNesso): the Nesso app and portable behavior.
- [Host checks](tests): physics, quiet rest, heat, touch, sound and pixel bounds.
- [Family preview generator](tools/make_family_showcase.py): rebuild the cross-platform animation and control map.
- [Nesso preview generator](tools/make_showcase.py): rebuild the original Nesso artwork.
- [Nesso Face](https://github.com/yury-g/OpenToy-Coursework/blob/main/projects/nesso-n1/README.md): the separate Face chapter.

The visual direction was inspired by [UnityCoder's Water Particles](https://unitycoder.com/blog/2013/04/12/water-particles-unity/).
The implementation is original C++; no code or assets from that demo are included.
MIT licensed under the [OpenToy license](../../LICENSE).

</details>

## Repeat a playtest

Use the chosen device's controls above: tilt, heat, release, push particles aside, shake, then leave it still. Record whether the pool follows the physical lower edge, input releases cleanly and motion settles. On Nesso, check the generated sound separately. Note the exact firmware, device and IMU mounting; the older bench results do not qualify a newly built version or a different board.

## Continue with an assistant

```text
Continue Gravity Water from the public yury-g/OpenToy-Coursework repository.
Read projects/gravity-water/README.md, DEVELOPMENT.md, BENCH.md and
STOPPING-POINT.md; read FEATHER.md or INSTALL.md for the chosen device.
Use the existing shared particle code, tests and preview generators.
Keep built versions separate from dated installed versions. Start with host
checks and one bounded change, preserve all particles and quiet settling,
and label scripted previews. Do not assume a loose IMU has the screen's axes.
Keep current hardware ownership and stop instructions; publish source and
results without private backups or device identities.
```
