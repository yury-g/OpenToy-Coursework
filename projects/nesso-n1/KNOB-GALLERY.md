# Arduino Nesso N1 — Modulino Knob Historical Print Gallery (`0.1.0`)

[← Nesso N1 overview](README.md) · [Nesso N1 hardware](../../hardware/nesso-n1/README.md) · [Inkplate 2 companion prints](../inkplate-2/README.md)

Offline `240 × 135` full-color RGB565 print gallery for **Arduino Nesso N1** (`ESP32-C6`) controlled over Qwiic by an **Arduino Modulino Knob** (auto-detects Modulino Knob at `0x3A`/`0x3B`, M5Stack Unit Encoder at `0x40`, or SparkFun Qwiic Twist at `0x3F` on `M5.In_I2C`, `SYS_SDA = GPIO 10`, `SYS_SCL = GPIO 8`).

## 16 Included Public-Domain Slides

<img src="previews/nesso-16slides-sheet.png" width="760" alt="4x4 contact sheet of 16 full-color 240x135 slides for Arduino Nesso N1">

*4×4 contact sheet rendered from the exact RGB565 frames embedded in [`firmware/NessoKnobGallery/gallery_frames.h`](firmware/NessoKnobGallery/gallery_frames.h) (`16 × 240 × 135 × 2 B = 1,036,800` B in `PROGMEM`), not camera footage.*

1. **Slides `01`–`07` — Augustus L. Jansson / The Queen City Printing Ink Co. (1903–1907, public domain):** Full-color specimen cards rendered in their original spot-ink palettes ([*The Public Domain Review* collection](https://publicdomainreview.org/collection/augustus-janssons-queen-city-ink-adverts-1903-1907/)).
2. **Slides `08`–`16` — Chart VIII: *"Attitudes of the Eyeball"* (Genevieve Stebbins, *Delsarte System of Dramatic Expression*, 1886, public domain):** 9 cropped antique-engraving eye gazes with Delsarte labels and crimson 3×3 active gaze grid.

## Controls

| Input | Action |
| --- | --- |
| **Modulino Knob turn CW / CCW** | Scroll next / previous through all 16 prints (wraps `01 ↔ 16`, instant `< 10 ms` blit) |
| **Modulino Knob press** | Jump to a random non-repeating print |
| **Nesso `BtnA` / `BtnB`** | Next / Previous print (local fallback) |
| **Touchscreen left / right tap** | Previous / Next print (local fallback) |
| **USB Serial (`115200` baud)** | `status`, `scan`, `next`, `prev`, `rand`, `0`..`15` |

## Regenerate & Build (External, No Upload)

`gallery_frames.h` (`3.7 MB` generated RGB565 array) is excluded from Git and regenerated deterministically from the mirrored public-domain artwork:

```sh
uv run --with pillow python3 projects/nesso-n1/tools/build_knob_gallery.py
arduino-cli compile \
  --fqbn esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB \
  --build-path ../nesso-knob-build \
  projects/nesso-n1/firmware/NessoKnobGallery
```

## Validation Status (`2026-12-09`)

| Stage | Status | Notes |
| --- | --- | --- |
| Asset generation & target build | **Passed** | `16` full-color `240 × 135` RGB565 frames (`1,036,800` B, `sha256: 97b8d1075979558e...`); compiled `app0` `1,453,472` B (`46%` of `3 MB`, `5%` RAM). |
| Backup & bounded `app0` install | **Passed** | `0x000000`–`0x310000` backed up privately outside Git and verified via `esptool verify-flash`; `app0` (`0x10000`) written and verified (`digest matched`). |
| Live I2C bus & Modulino Knob check | **Passed** | Live `M5.In_I2C` scan reported `0x38,0x3a,0x43,0x44,0x49,0x55,0x68`; `knob_detected=1 kind=modulino_knob addr=0x3a errors=0`, `display=240x135`, `slide=1/16`. Serial handle closed cleanly. |
| Physical display & knob rotation feel | **Pending owner confirmation** | Awaiting owner physical turn/press check and visual confirmation of color accuracy and legibility on the Nesso N1 TFT. |
