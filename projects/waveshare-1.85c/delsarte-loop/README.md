# Waveshare 1.85C BOX (Rev 2) — Delsarte Smooth-Gaze Giant Eye (`v1.0.0`)

[← Delsarte Giant Eye family hub](../../delsarte-eye/README.md) · [Waveshare 1.85C device track](../README.md) · [Modulino Knob J6 Wiring Guide](../MODULINO-WIRING.md)

Offline native `360 × 360` round artwork interaction for the **Waveshare `ESP32-S3-Touch-LCD-1.85C-BOX-EN` Rev 2** (`ST77916` QSPI + `CST816` touch + optional single `J6` I²C **Arduino Modulino Knob `ABX00107`**): **one giant stationary 1886 eyeball** centered across the circular viewport across **9 approved anchor keyframes** (`0..8`) on the canonical **10-step clockwise timeline** (`[4, 1, 2, 5, 8, 7, 6, 3, 0, 1]`), with **120 ms saccadic manual motion** and **480 ms calm idle autoplay** strictly inside the fixed sclera aperture mask.

## Device-Framed Screen Previews

*Dimension-based mockups (`Ø58 mm` housing, `Ø46.08 mm` visible touch window) framing exact `360 × 360` circular framebuffers and external rim port landmarks — not hardware photographs or real-time camera videos.*

| Default Artwork (`Center`, Step 0/9) | Provenance Modal (1.2 s Long-Press / Knob Press) |
| --- | --- |
| [<img src="previews/round-device-framed-center.png" alt="Dimension-based Waveshare 1.85C Rev 2 mockup showing exact 360x360 Center eye framebuffer" width="420">](previews/round-device-framed-center.png) | [<img src="previews/round-device-framed-provenance.png" alt="Dimension-based Waveshare 1.85C Rev 2 mockup showing exact 360x360 circular Provenance modal" width="420">](previews/round-device-framed-provenance.png) |

<details>
<summary>Animated smooth motion preview, transition strip &amp; 3×3 anchor sheet (expand)</summary>

![Simulated smooth motion in Waveshare 1.85C Rev 2 round frame](previews/round-device-framed-smooth.gif)

*Simulated smooth clockwise glide (`120 ms` manual saccade / `480 ms` idle autoplay) rendered using the exact `360 × 360` circular compositor.*

![Round smooth transition strip](previews/round-smooth-motion-strip.png)

![Round 3x3 anchor sheet](previews/round-gaze-3x3-sheet.png)

</details>

---

## Architecture & Controls

- **Compact layered representation & fast QSPI strip updates:** Stores one `360 × 360` base frame, one 1-bit cropped sclera mask (`213 × 93`), one premultiplied 1886 iris/pupil luma patch (`106 × 106`), exact 9 approved anchor crops, a pre-byte-swapped big-endian archival RGB565 LUT, and one circular-safe provenance card (`451,706 B` / `441.1 KiB` total PROGMEM pack — hash `36ccf637d5f41861`). Intermediate iris frames transfer only the two 60-row `ST77916` DMA strips overlapping `sclera_bbox` with **`outside_mask_diff_pixels == 0`**.
- **Portable responsive interaction contract ([`RoundDelsarteLogic.h`](firmware/WaveshareDelsarteLoop/RoundDelsarteLogic.h)):**
  - **Circular 9-zone touch (`CST816` `0x15`, `10 ms` poll):** Center disk (`r <= 58 px`) selects `CENTER`; eight 45° compass sectors select rim directions. Fresh tap/drag retargets immediately (`120 ms` `easeOutCubic` saccade); duplicate held samples in the same sector never restart an in-flight transition.
  - **Deliberate provenance modal:** Stationary long-press (`>= 1200 ms` within `24 px`) or qualified `J6` Modulino Knob press toggles the circular provenance card without stealing ordinary taps; tap or press again to return to the exact preserved timeline cursor (`0..9`).
  - **Optional single `J6` Modulino Knob (`0x3A`, alt `0x3B`, `10 ms` read-only 4-byte I²C packet):** Takes over immediately from the live visible pupil even during an active touch/glide, scrubs forward/reverse across `[4, 1, 2, 5, 8, 7, 6, 3, 0, 1]`, suppresses continued samples from that same touch until release without re-arming the `4000 ms` hold, and never blocks touch or autoplay when absent/disconnected (`2 s` retry). Zero `UART` (`J8` `GPIO43`/`GPIO44`) activity, zero broad scans, zero config writes. See [`MODULINO-WIRING.md`](../MODULINO-WIRING.md) before connecting any cable.
  - **Hardware silence:** Speaker amplifier (`GPIO 15`) held `LOW`; audio codec (`ES8311`), microphone (`ES7210`), Wi-Fi, and BLE remain off.
- **Vendor attribution:** Uses the Waveshare `ST77916` QSPI init sequence with bundled [`LICENSE.vendor`](firmware/WaveshareDelsarteLoop/LICENSE.vendor) (Apache-2.0) and [`THIRD-PARTY.md`](firmware/WaveshareDelsarteLoop/THIRD-PARTY.md).

## Bench Evidence & Reproducible Build

```bash
uv run --with pillow python3 projects/waveshare-1.85c/delsarte-loop/tools/build_round_delsarte.py
clang++ -std=c++17 -Wall -Wextra -Werror projects/waveshare-1.85c/delsarte-loop/tests/test_round_delsarte.cpp -o /tmp/test_round
/tmp/test_round
arduino-cli compile \
  --fqbn esp32:esp32:esp32s3:FlashSize=16M,FlashMode=dio,PSRAM=opi,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=app3M_fat9M_16MB \
  --build-path /tmp/round-delsarte projects/waveshare-1.85c/delsarte-loop/firmware/WaveshareDelsarteLoop
```

**Verification summary:**
- Host C++ suite (`test_round_delsarte.cpp`), `esp32s3` target build, `--no-stub` physical flash readback exact match (`876,512 B`, SHA-256 `a0fc492ac055f656...`), and live USB telemetry (`ready=1`, `360×360`, `disp_errs=0`, `touch_samples=2475`, `touch_errs=0`, `amp=0 audio=off mic=off radio=off`) passed on the bench.
- **External `J6` knob status (dated bench evidence, open check):** In the **December 9, 2026** automated bench capture, probes to `0x3A`/`0x3B` on `J6` NACKed (`knob_conn=0`, `knob_bad_pinstrap=0`) while the shared `J6` I²C bus ran `2,475` error-free touch polls; firmware continues touch + autoplay normally and retries `J6` every `2 s`, leaving physical `J6` knob/cable confirmation open.
- **Owner hands-on feedback (December 10, 2026, America/New_York):** Owner reported generally that the installed trio works great; individual gestures and external `J6` knob hardware were not separately confirmed by that general report.
