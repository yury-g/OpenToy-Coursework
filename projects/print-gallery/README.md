# Print Gallery (`GALLERY`)

Offline 17-slide art slideshow app for OpenToy displays. Composes public-domain 19th- and early 20th-century prints natively for each target screen shape, resolution, and color palette.

[All OpenToy projects](../README.md) · [Waveshare 1.85C BOX track](../waveshare-1.85c/README.md) · [Artwork sources & provenance](artwork/SOURCES.md) · [App manifest](app-manifest.json)

![Waveshare 1.85C 17-slide circular bezel preview](previews/round-17slides-sheet.png)

*Source-rendered circular bezel preview (`360 × 360`), not a hardware photograph.*

## Artwork collection (17 slides)

1. **Flammarion Engraving (1888)** — 1 slide ([Public Domain Review](https://publicdomainreview.org/collection/flammarion-engraving/)).
2. **Augustus L. Jansson / Queen City Printing Ink Co. (1903–1907)** — 7 color ink specimen prints: *Shepherdess*, *Bison Rider*, *Golden Bear*, *Giraffe*, *Bronze Lion*, *Red Hat*, *Basketball* ([Public Domain Review](https://publicdomainreview.org/collection/augustus-janssons-queen-city-ink-adverts-1903-1907/)).
3. **François Delsarte — *Attitudes of the Eyeball* (1886)** — 9 cropped eye plates from Genevieve Stebbins's *Delsarte System of Expression*.

See [artwork/SOURCES.md](artwork/SOURCES.md) for file paths, dates, and rights.

## Device targets

| Target | Display & encoding | Slides | Controls & integration | Status |
| --- | --- | --- | --- | --- |
| **CrowPanel ESP32-P4 (`crowpanel-weather-gallery`)** | `1024 × 600` MIPI-DSI IPS + GT911 touch, baseline JPEG in PSRAM (`991 KiB`) | 17 | Two-tab OpenToy app (`0.7.0`, installed in `ota_1` with prior `0.5.4` preserved untouched in `ota_0`): unified single-panel **Weather & Climate** (current conditions, clothing advice, 3-day forecast, next 6 hours, 24 h outdoor temp/humidity trends — no indoor air sensors or cameras) + full-screen **Print Gallery** (`12 s` auto-advance, `<`/`>`/swipe, `Pause`, `Hide`). Source in [`targets/crowpanel-p4/`](targets/crowpanel-p4/). | Built, installed (`0.7.0` in `ota_1`) & boot-verified over serial; physical screen & touch confirmation pending. |
| **Waveshare 1.85C BOX (V2)** | `360 × 360` round IPS (`ST77916` QSPI), baseline JPEG in PSRAM (`602 KiB`) | 17 | Hosted alongside **Animatronic Eyes 1** in the Waveshare Common Menu (`1.2.0`, `Menu → Apps`). Auto-advances every `12 s`; tap left/right or swipe horizontally to browse; tap center to pause/resume. Uses OpenToy v1.1 curved haloed status bar and session-only Performance mode (`0.8 s` top-center hold restores Menu). | Built, host-tested, bounded app-only install & live USB checks passed; physical tap/optical review pending. |
| **Seeed Studio reTerminal E1002** | `800 × 480` 6-color Spectra 6 e-paper (`ED2208`), zlib-compressed | 17 | `60 s` deep-sleep auto-advance + top buttons (`GPIO 3/4/5`). Source in [`targets/reterminal-e1002/`](targets/reterminal-e1002/) and branch `feature/reterminal-e1002-gallery`. | Built & installed (`0.1.0`); physical review tracked on branch. |
| **Arduino Nesso N1 + Modulino Knob** | `240 × 135` RGB565 TFT + I2C rotary knob (`0x3A`) | 16 | Turn knob to scroll through prints; press to advance. Source in [`targets/nesso-n1/`](targets/nesso-n1/) and branch `feature/nesso-knob-gallery`. | Built, installed (`0.1.0`) & owner-confirmed. |
| **Soldered Inkplate 2** | `212 × 104` black/white/red e-paper | 16 | `60 s` deep-sleep slideshow. Source in [`targets/inkplate-2/`](targets/inkplate-2/) and branch `feature/inkplate2-dither-demo`. | Built, installed (`0.3.0`) & owner-confirmed. |

## Round-screen composition (`Waveshare 1.85C`)

- **Ink-pixel circle-fitting:** Each Jansson illustration's non-background ink pixels are enclosed in a tight circle so hats, feet, and edges stay inside the `360 × 360` circular bezel with no corner clipping.
- **Seamless archival matting:** Warm paper cream fills the circular disk edge-to-edge with color-matched double medallion rings.
- **Equatorial eye plates:** Each Delsarte eye sits across the widest horizontal chord with a crimson `3 × 3` gaze indicator matrix.
- **Status-bar legibility:** In normal mode, the OpenToy curved status bar (`GALLERY V1.2.0 2026-12-09`) draws with a 1-pixel dark contrast halo after the artwork; Performance mode hides both the curved status bar and the Menu button.

| Full-Size 360×360 Previews | | |
| --- | --- | --- |
| ![Flammarion](previews/round-flammarion-360x360.png) | ![Golden Bear](previews/round-golden-bear-360x360.png) | ![Normo-normal](previews/round-normo-normal-360x360.png) |

## Regenerate artwork & build Waveshare 1.85C (`1.2.0`)

```sh
# 1. Regenerate 360x360 JPEG header + circular previews from canonical artwork/
uv run --with pillow python3 projects/print-gallery/tools/build_round_gallery.py \
  --project-dir projects/print-gallery

# 2. Run portable host checks (Eyes 1 + Print Gallery Common Menu + safe bounds)
python3 projects/animatronic-eyes/tools/check.py

# 3. Compile Waveshare 1.85C V2 2-app firmware (outside Git; does not upload)
python3 projects/animatronic-eyes/tools/build_waveshare.py \
  --build-path /absolute/private/waveshare-build --revision 1.2.0
```

Wi-Fi, Bluetooth, microphone input, and Print Gallery speaker output remain disabled. Private backups, binaries, and recovery records stay outside Git.
