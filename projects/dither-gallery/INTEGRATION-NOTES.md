# Integration Notes — *The Vibes Are People* & *RlcdSuite*

These notes document the portable C++14 dither engine and machine-readable metadata in `projects/dither-gallery/` for downstream OpenToy consumers.

## 1. Portable Engine Interfaces (`projects/dither-gallery/engine/`)

All headers under [`engine/`](engine/) are pure C++14 with zero Arduino, ESP32, or ST7305 dependencies:

| Header | Purpose & Key Symbols |
| --- | --- |
| [`engine/DitherMetadata.h`](engine/DitherMetadata.h) | Canonical OpenToy metadata (`appId`, `appName`, `version`, `created`, `batteryText`), original provenance constants (`kOriginalTitle`, `kOriginalAuthor`, `kOriginalDate`, `kOriginalUrl`, `kOriginalSha256`, `kOriginalLicenseNote`), and static descriptor tables (`effectDescriptors()`, `algorithmDescriptors()`, `EffectId`, `AlgorithmId`). |
| [`engine/DitherAlgorithms.h`](engine/DitherAlgorithms.h) | Dual-mode native 1-px dither kernels (`applyAlgorithm(...)`): exact `double` intermediates for `128×64` JS parity, fast `float32` threshold/dyadic kernels (`0` divisions) for native `400×300`, `1024`-entry periodic `sin` LUT, octant `fastAtan2f`, exact matrices (`kBayer2`, `kBayer4`, `kBayer8`, `kBlueNoise8` with preserved duplicate `4`, `kHalftone8`), and cooperative `YieldFn`. |
| [`engine/DitherEffects.h`](engine/DitherEffects.h) | Resolution-independent procedural scene generator (`DitherEffectEngine`) supporting exact `128x64` parity mode and optimized native `400x300` evaluation (separable 1D trig precomputation, static radius/phase caches in `stateBuf_`, row-major PSRAM shifts, direct `stateBuf_` output), injectable `AllocFn`/`FreeFn` (`<=16KB` internal SRAM + PSRAM), and `YieldFn`. |
| [`engine/DitherEngine.h`](engine/DitherEngine.h) | High-level facade (`DitherEngine`) combining effect selection, algorithm switching, parameter bounds/randomization, play/pause, and `renderBinary(uint8_t* out01)`. |
| [`engine/DitherGalleryUI.h`](engine/DitherGalleryUI.h) | `DisplayFrame` (`400x300` 1-bit), `packToU8g2R1`, `DitherGalleryApp` controller (suite-hosted + standalone menu support, axis neutral latching, `setEffectIndex`/`setAlgorithmIndex`/`setParamValue`) + Common Menu state machine (`Apps` suite switch requests), and `renderGalleryFrame`. |
| [`engine/DitherGalleryAdapter.h`](engine/DitherGalleryAdapter.h) | Suite-compatible standalone adapter (`reset`, `enter`, `suspend`, `setOverlayVisible`, `onInputPoll`, `renderToDisplayFrame`); `RlcdSuite v0.2.0` hosts `DitherSuiteAdapter.h` + `SuiteRenderScratch` directly for PSRAM scratch separation. |

## 2. Machine-Readable Metadata & Provenance (`app-manifest.json`)

- [`app-manifest.json`](app-manifest.json) provides structured JSON for `original_source` (URL, author `Yury Gitman`, original date `February 2026`, SHA-256, and `license_notice`), `effects` (all 8 IDs, names, FPS, parameter IDs/min/max/default), and `algorithms` (all 9 IDs, names, matrix sizes, and preserved quirk notes).
- [`reference/index.html`](reference/index.html) and [`reference/provenance.json`](reference/provenance.json) preserve the exact retrieved HTML (`sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`) and retrieval evidence.
- **License & attribution rule for consumers:** Original `index.html` contains no explicit license notice; preserve attribution (`OLED Dither Browser`, `Yury Gitman`, `February 2026`, <https://b.parsons.edu/~gitmany/lab/dither-contact-v6/>) on-device and in documentation without inventing an upstream MIT license.

## 3. Memory & Quirks Summary for *The Vibes Are People*

- **Memory:** On `400x300`, `DitherEngine` allocates `~1.08 MB` once via `AllocFn` (`gray`, `stateBuf`, `lifeCells`, `lifeNext`, `rainDrops`, `errScratch`, `binaryBuf`) — use `heap_caps_malloc(..., MALLOC_CAP_SPIRAM)` on ESP32-S3 and check `engine.valid()`. Smaller targets (`128x64` or `240x135`) use proportionally less memory (`~80 KB` at `128x64`).
- **Preserved Quirks:** Ordered dither uses strict `(gray / 255.0) > (v / mVal)` (`255` evaluates to `0` at `v == mVal`); `kBlueNoise8` preserves duplicate `4` at `(0,2)` and `(5,7)` with `44` omitted.

## 4. Status of Multi-App `RlcdSuite` Integration

- **Performance-revised in source & compiled target (`RlcdSuite v0.2.1` + `Dither Gallery v0.1.1`, `2026-12-03`):** `Dither Gallery` is integrated into [`projects/waveshare-rlcd-4.2/firmware/RlcdSuite/`](../waveshare-rlcd-4.2/firmware/RlcdSuite/README.md) alongside real `RoadChase` (`v0.2.1`) and `Eyes 1` (`v0.2.1`). Prior `0.2.0` (`630c5f2`) was installed once on RLCD 4.2 and failed initial render speed checks; `v0.2.1` resolves that offline via separable/cached single-precision LUT pipelines, internal-SRAM scratch for `<= 16 KB` buffers, priority `1` Core 1 `displayTask` + cooperative yield, separated `render_us`/`pack_send_us` + completed-frame epochs, and read-only raw/normalized stick diagnostics.
- **Host vs hardware boundary:** Host ASan/UBSan (`rlcd_suite_test.cpp`, `dither_engine_test.cpp`), native `400 × 300` pure-`double` oracle error checks, `jsc` `128 × 64` oracle parity (`golden_128x64.json`), 3-app preview self-tests, and `arduino-cli` ESP32-S3 builds pass; coordinator installation of `0.2.1` / `0.1.1`, live FPS/ACK/PSRAM acceptance, and optical checks remain pending. See [`PLAN.md`](PLAN.md).
