# Reusable Three.js Device Viewers

[← OpenToy](../README.md) · [Interactive viewers](../docs/INTERACTIVE-VIEWERS.md) · [Hardware-to-mockup guide](../docs/HARDWARE-TO-MOCKUP.md)

`devices/` holds OpenToy's reusable, offline-capable Three.js board viewers. GitHub READMEs remain the project home; [`tools/build_interactive_viewers.py`](../tools/build_interactive_viewers.py) exports each `devices/<device-id>/` directory to `/devices/<device-id>/` on GitHub Pages without creating a separate courseware homepage.

| Device | Interactive viewer | Firmware & hardware guides |
| --- | --- | --- |
| **Waveshare ESP32-S3-LCD-1.47B** | [Open 3D viewer](https://yury-g.github.io/OpenToy-Coursework/devices/waveshare-1.47b/) ([local source](waveshare-1.47b/index.html)) | [1.47B app suite](../projects/waveshare-1.47b/README.md) · [Hardware reference](../hardware/waveshare-1.47b/README.md) |

## Architecture

Each device viewer reuses one shared Three.js module and adds only a declarative manifest plus a thin firmware-renderer adapter:

```text
devices/
  shared/
    device-viewer.js          # Shared Three.js mm-scale board builder, DataTexture UV mapper, OrbitControls & UI
    device-viewer.css         # Responsive accessible layout (desktop split / mobile stack, reduced-motion aware)
    vendor/                   # Pinned Three.js 0.185.1 + OrbitControls (MIT; zero runtime CDN requests)
  waveshare-1.47b/
    manifest.json             # Units (mm), axes, sourced dimensions + timestamp, approximations, screen UV & controls
    adapter.js                # Connects compiled C++ Scene.h WASM bridge to the shared viewer
    index.html                # Semantic HTML shell mounting shared viewer + adapter
    wasm/
      ws147b_sim.cpp          # C++17 host/WASM wrapper over Scene.h, AppMenu.h, ButtonInput.h, Qmi8658Adapter.h
      build_wasm.py           # Reproducible Emscripten build script + SHA-256 provenance.json generator
      ws147b_sim.{js,wasm}    # Static ES6 WebAssembly glue & binary (no firmware image or keys)
      provenance.json         # Compiler version, compiler-discovered source hashes, and output SHA-256 digests
    tools/
      generate_preview_gif.py # Pure-stdlib C++ -> lossless GIF89a tour generator for READMEs
```

## Reproducible commands (from repository root)

Use Python 3.10+ and Clang C++17 for host checks and preview generation (`CXX=clang++`). This matches the Clang-based WebAssembly build. GCC can collapse the byte-identical staged Orange/Nesso `#pragma once` headers across their distinct namespaces.

```sh
# 1. Export all interactive viewers to a clean temp folder and serve on loopback
VIEWERS_DIR=$(mktemp -d)
python3 tools/build_interactive_viewers.py --output "$VIEWERS_DIR"
python3 -m http.server 8768 --bind 127.0.0.1 --directory "$VIEWERS_DIR"
# Open http://127.0.0.1:8768/devices/waveshare-1.47b/

# 2. Regenerate the deterministic README animated preview GIF from canonical C++ Scene.h
python3 devices/waveshare-1.47b/tools/generate_preview_gif.py

# 3. Rebuild the WebAssembly bridge (with an isolated Emscripten SDK on PATH)
EMSDK_QUIET=1 source /path/to/emsdk/emsdk_env.sh
python3 devices/waveshare-1.47b/wasm/build_wasm.py

# 4. Run repository & viewer automated checks
python3 projects/waveshare-1.47b/tools/check.py
python3 tools/check_hardware_inventory.py
python3 -m unittest discover -s tests -p '*test.py'
```

The exporter rejects stale WebAssembly when any recorded C++ dependency changes. Rebuild with Emscripten **7.0.1** and commit the generated module and provenance together. Runtime license notices ship in [`RUNTIME-LICENSES.txt`](waveshare-1.47b/wasm/RUNTIME-LICENSES.txt).

For browser regression checks, use Node 22+ and an external Playwright installation:

```sh
TEST_DEPS=$(mktemp -d)
npm install --prefix "$TEST_DEPS" playwright@1.65.2
"$TEST_DEPS/node_modules/.bin/playwright" install chromium
# VIEWERS_DIR is the exported directory from above; screenshots stay outside Git.
PLAYWRIGHT_MODULE="$TEST_DEPS/node_modules/playwright/index.mjs" \
  node devices/waveshare-1.47b/tools/test_browser.mjs "$VIEWERS_DIR" "$(mktemp -d)"
# Optionally set CHROME_PATH to an installed Chrome executable.
```

The browser suite exercises real pointer input, canceled 3D presses, desktop resizing, menu/boot gates, tour, screen orientation, mobile layout, and reduced motion. It checks the exported bundle without external requests.

## Adding a second device

1. Create `devices/<device-id>/manifest.json` (`units: "mm"`) recording `provenance` (primary dimension URL, `dimensionCheckedAt` UTC ISO8601 timestamp, and license/CAD status), `axes` (`x`, `y`, `z`, `origin`), `sourcedDimensionsMm`, `knownApproximations`, `screen.planeTransformMm` (`center`, `size`), `screen.uv` (`textureFlipY: false`, explicit corner UVs per display rotation), `controls`, `cameraPresets`, and simplified `geometry` primitives (never convert unlicensed vendor STEP/DWG archives).
The first template supports this board’s single-button menu and rectangular display. A device with different input roles or geometry needs a matching adapter and shared viewer changes; copying the manifest alone does not port firmware.

2. Add `devices/<device-id>/adapter.js` exporting `createDeviceAdapter()` returning `{ width, height, catalog, tourSteps, step(deltaMs), getRgbaView(), getState(), ... }` backed by the target's canonical C++ renderer (via a small WASM bridge or firmware-generated frame dump when WASM is impractical).
3. Copy `devices/waveshare-1.47b/index.html` into `devices/<device-id>/index.html`, update its `<title>`, `<h1>`, simulation badges, and guide links. `tools/build_interactive_viewers.py` automatically exports any `devices/<device-id>/` directory containing `index.html` to `/devices/<device-id>/`.
4. Add a row to [`docs/INTERACTIVE-VIEWERS.md`](../docs/INTERACTIVE-VIEWERS.md) and run `python3 -m unittest discover -s tests -p '*test.py'`.

## Simulation boundaries & licenses

- **Browser simulation only:** Executes canonical C++ UI/physics code (`Scene.h`, `AppMenu.h`, `ButtonInput.h`, `Qmi8658Adapter.h`) in WebAssembly. Does not emulate the ESP32-S3 MCU, SPI/I2C buses, ROM bootloader, or physical LCD viewing characteristics.
- **Simplified 3D board:** Modeled from official Waveshare outline dimensions (`36.37 × 20.32 mm`, checked `2026-12-03`). The Waveshare file-server CAD ZIP (`ESP32-S3-LCD-1.47B_20260204.zip`) has no explicit license and remains linked-only.
- **Licenses:** OpenToy viewer, C++ headers, and WASM bridge are MIT ([`LICENSE`](../LICENSE)). Vendored Three.js `0.185.1` and `OrbitControls` are MIT ([`THIRD-PARTY.md`](shared/vendor/THIRD-PARTY.md), [`THREE-LICENSE.txt`](shared/vendor/THREE-LICENSE.txt)). Mirrored Waveshare V1.2 schematic reference is Apache-2.0 ([`hardware/waveshare-1.47b/sources.json`](../hardware/waveshare-1.47b/sources.json)).

## Verification — December 3, 2026

Six viewer checks (within 16 repository tests), existing 1.47B host suites, and the exported Chrome desktop/mobile browser suite pass. Browser checks cover normal and canceled input, actual 3D RESET, resize framing, UV orientation, tour tilt, reduced motion, and local dependencies. These are software/simulation checks; no hardware was accessed or flashed.
