# Source and licenses

- `DitherGallery.ino`, `DitherGalleryMain.cpp`, `Controllers.h`, and all portable headers under `../../engine/` (`DitherMetadata.h`, `DitherAlgorithms.h`, `DitherEffects.h`, `DitherEngine.h`, `DitherGalleryUI.h`, `DitherGalleryAdapter.h`) are MIT-licensed OpenToy source files.
- Procedural effects and dither matrices/algorithms are an owner-directed port from **OLED Dither Browser** (*V6 Dither Contact Sheet*) by **Yury Gitman** (February 2026, <https://b.parsons.edu/~gitmany/lab/dither-contact-v6/>, `sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`). No explicit upstream license notice was present in the retrieved HTML; attribution is preserved and no upstream MIT license is invented.
- `ST7305_U8g2.h` and `ST7305_U8g2.cpp` are copied verbatim from the verified Waveshare `ESP32-S3-RLCD-4.2` vendor `ST7305_U8g2` driver (pinned Waveshare commit `9e754fdf`, Apache License 2.0); see [`LICENSE.vendor`](LICENSE.vendor).
- `Controllers.h` adapts the verified dual-I2C `RoadChaseControllers.h` pattern (SparkFun Qwiic Joystick `0x20` + Adafruit Mini I2C Gamepad `#5743` `0x50`, MIT License).
- `TinyFont3x5.h` and `Telemetry.h` are MIT-licensed OpenToy shared headers staged from `projects/animatronic-eyes/shared/` at build time.
- Build dependencies: Arduino-ESP32 `3.3.10` and U8g2 `2.35.30` (BSD-2-Clause), installed separately.
