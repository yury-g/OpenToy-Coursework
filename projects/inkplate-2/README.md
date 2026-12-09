# Soldered Inkplate 2 — Offline Dithered Demos

Target board: **Soldered Inkplate 2** (`ESP32-D0WD-V3`, 2.13-inch `212 × 104` tri-color black/white/red e-paper — **not** ESP32-S3). See [short source-linked device guide](DEVICE-GUIDE.md).

This project contains two 100% offline, single-refresh-per-wake demos built for `Inkplate_Boards:esp32:Inkplate2` (`Inkplate_Boards 8.1.0`, `InkplateLibrary 11.2.3`):

1. **`Inkplate2DelsarteEyes` (`0.2.0`, installed):** 9 cropped eye gazes from Genevieve Stebbins' *Delsarte System of Dramatic Expression* (1886, public domain), randomly shuffled without back-to-back repeats via `RTC_DATA_ATTR`, waking from ESP32 deep sleep every `60 s` (pressing `RESET` advances immediately).
2. **`Inkplate2DitherDemo` (`0.1.0`, physically confirmed `2026-12-08`):** Single-refresh coastal lighthouse landscape with serpentine Floyd-Steinberg dithering, red rising sun/lantern accents, and `OpenToy · Inkplate 2` footer caption, followed by indefinite deep sleep.

---

## 1. Delsarte "Attitudes of the Eyeball" — 9-Eye Deep-Sleep Slideshow (`0.2.0`)

**Source artwork:** Chart VIII, *"Attitudes of the Eyeball"*, from Genevieve Stebbins, ***Delsarte System of Dramatic Expression*** (New York: Edgar S. Werner, 1886), based on François Delsarte's system of expression (**public domain**; archived in *The Public Domain Review*'s Public Domain Image Archive and Wikimedia Commons). Mirrored source plate: [`artwork/delsarte-1886-eyeball-plate.jpg`](artwork/delsarte-1886-eyeball-plate.jpg).

### Previews (decoded directly from embedded 2-BPP firmware bytes)

<img src="previews/delsarte-9eyes-sheet.png" width="640" alt="3x3 contact sheet of 9 cropped 212x104 Inkplate 2 eye frames from Chart VIII Attitudes of the Eyeball (1886)">

*3×3 contact sheet (`2×` nearest-neighbor) of all 9 cropped `212 × 104` frames decoded from [`firmware/Inkplate2DelsarteEyes/delsarte_eyes.h`](firmware/Inkplate2DelsarteEyes/delsarte_eyes.h) (`9 × 5,512 = 49,608` bytes in `PROGMEM`), not camera footage. Exact 1:1 native sample (`Normo-normal`):*

<img src="previews/delsarte-normo-normal-212x104.png" width="212" height="104" alt="Exact 212x104 native Normo-normal Delsarte eye preview">

- **Unified crop & dithering:** All 9 eyes are auto-cropped from the 3×3 plate at a unified `1.577×` scale so the eye stays consistent in size across gaze changes, normalized to crisp white paper with serpentine Floyd-Steinberg dithering for iris/lid engraving shading, plus the Delsarte label (`Excentro-excentric` … `Concentro-concentric`) and a 3×3 red-dot active gaze indicator in the lower-right corner.
- **Efficient e-paper deep-sleep cycle:** Each wakeup draws one eye via `display.image.draw(...)` and completes one full tri-color refresh (`display.display()`, ~23.4 s, which puts the EPD panel into deep sleep), then enters ESP32 timer deep sleep for `60 s`. An `RTC_DATA_ATTR` Fisher-Yates shuffle bag seeded with ESP32 hardware SAR ADC entropy (`bootloader_random_enable()` + `esp_random()`, offline with Wi-Fi/BT off) visits all 9 gazes before reshuffling and prevents back-to-back repeats across bag boundaries. Pressing `RESET` advances immediately.

### Regenerate & Build (`Inkplate2DelsarteEyes`)

