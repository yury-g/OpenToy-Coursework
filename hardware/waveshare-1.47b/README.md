# Waveshare ESP32-S3-LCD-1.47B

<img src="previews/product.jpg" width="320" alt="Waveshare ESP32-S3-LCD-1.47B product photograph">

Target hardware for the [Waveshare 1.47B OpenToy app suite](../../projects/waveshare-1.47b/README.md). This is the **B variant** (`ESP32-S3-LCD-1.47B`) with onboard QMI8658 6-DoF IMU and no touchscreen — **not** the non-B `ESP32-S3-LCD-1.47`, **not** the `Touch-LCD-1.47`, and **not** the `Touch-LCD-1.69`.

## Manufacturer sources checked 2026-12-02

- [Product documentation](https://docs.waveshare.com/ESP32-S3-LCD-1.47B)
- [Resources and documents](https://docs.waveshare.com/ESP32-S3-LCD-1.47B/Resources-And-Documents)
- [Demo archive (`ESP32-S3-LCD-1.47B-Demo.zip`)](https://files.waveshare.com/wiki/ESP32-S3-LCD-1.47B/ESP32-S3-LCD-1.47B-Demo.zip)
- [Schematic (`ESP32-S3-LCD-1.47B_schematic_diagram.pdf`)](https://files.waveshare.com/wiki/ESP32-S3-LCD-1.47B/ESP32-S3-LCD-1.47B_schematic_diagram.pdf)

| Function | Manufacturer mapping |
| --- | --- |
| MCU / memory | ESP32-S3R8 (revision 0.2), embedded 8 MB OPI PSRAM, 16 MB flash |
| Display | ST7789, 172 × 320 native (320 × 172 landscape `rotation(1)` / optional `rotation(3)`); SPI `SCLK` GPIO 40 / `MOSI` GPIO 45 / `CS` GPIO 42 / `DC` GPIO 41 / `RST` GPIO 39 / `BL` GPIO 46 (active HIGH); column offset `34`, row offset `0` |
| Motion | Onboard QMI8658 on I2C `SDA` GPIO 48 / `SCL` GPIO 47 (`0x6B` / `0x6A` probed, `WHO_AM_I` `0x05`; schematic `INT1` GPIO 12 / `INT2` GPIO 13) |
| App button (owner exception) | `BOOT` (`GPIO 0`, active LOW, 10K pull-up) used as the single app button **for this board only** per owner instruction. `RESET` (`CHIP_PU`) is hardware-only; holding `BOOT` during reset still enters the ROM bootloader |
| RGB LED | WS2812B-0807 on `GPIO 38` (`RGB_IO`); kept OFF by OpenToy firmware |
| Battery / power | USB-C (`USB_N` GPIO 19 / `USB_P` GPIO 20); ETA6098 charger + 200K/100K (3:1) `BAT_ADC` divider on `GPIO 1` in schematic, **unqualified** (`BAT --` until qualified on hardware) |
| Absent hardware | No touchscreen, no microphone, no speaker/amplifier, no camera, no battery fuel gauge |

In landscape `rotation(1)` (`320 × 172`), `BoardAxes.h` defaults `0 DEG` to `screenDown = (ay, -ax)` and supports `90 / 180 / 270 DEG` rotation (`Display -> IMU Axis` or serial `imurot`), plus automatic 180° flip when switching to `rotation(3)`. Physical tilt-direction and panel-offset verification on hardware remains pending.

Live checks on 2026-12-02 confirmed the enrolled board’s ESP32-S3 revision 0.2, 16 MiB flash, available OPI PSRAM, and QMI8658 at `0x6b` (`WHO_AM_I=0x05`) with fresh samples and zero reported errors. See the [installation and verification record](../../projects/waveshare-1.47b/RESULT.md).

## Photograph source and reuse

Unmodified manufacturer product photograph from [Waveshare’s board repository](https://github.com/waveshareteam/ESP32-S3-LCD-1.47B/blob/61051c7abe6c07e7559f4dcb481eee2c569871ac/docs/images/esp32-s3-lcd-1.47b.jpg), retrieved 2026-12-02. Copyright 2026 Waveshare; [Apache-2.0 notice](LICENSE-Waveshare.txt). The displayed demo belongs to the product photograph, not the installed OpenToy app.
