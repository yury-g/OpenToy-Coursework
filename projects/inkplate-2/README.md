# Soldered Inkplate 2 — Offline Dithered Demos

Target board: **Soldered Inkplate 2** (`ESP32-D0WD-V3`, 2.13-inch `212 × 104` tri-color black/white/red e-paper — **not** ESP32-S3). See [short source-linked device guide](DEVICE-GUIDE.md).

This project contains three 100% offline sketches built for `Inkplate_Boards:esp32:Inkplate2` (`Inkplate_Boards 8.1.0`, `InkplateLibrary 11.2.3`):

1. **`Inkplate2PrintGallery` (`0.3.0`, currently installed):** 16-slide combined historical print gallery — all **9 Delsarte 1886 eyes** plus **7 A. L. Jansson / Queen City Printing Ink Co. (1904–1906) tri-color specimen cards** — randomly shuffled via `RTC_DATA_ATTR` with no back-to-back repeats, waking every `60 s` from ESP32 deep sleep (pressing `RESET` advances immediately).
2. **`Inkplate2DelsarteEyes` (`0.2.0`, physically confirmed `2026-12-08`):** Standalone 9-eye Delsarte deep-sleep slideshow.
3. **`Inkplate2DitherDemo` (`0.1.0`, physically confirmed `2026-12-08`):** Single-refresh coastal lighthouse landscape with `OpenToy · Inkplate 2` caption, followed by indefinite deep sleep.

---

## 1. Combined Historical Print Gallery (`0.3.0` — 16 Slides)

### Augustus L. Jansson / Queen City Printing Ink Co. Specimen Cards (1903–1907, 7 Slides)

**Source artwork:** Seven commercial ink specimen prints designed by **Augustus L. Jansson** for **The Queen City Printing Ink Co.** (Cincinnati, OH, 1903–1907; **public domain**), curated in [*The Public Domain Review* — Augustus Jansson's Queen City Ink Adverts (1903–1907)](https://publicdomainreview.org/collection/augustus-janssons-queen-city-ink-adverts-1903-1907/). Mirrored source prints: [`artwork/jansson/`](artwork/jansson/).

<img src="previews/jansson-7prints-sheet.png" width="560" alt="7 A. L. Jansson Queen City Printing Ink Co. 212x104 tri-color Inkplate 2 letterpress specimen cards">

*2× nearest-neighbor preview of all 7 `212 × 104` cards decoded directly from [`firmware/Inkplate2PrintGallery/jansson_prints.h`](firmware/Inkplate2PrintGallery/jansson_prints.h) (`7 × 5,512 = 38,584` B in `PROGMEM`). Exact 1:1 native sample (`Bronze Red 605` lion):*

<img src="previews/jansson-bronze-lion-212x104.png" width="212" height="104" alt="Exact 212x104 native Bronze Red Lion Jansson specimen preview">

### Delsarte "Attitudes of the Eyeball" (1886, 9 Slides)

**Source artwork:** Chart VIII, *"Attitudes of the Eyeball"*, from Genevieve Stebbins, ***Delsarte System of Dramatic Expression*** (New York: Edgar S. Werner, 1886; **public domain**). Mirrored source plate: [`artwork/delsarte-1886-eyeball-plate.jpg`](artwork/delsarte-1886-eyeball-plate.jpg).

<img src="previews/delsarte-9eyes-sheet.png" width="640" alt="3x3 contact sheet of 9 cropped 212x104 Inkplate 2 eye frames from Chart VIII Attitudes of the Eyeball (1886)">

*Exact 1:1 native sample (`Normo-normal`):*

<img src="previews/delsarte-normo-normal-212x104.png" width="212" height="104" alt="Exact 212x104 native Normo-normal Delsarte eye preview">

### Regenerate & Build (`Inkplate2PrintGallery`)

```sh
uv run --with pillow python3 projects/inkplate-2/tools/build_delsarte_eyes.py
uv run --with pillow python3 projects/inkplate-2/tools/build_jansson_prints.py
cp projects/inkplate-2/firmware/Inkplate2DelsarteEyes/delsarte_eyes.h \
   projects/inkplate-2/firmware/Inkplate2PrintGallery/delsarte_eyes.h
uv run --with pillow python3 projects/inkplate-2/tools/check.py
python3 projects/inkplate-2/tools/build.py --sketch Inkplate2PrintGallery --build-path ../inkplate2-gallery-build
```

---

## 2. Coastal Lighthouse Single-Refresh Demo (`0.1.0`)

| Exact `212 × 104` native preview | 4× nearest-neighbor inspection view |
| --- | --- |
| <img src="previews/demo-preview-212x104.png" width="212" height="104" alt="Exact 212x104 native Inkplate 2 tri-color dithered coastal lighthouse preview"> | <img src="previews/demo-preview-212x104-4x.png" width="424" alt="4x nearest-neighbor Inkplate 2 preview showing dither pattern and OpenToy Inkplate 2 caption"> |

```sh
uv run --with pillow python3 projects/inkplate-2/tools/generate_artwork.py
uv run --with pillow python3 projects/inkplate-2/tools/convert_inkplate2.py
python3 projects/inkplate-2/tools/build.py --sketch Inkplate2DitherDemo --build-path ../inkplate2-build
```

Encoding matches `InkplateLibrary@11.2.3` (`ImageColor::draw`, default `rotation = 1`, `212 × 104`, 2-BPP MSB-first row-major, `53` bytes/row × `104` rows = `5,512` bytes/frame, `0 = WHITE`, `1 = BLACK`, `2 = RED`).

---

## Validation Status (`2026-12-08`)

| Deliverable | Stage | Status | Notes |
| --- | --- | --- | --- |
| `Inkplate2DitherDemo` `0.1.0` | Host, build, `app0` install, log, **physical display** | **Confirmed** | `355,584` B `app0`; `23,394 ms` refresh; owner confirmed on physical panel. |
| `Inkplate2DelsarteEyes` `0.2.0` | Host, build, `app0` install, 2-slide timer wakeup log, **physical display** | **Confirmed** | `401,312` B `app0`; Slide #1 (`23,379 ms`) + 60 s `DEEPSLEEP_RESET` Slide #2 (`23,380 ms`); owner confirmed on physical panel. |
| `Inkplate2PrintGallery` `0.3.0` | Host (`tools/check.py`) & target compile | **Passed** | `440,352` B `app0` (`13%` of `3 MB`), `16 × 5,512 = 88,192` B (`9` Delsarte + `7` Jansson, `jansson_sha256: 3663b7d5ca27bc9b...`). |
| `Inkplate2PrintGallery` `0.3.0` | Bounded `app0` flash & live startup log | **Passed** | `esptool verify-flash` matched `app0` (`0x10000`, `440,352` B) and untouched `0x8000`–`0x10000`. Live serial observed Slide #1 (`slide_idx=9/16`, `Jansson 1906 - shepherdess`, `23,378 ms`, `epd_deep_sleep=1`) → `timer_deep_sleep` (`60 s`). Serial handle closed cleanly. |
| `Inkplate2PrintGallery` `0.3.0` | Physical display inspection | **Pending owner confirmation** | Awaiting owner visual confirmation of the newly added Jansson specimen cards on the physical panel. |
