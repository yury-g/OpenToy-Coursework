# Source and licenses

- `SuiteMetadata.h`, `SuiteRouter.h`, `RoadChaseAdapter.h`, `EyesAdapter.h`, `RlcdSuite.ino`, and `RlcdSuiteMain.cpp` are MIT-licensed OpenToy source files.
- Staged `RoadChase` headers (`rc/`) include adapted `AGENT RUN` gameplay logic (`cyd/main/game_core.h` & `sketch.cpp` at `13a8ee1011f79fd86026bbe8818a5b3eee9a68ae`, <https://github.com/williammorgansgrokbot/agent-run>), `Copyright (c) 2026 William Morgan`, MIT License (see [`LICENSE.agent-run`](LICENSE.agent-run)), plus original MIT 1-bit top-down sprites/renderer/audio/controller adapters. No proprietary *Spy Hunter* code, sprites, or music are used.
- `ST7305_U8g2.h` and `ST7305_U8g2.cpp` are staged from the pinned Waveshare `ESP32-S3-RLCD-4.2` vendor `ST7305_U8g2` driver (commit `9e754fdf`, Apache License 2.0); see [`LICENSE.vendor`](LICENSE.vendor).
- Staged `RlcdEyes` (`eyes/`) and `projects/animatronic-eyes/` headers (`Companion.h`, `Controls.h`, `Personality.h`, `Idle.h`, `Presentation.h`, `TouchReaction.h`, `Protocol.h`, `FaceProtocol.h`, `EyePixels.h`, `TinyFont3x5.h`, `Telemetry.h`) are MIT-licensed OpenToy sources staged unaltered at build time.
- Build dependencies: Arduino-ESP32 `3.3.10` and U8g2 `2.35.30` (BSD-2-Clause), installed separately.
