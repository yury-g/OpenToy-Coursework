#!/usr/bin/env python3
"""Generate 17 native 800x480 6-color Spectra 6 (ED2208) frames for Seeed Studio reTerminal E1002:
- Slide 0:    Flammarion Engraving (1888, public domain; Public Domain Review)
- Slides 1-7: 7 Augustus L. Jansson / Queen City Printing Ink Co. specimen prints (1903-1907, public domain)
- Slides 8-16: 9 Delsarte "Attitudes of the Eyeball" engraved plates (Genevieve Stebbins, 1886, public domain)

Encoding matches Seeed_GFX Setup521_Seeed_reTerminal_E1002.h + ED2208_Defines.h:
- Native resolution: 800 x 480, 4 bits per pixel (2 pixels/byte, MSB-first: (pix0 << 4) | pix1)
- Exact ED2208 hardware nibbles (command 0x10):
    0x0 = BLACK, 0x1 = WHITE, 0x2 = YELLOW, 0x3 = RED, 0x5 = BLUE, 0x6 = GREEN
- Each 192,000-byte frame is compressed with standard zlib (level 9) for ROM miniz
  decompression directly into ESP32-S3 PSRAM, fitting all 17 slides cleanly inside app0.
"""
from __future__ import annotations

import argparse
import hashlib
import zlib
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W = 800
H = 480
RAW_BYTES = (W // 2) * H  # 192,000 bytes

# Exact ED2208 Spectra 6 hardware nibble codes
S6_BLACK = 0x0
S6_WHITE = 0x1
S6_YELLOW = 0x2
S6_RED = 0x3
S6_BLUE = 0x5
S6_GREEN = 0x6

# Perceptual matching RGB targets for Spectra 6 e-paper pigments
SPECTRA6_CODES = [S6_BLACK, S6_WHITE, S6_YELLOW, S6_RED, S6_BLUE, S6_GREEN]
SPECTRA6_RGB = {
    S6_BLACK:  (20, 20, 24),
    S6_WHITE:  (248, 248, 244),
    S6_YELLOW: (238, 204, 24),
    S6_RED:    (194, 38, 34),
    S6_BLUE:   (34, 78, 168),
    S6_GREEN:  (42, 134, 60),
}
# Slightly brighter white target during error diffusion so highlights stay airy
MATCH_RGB = [
    (12.0, 12.0, 16.0),     # BLACK
    (255.0, 255.0, 255.0),  # WHITE
    (242.0, 212.0, 22.0),   # YELLOW
    (204.0, 36.0, 32.0),    # RED
    (30.0, 74.0, 174.0),    # BLUE
    (36.0, 142.0, 62.0),    # GREEN
]

JANSSON_SPECS = [
    ("shepherdess", "01-shepherdess-1906.jpg", "QUEEN CITY INK", "PINK TINT 3576", S6_RED, "1906",
     (0.25, 0.03, 0.92, 0.935), [(0.57, 0.89, 0.76, 0.94)]),
    ("bison-rider", "02-bison-rider-1906.jpg", "INK HABIT PAYS", "PERSIAN ORANGE", S6_RED, "1906",
     (0.05, 0.04, 0.92, 0.905), [(0.59, 0.84, 0.81, 0.91)]),
    ("golden-bear", "03-golden-bear-1906.jpg", "HD BOOK INK", "GOLDEN YELLOW", S6_YELLOW, "1906",
     (0.06, 0.03, 0.97, 0.905), []),
    ("giraffe", "04-giraffe-1904.jpg", "QUEEN CITY INK", "MAGENTA & GREEN", S6_GREEN, "1904",
     (0.06, 0.06, 0.93, 0.90), []),
    ("bronze-lion", "05-bronze-lion-1906.jpg", "ME FOR Q.C. INK", "BRONZE RED 605", S6_RED, "1906",
     (0.06, 0.05, 0.92, 0.91), []),
    ("red-hat", "06-red-hat-1904.jpg", "HD BOOK INK", "RED 2534 & GREEN", S6_RED, "1904",
     (0.18, 0.03, 0.82, 0.91), [(0.00, 0.71, 0.36, 0.92), (0.66, 0.72, 1.00, 0.92)]),
    ("basketball", "07-basketball-1904.jpg", "HD BOOK INK", "BLUE & BROWN", S6_BLUE, "1904",
     (0.11, 0.04, 0.81, 0.935), [(0.00, 0.68, 0.25, 0.90), (0.32, 0.81, 0.61, 0.94), (0.71, 0.70, 1.00, 0.94)]),
]

DELSARTE_LABELS = [
    ["Excentro-excentric", "Normo-excentric", "Concentro-excentric"],
    ["Excentro-normal", "Normo-normal", "Concentro-normal"],
    ["Excentro-concentric", "Normo-concentric", "Concentro-concentric"],
]


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    candidates = (
        [
            "/System/Library/Fonts/Supplemental/Georgia Bold.ttf",
            "/System/Library/Fonts/Supplemental/Times New Roman Bold.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
        ]
        if bold
        else [
            "/System/Library/Fonts/Supplemental/Georgia.ttf",
            "/System/Library/Fonts/Supplemental/Times New Roman.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
        ]
    )
    for c in candidates:
        if Path(c).is_file():
            return ImageFont.truetype(c, size)
    return ImageFont.load_default()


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


def dither_bw_region(gray: Image.Image) -> list[list[int]]:
    """Serpentine Floyd-Steinberg black/white dithering -> Spectra 6 codes {S6_BLACK, S6_WHITE}."""
    w, h = gray.size
    gp = gray.load()
    lum = [[float(gp[x, y]) for x in range(w)] for y in range(h)]
    out = [[S6_WHITE] * w for _ in range(h)]
    for y in range(h):
        xs_it = range(w) if (y % 2 == 0) else range(w - 1, -1, -1)
        d = 1 if (y % 2 == 0) else -1
        for x in xs_it:
            old = lum[y][x]
            if old < 128.0:
                out[y][x] = S6_BLACK
                new_v = 0.0
            else:
                out[y][x] = S6_WHITE
                new_v = 255.0
            err = old - new_v
            if err != 0.0:
                for nx, ny, wt in ((x + d, y, 7 / 16), (x - d, y + 1, 3 / 16), (x, y + 1, 5 / 16), (x + d, y + 1, 1 / 16)):
                    if 0 <= nx < w and 0 <= ny < h:
                        lum[ny][nx] = max(0.0, min(255.0, lum[ny][nx] + err * wt))
    return out


def dither_spectra6_region(rgb_img: Image.Image) -> list[list[int]]:
    """Serpentine Floyd-Steinberg 6-color Spectra 6 perceptual dithering."""
    w, h = rgb_img.size
    sp = rgb_img.load()
    buf = [[[0.0, 0.0, 0.0] for _ in range(w)] for _ in range(h)]
    for y in range(h):
        for x in range(w):
            r, g, b = sp[x, y]
            # Clean cream paper -> spotless white
            if r > 224 and g > 214 and b > 186 and (r - b) < 42:
                buf[y][x] = [255.0, 255.0, 255.0]
            else:
                buf[y][x] = [float(r), float(g), float(b)]

    out = [[S6_WHITE] * w for _ in range(h)]
    for y in range(h):
        xs_it = range(w) if (y % 2 == 0) else range(w - 1, -1, -1)
        d = 1 if (y % 2 == 0) else -1
        for x in xs_it:
            r, g, b = buf[y][x]
            best_idx = 1
            best_dist = 1e18
            for i, (pr, pg, pb) in enumerate(MATCH_RGB):
                dr, dg, db = r - pr, g - pg, b - pb
                # Redmean-style perceptual weighting
                rmean = 0.5 * (r + pr)
                dist = (2.0 + rmean / 256.0) * dr * dr + 4.0 * dg * dg + (2.0 + (255.0 - rmean) / 256.0) * db * db
                if dist < best_dist:
                    best_dist = dist
                    best_idx = i
            out[y][x] = SPECTRA6_CODES[best_idx]
            pr, pg, pb = MATCH_RGB[best_idx]
            er, eg, eb = (r - pr) * 0.82, (g - pg) * 0.82, (b - pb) * 0.82
            for nx, ny, wt in ((x + d, y, 7 / 16), (x - d, y + 1, 3 / 16), (x, y + 1, 5 / 16), (x + d, y + 1, 1 / 16)):
                if 0 <= nx < w and 0 <= ny < h:
                    c = buf[ny][nx]
                    c[0] = max(0.0, min(255.0, c[0] + er * wt))
                    c[1] = max(0.0, min(255.0, c[1] + eg * wt))
                    c[2] = max(0.0, min(255.0, c[2] + eb * wt))
    return out


def blit_grid(dst: list[list[int]], src: list[list[int]], x0: int, y0: int) -> None:
    sh = len(src)
    sw = len(src[0])
    for y in range(sh):
        dy = y0 + y
        if 0 <= dy < H:
            drow = dst[dy]
            srow = src[y]
            for x in range(sw):
                dx = x0 + x
                if 0 <= dx < W:
                    drow[dx] = srow[x]


def draw_crisp_text(grid: list[list[int]], text: str, cx: int, y: int, font: ImageFont.ImageFont, code: int, align: str = "center") -> None:
    """Render non-antialiased 1-bit crisp text directly into the Spectra 6 nibble grid."""
    tmp = Image.new("1", (W, 80), 0)
    d = ImageDraw.Draw(tmp)
    bbox = d.textbbox((0, 0), text, font=font)
    tw = bbox[2] - bbox[0]
    d.text((-bbox[0], -bbox[1]), text, fill=1, font=font)
    px = tmp.load()
    x0 = cx - tw // 2 if align == "center" else cx
    th = min(80, bbox[3] - bbox[1] + 2)
    for yy in range(th):
        dy = y + yy
        if 0 <= dy < H:
            for xx in range(tw + 2):
                if px[xx, yy]:
                    dx = x0 + xx
                    if 0 <= dx < W:
                        grid[dy][dx] = code


def fill_rect(grid: list[list[int]], x0: int, y0: int, x1: int, y1: int, code: int) -> None:
    for y in range(max(0, y0), min(H, y1 + 1)):
        row = grid[y]
        for x in range(max(0, x0), min(W, x1 + 1)):
            row[x] = code


def stroke_rect(grid: list[list[int]], x0: int, y0: int, x1: int, y1: int, code: int, thick: int = 2) -> None:
    fill_rect(grid, x0, y0, x1, y0 + thick - 1, code)
    fill_rect(grid, x0, y1 - thick + 1, x1, y1, code)
    fill_rect(grid, x0, y0, x0 + thick - 1, y1, code)
    fill_rect(grid, x1 - thick + 1, y0, x1, y1, code)


def render_flammarion(plate_path: Path) -> tuple[str, list[list[int]]]:
    im = Image.open(plate_path).convert("RGB")
    bx0, by0, bx1, by1 = tighten_ink_bbox(im)
    crop = im.crop((max(0, bx0 - 4), max(0, by0 - 4), min(im.width, bx1 + 5), min(im.height, by1 + 5))).convert("L")
    # Clean vintage page bleed-through to crisp archival white while keeping fine woodcut lines
    cp = crop.load()
    cleaned = Image.new("L", crop.size, 255)
    clp = cleaned.load()
    for yy in range(crop.height):
        for xx in range(crop.width):
            v = (cp[xx, yy] - 58.0) * 255.0 / (206.0 - 58.0)
            clp[xx, yy] = int(round(max(0.0, min(255.0, v))))

    sc = min(520.0 / cleaned.width, 444.0 / cleaned.height)
    nw, nh = int(round(cleaned.width * sc)), int(round(cleaned.height * sc))
    resized = cleaned.resize((nw, nh), Image.Resampling.LANCZOS)
    resized = resized.filter(ImageFilter.UnsharpMask(radius=1.0, percent=135, threshold=3))

    grid = [[S6_WHITE] * W for _ in range(H)]
    art_grid = dither_bw_region(resized)
    blit_grid(grid, art_grid, 20 + (524 - nw) // 2, (H - nh) // 2)

    # Exhibition wall placard on right (x=564..776, y=28..452)
    x0, x1, y0, y1 = 564, 776, 28, 452
    cx = (x0 + x1) // 2
    stroke_rect(grid, x0, y0, x1, y1, S6_BLACK, 2)
    stroke_rect(grid, x0 + 6, y0 + 6, x1 - 6, y1 - 6, S6_BLACK, 1)
    # Celestial Blue + Golden Yellow accent bars
    fill_rect(grid, x0 + 16, y0 + 20, x1 - 16, y0 + 30, S6_BLUE)
    fill_rect(grid, x0 + 16, y0 + 34, x1 - 16, y0 + 39, S6_YELLOW)

    f_title = load_font(22, bold=True)
    f_sub = load_font(16, bold=False)
    f_meta = load_font(15, bold=True)
    f_small = load_font(13, bold=False)

    draw_crisp_text(grid, "FLAMMARION", cx, y0 + 62, f_title, S6_BLACK)
    draw_crisp_text(grid, "ENGRAVING", cx, y0 + 92, f_title, S6_BLACK)
    fill_rect(grid, x0 + 44, y0 + 132, x1 - 44, y0 + 133, S6_RED)

    draw_crisp_text(grid, "L'atmosphere:", cx, y0 + 154, f_sub, S6_BLUE)
    draw_crisp_text(grid, "meteorologie", cx, y0 + 178, f_sub, S6_BLUE)
    draw_crisp_text(grid, "populaire", cx, y0 + 202, f_sub, S6_BLUE)

    draw_crisp_text(grid, "PARIS · 1888", cx, y0 + 246, f_meta, S6_BLACK)
    draw_crisp_text(grid, "p. 163 · Woodcut", cx, y0 + 274, f_small, S6_BLACK)

    fill_rect(grid, x0 + 44, y0 + 312, x1 - 44, y0 + 313, S6_BLACK)
    draw_crisp_text(grid, "Public Domain", cx, y0 + 332, f_small, S6_BLACK)
    draw_crisp_text(grid, "Review Collection", cx, y0 + 352, f_small, S6_BLACK)
    draw_crisp_text(grid, "01 / 17", cx, y0 + 388, f_meta, S6_RED)

    return ("Flammarion Engraving (1888)", grid)


def render_jansson_slides(jansson_dir: Path) -> list[tuple[str, list[list[int]]]]:
    f_title = load_font(22, bold=True)
    f_ink = load_font(18, bold=True)
    f_auth = load_font(17, bold=True)
    f_small = load_font(14, bold=False)
    slides: list[tuple[str, list[list[int]]]] = []

    for idx, (slug, fname, line1, line2, accent, year, crop_f, masks) in enumerate(JANSSON_SPECS, start=2):
        im = Image.open(jansson_dir / fname).convert("RGB")
        w, h = im.size
        px = im.load()
        for mx0, my0, mx1, my1 in masks:
            for yy in range(int(my0 * h), min(h, int(my1 * h))):
                for xx in range(int(mx0 * w), min(w, int(mx1 * w))):
                    px[xx, yy] = (255, 255, 255)

        sub = im.crop((int(crop_f[0] * w), int(crop_f[1] * h), int(crop_f[2] * w), int(crop_f[3] * h)))
        bx0, by0, bx1, by1 = tighten_ink_bbox(sub)
        tight = sub.crop((max(0, bx0 - 4), max(0, by0 - 4), min(sub.width, bx1 + 5), min(sub.height, by1 + 5)))

        sc = min(444.0 / tight.width, 444.0 / tight.height)
        nw, nh = int(round(tight.width * sc)), int(round(tight.height * sc))
        resized = tight.resize((nw, nh), Image.Resampling.LANCZOS)
        resized = resized.filter(ImageFilter.UnsharpMask(radius=0.9, percent=105, threshold=3))

        grid = [[S6_WHITE] * W for _ in range(H)]
        art_grid = dither_spectra6_region(resized)
        blit_grid(grid, art_grid, 18 + (448 - nw) // 2, (H - nh) // 2)

        # Crisp letterpress placard on right (x=486..774, y=34..446)
        x0, x1, y0, y1 = 486, 774, 34, 446
        cx = (x0 + x1) // 2
        stroke_rect(grid, x0, y0, x1, y1, S6_BLACK, 2)
        stroke_rect(grid, x0 + 6, y0 + 6, x1 - 6, y1 - 6, S6_BLACK, 1)
        fill_rect(grid, x0 + 18, y0 + 20, x1 - 18, y0 + 34, accent)

        draw_crisp_text(grid, line1, cx, y0 + 64, f_title, S6_BLACK)
        fill_rect(grid, x0 + 36, y0 + 106, x1 - 36, y0 + 107, S6_BLACK)
        ink_text_code = S6_BLUE if accent == S6_YELLOW else accent
        draw_crisp_text(grid, line2, cx, y0 + 128, f_ink, ink_text_code)
        fill_rect(grid, x0 + 36, y0 + 166, x1 - 36, y0 + 167, S6_BLACK)

        draw_crisp_text(grid, "AUGUSTUS L. JANSSON", cx, y0 + 198, f_auth, S6_BLACK)
        draw_crisp_text(grid, "Queen City Printing Ink Co.", cx, y0 + 230, f_small, S6_BLACK)
        draw_crisp_text(grid, f"Cincinnati · {year}", cx, y0 + 258, f_small, S6_BLACK)

        # Color-matched decorative diamond
        for dy in range(-7, 8):
            span = 7 - abs(dy)
            fill_rect(grid, cx - span, y0 + 308 + dy, cx + span, y0 + 308 + dy, accent)

        draw_crisp_text(grid, f"{idx:02d} / 17", cx, y0 + 356, f_auth, S6_BLACK)

        slides.append((f"Jansson {year} - {slug}", grid))
    return slides


def detect_delsarte_grid(gray: Image.Image) -> tuple[list[int], list[int]]:
    w, h = gray.size
    px = gray.load()

    def find_v(x_lo: int, x_hi: int) -> int:
        best = (-1, x_lo)
        for x in range(x_lo, x_hi):
            cnt = sum(1 for y in range(int(h * 0.12), int(h * 0.80))
                      if min(px[xx, y] for xx in range(max(0, x - 2), min(w, x + 3))) < 170)
            if cnt > best[0]:
                best = (cnt, x)
        return best[1]

    def find_h(y_lo: int, y_hi: int) -> int:
        best = (-1, y_lo)
        for y in range(y_lo, y_hi):
            cnt = sum(1 for x in range(int(w * 0.10), int(w * 0.90))
                      if min(px[x, yy] for yy in range(max(0, y - 2), min(h, y + 3))) < 170)
            if cnt > best[0]:
                best = (cnt, y)
        return best[1]

    xs = [find_v(int(w * 0.06), int(w * 0.14)), find_v(int(w * 0.32), int(w * 0.42)),
          find_v(int(w * 0.59), int(w * 0.69)), find_v(int(w * 0.86), int(w * 0.95))]
    ys = [find_h(int(h * 0.09), int(h * 0.14)), find_h(int(h * 0.31), int(h * 0.37)),
          find_h(int(h * 0.55), int(h * 0.61)), find_h(int(h * 0.78), int(h * 0.84))]
    return xs, ys


def render_delsarte_slides(plate_path: Path) -> list[tuple[str, list[list[int]]]]:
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
    scale = min(690.0 / max_w, 330.0 / max_h)

    f_label = load_font(28, bold=True)
    f_sub = load_font(16, bold=False)

    slides: list[tuple[str, list[list[int]]]] = []
    slide_num = 9
    for r in range(3):
        for c in range(3):
            x0, y0, x1, y1 = bboxes[r][c]
            pad = 4
            crop = gray.crop((x0 - pad, y0 - pad, x1 + pad + 1, y1 + pad + 1))
            cp = crop.load()
            cleaned = Image.new("L", crop.size, 255)
            clp = cleaned.load()
            for yy in range(crop.height):
                for xx in range(crop.width):
                    v = (cp[xx, yy] - 55.0) * 255.0 / (205.0 - 55.0)
                    clp[xx, yy] = int(round(max(0.0, min(255.0, v))))
            nw, nh = int(round(cleaned.width * scale)), int(round(cleaned.height * scale))
            resized = cleaned.resize((nw, nh), Image.Resampling.LANCZOS)
            resized = resized.filter(ImageFilter.UnsharpMask(radius=1.2, percent=125, threshold=4))

            grid = [[S6_WHITE] * W for _ in range(H)]
            eye_grid = dither_bw_region(resized)
            blit_grid(grid, eye_grid, (W - nw) // 2, (382 - nh) // 2 + 6)

            # Dotted horizontal divider + museum label + bold 3x3 RED gaze matrix
            for xx in range(32, W - 32, 4):
                fill_rect(grid, xx, 394, xx + 1, 395, S6_BLACK)

            label = DELSARTE_LABELS[r][c]
            draw_crisp_text(grid, label, 36, 412, f_label, S6_BLACK, align="left")
            draw_crisp_text(grid, f"Delsarte System · 1886  ({slide_num:02d} / 17)", 36, 446, f_sub, S6_BLUE, align="left")

            gx0, gy0 = W - 92, 408
            for gr in range(3):
                for gc in range(3):
                    cx = gx0 + gc * 18
                    cy = gy0 + gr * 18
                    if gr == r and gc == c:
                        fill_rect(grid, cx, cy, cx + 11, cy + 11, S6_RED)
                    else:
                        stroke_rect(grid, cx + 2, cy + 2, cx + 9, cy + 9, S6_BLACK, 2)

            slides.append((f"Delsarte 1886 - {label}", grid))
            slide_num += 1
    return slides


def pack_spectra6_4bpp(grid: list[list[int]]) -> bytes:
    buf = bytearray(RAW_BYTES)
    pos = 0
    for y in range(H):
        row = grid[y]
        for x in range(0, W, 2):
            buf[pos] = ((row[x] & 0x0F) << 4) | (row[x + 1] & 0x0F)
            pos += 1
    return bytes(buf)


def unpack_spectra6_4bpp(data: bytes) -> list[list[int]]:
    assert len(data) == RAW_BYTES
    grid = [[S6_WHITE] * W for _ in range(H)]
    pos = 0
    for y in range(H):
        row = grid[y]
        for x in range(0, W, 2):
            b = data[pos]
            pos += 1
            row[x] = (b >> 4) & 0x0F
            row[x + 1] = b & 0x0F
    return grid


def render_preview(grid: list[list[int]]) -> Image.Image:
    im = Image.new("RGB", (W, H))
    px = im.load()
    for y in range(H):
        row = grid[y]
        for x in range(W):
            px[x, y] = SPECTRA6_RGB[row[x]]
    return im


def write_compressed_header(path: Path, slides_z: list[tuple[str, bytes]]) -> tuple[int, str]:
    blob = bytearray()
    offsets: list[tuple[int, int]] = []
    for _, zdata in slides_z:
        offsets.append((len(blob), len(zdata)))
        blob.extend(zdata)

    sha256 = hashlib.sha256(blob).hexdigest()
    lines = [
        "#pragma once",
        "// Generated by projects/reterminal-e1002/tools/build_spectra6_gallery.py",
        "// 17 native 800x480 6-color Spectra 6 (ED2208) frames, zlib-compressed (level 9)",
        f"// Total compressed bytes: {len(blob)} (uncompressed: {len(slides_z) * RAW_BYTES} B)",
        f"// SHA-256 (compressed blob): {sha256}",
        "#include <stdint.h>",
        "#include <stddef.h>",
        "#include <pgmspace.h>",
        "",
        f"static constexpr uint8_t E1002_SLIDE_COUNT = {len(slides_z)};",
        f"static constexpr uint16_t E1002_W = {W};",
        f"static constexpr uint16_t E1002_H = {H};",
        f"static constexpr size_t E1002_RAW_FRAME_BYTES = {RAW_BYTES};",
        f'static const char E1002_PACK_SHA256[] = "{sha256}";',
        "",
        "struct E1002SlideMeta {",
        "    const char *label;",
        "    uint32_t offset;",
        "    uint32_t comp_len;",
        "};",
        "",
        "static const E1002SlideMeta E1002_SLIDES[E1002_SLIDE_COUNT] = {",
    ]
    for i, ((lbl, _), (off, clen)) in enumerate(zip(slides_z, offsets)):
        comma = "," if i + 1 < len(slides_z) else ""
        lines.append(f'    {{"{lbl}", {off}U, {clen}U}}{comma}')
    lines.append("};")
    lines.append("")
    lines.append(f"const uint8_t E1002_PACK_BLOB[{len(blob)}] PROGMEM = {{")
    for off in range(0, len(blob), 20):
        chunk = blob[off : off + 20]
        row = ",".join(f"0x{b:02X}" for b in chunk)
        comma = "," if off + 20 < len(blob) else ""
        lines.append(f"    {row}{comma}")
    lines.append("};")
    lines.append("")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines), encoding="utf-8")
    return len(blob), sha256


def main() -> None:
    repo = Path(__file__).resolve().parents[3]
    parser = argparse.ArgumentParser(description="Build 17 800x480 Spectra 6 slides for reTerminal E1002.")
    parser.add_argument("--flammarion", type=Path, default=repo / "projects" / "reterminal-e1002" / "artwork" / "flammarion-1888-engraving.jpg")
    parser.add_argument("--jansson-dir", type=Path, default=repo / "projects" / "inkplate-2" / "artwork" / "jansson")
    parser.add_argument("--delsarte-plate", type=Path, default=repo / "projects" / "inkplate-2" / "artwork" / "delsarte-1886-eyeball-plate.jpg")
    parser.add_argument("--header", type=Path, default=repo / "projects" / "reterminal-e1002" / "firmware" / "ReTerminalE1002Gallery" / "spectra6_gallery.h")
    parser.add_argument("--sheet", type=Path, default=repo / "projects" / "reterminal-e1002" / "previews" / "e1002-17slides-sheet.png")
    parser.add_argument("--flammarion-preview", type=Path, default=repo / "projects" / "reterminal-e1002" / "previews" / "e1002-flammarion-800x480.png")
    parser.add_argument("--jansson-preview", type=Path, default=repo / "projects" / "reterminal-e1002" / "previews" / "e1002-golden-bear-800x480.png")
    args = parser.parse_args()

    slides = [render_flammarion(args.flammarion)] + render_jansson_slides(args.jansson_dir) + render_delsarte_slides(args.delsarte_plate)
    assert len(slides) == 17

    slides_z: list[tuple[str, bytes]] = []
    decoded_previews: list[Image.Image] = []
    for i, (lbl, grid) in enumerate(slides):
        raw = pack_spectra6_4bpp(grid)
        z = zlib.compress(raw, level=9)
        # Round-trip verify zlib decompression + 4bpp unpacking!
        dec_raw = zlib.decompress(z)
        assert dec_raw == raw, f"Zlib round-trip failed on slide {i}"
        dec_grid = unpack_spectra6_4bpp(dec_raw)
        assert dec_grid == grid, f"4-BPP unpack failed on slide {i}"
        slides_z.append((lbl, z))
        decoded_previews.append(render_preview(dec_grid))
        print(f"  [{i:02d}] {lbl:36s}: {len(z):6d} B ({len(z)*100/RAW_BYTES:4.1f}%)")

    total_z, sha = write_compressed_header(args.header, slides_z)
    print(f"TOTAL: 17 slides compressed = {total_z} B ({total_z/1024:.1f} KiB), sha256={sha[:16]}...")

    # Save full-res 800x480 samples
    args.flammarion_preview.parent.mkdir(parents=True, exist_ok=True)
    decoded_previews[0].save(args.flammarion_preview, format="PNG")
    decoded_previews[3].save(args.jansson_preview, format="PNG")

    # Save 3x6 contact sheet (half-res 400x240 tiles for crisp overview)
    tw, th, pad = 400, 240, 12
    sheet = Image.new("RGB", (3 * tw + 4 * pad, 6 * th + 7 * pad), (42, 40, 38))
    for i, prev in enumerate(decoded_previews):
        r, c = divmod(i, 3)
        tile = prev.resize((tw, th), Image.Resampling.LANCZOS)
        sheet.paste(tile, (pad + c * (tw + pad), pad + r * (th + pad)))
    sheet.save(args.sheet, format="PNG")
    print(f"Saved previews: {args.sheet}, {args.flammarion_preview}, {args.jansson_preview}")


if __name__ == "__main__":
    main()
