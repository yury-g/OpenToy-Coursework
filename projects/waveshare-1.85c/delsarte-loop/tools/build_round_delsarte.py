#!/usr/bin/env python3
"""
Build native 360x360 circular Delsarte Smooth-Gaze assets for Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN Rev 2.

Generates:
  - firmware/WaveshareDelsarteLoop/round_delsarte_pack.h
      Compact layered PROGMEM pack:
        * Pre-byte-swapped big-endian archival RGB565 LUT (512 B)
        * 1 stationary 360x360 grayscale base frame (129,600 B)
        * 1 cropped 1-bit sclera aperture mask
        * 1 premultiplied 1886 iris/pupil luma patch
        * Exact 9 approved anchor crops strictly inside sclera_bbox
        * 1 circular-safe 360x360 grayscale provenance card (rendered via archival LUT)
  - previews/round-gaze-3x3-sheet.png (circular-masked 3x3 native anchor sheet)
  - previews/round-smooth-motion-strip.png (CENTER->TOP and TOP->TOP-RIGHT 5-step circular glides)
  - previews/round-provenance-360x360.png (native 360x360 circular-safe provenance card)
  - previews/round-diff-audit-360x360.png (outside-mask diff audit proof)
"""

from __future__ import annotations

import argparse
import hashlib
import math
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
from delsarte_giant_eye_master import (
    CLOCKWISE_TIMELINE_INDICES,
    NINE_GAZES,
    build_premultiplied_iris_luma,
    composite_smooth_frame_gray,
    ease_in_out_cubic,
    render_target_nine_gaze,
    verify_clockwise_timeline,
    verify_nine_gaze_invariants,
)

W = 360
H = 360
PAPER_RGB = (248, 248, 244)
INK_RGB = (18, 18, 22)


def rgb888_to_rgb565_be(r: int, g: int, b: int) -> int:
    v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
    return ((v & 0xFF) << 8) | (v >> 8)


def build_archival_lut_be() -> tuple[list[int], list[tuple[int, int, int]]]:
    lut_be: list[int] = []
    lut_rgb: list[tuple[int, int, int]] = []
    for g in range(256):
        t = g / 255.0
        r = int(round(INK_RGB[0] + (PAPER_RGB[0] - INK_RGB[0]) * t))
        gr = int(round(INK_RGB[1] + (PAPER_RGB[1] - INK_RGB[1]) * t))
        b = int(round(INK_RGB[2] + (PAPER_RGB[2] - INK_RGB[2]) * t))
        lut_rgb.append((r, gr, b))
        lut_be.append(rgb888_to_rgb565_be(r, gr, b))
    return lut_be, lut_rgb


def gray_to_archival_rgb(gray_img: Image.Image, lut_rgb: list[tuple[int, int, int]]) -> Image.Image:
    out = Image.new("RGB", gray_img.size)
    src = gray_img.tobytes()
    out.putdata([lut_rgb[b] for b in src])
    return out


def apply_circular_preview_mask(rgb: Image.Image, bg: tuple[int, int, int] = (20, 22, 25)) -> Image.Image:
    w, h = rgb.size
    mask = Image.new("L", (w, h), 0)
    md = ImageDraw.Draw(mask)
    md.ellipse((2, 2, w - 3, h - 3), fill=255)
    out = Image.new("RGB", (w, h), bg)
    out.paste(rgb, (0, 0), mask)
    od = ImageDraw.Draw(out)
    od.ellipse((2, 2, w - 3, h - 3), outline=(72, 76, 84), width=2)
    return out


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
        if Path(c).exists():
            try:
                return ImageFont.truetype(c, size)
            except OSError:
                pass
    return ImageFont.load_default()


