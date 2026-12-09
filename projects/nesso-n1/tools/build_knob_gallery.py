#!/usr/bin/env python3
"""Generate 16 full-color 240x135 RGB565 frames for Arduino Nesso N1 Knob Gallery:
- 7 Augustus L. Jansson / Queen City Printing Ink Co. specimen cards (1903-1907, public domain)
- 9 Delsarte "Attitudes of the Eyeball" plates (Genevieve Stebbins, 1886, public domain)

Outputs:
- projects/nesso-n1/firmware/NessoKnobGallery/gallery_frames.h (PROGMEM uint16_t RGB565)
- projects/nesso-n1/previews/nesso-16slides-sheet.png (4x4 contact sheet preview)
"""
from __future__ import annotations

import argparse
import hashlib
import struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

W = 240
H = 135
PAPER_RGB = (250, 245, 232)  # Warm archival bookplate cream
INK_DARK = (24, 22, 20)
CRIMSON = (196, 30, 34)

# (slug, filename, line1, line2, accent_rgb, year, crop_fracs, mask_rects_fracs)
JANSSON_SPECS = [
    (
        "shepherdess",
        "01-shepherdess-1906.jpg",
        "QUEEN CITY INK",
        "PINK TINT 3576",
        (214, 118, 100),
        "1906",
        (0.25, 0.03, 0.92, 0.935),
        [(0.57, 0.89, 0.76, 0.94)],
    ),
    (
        "bison-rider",
        "02-bison-rider-1906.jpg",
        "INK HABIT PAYS",
        "PERSIAN ORANGE",
        (228, 116, 12),
        "1906",
        (0.05, 0.04, 0.92, 0.905),
        [(0.59, 0.84, 0.81, 0.91)],
    ),
    (
        "golden-bear",
        "03-golden-bear-1906.jpg",
        "HD BOOK INK",
        "GOLDEN YELLOW",
        (206, 152, 8),
        "1906",
        (0.06, 0.03, 0.97, 0.905),
        [],
    ),
    (
        "giraffe",
        "04-giraffe-1904.jpg",
        "QUEEN CITY INK",
        "MAGENTA & GRN",
        (178, 42, 134),
        "1904",
        (0.06, 0.06, 0.93, 0.90),
        [],
    ),
    (
        "bronze-lion",
        "05-bronze-lion-1906.jpg",
        "ME FOR Q.C.INK",
        "BRONZE RED 605",
        (172, 34, 24),
        "1906",
        (0.06, 0.05, 0.92, 0.91),
        [],
    ),
    (
        "red-hat",
        "06-red-hat-1904.jpg",
        "HD BOOK INK",
        "RED 2534 GRN",
        (204, 34, 58),
        "1904",
        (0.18, 0.03, 0.82, 0.91),
        [
            (0.00, 0.71, 0.36, 0.92),
            (0.66, 0.72, 1.00, 0.92),
        ],
    ),
    (
        "basketball",
        "07-basketball-1904.jpg",
        "HD BOOK INK",
        "BLUE & BROWN",
        (196, 108, 22),
        "1904",
        (0.11, 0.04, 0.81, 0.935),
        [
            (0.00, 0.68, 0.25, 0.90),
            (0.32, 0.81, 0.61, 0.94),
            (0.71, 0.70, 1.00, 0.94),
        ],
    ),
]

DELSARTE_LABELS = [
    ["Excentro-excentric", "Normo-excentric", "Concentro-excentric"],
    ["Excentro-normal", "Normo-normal", "Concentro-normal"],
    ["Excentro-concentric", "Normo-concentric", "Concentro-concentric"],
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
    "a": ["00000", "00000", "01110", "00001", "01111", "10001", "01111"],
    "c": ["00000", "00000", "01110", "10000", "10000", "10001", "01110"],
    "e": ["00000", "00000", "01110", "10001", "11111", "10000", "01110"],
    "i": ["00100", "00000", "01100", "00100", "00100", "00100", "01110"],
    "l": ["01100", "00100", "00100", "00100", "00100", "00100", "01110"],
    "m": ["00000", "00000", "11010", "10101", "10101", "10001", "10001"],
    "n": ["00000", "00000", "11110", "10001", "10001", "10001", "10001"],
    "o": ["00000", "00000", "01110", "10001", "10001", "10001", "01110"],
    "r": ["00000", "00000", "10110", "11001", "10000", "10000", "10000"],
    "t": ["00100", "00100", "11110", "00100", "00100", "00101", "00010"],
    "x": ["00000", "00000", "10001", "01010", "00100", "01010", "10001"],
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
    "-": ["00000", "00000", "00000", "01110", "00000", "00000", "00000"],
    "&": ["01100", "10010", "10100", "01000", "10101", "10010", "01101"],
    " ": ["000", "000", "000", "000", "000", "000", "000"],
}


