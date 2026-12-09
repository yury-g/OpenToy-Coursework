# Seeed Studio reTerminal E1002 — Offline 6-Color Spectra 6 Gallery (`0.1.0`)

Target board: **Seeed Studio reTerminal E1002** (`ESP32-S3`, `8 MB` OPI PSRAM, `32 MB` QIO flash, 7.3-inch `800 × 480` E Ink Spectra 6 `ED2208` 6-color display: Black, White, Yellow, Red, Blue, Green).

## 17 Included Public-Domain Slides

| Flammarion Engraving (`1888`) | Augustus L. Jansson — Golden Bear (`1906`) |
| --- | --- |
| <img src="previews/e1002-flammarion-800x480.png" width="380" alt="Exact 800x480 Spectra 6 preview of the 1888 Flammarion Engraving"> | <img src="previews/e1002-golden-bear-800x480.png" width="380" alt="Exact 800x480 Spectra 6 preview of Augustus L. Jansson Golden Bear 1906"> |

<img src="previews/e1002-17slides-sheet.png" width="760" alt="17-slide 800x480 Spectra 6 exhibition contact sheet">

*Previews decoded directly back from the zlib-compressed 4-bit Spectra 6 `ED2208` firmware pack (`237,324` B compressed / `192,000` B uncompressed per slide, decompressed into OPI PSRAM via ESP32-S3 ROM `miniz`), not camera footage.*

1. **Slide `01` — Flammarion Engraving (1888, public domain):** Camille Flammarion, *L'atmosphère: météorologie populaire* (Paris, 1888, p. 163), curated in [*The Public Domain Review* — The Flammarion Engraving](https://publicdomainreview.org/collection/flammarion-engraving/). Mirrored source: [`artwork/flammarion-1888-engraving.jpg`](artwork/flammarion-1888-engraving.jpg).
2. **Slides `02`–`08` — Augustus L. Jansson / The Queen City Printing Ink Co. (1903–1907, public domain):** 7 spot-ink specimen cards dithered across all 6 native Spectra 6 pigments (Black, White, Yellow, Red, Blue, Green), from [*The Public Domain Review* collection](https://publicdomainreview.org/collection/augustus-janssons-queen-city-ink-adverts-1903-1907/).
3. **Slides `09`–`17` — Chart VIII: *"Attitudes of the Eyeball"* (Genevieve Stebbins, *Delsarte System of Dramatic Expression*, 1886, public domain):** 9 cropped antique-engraving eye gazes with Delsarte labels and bold red 3×3 active gaze grid.

## Hardware Pinout & Controls

Pinout verified directly against Seeed Studio's official `Seeed_GFX` [`Setup521_Seeed_reTerminal_E1002.h`](https://github.com/Seeed-Studio/Seeed_GFX/blob/master/User_Setups/Setup521_Seeed_reTerminal_E1002.h) and [`ED2208_Init.h`](https://github.com/Seeed-Studio/Seeed_GFX/blob/master/TFT_Drivers/ED2208_Init.h):

- **EPD SPI (`HSPI`, `4 MHz`):** `SCK = GPIO 7`, `MOSI = GPIO 9`, `CS = GPIO 10`, `DC = GPIO 11`, `RST = GPIO 12`, `BUSY = GPIO 13` (active-LOW while refreshing); `SD_CS = GPIO 14` held HIGH.
- **Top physical buttons (`RTC_GPIO` active-LOW EXT1 wake from deep sleep):**
  - **Green button (`GPIO 3`):** Wake & advance **Next** immediately.
  - **White button 1 (`GPIO 4`):** Wake & step **Previous** immediately.
  - **White button 2 (`GPIO 5`):** Wake & advance **Next** immediately.
- **Automatic slideshow cadence:** Advances every **`60 s`** via ESP32-S3 timer deep sleep using an `RTC_DATA_ATTR` Fisher-Yates non-repeating shuffle bag (starts on Slide `01` Flammarion Engraving on cold boot).
- **Status LED (`GPIO 6`, active-LOW):** ON during the Spectra 6 waveform refresh, OFF during deep sleep.

## Regenerate & Build (External, No Upload)

`spectra6_gallery.h` is regenerated deterministically from the mirrored public-domain artwork:

```sh
uv run --with pillow python3 projects/reterminal-e1002/tools/build_spectra6_gallery.py
arduino-cli compile \
  --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi,CDCOnBoot=cdc,FlashMode=qio \
  --build-path ../e1002-gallery-build \
  projects/reterminal-e1002/firmware/ReTerminalE1002Gallery
```

*(Note: on `XIAO_ESP32S3`, `CDCOnBoot=cdc` sets `cdc_on_boot=0` so `Serial` routes over the reTerminal E1002's onboard CH340 UART0 bridge.)*

## Validation Status (`2026-12-09`)

| Stage | Status | Notes |
| --- | --- | --- |
| Asset generation & target build | **Passed** | `17` native `800 × 480` 6-color Spectra 6 slides (`237,324` B zlib-compressed, `sha256: 5caf72ec07eefbf3...`); compiled `app0` `550,432` B (`30%` of existing `1,792 KiB` `app0`, `6%` RAM). |
| Backup & bounded `app0` install | **Passed** | `0x000000`–`0x400000` backed up privately outside Git; `0x000000`–`0x390000` (bootloader, partitions, `otadata`, `phy_init`, `app0`, `app1`) verified via `esptool verify-flash`. Only `app0` (`0x10000`) written and verified (`digest matched`). |
| Live startup & Spectra 6 refresh log | **Passed** | Booted `ESP32-S3` (`32 MB` flash, `8 MB` OPI PSRAM), Slide `1/17` (`Flammarion Engraving (1888)`), ROM `miniz` decompressed `29,707` B → `192,000` B in `22 ms`, `epd.init ok=1`, `epd.display ok=1` in `22,121 ms` (`epd_deep_sleep=1`), entered `deep_sleep` (`next_wakeup_s=60`, `btn_wake_gpios=3,4,5`). Serial handle closed cleanly. |
| Physical display & button wake test | **Pending owner confirmation** | Awaiting owner visual confirmation of the 6-color Spectra 6 rendering (Flammarion, Jansson, Delsarte) and physical top-button wake response. |
