#!/usr/bin/env python3
"""Host verification checks for projects/inkplate-2.

Verifies:
1. Original artwork exists and is 212x104 RGB.
2. Embedded C header demo_image.h matches InkplateLibrary 2-BPP MSB-first encoding
   (212x104, 53 bytes/row, 5512 bytes, only valid color codes 0/1/2).
3. Exact 212x104 preview PNG matches the byte-decoded C header pixel-for-pixel.
4. Pixel statistics confirm tonal black/white dithering plus a small red accent.
5. Firmware sketch stays strictly offline (no Wi-Fi/HTTP/cloud includes or secrets)
   and targets ARDUINO_INKPLATE2 with a single display.display() + deep sleep.
"""
from __future__ import annotations

import hashlib
import re
import sys
from pathlib import Path

from convert_inkplate2 import (
    INKPLATE2_BLACK,
    INKPLATE2_RED,
    INKPLATE2_WHITE,
    PALETTE_RGB,
    TARGET_H,
    TARGET_W,
    unpack_2bpp,
)
from PIL import Image

PROJ = Path(__file__).resolve().parents[1]
SOURCE_PNG = PROJ / "artwork" / "coastal-lighthouse-source.png"
HEADER_H = PROJ / "firmware" / "Inkplate2DitherDemo" / "demo_image.h"
SKETCH_INO = PROJ / "firmware" / "Inkplate2DitherDemo" / "Inkplate2DitherDemo.ino"
PREVIEW_PNG = PROJ / "previews" / "demo-preview-212x104.png"
EYES_HEADER_H = PROJ / "firmware" / "Inkplate2DelsarteEyes" / "delsarte_eyes.h"
EYES_SKETCH_INO = PROJ / "firmware" / "Inkplate2DelsarteEyes" / "Inkplate2DelsarteEyes.ino"
EYES_SAMPLE_PNG = PROJ / "previews" / "delsarte-normo-normal-212x104.png"
JANSSON_HEADER_H = PROJ / "firmware" / "Inkplate2PrintGallery" / "jansson_prints.h"
GALLERY_SKETCH_INO = PROJ / "firmware" / "Inkplate2PrintGallery" / "Inkplate2PrintGallery.ino"
JANSSON_SAMPLE_PNG = PROJ / "previews" / "jansson-bronze-lion-212x104.png"


def parse_header_bytes(path: Path) -> tuple[bytes, str]:
    text = path.read_text(encoding="utf-8")
    m_arr = re.search(r"const uint8_t demo_image\[(\d+)\]\s+PROGMEM\s*=\s*\{(.*?)\};", text, re.S)
    if not m_arr:
        raise AssertionError(f"Could not find demo_image PROGMEM array in {path}")
    declared_len = int(m_arr.group(1))
    hex_vals = re.findall(r"0x([0-9A-Fa-f]{2})", m_arr.group(2))
    data = bytes(int(h, 16) for h in hex_vals)
    if len(data) != declared_len:
        raise AssertionError(f"Declared length {declared_len} != parsed bytes {len(data)}")
    m_sha = re.search(r'demo_image_sha256\[\]\s*=\s*"([0-9a-f]{64})"', text)
    if not m_sha:
        raise AssertionError("Missing demo_image_sha256 in header")
    actual_sha = hashlib.sha256(data).hexdigest()
    if actual_sha != m_sha.group(1):
        raise AssertionError(f"Header SHA-256 mismatch: {actual_sha} != {m_sha.group(1)}")
    return data, actual_sha


