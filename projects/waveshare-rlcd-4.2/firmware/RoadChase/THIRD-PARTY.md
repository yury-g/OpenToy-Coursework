# Source and licenses

- `core/RoadChaseCore.h` and `core/RoadChaseTypes.h` adapt gameplay logic from `AGENT RUN` (`cyd/main/game_core.h` and `cyd/main/sketch.cpp` at commit `13a8ee1011f79fd86026bbe8818a5b3eee9a68ae`, <https://github.com/williammorgansgrokbot/agent-run>), `Copyright (c) 2026 William Morgan`, under the MIT License; see [`LICENSE.agent-run`](LICENSE.agent-run). No `AGENT RUN` audio, Bluetooth (`Bluepad32`/`BTstack`), `TFT_eSPI`, or Nintendo DS files are included.
- `ST7305_U8g2.h` and `ST7305_U8g2.cpp` are copied unchanged from the Waveshare `ESP32-S3-RLCD-4.2` `ST7305_U8g2` driver (commit `9e754fdf`, Apache License 2.0); see [`LICENSE.vendor`](LICENSE.vendor).
- `RoadChase.ino`, `RoadChaseMain.cpp`, `Metadata.h`, `controls/RoadChaseControllers.h`, `core/RoadChaseScheduler.h`, `renderer/RoadChaseSprites.h`, `renderer/RoadChaseRenderer.h`, and `panel/PanelPacking.h` are MIT-licensed OpenToy source files.
- `TinyFont3x5.h` and `Telemetry.h` are MIT-licensed OpenToy shared headers staged at build time from `projects/animatronic-eyes/shared/`.
- Build dependencies: Arduino-ESP32 `3.3.10` and U8g2 `2.35.30` (BSD-2-Clause), installed separately.
