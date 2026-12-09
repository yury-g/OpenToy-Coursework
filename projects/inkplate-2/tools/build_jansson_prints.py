#!/usr/bin/env python3
"""Convert 7 public-domain Augustus L. Jansson / Queen City Printing Ink Co. (1903-1907)
specimen prints into 212x104 tri-color Inkplate 2 letterpress cards, pack into
InkplateLibrary 2-BPP MSB-first C header, and verify round-trip decoded previews.

Source collection:
https://publicdomainreview.org/collection/augustus-janssons-queen-city-ink-adverts-1903-1907/
"""
from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
from PIL import Image, ImageFilter

from convert_inkplate2 import (
    INKPLATE2_BLACK,
    INKPLATE2_RED,
    INKPLATE2_WHITE,
    TARGET_H,
    TARGET_W,
    pack_2bpp,
    render_preview,
    unpack_2bpp,
)

# (slug, filename, line1, line2_red, year, clean_crop_fracs, mask_rects_fracs)
# mask_rects_fracs remove tiny peripheral printer-address text outside the main illustration
SPECS = [
    (
        "shepherdess",
        "01-shepherdess-1906.jpg",
        "QUEEN CITY INK",
        "PINK TINT 3576",
        "1906",
        (0.25, 0.03, 0.92, 0.935),
        [(0.57, 0.89, 0.76, 0.94)],  # tiny copyright below skirt
    ),
    (
        "bison-rider",
        "02-bison-rider-1906.jpg",
        "INK HABIT PAYS",
        "PERSIAN ORANGE",
        "1906",
        (0.05, 0.04, 0.92, 0.905),
        [(0.59, 0.84, 0.81, 0.91)],  # paper-stock micro box
    ),
    (
        "golden-bear",
        "03-golden-bear-1906.jpg",
        "HD BOOK INK",
        "GOLDEN YELLOW",
        "1906",
        (0.06, 0.03, 0.97, 0.905),
        [],
    ),
    (
        "giraffe",
        "04-giraffe-1904.jpg",
        "QUEEN CITY INK",
        "MAGENTA & GRN",
        "1904",
        (0.06, 0.06, 0.93, 0.90),
        [],
    ),
    (
        "bronze-lion",
        "05-bronze-lion-1906.jpg",
        "ME FOR Q.C.INK",
        "BRONZE RED 605",
        "1906",
        (0.06, 0.05, 0.92, 0.91),
        [],
    ),
    (
        "red-hat",
        "06-red-hat-1904.jpg",
        "HD BOOK INK",
        "RED 2534 GRN",
        "1904",
        (0.18, 0.03, 0.82, 0.91),
        [
            (0.00, 0.71, 0.36, 0.92),  # left address block
            (0.66, 0.72, 1.00, 0.92),  # right signature/address block (keeps trouser pocket intact)
        ],
    ),
    (
        "basketball",
        "07-basketball-1904.jpg",
        "HD BOOK INK",
        "BLUE & BROWN",
        "1904",
        (0.11, 0.04, 0.81, 0.935),
        [
            (0.00, 0.68, 0.25, 0.90),  # left title & seal
            (0.32, 0.81, 0.61, 0.94),  # center signature & copyright
            (0.71, 0.70, 1.00, 0.94),  # right address block
        ],
    ),
]

