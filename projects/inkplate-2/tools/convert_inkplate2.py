#!/usr/bin/env python3
"""Convert a 212x104 RGB image into an Inkplate 2 2-BPP C header and exact preview.

Matches Soldered InkplateLibrary (11.2.3) ImageColor::draw() and Inkplate2Driver:
- Default rotation 1 (landscape): width = 212, height = 104
- Packing: 2 bits per pixel, 4 pixels per byte, MSB first, row-major
  bytesPerRow = ceil(212 / 4) = 53, total bytes = 53 * 104 = 5512
- Color codes (Inkplate2 pins.h):
    0 (0b00) = INKPLATE2_WHITE (0xFFFFFF)
    1 (0b01) = INKPLATE2_BLACK (0x000000)
    2 (0b10) = INKPLATE2_RED   (0xFF0000)

Dithering:
- Red accent pixels (high R with low G and B) are classified directly as INKPLATE2_RED
  so error diffusion never introduces black speckles into crisp red accents.
- Non-red pixels in the artwork region (and any non-pure B/W pixels) are converted using
  serpentine Floyd-Steinberg error diffusion in grayscale luminance so black-and-white
  tonal gradients remain smooth and detailed.
- The preview PNG is decoded directly back from the generated 2-BPP byte array to
  guarantee bit-for-bit fidelity with what Inkplate2Driver renders on hardware.
"""
from __future__ import annotations

import argparse
import hashlib
import math
from pathlib import Path
from PIL import Image

TARGET_W = 212
TARGET_H = 104

INKPLATE2_WHITE = 0
INKPLATE2_BLACK = 1
INKPLATE2_RED = 2

PALETTE_RGB = {
    INKPLATE2_WHITE: (255, 255, 255),
    INKPLATE2_BLACK: (0, 0, 0),
    INKPLATE2_RED: (212, 34, 34),  # Realistic e-paper red pigment for preview
}


def is_red_accent(r: int, g: int, b: int) -> bool:
    """Detect intentional red accent pixels (red channel strongly dominant)."""
    return r >= 160 and (r - max(g, b)) >= 80


def quantize_inkplate2(img: Image.Image) -> list[list[int]]:
    """Quantize a 212x104 RGB image to {0: WHITE, 1: BLACK, 2: RED} with serpentine Floyd-Steinberg."""
    if img.size != (TARGET_W, TARGET_H):
        raise ValueError(f"Expected {TARGET_W}x{TARGET_H} image, got {img.size[0]}x{img.size[1]}")

    rgb = img.convert("RGB")
    src = rgb.load()

    red_mask = [[False] * TARGET_W for _ in range(TARGET_H)]
    lum = [[0.0] * TARGET_W for _ in range(TARGET_H)]

    for y in range(TARGET_H):
        for x in range(TARGET_W):
            r, g, b = src[x, y]
            if is_red_accent(r, g, b):
                red_mask[y][x] = True
                lum[y][x] = 255.0
            else:
                lum[y][x] = 0.299 * r + 0.587 * g + 0.114 * b

    out = [[INKPLATE2_WHITE] * TARGET_W for _ in range(TARGET_H)]

    # Serpentine Floyd-Steinberg error diffusion on non-red pixels
    for y in range(TARGET_H):
        xs = range(TARGET_W) if (y % 2 == 0) else range(TARGET_W - 1, -1, -1)
        direction = 1 if (y % 2 == 0) else -1
        for x in xs:
            if red_mask[y][x]:
                out[y][x] = INKPLATE2_RED
                continue

            old_val = lum[y][x]
            if old_val < 128.0:
                out[y][x] = INKPLATE2_BLACK
                new_val = 0.0
            else:
                out[y][x] = INKPLATE2_WHITE
                new_val = 255.0

            err = old_val - new_val
            if err == 0.0:
                continue

            # Do not diffuse error into red pixels or across the caption separator line (y == 92)
            neighbors = [
                (x + direction, y, 7.0 / 16.0),
                (x - direction, y + 1, 3.0 / 16.0),
                (x, y + 1, 5.0 / 16.0),
                (x + direction, y + 1, 1.0 / 16.0),
            ]
            for nx, ny, weight in neighbors:
                if 0 <= nx < TARGET_W and 0 <= ny < TARGET_H:
                    if not red_mask[ny][nx] and not (y <= 92 and ny > 92):
                        # Keep pure white caption background (y >= 93) crisp and free of dither bleed
                        if ny >= 93 and lum[ny][nx] in (0.0, 255.0):
                            continue
                        lum[ny][nx] = max(0.0, min(255.0, lum[ny][nx] + err * weight))

    return out


def pack_2bpp(grid: list[list[int]]) -> bytes:
    """Pack 212x104 color codes into InkplateLibrary ImageColor::draw 2-BPP MSB-first bytes."""
    bytes_per_row = math.ceil(TARGET_W / 4)
    buf = bytearray(bytes_per_row * TARGET_H)
    for y in range(TARGET_H):
        for j in range(bytes_per_row):
            b = 0
            for k in range(4):
                x = 4 * j + k
                code = grid[y][x] if x < TARGET_W else INKPLATE2_WHITE
                if code not in (0, 1, 2):
                    raise ValueError(f"Invalid Inkplate 2 color code {code} at ({x},{y})")
                b |= (code & 0x03) << (6 - 2 * k)
            buf[y * bytes_per_row + j] = b
    return bytes(buf)


