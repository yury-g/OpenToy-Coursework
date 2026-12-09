#!/usr/bin/env python3
"""Crop all 9 eyes from Chart VIII ("Attitudes of the Eyeball", Genevieve Stebbins,
Delsarte System of Dramatic Expression, 1886, public domain), render 212x104 tri-color
Inkplate 2 frames with Delsarte labels and a 3x3 red-dot gaze indicator, pack into
InkplateLibrary 2-BPP MSB-first C header, and verify round-trip decoded previews.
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

LABELS = [
    ["Excentro-excentric", "Normo-excentric", "Concentro-excentric"],
    ["Excentro-normal", "Normo-normal", "Concentro-normal"],
    ["Excentro-concentric", "Normo-concentric", "Concentro-concentric"],
]

# Crisp 5x7 bitmap font for non-dithered Delsarte labels
FONT_5X7: dict[str, list[str]] = {
    "E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    "N": ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    "C": ["01110", "10001", "10000", "10000", "10000", "10001", "01110"],
    "x": ["00000", "00000", "10001", "01010", "00100", "01010", "10001"],
    "c": ["00000", "00000", "01110", "10000", "10000", "10001", "01110"],
    "e": ["00000", "00000", "01110", "10001", "11111", "10000", "01110"],
    "n": ["00000", "00000", "11110", "10001", "10001", "10001", "10001"],
    "t": ["00100", "00100", "11110", "00100", "00100", "00101", "00010"],
    "r": ["00000", "00000", "10110", "11001", "10000", "10000", "10000"],
    "o": ["00000", "00000", "01110", "10001", "10001", "10001", "01110"],
    "m": ["00000", "00000", "11010", "10101", "10101", "10001", "10001"],
    "a": ["00000", "00000", "01110", "00001", "01111", "10001", "01111"],
    "l": ["01100", "00100", "00100", "00100", "00100", "00100", "01110"],
    "i": ["00100", "00000", "01100", "00100", "00100", "00100", "01110"],
    "-": ["00000", "00000", "00000", "01110", "00000", "00000", "00000"],
}


def detect_grid(gray: Image.Image) -> tuple[list[int], list[int]]:
    """Detect the 4 vertical and 4 horizontal ruling lines of the 3x3 plate."""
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


def find_eye_bbox(gray: Image.Image, xs: list[int], ys: list[int], r: int, c: int) -> tuple[int, int, int, int]:
    px = gray.load()
    x0, x1 = xs[c] + 10, xs[c + 1] - 10
    y0, y1 = ys[r] + 12, ys[r] + int((ys[r + 1] - ys[r]) * 0.64)
    pts = []
    for y in range(y0, y1):
        for x in range(x0, x1):
            if px[x, y] < 160:
                nb = sum(1 for dy in (-1, 0, 1) for dx in (-1, 0, 1) if px[x + dx, y + dy] < 170)
                if nb >= 3:
                    pts.append((x, y))
    if not pts:
        raise RuntimeError(f"No eye ink found in cell ({r},{c})")
    return (
        min(p[0] for p in pts),
        min(p[1] for p in pts),
        max(p[0] for p in pts),
        max(p[1] for p in pts),
    )


def dither_bw_grid(gray: Image.Image) -> list[list[int]]:
    w, h = gray.size
    gp = gray.load()
    lum = [[float(gp[x, y]) for x in range(w)] for y in range(h)]
    grid = [[INKPLATE2_WHITE] * w for _ in range(h)]
    for y in range(h):
        xs_it = range(w) if (y % 2 == 0) else range(w - 1, -1, -1)
        direction = 1 if (y % 2 == 0) else -1
        for x in xs_it:
            old = lum[y][x]
            if old < 128.0:
                grid[y][x] = INKPLATE2_BLACK
                new_val = 0.0
            else:
                grid[y][x] = INKPLATE2_WHITE
                new_val = 255.0
            err = old - new_val
            if err != 0.0:
                for nx, ny, wt in (
                    (x + direction, y, 7.0 / 16.0),
                    (x - direction, y + 1, 3.0 / 16.0),
                    (x, y + 1, 5.0 / 16.0),
                    (x + direction, y + 1, 1.0 / 16.0),
                ):
                    if 0 <= nx < w and 0 <= ny < h:
                        lum[ny][nx] = max(0.0, min(255.0, lum[ny][nx] + err * wt))
    return grid


def draw_label_and_gaze_dot(grid: list[list[int]], label: str, row: int, col: int) -> None:
    # Clear clean footer band y = 90..103
    for y in range(90, TARGET_H):
        for x in range(TARGET_W):
            grid[y][x] = INKPLATE2_WHITE
    # Delicate dotted rule at y = 90
    for x in range(8, 204, 2):
        grid[90][x] = INKPLATE2_BLACK
    # Crisp 5x7 label at (10, 94)
    cx = 10
    for ch in label:
        glyph = FONT_5X7.get(ch)
        if glyph:
            for gy, rstr in enumerate(glyph):
                for gx, bit in enumerate(rstr):
                    if bit == "1" and 0 <= cx + gx < TARGET_W and 0 <= 94 + gy < TARGET_H:
                        grid[94 + gy][cx + gx] = INKPLATE2_BLACK
            cx += len(glyph[0]) + 1
        else:
            cx += 3
    # Tiny 3x3 gaze matrix in bottom-right corner with crisp 3x3 RED active cell
    gx0, gy0 = 190, 93
    for gr in range(3):
        for gc in range(3):
            if gr == row and gc == col:
                for dy in range(3):
                    for dx in range(3):
                        grid[gy0 + gr * 3 + dy][gx0 + gc * 4 + dx] = INKPLATE2_RED
            else:
                grid[gy0 + gr * 3 + 1][gx0 + gc * 4 + 1] = INKPLATE2_BLACK


def write_eyes_header(path: Path, frames_bytes: list[bytes], labels: list[str]) -> str:
    combined_sha = hashlib.sha256(b"".join(frames_bytes)).hexdigest()
    lines = [
        "#pragma once",
        "// Generated by projects/inkplate-2/tools/build_delsarte_eyes.py",
        "// Source artwork: Chart VIII, 'Attitudes of the Eyeball', Genevieve Stebbins,",
        "//   Delsarte System of Dramatic Expression (1886, public domain).",
        "// Format: 9 frames, InkplateLibrary 2-BPP MSB-first (0=WHITE, 1=BLACK, 2=RED)",
        f"// Frame size: {TARGET_W}x{TARGET_H} px, 53 bytes/row, 5512 bytes/frame ({len(frames_bytes) * 5512} bytes total)",
        f"// Combined SHA-256: {combined_sha}",
        "#include <stdint.h>",
        "#include <pgmspace.h>",
        "",
        f"static constexpr uint8_t DELSARTE_EYE_COUNT = {len(frames_bytes)};",
        f"static constexpr int16_t DELSARTE_EYE_W = {TARGET_W};",
        f"static constexpr int16_t DELSARTE_EYE_H = {TARGET_H};",
        f"static constexpr size_t DELSARTE_EYE_BYTES = 5512;",
        f'static const char DELSARTE_EYES_SHA256[] = "{combined_sha}";',
        "",
        "static const char *const DELSARTE_EYE_LABELS[DELSARTE_EYE_COUNT] = {",
    ]
    for idx, lbl in enumerate(labels):
        comma = "," if idx + 1 < len(labels) else ""
        lines.append(f'    "{lbl}"{comma}')
    lines.append("};")
    lines.append("")
    lines.append("const uint8_t DELSARTE_EYES[DELSARTE_EYE_COUNT][DELSARTE_EYE_BYTES] PROGMEM = {")
    for f_idx, data in enumerate(frames_bytes):
        lines.append(f"    // [{f_idx}] {labels[f_idx]} (sha256={hashlib.sha256(data).hexdigest()[:16]}...)")
        lines.append("    {")
        for off in range(0, len(data), 16):
            chunk = data[off : off + 16]
            row = ", ".join(f"0x{b:02X}" for b in chunk)
            comma = "," if off + 16 < len(data) else ""
            lines.append(f"        {row}{comma}")
        fcomma = "," if f_idx + 1 < len(frames_bytes) else ""
        lines.append(f"    }}{fcomma}")
    lines.append("};")
    lines.append("")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines), encoding="utf-8")
    return combined_sha


def main() -> None:
    proj = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description="Crop 9 Delsarte eyes into Inkplate 2 2-BPP header & previews.")
    parser.add_argument("--input", type=Path, default=proj / "artwork" / "delsarte-1886-eyeball-plate.jpg")
    parser.add_argument(
        "--header",
        type=Path,
        default=proj / "firmware" / "Inkplate2DelsarteEyes" / "delsarte_eyes.h",
    )
    parser.add_argument(
        "--sheet",
        type=Path,
        default=proj / "previews" / "delsarte-9eyes-sheet.png",
    )
    parser.add_argument(
        "--sample",
        type=Path,
        default=proj / "previews" / "delsarte-normo-normal-212x104.png",
    )
    args = parser.parse_args()

    gray = Image.open(args.input).convert("L")
    xs, ys = detect_grid(gray)
    bboxes = [[find_eye_bbox(gray, xs, ys, r, c) for c in range(3)] for r in range(3)]

    max_w = max(bboxes[r][c][2] - bboxes[r][c][0] + 1 for r in range(3) for c in range(3))
    max_h = max(bboxes[r][c][3] - bboxes[r][c][1] + 1 for r in range(3) for c in range(3))
    scale = min(196.0 / max_w, 82.0 / max_h)

    packed_frames: list[bytes] = []
    flat_labels: list[str] = []
    decoded_previews: list[Image.Image] = []

    for r in range(3):
        for c in range(3):
            x0, y0, x1, y1 = bboxes[r][c]
            pad = 4
            crop = gray.crop((x0 - pad, y0 - pad, x1 + pad + 1, y1 + pad + 1))
            cp = crop.load()
            cw, ch = crop.size
            cleaned = Image.new("L", (cw, ch), 255)
            clp = cleaned.load()
            for yy in range(ch):
                for xx in range(cw):
                    nv = (cp[xx, yy] - 55.0) * 255.0 / (205.0 - 55.0)
                    clp[xx, yy] = int(round(max(0.0, min(255.0, nv))))

            nw = int(round(cw * scale))
            nh = int(round(ch * scale))
            resized = cleaned.resize((nw, nh), Image.Resampling.LANCZOS)
            resized = resized.filter(ImageFilter.UnsharpMask(radius=1.0, percent=120, threshold=4))

            canvas = Image.new("L", (TARGET_W, TARGET_H), 255)
            canvas.paste(resized, ((TARGET_W - nw) // 2, (88 - nh) // 2))

            grid = dither_bw_grid(canvas)
            label = LABELS[r][c]
            draw_label_and_gaze_dot(grid, label, r, c)

            packed = pack_2bpp(grid)
            decoded = unpack_2bpp(packed, TARGET_W, TARGET_H)
            assert decoded == grid, f"Round-trip mismatch on ({r},{c}) {label}"

            packed_frames.append(packed)
            flat_labels.append(label)
            decoded_previews.append(render_preview(decoded))

    combined_sha = write_eyes_header(args.header, packed_frames, flat_labels)

    # Save exact 1:1 native sample (center Normo-normal)
    args.sample.parent.mkdir(parents=True, exist_ok=True)
    decoded_previews[4].save(args.sample, format="PNG")

    # Save 3x3 contact sheet (2x nearest-neighbor)
    pad_px = 12
    cw2, ch2 = TARGET_W * 2, TARGET_H * 2
    sheet = Image.new("RGB", (3 * cw2 + 4 * pad_px, 3 * ch2 + 4 * pad_px), (225, 225, 225))
    for idx, prev in enumerate(decoded_previews):
        r, c = divmod(idx, 3)
        sheet.paste(
            prev.resize((cw2, ch2), Image.Resampling.NEAREST),
            (pad_px + c * (cw2 + pad_px), pad_px + r * (ch2 + pad_px)),
        )
    args.sheet.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(args.sheet, format="PNG")

    print(
        f"Generated {len(packed_frames)} Inkplate 2 eye frames ({len(packed_frames)*5512} B, "
        f"scale={scale:.3f}, combined_sha256={combined_sha[:16]}...)"
    )


if __name__ == "__main__":
    main()
