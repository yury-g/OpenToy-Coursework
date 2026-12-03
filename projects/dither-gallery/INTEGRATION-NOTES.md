# Integration Notes — *The Vibes Are People* & *RlcdSuite*

These notes document the portable C++14 dither engine and machine-readable metadata in `projects/dither-gallery/` for downstream OpenToy consumers.

## 1. Portable Engine Interfaces (`projects/dither-gallery/engine/`)

All headers under [`engine/`](engine/) are pure C++14 with zero Arduino, ESP32, or ST7305 dependencies:

| Header | Purpose & Key Symbols |
| --- | --- |
| [`engine/DitherMetadata.h`](engine/DitherMetadata.h) | Canonical OpenToy metadata (`appId`, `appName`, `version`, `created`, `batteryText`), zoom bounds (`kZoomMin`/`kZoomMax`/`kZoomStep`), `speedParamIndex()`, provenance constants, and static descriptor tables. |
| [`engine/DitherAlgorithms.h`](engine/DitherAlgorithms.h) | Dual-mode native 1-px dither kernels (`applyAlgorithm(...)`): exact `double` intermediates for `128×64` JS parity, fast `float32` threshold/dyadic kernels (`0` divisions) for native `400×300`, `1024`-entry periodic `sin` LUT, octant `fastAtan2f`, exact matrices (`kBayer2`, `kBayer4`, `kBayer8`, `kBlueNoise8` with preserved duplicate `4`, `kHalftone8`), and cooperative `YieldFn`. |
| [`engine/DitherEffects.h`](engine/DitherEffects.h) | Resolution-independent procedural scene generator (`DitherEffectEngine`) supporting exact `128x64` parity mode and optimized native `400x300` evaluation (separable 1D trig precomputation, static radius/phase caches in `stateBuf_`, row-major PSRAM shifts, direct `stateBuf_` output), injectable `AllocFn`/`FreeFn` (`<=16KB` internal SRAM + PSRAM), and `YieldFn`. |
| [`engine/DitherEngine.h`](engine/DitherEngine.h) | High-level facade (`DitherEngine`) combining effect selection, algorithm switching, pre-dither centered grayscale viewport zoom (`setZoom(1.0f..4.0f)`, zero-overhead passthrough at `1.0f`, bilinear PSRAM `zoomGray_`), parameter bounds/randomization, play/pause, and `renderBinary(uint8_t* out01)`. |
| [`engine/DitherGalleryUI.h`](engine/DitherGalleryUI.h) | `DisplayFrame` (`400x300` 1-bit), `packToU8g2R1`, `DitherGalleryApp` controller (default right-stick Speed/`Noise` `FLICKER` + Zoom `1x..4x`, `START`-toggled Advanced Params Mode, click reset, `150 ms` chord disambiguation, suite-hosted + standalone menu, axis neutral latching) + Common Menu + `renderGalleryFrame`. |
| [`engine/DitherGalleryAdapter.h`](engine/DitherGalleryAdapter.h) | Suite-compatible standalone adapter (`reset`, `enter`, `suspend`, `setOverlayVisible`, `onInputPoll`, `renderToDisplayFrame`); `RlcdSuite v0.2.0` hosts `DitherSuiteAdapter.h` + `SuiteRenderScratch` directly for PSRAM scratch separation. |

## 2. Machine-Readable Metadata & Provenance (`app-manifest.json`)

- [`app-manifest.json`](app-manifest.json) provides structured JSON for `original_source` (URL, author `Yury Gitman`, original date `February 2026`, SHA-256, and `license_notice`), `effects` (all 8 IDs, names, FPS, parameter IDs/min/max/default), and `algorithms` (all 9 IDs, names, matrix sizes, and preserved quirk notes).
- [`reference/index.html`](reference/index.html) and [`reference/provenance.json`](reference/provenance.json) preserve the exact retrieved HTML (`sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`) and retrieval evidence.
- **License & attribution rule for consumers:** Original `index.html` contains no explicit license notice; preserve attribution (`OLED Dither Browser`, `Yury Gitman`, `February 2026`, <https://b.parsons.edu/~gitmany/lab/dither-contact-v6/>) on-device and in documentation without inventing an upstream MIT license.

## 3. Memory & Quirks Summary for *The Vibes Are People*

- **Memory:** On `400x300`, `DitherEngine` allocates `~1.56 MB` once via `AllocFn` (`gray`, `stateBuf`, `zoomGray`, `lifeCells`, `lifeNext`, `rainDrops`, `errScratch`, `binaryBuf`) — use `heap_caps_malloc(..., MALLOC_CAP_SPIRAM)` on ESP32-S3 and check `engine.valid()`. Smaller targets (`128x64` or `240x135`) use proportionally less memory.
- **Preserved Quirks:** Ordered dither uses strict `(gray / 255.0) > (v / mVal)` (`255` evaluates to `0` at `v == mVal`); `kBlueNoise8` preserves duplicate `4` at `(0,2)` and `(5,7)` with `44` omitted.

## 4. Verified reuse checkpoint & `v0.1.3` notes

- **Installed baseline:** Portable engine source `d554f5511c1f75e74aa0f368797d40fc3d205a38` (`Gallery 0.1.2` in `Suite 0.2.2`; all 72 combinations and app switching passed USB acceptance). [Verification](VERIFICATION.md) separates host, build, installation, live timing and pending optical checks.
- **Portability & `v0.1.3` zoom/control additions:** Existing `DitherEngine::init(...)` calls remain unchanged (`zoomGray_` allocates automatically inside `init()`, `setZoom(float z)` clamps to `[1.0f, 4.0f]`, and `zoom_ == 1.0f` passes `effects_.gray()` directly with zero overhead or change to `128×64` parity). `GallerySnapshot::zoom` (`1.0f`) and `GallerySnapshot::advancedParamMode` (`false`) are default-initialized so existing callers require no signature changes. `DitherGalleryApp::onInputPoll` maps Qwiic `0x20` `X` to `speedParamIndex(effect_)` (`Noise` -> `FLICKER`), `Y` to pre-dither zoom `1.0x..4.0x`, solo `START` tap to `advancedParamMode` (`150 ms` chord-safe), and stick click to reset params + zoom.
