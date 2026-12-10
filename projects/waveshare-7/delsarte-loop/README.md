# Delsarte Smooth-Gaze Giant Eye — Waveshare 7" Touch LCD (`v1.0.0`)

[← Waveshare 7" track](../README.md) · [Four-device Delsarte family](../../delsarte-eye/README.md) · [Hardware reference & schematic](../../../hardware/waveshare-7/README.md) · [Artwork attribution](SOURCES.md)

Offline native **`800 × 480`** stationary **1886 Stebbins Chart VIII Giant Eye (`v1.0.0`)** for **`ESP32-S3-Touch-LCD-7` (SKU `27078`, `V1.2`)**. One stationary eyeball fills the screen rim-to-rim across the canonical **9 gaze anchors** and **10-step clockwise loop** (`Center → Top → Top-Right → Right → Bottom-Right → Bottom → Bottom-Left → Left → Top-Left → Top → wrap to Center`), with smooth sub-pixel iris gliding inside a locked sclera mask (`outside_mask_diff_pixels == 0`, zero software draw errors `disp_errs=0` over continuous PSRAM RGB scanout; physical display appearance remains unverified at release).

| Default View (Touch SKU `27078` Mockup) | Provenance Modal (`1.2 s` Long-Press) | Smooth Clockwise Motion (Simulated) |
| --- | --- | --- |
| [<img src="previews/ws7-device-framed-center.png" alt="Waveshare 7-inch touch LCD mockup showing centered Delsarte eye" width="290">](previews/ws7-device-framed-center.png) | [<img src="previews/ws7-device-framed-provenance.png" alt="Waveshare 7-inch touch LCD mockup showing Chart VIII provenance modal" width="290">](previews/ws7-device-framed-provenance.png) | [<img src="previews/ws7-device-framed-smooth.gif" alt="Simulated smooth iris motion in Waveshare 7-inch mockup" width="290">](previews/ws7-device-framed-smooth.gif) |

*Device-framed images above are dimension-based software mockups (`192.96 × 110.76 mm` cover glass, `154.88 × 86.72 mm` lens VA, `4 × R7.89` corners) compositing exact `800 × 480` RGB565 LUT output — not camera photographs or live video.*

---

## Artwork Choice & Registration Audit (Toronto `2174 × 3158` Leaf 162)

- **Native Plate Comparison (`800 × 480`):** Unlike `240 × 135` (Nesso) and `360 × 360` (Waveshare `1.85C`), the 7-inch `800 × 480` RGB panel resolves individual concentric iris rings and brow cross-hatching. Comparing the repository's `582 × 765` derivative against the `2174 × 3158` University of Toronto Chart VIII scan ([`delsartesystemof00stebuoft`](https://archive.org/details/delsartesystemof00stebuoft), leaf 162, p. 142) showed crisper concentric iris engraving and natural 1886 paper/ink modulation with zero synthetic linework.
- **Stationary Registration:** The lossless `383 × 189` Toronto crop ([`delsarte-1886-toronto-chart-viii-normo.png`](artwork/delsarte-1886-toronto-chart-viii-normo.png)) is registered (`NCC = 0.8506`) directly onto the shared Chart VIII sclera aperture polygon (`482 × 210` dirty bounding box `(93, 158, 575, 368)`), leaving the E1002, Nesso, and `1.85C` assets unchanged.

| 3 × 3 Gaze Anchors | Smooth Iris Glide Strip | Diff Audit (`0 px` outside mask) | 1:1 Plate vs. SVG Notes |
| --- | --- | --- | --- |
| [<img src="previews/ws7-gaze-3x3-sheet.png" alt="3x3 grid of all nine registered Delsarte gaze anchors" width="215">](previews/ws7-gaze-3x3-sheet.png) | [<img src="previews/ws7-smooth-motion-strip.png" alt="Sub-pixel smooth iris glide strip across normalized t=0..1" width="215">](previews/ws7-smooth-motion-strip.png) | [<img src="previews/ws7-diff-audit-800x480.png" alt="Sclera mask invariance proof showing motion strictly inside polygon" width="215">](previews/ws7-diff-audit-800x480.png) | [<img src="previews/ws7-plate-vs-svg-1to1.png" alt="1:1 plate engraving fidelity comparison notes" width="215">](previews/ws7-plate-vs-svg-1to1.png) |

---

## Controls & Optional `H1` / `H2` Modulino Knob Rules

- **`GT911` Capacitive Touch (`0x5D`, `800 × 480`):**
  - **Tap anywhere in the `3 × 3` grid:** Immediately retargets the iris to the matching gaze with a crisp **`120 ms`** ease-in-out cubic saccade (`160 ms` across opposite extrema), holds manual gaze for **`4 s`**, then resumes calm **`480 ms`** clockwise autoplay (`1,720 ms` hold per anchor).
  - **Long-press (`>= 1.2 s`) anywhere:** Toggles the offline **Provenance & Attribution** modal; tapping or long-pressing returns cleanly to the artwork.
- **Optional External Arduino Modulino Knob (`ABX00107`, `0x3A`/`0x3B`):**
  - **Current bench state:** **Left disconnected** (`knob_conn=0`). Do **not** plug a standard Qwiic lead into `H1` (`HY2.0-4P`) — check **`H2` = `3V3`** (`1–2`) first and build a **signal-matched `HY2.0 ↔ JST-SH` adapter** (`H1` swaps `VCC`/`GND` relative to Qwiic).
  - Firmware polls `0x3A`/`0x3B` read-only with a `2 s` retry and strict `modulinoPinstrapValid()` checking. On V1.2's shared I²C0 bus, `CH422G` ACKs a secondary address in that range, so the firmware rejects pinstrap mismatches (`knob_bad_pinstrap`) without attaching or disturbing `CH422G` or `GT911`.

---

## Build, Host Tests & Verification Summary (`v1.0.0`)

```bash
# 1. Regenerate Toronto-derived pack, previews & invariants
uv run --with pillow --with numpy python3 projects/waveshare-7/delsarte-loop/tools/build_ws7_delsarte.py

# 2. Run C++17 host unit tests (logic, timeline, composer, pinstrap validation)
SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk \
  /Library/Developer/CommandLineTools/usr/bin/clang++ -std=c++17 -Wall -Wextra -Werror \
  -I projects/waveshare-7/delsarte-loop/firmware/Waveshare7DelsarteLoop \
  projects/waveshare-7/delsarte-loop/tests/test_ws7_delsarte.cpp \
  -o /tmp/test_ws7_delsarte && /tmp/test_ws7_delsarte

# 3. Compile target binary (FlashMode=dio matches original factory header e9 06 02 4f)
/opt/homebrew/bin/arduino-cli compile \
  --fqbn "esp32:esp32:esp32s3:FlashSize=16M,FlashMode=dio,PSRAM=opi,PartitionScheme=huge_app,CDCOnBoot=default,USBMode=hwcdc" \
  projects/waveshare-7/delsarte-loop/firmware/Waveshare7DelsarteLoop
```

| Check Category | Observed Verification (2026-12-10) | Scope / Open Physical Check |
| --- | --- | --- |
| **Artwork & Host Tests** | `584,456 B` PackBits-RLE pack (`sha256` prefix `f5be883ce8de5e82`), `outside_diffs = 0`, `clang++` host suite **PASS** | Software invariant & C++ logic |
| **Target Build & Flash** | `948,624 B` `.ino.bin` (`30%` of `3,145,728 B` `app0`), flashed to `0x10000` only, `verify-flash` & byte-for-byte `read-flash` SHA-256 exact match; non-app partitions verified untouched (`bootloader+pt`, `nvs`, `otadata`, `spiffs`, `coredump`) | Pre-write 16 MiB private backup verified |
| **Board Init & I²C** | `WS7_STATUS`: `ready=1 ch422g=1 panel=800x480 gt911_addr=0x5D gt911_pid=911? gt911_max=800x480 disp_errs=0 touch_errs=0`, `591` error-free `GT911` polls (`594 µs` last / `1,305 µs` max I²C) | Electrical bus & display scanout; `knob_conn=0` |
| **Draw & Motion Timing** | Full-frame draw `126–127 ms`; `482 × 210` dirty sclera blit `40.8–45.8 ms` (`max 92.1 ms`); synthetic command first draw `84.6–86.6 ms`, full settle `220 ms` (`SYN_TOUCH`, `SYN_KNOB`, `SYN_PROV`) | Measured on board using serial-injected synthetic commands |
| **Physical Appearance & Touch** | **Open** | Physical LCD appearance, fingertip `3 × 3` touch, and long-press provenance remain unverified until owner visual confirmation |
