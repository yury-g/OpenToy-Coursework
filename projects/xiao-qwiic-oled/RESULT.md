# XIAO Qwiic OLED — verification

## 0.2.0 — 2026-12-01, installed

Adds the existing Animatronic Eyes 1 gamepad controls and one eye per OLED. Both eyes derive from one canonical Companion pose; the shared renderer and control mappings remain unchanged. A single OLED retains whole-face mode. Two endpoints map by ascending mux/channel/address, with a session-only `swap` override. More than two endpoints or an incomplete scan refuses arbitrary selection. Failure of one screen preserves the other screen's eye assignment.

### Checks

- Three host suites pass with ASan/UBSan and warnings treated as errors: mux/display isolation and recovery, checked seesaw discovery/sampling, and scene/control/overlay behavior. They cover wrong products, root-bus deduplication, stale-input release, reconnect, per-eye pokes/winks, one-pose rendering and swaps. Canonical Animatronic Eyes tests and unchanged renderer/telemetry digests pass.
- Both Hello and Curious targets compile with Arduino ESP32 core 3.3.10 and native USB CDC. Each binary is 325,152 bytes; Arduino reports 325,007 bytes program storage and 26,964 bytes global RAM. Final Curious SHA-256: `9896bdfa2a14471b59664b948bd6185d4b33278cccd7c033afb5789d7bdf5c11`.
- Bounded app-only installation verified the written image and unchanged flash outside its app-sector range. Original backup and previous app sectors are private.
- Live mux `0x70`: LEFT OLED channel `0`, RIGHT OLED channel `5`, both at `0x3C`; gamepad channel `3`, `0x50`, qualified product `5743`. Display counters and gamepad samples advance with zero errors. During a 60-second monitor, each OLED completed 816 frames with zero errors and the gamepad produced 816 successful samples. Neutral axes stayed `500,510`; no button presses were observed (`buttons_seen=0`), so physical motion/button acceptance remains pending. Live `p` hide/restore, `swap` both directions, Hello/Curious switching and rescan passed. With serial output unconsumed for 5 seconds, aggregate frames advanced from 54 to 266 over the surrounding observation window with zero errors. Curious, original left/right order and both headers were restored.
- OLED transfers use 400 kHz (Adafruit SH1106G default), discovery/gamepad 100 kHz, frame target 50 ms. Live frame ACKs passed on both screens; a host-rendered preview was inspected for eye/metadata placement. Serial status timestamps use current time after transfers rather than the loop-start time.

### Remaining acceptance

Owner visual and physical gamepad acceptance is pending: eye orientation, pupil/eyelid controls, expressions, individual pokes, metadata and Performance appearance. Physical unplug/reconnect and USB-power-only visual checks remain untested; host recovery tests do not establish those observations. SH1106 is configured, not identified by I2C ACK. No battery sensing or audio is claimed. Opening a serial monitor may reset native USB hardware.

---

## Historical: 0.1.0 — 2026-12-01 (previous installation)

Date: 2026-12-01. Curious Eyes `0.1.0` was the previously installed startup app; owner visual acceptance remains open.

### Host and build evidence (0.1.0)

- `python3 projects/xiao-qwiic-oled/tools/check.py`: both suites pass with ASan, UBSan and warnings treated as errors. Covers mux/channel discovery, ambiguity, failed-isolation rejection, bounded recovery, SH1106 page layout, overlays, scene state and serial diagnostics.
- Regression caught during review: an otherwise unique OLED could be selected after another mux failed isolation. The new regression failed before the fix and passes with `bus_error` refusing selection.
- `python3 projects/animatronic-eyes/tools/check.py`: existing suites and unchanged upstream renderer/telemetry digests pass.
- Both `tools/build.py --mode hello` and `--mode curious` compile for `esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=default_8MB`, Arduino ESP32 core `3.3.10`, GNU C++17.
- Each final application binary is 319,664 bytes. Arduino reports 319,519 bytes program storage and 25,492 bytes global RAM. Build products stay outside Git.
- Installed Curious image SHA-256: `5595a3e3bf2bdb6d4626b15a5eb9972f1356166e77292f9ce670a9d82c7eba22`.

### Installation and live checks (0.1.0)

The physical ESP32-S3 and original partition layout were verified before writing. An 8 MiB original-flash backup and identity/recovery records are private. Hello World was installed first and produced successful display initialization and frame acknowledgments. Curious was then installed at the existing selected app slot (`0x10000`), byte-verified, and rebooted. Hardware checksums confirmed that flash outside its app-sector write range was unchanged.

Live diagnostics identify `EYES1`, mode `curious`, version `0.1.0`, created `2026-12-01`, and build ID `xiao-qwiic-oled-0.1.0`. Discovery found one mux at `0x70`, OLED at `0x3C` on **channel 5**. Initialization and full frames acknowledge at `100 kHz` with zero I2C errors. Live `?`, `p` hide/restore, `hello`, `eyes`, and `rescan` checks pass; frames continue when serial output is unconsumed. The device is left in Curious with its header enabled.

The serial observation tool can reset native USB hardware on opening; boot telemetry and controls were verified within one connection. This does not establish a separate power-only visual test.

### Remaining acceptance (0.1.0)

Owner confirmation is still required for Hello border/orientation, SH1106 column alignment, readable metadata, moving Curious eyes and Performance appearance, including with USB power and no serial monitor. `SH1106 configured, not detected` is intentional: an I2C ACK does not identify the controller or prove the physical image. No battery gauge, user buttons, touch, microphone, speaker or wireless service is qualified by this port.
