# Project directory

[ditherCam flip camera](ditherCam/README.md) · [CYD tri-fold A6](3d-printed-designs/cyd-trifold/README.md)

**[Feather](feather/README.md) · [Nesso](nesso/README.md) · [Waveshare 1.85C BOX](waveshare-1.85c/README.md) · [Waveshare 7" Touch LCD](waveshare-7/README.md) · [CrowPanel P4](crowpanel/README.md) · [3D printed designs](3d-printed-designs/README.md) · [Archive](../archive/README.md)**

Choose your device or a printed design, open a project, then follow its setup or
assembly guide. Each guide identifies the exact hardware and the files to use.
Firmware for one board is not interchangeable with another board's firmware.

All maintained apps and new ports follow the [OpenToy status-bar standard](../docs/APP-STATUS-BAR.md). Adoption status is tracked separately from existing installations.

Start with the [home-page device/app and control matrices](../README.md). The [shared control language](../docs/CONTROLS.md) uses exposed user buttons and touch menus; BOOT/RESET are reserved for recovery. This directory records source locations, not duplicate live installation status.

The [device-family strategy](../docs/DEVICE-FAMILY-ARCHITECTURE.md) describes how shared apps adapt to different screens, controls and power capabilities, including the new Waveshare ESP32-S3-RLCD-4.2 track. A new track is not yet a tested port.

## Choose where to start

| Preview | Browse | What you will find |
| --- | --- | --- |
| [<img src="../docs/images/projects/gravity-water.png" width="200" alt="Gravity Water preview from the Feather project gallery">](feather/README.md) | **[Feather projects](feather/README.md)** | Display, motion, touch and gamepad projects; each lists its required add-on boards. |
| [<img src="animatronic-eyes/docs/images/nesso-eyes-behavior.gif" width="200" alt="Nesso eyes simulation from the existing project guide">](nesso/README.md) | **[Nesso projects](nesso/README.md)** | Projects using Nesso's built-in screen, touch and motion sensor. |
| [<img src="animatronic-eyes/docs/images/waveshare-eyes.gif" width="200" alt="Round Waveshare Eyes source simulation">](waveshare-1.85c/README.md) | **[Waveshare 1.85C BOX](waveshare-1.85c/README.md)** | Eyes touch/personality port, common status bar and the full catalog compatibility matrix. |
| [<img src="3d-printed-designs/orange-face/images/01-Front.png" width="200" alt="Orange Face one-piece faceplate CAD render">](3d-printed-designs/README.md) | **[3D printed designs](3d-printed-designs/README.md)** | Printable parts, existing CAD renders, assembly instructions and editable models. |

These previews are simulations and CAD renders, not photographs of tested prints.
For XIAO and earlier mechanical work, use the **[archive](../archive/README.md)**.

## Additional device and app tracks

[CrowPanel P4 + optional XIAO](crowpanel/README.md) — device guides and earlier smooth Eyes verification. Current checkpoint is Copy-Face prototype/simulation with no camera attached.

[Waveshare 1.69 touch](waveshare-1.69/README.md) — Curious Face + Gravity Water (`0.2.2-dev`) on `ESP32-S3-Touch-LCD-1.69` (`240x280` edge-to-edge canvas under 2-row overlaid status and compact control overlays; QMI8658 IMU; physical recheck pending).

[Waveshare 1.47B app suite](waveshare-1.47b/README.md) — `0.1.0` (`2026-12-02`) full-color native `320×172` landscape 6-app suite (`Eyes 1`, `Eyes 2`, `Gravity Water`, `Orange Face`, `Nesso Face`, `Hello / Diag`) with QMI8658 IMU and `BOOT` (`GPIO 0`) single-button Common Menu (owner exception for this board only). Installed; live USB/IMU and synthetic button checks pass. Physical screen/button/tilt confirmation pending.

[XIAO + Qwiic OLEDs](xiao-qwiic-oled/README.md) — `0.6.0` installed: five eyes (`ch0/5/7/1/6`) plus two [Hosyond mouths](../hardware/hosyond-oled-0.91/README.md) (`ch4/ch2`), same expression loop with offset timing. Live checks pass for all seven displays; physical appearance pending. [Verification](xiao-qwiic-oled/MOUTH-RESULT.md).

[Waveshare 4.2 RLCD](waveshare-rlcd-4.2/README.md) — installed experimental Suite 0.2.9 with four apps, sensor readings, optional tilt and bounded haptics. [Electronic acceptance and performance limits](waveshare-rlcd-4.2/docs/ACCESSORIES.md); physical and optical checks remain open.

**[ditherCam](ditherCam/README.md)** — active two-board wireless photos-only camera (Waveshare RLCD 4.2 + XIAO ESP32-S3 Sense on Expansion Base), with [captive flip enclosure](3d-printed-designs/ditherCam/README.md).

**[Dither Gallery](dither-gallery/README.md)** — the February 2026 OLED Dither Browser at native 400×300, with eight effects, nine dithers and pre-dither 1×–4× zoom. Gallery 0.1.5 is installed in the current RLCD suite with joystick speed/zoom; [verification](dither-gallery/VERIFICATION.md) separates USB checks from optical acceptance.

**[The Vibes Are People](vibes/README.md)** — `0.1.0` (`2026-12-03`, host-tested WASM + compiled RLCD `400 × 300` candidate, install pending) standalone technique library app (`12` scenes, `9` dithers, `Browse → Live → Parameter → Paginated Info → Return`, offline credits). See [Visual Techniques Library](../library/visual-techniques/README.md) and [Class Outline](../library/visual-techniques/CLASS.md).

**[Delsarte Giant Eye · Four-Device Family](delsarte-eye/README.md)** — shared 1886 Stebbins Chart VIII stationary eyeball installed on [reTerminal E1002 (`v2.1.0`)](reterminal-e1002/delsarte-loop/README.md), [Arduino Nesso N1 + Modulino Knob (`v2.3.0`)](nesso-n1/delsarte-loop/README.md), [Waveshare 1.85C BOX Rev 2 (`v1.0.0`)](waveshare-1.85c/delsarte-loop/README.md), and [Waveshare 7" Touch LCD via its APPS picker](waveshare-7/app-suite/README.md), with [`J6`](waveshare-1.85c/MODULINO-WIRING.md) and [`H1`/`H2`](waveshare-7/README.md) knob safety guides and interactive GitHub Pages viewers.

[Tab5](tab5/README.md) runs Camera Eye with remote snapshots. [UNO Q TFT Eyes](uno-q/README.md) runs on the bench shield. Readback and a post-flash Tab5 photo confirmed the Eyes build.

[Copy-Face source](https://github.com/yury-g/OpenToy-Coursework/tree/main/projects/copy-face) — CrowPanel prototype; real camera/mouth work unfinished. [Vibe Coding Camera Eye](vibe-coding-camera-eye/README.md) — Tab5 camera helper with verified live captures of the round Waveshare and UNO Q TFT.

Find exact build entry points, original USB seeds and image digests in the [firmware build index](../docs/FIRMWARE-BUILDS.md).

## Projects and source locations

Some firmware lives on a named branch or in a separate repository. The links
below distinguish those locations from files included in OpenToy's `main` branch.

| Project | Board | Complete files |
| --- | --- | --- |
| Gravity Water — Feather | Reverse TFT Feather + LSM6DS3TR-C; optional QT gamepad | [OpenToy `feature/gravity-water-feather`](https://github.com/yury-g/OpenToy-Coursework/tree/main/projects/gravity-water) |
| Orange Face | Reverse TFT Feather + LSM6DS3TR-C + MPR121 | [OpenToy `feature/orange-face`](https://github.com/yury-g/OpenToy-Coursework/tree/main/projects/orange-face) |
| Nearby Buddy | Two Reverse TFT Feathers | [Standalone repository](https://github.com/yury-g/OpenToy-Coursework/tree/main/companions/nearby-buddy/main); [OpenToy chapter](https://github.com/yury-g/OpenToy-Coursework/tree/feature/nearby-buddy/projects/nearby-buddy) |
| Battery Faces — gamepad | Blue Feather | [Battery Faces `feature/seesaw-gamepad`](https://github.com/yury-g/OpenToy-Coursework/tree/main/companions/battery-faces/feature/seesaw-gamepad) |
| Battery Faces — buttons / haptics | Blue + Green Feathers; Tab5 dashboard | [Battery Faces `feature/qwiic-accessories`](https://github.com/yury-g/OpenToy-Coursework/tree/main/companions/battery-faces/feature/qwiic-accessories) |
| Battery Faces — base | Feathers and other documented boards | [Battery Faces `main`](https://github.com/yury-g/OpenToy-Coursework/tree/main/companions/battery-faces/main) |
| Gravity Water — Nesso | Arduino Nesso N1 | [Saved v0.3.0 release](https://github.com/yury-g/OpenToy-Coursework/tree/gravity-water-v0.3.0); [current guide](https://github.com/yury-g/OpenToy-Coursework/blob/main/projects/gravity-water/README.md) |
| Waveshare 1.69 touch (`Curious169`) | Waveshare ESP32-S3-Touch-LCD-1.69 | [Project guide & firmware in this repository](waveshare-1.69/README.md) |
| Waveshare 1.47B app suite (`Waveshare147b`) | Waveshare ESP32-S3-LCD-1.47B (B variant only) | [Project guide & firmware in this repository](waveshare-1.47b/README.md) |
| XIAO + Qwiic OLEDs | XIAO ESP32-S3 + TCA9548A + 1–7 OLEDs; optional gamepad/IMU | [Project guide](xiao-qwiic-oled/README.md) · [Installed 0.6.0 verification](xiao-qwiic-oled/MOUTH-RESULT.md) |
| [Heartbeat Up](nesso-n1/heartbeat-up/README.md) | Arduino Nesso N1 | Installed 1.0.0 · physical Hub and motor tests pending |
| Nesso Face | Arduino Nesso N1 | [OpenToy `feature/nesso-n1`](https://github.com/yury-g/OpenToy-Coursework/tree/main/projects/nesso-n1) |
| Delsarte Giant Eye (`E1002` / `Nesso N1` / `Waveshare 1.85C` / `Waveshare 7"`) | Seeed reTerminal E1002 (`v2.1.0`); Arduino Nesso N1 + Modulino Knob (`v2.3.0`); Waveshare 1.85C Rev 2 (`v1.0.0`); Waveshare 7" Touch LCD (suite) | [Family overview](delsarte-eye/README.md) · [E1002](reterminal-e1002/delsarte-loop/README.md) · [Nesso N1](nesso-n1/delsarte-loop/README.md) · [Waveshare 1.85C](waveshare-1.85c/delsarte-loop/README.md) · [Waveshare 7"](waveshare-7/delsarte-loop/README.md) |
| Waveshare 7-inch touch LCD (`ESP32-S3-Touch-LCD-7`) | Waveshare `ESP32-S3-Touch-LCD-7` (SKU `27078`, `V1.2`) | [RoadChase Grand Tour and the five-app suite](waveshare-7/app-suite/README.md) · [Device track & `H1`/`H2` wiring rule](waveshare-7/README.md) · [Hardware archive](../hardware/waveshare-7/README.md) |
| Animatronic Eyes 1 — eye puppetry | Reverse TFT + QT gamepad; Nesso N1 touchscreen + motion + autonomous idle | [Feather controls](animatronic-eyes/README.md) · [Nesso touch](animatronic-eyes/NESSO.md) · [History](../docs/V1-EYES.md) · [Saved source release](https://github.com/yury-g/OpenToy-Coursework/tree/v1.0.0-eyes) |
| Animatronic Eyes 1 — round touch/personality port | Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN V2 | [Source + controls](animatronic-eyes/WAVESHARE.md) · [Compatibility / test matrix](waveshare-1.85c/README.md) |
| Animatronic Eyes 2 — doodle puppetry | Reverse TFT + QT gamepad | [Source + controls](animatronic-eyes/README.md) · [History](../docs/V2-FACE.md) · [Saved source release](https://github.com/yury-g/OpenToy-Coursework/tree/v2.0.0-face) |
| Orange Face — one-piece printed faceplate | Reverse TFT Feather + MPR121 + LSM6DS3TR-C; first-fit prototype | [Visual guide, print files and CAD in this repository](3d-printed-designs/orange-face/README.md) |
| ditherCam — two-board wireless flip camera | Waveshare ESP32-S3-RLCD-4.2 + XIAO ESP32-S3 Sense + Expansion Base | [Project guide & firmware in this repository](ditherCam/README.md) · [Captive flip enclosure & CAD](3d-printed-designs/ditherCam/README.md) |
| Dither Gallery (`dither-gallery`) | Waveshare ESP32-S3-RLCD-4.2 + optional I2C Pad (`0x50`) & Stick (`0x20`) | [Project guide, portable C++ engine & firmware in this repository](dither-gallery/README.md) · [Original source reference](dither-gallery/reference/README.md) |
| The Vibes Are People (`vibes-app`) | Waveshare ESP32-S3-RLCD-4.2 + static WASM browser | [App guide & firmware](vibes/README.md) · [Visual Techniques catalog & class outline](../library/visual-techniques/README.md) |
| RoadChase — 1-bit top-down road action | Waveshare ESP32-S3-RLCD-4.2 + SparkFun Qwiic Joystick (`0x20`) + Adafruit Gamepad QT (`#5743`, `0x50`) | [Project guide, firmware & localhost preview in this repository](waveshare-rlcd-4.2/firmware/RoadChase/README.md) · [Upstream survey](waveshare-rlcd-4.2/docs/ROADCHASE-RESEARCH-AND-PLAN.md) |
| XIAO hardware / earlier mechanical projects | Historical targets | [Archive](../archive/README.md) |

The browse folders organize links; implementation folders retain their existing
names so build paths, releases and cross-project includes remain valid. Branch
names in this table are intentional. The standalone Nearby Buddy repository
includes enclosure work beyond the OpenToy chapter. Battery Faces stays in its
own repository; the gamepad and haptic versions are not its `main` checkpoint.

[Organization evidence and preview sources](../docs/PROJECT-ORGANIZATION.md)