def main() -> int:
    # 1. Check original source artwork
    src = Image.open(SOURCE_PNG)
    assert src.size == (TARGET_W, TARGET_H), f"Source artwork size {src.size} != {(TARGET_W, TARGET_H)}"

    # 2. Parse and validate 2-BPP header
    packed, sha = parse_header_bytes(HEADER_H)
    assert len(packed) == 5512, f"Expected 5512 packed bytes, got {len(packed)}"
    grid = unpack_2bpp(packed, TARGET_W, TARGET_H)

    # 3. Verify exact 212x104 preview matches header pixel-for-pixel
    prev = Image.open(PREVIEW_PNG).convert("RGB")
    assert prev.size == (TARGET_W, TARGET_H), f"Preview size {prev.size} != {(TARGET_W, TARGET_H)}"
    px = prev.load()
    counts = {INKPLATE2_WHITE: 0, INKPLATE2_BLACK: 0, INKPLATE2_RED: 0}
    for y in range(TARGET_H):
        for x in range(TARGET_W):
            code = grid[y][x]
            counts[code] += 1
            if px[x, y] != PALETTE_RGB[code]:
                raise AssertionError(f"Preview mismatch at ({x},{y}): {px[x, y]} != {PALETTE_RGB[code]}")

    total = TARGET_W * TARGET_H
    red_pct = counts[INKPLATE2_RED] * 100.0 / total
    black_pct = counts[INKPLATE2_BLACK] * 100.0 / total
    white_pct = counts[INKPLATE2_WHITE] * 100.0 / total
    assert 0.3 <= red_pct <= 8.0, f"Unexpected red accent coverage: {red_pct:.2f}%"
    assert 15.0 <= black_pct <= 65.0, f"Unexpected black coverage: {black_pct:.2f}%"

    # Verify dithering tonal transitions exist in artwork area (y < 92)
    transitions = 0
    for y in range(92):
        for x in range(1, TARGET_W):
            if grid[y][x] != grid[y][x - 1]:
                transitions += 1
    assert transitions > 2500, f"Expected rich dithering transitions (>2500), got {transitions}"

    # 4. Verify offline firmware constraints
    ino = SKETCH_INO.read_text(encoding="utf-8")
    ino_no_comments = re.sub(r"/\*.*?\*/", "", ino, flags=re.S)
    ino_no_comments = re.sub(r"//.*", "", ino_no_comments)
    assert "ARDUINO_INKPLATE2" in ino_no_comments, "Missing ARDUINO_INKPLATE2 board guard"
    assert "display.image.draw(" in ino_no_comments, "Sketch should use official display.image.draw()"
    assert ino_no_comments.count("display.display()") == 1, "Sketch must perform a single display.display() refresh"
    assert "esp_deep_sleep_start()" in ino_no_comments, "Sketch must enter deep sleep after refresh"
    forbidden = ["WiFi.h", "WiFiClient", "HTTPClient", "http://", "https://", "SSID", "PASSWORD", "esp_sleep_enable_timer_wakeup"]
    for tok in forbidden:
        assert tok not in ino_no_comments, f"Forbidden network/periodic-refresh token found in sketch: {tok}"

    print(
        f"PASS [Lighthouse]: 212x104 2-BPP header ({len(packed)}B, sha256={sha[:16]}...), "
        f"preview bit-exact, W={white_pct:.1f}% B={black_pct:.1f}% R={red_pct:.1f}%, "
        f"dither_transitions={transitions}, offline sketch checks OK"
    )

    # 5. Validate 9-frame Delsarte Eyes slideshow pack
    if EYES_HEADER_H.is_file():
        etext = EYES_HEADER_H.read_text(encoding="utf-8")
        m_sha = re.search(r'DELSARTE_EYES_SHA256\[\]\s*=\s*"([0-9a-f]{64})"', etext)
        assert m_sha, "Missing DELSARTE_EYES_SHA256"
        hex_vals = re.findall(r"0x([0-9A-Fa-f]{2})", etext.split("DELSARTE_EYES[", 1)[1])
        all_bytes = bytes(int(h, 16) for h in hex_vals)
        assert len(all_bytes) == 9 * 5512, f"Expected 49608 bytes for 9 eyes, got {len(all_bytes)}"
        assert hashlib.sha256(all_bytes).hexdigest() == m_sha.group(1), "Delsarte combined SHA-256 mismatch"
        for i in range(9):
            fgrid = unpack_2bpp(all_bytes[i * 5512 : (i + 1) * 5512], TARGET_W, TARGET_H)
            red_px = sum(1 for row in fgrid for c in row if c == INKPLATE2_RED)
            assert red_px == 9, f"Expected 3x3=9 red indicator pixels on eye {i}, got {red_px}"
        # Verify exact sample preview matches eye index 4 (Normo-normal)
        normo = unpack_2bpp(all_bytes[4 * 5512 : 5 * 5512], TARGET_W, TARGET_H)
        sprev = Image.open(EYES_SAMPLE_PNG).convert("RGB")
        assert sprev.size == (TARGET_W, TARGET_H)
        spx = sprev.load()
        for y in range(TARGET_H):
            for x in range(TARGET_W):
                assert spx[x, y] == PALETTE_RGB[normo[y][x]], f"Delsarte sample mismatch at ({x},{y})"
        eino = EYES_SKETCH_INO.read_text(encoding="utf-8")
        eino_nc = re.sub(r"//.*", "", re.sub(r"/\*.*?\*/", "", eino, flags=re.S))
        assert "ARDUINO_INKPLATE2" in eino_nc
        assert "RTC_DATA_ATTR" in eino_nc
        assert eino_nc.count("display.display()") == 1
        assert "esp_deep_sleep_start()" in eino_nc
        for tok in ("WiFi.h", "WiFiClient", "HTTPClient", "http://", "https://", "SSID", "PASSWORD"):
            assert tok not in eino_nc, f"Forbidden network token in Delsarte sketch: {tok}"
        print(
            f"PASS [DelsarteEyes]: 9x212x104 2-BPP pack ({len(all_bytes)}B, sha256={m_sha.group(1)[:16]}...), "
            "Normo-normal preview bit-exact, 9/9 red gaze dots OK, offline RTC deep-sleep checks OK"
        )

    # 6. Validate 7-frame Jansson prints pack & 16-slide PrintGallery sketch
    if JANSSON_HEADER_H.is_file():
        jtext = JANSSON_HEADER_H.read_text(encoding="utf-8")
        jm_sha = re.search(r'JANSSON_PRINTS_SHA256\[\]\s*=\s*"([0-9a-f]{64})"', jtext)
        assert jm_sha, "Missing JANSSON_PRINTS_SHA256"
        jhex = re.findall(r"0x([0-9A-Fa-f]{2})", jtext.split("JANSSON_PRINTS[", 1)[1])
        jbytes = bytes(int(h, 16) for h in jhex)
        assert len(jbytes) == 7 * 5512, f"Expected 38584 bytes for 7 Jansson prints, got {len(jbytes)}"
        assert hashlib.sha256(jbytes).hexdigest() == jm_sha.group(1), "Jansson combined SHA-256 mismatch"
        for i in range(7):
            jgrid = unpack_2bpp(jbytes[i * 5512 : (i + 1) * 5512], TARGET_W, TARGET_H)
            jred = sum(1 for row in jgrid for c in row if c == INKPLATE2_RED)
            assert jred > 500, f"Expected substantial red accent pixels on Jansson print {i}, got {jred}"
        lion = unpack_2bpp(jbytes[4 * 5512 : 5 * 5512], TARGET_W, TARGET_H)
        jprev = Image.open(JANSSON_SAMPLE_PNG).convert("RGB")
        assert jprev.size == (TARGET_W, TARGET_H)
        jpx = jprev.load()
        for y in range(TARGET_H):
            for x in range(TARGET_W):
                assert jpx[x, y] == PALETTE_RGB[lion[y][x]], f"Jansson lion sample mismatch at ({x},{y})"
        gino = GALLERY_SKETCH_INO.read_text(encoding="utf-8")
        gino_nc = re.sub(r"//.*", "", re.sub(r"/\*.*?\*/", "", gino, flags=re.S))
        assert "ARDUINO_INKPLATE2" in gino_nc
        assert "RTC_DATA_ATTR" in gino_nc
        assert gino_nc.count("display.display()") == 1
        assert "esp_deep_sleep_start()" in gino_nc
        for tok in ("WiFi.h", "WiFiClient", "HTTPClient", "http://", "https://", "SSID", "PASSWORD"):
            assert tok not in gino_nc, f"Forbidden network token in PrintGallery sketch: {tok}"
        print(
            f"PASS [PrintGallery]: 7x212x104 Jansson pack ({len(jbytes)}B, sha256={jm_sha.group(1)[:16]}...) "
            "+ 9 Delsarte eyes = 16 slides, Bronze Lion preview bit-exact, offline RTC deep-sleep checks OK"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
