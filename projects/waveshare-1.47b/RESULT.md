# Waveshare ESP32-S3-LCD-1.47B — verification

## 0.1.0 — 2026-12-02 (installed; live USB and IMU checked)

Build ID: `waveshare-1.47b-0.1.0`, version `0.1.0`, created `2026-12-02`. Implements the full-color native `320×172` landscape 6-app suite (`Eyes 1`, `Eyes 2`, `Gravity Water`, `Orange Face`, `Nesso Face`, `Hello / Diag`), single-button Common Menu on `BOOT` (`GPIO 0`, owner exception for this board only), checked QMI8658 adapter, 2-row haloed status overlay (`BAT --`), and non-blocking `< 1024`-byte paginated USB serial diagnostics. **App-only installation and live USB/IMU checks passed. Physical screen appearance, button feel, and tilt direction await owner confirmation.**

### Host tests & target build (0.1.0)

- **`python3 projects/waveshare-1.47b/tools/check.py` (ASan + UBSan, `-Wall -Wextra -Werror`):** all 3 suites PASS:
  - `button_menu_test`: `30 ms` debounce bounce rejection, exact-once `>= 800 ms` hold without repeat or short-press leak on release, boot-held `GPIO 0` ignored until release, Play tap cycling all 6 apps, Menu Next wraparound, `Back` reachable in every submenu and unavailable-app detail card, Root `Return to play`, Performance hold restoring Menu without cycling apps on release, and `DiagInjector` routed strictly through `ButtonDebouncer`.
  - `qmi8658_imu_test`: `WHO_AM_I` `0x05` qualification before any register write, zero-write wrong-ID rejection (`0x6A` at `0x6b`), `0x6a` fallback probe, `< 200 ms` stale timeout, consecutive-error disconnect and bounded retry, and `0 / 90 / 180 / 270 DEG` + `Rot1 / Rot3` 180° landscape axis transforms.
  - `scene_render_test`: guarded native `320×172` framebuffer bounds across all 6 apps, 2-row status overlay non-overlap (`EYES1 V0.1.0`, `BAT --`, `2026-12-02`), Performance hiding overlays without resetting Water physics or Eyes geometry, Water real-IMU tilt/shake vs offline `0g` neutral settle, separate `orange_face_canon` / `nesso_face_canon` namespaces, Hello border + RGBCMYKW pattern, finite serial parser overflow recovery, and `< 1024`-byte complete paginated `status` / `imu` / `apps` / `hw` reports.
- **Canonical regression suites PASS (canonical source untouched):**
  - `python3 projects/animatronic-eyes/tools/check.py`: all 16 suites PASS and upstream renderer/telemetry digests unchanged.
  - `python3 projects/waveshare-1.69/tools/check.py`: PASS.
- **External target build (`esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,USBMode=hwcdc,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB`, Arduino ESP32 core `3.3.10`, GNU C++17):**
  - Binary: `../waveshare147-build/app/Waveshare147b.ino.bin` (`394,192` bytes; Arduino reports `394,046` bytes program storage, `42,004` bytes global RAM; SHA-256 `134c04fcf0ff2f9d6d5fe2fea8bcd859f3e81a111b15c75e232675003a08c85d`).
- **External host-rendered native `320×172` previews (outside Git):**
  - `../waveshare147-previews/{eyes1-curious,menu-root,eyes2-doodle,water,orange-face,nesso-face,hello-diag,suite-overview}.png` generated and inspected visually; `TinyFont3x5` character set verified across status overlay, Common Menu, and Hello diagnostic screen.

### Installation and live checks

- Confirmed the exact B variant, USB device, ROM chip identity, 16 MiB flash, and disabled flash encryption/secure boot before writing. A complete original-flash backup was privately preserved and digest-verified.
- Wrote only the `394,192`-byte application at the existing `0x10000` app slot (capacity `0x300000`); flash digest matches the final build. Bootloader, partition table, NVS/OTA metadata, filesystems, and all flash outside the written app sectors were verified unchanged. The build helper's generated partition table was **not** installed.
- Live USB confirms `0.1.0`, native `320×172` LCD configuration, available PSRAM, and advancing rendered frames. All six app commands, four Eyes personalities, menu navigation, Back, Return to play, Performance restore, display rotation and IMU-axis controls passed.
- QMI8658 responds at `0x6b`, `WHO_AM_I=0x05`, with fresh valid acceleration/gyro samples, zero reported I2C errors and zero stale events during the check.
- Explicit **synthetic** button injection through the normal debounce path passed: Play tap cycles apps, hold opens Menu once, Menu tap moves focus, Menu hold selects Apps, and hold restores the Performance overlay without an extra app cycle. These are not physical BOOT observations.
- The board advanced 82 frames across a five-second interval without reading USB output. Final state: Curious Eyes, normal overlay, landscape `ROT1`, IMU axis `0 DEG`, `BAT --`.
- Write-only LCD telemetry confirms configuration and transmitted frames, not actual panel appearance.

### Pending physical checks
- **Physical screen confirmation:** Verify ST7789 `320×172` (`rotation(1)` / `rotation(3)`), exact `34` column / `0` row offsets, backlight GPIO 46 active HIGH, and RGB565 polarity (`INVON`) on the physical panel using `Hello` border and color swatches.
- **Physical controls & IMU:** Verify physical `BOOT` (`GPIO 0`) tap/hold feel and QMI8658 tilt sign (`Display -> IMU Axis`), and shake behavior in `Water` / `Orange` / `Nesso`.
- **Battery ADC:** `GPIO 1` 3:1 voltage divider exists in schematic; `BAT --` remains displayed until physical battery presence and voltage calibration are qualified.
