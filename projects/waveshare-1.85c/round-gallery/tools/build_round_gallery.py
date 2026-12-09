#!/usr/bin/env python3
"""Generate 17 native 360x360 round-screen medallion slides for the
Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN (360x360 circular IPS ST77916):
  - Slide 0:     Flammarion Engraving (1888, public domain; Public Domain Review)
  - Slides 1-7:  7 Augustus L. Jansson / Queen City Printing Ink Co. prints (1903-1907)
  - Slides 8-16: 9 Delsarte "Attitudes of the Eyeball" plates (Genevieve Stebbins, 1886)

Each slide is composed specifically for the circular 360x360 aperture (R=180, safe art R<=164):
  - Ink-pixel circle-fitting maximizes each illustration inside the round bezel with zero clipping.
  - Seamless warm archival cream matting + double circular medallion rings.
  - Encoded as non-progressive baseline JPEG (compatible with ESP-IDF esp_jpeg_decode / tjpgd)
    embedded in round_gallery_data.h so all 17 full-color slides fit comfortably inside the
    existing 3 MB factory partition without modifying bootloader, partition table, NVS, or models.
"""
from __future__ import annotations

import argparse
import io
import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

SIZE = 360
CX = SIZE // 2
CY = SIZE // 2
PAPER_CREAM = (247, 242, 229)
INK_DARK = (26, 24, 22)
INK_MUTED = (92, 84, 74)
CRIMSON = (182, 38, 34)

