# Source and licenses

- `ST7305_U8g2.h` and `ST7305_U8g2.cpp` are copied unchanged from `../reference-HarmonicsViz/` (`HarmonicsViz` / Waveshare `ST7305_U8g2` driver, Apache-2.0; see [`LICENSE.vendor`](LICENSE.vendor) and Waveshare commit `9e754fdf`). No audio, score, or music source files are included.
- `SketchToy.ino`, `SketchToyMain.cpp`, `Metadata.h`, `SketchCanvas.h`, `SketchBrush.h`, `SketchControllers.h`, `SketchEngine.h`, and `SketchRenderer.h` are MIT-licensed OpenToy source files.
- `TinyFont3x5.h` and `Telemetry.h` are MIT-licensed OpenToy shared headers staged at build time from `projects/animatronic-eyes/shared/`.
- Build dependencies: Arduino-ESP32 `3.3.10` and U8g2 `2.35.30` (BSD-2-Clause), installed separately.
