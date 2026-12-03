# OpenToy Technique Library & *The Vibes Are People* Standalone App Plan

- **Date:** `2026-12-03`
- **Branch:** `feature/technique-library` (rebased/fast-forwarded on reviewed `d554f55` — Dither Gallery `0.1.2` / `RlcdSuite v0.2.2`)
- **Checkouts:**
  - OpenToy: `opentoy` (`feature/technique-library`)
  - Vibes: `vibes/.sites-checkout` (`HEAD 7e1bbb9`, Sites identity `appgprj_6ab99c28bb2881919640d944d2ecd353`)

## Architecture & File Map

1. **Technique Catalog & Curriculum (`library/visual-techniques/`):**
   - `library/visual-techniques/catalog.json` — versioned JSON catalog (`schema: opentoy.visual-techniques/v1`) covering the 8 original gallery procedural scenes (`ocean`, `plasma`, `noise`, `rain`, `stars`, `spiral`, `life`, `waveform`), 9 native 1-px dither/halftone kernels (`bayer2`, `bayer4`, `bayer8`, `floyd`, `atkinson`, `stochastic`, `bluenoise`, `halftone`, `threshold`), and 4 Vibes-grounded studies (`moire`, `wave-interference`, `lissajous`, `lenticular`).
   - `library/visual-techniques/devices.json` — family device capability matrix for all 10 OpenToy targets (`waveshare-rlcd-4.2`, `feather`, `nesso-n1`, `waveshare-1.47b`, `waveshare-1.69`, `waveshare-1.85c`, `xiao-qwiic-oled`, `tab5`, `uno-q`, `crowpanel`) with exact source-backed dimensions, input mappings, and honest status (`target_built` vs `proposed`).
   - `library/visual-techniques/schema.json` + `library/visual-techniques/tools/validate_catalog.py` — validates schema, unique IDs, unique/valid deep links, typed parameter bounds, provenance role separation, and deterministic metadata sync.
   - `library/visual-techniques/tools/generate_metadata.py` — deterministically generates `projects/vibes/engine/VibesCatalogGenerated.h` from `catalog.json`.
   - `library/visual-techniques/CLASS.md`, `library/visual-techniques/MAINTAINER.md`, `library/visual-techniques/PORTING-ROADMAP.md`, `library/visual-techniques/README.md`.

2. **Portable C++14/17 Engine & RLCD `400×300` App (`projects/vibes/`):**
   - Reuses `projects/dither-gallery/engine/{DitherMetadata,DitherAlgorithms,DitherEffects,DitherEngine,DitherGalleryUI}.h` directly without duplicating the gallery renderer.
   - `projects/vibes/engine/VibesCatalogGenerated.h` — deterministic C++ offline catalog, contributor roles, and short source IDs/URLs.
   - `projects/vibes/engine/VibesEngine.h` — wraps `dither_gallery::DitherEngine` for all 8 gallery scenes + 9 dither kernels and adds 4 native `400×300` Vibes studies (`Moire`, `WaveInterference`, `Lissajous`, `Lenticular` view-interlacing model) writing into `gray_` and calling `invalidateBinaryCache()`, with deterministic seed, anti-catchup dt clamp, parameter bounds, pause/resume without jump, and safe time wrap.
   - `projects/vibes/engine/VibesApp.h` — `Browse -> Live -> Parameter -> Paginated Offline Info/Source -> Return` state machine, Common Menu (`Return to play · Apps · Personality · Sound · Display · Controls · About`), reversible session-only Performance mode (`VIBES V0.1.0 2026-12-03` + `BAT --` 2-px haloed overlay), credits reachable even when overlays are hidden, and paginated attribution for small screens (`400×300` and `240×135`/`128×64` pagination bounds).
   - `projects/vibes/engine/VibesRlcdAdapter.h` — `RlcdSuite`-compatible adapter hook (`reset`, `enter`, `suspend`, `setOverlayVisible`, `onInputPoll`, `renderToDisplayFrame`).
   - `projects/vibes/firmware/VibesRlcd/` — standalone RLCD `400×300` target firmware (`KEY GPIO 18`, dual I2C `0x20`/`0x50`, `GPIO 46` quiet, `BOOT GPIO 0` unused, `?`/`H`/`B`/`I` serial diagnostics) + `projects/vibes/tools/build_rlcd.py` compiling outside Git to `../build/vibes-rlcd`.

3. **Same-Core Static WebAssembly Browser Viewer (`projects/vibes/wasm/` & `projects/vibes/viewer/`):**
   - `projects/vibes/wasm/vibes_sim.cpp` + `projects/vibes/wasm/build_wasm.py` — Emscripten `7.0.1` ES6 WASM module (`vibes_sim.{js,wasm}`, `provenance.json`, `RUNTIME-LICENSES.txt`) exercising the exact C++ `VibesApp` + `VibesEngine` + `DitherEngine`.
   - `projects/vibes/viewer/{index.html,app.js,styles.css}` — offline-capable interactive browser app exported via `tools/build_interactive_viewers.py` to `/vibes/`. Features Browse, Live `400×300` canvas, Algorithm switcher, Parameter controls, Play/Pause, `prefers-reduced-motion: reduce` pause, Overlay/Performance toggle, Common Menu, Paginated Offline Credits/Sources (accessible even with overlays hidden), and non-intrusive keyboard shortcuts (never stealing Arrow/Space from focused controls).
   - `projects/vibes/tests/` — C++ ASan/UBSan host tests (bounds, pause/resume, time wrap, pagination, `VibesApp` state/menu/overlays, `VibesEngine` CPU render benchmark per resolution) + Playwright Chrome browser checks (desktop, `390×844` mobile, reduced motion, all techniques/algorithms/params/credits/overlays/keyboard focus).

4. **Independent *The Vibes Are People* Lenticular Addition (`vibes/.sites-checkout/`):**
   - Add `Lenticular` (41st recipe under `Sampling, texture & tone`, search alias `Lensticular`) to `dist/notes/techniques/techniques.js`, `dist/notes/ingredients/technique-provenance.json` (Walter Hess `US1128979A`, plus DP Lenticular & Triaxes primary references), `dist/notes/ingredients/technique-labels.js` (alias search + deep-link support), and update counts in `techniques.html`, `techniques/index.html`, `living/index.html`, `people.html`, `README.md`.
   - Add focused interactive study `dist/notes/lenticular/{index.html,lenticular.js,lenticular.css}` with view-selector vs two-view interlaced stripes vs slit/barrier-grid comparison, pitch/offset controls, reproducible paper calibration activity (`physical test pending`), primary sources, and narrow reciprocal link to OpenToy `/vibes/` & `library/visual-techniques/`.
   - Rebuild `dist/connections/data.json`, `research/connections-coverage.json`, and `dist/research/project/` via `scripts/build-connections.mjs` and `scripts/export-research.mjs`; update/add Vibes tests and run data + Playwright Chrome checks.