```sh
uv run --with pillow python3 projects/inkplate-2/tools/build_delsarte_eyes.py
uv run --with pillow python3 projects/inkplate-2/tools/check.py
python3 projects/inkplate-2/tools/build.py --sketch Inkplate2DelsarteEyes --build-path ../inkplate2-eyes-build
```

---

## 2. Coastal Lighthouse Single-Refresh Demo (`0.1.0`)

| Exact `212 × 104` native preview | 4× nearest-neighbor inspection view |
| --- | --- |
| <img src="previews/demo-preview-212x104.png" width="212" height="104" alt="Exact 212x104 native Inkplate 2 tri-color dithered coastal lighthouse preview"> | <img src="previews/demo-preview-212x104-4x.png" width="424" alt="4x nearest-neighbor Inkplate 2 preview showing dither pattern and OpenToy Inkplate 2 caption"> |

*Generated deterministically from [`artwork/coastal-lighthouse-source.png`](artwork/coastal-lighthouse-source.png) and decoded directly back from [`firmware/Inkplate2DitherDemo/demo_image.h`](firmware/Inkplate2DitherDemo/demo_image.h). Physically confirmed on the Inkplate 2 panel on `2026-12-08`.*

### Regenerate & Build (`Inkplate2DitherDemo`)

```sh
uv run --with pillow python3 projects/inkplate-2/tools/generate_artwork.py
uv run --with pillow python3 projects/inkplate-2/tools/convert_inkplate2.py
uv run --with pillow python3 projects/inkplate-2/tools/check.py
python3 projects/inkplate-2/tools/build.py --sketch Inkplate2DitherDemo --build-path ../inkplate2-build
```

### Converting your own `212 × 104` image

```sh
uv run --with pillow python3 projects/inkplate-2/tools/convert_inkplate2.py \
  --input path/to/your-212x104.png \
  --header projects/inkplate-2/firmware/Inkplate2DitherDemo/demo_image.h \
  --preview projects/inkplate-2/previews/demo-preview-212x104.png
```

Encoding matches `InkplateLibrary@11.2.3` (`src/graphics/ImageColor/ImageColor.cpp` and `src/boards/Inkplate2/pins.h`): default `rotation = 1` (`212 × 104`), 2 BPP MSB-first row-major (`53` bytes/row × `104` rows = `5,512` bytes), color codes `0 = INKPLATE2_WHITE`, `1 = INKPLATE2_BLACK`, `2 = INKPLATE2_RED`.

---

## Validation Status (`2026-12-08`)

| Deliverable | Stage | Status | Notes |
| --- | --- | --- | --- |
| `Inkplate2DitherDemo` `0.1.0` | Host, compile, `app0` install, startup log, **physical display** | **Confirmed** | `355,584` B `app0`; `23,394 ms` refresh; owner physically confirmed image on Inkplate 2 (`2026-12-08`). |
| `Inkplate2DelsarteEyes` `0.2.0` | Host (`tools/check.py`) & target compile | **Passed** | `401,312` B `app0` (`12%` of `3 MB`), `9 × 5,512 = 49,608` B 2-BPP pack (`sha256: 064e9f5692d17d16...`). |
| `Inkplate2DelsarteEyes` `0.2.0` | Bounded `app0` flash & live 2-slide timer wakeup check | **Passed** | `esptool verify-flash` matched `app0` (`0x10000`, `401,312` B) and untouched `0x8000`–`0x10000`. Live serial observed Slide #1 (`cold_or_reset`, `eye_idx=8` `Concentro-concentric`, `23,379 ms`, `epd_deep_sleep=1`) and automatic 60 s timer wakeup Slide #2 (`DEEPSLEEP_RESET`, `wakeup=timer`, `slide_num=2`, `eye_idx=6` `Excentro-concentric`, `23,380 ms`). Serial handle closed cleanly. |
| `Inkplate2DelsarteEyes` `0.2.0` | Physical display inspection | **Confirmed** | Owner visually confirmed the cropped eyes, engraving detail, labels, and red-dot gaze indicator on the physical Inkplate 2 (`2026-12-08`). |