def unpack_2bpp(data: bytes, w: int = TARGET_W, h: int = TARGET_H) -> list[list[int]]:
    """Decode InkplateLibrary ImageColor::draw 2-BPP bytes back into a 2D color grid."""
    bytes_per_row = math.ceil(w / 4)
    if len(data) != bytes_per_row * h:
        raise ValueError(f"Expected {bytes_per_row * h} bytes, got {len(data)}")
    grid = [[INKPLATE2_WHITE] * w for _ in range(h)]
    for i in range(h):
        for j in range(bytes_per_row):
            byte_val = data[bytes_per_row * i + j]
            pixels = [
                (byte_val & 0xC0) >> 6,
                (byte_val & 0x30) >> 4,
                (byte_val & 0x0C) >> 2,
                (byte_val & 0x03),
            ]
            for k, code in enumerate(pixels):
                x = 4 * j + k
                if x < w:
                    if code not in (0, 1, 2):
                        raise ValueError(f"Invalid decoded color code {code} at ({x},{i})")
                    grid[i][x] = code
    return grid


def render_preview(grid: list[list[int]]) -> Image.Image:
    img = Image.new("RGB", (TARGET_W, TARGET_H))
    px = img.load()
    for y in range(TARGET_H):
        for x in range(TARGET_W):
            px[x, y] = PALETTE_RGB[grid[y][x]]
    return img


def write_header(path: Path, data: bytes, symbol: str = "demo_image") -> None:
    bytes_per_row = math.ceil(TARGET_W / 4)
    sha256 = hashlib.sha256(data).hexdigest()
    lines = [
        "#pragma once",
        "// Generated by projects/inkplate-2/tools/convert_inkplate2.py",
        f"// Format: InkplateLibrary 2-BPP MSB-first (0=WHITE, 1=BLACK, 2=RED)",
        f"// Size: {TARGET_W}x{TARGET_H} px, bytesPerRow: {bytes_per_row}, total bytes: {len(data)}",
        f"// SHA-256 (packed 2-BPP bytes): {sha256}",
        "#include <stdint.h>",
        "#include <pgmspace.h>",
        "",
        f"static constexpr int16_t {symbol}_w = {TARGET_W};",
        f"static constexpr int16_t {symbol}_h = {TARGET_H};",
        f"static constexpr size_t {symbol}_len = {len(data)};",
        f'static const char {symbol}_sha256[] = "{sha256}";',
        "",
        f"const uint8_t {symbol}[{len(data)}] PROGMEM = {{",
    ]
    for off in range(0, len(data), 16):
        chunk = data[off : off + 16]
        row = ", ".join(f"0x{b:02X}" for b in chunk)
        comma = "," if off + 16 < len(data) else ""
        lines.append(f"    {row}{comma}")
    lines.append("};")
    lines.append("")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines), encoding="utf-8")


def main() -> None:
    repo_proj = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description="Convert 212x104 PNG to Inkplate 2 2-BPP C header and exact preview.")
    parser.add_argument("--input", type=Path, default=repo_proj / "artwork" / "coastal-lighthouse-source.png")
    parser.add_argument(
        "--header",
        type=Path,
        default=repo_proj / "firmware" / "Inkplate2DitherDemo" / "demo_image.h",
    )
    parser.add_argument(
        "--preview",
        type=Path,
        default=repo_proj / "previews" / "demo-preview-212x104.png",
    )
    parser.add_argument(
        "--preview-4x",
        type=Path,
        default=repo_proj / "previews" / "demo-preview-212x104-4x.png",
    )
    parser.add_argument("--symbol", default="demo_image")
    args = parser.parse_args()

    src_img = Image.open(args.input)
    grid = quantize_inkplate2(src_img)
    packed = pack_2bpp(grid)

    # Round-trip decode directly from packed 2-BPP bytes to guarantee exact match
    decoded = unpack_2bpp(packed)
    assert decoded == grid, "Round-trip 2-BPP pack/unpack mismatch!"

    write_header(args.header, packed, symbol=args.symbol)

    preview = render_preview(decoded)
    args.preview.parent.mkdir(parents=True, exist_ok=True)
    preview.save(args.preview, format="PNG")

    if args.preview_4x:
        scaled = preview.resize((TARGET_W * 4, TARGET_H * 4), Image.Resampling.NEAREST)
        args.preview_4x.parent.mkdir(parents=True, exist_ok=True)
        scaled.save(args.preview_4x, format="PNG")

    counts = {0: 0, 1: 0, 2: 0}
    for row in decoded:
        for c in row:
            counts[c] += 1
    total = TARGET_W * TARGET_H
    print(
        f"Converted {args.input.name} -> {args.header.name} ({len(packed)} bytes, sha256={hashlib.sha256(packed).hexdigest()[:16]}...)"
    )
    print(
        f"Pixels ({total}): WHITE={counts[0]} ({counts[0]*100/total:.1f}%), "
        f"BLACK={counts[1]} ({counts[1]*100/total:.1f}%), "
        f"RED={counts[2]} ({counts[2]*100/total:.1f}%)"
    )
    print(f"Exact preview: {args.preview} ({preview.width}x{preview.height})")


if __name__ == "__main__":
    main()
