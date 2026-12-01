# XIAO Qwiic OLED — verification

## 0.3.0 — 2026-12-01 (installed)

Build ID: `xiao-qwiic-oled-0.3.0`, version `0.3.0`, created `2026-12-01`. Adds the checked LSM6DS3TR-C (`#4503`) 6-DoF IMU adapter, canonical 7-item Common Menu navigated by the seesaw `#5743` QT gamepad, and staged monochrome integrations of Animatronic Eyes 1 (Curious/Dreamy/Cheeky/Classic), Animatronic Eyes 2, Gravity Water, Orange Face, Nesso Face, and Hello Diagnostic, plus honest unavailable catalog details for Nearby Buddy, Battery Faces, Copy-Face, and Camera Eye. **Installed device firmware is `0.3.0`.**

### Host tests & target builds (0.3.0)

- **`python3 projects/xiao-qwiic-oled/tools/check.py` (ASan + UBSan, `-Wall -Wextra -Werror`):** all 5 suites PASS:
  - `mux_discovery_test`: mux/display isolation, ambiguity rejection, per-display recovery.
  - `gamepad_seesaw_test`: root deduplication, product `5743` check, no-latch reconnect.
  - `imu_lsm6ds3trc_test`: `WHO_AM_I` `0x6A` qualification, zero-write rejection of `0x69` LSM6DS3 / `0x6C`, root deduplication, mux channel isolation, ambiguity/`BusError` rejection, bounded reset poll, register readback checks, `STATUS_REG` data-ready & `< 250 ms` stale/stuck-sensor timeout, coherent 12-byte burst units (`0.000122 g/LSB`, `0.0175 dps/LSB`), recovery, and `0/90/180/270` axis rotations.
  - `app_menu_test`: 7-item menu order, stationary `Select+Start` `800 ms` hold vs `< 800 ms` release blink without blink leak, stick deadzone/delay/repeat/wrap, no Play focus drift, boot-held / disconnect / app-switch / transition input release, Performance enter & restore, `Swap Eyes` / `IMU Axis` toggles, and non-launchable unavailable catalog entries.
  - `scene_overlay_test`: `128×64` SH1106 layout, 2-row haloed overlay, Performance toggle preserving physics/pose, dual-OLED one-eye Eyes 1 vs mirrored full scenes (`Eyes2`, `Water`, `Orange`, `Nesso`, `Hello`), IMU-driven and offline-IMU-neutralized `Water`, `Orange`/`Nesso` gamepad tickle substitutes & IMU shake, and `< 1024`-byte paginated telemetry (`status`, `imu`, `gamepad`, `apps`, `hw`).
- **Affected canonical tests PASS:** `projects/animatronic-eyes/tools/check.py` (all 16 suites + unchanged upstream renderer/telemetry digests), `projects/gravity-water/tests/{particles,gravity,motion,feather_axes,feather_cursor}.cpp`, and `projects/nesso-n1/tests/controls.cpp`.
- **Target builds (`esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=default_8MB`, Arduino ESP32 core `3.3.10`, GNU C++17):**
  - `hello`: `<external-build>/hello/XiaoQwiicOled.ino.bin` (`355,216` bytes; Arduino reports `355,067` bytes program, `31,556` bytes global RAM; SHA-256 `a6ad01d857ea9c526a2a60ac727b35e1b3fc638ba5ecc6a80f1e95e2f8d27099`).
  - `curious` (App System default boot): `<external-build>/curious/XiaoQwiicOled.ino.bin` (`355,216` bytes; Arduino reports `355,063` bytes program, `31,556` bytes global RAM; SHA-256 `c5074d7ac1c29599b315a255a617ff0bddf99a2b1553e1df7db9c8d5e0e74a55`).
- **Host-rendered dual-OLED visual previews (outside Git, for Codex review):**
  - `<local-previews>/eyes1-curious.png`
  - `<local-previews>/eyes2-doodle.png`
  - `<local-previews>/gravity-water.png`
  - `<local-previews>/orange-face.png`
  - `<local-previews>/nesso-face.png`
  - `<local-previews>/hello-diag.png`
  - `<local-previews>/menu-root.png`
  - `<local-previews>/menu-apps-catalog.png`
  - `<local-previews>/menu-unavailable-detail.png`

