# Arduino Nesso N1 + Modulino Knob — Delsarte Smooth-Gaze Giant Eye

> **Installed Hardware Baseline (`v2.3.0`) vs. Current Source (`v2.4.0-ota-rc1` OTA Candidate):**
> The hardware unit on the bench remains on verified **`v2.3.0`** (`621,872 B` installed app flash readback from pre-OTA commit `38764d96`). Current `main` holds the off-device **`v2.4.0-ota-rc1` compile-only OTA integration candidate**, which fails closed (`NESSO_PRIVATE_ENROLLMENT_PRESENT = false`) without out-of-Git private enrollment credentials and has **not** been flashed to hardware.

[← Delsarte Giant Eye family hub](../../delsarte-eye/README.md) · [All Nesso projects](../../nesso/README.md) · [Interactive Browser Simulator](https://yury-g.github.io/OpenToy-Coursework/delsarte-eye/nesso-simulator/) · [Offline Simulator HTML](simulator/index.html)

Offline native `240 × 135` (`rotation = 1`) artwork interaction for the **Arduino Nesso N1** (`TPX00227`, `ESP32-C6`) and **Arduino Modulino Knob** (`ABX00107`, `0x3A`, alt `0x3B`): **one giant stationary 1886 eyeball** filling the display rim-to-rim (`~96%` width) across **9 approved anchor keyframes** (`0..8`) on the canonical **10-step clockwise timeline** (`[4, 1, 2, 5, 8, 7, 6, 3, 0, 1]`, `Top` bridges `Center`), with **120 ms saccadic manual motion** and **480 ms calm idle autoplay** strictly inside the fixed sclera aperture mask.

## Device-Framed Screen Previews

*Manufacturer-proportioned mockups (`48 × 24 mm` black Nesso N1 case with off-center display & front `KEY1` user button per [TPX00227 datasheet, Sec. 9 p. 25](https://docs.arduino.cc/resources/datasheets/TPX00227-datasheet.pdf#page=25) and [M5Stack/Arduino STL](../../../hardware/nesso-n1/originals/Arduino_Nesso_N1.stl), paired at matching scale with `41 × 25.36 mm` Modulino Knob `ABX00107` per [datasheet p. 9](https://docs.arduino.cc/resources/datasheets/ABX00107-datasheet.pdf#page=9)) framing exact `240 × 135` archival RGB565 composited outputs — not hardware photographs or real-time camera videos.*

| Default Artwork (`Center`, Step 0/9) | Provenance Modal (Knob Press / `BtnB`) |
| --- | --- |
| [<img src="previews/nesso-device-framed-center.png" alt="Dimension-based Nesso N1 and Modulino Knob mockup showing Center Delsarte eye" width="420">](previews/nesso-device-framed-center.png) | [<img src="previews/nesso-device-framed-provenance.png" alt="Dimension-based Nesso N1 and Modulino Knob mockup showing Provenance modal" width="420">](previews/nesso-device-framed-provenance.png) |

<details>
<summary>Animated smooth motion preview, transition strip &amp; 3×3 anchor sheet (expand)</summary>

![Simulated smooth motion in Nesso N1 and Modulino Knob frame](previews/nesso-device-framed-smooth.gif)

*Simulated smooth clockwise glide (`120 ms` manual saccade / `480 ms` idle autoplay) rendered using the exact `240 × 135` archival sclera-masked compositor.*

![Smooth transition strip](previews/nesso-smooth-motion-strip.png)

![3x3 anchor sheet](previews/nesso-gaze-3x3-sheet.png)

</details>

---

## Architecture & Controls

- **Compact layered representation & dirty-rectangle compositing:** Stores one stationary `240 × 135` base frame, one 1-bit cropped sclera mask (`146 × 65`), one premultiplied 1886 iris/pupil luma patch (`74 × 74`), and the exact 9 approved anchor crops (`189,785 B` / `185.3 KiB` total PROGMEM pack — hash `855fef614f927c3f`). Settled endpoints match the approved anchor frames bit-for-bit; intermediate motion renders ONLY the `146 × 65` sclera dirty rectangle with **`outside_mask_diff_pixels == 0`**.
- **Portable responsive interaction & ownership contract ([`NessoDelsarteLogic.h`](firmware/NessoDelsarteLoop/NessoDelsarteLogic.h)):**
  1. **Provenance modal:** Knob press or `BtnB` toggles the attribution card; Knob press, `BtnB`, `BtnA`, or deliberate tap (with lift-suppression) returns while preserving the exact timeline cursor (`0..9`). Discloses the 1886 source, uncertain artist, 9-anchor reconstruction, and procedural in-betweens.
  2. **Modulino Knob immediate takeover (`0x3A`, alt `0x3B` fallback, `10 ms` poll, read-only 4-byte I²C packet):** CW/CCW scrubs the 10-step clockwise route forward/reverse immediately from the live visible pupil — even during an active touch or mid-glide. Suppresses continued samples from that same touch until release without re-arming the `4000 ms` hold from suppressed contact.
  3. **Active touch (`3 × 3` screen grid, `rotation = 1`, `10 ms` poll):** Fresh touch retargets immediately from the live visible pupil (`120 ms` saccadic `easeOutCubic`). Duplicate samples held in the same cell never restart an in-flight transition.
  4. **Zero-jump autoplay resume:** After `4000 ms` of manual inactivity, clockwise autoplay smoothly glides (`480 ms` `easeInOutCubic` + `1720 ms` anchor hold = `2200 ms`/step) directly from the visible pupil position to the next clockwise neighbor, with `0` redraws while settled.
- **Preserved hardware driver reliability:** NXP UM10204 §3.1.16 9-clock `SYS_I2C` bus recovery, unified `100 kHz` I²C across `FT5x06` (`0x38`) and Modulino Knob (`0x3A`), FIFO SPI workaround (`dma_channel = 0`), `bus_shared = false`, `M5.Display.convertRawXY(&pt, 1)`, PI4IO `BtnA`/`BtnB` boot-prime, and non-blocking USB-CDC diagnostics.

## Bench Evidence & Reproducible Build

All commands below run verbatim from the repository root. Both the staged OTA wrapper (recommended when supplying `--private-enrollment` outside Git) and direct `clang++` / `arduino-cli` invocations are supported (`NessoOtaBridge.h` resolves `OtaPolicy.h` and `Esp32HttpsOtaAdapter.h` via `-I shared/opentoy_ota` / staged copies first, falling back via `__has_include` to `../../../../../shared/opentoy_ota/`).

### Current Source (`v2.4.0-ota-rc1` off-device OTA candidate)

```bash
# 1. Regenerate the 189,785 B native art pack (hashes must stay unchanged)
uv run --with pillow python3 projects/nesso-n1/delsarte-loop/tools/build_nesso_delsarte.py \
  --e1002-manifest projects/reterminal-e1002/delsarte-loop/manifest.json

# 2. Run host C++ regression tests (with explicit -I shared/opentoy_ota; bare clang++ without -I also passes)
clang++ -std=c++17 -Wall -Wextra -Werror -I shared/opentoy_ota \
  projects/nesso-n1/delsarte-loop/tests/test_nesso_delsarte.cpp -o /tmp/test_nesso
/tmp/test_nesso

# 3. Compile-check the fail-closed OTA candidate (staged externally outside Git; never uploads)
python3 projects/nesso-n1/delsarte-loop/tools/build_nesso_ota_candidate.py \
  --output-dir /tmp/nesso-v24-ota

# 4. Or compile directly in-tree with arduino-cli via the __has_include header fallback
arduino-cli compile --fqbn esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB \
  --build-path /tmp/nesso-v24-direct projects/nesso-n1/delsarte-loop/firmware/NessoDelsarteLoop
```

### Reproducing the Installed `v2.3.0` Baseline (Pre-OTA)

To inspect or build the exact offline firmware revision installed on December 9, 2026 (`commit 38764d9603fbfe2155110d50ec235714911ea8c4`, before `shared/opentoy_ota` integration):

```bash
git worktree add --detach /tmp/opentoy-nesso-v23 38764d9603fbfe2155110d50ec235714911ea8c4
arduino-cli compile --fqbn esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB \
  --build-path /tmp/nesso-v23 /tmp/opentoy-nesso-v23/projects/nesso-n1/delsarte-loop/firmware/NessoDelsarteLoop
git worktree remove /tmp/opentoy-nesso-v23
```

**Verification summary:**
- **Dated `v2.3.0` bench checks (December 9, 2026):** Host C++ test suite (`test_nesso_delsarte.cpp`) and `arduino_nesso_n1` compile passed; exact **`621,872 B` app flash readback** (`bce1123439772b1e...`) matched installed firmware (**`189,785 B`** embedded art pack, hash `855fef614f927c3f`). Bench raw encoder position changed across captures (`0x3A`, pinstrap `0x74`, `-13 → -31 → -38`), verifying I²C encoder sensing, while no physical end-to-end knob scrub was recorded during the bounded bench run. On-board timing telemetry (`knob_i2c_us=561–586 µs`, `touch_i2c_us=1532–1692 µs`, **`9.92–16.81 ms` first changed display transfer**, **`121–129 ms` full settle**, `480 ms` autoplay glide) was measured on the actual board using synthetically injected input events — not physical hand-turn or finger-tap timing.
- **Off-device `v2.4.0-ota-rc1` compile & host status (December 11, 2026):** Host suite (`8` test groups) and `app3M_fat9M_16MB` ESP32-C6 compile pass off-device with fail-closed default trust; live hardware OTA qualification remains pending reconnect & private enrollment.
- **Owner hands-on feedback (December 10, 2026, America/New_York):** Owner reported generally that the installed trio works great; individual gestures or knob turns were not separately itemized in that general feedback. Source plate: *Chart VIII* (Stebbins 1886, [printed p. 142 PDF](https://www.actingarchives.it/catalogo_files/Delsarte%20System%20of%20Dramatic%20Expression%20-%201886.pdf#page=162) · [Internet Archive p. 142](https://archive.org/details/delsartesystemof00stebuoft/page/142/mode/2up)).
