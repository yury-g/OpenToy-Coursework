# Waveshare 1.85C Round Art Gallery (`0.1.0`)

Offline 17-slide full-color art medallion slideshow built specifically for the **Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN (V2)** (`360 × 360` circular IPS `ST77916` QSPI display + `CST816S` capacitive touch).

![All 17 slides circular bezel preview](previews/round-17slides-sheet.png)

## Round-Screen Composition

Every artwork is composed natively for the `360 × 360` circular aperture (`R = 180`, visible bezel aperture `~Ø352 px`):

- **Slide 01 — Flammarion Engraving (1888):** Cleaned archival parchment woodcut framed inside a celestial-blue double circular medallion ring ([Public Domain Review](https://publicdomainreview.org/collection/flammarion-engraving/)).
- **Slides 02–08 — Augustus L. Jansson / Queen City Printing Ink Co. (1903–1907):** All 7 color ink specimen prints (*Shepherdess*, *Bison Rider*, *Golden Bear*, *Giraffe*, *Bronze Lion*, *Red Hat*, *Basketball*), **ink-pixel circle-fitted** so 100% of each figure stays strictly inside the circular bezel on seamless warm archival cream with color-matched double medallion rings ([Public Domain Review](https://publicdomainreview.org/collection/augustus-janssons-queen-city-ink-adverts-1903-1907/)).
- **Slides 09–17 — François Delsarte *Attitudes of the Eyeball* (1886):** All 9 engraved eye expressions from Genevieve Stebbins's *Delsarte System of Expression*, centered across the round equator with a crimson `3 × 3` gaze-position indicator matrix.

| Full-Size 360×360 Previews | | |
| --- | --- | --- |
| ![Flammarion](previews/round-flammarion-360x360.png) | ![Golden Bear](previews/round-golden-bear-360x360.png) | ![Normo-normal](previews/round-normo-normal-360x360.png) |

## Controls & Behavior

- **Auto-advance:** Cycles through all 17 slides every **12 seconds**.
- **Touch (`CST816S`):**
  - **Tap right** (`x ≥ 215`) or **swipe left**: Next slide.
  - **Tap left** (`x ≤ 145`) or **swipe right**: Previous slide.
  - **Tap center** (`145 < x < 215`): Pause / resume auto-advance (brief pause/play badge at top arc; discreet crimson dot at 12 o'clock while paused).
- **100% offline & quiet:** Wi-Fi, BLE, microphone, and speaker amplifier (`GPIO 15 = LOW`) remain disabled.
- **USB Serial Diagnostics (`115200` baud):** `?` prints app version, active slide, JPEG decode/blit timings, DMA transfer/error counters, touch count, and measured battery voltage (`mV`, never a fabricated percentage); `n`/`p`/` ` advance, rewind, or pause.

## Regenerating Artwork & Compiling (Without Uploading)

All 17 slides are encoded as non-progressive baseline JPEGs (`~602 KiB` total) decoded on-chip into 8 MB Octal PSRAM via Espressif's built-in `esp_jpeg_decode`, then transferred to the `ST77916` over `40 MHz` QSPI DMA in 6 strips of 60 rows.

```sh
# 1. Regenerate 360x360 JPEG header and circular bezel previews
uv run --with pillow python3 projects/waveshare-1.85c/round-gallery/tools/build_round_gallery.py \
  --project-dir projects/waveshare-1.85c/round-gallery

# 2. Compile for Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN (V2) outside Git
arduino-cli compile \
  --fqbn esp32:esp32:esp32s3:FlashSize=16M,FlashMode=dio,PSRAM=opi,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=app3M_fat9M_16MB \
  --build-path /absolute/private/build-round-gallery \
  projects/waveshare-1.85c/round-gallery/firmware/WaveshareRoundGallery
```

## Bounded App-Only Installation & Hardware Attribution

- **Preservation boundary:** Installs strictly into the existing `factory` partition at `0x10000` (`< 1.0 MB` of the `3 MB` capacity). Bootloader (`0x0`), partition table (`0x8000`), `nvs` (`0x9000`), `flash_test` (`0x310000`), and `model` (`0x394000`) remain untouched.
- **Display driver provenance:** Reuses the enrolled Waveshare `1.85C` V2 `ST77916` (`case2`) QSPI driver and initialization sequence from [Animatronic Eyes (`WaveshareEyes`)](../../animatronic-eyes/WAVESHARE.md) under Apache-2.0 (`LICENSE.vendor` / `THIRD-PARTY.md`).