def text_width(text: str) -> int:
    return sum(len(FONT_5X7.get(c, FONT_5X7[" "])[0]) + 1 for c in text) - 1


def draw_text(img: Image.Image, text: str, x0: int, y0: int, col: tuple[int, int, int]) -> None:
    px = img.load()
    cx = x0
    for ch in text:
        g = FONT_5X7.get(ch, FONT_5X7[" "])
        for gy, row in enumerate(g):
            for gx, bit in enumerate(row):
                if bit == "1" and 0 <= cx + gx < img.width and 0 <= y0 + gy < img.height:
                    px[cx + gx, y0 + gy] = col
        cx += len(g[0]) + 1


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


def normalize_paper(img: Image.Image) -> Image.Image:
    """Blend vintage scanned cream paper cleanly into uniform PAPER_RGB while keeping vivid inks."""
    out = img.copy()
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b = px[x, y]
            if r > 224 and g > 214 and b > 186 and (r - b) < 42:
                px[x, y] = PAPER_RGB
    return out


def render_jansson_slides(jansson_dir: Path) -> list[tuple[str, Image.Image]]:
    slides: list[tuple[str, Image.Image]] = []
    for slug, fname, line1, line2, accent, year, crop_f, masks in JANSSON_SPECS:
        im = Image.open(jansson_dir / fname).convert("RGB")
        w, h = im.size
        px = im.load()
        for mx0, my0, mx1, my1 in masks:
            for yy in range(int(my0 * h), min(h, int(my1 * h))):
                for xx in range(int(mx0 * w), min(w, int(mx1 * w))):
                    px[xx, yy] = PAPER_RGB

        sub = im.crop((int(crop_f[0] * w), int(crop_f[1] * h), int(crop_f[2] * w), int(crop_f[3] * h)))
        bx0, by0, bx1, by1 = tighten_ink_bbox(sub)
        tight = sub.crop((max(0, bx0 - 4), max(0, by0 - 4), min(sub.width, bx1 + 5), min(sub.height, by1 + 5)))
        tight = normalize_paper(tight)

        sc = min(122.0 / tight.width, 125.0 / tight.height)
        nw, nh = max(1, int(round(tight.width * sc))), max(1, int(round(tight.height * sc)))
        resized = tight.resize((nw, nh), Image.Resampling.LANCZOS)
        resized = resized.filter(ImageFilter.UnsharpMask(radius=0.8, percent=95, threshold=3))

        canvas = Image.new("RGB", (W, H), PAPER_RGB)
        canvas.paste(resized, ((126 - nw) // 2, (130 - nh) // 2))

        # Crisp archival letterpress placard on right (x = 128..234, y = 7..122)
        draw = ImageDraw.Draw(canvas)
        x0, x1, y0, y1 = 128, 234, 7, 122
        draw.rectangle([(x0, y0), (x1, y1)], fill=PAPER_RGB, outline=INK_DARK, width=1)
        draw.rectangle([(x0 + 4, y0 + 4), (x1 - 4, y0 + 9)], fill=accent)

        inner_w = x1 - x0 + 1
        draw_text(canvas, line1, x0 + (inner_w - text_width(line1)) // 2, y0 + 21, INK_DARK)
        for xx in range(x0 + 8, x1 - 7, 2):
            canvas.putpixel((xx, y0 + 35), (150, 140, 128))
        draw_text(canvas, line2, x0 + (inner_w - text_width(line2)) // 2, y0 + 43, accent)
        for xx in range(x0 + 8, x1 - 7, 2):
            canvas.putpixel((xx, y0 + 57), (150, 140, 128))
        draw_text(canvas, "A.L. JANSSON", x0 + (inner_w - text_width("A.L. JANSSON")) // 2, y0 + 67, INK_DARK)
        draw_text(canvas, year, x0 + (inner_w - text_width(year)) // 2, y0 + 82, INK_DARK)
        # Small color-matched diamond ornament
        cx, cy = (x0 + x1) // 2, y0 + 99
        draw.polygon([(cx, cy - 3), (cx + 3, cy), (cx, cy + 3), (cx - 3, cy)], fill=accent)

        slides.append((f"Jansson {year} - {slug}", canvas))
    return slides


def detect_delsarte_grid(gray: Image.Image) -> tuple[list[int], list[int]]:
    w, h = gray.size
    px = gray.load()

    def find_v(x_lo: int, x_hi: int) -> int:
        best = (-1, x_lo)
        for x in range(x_lo, x_hi):
            cnt = sum(
                1
                for y in range(int(h * 0.12), int(h * 0.80))
                if min(px[xx, y] for xx in range(max(0, x - 2), min(w, x + 3))) < 170
            )
            if cnt > best[0]:
                best = (cnt, x)
        return best[1]

    def find_h(y_lo: int, y_hi: int) -> int:
        best = (-1, y_lo)
        for y in range(y_lo, y_hi):
            cnt = sum(
                1
                for x in range(int(w * 0.10), int(w * 0.90))
                if min(px[x, yy] for yy in range(max(0, y - 2), min(h, y + 3))) < 170
            )
            if cnt > best[0]:
                best = (cnt, y)
        return best[1]

    xs = [
        find_v(int(w * 0.06), int(w * 0.14)),
        find_v(int(w * 0.32), int(w * 0.42)),
        find_v(int(w * 0.59), int(w * 0.69)),
        find_v(int(w * 0.86), int(w * 0.95)),
    ]
    ys = [
        find_h(int(h * 0.09), int(h * 0.14)),
        find_h(int(h * 0.31), int(h * 0.37)),
        find_h(int(h * 0.55), int(h * 0.61)),
        find_h(int(h * 0.78), int(h * 0.84)),
    ]
    return xs, ys


def render_delsarte_slides(plate_path: Path) -> list[tuple[str, Image.Image]]:
    gray = Image.open(plate_path).convert("L")
    px = gray.load()
    xs, ys = detect_delsarte_grid(gray)

    bboxes = []
    for r in range(3):
        row_b = []
        for c in range(3):
            x0, x1 = xs[c] + 10, xs[c + 1] - 10
            y0, y1 = ys[r] + 12, ys[r] + int((ys[r + 1] - ys[r]) * 0.64)
            pts = []
            for y in range(y0, y1):
                for x in range(x0, x1):
                    if px[x, y] < 160:
                        nb = sum(1 for dy in (-1, 0, 1) for dx in (-1, 0, 1) if px[x + dx, y + dy] < 170)
                        if nb >= 3:
                            pts.append((x, y))
            row_b.append((min(p[0] for p in pts), min(p[1] for p in pts), max(p[0] for p in pts), max(p[1] for p in pts)))
        bboxes.append(row_b)

    max_w = max(bboxes[r][c][2] - bboxes[r][c][0] + 1 for r in range(3) for c in range(3))
    max_h = max(bboxes[r][c][3] - bboxes[r][c][1] + 1 for r in range(3) for c in range(3))
    scale = min(216.0 / max_w, 98.0 / max_h)

    slides: list[tuple[str, Image.Image]] = []
    for r in range(3):
        for c in range(3):
            x0, y0, x1, y1 = bboxes[r][c]
            pad = 4
            crop = gray.crop((x0 - pad, y0 - pad, x1 + pad + 1, y1 + pad + 1))
            # Map grayscale ink onto archival cream paper smoothly (rich sepia-black engraving)
            cw, ch = crop.size
            tinted = Image.new("RGB", (cw, ch), PAPER_RGB)
            cp = crop.load()
            tp = tinted.load()
            for yy in range(ch):
                for xx in range(cw):
                    t = max(0.0, min(1.0, (cp[xx, yy] - 50.0) / (210.0 - 50.0)))
                    tp[xx, yy] = (
                        int(round(INK_DARK[0] + (PAPER_RGB[0] - INK_DARK[0]) * t)),
                        int(round(INK_DARK[1] + (PAPER_RGB[1] - INK_DARK[1]) * t)),
                        int(round(INK_DARK[2] + (PAPER_RGB[2] - INK_DARK[2]) * t)),
                    )
            nw, nh = int(round(cw * scale)), int(round(ch * scale))
            resized = tinted.resize((nw, nh), Image.Resampling.LANCZOS)
            resized = resized.filter(ImageFilter.UnsharpMask(radius=0.8, percent=100, threshold=3))

            canvas = Image.new("RGB", (W, H), PAPER_RGB)
            canvas.paste(resized, ((W - nw) // 2, (108 - nh) // 2))

            # Dotted separator rule + Delsarte attitude name + crimson 3x3 gaze indicator
            for xx in range(10, W - 10, 2):
                canvas.putpixel((xx, 111), (150, 140, 128))
            label = DELSARTE_LABELS[r][c]
            draw_text(canvas, label, 12, 117, INK_DARK)

            gx0, gy0 = W - 26, 115
            for gr in range(3):
                for gc in range(3):
                    if gr == r and gc == c:
                        for dy in range(3):
                            for dx in range(3):
                                canvas.putpixel((gx0 + gc * 5 + dx, gy0 + gr * 4 + dy), CRIMSON)
                    else:
                        canvas.putpixel((gx0 + gc * 5 + 1, gy0 + gr * 4 + 1), (110, 102, 94))

            slides.append((f"Delsarte 1886 - {label}", canvas))
    return slides


def rgb888_to_rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def write_rgb565_header(path: Path, slides: list[tuple[str, Image.Image]]) -> str:
    raw_all = bytearray()
    per_slide_words: list[list[int]] = []
    for _, img in slides:
        px = img.load()
        words: list[int] = []
        for y in range(H):
            for x in range(W):
                r, g, b = px[x, y]
                val = rgb888_to_rgb565(r, g, b)
                words.append(val)
                raw_all.extend(struct.pack("<H", val))
        per_slide_words.append(words)

    sha256 = hashlib.sha256(raw_all).hexdigest()
    lines = [
        "#pragma once",
        "// Generated by projects/nesso-n1/tools/build_knob_gallery.py",
        "// 16 full-color 240x135 RGB565 frames (7 Augustus L. Jansson 1903-1907 + 9 Delsarte 1886)",
        f"// Total bytes: {len(raw_all)} ({len(slides)} x {W} x {H} x 2B)",
        f"// SHA-256 (little-endian RGB565): {sha256}",
        "#include <stdint.h>",
        "#include <pgmspace.h>",
        "",
        f"static constexpr uint8_t GALLERY_SLIDE_COUNT = {len(slides)};",
        f"static constexpr int16_t GALLERY_W = {W};",
        f"static constexpr int16_t GALLERY_H = {H};",
        f"static constexpr uint32_t GALLERY_PIXELS = {W * H};",
        f'static const char GALLERY_SHA256[] = "{sha256}";',
        "",
        "static const char *const GALLERY_LABELS[GALLERY_SLIDE_COUNT] = {",
    ]
    for i, (lbl, _) in enumerate(slides):
        comma = "," if i + 1 < len(slides) else ""
        lines.append(f'    "{lbl}"{comma}')
    lines.append("};")
    lines.append("")
    lines.append("const uint16_t GALLERY_FRAMES[GALLERY_SLIDE_COUNT][GALLERY_PIXELS] PROGMEM = {")
    for idx, words in enumerate(per_slide_words):
        lines.append(f"    // [{idx}] {slides[idx][0]}")
        lines.append("    {")
        for off in range(0, len(words), 16):
            chunk = words[off : off + 16]
            row = ",".join(f"0x{w:04X}" for w in chunk)
            comma = "," if off + 16 < len(words) else ""
            lines.append(f"        {row}{comma}")
        fcomma = "," if idx + 1 < len(per_slide_words) else ""
        lines.append(f"    }}{fcomma}")
    lines.append("};")
    lines.append("")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines), encoding="utf-8")
    return sha256


def main() -> None:
    repo = Path(__file__).resolve().parents[3]
    parser = argparse.ArgumentParser(description="Build 16 full-color 240x135 RGB565 frames for Nesso N1.")
    parser.add_argument("--jansson-dir", type=Path, default=repo / "projects" / "inkplate-2" / "artwork" / "jansson")
    parser.add_argument(
        "--delsarte-plate",
        type=Path,
        default=repo / "projects" / "inkplate-2" / "artwork" / "delsarte-1886-eyeball-plate.jpg",
    )
    parser.add_argument(
        "--header",
        type=Path,
        default=repo / "projects" / "nesso-n1" / "firmware" / "NessoKnobGallery" / "gallery_frames.h",
    )
    parser.add_argument(
        "--sheet",
        type=Path,
        default=repo / "projects" / "nesso-n1" / "previews" / "nesso-16slides-sheet.png",
    )
    args = parser.parse_args()

    slides = render_jansson_slides(args.jansson_dir) + render_delsarte_slides(args.delsarte_plate)
    assert len(slides) == 16

    sha = write_rgb565_header(args.header, slides)

    # 4x4 contact sheet (1x native 240x135 per tile -> 1020x600)
    pad = 10
    sheet = Image.new("RGB", (4 * W + 5 * pad, 4 * H + 5 * pad), (42, 40, 38))
    for i, (_, img) in enumerate(slides):
        r, c = divmod(i, 4)
        sheet.paste(img, (pad + c * (W + pad), pad + r * (H + pad)))
    args.sheet.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(args.sheet, format="PNG")
    print(f"Generated {len(slides)} RGB565 240x135 frames ({len(slides)*W*H*2} B, sha256={sha[:16]}...)")


if __name__ == "__main__":
    main()
