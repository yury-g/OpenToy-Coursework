# Maintainer Guide — OpenToy Visual Techniques & *The Vibes Are People*

[← Library Index](README.md) · [Standalone Vibes App](../../projects/vibes/README.md) · [Class Outline](CLASS.md) · [Porting Roadmap](PORTING-ROADMAP.md)

This guide defines how **OpenToy** (`yury-g/OpenToy-Coursework`) and **The Vibes Are People** (`yury-g/the-vibes-are-people` / <https://thevibesarepeople.com/>) evolve together without collapsing their distinct roles or mixing licenses.

## 1. Boundary Between the Two Resources

- **The Vibes Are People** owns the independent teaching/reference resource: People, Ingredients, Languages & tools, Open research & source, Experimental non-validated research, human history, portraits, and interactive web studies (`/notes/techniques/`, `/notes/ingredients/techniques.html`, `/notes/lenticular/`).
- **OpenToy** owns reusable C++14/17 engines, device adapters, reproducible target builds, host/WASM test suites, and interactive GitHub Pages viewers (`/vibes/`).
- Reciprocal links connect a technique study to its runnable hardware/WASM implementation without turning OpenToy into a second biographical archive or asserting a blanket license over Vibes assets.

## 2. License & Attribution Boundaries

1. **No blanket Vibes license:** Making *The Vibes Are People* public does not grant a blanket license to third-party portraits, artwork images, or external references. Preserve per-source attribution and caveats (`dist/notes/ingredients/technique-provenance.json`).
2. **Original *OLED Dither Browser* HTML:** Retrieved from <https://b.parsons.edu/~gitmany/lab/dither-contact-v6/> (`sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`). It contains no explicit upstream license notice. OpenToy reuses it by owner direction with preserved attribution (`Yury Gitman`, `February 2026`), without inventing an upstream MIT header on the reference HTML.
3. **OpenToy C++, WASM & Viewer code:** Original OpenToy engine headers (`projects/dither-gallery/engine/`, `projects/vibes/engine/`), WASM bridge (`projects/vibes/wasm/`), and viewer UI (`projects/vibes/viewer/`) are MIT ([`LICENSE`](../../LICENSE)), with Apache-2.0 Waveshare `ST7305_U8g2` display driver notices (`THIRD-PARTY.md`) and Emscripten runtime notices (`RUNTIME-LICENSES.txt`).
4. **Separate provenance roles:** Every catalog record separates `historical_contribution`, `algorithm_reference`, and `implementation_author_license`. Never imply sole invention or infer collaboration from shared institutions.

## 3. Promotion Lifecycle

Every technique and device port advances only through explicit, independently verified gates:

| Stage | Meaning | Required Evidence |
| --- | --- | --- |
| `proposed` | Catalog entry & device capability assessed | `catalog.json` / `devices.json` entry passes `validate_catalog.py`; hardware dimensions source-verified |
| `host_tested` | Portable C++ engine + UI + bounds pass | `projects/vibes/tools/check.py` (ASan/UBSan C++ tests, deterministic seed/wrap/pause, pagination, CPU benchmark) + WASM Playwright browser checks |
| `target_built` | Target firmware compiles cleanly with pinned toolchain | External `arduino-cli` build outside Git (`../build/...`), recorded FQBN, binary SHA-256, flash/RAM usage |
| `installed_usb_verified` | Frozen firmware installed and USB-driven behavior verified | Enrolled identity/recovery checks, app-only readback, completed frame epochs, state transitions and peripheral telemetry; optical/physical controls remain separate |
| `physically_observed` | Exclusive device operator installs and observes hardware | Live serial telemetry (`?`), readback verification, physical input test, and camera/owner visual observation (never simulated screenshots) |

`catalog.json` records implementation/build capability and is compiled into offline metadata. `devices.json` separately records deployment evidence for a particular source revision, with links to verification and explicit optical/physical-control flags. A deployment-only update does not require rebuilding an unchanged renderer or rewriting the installed metadata.

## 4. Reproducible Commands

### OpenToy (`opentoy` checkout)

```sh
# 1. Regenerate & validate catalog metadata
python3 library/visual-techniques/tools/generate_metadata.py
python3 library/visual-techniques/tools/validate_catalog.py

# 2. Rebuild WebAssembly after engine changes before the full source-hash gate
# Activate the recorded Emscripten 7.0.1 environment (replace the path).
EMSDK_QUIET=1 source /path/to/emsdk/emsdk_env.sh
python3 projects/vibes/wasm/build_wasm.py

# 3. Run Vibes C++ host tests (ASan/UBSan), CPU benchmark, and media checks
# macOS command below; on Linux use CXX=clang++ instead of the xcrun expression.
CXX="clang++ -isysroot $(xcrun --show-sdk-path)" python3 projects/vibes/tools/check.py

# 4. Export static GitHub Pages viewers and run browser checks
OUT_DIR=$(mktemp -d)
python3 tools/build_interactive_viewers.py --output "$OUT_DIR"
node projects/vibes/tools/test_browser.mjs "$OUT_DIR" "$(mktemp -d)"

# 5. Compile Waveshare RLCD 400x300 target firmware outside Git (no flashing)
python3 projects/waveshare-rlcd-4.2/tools/build_rlcd_suite.py --build-path ../build/rlcd-suite-vibes --revision local --opt O3
```

### *The Vibes Are People* (`vibes` checkout, Node 24+)

```sh
node scripts/build-connections.mjs
node scripts/export-research.mjs
node tests/connections.mjs
node tests/connection-links.mjs
node tests/connection-fundamentals.mjs
node tests/languages.mjs
node tests/ingredients-expansion.mjs
```

## 5. Adding a New Technique

1. Verify primary historical/technical references and record their exact URLs and roles (no sole-inventor claims).
2. Add the entry to `library/visual-techniques/catalog.json` with typed integer parameters (`min <= default <= max`), `teaching_approximation`, `exercises`, `observable_outcomes`, and `vibes_deep_link`.
3. Implement native-resolution rendering in `projects/vibes/engine/VibesEngine.h` (calling `ditherEngine.invalidateBinaryCache()` when updating `gray_`, using clamped `dtMs` and safe time wrapping).
4. Run `generate_metadata.py` and `validate_catalog.py`, rebuild WASM (`build_wasm.py`), add host unit tests + browser assertions, and run `tools/check.py`.
5. Keep any new device port marked `proposed` until its host tests, target build, and physical observations are separately verified.
