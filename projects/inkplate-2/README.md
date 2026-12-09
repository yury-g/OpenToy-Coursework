# Soldered Inkplate 2 — Offline Dithered Image Demo

**`0.1.0` · `2026-12-08` · Native `212 × 104` offline black/white/red dithered coastal landscape demo for Soldered Inkplate 2.**

Target board: **Soldered Inkplate 2** (`ESP32-D0WD-V3`, 2.13-inch `212 × 104` tri-color e-paper — **not** ESP32-S3). See [short source-linked device guide](DEVICE-GUIDE.md).

## Preview (decoded from embedded 2-BPP firmware bytes)

| Exact `212 × 104` native preview | 4× nearest-neighbor inspection view |
| --- | --- |
| <img src="previews/demo-preview-212x104.png" width="212" height="104" alt="Exact 212x104 native Inkplate 2 tri-color dithered coastal lighthouse preview"> | <img src="previews/demo-preview-212x104-4x.png" width="424" alt="4x nearest-neighbor Inkplate 2 preview showing dither pattern and OpenToy Inkplate 2 caption"> |

*Generated deterministically from [`artwork/coastal-lighthouse-source.png`](artwork/coastal-lighthouse-source.png) and decoded directly back from [`firmware/Inkplate2DitherDemo/demo_image.h`](firmware/Inkplate2DitherDemo/demo_image.h), not a photograph of the physical e-paper screen.*

- **Illustration:** Original coastal lighthouse, rocky promontory, pine grove, layered mountain ridges, sailboat, clouds, rising red sun, lighthouse lantern glint, and crisp `OpenToy · Inkplate 2` footer caption.
- **Tonal detail & palette (`22,048` px):** Serpentine Floyd-Steinberg black-and-white dithering (`10,422` horizontal transitions in the illustration region); `62.9%` white (`0`), `35.7%` black (`1`), `1.4%` red (`2`).
- **Offline single-refresh behavior:** Zero Wi-Fi, Bluetooth, downloads, or credentials. On startup, the sketch calls `display.begin()`, renders `demo_image` via `display.image.draw(demo_image, 0, 0, 212, 104)` in default landscape orientation (`rotation = 1`), runs one manufacturer-supported full refresh (`display.display()`, which puts the e-paper panel into deep sleep on completion), logs startup status over `115200` baud serial, and enters ESP32 deep sleep (`esp_deep_sleep_start()`, no wakeup timer) so the image stays on screen without periodic refreshes.

## Reproducible Artwork & Image Conversion

Requirements: Python 3 with Pillow (`uv run --with pillow ...` or a local venv with `pillow`).

```sh
# 1. Regenerate the original 212x104 RGB artwork
uv run --with pillow python3 projects/inkplate-2/tools/generate_artwork.py

# 2. Convert to InkplateLibrary 2-BPP MSB-first C header + exact 212x104 preview
uv run --with pillow python3 projects/inkplate-2/tools/convert_inkplate2.py

# 3. Verify bit-exact round-trip decoding, palette distribution, and offline sketch rules
uv run --with pillow python3 projects/inkplate-2/tools/check.py
```

### Converting your own `212 × 104` image

```sh
uv run --with pillow python3 projects/inkplate-2/tools/convert_inkplate2.py \
  --input path/to/your-212x104.png \
  --header projects/inkplate-2/firmware/Inkplate2DitherDemo/demo_image.h \
  --preview projects/inkplate-2/previews/demo-preview-212x104.png
```

Encoding matches `InkplateLibrary@11.2.3` (`src/graphics/ImageColor/ImageColor.cpp` and `src/boards/Inkplate2/pins.h`):

- **Orientation:** Default `rotation = 1` (`width = 212`, `height = 104`).
- **Packing:** 2 bits per pixel, 4 pixels per byte, MSB-first, row-major (`53` bytes/row × `104` rows = `5,512` bytes).
- **Color codes:** `0` (`0b00`) = `INKPLATE2_WHITE`, `1` (`0b01`) = `INKPLATE2_BLACK`, `2` (`0b10`) = `INKPLATE2_RED`.

## Build & Verification

`tools/build.py` compiles externally outside the Git repository and **never flashes**.

```sh
python3 projects/inkplate-2/tools/build.py --build-path ../inkplate2-build
```

- **Target FQBN:** `Inkplate_Boards:esp32:Inkplate2:PartitionScheme=huge_app`
- **Board package / library:** `Inkplate_Boards:esp32` `8.1.0`, `InkplateLibrary` `11.2.3`
- **Compiled `app0` binary (`0.1.0`):** `355,584` bytes (`11%` of `3,145,728`-byte `app0` slot; `41,300` bytes static RAM, `12%`).

## Validation Status (`2026-12-08`)

| Stage | Status | Evidence |
| --- | --- | --- |
| Host artwork & encoding checks | **Passed** | `tools/check.py` verified `5,512`-byte 2-BPP header (`sha256: 5b1588827a5ce512...`), bit-exact `212 × 104` preview match, and offline-only sketch checks. |
| Target compilation | **Passed** | `arduino-cli compile` for `Inkplate_Boards:esp32:Inkplate2:PartitionScheme=huge_app` succeeded (`355,584` B). |
| Backup & bounded `app0` install | **Passed** | Full 4 MB original flash backed up privately outside Git and verified via `esptool verify-flash`. Existing `0x8000` partition table matched `huge_app.csv` byte-for-byte (`3,072` B). Only `app0` (`0x10000`) was written and verified (`esptool verify-flash`); `0x8000..0x10000` (partitions, NVS, otadata) verified unchanged. |
| Live startup serial log | **Passed** | Booted `ESP32-D0WD-V3` (`4 MB` flash, `4 MB` PSRAM), `rotation=1`, `212×104`, `fb_ok=1`, `image.draw ok=1`, `display.display()` completed in `23,394 ms` (`epd_deep_sleep=1`), entered `idle_deep_sleep`. Serial handle closed cleanly. |
| Physical e-paper display inspection | **Pending owner confirmation** | USB flash verification and `BUSY`-timed full refresh completed, but visual appearance, orientation, contrast, red accent alignment, and caption legibility on the physical panel require owner confirmation. |
