# Dither Gallery — Waveshare ESP32-S3-RLCD-4.2 (`v0.1.0`)

[All projects](../README.md) · [RLCD 4.2 target guide](../waveshare-rlcd-4.2/README.md) · [RlcdSuite v0.2.0](../waveshare-rlcd-4.2/firmware/RlcdSuite/README.md) · [Architecture Plan](PLAN.md) · [Original source reference](reference/README.md) · [Integration notes](INTEGRATION-NOTES.md) · [App manifest](app-manifest.json)

Native `400 × 300` monochrome RLCD port of Yury Gitman's **OLED Dither Browser** (*V6 Dither Contact Sheet*, February 2026) with all 8 procedural effects, 9 native 1-px dithering pipelines, dual-I2C gamepad/joystick parameter controls, Common Menu, and a host-simulated browser preview.

| Hero (`HOST_SIMULATED`: Plasma + Bayer 4×4) | Animated Tour (`HOST_SIMULATED`) |
| --- | --- |
| ![HOST SIMULATED Plasma rendered at native 400x300 with Bayer 4x4 dithering and haloed status overlay](docs/images/dither-gallery-hero.png) | ![HOST SIMULATED animated tour cycling effects, algorithms, overlays, and Common Menu](docs/images/dither-gallery-demo.gif) |

*`HOST SIMULATED` — Rendered directly by the portable C++ engine (`DitherEngine` + `DitherGalleryUI`) at native `400 × 300`; not physical RLCD hardware photographs or live device telemetry.*

---

## Status & Evidence Boundary

- **Version & Date:** `v0.1.0` (`2026-12-03`) — distinct from the original web source (**February 2026**).
- **Host Checks & Parity:** **PASS** — 128×64 JS reference parity (`jsc --useJIT=false` golden fixtures + 5-trial random-gray oracle using `double`-intermediate arithmetic matching JS `Float32Array`), native `400 × 300` all-72-pair engine/bounds/pause/OOM checks under `ASan`/`UBSan`, and standalone + 3-app suite preview `--self-test`.
- **Target Builds:** **PASS** — Compiles both standalone (`380,530` B flash / `43,348` B RAM) and inside 3-app [`RlcdSuite v0.2.0`](../waveshare-rlcd-4.2/firmware/RlcdSuite/README.md) (`486,166` B flash / `78,828` B RAM) with `arduino-cli` (`esp32:esp32 3.3.10`, `U8g2 2.35.30`, `PSRAM=opi`).
- **Installed / Live / Optical Verification:** **Pending** — Not yet flashed, live-tested over USB/I2C, or optically inspected on physical RLCD hardware. Multi-app `RlcdSuite v0.2.0` integration is complete in source/build and awaits coordinator installation & live acceptance (see [Architecture Plan](PLAN.md) and [Integration Notes](INTEGRATION-NOTES.md)).

---

## All 8 Effects & 9 Algorithms (`HOST_SIMULATED` Contact Sheets)

![HOST SIMULATED 3x3 contact sheet of all 9 dither algorithms on Plasma at 400x300](docs/images/dither-gallery-algorithms.png)
*All 9 native 1-px dithering algorithms on Plasma (`HOST_SIMULATED`): Bayer 2×2, Bayer 4×4, Bayer 8×8, Floyd-Steinberg, Atkinson, Stochastic, Blue Noise 8×8, Halftone 8×8, and 128 Threshold.*

![HOST SIMULATED 4x2 contact sheet of all 8 procedural effects with Floyd-Steinberg at 400x300](docs/images/dither-gallery-effects.png)
*All 8 procedural effects evaluated at native `400 × 300` with Floyd-Steinberg (`HOST_SIMULATED`): Ocean Waves, Plasma, Noise Field, Digital Rain, Starfield, Spiral, Game of Life, and Waveform.*

| Common Menu (`HOST_SIMULATED`) | About & Attribution (`HOST_SIMULATED`) |
| --- | --- |
| ![HOST SIMULATED Common Menu over full 400x300 dithered background](docs/images/dither-gallery-menu.png) | ![HOST SIMULATED About screen showing OLED Dither Browser, Yury Gitman, Feb 2026](docs/images/dither-gallery-about.png) |

