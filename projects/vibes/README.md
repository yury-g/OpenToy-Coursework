# The Vibes Are People — Standalone OpenToy App

[← OpenToy](../../README.md) · [Visual Techniques Catalog](../../library/visual-techniques/catalog.json) · [Class Outline](../../library/visual-techniques/CLASS.md) · [Interactive WASM Viewer](https://yury-g.github.io/OpenToy-Coursework/vibes/) · [Maintainer Guide](../../library/visual-techniques/MAINTAINER.md)

A standalone OpenToy visual-technique application (`VIBES v0.1.2` installed experimentally in Suite `0.2.9`, created `2026-12-03`) connecting **The Vibes Are People** (<https://thevibesarepeople.com/>) provenance and teaching studies directly to native-pixel C++14/17 engines and hardware targets.

![HOST SIMULATED Vibes App Live Moiré](docs/images/vibes-hero.png) ![HOST SIMULATED Vibes 12-Technique Contact Sheet](docs/images/vibes-contact-sheet.png)

*`HOST_SIMULATED` native `400×300` C++ `VibesEngine` + `VibesApp` renders (not physical hardware camera footage).*

## What It Runs

- **Reuses `projects/dither-gallery/engine/` directly** (initial port `d554f55`; shared Gallery `0.1.5` in installed suite `0.2.9`, zero duplication): all **8 procedural scenes** (`Ocean Waves`, `Plasma`, `Noise Field`, `Digital Rain`, `Starfield`, `Spiral`, `Game of Life`, `Waveform`) and all **9 native 1-px dither/halftone kernels** (`Bayer 2x2/4x4/8x8`, `Floyd-Steinberg`, `Atkinson`, `Stochastic`, `Blue Noise 8x8`, `Halftone 8x8`, `128 Threshold`).
- **Adds 4 Vibes-grounded native procedural studies:**
  - `Moiré` (`MOIRE`) — superimposed dual line gratings (pitch, angle, drift speed).
  - `Wave Interference` (`INTERF`) — two-source radial wave superposition (frequency, separation, speed).
  - `Lissajous / Harmonograph` (`LISSAJ`) — damped coupled orthogonal oscillators (`fx`, `fy`, `damp`).
  - `Lenticular (View Model)` (`LENTIC`) — conceptual screen view selector (`MODE 0`), two-view interlaced strip prep (`MODE 1`), and opaque slit/barrier occlusion comparison (`MODE 2`). **Conceptual model only — a flat LCD/RLCD cannot produce directional lens-sheet optics.**
- **Browse -> Live -> Parameter -> Paginated Offline Info/Source -> Return**, plus **Common Menu** (`Return to play · Apps · Personality · Sound · Display · Controls · About`), reversible **Performance mode** (hides ordinary overlays while retaining the actual/30 FPS gauge), and offline paginated credits reachable even when overlays are hidden.

[Verification and acceptance boundaries](VERIFICATION.md).

## Port Status & Controls

| Target | Display | Controls | Status |
| --- | --- | --- | --- |
| **Browser (Static WASM)** | `400×300` 1-bit canvas | Pointer, sliders, non-stealing keyboard shortcuts, reduced-motion pause | **`host_tested`** (Emscripten `7.0.1`) |
| **Waveshare ESP32-S3-RLCD-4.2** | `400×300` monochrome `ST7305_U8g2` | `KEY GPIO 18` + dual I2C (`0x50` pad + `0x20` stick); `BOOT GPIO 0` unused; `GPIO 46` quiet | **`installed_usb_verified`**, experimental ([measured limits](VERIFICATION.md); performance/optical/physical controls pending) |
| **Feather Reverse TFT `#5691`** | `240×135` RGB565 `ST7789` | `D1`/`D2` + optional `0x50` pad (`D0`/`BOOT` excluded) | **`proposed`** (see [porting roadmap](../../library/visual-techniques/PORTING-ROADMAP.md)) |

All 10 family device profiles live in [`library/visual-techniques/devices.json`](../../library/visual-techniques/devices.json).

## RLCD suite and simulator follow-up

Vibes is installed as the fourth app in [RlcdSuite 0.2.9](../waveshare-rlcd-4.2/firmware/RlcdSuite/README.md), retaining RoadChase, Eyes 1 and Dither Gallery. The unchanged renderer passed 108 scene/algorithm combinations and 95 offline credit pages in Suite 0.2.6; Suite 0.2.9 passed accessory health and four-app transitions. [Measured performance](VERIFICATION.md#measured-animation-and-response) remains below the 12 FPS floor for Vibes Plasma, Spiral and Floyd–Steinberg Lissajous; none of the sampled continuous Vibes configurations reaches 24 FPS. Optical/physical-control acceptance is pending. The optional standalone build below is for development and was not separately installed.

Optional tilt adjusts the selected continuous parameter in Live/Parameter, with physical-stick priority and selection-poll isolation. Browse, credits and discrete Lenticular MODE are excluded. Tilt and haptics default off; [electronic checks and physical limits](../waveshare-rlcd-4.2/docs/ACCESSORIES.md) remain distinct.

The installed suite reports calibrated battery-node voltage; charge state, presence and percentage remain unknown. User instructions and credits use readable scale-3 text with pagination.

The browser app runs the shared C++ core, rolling counter and persistent gauge through WebAssembly. Its FPS measures changed content submitted to the main canvas over one second, excluding thumbnail renders and gauge-only redraws. The 30 FPS target and 12 FPS tick are design goals; browser submissions do not measure RLCD transfers or physical refresh. Pause, static, hold and idle states are explicit, and the gauge stays visible with other overlays hidden. Offline deterministic images above omit the live cadence gauge. A [Three.js device-shaped simulator](../../library/visual-techniques/PORTING-ROADMAP.md#device-shaped-browser-simulator--proposed) is proposed as a later view of the same running app.

## Reproducible Build & Verification

```sh
# 1. Regenerate & validate catalog + C++ metadata
python3 library/visual-techniques/tools/generate_metadata.py
python3 library/visual-techniques/tools/validate_catalog.py

# 2. Run C++14 ASan/UBSan tests, CPU render benchmarks, WASM provenance & leak scan
CXX="clang++ -isysroot $(xcrun --show-sdk-path)" python3 projects/vibes/tools/check.py

# 3. Rebuild static WASM bridge (Emscripten 7.0.1)
EMSDK_QUIET=1 source /path/to/emsdk/emsdk_env.sh
python3 projects/vibes/wasm/build_wasm.py

# 4. Compile the four-app RLCD suite outside Git (never flashes; defaults to -O2)
python3 projects/waveshare-rlcd-4.2/tools/build_rlcd_suite.py --build-path ../build/rlcd-suite-vibes --opt O2 --revision local

# Optional standalone development build
python3 projects/vibes/tools/build_rlcd.py --build-path ../build/vibes-rlcd --opt O2 --revision local
```
