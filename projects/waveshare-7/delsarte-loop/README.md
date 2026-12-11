# Delsarte Smooth-Gaze Giant Eye — Waveshare 7" Touch LCD

> **Installed Hardware (`v1.0.1`, 1-Slot `huge_app`) vs. Live Read-Only Check (Dec 11) vs. Current Source (`v1.1.0-ota-rc1`, Compile-Only):**
> The hardware unit on the bench remains untouched on installed **`v1.0.1`** (`949,168 B`) and the factory 5-entry `huge_app` table (`c798c117...`). December 11 read-only ROM qualification verified `8/8` flash digests on silicon (including `3 MiB` `0xFF` at `0x400000..0x700000` and upper `9 MiB`), while observing `GPIO8/SDA=0` with `H2`/cable still unresolved (`0` flash writes, no legacy `v1.0.1` boot). Current `main` holds the off-device **`v1.1.0-ota-rc1`** signed OTA + USB preflight integration (`knob_policy=fail_closed_disabled`, compile-only, fail-closed without out-of-Git private enrollment, not flashed).

[← Waveshare 7" track](../README.md) · [Four-device Delsarte family](../../delsarte-eye/README.md) · [Hardware reference & schematic](../../../hardware/waveshare-7/README.md) · [Artwork attribution](SOURCES.md)

Offline native **`800 × 480`** stationary **1886 Stebbins Chart VIII Giant Eye (`v1.0.1`)** for **`ESP32-S3-Touch-LCD-7` (SKU `27078`, `V1.2`)**. One stationary eyeball fills the screen rim-to-rim across the canonical **9 gaze anchors** and **10-step clockwise loop** (`Center → Top → Top-Right → Right → Bottom-Right → Bottom → Bottom-Left → Left → Top-Left → Top → wrap to Center`), with smooth sub-pixel iris gliding inside a locked sclera mask (`outside_mask_diff_pixels == 0`, zero software draw errors `disp_errs=0` over continuous PSRAM RGB scanout; physical display appearance remains unverified at release).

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
  - **Current fail-closed default (`v1.1.0-ota-rc1`):** **`knob_policy=fail_closed_disabled`** (`knob_enabled=0`) — performs **zero** I²C reads or writes to `0x3A`/`0x3B` until electrical qualification confirms **`H2 = 3V3` (`1–2`)** and a continuity-verified **signal-matched `HY2.0 ↔ JST-SH` crossover adapter** (`H1` swaps `VCC`/`GND` relative to Qwiic). For future 3-knob modular bus options, see [Command Deck Readiness](../../../docs/COMMAND-DECK-READINESS.md).
  - When explicitly enabled after qualification, `Ws7DelsarteLogic.h` polls `0x3A`/`0x3B` strictly with read-only 4-byte `Wire.requestFrom` packets (`0` write-direction probes on the shared `CH422G` `0x38..0x3B` write space), validates `raw[3] <= 1` and `modulinoPinstrapValid()`, and applies 3-sample button glitch filtering.

---

## Build, Host Tests & Verification Summary (`v1.1.0-ota-rc1` Off-Device Candidate vs `v1.0.1` Installed Baseline)

All commands below run verbatim from the repository root:

```bash
# 1. Regenerate Toronto-derived art pack, previews & invariants
uv run --with pillow --with numpy python3 projects/waveshare-7/delsarte-loop/tools/build_ws7_delsarte.py

# 2. Run C++17 host unit tests (with explicit -I shared/opentoy_ota; bare clang++ also passes via __has_include fallback)
clang++ -std=c++17 -Wall -Wextra -Werror -I shared/opentoy_ota \
  projects/waveshare-7/delsarte-loop/tests/test_ws7_delsarte.cpp \
  -o /tmp/test_ws7_delsarte && /tmp/test_ws7_delsarte

# 3. Compile-check fail-closed v1.1.0-ota-rc1 externally outside Git (normal build entry; never uploads)
python3 projects/waveshare-7/delsarte-loop/tools/build_ws7_ota_candidate.py \
  --output-dir /tmp/ws7-v11-ota

# 4. Or compile directly in-tree via arduino-cli (__has_include resolves shared/opentoy_ota; FlashMode=dio)
arduino-cli compile \
  --fqbn "esp32:esp32:esp32s3:FlashSize=16M,FlashMode=dio,PSRAM=opi,PartitionScheme=huge_app,CDCOnBoot=default,USBMode=hwcdc" \
  --build-path /tmp/ws7-v11-direct projects/waveshare-7/delsarte-loop/firmware/Waveshare7DelsarteLoop

# 5. OFFLINE DRY-RUN ONLY: verify 16 MiB dual-OTA migration candidate against a local 16 MiB backup image
python3 tools/ota/ws7_partition_migration.py dry-run-image \
  --csv projects/waveshare-7/delsarte-loop/partitions/ws7_dual_ota_16mb.csv \
  --image /path/to/private-16mb-backup.bin
```

### Reproducing the Installed `v1.0.1` Baseline (`GT911 0x814F`)

```bash
git worktree add --detach /tmp/opentoy-ws7-v101 603f2029ff39e7edbcf64c728be0a04b95240f76
arduino-cli compile \
  --fqbn "esp32:esp32:esp32s3:FlashSize=16M,FlashMode=dio,PSRAM=opi,PartitionScheme=huge_app,CDCOnBoot=default,USBMode=hwcdc" \
  --build-path /tmp/ws7-v101 /tmp/opentoy-ws7-v101/projects/waveshare-7/delsarte-loop/firmware/Waveshare7DelsarteLoop
git worktree remove /tmp/opentoy-ws7-v101
```

| Check Category | Observed Verification | Scope / Open Physical Check |
| --- | --- | --- |
| **Offline Migration Dry-Run (`ws7_dual_ota_16mb`)** | `executionMode=offline-dry-run-only` (`livePreflightImplemented=false`): candidate table `sha256=06665374...`, valid historical `otadata` (`seq=1, UNDEFINED, CRC ok`), preserves all 5 original entries + upper non-`0xFF` sectors (`35,986 B`) | Live preflight of `0x8000`, `0xe000`, and `0x400000..0x700000` still required before any future write |
| **Read-Only ROM Qualification (2026-12-11)** | `ESP32-S3 QFN56 v0.2`, `16 MB` (`0x46/0x4018`), `8/8` on-chip `verify-flash` matches (`orig_bl`, `orig_pt c798c117...`, `nvs`, `otadata`, `v1.0.1`, `spiffs+coredump`, blank `0x400000..0x700000`, upper `9 MiB`); `GPIO_IN_REG=0xfc003a01` (`GPIO0=1`, `GPIO8/SDA=0`, `GPIO9/SCL=1`) | Zero flash writes; `GPIO8/SDA=0` and unresolved `H2=3.3 V`/knob cable block live migration and OTA |
| **Source & Compile Check (`v1.1.0-ota-rc1`)** | `test_ws7_delsarte.cpp` (`bare` & `-I`) **PASS**, `command_deck_host_test.cpp` **PASS**, `arduino-cli` (`1,525,296 B`, header `e906024f`) **PASS** | Host/compile-only (`knob_policy=fail_closed_disabled`, unprovisioned trust); not flashed |
| **Installed Flash & Pre-Fix Defect (`v1.0.1`)** | Installed `949,168 B` (`12ed34d4...`, `GT911 0x814F` fix, [PR #47](https://github.com/yury-g/OpenToy-Coursework/pull/47)); initial Dec 10 `WS7_STATUS`: `ready=1 ch422g=1 gt911_addr=0x5D disp_errs=0` | Physical LCD appearance, fingertip `3 × 3` touch, external knob wiring (`H2=3.3 V`), and live `orig_bl` rollback remain open |