JANSSON_SPECS = [
    ("shepherdess", "01-shepherdess-1906.jpg", "Shepherdess", "1906", (214, 126, 118),
     (0.25, 0.03, 0.92, 0.935), [(0.57, 0.89, 0.76, 0.94)]),
    ("bison-rider", "02-bison-rider-1906.jpg", "Bison Rider", "1906", (218, 108, 22),
     (0.05, 0.04, 0.92, 0.905), [(0.59, 0.84, 0.81, 0.91)]),
    ("golden-bear", "03-golden-bear-1906.jpg", "Golden Bear", "1906", (212, 168, 18),
     (0.06, 0.03, 0.97, 0.905), []),
    ("giraffe", "04-giraffe-1904.jpg", "Giraffe", "1904", (62, 148, 66),
     (0.06, 0.06, 0.93, 0.90), []),
    ("bronze-lion", "05-bronze-lion-1906.jpg", "Bronze Lion", "1906", (166, 44, 34),
     (0.06, 0.05, 0.92, 0.91), []),
    ("red-hat", "06-red-hat-1904.jpg", "Red Hat", "1904", (196, 42, 62),
     (0.18, 0.03, 0.82, 0.91), [(0.00, 0.71, 0.36, 0.92), (0.66, 0.72, 1.00, 0.92)]),
    ("basketball", "07-basketball-1904.jpg", "Basketball", "1904", (52, 108, 164),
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
    """Estimate warm paper tone from bright background pixels."""
    w, h = img.size
    px = img.load()
    rs, gs, bs = [], [], []
    step_x = max(1, w // 40)
    step_y = max(1, h // 40)
    for y in range(0, h, step_y):
        for x in range(0, w, step_x):
            r, g, b = px[x, y]
            if r > 215 and g > 210 and b > 190 and (max(r, g, b) - min(r, g, b)) < 38:
                rs.append(r)
                gs.append(g)
                bs.append(b)
    if len(rs) < 12:
        return PAPER_CREAM
    rs.sort()
    gs.sort()
    bs.sort()
    mid = len(rs) // 2
    return (rs[mid], gs[mid], bs[mid])


def make_medallion_canvas(paper: tuple[int, int, int], accent: tuple[int, int, int]) -> Image.Image:
    """Create a 360x360 warm archival medallion with dark outer bezel margin and double ring."""
    img = Image.new("RGB", (SIZE, SIZE), (12, 12, 14))
    d = ImageDraw.Draw(img)
    # Full visible circular paper field (R=179 so hardware bezel covers cleanly)
    d.ellipse([CX - 179, CY - 179, CX + 179, CY + 179], fill=paper)
    # Subtle antique outer & inner medallion rings well inside physical aperture
    d.ellipse([CX - 173, CY - 173, CX + 173, CY + 173], outline=INK_DARK, width=1)
    d.ellipse([CX - 169, CY - 169, CX + 169, CY + 169], outline=accent, width=2)
    return img


def find_ink_enclosing_circle(img: Image.Image, paper: tuple[int, int, int]) -> tuple[float, float, float]:
    """Compute a tight enclosing circle (cx, cy, radius) around all non-background ink pixels."""
    w, h = img.size
    px = img.load()
    pr, pg, pb = paper
    pts: list[tuple[int, int]] = []
    # Sample every 2px for speed while catching fine edges
    for y in range(0, h, 2):
        for x in range(0, w, 2):
            r, g, b = px[x, y]
            dist = abs(r - pr) + abs(g - pg) + abs(b - pb)
            if dist > 62 or min(r, g, b) < 180:
                pts.append((x, y))
    if not pts:
        return (w / 2.0, h / 2.0, math.hypot(w / 2.0, h / 2.0))

    # Start from bounding-box center, then iteratively nudge center toward farthest ink point
    minx = min(p[0] for p in pts)
    maxx = max(p[0] for p in pts)
    miny = min(p[1] for p in pts)
    maxy = max(p[1] for p in pts)
    cx = (minx + maxx) / 2.0
    cy = (miny + maxy) / 2.0
    step = max(maxx - minx, maxy - miny) * 0.25
    for _ in range(32):
        far_pt = max(pts, key=lambda p: (p[0] - cx) ** 2 + (p[1] - cy) ** 2)
        dx = far_pt[0] - cx
        dy = far_pt[1] - cy
        d = math.hypot(dx, dy)
        if d > 1e-6:
            cx += (dx / d) * step * 0.5
            cy += (dy / d) * step * 0.5
        step *= 0.85
    rmax = max(math.hypot(p[0] - cx, p[1] - cy) for p in pts)
    return (cx, cy, max(rmax, 10.0))


def blend_onto_paper(canvas: Image.Image, art: Image.Image, dst_x: int, dst_y: int, paper: tuple[int, int, int]) -> None:
    """Paste art smoothly onto medallion canvas, treating near-paper pixels as transparent
    so the circular border ring and paper field stay completely seamless."""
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
            # Keep artwork strictly inside inner medallion ring (R <= 166)
            if (dx - CX) ** 2 + (dy - CY) ** 2 > 166 * 166:
                continue
            r, g, b = apx[x, y]
            # Smooth paper-background keying so uneven archival scan margins vanish invisibly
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


def render_flammarion(plate_path: Path) -> tuple[str, str, Image.Image]:
    im = Image.open(plate_path).convert("RGB")
    w, h = im.size
    px = im.load()
    # Tight ink bounding box of full framed woodcut
    minx, miny, maxx, maxy = w, h, 0, 0
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            if min(r, g, b) < 175:
                if x < minx: minx = x
                if x > maxx: maxx = x
                if y < miny: miny = y
                if y > maxy: maxy = y
    crop = im.crop((max(0, minx - 2), max(0, miny - 2), min(w, maxx + 3), min(h, maxy + 3))).convert("L")
    # Clean vintage page bleed-through while tinting back onto warm archival parchment
    cp = crop.load()
    tinted = Image.new("RGB", crop.size, PAPER_CREAM)
    tp = tinted.load()
    for yy in range(crop.height):
        for xx in range(crop.width):
            t = max(0.0, min(1.0, (cp[xx, yy] - 52.0) / (206.0 - 52.0)))
            r = int(round(INK_DARK[0] * (1.0 - t) + PAPER_CREAM[0] * t))
            g = int(round(INK_DARK[1] * (1.0 - t) + PAPER_CREAM[1] * t))
            b = int(round(INK_DARK[2] * (1.0 - t) + PAPER_CREAM[2] * t))
            tp[xx, yy] = (r, g, b)

    # Fit entire iconic woodcut cleanly inside circular medallion with generous breathing room
    diag = math.hypot(tinted.width / 2.0, tinted.height / 2.0)
    sc = 150.0 / diag
    nw, nh = int(round(tinted.width * sc)), int(round(tinted.height * sc))
    resized = tinted.resize((nw, nh), Image.Resampling.LANCZOS)
    resized = resized.filter(ImageFilter.UnsharpMask(radius=0.8, percent=120, threshold=3))

    canvas = make_medallion_canvas(PAPER_CREAM, (44, 78, 138))
    canvas.paste(resized, (CX - nw // 2, CY - nh // 2 + 2))

    d = ImageDraw.Draw(canvas)
    f_top = load_font(13, bold=True)
    f_bot = load_font(11, bold=False)
    d.text((CX, 44), "FLAMMARION", font=f_top, fill=(44, 78, 138), anchor="mm")
    d.text((CX, 60), "ENGRAVING · 1888", font=f_bot, fill=INK_MUTED, anchor="mm")
    d.text((CX, 308), "L'atmosphere · p. 163", font=f_bot, fill=INK_DARK, anchor="mm")
    d.text((CX, 326), "01 / 17", font=f_top, fill=CRIMSON, anchor="mm")
    return ("flammarion", "Flammarion Engraving (1888)", canvas)


def render_jansson_slides(jansson_dir: Path) -> list[tuple[str, str, Image.Image]]:
    f_title = load_font(13, bold=True)
    f_sub = load_font(11, bold=False)
    slides: list[tuple[str, str, Image.Image]] = []

    for idx, (slug, fname, title, year, accent, crop_f, masks) in enumerate(JANSSON_SPECS, start=2):
        im = Image.open(jansson_dir / fname).convert("RGB")
        paper = estimate_paper_color(im)
        w, h = im.size
        px = im.load()
        for mx0, my0, mx1, my1 in masks:
            for yy in range(int(my0 * h), min(h, int(my1 * h))):
                for xx in range(int(mx0 * w), min(w, int(mx1 * w))):
                    px[xx, yy] = paper

        sub = im.crop((int(crop_f[0] * w), int(crop_f[1] * h), int(crop_f[2] * w), int(crop_f[3] * h)))
        # Compute minimum enclosing circle of actual ink pixels!
        icx, icy, ir = find_ink_enclosing_circle(sub, paper)
        # Fit entire ink silhouette inside R=140 centered slightly above middle so bottom caption sits well inside arc
        target_r = 140.0
        sc = target_r / ir
        nw, nh = max(1, int(round(sub.width * sc))), max(1, int(round(sub.height * sc)))
        resized = sub.resize((nw, nh), Image.Resampling.LANCZOS)
        resized = resized.filter(ImageFilter.UnsharpMask(radius=0.8, percent=95, threshold=3))

        # Place ink circle center at (CX, CY - 14)
        dst_x = int(round(CX - icx * sc))
        dst_y = int(round((CY - 14) - icy * sc))

        canvas = make_medallion_canvas(paper, accent)
        blend_onto_paper(canvas, resized, dst_x, dst_y, paper)

        # Clean bottom label tucked safely inside the circular chord
        d = ImageDraw.Draw(canvas)
        d.text((CX, 315), f"{title.upper()} · {year}", font=f_title, fill=INK_DARK, anchor="mm")
        d.text((CX, 331), f"JANSSON  {idx:02d}/17", font=f_sub, fill=INK_MUTED, anchor="mm")
        slides.append((slug, f"Jansson {year} - {title}", canvas))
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
    # Fit eye across widest horizontal diameter of circular screen (284px wide, 148px tall max)
    scale = min(286.0 / max_w, 148.0 / max_h)

    f_top = load_font(11, bold=True)
    f_label = load_font(18, bold=True)
    f_idx = load_font(11, bold=False)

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
                    rv = int(round(INK_DARK[0] * (1.0 - t) + PAPER_CREAM[0] * t))
                    gv = int(round(INK_DARK[1] * (1.0 - t) + PAPER_CREAM[1] * t))
                    bv = int(round(INK_DARK[2] * (1.0 - t) + PAPER_CREAM[2] * t))
                    tp[xx, yy] = (rv, gv, bv)

            nw, nh = int(round(tinted.width * scale)), int(round(tinted.height * scale))
            resized = tinted.resize((nw, nh), Image.Resampling.LANCZOS)
            resized = resized.filter(ImageFilter.UnsharpMask(radius=1.0, percent=120, threshold=4))

            canvas = make_medallion_canvas(PAPER_CREAM, CRIMSON)
            d = ImageDraw.Draw(canvas)

            # Top engraved title well inside safe circular chord
            d.text((CX, 54), "ATTITUDES OF THE EYEBALL", font=f_top, fill=INK_MUTED, anchor="mm")
            d.text((CX, 70), "DELSARTE · 1886", font=f_idx, fill=CRIMSON, anchor="mm")
            d.line([(CX - 76, 82), (CX + 76, 82)], fill=INK_MUTED, width=1)

            # Eye centered right across the round equator
            canvas.paste(resized, (CX - nw // 2, 170 - nh // 2))

            # Subtle divider + plate label + 3x3 crimson gaze matrix
            d.line([(CX - 106, 244), (CX + 106, 244)], fill=INK_MUTED, width=1)
            label = DELSARTE_LABELS[r][c]
            d.text((CX, 263), label, font=f_label, fill=INK_DARK, anchor="mm")

            # 3x3 gaze matrix centered at (CX, 296)
            cell = 9
            gap = 3
            gx0 = CX - (3 * cell + 2 * gap) // 2
            gy0 = 282
            for mr in range(3):
                for mc in range(3):
                    rx = gx0 + mc * (cell + gap)
                    ry = gy0 + mr * (cell + gap)
                    if mr == r and mc == c:
                        d.rectangle([rx, ry, rx + cell - 1, ry + cell - 1], fill=CRIMSON, outline=INK_DARK)
                    else:
                        d.rectangle([rx, ry, rx + cell - 1, ry + cell - 1], outline=INK_MUTED)

            d.text((CX, 329), f"{slide_num:02d} / 17", font=f_idx, fill=INK_MUTED, anchor="mm")
            slides.append((f"eye-{slide_num:02d}", f"Delsarte - {label}", canvas))
            slide_num += 1
    return slides


def apply_bezel_mask(img: Image.Image, bg=(22, 24, 28)) -> Image.Image:
    """Return a circular-masked preview showing exactly what is visible through the 1.85" round bezel."""
    out = Image.new("RGB", (SIZE, SIZE), bg)
    mask = Image.new("L", (SIZE, SIZE), 0)
    md = ImageDraw.Draw(mask)
    md.ellipse([0, 0, SIZE - 1, SIZE - 1], fill=255)
    out.paste(img, (0, 0), mask)
    od = ImageDraw.Draw(out)
    od.ellipse([0, 0, SIZE - 1, SIZE - 1], outline=(76, 82, 94), width=2)
    return out


def encode_baseline_jpeg(img: Image.Image, quality: int = 90) -> bytes:
    buf = io.BytesIO()
    # Non-progressive baseline JPEG with standard 4:2:0 subsampling (supported by ESP32 tjpgd)
    img.save(buf, format="JPEG", quality=quality, progressive=False, optimize=True, subsampling=2)
    return buf.getvalue()


def write_header(slides: list[tuple[str, str, bytes]], out_h: Path) -> None:
    total = sum(len(b) for _, _, b in slides)
    lines = [
        "// SPDX-License-Identifier: MIT",
        "// Auto-generated by build_round_gallery.py — 17 native 360x360 round-screen slides",
        "#pragma once",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        f"constexpr int ROUND_SLIDE_COUNT = {len(slides)};",
        f"constexpr int ROUND_SLIDE_W = {SIZE};",
        f"constexpr int ROUND_SLIDE_H = {SIZE};",
        f"// Total embedded baseline JPEG payload: {total} bytes ({total / 1024.0:.1f} KiB)",
        "",
    ]
    for i, (slug, title, data) in enumerate(slides):
        lines.append(f"// Slide {i:02d}: {title} ({len(data)} bytes)")
        lines.append(f"static const uint8_t kSlideJpg_{i:02d}[{len(data)}] = {{")
        for off in range(0, len(data), 16):
            chunk = data[off : off + 16]
            lines.append("  " + ", ".join(f"0x{b:02x}" for b in chunk) + ",")
        lines.append("};")
        lines.append("")

    lines.append("struct RoundSlideMeta {")
    lines.append("  const char* slug;")
    lines.append("  const char* title;")
    lines.append("  const uint8_t* jpg;")
    lines.append("  size_t jpg_len;")
    lines.append("};")
    lines.append("")
    lines.append("static const RoundSlideMeta kRoundSlides[ROUND_SLIDE_COUNT] = {")
    for i, (slug, title, data) in enumerate(slides):
        lines.append(f'  {{"{slug}", "{title}", kSlideJpg_{i:02d}, sizeof(kSlideJpg_{i:02d})}},')
    lines.append("};")
    lines.append("")
    out_h.write_text("\n".join(lines), encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--project-dir", type=Path, required=True)
    parser.add_argument("--artifact-dir", type=Path, default=None)
    parser.add_argument("--quality", type=int, default=90)
    args = parser.parse_args()

    art_dir = args.project_dir / "artwork"
    previews_dir = args.project_dir / "previews"
    fw_dir = args.project_dir / "firmware" / "WaveshareRoundGallery"
    previews_dir.mkdir(parents=True, exist_ok=True)
    fw_dir.mkdir(parents=True, exist_ok=True)

    slides_img: list[tuple[str, str, Image.Image]] = []
    slides_img.append(render_flammarion(art_dir / "flammarion-1888-engraving.jpg"))
    slides_img.extend(render_jansson_slides(art_dir / "jansson"))
    slides_img.extend(render_delsarte_slides(art_dir / "delsarte-1886-eyeball-plate.jpg"))

    slides_jpg: list[tuple[str, str, bytes]] = []
    total_bytes = 0
    for slug, title, img in slides_img:
        jpg = encode_baseline_jpeg(img, quality=args.quality)
        slides_jpg.append((slug, title, jpg))
        total_bytes += len(jpg)
        print(f"  {slug:16s} {len(jpg):6d} B  ({title})")

    print(f"Total JPEG payload: {total_bytes} bytes ({total_bytes / 1024.0:.1f} KiB)")

    header_path = fw_dir / "round_gallery_data.h"
    write_header(slides_jpg, header_path)
    print(f"Wrote {header_path}")

    # Build circular-masked contact sheet (6 columns x 3 rows = 18 slots, 17 filled + 1 title card)
    cols, rows = 6, 3
    thumb = 180
    pad = 16
    top_bar = 44
    sheet_w = cols * thumb + (cols + 1) * pad
    sheet_h = top_bar + rows * thumb + (rows + 1) * pad
    sheet = Image.new("RGB", (sheet_w, sheet_h), (22, 24, 28))
    sd = ImageDraw.Draw(sheet)
    f_hdr = load_font(16, bold=True)
    f_cap = load_font(11, bold=False)
    sd.text((sheet_w // 2, 22),
            "WAVESHARE 1.85\" ROUND LCD (360×360) — ALL 17 SLIDES CIRCULAR BEZEL PREVIEW",
            font=f_hdr, fill=(242, 238, 226), anchor="mm")

    for i, (slug, title, img) in enumerate(slides_img):
        r, c = divmod(i, cols)
        masked = apply_bezel_mask(img, bg=(22, 24, 28)).resize((thumb, thumb), Image.Resampling.LANCZOS)
        x = pad + c * (thumb + pad)
        y = top_bar + pad + r * (thumb + pad)
        sheet.paste(masked, (x, y))

    # Info medallion in slot 18
    cx18 = pad + 5 * (thumb + pad) + thumb // 2
    cy18 = top_bar + pad + 2 * (thumb + pad) + thumb // 2
    sd.ellipse([cx18 - 86, cy18 - 86, cx18 + 86, cy18 + 86], fill=(34, 38, 46), outline=(140, 148, 162), width=2)
    sd.text((cx18, cy18 - 30), "17 SLIDES", font=f_hdr, fill=(242, 212, 64), anchor="mm")
    sd.text((cx18, cy18 - 6), "360 × 360 Round IPS", font=f_cap, fill=(230, 232, 236), anchor="mm")
    sd.text((cx18, cy18 + 14), "Auto: 12s  •  Touch:", font=f_cap, fill=(186, 194, 206), anchor="mm")
    sd.text((cx18, cy18 + 30), "Left / Pause / Right", font=f_cap, fill=(186, 194, 206), anchor="mm")
    sd.text((cx18, cy18 + 50), f"{total_bytes / 1024.0:.0f} KiB JPEG", font=f_cap, fill=(134, 212, 152), anchor="mm")

    sheet_path = previews_dir / "round-17slides-sheet.png"
    sheet.save(sheet_path)

    # Full-size 1:1 360x360 circular bezel previews for 3 representative slides
    heroes = [
        (0, "round-flammarion-360x360.png"),
        (3, "round-golden-bear-360x360.png"),
        (12, "round-normo-normal-360x360.png"),
    ]
    for idx, fname in heroes:
        hero = apply_bezel_mask(slides_img[idx][2])
        hero.save(previews_dir / fname)
        if args.artifact_dir:
            hero.save(args.artifact_dir / fname)

    if args.artifact_dir:
        sheet.save(args.artifact_dir / "round-17slides-sheet.png")
    print(f"Saved previews to {previews_dir}")


if __name__ == "__main__":
    main()