Review regression: a held joystick could bypass the menu release gate after an app switch. A scene-level Water cursor test reproduced the failure; the shared play-input gate now filters axes as well as buttons, and the regression passes.

### App matrix (0.3.0)

| App | Classification | Details |
| --- | --- | --- |
| Animatronic Eyes 1 (`EYES1`) | **Supported** | Curious / Dreamy / Cheeky / Classic; dual OLED 1-eye-per-screen + single OLED whole face |
| Animatronic Eyes 2 (`EYES2`) | **Supported** | Canonical `Controls(2)` + `DoodleAnimator` + `drawDoodle`, mirrored on dual OLED |
| Gravity Water (`WATER`) | **Adapted** | Monochrome `128×64` (`100` particles), fixed `60 Hz` step, IMU tilt/shake + gamepad cursor, neutral `0g` if IMU offline |
| Orange Face (`ORANGE`) | **Adapted** | Monochrome `DoodlePixels` + canonical `Reactions`/`Orientation`; gamepad `X/A/Y/B` tickle substitutes + real IMU |
| Nesso Face (`NESSO`) | **Adapted** | Monochrome `DoodlePixels` + canonical `Reactions`/`Orientation`; gamepad `X/A/Y/B` tickle substitutes + real IMU |
| Hello / Hardware Diag (`HELLO`) | **Supported** | Border + bus/mux/OLED/gamepad/IMU readout |
| Nearby Buddy / Battery Faces / Copy-Face / Camera Eye | **Unavailable** | Explicit non-launchable detail cards explaining missing BLE peer/radio, battery gauge, or camera/model |

### User controls summary (0.3.0)

- **Menu / Performance restore:** Hold stationary `Select + Start` for `0.8 s`; stick Up/Down navigates, `A` selects, `B` goes back.
- **Short blink:** Tap `Select + Start` (`< 0.8 s`, release) or hold `Start + stick up/down` in `EYES1`.
- **Serial:** `?`/`status`, `imu`, `gamepad`, `apps`, `hw`, `p`/`perf`, `swap`, `rescan`, `hello`/`eyes`/`eyes1`/`eyes2`/`water`/`orange`/`nesso`/`dreamy`/`cheeky`, `menu`/`up`/`down`/`ok`/`back`, `imu0`/`imu90`/`imu180`/`imu270`/`imurot`.

### Installation and live checks (0.3.0)

- The enrolled ESP32-S3 identity, selected app partition, and original backup were rechecked. The `355,216`-byte app was installed at `0x10000`, verified against hardware, and reset. MD5 checks confirmed flash outside the app-sector write range unchanged. Previous app sectors and original flash remain private. USB streaming backup reads stalled before any write; the successful attempt reconstructed recovery sectors from the exact recorded `0.2.0` image and original backup and required their checksum to match the chip before writing.
- Live mux `0x70`: LEFT OLED `ch0`, RIGHT OLED `ch5` (`0x3C`); seesaw gamepad `ch3`, `0x50`, product `5743`; motion sensor `ch4`, `0x6A`, `WHO_AM_I=0x6A`. The sensor reports valid coherent accelerometer/gyro samples with zero errors/stale timeouts. At rest it measured approximately `(-0.185, -0.002, 0.990) g`, consistent with gravity on a nearly flat board; this is not axis-direction calibration.
- Serial-driven menu open → Apps → Eyes 2 selection, all six runnable app switches, Performance hide/restore, eye swap both directions, IMU rotation `90→0`, and rescan pass. With serial output unconsumed for five seconds, aggregate acknowledged frames advanced `58→272` over the observation window. Both displays and peripherals report zero errors. Curious, original left/right mapping, default IMU rotation and headers were restored.
- A monitoring-script expectation initially confused serial `p` restore (returns directly to Play) with the gamepad hold (opens Menu); the script was corrected to the documented behavior and the complete run passed. Host gamepad/menu tests are synthetic; serial-driven hardware checks do not establish physical button feel or visible screen quality.

### Remaining acceptance

Owner confirmation of menu visibility, gamepad navigation, both screens' appearance, and mounted sensor tilt direction remains open. Physical unplug/reconnect and USB-power-only visual tests remain unverified. No battery gauge, audio, camera, peer networking or color display is claimed. Opening native USB serial may reset the board.

---

## Historical: 0.2.0 — 2026-12-01, previous installation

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
