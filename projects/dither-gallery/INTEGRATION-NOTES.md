# Integration Notes — *The Vibes Are People* & *RlcdSuite*

These notes document the portable C++14 dither engine and machine-readable metadata in `projects/dither-gallery/` for downstream OpenToy consumers.

## 1. Portable Engine Interfaces (`projects/dither-gallery/engine/`)

All headers under [`engine/`](engine/) are pure C++14 with zero Arduino, ESP32, or ST7305 dependencies:

| Header | Purpose & Key Symbols |
| --- | --- |
| [`engine/DitherMetadata.h`](engine/DitherMetadata.h) | Canonical OpenToy metadata (`appId`, `appName`, `version`, `created`, `batteryText`), original provenance constants (`kOriginalTitle`, `kOriginalAuthor`, `kOriginalDate`, `kOriginalUrl`, `kOriginalSha256`, `kOriginalLicenseNote`), and static descriptor tables (`effectDescriptors()`, `algorithmDescriptors()`, `EffectId`, `AlgorithmId`). |
| [`engine/DitherAlgorithms.h`](engine/DitherAlgorithms.h) | Native 1-px dither kernels (`applyAlgorithm(...)`), exact matrices (`kBayer2`, `kBayer4`, `kBayer8`, `kBlueNoise8` with preserved duplicate `4`, `kHalftone8`), deterministic `xorshift32` / `nextRand01`, and 3-row rolling scratch error diffusion (no per-frame heap allocation). |
| [`engine/DitherEffects.h`](engine/DitherEffects.h) | Resolution-independent procedural scene generator (`DitherEffectEngine`) supporting exact `128x64` parity mode and native `400x300` (or arbitrary) normalized/isotropic evaluation, injectable `AllocFn` / `FreeFn` for PSRAM placement, and `stepExact` / `stepClamped`. |
| [`engine/DitherEngine.h`](engine/DitherEngine.h) | High-level facade (`DitherEngine`) combining effect selection, algorithm switching, parameter bounds/randomization, play/pause, and `renderBinary(uint8_t* out01)`. |
| [`engine/DitherGalleryUI.h`](engine/DitherGalleryUI.h) | `DisplayFrame` (`400x300` 1-bit), `packToU8g2R1`, `DitherGalleryApp` controller + Common Menu state machine, and `renderGalleryFrame`. |
| [`engine/DitherGalleryAdapter.h`](engine/DitherGalleryAdapter.h) | Suite-compatible adapter (`reset`, `enter`, `suspend`, `setOverlayVisible`, `onInputPoll`, `renderToDisplayFrame`) matching `RlcdSuite`'s adapter pattern. |

## 2. Machine-Readable Metadata & Provenance (`app-manifest.json`)

- [`app-manifest.json`](app-manifest.json) provides structured JSON for `original_source` (URL, author `Yury Gitman`, original date `February 2026`, SHA-256, and `license_notice`), `effects` (all 8 IDs, names, FPS, parameter IDs/min/max/default), and `algorithms` (all 9 IDs, names, matrix sizes, and preserved quirk notes).
- [`reference/index.html`](reference/index.html) and [`reference/provenance.json`](reference/provenance.json) preserve the exact retrieved HTML (`sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`) and retrieval evidence.
- **License & attribution rule for consumers:** Original `index.html` contains no explicit license notice; preserve attribution (`OLED Dither Browser`, `Yury Gitman`, `February 2026`, <https://b.parsons.edu/~gitmany/lab/dither-contact-v6/>) on-device and in documentation without inventing an upstream MIT license.

## 3. Memory & Quirks Summary for *The Vibes Are People*

- **Memory:** On `400x300`, `DitherEngine` allocates `~1.08 MB` once via `AllocFn` (`gray`, `stateBuf`, `lifeCells`, `lifeNext`, `rainDrops`, `errScratch`, `binaryBuf`) — use `heap_caps_malloc(..., MALLOC_CAP_SPIRAM)` on ESP32-S3 and check `engine.valid()`. Smaller targets (`128x64` or `240x135`) use proportionally less memory (`~80 KB` at `128x64`).
- **Preserved Quirks:** Ordered dither uses strict `(gray / 255.0) > (v / mVal)` (`255` evaluates to `0` at `v == mVal`); `kBlueNoise8` preserves duplicate `4` at `(0,2)` and `(5,7)` with `44` omitted.

## 4. Status of Multi-App `RlcdSuite` Integration

- Multi-app `RlcdSuite` integration is **pending coordinator follow-up**: the reference `RlcdSuite` candidate in the separate RoadChase worktree had unresolved review items (`SUITE-REVIEW-FIXES.md`: `EyesAdapter` stack scratch, stale synth voice reset, mid-chord stick disconnect, and menu UI wording) at handoff time, so unreviewed `RlcdSuite` sources were not copied into this checkout.
- Once reviewed `RlcdSuite` lands on `main`, `DitherGalleryAdapter` in [`engine/DitherGalleryAdapter.h`](engine/DitherGalleryAdapter.h) provides the ready hook to register `dither-gallery` alongside `RoadChase` and `Eyes 1`.
