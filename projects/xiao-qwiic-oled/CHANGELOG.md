# XIAO ESP32-S3 + Qwiic SH1106 OLED revision log

## 0.1.0 — 2026-12-01

- Added the maintained `projects/xiao-qwiic-oled` hardware family for Seeed Studio XIAO ESP32-S3 (`D4=GPIO5` SDA, `D5=GPIO6` SCL) with a SparkFun TCA9548A Qwiic I2C mux and 1.30-inch 128×64 SH1106 OLED, keeping `projects/xiao-class` archived.
- Implemented injectable, bounded TCA9548A mux discovery (`0x70..0x77`) and isolated downstream channel scanning (`0..7`, OLED candidates `0x3C`/`0x3D`), rejecting ambiguity and incomplete/isolation-failed scans visibly over serial, enforcing `ch < 8` shift safety, selecting the unique channel before init/transfers, reporting `SH1106 configured, not detected`, and counting `frameAttempts`, `framesOk`, and `i2cErrors` separately at conservative `100 kHz` I2C.
- Reused canonical `projects/animatronic-eyes` `Companion.h` (Curious personality `1`), `Personality.h`, `Controls.h`, `Idle.h`, `TouchReaction.h`, `Presentation.h`, `TinyFont3x5.h`, and `Telemetry.h` via staging in `tools/build.py`.
- Added Hello World (`XIAO_QWIIC_DEFAULT_MODE=0`) and Curious Eyes (`XIAO_QWIIC_DEFAULT_MODE=1`) build targets with `APP-STATUS-BAR.md`-compliant 2-row haloed overlays (`BAT --`), non-blocking native USB CDC serial diagnostics (`?`/`status`, `p`/`perf`, `hello`, `eyes`, `rescan`), and session-only Performance toggle without resetting eye state.
- Verified host tests (`mux_discovery_test`, `scene_overlay_test` under ASan/UBSan), `projects/animatronic-eyes/tools/check.py`, and both external `esp32:esp32:XIAO_ESP32S3` target builds; installed Hello then Curious via verified app-only writes; live discovery found mux `0x70` / channel `5` / OLED `0x3C`. Frame ACKs and serial controls passed with zero I2C errors; owner visual confirmation remains pending.