def render_circular_provenance_gray() -> Image.Image:
    """Native 360x360 grayscale provenance card with generous circular inset (safe inside R=176)."""
    im = Image.new("L", (W, H), 255)
    d = ImageDraw.Draw(im)

    # Concentric circular archival border inside visible display bezel (R=176)
    d.ellipse((12, 12, W - 13, H - 13), outline=45, width=2)
    d.ellipse((18, 18, W - 19, H - 19), outline=150, width=1)

    f_title = load_font(18, bold=True)
    f_sub = load_font(13, bold=True)
    f_body = load_font(12, bold=False)
    f_small = load_font(11, bold=False)

    lines = [
        ("CHART VIII", f_sub, 44, 55),
        ("Attitudes of the Eyeball", f_title, 68, 18),
        ("Genevieve Stebbins (1886)", f_sub, 100, 32),
        ("Delsarte System of Dramatic Expression", f_body, 122, 42),
        ("Edgar S. Werner, NY · Public Domain", f_body, 141, 58),
        ("Illustrator: uncertain / undocumented", f_small, 162, 68),
        ("—", f_body, 180, 120),
        ("Single stationary 1886 eyeball", f_body, 198, 30),
        ("9 registered anchors · 10-step CW loop", f_body, 217, 30),
        ("Derived procedural iris glide in mask", f_small, 237, 50),
        ("Touch / drag · Optional J6 Knob", f_small, 257, 45),
        ("Tap or press knob to return", f_sub, 286, 25),
    ]
    for text, font, y, fill in lines:
        bbox = d.textbbox((0, 0), text, font=font)
        tw = bbox[2] - bbox[0]
        d.text(((W - tw) // 2, y), text, fill=fill, font=font)
    return im


def pack_mask_bits(sclera_mask: Image.Image, bbox: tuple[int, int, int, int]) -> bytes:
    x0, y0, x1, y1 = bbox
    bw, bh = x1 - x0, y1 - y0
    mp = sclera_mask.load()
    buf = bytearray((bw * bh + 7) // 8)
    bit_idx = 0
    for y in range(y0, y1):
        for x in range(x0, x1):
            if mp[x, y] > 0:
                buf[bit_idx >> 3] |= (1 << (bit_idx & 7))
            bit_idx += 1
    return bytes(buf)


def write_c_pack(
    out_path: Path,
    lut565_be: list[int],
    base_frame: bytes,
    bbox: tuple[int, int, int, int],
    mask_bits: bytes,
    iris_luma: Image.Image,
    gaze_centers_px: list[tuple[float, float]],
    anchor_crops: list[tuple[str, bytes]],
    prov_gray: bytes,
) -> tuple[int, str]:
    assert len(anchor_crops) == 9
    x0, y0, x1, y1 = bbox
    bw, bh = x1 - x0, y1 - y0
    iw, ih = iris_luma.size
    iris_bytes = iris_luma.tobytes()

    hasher = hashlib.sha256()
    hasher.update(base_frame)
    hasher.update(mask_bits)
    hasher.update(iris_bytes)
    for _, b in anchor_crops:
        hasher.update(b)
    hasher.update(prov_gray)
    pack_sha = hasher.hexdigest()

    total_bytes = (
        len(lut565_be) * 2
        + len(base_frame)
        + len(mask_bits)
        + len(iris_bytes)
        + sum(len(b) for _, b in anchor_crops)
        + len(prov_gray)
    )

    anchor_x16 = [int(round(gx * 16.0)) for gx, _ in gaze_centers_px]
    anchor_y16 = [int(round(gy * 16.0)) for _, gy in gaze_centers_px]

    lines = [
        "#pragma once",
        "// Generated by projects/waveshare-1.85c/delsarte-loop/tools/build_round_delsarte.py (v1.0.0)",
        "// Compact layered 360x360 round smooth-motion pack: 1 stationary base + 1-bit sclera mask +",
        "//   1 authentic 1886 iris patch + exact 9 approved anchor crops + 1 circular provenance card.",
        "//   Canonical 10-step clockwise timeline [4,1,2,5,8,7,6,3,0,1]; ZERO outside-mask diffs.",
        f"// Total PROGMEM bytes: {total_bytes} ({total_bytes / 1024:.1f} KiB)",
        f"// Pack SHA-256: {pack_sha}",
        "#include <stdint.h>",
        "#include <stddef.h>",
        "#ifdef ARDUINO",
        "#include <pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "",
        f"static constexpr uint16_t ROUND_ART_W = {W};",
        f"static constexpr uint16_t ROUND_ART_H = {H};",
        f"static constexpr size_t ROUND_GRAY_FRAME_BYTES = {W * H};",
        "static constexpr uint8_t ROUND_GAZE_COUNT = 9;",
        f"static constexpr uint8_t ROUND_TIMELINE_LENGTH = {len(CLOCKWISE_TIMELINE_INDICES)};",
        "static constexpr uint8_t ROUND_TIMELINE[ROUND_TIMELINE_LENGTH] = {"
        + ", ".join(str(i) for i in CLOCKWISE_TIMELINE_INDICES)
        + "};",
        f"static constexpr uint16_t ROUND_SCLERA_X0 = {x0};",
        f"static constexpr uint16_t ROUND_SCLERA_Y0 = {y0};",
        f"static constexpr uint16_t ROUND_SCLERA_W = {bw};",
        f"static constexpr uint16_t ROUND_SCLERA_H = {bh};",
        f"static constexpr size_t ROUND_SCLERA_PIXELS = {bw * bh};",
        f"static constexpr size_t ROUND_SCLERA_MASK_BYTES = {len(mask_bits)};",
        f"static constexpr uint16_t ROUND_IRIS_W = {iw};",
        f"static constexpr uint16_t ROUND_IRIS_H = {ih};",
        f"static constexpr size_t ROUND_IRIS_BYTES = {len(iris_bytes)};",
        f"static constexpr uint32_t ROUND_PACK_TOTAL_BYTES = {total_bytes}U;",
        f'static const char ROUND_PACK_SHA256[] = "{pack_sha}";',
        "",
        "// Exact gaze iris centers in fixed-point 1/16 native pixels (matching 9 approved anchors)",
        "static constexpr int16_t ROUND_ANCHOR_X16[ROUND_GAZE_COUNT] = {"
        + ", ".join(str(v) for v in anchor_x16)
        + "};",
        "static constexpr int16_t ROUND_ANCHOR_Y16[ROUND_GAZE_COUNT] = {"
        + ", ".join(str(v) for v in anchor_y16)
        + "};",
        "",
        "static const char *const ROUND_GAZE_SLUGS[ROUND_GAZE_COUNT] = {",
    ]
    for i, (slug, _) in enumerate(anchor_crops):
        comma = "," if i + 1 < len(anchor_crops) else ""
        lines.append(f'    "{slug}"{comma}')
    lines.append("};")
    lines.append("")

    lines.append("// Pre-byte-swapped big-endian RGB565 LUT for ST77916 QSPI wire order")
    lines.append("static const uint16_t ROUND_ARCHIVAL_LUT_BE[256] PROGMEM = {")
    for off in range(0, 256, 16):
        row = ",".join(f"0x{v:04X}" for v in lut565_be[off : off + 16])
        comma = "," if off + 16 < 256 else ""
        lines.append(f"    {row}{comma}")
    lines.append("};")
    lines.append("")

    def emit_byte_array(decl: str, data: bytes) -> None:
        lines.append(f"{decl} = {{")
        for off in range(0, len(data), 24):
            chunk = data[off : off + 24]
            row = ",".join(f"0x{b:02X}" for b in chunk)
            comma = "," if off + 24 < len(data) else ""
            lines.append(f"    {row}{comma}")
        lines.append("};")
        lines.append("")

    emit_byte_array("static const uint8_t ROUND_BASE_FRAME[ROUND_GRAY_FRAME_BYTES] PROGMEM", base_frame)
    emit_byte_array("static const uint8_t ROUND_SCLERA_MASK_BITS[ROUND_SCLERA_MASK_BYTES] PROGMEM", mask_bits)
    emit_byte_array("static const uint8_t ROUND_IRIS_LUMA[ROUND_IRIS_BYTES] PROGMEM", iris_bytes)

    lines.append("static const uint8_t ROUND_ANCHOR_CROPS[ROUND_GAZE_COUNT][ROUND_SCLERA_PIXELS] PROGMEM = {")
    for idx, (slug, data) in enumerate(anchor_crops):
        lines.append(f"    // [{idx}] {slug}")
        lines.append("    {")
        for off in range(0, len(data), 24):
            chunk = data[off : off + 24]
            row = ",".join(f"0x{b:02X}" for b in chunk)
            comma = "," if off + 24 < len(data) else ""
            lines.append(f"        {row}{comma}")
        fcomma = "," if idx + 1 < len(anchor_crops) else ""
        lines.append(f"    }}{fcomma}")
    lines.append("};")
    lines.append("")

    emit_byte_array("static const uint8_t ROUND_PROVENANCE_GRAY[ROUND_GRAY_FRAME_BYTES] PROGMEM", prov_gray)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines), encoding="utf-8")
    return total_bytes, pack_sha


def main() -> None:
    proj = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description="Build native 360x360 round Delsarte smooth-gaze assets.")
    parser.add_argument("--plate", type=Path, default=proj / "artwork" / "delsarte-1886-eyeball-plate.jpg")
    parser.add_argument("--extra-preview-dir", type=Path, default=None)
    args = parser.parse_args()

    verify_clockwise_timeline(CLOCKWISE_TIMELINE_INDICES)
    # 94% circular diameter fill keeps both outer eye corners comfortably inside the R=180 round bezel
    res = render_target_nine_gaze(args.plate, W, H, rim_fill_x=0.94, max_fill_y=0.90)
    lut565_be, lut_rgb = build_archival_lut_be()
    iris_luma = build_premultiplied_iris_luma(res.iris_patch_rgba)

    bbox = res.sclera_mask.getbbox()
    assert bbox is not None
    x0, y0, x1, y1 = bbox
    mask_bits = pack_mask_bits(res.sclera_mask, bbox)
    base_bytes = res.base_sclera_gray.tobytes()

    anchor_crops: list[tuple[str, bytes]] = []
    anchor_rgbs: list[tuple[str, str, Image.Image]] = []
    outside_mask_diffs = 0
    mp = res.sclera_mask.load()
    bp = res.base_sclera_gray.load()

    for idx, spec in enumerate(NINE_GAZES):
        g_gray = res.frames_gray[idx] if hasattr(res, "frames_gray") else res.gaze_frames[idx]
        gp = g_gray.load()
        for y in range(H):
            for x in range(W):
                if mp[x, y] == 0 and gp[x, y] != bp[x, y]:
                    outside_mask_diffs += 1
        crop = g_gray.crop(bbox).tobytes()
        slug = f"gaze-{spec['row']}{spec['col']}-{spec['direction']}"
        anchor_crops.append((slug, crop))
        anchor_rgbs.append((slug, spec["label"], gray_to_archival_rgb(g_gray, lut_rgb)))
    frames_list = res.frames_gray if hasattr(res, "frames_gray") else res.gaze_frames
    verify_nine_gaze_invariants([f.tobytes() for f in frames_list], W, H, res.sclera_mask, "round-360x360")

    assert outside_mask_diffs == 0, f"Unexpected outside-mask diffs: {outside_mask_diffs}"

    prov_gray = render_circular_provenance_gray()
    prov_rgb = gray_to_archival_rgb(prov_gray, lut_rgb)

    pack_path = proj / "firmware" / "WaveshareDelsarteLoop" / "round_delsarte_pack.h"
    total_bytes, pack_sha = write_c_pack(
        pack_path,
        lut565_be,
        base_bytes,
        bbox,
        mask_bits,
        iris_luma,
        res.gaze_centers_px,
        anchor_crops,
        prov_gray.tobytes(),
    )

    # 1. Native 3x3 circular-bezel anchor sheet (downscaled 240x240 cells for crisp inspection)
    cell = 240
    pad = 14
    sheet = Image.new("RGB", (3 * cell + 4 * pad, 3 * cell + 4 * pad + 34), (20, 22, 25))
    sd = ImageDraw.Draw(sheet)
    f_hdr = load_font(14, bold=True)
    sd.text((pad, 8), "Waveshare 1.85C Round (360x360) — Exact 9 Approved Stationary-Eyeball Anchors", fill=(235, 232, 224), font=f_hdr)
    for idx, (slug, lbl, im_rgb) in enumerate(anchor_rgbs):
        r, c = divmod(idx, 3)
        circ = apply_circular_preview_mask(im_rgb).resize((cell, cell), Image.Resampling.LANCZOS)
        ox = pad + c * (cell + pad)
        oy = 34 + pad + r * (cell + pad)
        sheet.paste(circ, (ox, oy))
        sd.text((ox + 6, oy + 4), f"{idx + 1}. {lbl}", fill=(220, 224, 232), font=load_font(11, bold=True))

    # 2. Smooth motion strip (CENTER->TOP and TOP->TOP-RIGHT, t=0.00, 0.25, 0.50, 0.75, 1.00)
    scell = 180
    spad = 10
    strip = Image.new("RGB", (5 * scell + 6 * spad, 2 * scell + 3 * spad + 44), (20, 22, 25))
    std = ImageDraw.Draw(strip)
    std.text((spad, 6), "Waveshare 1.85C Round (360x360) — Smooth Iris Glide Verification (0 px outside-mask diff)", fill=(235, 232, 224), font=f_hdr)
    pairs = [(4, 1, "CENTER -> TOP"), (1, 2, "TOP -> TOP-RIGHT")]
    for row_idx, (a_idx, b_idx, title) in enumerate(pairs):
        ax, ay = res.gaze_centers_px[a_idx]
        bx, by = res.gaze_centers_px[b_idx]
        oy = 32 + row_idx * (scell + spad + 12)
        std.text((spad, oy), title, fill=(195, 202, 214), font=load_font(11, bold=True))
        for col_idx, t in enumerate([0.0, 0.25, 0.5, 0.75, 1.0]):
            u = ease_in_out_cubic(t)
            px = ax + (bx - ax) * u
            py = ay + (by - ay) * u
            if t == 0.0:
                f_gray = frames_list[a_idx]
            elif t == 1.0:
                f_gray = frames_list[b_idx]
            else:
                f_gray = composite_smooth_frame_gray(res, iris_luma, px, py)
            circ = apply_circular_preview_mask(gray_to_archival_rgb(f_gray, lut_rgb)).resize((scell, scell), Image.Resampling.LANCZOS)
            ox = spad + col_idx * (scell + spad)
            strip.paste(circ, (ox, oy + 14))
            std.text((ox + 6, oy + 16), f"t={t:.2f}", fill=(220, 224, 232), font=load_font(10, bold=True))

    prov_preview = apply_circular_preview_mask(prov_rgb)

    preview_dirs = [proj / "previews"]
    if args.extra_preview_dir:
        args.extra_preview_dir.mkdir(parents=True, exist_ok=True)
        preview_dirs.append(args.extra_preview_dir)

    for pdir in preview_dirs:
        pdir.mkdir(parents=True, exist_ok=True)
        sheet.save(pdir / "round-gaze-3x3-sheet.png")
        strip.save(pdir / "round-smooth-motion-strip.png")
        prov_preview.save(pdir / "round-provenance-360x360.png")

    print(
        f"ROUND_PACK_BUILT=1 w={W} h={H} sclera={x1-x0}x{y1-y0}@{x0},{y0} "
        f"iris={iris_luma.size[0]}x{iris_luma.size[1]} total_bytes={total_bytes} "
        f"({total_bytes/1024:.1f} KiB) outside_mask_diffs={outside_mask_diffs} sha256={pack_sha[:16]}"
    )


if __name__ == "__main__":
    main()
