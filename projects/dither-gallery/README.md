# Dither Gallery — Waveshare ESP32-S3-RLCD-4.2 (`v0.1.5`)

Installed experimental **Gallery 0.1.5 / Suite 0.2.9**, source `057a8a2-O3`, retains native rendering, joystick speed/zoom and the always-visible actual/30 FPS gauge. The unchanged engine's 72-combination USB gate is recorded in the [0.2.6 performance checkpoint](../waveshare-rlcd-4.2/docs/RENDER-PERFORMANCE.md); the latest [sensor/tilt acceptance](../waveshare-rlcd-4.2/docs/ACCESSORIES.md) adds fresh device health and stationary-control checks. **Several modes still miss 12 FPS; optical acceptance remains pending.**

[Offline rendering candidate](../waveshare-rlcd-4.2/docs/performance/OFFLINE-RENDER-030.md): host-tested and target-compiled, independently reviewed and browser-tested; device measurement remains pending. Installed evidence above remains unchanged.

[All projects](../README.md) · [RLCD 4.2 target guide](../waveshare-rlcd-4.2/README.md) · [RlcdSuite v0.2.9 installed experimental](../waveshare-rlcd-4.2/firmware/RlcdSuite/README.md) · [Architecture Plan](PLAN.md) · [Original source reference](reference/README.md) · [Integration notes](INTEGRATION-NOTES.md) · [App manifest](app-manifest.json)

Native `400 × 300` monochrome RLCD port of Yury Gitman's **OLED Dither Browser** (*V6 Dither Contact Sheet*, February 2026) with all 8 procedural effects, 9 native 1-px dithering pipelines, dual-I2C gamepad/joystick parameter controls, Common Menu, and a host-simulated browser preview.

| Hero (`HOST_SIMULATED`: Plasma + Bayer 4×4) | Animated Tour (`HOST_SIMULATED`) |
| --- | --- |
| ![HOST SIMULATED Plasma rendered at native 400x300 with Bayer 4x4 dithering and haloed status overlay](docs/images/dither-gallery-hero.png) | ![HOST SIMULATED animated tour cycling effects, algorithms, overlays, and Common Menu](docs/images/dither-gallery-demo.gif) |

*`HOST SIMULATED` — Rendered directly by the portable C++ engine (`DitherEngine` + `DitherGalleryUI`) at native `400 × 300`; not physical RLCD hardware photographs or live device telemetry.*

---

## Status & Evidence Boundary

- **Version & Date:** `v0.1.5` (`2026-12-03`) — distinct from the original web source (**February 2026**) and prior installed `v0.1.2` (`d554f55`).
- **Host Checks & Parity:** **PASS** — 128×64 JS reference parity (`jsc --useJIT=false` golden fixtures + 5-trial random-gray oracle), native `400 × 300` double-oracle (`max <= 0.08/255`), `std::nextafter` ordered cutoffs (`0/120,000` diffs), hardware `std::fmaf` Floyd/Atkinson checks, pre-dither `1.0x..4.0x` viewport zoom checks (`1.0x` byte-exactness + paused `Stochastic` freeze), Qwiic speed/Flicker/zoom/`START` advanced-mode UI checks, and standalone + 3-app preview `--self-test`.
- **Target build / installed:** Four-app Suite `0.2.9` / Gallery `0.1.5`, ordinary `-O3`, `esp32:esp32 3.3.10`, `U8g2 2.35.30`, OPI PSRAM. Exact app-only readback and outside-flash verification passed. [Verification](VERIFICATION.md) separates current experimental evidence from the historical standalone and suite builds.
- **Prior installed / live USB:** **PASS** for **Gallery `0.1.2` in Suite `0.2.2`** (source `d554f55`); all 72 combinations and three-app switching verified. **Optical and physical-control acceptance pending.** See [verification](VERIFICATION.md).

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
- **PSRAM, internal SRAM & cooperative scheduling (`v0.1.2`):** Large `400 × 300` buffers (`~1.08 MB`) live in OPI PSRAM while `<= 16 KB` scratch prefer internal SRAM; `Ocean`/`Plasma`/`Spiral` hoist the `1024`-entry `sin` LUT pointer (`sinLut_`) once in `init()` and run guard-free `fastSinCycWithLut`; `Stochastic` freezes paused/menu RNG grain via `contentEpoch_` + `binaryBuf_`; and `displayTask` runs at Core 1 priority `1` with `4 ms` cooperative yields. If PSRAM allocation fails, `MEM ALLOC FAILED` renders instead of a blank screen.

---

## Controls & Status Overlay

