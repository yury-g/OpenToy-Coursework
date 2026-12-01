# XIAO Qwiic OLED 0.1.0 — verification

Date: 2026-12-01. Curious Eyes is the installed startup app; owner visual acceptance remains open.

## Host and build evidence

- `python3 projects/xiao-qwiic-oled/tools/check.py`: both suites pass with ASan, UBSan and warnings treated as errors. Covers mux/channel discovery, ambiguity, failed-isolation rejection, bounded recovery, SH1106 page layout, overlays, scene state and serial diagnostics.
- Regression caught during review: an otherwise unique OLED could be selected after another mux failed isolation. The new regression failed before the fix and passes with `bus_error` refusing selection.
- `python3 projects/animatronic-eyes/tools/check.py`: existing suites and unchanged upstream renderer/telemetry digests pass.
- Both `tools/build.py --mode hello` and `--mode curious` compile for `esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=default_8MB`, Arduino ESP32 core `3.3.10`, GNU C++17.
- Each final application binary is 319,664 bytes. Arduino reports 319,519 bytes program storage and 25,492 bytes global RAM. Build products stay outside Git.
- Installed Curious image SHA-256: `5595a3e3bf2bdb6d4626b15a5eb9972f1356166e77292f9ce670a9d82c7eba22`.

## Installation and live checks

The physical ESP32-S3 and original partition layout were verified before writing. An 8 MiB original-flash backup and identity/recovery records are private. Hello World was installed first and produced successful display initialization and frame acknowledgments. Curious was then installed at the existing selected app slot (`0x10000`), byte-verified, and rebooted. Hardware checksums confirmed that flash outside its app-sector write range was unchanged.

Live diagnostics identify `EYES1`, mode `curious`, version `0.1.0`, created `2026-12-01`, and build ID `xiao-qwiic-oled-0.1.0`. Discovery found one mux at `0x70`, OLED at `0x3C` on **channel 5**. Initialization and full frames acknowledge at `100 kHz` with zero I2C errors. Live `?`, `p` hide/restore, `hello`, `eyes`, and `rescan` checks pass; frames continue when serial output is unconsumed. The device is left in Curious with its header enabled.

The serial observation tool can reset native USB hardware on opening; boot telemetry and controls were verified within one connection. This does not establish a separate power-only visual test.

## Remaining acceptance

Owner confirmation is still required for Hello border/orientation, SH1106 column alignment, readable metadata, moving Curious eyes and Performance appearance, including with USB power and no serial monitor. `SH1106 configured, not detected` is intentional: an I2C ACK does not identify the controller or prove the physical image. No battery gauge, user buttons, touch, microphone, speaker or wireless service is qualified by this port.