---

## Native 400 × 300 Aspect & Dither Design

- **Never upscales `128 × 64` 1-bit frames:** Every procedural scene evaluates across native `400 × 300` pixel centers (`4:3` landscape), and every dither kernel (`Bayer 2×2`, `Bayer 4×4`, `Bayer 8×8`, `Floyd-Steinberg`, `Atkinson`, `Stochastic`, `Blue Noise 8×8`, `Halftone 8×8`, `128 Threshold`) operates at native **1-pixel** resolution.
- **Coordinate & grid adaptations (documented vs original `128 × 64`):**
  - **Ocean Waves:** Normalized `nx = x * (128 / 400)` and `ny = (y - 150) * (64 / 300)` preserves wave frequency and full-height amplitude range `[1..32]`.
  - **Plasma & Spiral:** Isotropic pixel scaling (`128 / 400` for Plasma, `64 / 300` for Spiral) keeps circular rings and spiral arms round on the `4:3` screen without stretching.
  - **Noise Field:** Evaluates per native pixel across all `400 × 300` pixels (`15 fps`).
  - **Digital Rain:** 400 independent 1-px columns; vertical step scales proportionally with height (`round(speed * 300 / 64)`), filling the step span per drop head to match traversal time.
  - **Starfield:** Scales horizontal star velocity by `400 / 128`, draws depth-sized `1×1`/`2×2` spots and continuous motion streaks across `[new_x .. prev_x]` so stars remain crisp on `400 × 300`.
  - **Game of Life:** Uses a `100 × 75` toroidal cellular grid (`4 × 4` native pixels per cell) so automata remain legible on the 4.2" reflective screen while fading phosphor trails dither at native 1-px resolution. (`128 × 64` parity mode runs 1×1 cells.)
  - **Waveform:** Normalized horizontal phase `x * (128 / 400)` and vertical amplitude `300 / 64` with a 1-px vertical phosphor shoulder around the Bresenham trace.
- **Preserved original quirks:**
  - Ordered dither compares `(gray / 255.0) > (v / mVal)` with strict `>`, so `gray == 255` produces `0` (black) at the maximum matrix cell (`v == mVal`), matching the original JS.
  - `Blue Noise 8×8` preserves the exact original matrix verbatim, including duplicate `4` at `(0,2)` and `(5,7)` (`44` omitted).
- **PSRAM & memory safety:** Buffers (`~1.08 MB` total) are allocated once in OPI PSRAM via `heap_caps_malloc(..., MALLOC_CAP_SPIRAM)` with zero per-frame allocations (`Floyd-Steinberg` and `Atkinson` use a 3-row rolling scratch buffer). If allocation fails, the display renders an explicit `MEM ALLOC FAILED` card instead of a silent blank screen.

---

## Controls & Status Overlay

Uses the verified RLCD dual-I2C controller setup (**Adafruit Mini I2C Gamepad `#5743`** at `0x50`, **SparkFun Qwiic Joystick** at `0x20`, I2C pins `SDA=13` / `SCL=14` at `100 kHz` / `4 ms` timeout) plus exposed user **`KEY`** (`GPIO 18`). `BOOT` (`GPIO 0`) and `RESET` are unused. Speaker PA (`GPIO 46`) is held `LOW` (quiet) with no microphone initialization.