FONT_5X7: dict[str, list[str]] = {
    "A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    "B": ["11110", "10001", "10001", "11110", "10001", "10001", "11110"],
    "C": ["01110", "10001", "10000", "10000", "10000", "10001", "01110"],
    "D": ["11100", "10010", "10001", "10001", "10001", "10010", "11100"],
    "E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    "F": ["11111", "10000", "10000", "11110", "10000", "10000", "10000"],
    "G": ["01110", "10001", "10000", "10111", "10001", "10001", "01110"],
    "H": ["10001", "10001", "10001", "11111", "10001", "10001", "10001"],
    "I": ["01110", "00100", "00100", "00100", "00100", "00100", "01110"],
    "J": ["00111", "00010", "00010", "00010", "10010", "10010", "01100"],
    "K": ["10001", "10010", "10100", "11000", "10100", "10010", "10001"],
    "L": ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
    "M": ["10001", "11011", "10101", "10101", "10001", "10001", "10001"],
    "N": ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    "O": ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    "P": ["11110", "10001", "10001", "11110", "10000", "10000", "10000"],
    "Q": ["01110", "10001", "10001", "10001", "10101", "10010", "01101"],
    "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    "T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    "U": ["10001", "10001", "10001", "10001", "10001", "10001", "01110"],
    "V": ["10001", "10001", "10001", "10001", "10001", "01010", "00100"],
    "W": ["10001", "10001", "10001", "10101", "10101", "11011", "10001"],
    "X": ["10001", "10001", "01010", "00100", "01010", "10001", "10001"],
    "Y": ["10001", "10001", "01010", "00100", "00100", "00100", "00100"],
    "Z": ["11111", "00001", "00010", "00100", "01000", "10000", "11111"],
    "0": ["01110", "10011", "10101", "10101", "11001", "10001", "01110"],
    "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00001", "00110", "01000", "10000", "11111"],
    "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    "4": ["00010", "00110", "01010", "10010", "11111", "00010", "00010"],
    "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["01110", "10000", "11110", "10001", "10001", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    "9": ["01110", "10001", "10001", "01111", "00001", "00001", "01110"],
    ".": ["000", "000", "000", "000", "000", "010", "010"],
    "&": ["01100", "10010", "10100", "01000", "10101", "10010", "01101"],
    " ": ["000", "000", "000", "000", "000", "000", "000"],
}

PALETTE_TARGET = [
    (255.0, 255.0, 255.0),  # INKPLATE2_WHITE = 0
    (0.0, 0.0, 0.0),        # INKPLATE2_BLACK = 1
    (225.0, 35.0, 30.0),    # INKPLATE2_RED   = 2
]


def draw_text_grid(grid: list[list[int]], text: str, x0: int, y0: int, color_code: int) -> None:
    cx = x0
    for ch in text:
        g = FONT_5X7.get(ch, FONT_5X7[" "])
        for gy, row in enumerate(g):
            for gx, bit in enumerate(row):
                if bit == "1" and 0 <= cx + gx < TARGET_W and 0 <= y0 + gy < TARGET_H:
                    grid[y0 + gy][cx + gx] = color_code
        cx += len(g[0]) + 1


def text_width(text: str) -> int:
    return sum(len(FONT_5X7.get(c, FONT_5X7[" "])[0]) + 1 for c in text) - 1


def tighten_ink_bbox(img: Image.Image) -> tuple[int, int, int, int]:
    w, h = img.size
    px = img.load()
    minx, miny, maxx, maxy = w, h, 0, 0
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            if min(r, g, b) < 195 or (max(r, g, b) - min(r, g, b)) > 45:
                if x < minx:
                    minx = x
                if x > maxx:
                    maxx = x
                if y < miny:
                    miny = y
                if y > maxy:
                    maxy = y
    if minx >= maxx or miny >= maxy:
        return (0, 0, w - 1, h - 1)
    return (minx, miny, maxx, maxy)


def dither_3color_grid(rgb_img: Image.Image) -> list[list[int]]:
    w, h = rgb_img.size
    sp = rgb_img.load()
    buf = [[[0.0, 0.0, 0.0] for _ in range(w)] for _ in range(h)]
    for y in range(h):
        for x in range(w):
            r, g, b = sp[x, y]
            # Normalize warm cream paper to pure white
            if r > 222 and g > 212 and b > 185 and (r - b) < 42:
                buf[y][x] = [255.0, 255.0, 255.0]
            else:
                rf, gf, bf = float(r), float(g), float(b)
                warmth = rf - max(gf, bf)
                if warmth > 28 and rf > 120:
                    gf *= 0.62
                    bf *= 0.55
                    rf = min(255.0, rf * 1.12)
                buf[y][x] = [rf, gf, bf]

    grid = [[INKPLATE2_WHITE] * w for _ in range(h)]
    for y in range(h):
        xs_it = range(w) if (y % 2 == 0) else range(w - 1, -1, -1)
        direction = 1 if (y % 2 == 0) else -1
        for x in xs_it:
            r, g, b = buf[y][x]
            best_i = 0
            best_d = 1e18
            for i, (pr, pg, pb) in enumerate(PALETTE_TARGET):
                dr, dg, db = r - pr, g - pg, b - pb
                dist = 2.4 * dr * dr + 3.2 * dg * dg + 1.6 * db * db
                if dist < best_d:
                    best_d = dist
                    best_i = i
            grid[y][x] = best_i
            pr, pg, pb = PALETTE_TARGET[best_i]
            er, eg, eb = (r - pr) * 0.85, (g - pg) * 0.85, (b - pb) * 0.85
            for nx, ny, wt in (
                (x + direction, y, 7.0 / 16.0),
                (x - direction, y + 1, 3.0 / 16.0),
                (x, y + 1, 5.0 / 16.0),
                (x + direction, y + 1, 1.0 / 16.0),
            ):
                if 0 <= nx < w and 0 <= ny < h:
                    c = buf[ny][nx]
                    c[0] = max(0.0, min(255.0, c[0] + er * wt))
                    c[1] = max(0.0, min(255.0, c[1] + eg * wt))
                    c[2] = max(0.0, min(255.0, c[2] + eb * wt))
    return grid


