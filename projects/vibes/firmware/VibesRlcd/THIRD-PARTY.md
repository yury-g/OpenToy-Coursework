# Source and licenses — VibesRlcd

- `VibesRlcd.ino`, `VibesRlcdMain.cpp`, and `../../engine/` (`VibesMetadata.h`, `VibesCatalogGenerated.h`, `VibesEngine.h`, `VibesApp.h`, `VibesRlcdAdapter.h`) are MIT-licensed OpenToy source files.
- Reuses portable `projects/dither-gallery/engine/` headers (`DitherMetadata.h`, `DitherAlgorithms.h`, `DitherEffects.h`, `DitherEngine.h`, `DitherGalleryUI.h`, MIT License), which port **OLED Dither Browser** (*V6 Dither Contact Sheet*) by **Yury Gitman** (February 2026, <https://b.parsons.edu/~gitmany/lab/dither-contact-v6/>, `sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`; no explicit upstream license notice in retrieved HTML).
- References *The Vibes Are People* (<https://thevibesarepeople.com/>) technique provenance; no blanket license is asserted over Vibes source collections.
- Stages `Controllers.h`, `ST7305_U8g2.h`, `ST7305_U8g2.cpp`, and `LICENSE.vendor` from `projects/dither-gallery/firmware/DitherGallery/` (Waveshare `ST7305_U8g2` driver Apache-2.0) and `TinyFont3x5.h`, `Telemetry.h` from `projects/animatronic-eyes/shared/` at build time.
- Build dependencies: Arduino-ESP32 `3.3.10` and U8g2 `2.35.30` (BSD-2-Clause), installed separately.
