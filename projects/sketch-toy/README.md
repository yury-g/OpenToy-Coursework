# SketchToy — OpenToy Retro Mini

An Etch A Sketch–style drawing toy on the Waveshare ESP32-S3-RLCD-4.2, with a separate SparkFun Qwiic joystick on the right and an Adafruit Mini I²C gamepad on the left. Draw continuous marks, erase locally, and change brush width and shape.

[Current firmware, installation status and controls](../waveshare-rlcd-4.2/firmware/SketchToy/README.md) · [RLCD platform](../waveshare-rlcd-4.2/README.md) · [OpenToy app stack](../../README.md#app-support-matrix)

## See the drawing happen

![A smiley drawn through SketchToy's simulated joystick inputs](images/smiley.gif)

This animation drives the production C++ controller, stroke and display code with simulated inputs. It is not a recording of the physical screen. The left stick moves the eraser; the right stick draws, and holding its click makes the line bold. The on-screen mini controls show the inputs as they happen. See [the reproducible trace](../waveshare-rlcd-4.2/tools/draw_smiley.py).

Reproduce from the repository root:

```sh
python3 projects/waveshare-rlcd-4.2/tools/draw_smiley.py --out-dir /private/path/smiley --build-dir /private/path/smiley-build
```

The GIF plays 14.82 seconds (including a final hold); this demonstration is slowed for viewing. The virtual input trace spans 8.51 seconds. Its simulated 25 FPS and 50 ms maximum sample-to-transfer latency are not physical-screen measurements.

## Device in its enclosure and outside

| Retro Mini assembly design | Board outside the enclosure |
| --- | --- |
| ![Retro Mini electronics seated in the open chassis](images/retro-mini-electronics.png) | ![Waveshare board outside a Retro Mini enclosure](../../hardware/waveshare-rlcd/previews/product.webp) |

Left: saved CAD assembly view showing the landscape screen, left gamepad and right SparkFun joystick. Right: Waveshare's product photograph, showing its example display rather than SketchToy. These are reference views, not photographs of this owner's assembled unit.

| Rounded front cover | Covers separated |
| --- | --- |
| ![Rounded Retro Mini enclosure with front cover](images/retro-mini-rounded.png) | ![Earlier Retro Mini CAD assembly with covers separated](images/retro-mini-covers.png) |

The rounded shell is the later enclosure design; the separated-cover image illustrates the earlier assembly layout. These CAD renders do not independently verify printed fit. The owner reports an assembled Retro Mini.

## Controls

| Input | Action |
| --- | --- |
| Right SparkFun stick | Move and draw |
| Hold right stick click | Temporary bold line; release to restore the chosen width |
| Left gamepad stick | Move and erase under the brush |
| SELECT / START | Smaller / larger brush, 1–31 pixels |
| A / B / X | Round / square / diamond |
| Y | Hide or restore the status, mini controls and timing overlay |

Both sticks share one drawing point. Erase takes priority if both move. The left stick has no click switch. The canvas and stroke positions remain unchanged when overlays are hidden.

## Hardware and build

- Waveshare ESP32-S3-RLCD-4.2: reflective monochrome screen, used at 400 × 300 landscape.
- SparkFun Qwiic joystick: I²C `0x20`, firmware 2.6; click register `0x07`, active low.
- Adafruit Mini I²C gamepad, product 5743: I²C `0x50`; analog stick and six buttons.
- Shared I²C: SDA GPIO13, SCL GPIO14. No audio or radio required.

SketchToy is a separate installable app in the OpenToy catalog, not a runtime app-switching launcher. Its [firmware guide](../waveshare-rlcd-4.2/firmware/SketchToy/README.md) owns the current version, build commands, local interactive preview, measured timing and verification limits. Previous apps and full recovery backups are retained privately.

## Image sources

The three Retro Mini views are the owner's saved November 27 enclosure CAD/viewer renders, reused here without altering the designs. The board photograph and reuse notice are documented in the [Waveshare hardware guide](../../hardware/waveshare-rlcd/README.md#sources-and-reuse). The smiley is generated from this repository's production SketchToy code; its source trace is provided above.
