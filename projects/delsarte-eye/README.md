# Delsarte Giant Eye — Four-Device OpenToy Family

[← Root gallery](../../README.md) · [All OpenToy projects](../README.md) · [Interactive viewers](../../docs/INTERACTIVE-VIEWERS.md)

One giant stationary **1886 Stebbins Chart VIII eyeball** (`Normo-normal`) filling each display across **9 approved gaze anchors** on a canonical **10-step clockwise loop** (`Center → Top → Top-Right → Right → Bottom-Right → Bottom → Bottom-Left → Left → Top-Left → Top → wrap to Center`). Every frame outside the sclera aperture mask is mathematically locked (`outside_mask_diff_pixels == 0`).

![Delsarte Giant Eye four-device OpenToy family mockup](images/delsarte-eye-devices-family.png)

*Manufacturer-proportioned device mockups compositing exact installed firmware framebuffers (`E1002 v2.1.0`, `Nesso N1 v2.3.0`, `Waveshare 1.85C Rev 2 v1.0.0`, `Waveshare 7" Touch LCD v1.0.0`). These are software renders — not hardware camera photographs.*

---

## Interactive Browser Viewers (GitHub Pages)

- **[Delsarte Eye 10-Step Timeline Viewer & Editor](https://yury-g.github.io/OpenToy-Coursework/delsarte-eye/)** — inspect all 9 gaze anchors, scrub the 10-step clockwise loop, switch discrete vs. smooth iris glide, or export/import timelines offline ([source](../reterminal-e1002/delsarte-loop/viewer/index.html)).
- **[Arduino Nesso N1 + Modulino Knob Simulator](https://yury-g.github.io/OpenToy-Coursework/delsarte-eye/nesso-simulator/)** — interactive browser port of `NessoDelsarteLogic.h` (`v2.3.0`) with touch retargeting, virtual CW/CCW rotary knob scrubbing, `BtnA`/`BtnB`, and live saccade telemetry ([source](../nesso-n1/delsarte-loop/simulator/index.html)).

---

## Device Matrix & Verification Boundary

| Target Device | Firmware Guide | Screen & Manufacturer Front Envelope | Controls & Motion Mode | Automated Bench Verification |
| --- | --- | --- | --- | --- |
| **Seeed Studio reTerminal E1002** | [`reterminal-e1002/delsarte-loop`](../reterminal-e1002/delsarte-loop/README.md) (`v2.1.0`) | `800 × 480` 7.3" Spectra 6 E-Paper · `176 × 120 mm` ([hardware overview](https://wiki.seeedstudio.com/getting_started_with_reterminal_e1002/#hardware-overview)) | Top buttons (`White-L GPIO4` Pause, `White-R GPIO5` Step, `Green GPIO3` Provenance) · Discrete full refresh (`~22.1 s` `BUSY`) + `60 s` deep-sleep hold | Host C++ test pass (`outside_mask_diff == 0`), target compile, full flash readback digest, natural `CENTER → TOP` timer wake verified |
| **Arduino Nesso N1 + Modulino Knob** | [`nesso-n1/delsarte-loop`](../nesso-n1/delsarte-loop/README.md) (`v2.3.0`) | `240 × 135` off-center Touch TFT in `48 × 24 mm` black case ([TPX00227 drawing, p. 25](https://docs.arduino.cc/resources/datasheets/TPX00227-datasheet.pdf#page=25) · [STL](../../hardware/nesso-n1/originals/Arduino_Nesso_N1.stl)) + Modulino Knob `ABX00107` (`41 × 25.36 mm`, [datasheet p. 9](https://docs.arduino.cc/resources/datasheets/ABX00107-datasheet.pdf#page=9)) | Front `KEY1` (`BtnA`) + bottom `KEY2` (`BtnB`) + `3 × 3` touch + CW/CCW knob immediate takeover · `120 ms` saccadic glide / `480 ms` idle autoplay (`4 s` hold) | Host C++ test pass, target compile, **`621,872 B` exact app flash readback** (`189,785 B` art pack), bench raw encoder `0x3A` sensing verified (no physical end-to-end knob scrub recorded), on-board timings (`9.92–16.81 ms` first transfer, `121–129 ms` settle) measured with synthetically injected inputs |
| **Waveshare 1.85C BOX Rev 2** | [`waveshare-1.85c/delsarte-loop`](../waveshare-1.85c/delsarte-loop/README.md) (`v1.0.0`) | `360 × 360` Round QSPI LCD (`Ø46.08 mm` active window in `Ø58 mm` housing; [`hardware/waveshare-round`](../../hardware/waveshare-round/README.md)) | Center disk + 8 compass touch sectors, `1.2 s` long-press provenance, optional `J6` `0x3A` knob · `120 ms` saccade / `480 ms` autoplay | Host C++ test pass, target compile, `--no-stub` physical readback exact match (`451,706 B` pack, `876,512 B` app), `2,475` error-free touch polls (`disp_errs=0`, amp/radios OFF) |
| **Waveshare 7" Touch LCD** | [App suite → Delsarte](../waveshare-7/app-suite/README.md) · [Standalone history](../waveshare-7/delsarte-loop/README.md) | `800 × 480` 16-bit RGB `ST7262` + `GT911` touch in `192.96 × 110.76 mm` SKU `27078` cover (`154.88 × 86.72 mm` lens VA; [`hardware/waveshare-7`](../../hardware/waveshare-7/README.md)) | `3 × 3` capacitive touch (`120 ms` saccade), `1.2 s` long-press provenance, `4 s` hold → `480 ms` autoplay; optional `H1`/`H2` `3.3 V` signal-matched knob | Host C++ test pass (`GT911` `0x814F` fix + `584,456 B` Toronto leaf 162 pack), `949,168 B` exact `v1.0.1` `app0` readback, `211` `GT911` polls (`touch_ready=3`, `touch_errs=0`, `touch_ack_errs=0`); `v1.0.0` failed real taps (`0x8150` offset) and `v1.0.1` physical tap/panel check remains open |

- **Waveshare `J6` (`1.85C`) & `H1`/`H2` (`7"`) Modulino Knob wiring guides:** See [`projects/waveshare-1.85c/MODULINO-WIRING.md`](../waveshare-1.85c/MODULINO-WIRING.md) for `1.85C` `J6` vs. `J8` (`UART`), and [`projects/waveshare-7/README.md`](../waveshare-7/README.md) + [`hardware/waveshare-7/README.md`](../../hardware/waveshare-7/README.md) for the **7" `H1` swapped `VCC`/`GND` pinout** and mandatory **`H2 = 3V3`** jumper requirement (the 7" knob remained disconnected on bench).
- **Open hardware check on Waveshare `J6` knob (dated bench evidence):** During the **December 9, 2026** automated bench capture, probes to `0x3A` and `0x3B` on `J6` NACKed (`knob_conn=0`, `knob_bad_pinstrap=0`) while the shared `J6` I²C bus (`GPIO11`/`GPIO10`) ran `2,475` error-free `CST816` touch polls (`touch_errs=0`). Firmware safely falls back to touch + autoplay and retries every `2 s`; live physical `J6` knob/cable confirmation remains open.
- **Owner hands-on feedback (December 10, 2026, America/New_York):** After trying the installed earlier trio (`E1002`, `Nesso N1`, `1.85C`), the owner reported overall that the devices work great and approved publishing the showcase before adding the 7-inch port. Later testing of `Waveshare 7" v1.0.0` showed physical finger taps did not move the eye (`0x8150` read offset); `v1.0.1` fixes the `GT911` `0x814F` read offset and still awaits physical visual/tap confirmation. Individual control gestures and external `J6`/`H1` knob hardware are not separately validated from that general feedback.

---

## Shared Artwork, Provenance & Reproducible Mockups

- **Source plates:** *Chart VIII: Attitudes of the Eyeball*, Genevieve Stebbins, *Delsarte System of Dramatic Expression* (New York: Edgar S. Werner, 1886, printed p. 142), public domain — see [`SOURCES.md`](../reterminal-e1002/delsarte-loop/artwork/SOURCES.md) (`582 × 765` plate for `E1002`, `Nesso N1`, `1.85C`), the `2174 × 3158` Toronto / Robarts leaf 162 crop used on the `800 × 480` Waveshare 7" port ([`projects/waveshare-7/delsarte-loop/SOURCES.md`](../waveshare-7/delsarte-loop/SOURCES.md)), [1886 Chart VIII PDF (printed p. 142 / PDF p. 162)](https://www.actingarchives.it/catalogo_files/Delsarte%20System%20of%20Dramatic%20Expression%20-%201886.pdf#page=162), and [Internet Archive digitization (p. 142)](https://archive.org/details/delsartesystemof00stebuoft/page/142/mode/2up). Plate illustrator is undocumented/uncertain in the 1886 edition.
- **Derived reconstructions:** The stationary giant eyeball crops, editable SVG master ([`delsarte-peeking-master-reconstruction.svg`](../reterminal-e1002/delsarte-loop/artwork/delsarte-peeking-master-reconstruction.svg)), procedural smooth iris compositors, and device-framed mockups are explicitly labeled reconstructions/simulations.
- **Portable animated exports (E1002 `previews/`):** [`40-frame preview GIF (640×384)`](../reterminal-e1002/delsarte-loop/previews/delsarte-peeking-loop-640x384.gif) · [`40-frame email signature GIF (280×168)`](../reterminal-e1002/delsarte-loop/previews/delsarte-signature-280x168.gif) · [`Static 280×168 PNG`](../reterminal-e1002/delsarte-loop/previews/delsarte-signature-280x168.png).
- **Device mockup generator:** Re-render all device-framed PNGs/GIFs and this hub's family hero locally with:

```bash
uv run --with pillow python3 tools/render_delsarte_device_mockups.py
```
