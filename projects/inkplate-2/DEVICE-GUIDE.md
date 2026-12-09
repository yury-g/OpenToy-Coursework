# Soldered Inkplate 2 — Short Device Guide

[← Project README](README.md) · [OpenToy projects](../README.md)

Target hardware: **Soldered Inkplate 2** (purple PCB, SKU `333166` / with enclosure & battery `333228`), a compact 2.13-inch three-color (`212 × 104`, black/white/red) e-paper board based on a classic **ESP32** (`ESP32-D0WD-V3`, Xtensa dual-core 240 MHz — **not** ESP32-S3).

## Official Manufacturer Sources

- **Overview:** <https://docs.soldered.com/inkplate/2/overview/>
- **Quick start guide:** <https://docs.soldered.com/inkplate/2/quick-start-guide/>
- **Arduino Board Definitions (Boards Manager JSON):**
  <https://github.com/SolderedElectronics/Inkplate-Board-Definitions-for-Arduino-IDE/raw/refs/heads/main/package_Inkplate_Boards_index.json>
- **Arduino Library:** <https://github.com/SolderedElectronics/Inkplate-Arduino-library> (`InkplateLibrary`, LGPL-3.0)
- **Soldered Image Converter (web reference):** <https://tools.soldered.com/tools/image-converter/>

## Verified Hardware & Toolchain Summary

| Property | Value | Source |
| --- | --- | --- |
| MCU | `ESP32-D0WD-V3` (rev `v3.0`, Xtensa 240 MHz, 40 MHz crystal) | Live `esptool` + Soldered overview |
| Flash / PSRAM | `4 MB` SPI flash (3.3 V) · `4 MB` accessible PSRAM (`BOARD_HAS_PSRAM`) | Live `esptool` + `Inkplate_Boards` `8.1.0` |
| USB-UART bridge | WCH CH340 (`VID:PID 1A86:7523`) over USB-C | Live USB probe + Quick Start Guide |
| Display panel | 2.13" tri-color e-paper (black, white, red), `212 × 104` landscape (`E_INK_WIDTH=104`, `E_INK_HEIGHT=212`, default `rotation=1`) | `InkplateLibrary@11.2.3` `src/boards/Inkplate2/pins.h` & `Inkplate2Driver.cpp` |
| EPD SPI pinout | `RST=19`, `DC=33`, `CS=27`, `BUSY=32`, `CLK=18`, `DIN=23` (VSPI `1 MHz`, no GPIO expander or PMIC) | `InkplateLibrary@11.2.3` `src/boards/Inkplate2/pins.h` |
| Arduino board FQBN | `Inkplate_Boards:esp32:Inkplate2:PartitionScheme=huge_app` (`Inkplate_Boards` `8.1.0`) | Installed board package `boards.txt` |
| Partition layout (`huge_app`) | `nvs` `0x9000` (20 KiB), `otadata` `0xe000` (8 KiB), `app0` `0x10000` (3 MiB), `spiffs` `0x310000` (896 KiB), `coredump` `0x3f0000` (64 KiB) | `Inkplate_Boards` `8.1.0` `huge_app.csv` |

## Pixel Encoding, Orientation & Refresh Behavior

Per `InkplateLibrary@11.2.3` (`Inkplate2Driver.cpp`, `pins.h`, and `ImageColor.cpp`):

- **Default orientation:** `display.begin()` calls `setRotation(1)`, exposing landscape coordinates `width() == 212`, `height() == 104` (`x` left-to-right `0..211`, `y` top-to-bottom `0..103`).
- **Color indices:** `INKPLATE2_WHITE = 0`, `INKPLATE2_BLACK = 1`, `INKPLATE2_RED = 2` (values `> 2` are ignored by `writePixelInternal()`).
- **Embedded 2-BPP bitmap layout (`display.image.draw(buf, 0, 0, 212, 104)`):** row-major, 4 pixels per byte, MSB-first (`0xC0>>6`, `0x30>>4`, `0x0C>>2`, `0x03`), `bytesPerRow = ceil(212 / 4) = 53`, total size `53 × 104 = 5,512` bytes.
- **Full refresh only:** Inkplate 2 tri-color panels do not support partial updates or video-rate animation. `display.display()` wakes the EPD controller (`0x04`, `0x00`, `0x61`, `0x50`), transfers the B&W plane (`0x10`) and Red plane (`0x13`), issues stop (`0x11`) and refresh (`0x12`), waits on `BUSY` (`GPIO 32`), and immediately puts the panel back into deep sleep (`0x50 0xF7`, `0x02`, `0x07 0xA5`, `epdSPI.end()`, pins `INPUT`).
- **Power & idle:** After `display.display()`, put the ESP32 into deep sleep (`esp_deep_sleep_start()`) or idle without refreshing; the bistable panel preserves the rendered image without power.

## Flashing & Apple Silicon macOS Note

- `Inkplate_Boards:esp32` `8.1.0` ships an `x86_64` `esptool` `4.5.1` binary. On Apple Silicon (`arm64`) Macs without Rosetta, pass an `arm64` `esptool` directory via `--build-property tools.esptool_py.path=<path-to-arm64-esptool>` (for example, the `arm64` `esptool` `5.3.0` from `esp32:esp32`).
- On macOS with the CH340 USB-serial bridge, `230400` baud for flash read/write and `115200` baud for `verify-flash` are reliable (higher baud rates such as `460800` can drop packets during multi-MB reads).
- Always back up the full 4 MB flash privately outside Git and verify the backup before modifying firmware. When the existing partition table already matches `huge_app`, write only `app0` at `0x10000` rather than erasing the whole chip.