def draw_placard(grid: list[list[int]], line1: str, line2_red: str, year: str) -> None:
    x0, x1 = 114, 208  # 95px wide placard with crisp padding
    y0, y1 = 6, 97
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            grid[y][x] = INKPLATE2_WHITE
    for x in range(x0, x1 + 1):
        grid[y0][x] = INKPLATE2_BLACK
        grid[y1][x] = INKPLATE2_BLACK
    for y in range(y0, y1 + 1):
        grid[y][x0] = INKPLATE2_BLACK
        grid[y][x1] = INKPLATE2_BLACK
    # Bold red specimen header stripe
    for y in range(10, 14):
        for x in range(x0 + 4, x1 - 3):
            grid[y][x] = INKPLATE2_RED

    inner_w = x1 - x0 + 1
    draw_text_grid(grid, line1, x0 + (inner_w - text_width(line1)) // 2, 22, INKPLATE2_BLACK)
    for x in range(x0 + 8, x1 - 7, 2):
        grid[34][x] = INKPLATE2_BLACK
    draw_text_grid(grid, line2_red, x0 + (inner_w - text_width(line2_red)) // 2, 41, INKPLATE2_RED)
    for x in range(x0 + 8, x1 - 7, 2):
        grid[53][x] = INKPLATE2_BLACK
    author = "A.L. JANSSON"
    draw_text_grid(grid, author, x0 + (inner_w - text_width(author)) // 2, 61, INKPLATE2_BLACK)
    draw_text_grid(grid, year, x0 + (inner_w - text_width(year)) // 2, 74, INKPLATE2_BLACK)
    # Tiny red diamond ornament at bottom center
    cx = (x0 + x1) // 2
    grid[86][cx] = INKPLATE2_RED
    grid[87][cx - 1] = grid[87][cx] = grid[87][cx + 1] = INKPLATE2_RED
    grid[88][cx] = INKPLATE2_RED


def write_jansson_header(path: Path, frames_bytes: list[bytes], labels: list[str]) -> str:
    combined_sha = hashlib.sha256(b"".join(frames_bytes)).hexdigest()
    lines = [
        "#pragma once",
        "// Generated by projects/inkplate-2/tools/build_jansson_prints.py",
        "// Source artwork: A. L. Jansson for The Queen City Printing Ink Co. (1904-1906, public domain).",
        "// Format: 7 frames, InkplateLibrary 2-BPP MSB-first (0=WHITE, 1=BLACK, 2=RED)",
        f"// Frame size: {TARGET_W}x{TARGET_H} px, 53 bytes/row, 5512 bytes/frame ({len(frames_bytes) * 5512} bytes total)",
        f"// Combined SHA-256: {combined_sha}",
        "#include <stdint.h>",
        "#include <pgmspace.h>",
        "",
        f"static constexpr uint8_t JANSSON_PRINT_COUNT = {len(frames_bytes)};",
        f"static constexpr int16_t JANSSON_PRINT_W = {TARGET_W};",
        f"static constexpr int16_t JANSSON_PRINT_H = {TARGET_H};",
        "static constexpr size_t JANSSON_PRINT_BYTES = 5512;",
        f'static const char JANSSON_PRINTS_SHA256[] = "{combined_sha}";',
        "",
        "static const char *const JANSSON_PRINT_LABELS[JANSSON_PRINT_COUNT] = {",
    ]
    for i, lbl in enumerate(labels):
        comma = "," if i + 1 < len(labels) else ""
        lines.append(f'    "{lbl}"{comma}')
    lines.append("};")
    lines.append("")
    lines.append("const uint8_t JANSSON_PRINTS[JANSSON_PRINT_COUNT][JANSSON_PRINT_BYTES] PROGMEM = {")
    for idx, data in enumerate(frames_bytes):
        lines.append(f"    // [{idx}] {labels[idx]} (sha256={hashlib.sha256(data).hexdigest()[:16]}...)")
        lines.append("    {")
        for off in range(0, len(data), 16):
            chunk = data[off : off + 16]
            row = ", ".join(f"0x{b:02X}" for b in chunk)
            comma = "," if off + 16 < len(data) else ""
            lines.append(f"        {row}{comma}")
        fcomma = "," if idx + 1 < len(frames_bytes) else ""
        lines.append(f"    }}{fcomma}")
    lines.append("};")
    lines.append("")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines), encoding="utf-8")
    return combined_sha


def main() -> None:
    proj = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description="Convert 7 Jansson ink prints into Inkplate 2 2-BPP header & previews.")
    parser.add_argument("--input-dir", type=Path, default=proj / "artwork" / "jansson")
    parser.add_argument(
        "--header",
        type=Path,
        default=proj / "firmware" / "Inkplate2PrintGallery" / "jansson_prints.h",
    )
    parser.add_argument(
        "--sheet",
        type=Path,
        default=proj / "previews" / "jansson-7prints-sheet.png",
    )
    parser.add_argument(
        "--sample",
        type=Path,
        default=proj / "previews" / "jansson-bronze-lion-212x104.png",
    )
    args = parser.parse_args()

    packed_frames: list[bytes] = []
    labels: list[str] = []
    previews: list[Image.Image] = []

    for slug, fname, line1, line2_red, year, crop_f, masks in SPECS:
        im = Image.open(args.input_dir / fname).convert("RGB")
        w, h = im.size
        px = im.load()
        # White-out tiny peripheral address blocks outside the main graphic figure
        for mx0, my0, mx1, my1 in masks:
            for yy in range(int(my0 * h), min(h, int(my1 * h))):
                for xx in range(int(mx0 * w), min(w, int(mx1 * w))):
                    px[xx, yy] = (255, 255, 255)

        cx0, cy0, cx1, cy1 = int(crop_f[0] * w), int(crop_f[1] * h), int(crop_f[2] * w), int(crop_f[3] * h)
        sub = im.crop((cx0, cy0, cx1, cy1))
        bx0, by0, bx1, by1 = tighten_ink_bbox(sub)
        tight = sub.crop((max(0, bx0 - 4), max(0, by0 - 4), min(sub.width, bx1 + 5), min(sub.height, by1 + 5)))

        sc = min(108.0 / tight.width, 100.0 / tight.height)
        nw, nh = max(1, int(round(tight.width * sc))), max(1, int(round(tight.height * sc)))
        resized = tight.resize((nw, nh), Image.Resampling.LANCZOS)
        resized = resized.filter(ImageFilter.UnsharpMask(radius=0.8, percent=110, threshold=3))

        canvas = Image.new("RGB", (TARGET_W, TARGET_H), (255, 255, 255))
        canvas.paste(resized, ((112 - nw) // 2, (TARGET_H - nh) // 2))

        grid = dither_3color_grid(canvas)
        draw_placard(grid, line1, line2_red, year)

        packed = pack_2bpp(grid)
        decoded = unpack_2bpp(packed, TARGET_W, TARGET_H)
        assert decoded == grid, f"Round-trip 2-BPP mismatch on {slug}"

        packed_frames.append(packed)
        labels.append(f"Jansson {year} - {slug}")
        previews.append(render_preview(decoded))

    combined_sha = write_jansson_header(args.header, packed_frames, labels)

    # Exact 1:1 native sample (Bronze Red Lion, index 4)
    args.sample.parent.mkdir(parents=True, exist_ok=True)
    previews[4].save(args.sample, format="PNG")

    # 2x4 contact sheet (2x nearest-neighbor)
    pad = 12
    w2, h2 = TARGET_W * 2, TARGET_H * 2
    sheet = Image.new("RGB", (2 * w2 + 3 * pad, 4 * h2 + 5 * pad), (225, 225, 225))
    for i, fr in enumerate(previews):
        r, c = divmod(i, 2)
        sheet.paste(
            fr.resize((w2, h2), Image.Resampling.NEAREST),
            (pad + c * (w2 + pad), pad + r * (h2 + pad)),
        )
    args.sheet.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(args.sheet, format="PNG")

    print(
        f"Generated {len(packed_frames)} Jansson Inkplate 2 frames ({len(packed_frames)*5512} B, "
        f"combined_sha256={combined_sha[:16]}...)"
    )


if __name__ == "__main__":
    main()
