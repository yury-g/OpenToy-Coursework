# ditherCam — Two-Board Wireless Flip Camera

[All projects](../README.md) · [3D enclosure & assembly](../3d-printed-designs/ditherCam/README.md) · [Interactive assembly guide](https://yury-g.github.io/OpenToy-Coursework/dithercam/assembly/) · [Development log](docs/DEVELOPMENT-LOG.md) · [Visual history](docs/visual-history.md)

A monochrome point-and-shoot camera with a flip-over camera pod, a large reflective viewfinder and a small preview screen. The two boards talk directly over Wi-Fi; photos save to internal flash.

<table>
<tr>
<td width="50%" valign="top">

**Standing Selfie pose (180°)**

[![ditherCam hero CAD render with firmware-rendered Selfie UI on the RLCD](../3d-printed-designs/ditherCam/images/ditherCam-hero.png)](../3d-printed-designs/ditherCam/README.md)

</td>
<td width="50%" valign="top">

**Captive 180° pod flip**

[![Animated CAD render of the ditherCam pod flipping 0 to 180 degrees](../3d-printed-designs/ditherCam/images/ditherCam-flip.gif)](../3d-printed-designs/ditherCam/README.md)

</td>
</tr>
</table>

*CAD renders above (`not hardware footage`) combine the exact enclosure STLs with the C++ firmware UI on a synthetic scene.*

---

## What it is

- **Two-board wireless camera:** Built from a **Waveshare ESP32-S3-RLCD-4.2** display board and a **Seeed Studio XIAO ESP32-S3 Sense** (`OV2640` camera) plugged into a **Seeed Expansion Base** (`0.96"` OLED and buzzer).
- **One captive print:** A print-in-place captive PLA enclosure holds the upright display cradle and a pivoting top pod that flips 180° between Selfie and Forward shooting without screws or glue.
- **Full-screen reflective viewfinder:** The 400 × 300 monochrome screen fills edge-to-edge with ordered dithering and compact overlay badges (`SNAP`, `SELFIE` / `REAR`, `BROWSE`, and battery icon).
- **Photos only, internal flash storage:** Captures save as `600 × 450` grayscale JPEGs directly to onboard flash—no SD card needed, up to 256 photos per board (subject to free flash). Video and microphone recording are disabled.
- **Mini OLED preview:** The Expansion Base OLED (`128 × 64`) displays a letterboxed preview, free flash, and `LIVE` / `REAR` status.

---

## Parts, assembly and first test

| Part / step | What to use |
| --- | --- |
| Display | One [Waveshare ESP32-S3-RLCD-4.2](../../hardware/waveshare-rlcd/README.md), with its own camera-viewfinder firmware |
| Camera stack | One [XIAO ESP32-S3 Sense with the documented OV2640 and Expansion Base](../../hardware/xiao/README.md); keep the stack together during assembly |
| Enclosure | [Captive body/pod, print files and loading guide](../3d-printed-designs/ditherCam/README.md); USB access for setup, optional battery only after checking its actual envelope |
| Explore before printing | [3D flip viewer](https://yury-g.github.io/OpenToy-Coursework/dithercam/) · [assembly walkthrough](https://yury-g.github.io/OpenToy-Coursework/dithercam/assembly/) |
| Build and pair | [Pinned setup and two-target build](docs/SETUP.md); private pairing values stay outside Git |
| Check the result | [Verification record](docs/VERIFICATION.md) · [protocol](docs/PROTOCOL.md) · [enclosure fit limits](../3d-printed-designs/ditherCam/README.md#owner-fit--honest-limitations) |

For the next authorized hardware session, preserve firmware and photos first. Check live preview, one capture, browsing, and manual Selfie/Rear orientation against the controls below. Check the camera's OLED separately. Save the exact source/board versions and observed result; these are proposed repeat checks, not newly completed tests.

[Visual enclosure evolution](../3d-printed-designs/DEVELOPMENT.md) links the retained designs, current print files and shared-mount experiments. The original captive enclosure and new accessory coupons remain separate revisions.

## Final firmware UI

![Final firmware UI contact sheet rendered from shared/FlipCamDisplay.h using a synthetic scene](docs/images/ui-firmware-panel.png)

*`firmware renderer · synthetic scene` — Rendered directly by [`shared/FlipCamDisplay.h`](shared/FlipCamDisplay.h) and [`shared/FlipCamDither.h`](shared/FlipCamDither.h). Panel 3 applies the 180° `REAR` transform to the **same** unflipped test input to show the software rotation (when the pod is physically flipped outward and `REAR` is selected, the resulting photo is upright). Battery icons show `?` where unmeasured.*

---

## Controls

| Input | Action | Notes |
| --- | --- | --- |
| **RLCD `KEY` (`Snap`) — tap** | Take photo (live) / Return to live (gallery) | Saves `600 × 450` grayscale JPEG; brief pause during capture |
| **RLCD `KEY` (`Snap`) — hold ~1 s** | Toggle **`SELFIE` / `REAR`** (live only) | Badge shows hold progress; releasing after switch does not shoot; no-op in gallery |
| **RLCD `BOOT` (`Browse`) — tap** | Browse saved photos newest → older | Stops at `OLDEST` (no wraparound) |
| **RLCD `BOOT` (`Browse`) — hold ~1 s** | Cycle the dither pattern (live only) | Shows the pattern name briefly; release does not open the gallery |
| **Expansion Base `D1` — tap** | Save photo directly on camera board | Separate XIAO flash store; hold disabled |
| **RLCD `PWR`** | Hardware power latch | Power control only |

> [!NOTE]
> **Prototype exceptions:** `RLCD Browse` uses `BOOT` (`GPIO0`) per owner request as an explicit exception to [OpenToy's shared control rules](../../docs/CONTROLS.md), and the full-screen viewfinder omits the [family version/date status bar](../../docs/APP-STATUS-BAR.md).

---

## Dither patterns

With the viewfinder live, hold **Browse** for about one second. Each hold advances once:

**Bayer 4×4 → Bayer 8×8 → Threshold → Floyd–Steinberg → Atkinson → Stochastic → Bayer 4×4.**

Bayer 4×4 is the original look. The new options span a finer ordered grid, hard black and white, two error diffusion styles, and a fixed grain pattern. The selected look is saved. Both boards need the 1.1.0 paired firmware for the new looks. Photos are still saved as grayscale JPEGs; each photo keeps its recorded look for playback.

## Manual mode & orientation

- **No hinge sensor:** Flip the pod manually between Forward (`0°`) and Selfie (`180°`), then hold `Snap` for ~1 s to switch **`SELFIE` ↔ `REAR`**. Mode persists across restarts.
- **90° CW baseline + Rear 180°:** `SELFIE` uses the confirmed 90° CW baseline. Selecting `REAR` rotates the RLCD live preview and **newly saved** photos by an additional 180° while keeping overlay labels upright.
- **OLED & old photos stay fixed:** The mini OLED preview and text orientation remain unchanged (`LIVE` → `REAR` status label only), and previously saved photos are never re-rotated when changing modes.

---

## Engineering appendix & guides

| Topic | Where to go |
| --- | --- |
| **Development log** | [Stage-by-stage design & firmware history](docs/DEVELOPMENT-LOG.md) |
| **Visual design history** | [All 23 preserved historical mockups & CAD studies](docs/visual-history.md) |
| **3D print & assembly** | [Enclosure print & assembly guide](../3d-printed-designs/ditherCam/README.md) · [Interactive assembly guide](https://yury-g.github.io/OpenToy-Coursework/dithercam/assembly/) · [Offline assembly HTML](../3d-printed-designs/ditherCam/assembly/index.html) · [Offline 3D flip viewer](../3d-printed-designs/ditherCam/index.html) |
| **Hardware references** | [Waveshare ESP32-S3-RLCD-4.2](../../hardware/waveshare-rlcd/README.md) · [XIAO ESP32-S3 Sense](../../hardware/xiao/README.md) |
| **Build, protocol & checks** | [Setup, pairing & partitions](docs/SETUP.md) · [USB & FMB1 protocol](docs/PROTOCOL.md) · [Verification & bench status](docs/VERIFICATION.md) · [Third-party licenses](docs/LICENSES.md) |

*Source, CAD and development records are public in [OpenToy-Coursework](https://github.com/yury-g/OpenToy-Coursework). The [assembly guide webpage](https://yury-g.github.io/OpenToy-Coursework/dithercam/assembly/) is also public.*

## Find the code and continue

| Source | Role |
| --- | --- |
| [RlcdCamera](firmware/RlcdCamera/) | Reflective viewfinder, controls and display-side media |
| [SenseCamera](firmware/SenseCamera/) | Camera capture, stream and camera-side media |
| [Shared code](shared/) | Dither/display behavior and pairing/protocol definitions |
| [Build and UI tools](tools/) | Two-target compilation and reproducible synthetic screen previews |
| [Development log](docs/DEVELOPMENT-LOG.md) | Decisions and earlier experiments |

```text
Continue ditherCam from the public yury-g/OpenToy-Coursework repository.
Read projects/ditherCam/README.md, docs/SETUP.md, docs/VERIFICATION.md and
docs/DEVELOPMENT-LOG.md, plus the enclosure README and its fit limitations.
Keep the camera's two firmware roles and photo stores distinct. Start with
source, host checks or CAD; do not replace camera firmware with the Retro Mini
suite. Preserve installed firmware/photos before any authorized device work.
Keep pairing secrets and real captures private. Use the existing CAD and UI
renderers, label simulations, and record each revision's files and test results.
```
