#!/usr/bin/env python3
"""Generate 17 native 1024x600 widescreen museum-gallery JPEG slides for the
Elecrow CrowPanel Advanced ESP32-P4 HMI (1024x600 MIPI-DSI 16-bit IPS + GT911 touch):
  - Slide 01:    Flammarion Engraving (1888, public domain; Public Domain Review)
  - Slides 02-08: 7 Augustus L. Jansson / Queen City Printing Ink Co. prints (1903-1907)
  - Slides 09-17: 9 Delsarte "Attitudes of the Eyeball" plates (Genevieve Stebbins, 1886)

Outputs:
  - p4_gallery_data.h: C++ header embedding all 17 baseline JPEGs (~800-950 KiB total)
    decoded on-chip into ESP32-P4 PSRAM via JPEGDEC for instant 1:1 LVGL display.
  - Previews: 17-slide contact sheet + full-size 1024x600 representative previews.
"""
from __future__ import annotations

import argparse
import io
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W = 1024
H = 600
PAPER_CREAM = (247, 242, 229)
INK_DARK = (26, 24, 22)
INK_MUTED = (96, 88, 78)
CRIMSON = (182, 38, 34)
CELESTIAL_BLUE = (42, 76, 138)
GOLD = (212, 168, 26)

JANSSON_SPECS = [
    ("shepherdess", "01-shepherdess-1906.jpg", "QUEEN CITY INK", "PINK TINT 3576", (214, 126, 118), "1906",
     (0.25, 0.03, 0.92, 0.935), [(0.57, 0.89, 0.76, 0.94)]),
    ("bison-rider", "02-bison-rider-1906.jpg", "INK HABIT PAYS", "PERSIAN ORANGE", (218, 108, 22), "1906",
     (0.05, 0.04, 0.92, 0.905), [(0.59, 0.84, 0.81, 0.91)]),
    ("golden-bear", "03-golden-bear-1906.jpg", "HD BOOK INK", "GOLDEN YELLOW", (212, 168, 18), "1906",
     (0.06, 0.03, 0.97, 0.905), []),
    ("giraffe", "04-giraffe-1904.jpg", "QUEEN CITY INK", "MAGENTA & GREEN", (62, 148, 66), "1904",
     (0.06, 0.06, 0.93, 0.90), []),
    ("bronze-lion", "05-bronze-lion-1906.jpg", "ME FOR Q.C. INK", "BRONZE RED 605", (166, 44, 34), "1906",
     (0.06, 0.05, 0.92, 0.91), []),
    ("red-hat", "06-red-hat-1904.jpg", "HD BOOK INK", "RED 2534 & GREEN", (196, 42, 62), "1904",
     (0.18, 0.03, 0.82, 0.91), [(0.00, 0.71, 0.36, 0.92), (0.66, 0.72, 1.00, 0.92)]),
    ("basketball", "07-basketball-1904.jpg", "HD BOOK INK", "BLUE & BROWN", (52, 108, 164), "1904",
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


def estimate_paper_color(img: Image.Image) -> tuple[int, int, int]:
    w, h = img.size
    px = img.load()
    rs, gs, bs = [], [], []
    for y in range(0, h, max(1, h // 40)):
        for x in range(0, w, max(1, w // 40)):
            r, g, b = px[x, y]
            if r > 215 and g > 210 and b > 190 and (max(r, g, b) - min(r, g, b)) < 38:
                rs.append(r)
                gs.append(g)
                bs.append(b)
    if len(rs) < 12:
        return PAPER_CREAM
    rs.sort(); gs.sort(); bs.sort()
    m = len(rs) // 2
    return (rs[m], gs[m], bs[m])


def tighten_ink_bbox(img: Image.Image, paper: tuple[int, int, int]) -> tuple[int, int, int, int]:
    w, h = img.size
    px = img.load()
    pr, pg, pb = paper
    minx, miny, maxx, maxy = w, h, 0, 0
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            if abs(r - pr) + abs(g - pg) + abs(b - pb) > 62 or min(r, g, b) < 185:
                if x < minx: minx = x
                if x > maxx: maxx = x
                if y < miny: miny = y
                if y > maxy: maxy = y
    if minx >= maxx or miny >= maxy:
        return (0, 0, w - 1, h - 1)
    return (minx, miny, maxx, maxy)


def blend_onto_paper(canvas: Image.Image, art: Image.Image, dst_x: int, dst_y: int, paper: tuple[int, int, int]) -> None:
    cw, ch = canvas.size
    aw, ah = art.size
    cpx = canvas.load()
    apx = art.load()
    pr, pg, pb = paper
    for y in range(ah):
        dy = dst_y + y
        if dy < 0 or dy >= ch:
            continue
        for x in range(aw):
            dx = dst_x + x
            if dx < 0 or dx >= cw:
                continue
            r, g, b = apx[x, y]
            sat = max(r, g, b) - min(r, g, b)
            diff = abs(r - pr) + abs(g - pg) + abs(b - pb)
            if min(r, g, b) > 188 and sat < 36 and diff < 54:
                continue
            if min(r, g, b) > 175 and sat < 42 and diff < 78:
                alpha = max(0.0, min(1.0, (diff - 50.0) / 28.0))
                cr, cg, cb = cpx[dx, dy]
                cpx[dx, dy] = (
                    int(round(cr * (1.0 - alpha) + r * alpha)),
                    int(round(cg * (1.0 - alpha) + g * alpha)),
                    int(round(cb * (1.0 - alpha) + b * alpha)),
                )
                continue
            cpx[dx, dy] = (r, g, b)


def draw_placard_frame(d: ImageDraw.ImageDraw, x0: int, y0: int, x1: int, y1: int, accent: tuple[int, int, int]) -> None:
    d.rectangle([x0, y0, x1, y1], outline=INK_DARK, width=2)
    d.rectangle([x0 + 7, y0 + 7, x1 - 7, y1 - 7], outline=INK_MUTED, width=1)
    d.rectangle([x0 + 20, y0 + 22, x1 - 20, y0 + 34], fill=accent)


def render_flammarion(plate_path: Path) -> tuple[str, str, Image.Image]:
    im = Image.open(plate_path).convert("RGB")
    bx0, by0, bx1, by1 = tighten_ink_bbox(im, PAPER_CREAM)
    crop = im.crop((max(0, bx0 - 4), max(0, by0 - 4), min(im.width, bx1 + 5), min(im.height, by1 + 5))).convert("L")
    cp = crop.load()
    tinted = Image.new("RGB", crop.size, PAPER_CREAM)
    tp = tinted.load()
    for yy in range(crop.height):
        for xx in range(crop.width):
            t = max(0.0, min(1.0, (cp[xx, yy] - 54.0) / (206.0 - 54.0)))
            tp[xx, yy] = (
                int(round(INK_DARK[0] * (1.0 - t) + PAPER_CREAM[0] * t)),
                int(round(INK_DARK[1] * (1.0 - t) + PAPER_CREAM[1] * t)),
                int(round(INK_DARK[2] * (1.0 - t) + PAPER_CREAM[2] * t)),
            )

    sc = min(650.0 / tinted.width, 500.0 / tinted.height)
    nw, nh = int(round(tinted.width * sc)), int(round(tinted.height * sc))
    resized = tinted.resize((nw, nh), Image.Resampling.LANCZOS)
    resized = resized.filter(ImageFilter.UnsharpMask(radius=0.8, percent=120, threshold=3))

    canvas = Image.new("RGB", (W, H), PAPER_CREAM)
    d = ImageDraw.Draw(canvas)
    # Keep artwork cleanly centered above y=528 so floating control pill never obscures it
    canvas.paste(resized, (28 + (650 - nw) // 2, 24 + (500 - nh) // 2))

    # Right-side museum placard
    x0, y0, x1, y1 = 710, 32, 990, 514
    cx = (x0 + x1) // 2
    draw_placard_frame(d, x0, y0, x1, y1, CELESTIAL_BLUE)
    d.rectangle([x0 + 20, y0 + 38, x1 - 20, y0 + 44], fill=GOLD)

    f_title = load_font(26, bold=True)
    f_sub = load_font(19, bold=False)
    f_meta = load_font(18, bold=True)
    f_small = load_font(15, bold=False)

    d.text((cx, y0 + 86), "FLAMMARION", font=f_title, fill=INK_DARK, anchor="mm")
    d.text((cx, y0 + 120), "ENGRAVING", font=f_title, fill=INK_DARK, anchor="mm")
    d.line([(x0 + 50, y0 + 154), (x1 - 50, y0 + 154)], fill=CRIMSON, width=2)

    d.text((cx, y0 + 188), "L'atmosphere:", font=f_sub, fill=CELESTIAL_BLUE, anchor="mm")
    d.text((cx, y0 + 216), "meteorologie", font=f_sub, fill=CELESTIAL_BLUE, anchor="mm")
    d.text((cx, y0 + 244), "populaire", font=f_sub, fill=CELESTIAL_BLUE, anchor="mm")

    d.text((cx, y0 + 296), "PARIS · 1888", font=f_meta, fill=INK_DARK, anchor="mm")
    d.text((cx, y0 + 324), "p. 163 · Woodcut", font=f_small, fill=INK_MUTED, anchor="mm")

    d.line([(x0 + 50, y0 + 362), (x1 - 50, y0 + 362)], fill=INK_MUTED, width=1)
    d.text((cx, y0 + 390), "Public Domain", font=f_small, fill=INK_MUTED, anchor="mm")
    d.text((cx, y0 + 412), "Review Collection", font=f_small, fill=INK_MUTED, anchor="mm")
    d.text((cx, y0 + 450), "01 / 17", font=f_meta, fill=CRIMSON, anchor="mm")
    return ("flammarion", "Flammarion Engraving (1888)", canvas)


def render_jansson_slides(jansson_dir: Path) -> list[tuple[str, str, Image.Image]]:
    f_title = load_font(25, bold=True)
    f_ink = load_font(20, bold=True)
    f_auth = load_font(19, bold=True)
    f_small = load_font(16, bold=False)
    slides: list[tuple[str, str, Image.Image]] = []

    for idx, (slug, fname, line1, line2, accent, year, crop_f, masks) in enumerate(JANSSON_SPECS, start=2):
        im = Image.open(jansson_dir / fname).convert("RGB")
        paper = estimate_paper_color(im)
        w, h = im.size
        px = im.load()
        for mx0, my0, mx1, my1 in masks:
            for yy in range(int(my0 * h), min(h, int(my1 * h))):
                for xx in range(int(mx0 * w), min(w, int(mx1 * w))):
                    px[xx, yy] = paper

        sub = im.crop((int(crop_f[0] * w), int(crop_f[1] * h), int(crop_f[2] * w), int(crop_f[3] * h)))
        bx0, by0, bx1, by1 = tighten_ink_bbox(sub, paper)
        tight = sub.crop((max(0, bx0 - 4), max(0, by0 - 4), min(sub.width, bx1 + 5), min(sub.height, by1 + 5)))

        sc = min(590.0 / tight.width, 496.0 / tight.height)
        nw, nh = int(round(tight.width * sc)), int(round(tight.height * sc))
        resized = tight.resize((nw, nh), Image.Resampling.LANCZOS)
        resized = resized.filter(ImageFilter.UnsharpMask(radius=0.8, percent=95, threshold=3))

        canvas = Image.new("RGB", (W, H), paper)
        d = ImageDraw.Draw(canvas)
        blend_onto_paper(canvas, resized, 34 + (596 - nw) // 2, 24 + (496 - nh) // 2, paper)

        # Specimen placard on right
        x0, y0, x1, y1 = 668, 36, 986, 510
        cx = (x0 + x1) // 2
        draw_placard_frame(d, x0, y0, x1, y1, accent)

        d.text((cx, y0 + 78), line1, font=f_title, fill=INK_DARK, anchor="mm")
        d.line([(x0 + 44, y0 + 114), (x1 - 44, y0 + 114)], fill=INK_DARK, width=1)
        ink_color = (156, 118, 12) if accent == (212, 168, 18) else accent
        d.text((cx, y0 + 144), line2, font=f_ink, fill=ink_color, anchor="mm")
        d.line([(x0 + 44, y0 + 176), (x1 - 44, y0 + 176)], fill=INK_DARK, width=1)

        d.text((cx, y0 + 224), "AUGUSTUS L. JANSSON", font=f_auth, fill=INK_DARK, anchor="mm")
        d.text((cx, y0 + 258), "Queen City Printing Ink Co.", font=f_small, fill=INK_MUTED, anchor="mm")
        d.text((cx, y0 + 286), f"Cincinnati · {year}", font=f_small, fill=INK_MUTED, anchor="mm")

        # Decorative diamond swatch
        d.polygon([(cx, y0 + 332), (cx + 12, y0 + 344), (cx, y0 + 356), (cx - 12, y0 + 344)], fill=accent)
        d.text((cx, y0 + 412), f"{idx:02d} / 17", font=f_auth, fill=INK_DARK, anchor="mm")
        slides.append((slug, f"Jansson {year} - {slug}", canvas))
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


def render_delsarte_slides(plate_path: Path) -> list[tuple[str, str, Image.Image]]:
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
    scale = min(840.0 / max_w, 360.0 / max_h)

    f_label = load_font(30, bold=True)
    f_sub = load_font(17, bold=False)

    slides: list[tuple[str, str, Image.Image]] = []
    slide_num = 9
    for r in range(3):
        for c in range(3):
            x0, y0, x1, y1 = bboxes[r][c]
            pad = 4
            crop = gray.crop((x0 - pad, y0 - pad, x1 + pad + 1, y1 + pad + 1))
            cp = crop.load()
            tinted = Image.new("RGB", crop.size, PAPER_CREAM)
            tp = tinted.load()
            for yy in range(crop.height):
                for xx in range(crop.width):
                    t = max(0.0, min(1.0, (cp[xx, yy] - 55.0) / (205.0 - 55.0)))
                    tp[xx, yy] = (
                        int(round(INK_DARK[0] * (1.0 - t) + PAPER_CREAM[0] * t)),
                        int(round(INK_DARK[1] * (1.0 - t) + PAPER_CREAM[1] * t)),
                        int(round(INK_DARK[2] * (1.0 - t) + PAPER_CREAM[2] * t)),
                    )
            nw, nh = int(round(tinted.width * scale)), int(round(tinted.height * scale))
            resized = tinted.resize((nw, nh), Image.Resampling.LANCZOS)
            resized = resized.filter(ImageFilter.UnsharpMask(radius=1.0, percent=115, threshold=4))

            canvas = Image.new("RGB", (W, H), PAPER_CREAM)
            d = ImageDraw.Draw(canvas)
            d.rectangle([20, 18, W - 21, 520], outline=INK_DARK, width=2)
            d.rectangle([26, 24, W - 27, 514], outline=INK_MUTED, width=1)

            canvas.paste(resized, ((W - nw) // 2, 42 + (366 - nh) // 2))
            d.line([(56, 424), (W - 57, 424)], fill=INK_MUTED, width=1)

            label = DELSARTE_LABELS[r][c]
            d.text((62, 454), label, font=f_label, fill=INK_DARK, anchor="lm")
            d.text((62, 488), f"DELSARTE · ATTITUDES OF THE EYEBALL (1886)   ·   {slide_num:02d} / 17",
                   font=f_sub, fill=INK_MUTED, anchor="lm")

            # 3x3 crimson gaze matrix on bottom right of plate
            cell, gap = 14, 4
            gx0 = W - 114
            gy0 = 442
            for mr in range(3):
                for mc in range(3):
                    rx = gx0 + mc * (cell + gap)
                    ry = gy0 + mr * (cell + gap)
                    if mr == r and mc == c:
                        d.rectangle([rx, ry, rx + cell - 1, ry + cell - 1], fill=CRIMSON, outline=INK_DARK)
                    else:
                        d.rectangle([rx, ry, rx + cell - 1, ry + cell - 1], outline=INK_MUTED)

            slides.append((f"eye-{slide_num:02d}", f"Delsarte - {label}", canvas))
            slide_num += 1
    return slides


def encode_baseline_jpeg(img: Image.Image, quality: int = 82) -> bytes:
    buf = io.BytesIO()
    img.save(buf, format="JPEG", quality=quality, progressive=False, optimize=True, subsampling=2)
    return buf.getvalue()


def write_header(slides: list[tuple[str, str, bytes]], out_h: Path) -> None:
    total = sum(len(b) for _, _, b in slides)
    lines = [
        "// SPDX-License-Identifier: MIT",
        "// Auto-generated by build_p4_gallery.py — 17 native 1024x600 slides for CrowPanel P4",
        "#pragma once",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        "namespace p4_gallery {",
        f"constexpr int SLIDE_COUNT = {len(slides)};",
        f"constexpr int SLIDE_W = {W};",
        f"constexpr int SLIDE_H = {H};",
        f"// Total embedded baseline JPEG payload: {total} bytes ({total / 1024.0:.1f} KiB)",
        "",
    ]
    for i, (slug, title, data) in enumerate(slides):
        lines.append(f"// Slide {i + 1:02d}: {title} ({len(data)} bytes)")
        lines.append(f"static const uint8_t kSlideJpg_{i:02d}[{len(data)}] = {{")
        for off in range(0, len(data), 16):
            chunk = data[off : off + 16]
            lines.append("  " + ", ".join(f"0x{b:02x}" for b in chunk) + ",")
        lines.append("};")
        lines.append("")

    lines.append("struct SlideMeta {")
    lines.append("  const char *slug;")
    lines.append("  const char *title;")
    lines.append("  const uint8_t *jpg;")
    lines.append("  size_t jpg_len;")
    lines.append("};")
    lines.append("")
    lines.append("static const SlideMeta kSlides[SLIDE_COUNT] = {")
    for i, (slug, title, _) in enumerate(slides):
        lines.append(f'  {{"{slug}", "{title}", kSlideJpg_{i:02d}, sizeof(kSlideJpg_{i:02d})}},')
    lines.append("};")
    lines.append("}  // namespace p4_gallery")
    lines.append("")
    out_h.write_text("\n".join(lines), encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--artwork-dir", type=Path, required=True)
    parser.add_argument("--out-header", type=Path, required=True)
    parser.add_argument("--preview-dir", type=Path, required=True)
    parser.add_argument("--artifact-dir", type=Path, default=None)
    parser.add_argument("--quality", type=int, default=82)
    args = parser.parse_args()

    args.out_header.parent.mkdir(parents=True, exist_ok=True)
    args.preview_dir.mkdir(parents=True, exist_ok=True)

    slides_img: list[tuple[str, str, Image.Image]] = []
    slides_img.append(render_flammarion(args.artwork_dir / "flammarion-1888-engraving.jpg"))
    slides_img.extend(render_jansson_slides(args.artwork_dir / "jansson"))
    slides_img.extend(render_delsarte_slides(args.artwork_dir / "delsarte-1886-eyeball-plate.jpg"))

    slides_jpg: list[tuple[str, str, bytes]] = []
    total = 0
    for slug, title, img in slides_img:
        # Use slightly tighter quality for high-frequency Flammarion woodcut if needed to stay compact
        q = args.quality - 6 if slug == "flammarion" else args.quality
        jpg = encode_baseline_jpeg(img, quality=q)
        slides_jpg.append((slug, title, jpg))
        total += len(jpg)
        print(f"  {slug:16s} {len(jpg):6d} B  ({title})")

    print(f"Total 1024x600 JPEG payload: {total} bytes ({total / 1024.0:.1f} KiB)")
    write_header(slides_jpg, args.out_header)
    print(f"Wrote {args.out_header}")

    # Contact sheet (6x3 thumbnails)
    cols, rows = 6, 3
    tw, th, pad, top = 224, 131, 14, 46
    sw = cols * tw + (cols + 1) * pad
    sh = top + rows * th + (rows + 1) * pad
    sheet = Image.new("RGB", (sw, sh), (16, 28, 36))
    sd = ImageDraw.Draw(sheet)
    f_hdr = load_font(18, bold=True)
    f_cap = load_font(12, bold=False)
    sd.text((sw // 2, 23),
            "CROWPANEL ESP32-P4 (1024×600 IPS) — ALL 17 PRINT GALLERY SLIDES + WEATHER APP",
            font=f_hdr, fill=(239, 244, 239), anchor="mm")
    for i, (slug, title, img) in enumerate(slides_img):
        r, c = divmod(i, cols)
        x = pad + c * (tw + pad)
        y = top + pad + r * (th + pad)
        sheet.paste(img.resize((tw, th), Image.Resampling.LANCZOS), (x, y))
        sd.rectangle([x, y, x + tw - 1, y + th - 1], outline=(70, 96, 108), width=1)

    # Slot 18 info tile
    x18 = pad + 5 * (tw + pad)
    y18 = top + pad + 2 * (th + pad)
    sd.rectangle([x18, y18, x18 + tw - 1, y18 + th - 1], fill=(28, 44, 53), outline=(169, 217, 190), width=2)
    sd.text((x18 + tw // 2, y18 + 30), "17 SLIDES · 1024×600", font=load_font(15, bold=True), fill=(169, 217, 190), anchor="mm")
    sd.text((x18 + tw // 2, y18 + 58), "Home / Weather / Cameras", font=f_cap, fill=(239, 244, 239), anchor="mm")
    sd.text((x18 + tw // 2, y18 + 78), "+ Print Gallery Tab", font=f_cap, fill=(239, 244, 239), anchor="mm")
    sd.text((x18 + tw // 2, y18 + 104), f"{total / 1024.0:.0f} KiB JPEG · Auto 12s", font=f_cap, fill=(154, 174, 180), anchor="mm")

    sheet.save(args.preview_dir / "p4-17slides-sheet.png")
    slides_img[0][2].save(args.preview_dir / "p4-flammarion-1024x600.png")
    slides_img[3][2].save(args.preview_dir / "p4-golden-bear-1024x600.png")
    if args.artifact_dir:
        sheet.save(args.artifact_dir / "p4-17slides-sheet.png")
        slides_img[0][2].save(args.artifact_dir / "p4-flammarion-1024x600.png")
        slides_img[3][2].save(args.artifact_dir / "p4-golden-bear-1024x600.png")


if __name__ == "__main__":
    main()