| Input | Action in Play | Action in Common Menu |
| --- | --- | --- |
| **Left Stick (`0x50`) Left / Right** | Cycle 8 Effects (wraps, `260 ms` bounded repeat) | — |
| **Left Stick (`0x50`) Up / Down** | Cycle 9 Algorithms (wraps, `260 ms` bounded repeat) | Move menu focus (`240 ms` repeat) |
| **Right Stick (`0x20`) Up / Down** | Select active parameter | Move menu focus |
| **Right Stick (`0x20`) Left / Right** | Adjust parameter (`170 ms` repeat; clamps `[min, max]`) | — |
| **Right Stick Click** | Reset current effect parameters to defaults | Activate selected item |
| **`A`** | Play / Pause | Activate selected item |
| **`B`** | Randomize current effect parameters & resume | Back one level / Return to play |
| **`X`** | Toggle Autoplay (default **OFF**) | — |
| **`Y`** | Toggle reversible status & HUD overlays (Performance) | — |
| **`Select + Start` hold `0.8 s` (sticks centered)** | **Standalone:** Open Common Menu · **In `RlcdSuite`:** Open 3-app Suite Menu (`ROADCHASE`, `EYES 1`, `DITHER`) | Return to play / exit Suite Menu |
| **Solo `Select` tap (centered sticks)** | **In `RlcdSuite`:** Open Dither Common Menu (`Apps` switches between `ROADCHASE`, `EYES 1`, `DITHER`) | Toggle / step menu |
| **Onboard `KEY` (`GPIO 18`)** | Short press: Next Effect · `0.8 s` hold: Open Common Menu (or Suite Menu in `RlcdSuite`) | Short press: Next item · `0.8 s` hold: Select |

- **Status Overlay (`docs/APP-STATUS-BAR.md`):** Renders full `400 × 300` scene edge-to-edge under haloed `DITHER V0.1.0 2026-12-03` and `BAT --` (unqualified battery; never fabricated percentage or voltage). When running inside `RlcdSuite`, `SuiteRouter` owns `Y` HUD toggling globally so overlays never double-toggle.
- **Common Menu (`docs/CONTROLS.md`):** `Return to play · Apps · Personality · Sound · Display · Controls · About`. Standalone `Apps` lists `DITHER V0.1.0 ACTIVE` and honestly states `MORE APPS REQUIRE INSTALLATION`; inside `RlcdSuite`, `Apps` switches directly between real `ROADCHASE`, `EYES 1`, and `DITHER`.

---

## Source Lineage & Attribution

- **Original Web App:** **OLED Dither Browser** (*V6 Dither Contact Sheet*), by **Yury Gitman** (`gitmany@newschool.edu`, Parsons AMT), labeled **February 2026** at <https://b.parsons.edu/~gitmany/lab/>, retrieved from <https://b.parsons.edu/~gitmany/lab/dither-contact-v6/>.
- **Preserved Reference:** [`reference/index.html`](reference/index.html) (`sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`) and [`reference/provenance.json`](reference/provenance.json). No explicit upstream license notice is present in the HTML; attribution is preserved and no upstream MIT license is invented.
- **RLCD Hardware Driver:** `ST7305_U8g2` (`U8G2_R1`, `15,200` bytes / `304` stride, pins `11/12/5/40/41`, Apache-2.0 vendor driver from pinned Waveshare commit `9e754fdf`).

---

## Build, Tests & Local Host Preview

```sh
# 1. Host tests: jsc 128x64 parity, ASan/UBSan C++ suites, manifest & preview self-test
CXX="clang++ -isysroot $(xcrun --show-sdk-path)" python3 projects/dither-gallery/tools/check.py

# 2. Interactive HOST SIMULATED browser preview on port 8773
CXX="clang++ -isysroot $(xcrun --show-sdk-path)" python3 projects/dither-gallery/tools/dither_preview.py --port 8773

# 3. Compile ESP32-S3 target binary outside Git (Arduino-ESP32 3.3.10, U8g2 2.35.30)
python3 projects/dither-gallery/tools/build.py --build-path /private/path/dither-gallery-build --revision local
```

## Version History

- **`v0.1.0` (`2026-12-03`):** Initial standalone `400 × 300` monochrome RLCD port of Yury Gitman's February 2026 *OLED Dither Browser* (`8` effects, `9` native 1-px algorithms, dual-I2C + `KEY` controls, Common Menu, haloed `BAT --` overlay, host preview, and `RlcdSuite`-compatible adapter hook). Host checks and target compile pass; physical install/live/optical checks pending.