Uses the verified RLCD dual-I2C controller setup (**Adafruit Mini I2C Gamepad `#5743`** at `0x50`, **SparkFun Qwiic Joystick** at `0x20`, I2C pins `SDA=13` / `SCL=14` at `100 kHz` / `4 ms` timeout) plus exposed user **`KEY`** (`GPIO 18`). `BOOT` (`GPIO 0`) and `RESET` are unused. Standalone firmware holds speaker PA (`GPIO 46`) LOW; the suite mutes its shared audio stream outside RoadChase. The microphone is unused.

| Input | Action in Play | Action in Common Menu |
| --- | --- | --- |
| **Left Stick (`0x50`) Left / Right** | Cycle 8 Effects (wraps, `260 ms` bounded repeat) | — |
| **Left Stick (`0x50`) Up / Down** | Cycle 9 Algorithms (wraps, `260 ms` bounded repeat) | Move menu focus (`240 ms` repeat) |
| **Right Stick (`0x20`) Up / Down** | **Default:** Zoom centered grayscale viewport before dithering (`1.00x..4.00x`, `0.25x` step; Up zooms in, Down zooms out) · **Advanced (`START` tap):** Select original parameter | Move menu focus |
| **Right Stick (`0x20`) Left / Right** | **Default:** Speed (`Noise`: `FLICKER`; `Spiral`: signed `[-10..10]` reverses cleanly) · **Advanced (`START` tap):** Adjust selected parameter (`170 ms` repeat; clamps `[min, max]`) | — |
| **Right Stick Click** | Reset current effect parameters & zoom (`1.00x`) to defaults | Activate selected item |
| **`Start` solo tap** | Toggle **Advanced Params Mode** (reaches all original effect parameters without changing `A`/`B`/`X`/`Y`; `150 ms` chord-safe) | Return to play / activate |
| **`A`** | Play / Pause | Activate selected item |
| **`B`** | Randomize current effect parameters & resume | Back one level / Return to play |
| **`X`** | Toggle Autoplay (default **OFF**) | — |
| **`Y`** | Toggle reversible status & HUD overlays (Performance) | — |
| **`Select + Start` hold `0.8 s` (sticks centered)** | **Standalone:** Open Common Menu · **In `RlcdSuite`:** Open 3-app Suite Menu (`ROADCHASE`, `EYES 1`, `DITHER`) | Return to play / exit Suite Menu |
| **Solo `Select` tap (centered sticks)** | **In `RlcdSuite`:** Open Dither Common Menu (`Apps` switches between `ROADCHASE`, `EYES 1`, `DITHER`) | Toggle / step menu |
| **Onboard `KEY` (`GPIO 18`)** | Short press: Next Effect · `0.8 s` hold: Open Common Menu (or Suite Menu in `RlcdSuite`) | Short press: Next item · `0.8 s` hold: Select |

- **Status Overlay (`docs/APP-STATUS-BAR.md`):** Renders full `400 × 300` scene edge-to-edge under haloed `DITHER V0.1.3 2026-12-03` and `BAT --` (unqualified battery; never fabricated percentage or voltage). Row 1 shows `ZOOM:1.00X` (and `[ADV]` in Advanced Params Mode); row 2 shows active speed/flicker or selected parameter. When running inside `RlcdSuite`, `SuiteRouter` owns `Y` HUD toggling globally so overlays never double-toggle.
- **Common Menu (`docs/CONTROLS.md`):** `Return to play · Apps · Personality · Sound · Display · Controls · About`. Standalone `Apps` lists `DITHER V0.1.3 ACTIVE` and honestly states `MORE APPS REQUIRE INSTALLATION`; inside `RlcdSuite`, `Apps` switches directly between real `ROADCHASE`, `EYES 1`, `DITHER`, and `VIBES`.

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

- **`v0.1.2` (`2026-12-03`):** Installed and USB verified in Suite 0.2.2 (`d554f55`); [measured timing](VERIFICATION.md). Hoists `sinLut1024()` once in `DitherEffectEngine::init()` into `sinLut_` and calls guard-free `fastSinCycWithLut`/`fastSinRadWithLut` in inner pixel loops, eliminating per-pixel `__cxa_guard_acquire` calls observed in `0.1.1` target disassembly.
- **`v0.1.1` (`2026-12-03`):** Installed in `RlcdSuite v0.2.1` (`399a91e`); simple effects reached `8–13 FPS` (`pack_send_us ~7800 us`), `Plasma`/`Spiral` guard bottleneck found (~`650 ms`), plus paused Stochastic freeze, `std::nextafter`/`std::fmaf` kernels, and `2048`-byte telemetry fixes.
- **`v0.1.0` (`2026-12-03`):** Initial `400 × 300` RLCD port (installed inside `RlcdSuite v0.2.0` `630c5f2`; initial `double`-trig performance rejected).
