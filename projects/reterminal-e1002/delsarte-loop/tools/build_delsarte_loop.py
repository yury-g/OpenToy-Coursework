#!/usr/bin/env python3
"""Build all offline v2.1.0 assets for the Seeed Studio reTerminal E1002 Delsarte Clockwise Nine-Gaze Giant Eye.

Owner update (v2.1.0):
- Preserves the exact approved v2.0.0 giant stationary 1886 eyeball (800x480 rim-to-rim) and
  exact 9 unique gaze images (3x3 Chart VIII attitudes, row-major 0..8, 0 px exterior diff).
- Canonical 10-entry clockwise timeline over the 9 unique gazes:
  CENTER -> TOP -> TOP-RIGHT -> RIGHT -> BOTTOM-RIGHT -> BOTTOM -> BOTTOM-LEFT -> LEFT -> TOP-LEFT -> TOP -> (wrap to CENTER)
  Row-major indices: [4, 1, 2, 5, 8, 7, 6, 3, 0, 1].
- Enforces diff_outside_mask == 0 on BOTH native renders AND round-trip decoded Spectra 6 firmware pack,
  and verifies decoded 10-frame GIFs against the 9 unique artwork images.
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import io
import json
import zlib
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

from delsarte_giant_eye_master import (
    CLOCKWISE_TIMELINE_INDICES,
    CLOCKWISE_TIMELINE_PREVIEW_MS,
    CLOCKWISE_TIMELINE_ROLES,
    NINE_GAZES,
    SMOOTH_MOTION_SPEC,
    build_premultiplied_iris_luma,
    composite_smooth_frame_gray,
    dither_bw_locked_exterior,
    ease_in_out_cubic,
    render_diff_audit_overlay,
    render_target_nine_gaze,
    verify_clockwise_timeline,
    verify_nine_gaze_invariants,
    verify_smooth_sequence_invariants,
)

W = 800
H = 480
RAW_BYTES = (W // 2) * H  # 192,000 bytes (4 bpp, 2 pixels/byte MSB-first)

# Exact ED2208 Spectra 6 hardware nibble codes
S6_BLACK = 0x0
S6_WHITE = 0x1
S6_YELLOW = 0x2
S6_RED = 0x3
S6_BLUE = 0x5
S6_GREEN = 0x6

SPECTRA6_RGB = {
    S6_BLACK: (18, 18, 22),
    S6_WHITE: (248, 248, 244),
    S6_YELLOW: (238, 204, 24),
    S6_RED: (192, 38, 34),
    S6_BLUE: (34, 78, 168),
    S6_GREEN: (42, 134, 60),
}

# Calm preview cadence per timeline entry in browser / GIF (E1002 hardware retains 60 s hold after refresh)
PREVIEW_MS = list(CLOCKWISE_TIMELINE_PREVIEW_MS)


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


def draw_crisp_text(
    grid: list[list[int]],
    text: str,
    x: int,
    y: int,
    font: ImageFont.ImageFont,
    code: int,
    align: str = "left",
) -> None:
    tmp = Image.new("1", (W, 64), 0)
    d = ImageDraw.Draw(tmp)
    bbox = d.textbbox((0, 0), text, font=font)
    tw = bbox[2] - bbox[0]
    th = min(64, bbox[3] - bbox[1] + 2)
    d.text((-bbox[0], -bbox[1]), text, fill=1, font=font)
    px = tmp.load()
    x0 = x - tw // 2 if align == "center" else (x - tw if align == "right" else x)
    for yy in range(th):
        dy = y + yy
        if 0 <= dy < H:
            for xx in range(tw + 2):
                if px[xx, yy]:
                    dx = x0 + xx
                    if 0 <= dx < W:
                        grid[dy][dx] = code


def render_provenance_frame(center_gray: Image.Image) -> list[list[int]]:
    """Dedicated 800x480 provenance card (button-triggered ONLY, never shown in default playback)."""
    grid = [[S6_WHITE] * W for _ in range(H)]
    stroke_rect(grid, 20, 18, W - 21, H - 19, S6_BLACK, 2)
    stroke_rect(grid, 27, 25, W - 28, H - 26, S6_BLACK, 1)

    f_kicker = load_font(15, bold=True)
    f_title = load_font(28, bold=True)
    f_sub = load_font(18, bold=False)
    f_lbl = load_font(15, bold=True)
    f_body = load_font(15, bold=False)
    f_ctrl = load_font(14, bold=True)

    draw_crisp_text(grid, "PROVENANCE & ATTRIBUTION  ·  CLOCKWISE NINE-GAZE (v2.1.0)", 48, 42, f_kicker, S6_RED)
    draw_crisp_text(grid, "Chart VIII: Attitudes of the Eyeball", 48, 68, f_title, S6_BLACK)
    draw_crisp_text(
        grid,
        "Genevieve Stebbins, Delsarte System of Dramatic Expression (1886)",
        48,
        104,
        f_sub,
        S6_BLUE,
    )
    fill_rect(grid, 48, 134, W - 48, 136, S6_BLACK)

    # Small Normo-normal emblem on top-right
    em = center_gray.crop((16, 89, 784, 395)).resize((126, 50), Image.Resampling.LANCZOS)
    ep = em.load()
    ex0, ey0 = W - 48 - 126, 44
    for yy in range(50):
        for xx in range(126):
            if ep[xx, yy] < 132:
                grid[ey0 + yy][ex0 + xx] = S6_BLACK

    rows = [
        ("Imprint / Year:", "New York: Edgar S. Werner, 1886  (Public Domain)"),
        ("Illustrator:", "Illustrator uncertain / undocumented in the 1886 edition."),
        ("Source Plate:", "delsarte-1886-eyeball-plate.jpg (582x765) · Normo-normal = 13/17."),
        ("Reconstruction:", "Registered/composited single giant stationary eyeball (Normo-normal"),
        ("", "linework); isolated 1886 iris/pupil with reconstructed upper arc &"),
        ("", "clean sclera, clipped strictly inside eyelids at exactly 9 gazes."),
        ("Timeline:", "10-step clockwise loop across 9 unique gazes (Top bridges Center)."),
        ("Display Mode:", "ED2208 full refresh only · 60 s hold after refresh · 100% offline."),
    ]
    y = 148
    for lbl, val in rows:
        if lbl:
            draw_crisp_text(grid, lbl, 48, y, f_lbl, S6_BLACK)
        draw_crisp_text(grid, val, 190, y, f_body, S6_BLACK)
        y += 23 if lbl else 20

    fill_rect(grid, 48, 368, W - 48, 369, S6_RED)
    draw_crisp_text(grid, "PHYSICAL CONTROLS (ACTIVE-LOW TOP BUTTONS)", 48, 380, f_kicker, S6_BLUE)
    draw_crisp_text(
        grid,
        "Green (GPIO3): Return to artwork   ·   White-L (GPIO4): Pause / Resume",
        48,
        404,
        f_ctrl,
        S6_BLACK,
    )
    draw_crisp_text(
        grid,
        "White-R (GPIO5): Next clockwise step (10-step wrap)   ·   Auto-return 60 s",
        48,
        426,
        f_body,
        S6_BLACK,
    )
    return grid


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


def img_to_b64_png(im: Image.Image) -> str:
    bio = io.BytesIO()
    im.save(bio, format="PNG", optimize=True)
    return base64.b64encode(bio.getvalue()).decode("ascii")


def write_reconstructed_svg_master(
    out_path: Path,
    base_sclera_gray: Image.Image,
    iris_rgba: Image.Image,
    sclera_poly_px: list[tuple[float, float]],
    gaze_centers_px: list[tuple[float, float]],
) -> None:
    """Write editable RECONSTRUCTED LAYERED MASTER SVG with fixed eye + clipPath + 9 iris layers."""
    # Transparent ink-only base eye layer
    base_rgba = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    bp, rp = base_sclera_gray.load(), base_rgba.load()
    for y in range(H):
        for x in range(W):
            v = bp[x, y]
            if v < 248:
                rp[x, y] = (18, 18, 22, min(255, 255 - v))
    base_b64 = img_to_b64_png(base_rgba)

    # Archival ink-tinted transparent iris disc
    iris_tinted = Image.new("RGBA", iris_rgba.size, (0, 0, 0, 0))
    ip, itp = iris_rgba.load(), iris_tinted.load()
    for y in range(iris_rgba.height):
        for x in range(iris_rgba.width):
            v, _, _, a = ip[x, y]
            if a > 0 and v < 248:
                ink_a = int(round((255 - v) * (a / 255.0)))
                itp[x, y] = (18, 18, 22, min(255, ink_a))
    iris_b64 = img_to_b64_png(iris_tinted)
    iw, ih = iris_tinted.size

    poly_str = " ".join(f"{x:.1f},{y:.1f}" for x, y in sclera_poly_px)
    gaze_layers: list[str] = []
    for g, (gx, gy) in zip(NINE_GAZES, gaze_centers_px):
        vis = "inline" if g["index"] == 4 else "none"
        tx = gx - iw * 0.5
        ty = gy - ih * 0.5
        gaze_layers.append(
            f'    <g id="layer-gaze-{g["index"]:02d}-{g["direction"]}" data-pose="{g["label"]}" '
            f'data-prior-17="{g["prior_17_slot"]}" style="display:{vis}">\n'
            f'      <use href="#authentic-iris-1886" transform="translate({tx:.2f},{ty:.2f})" />\n'
            f"    </g>"
        )

    svg = "\n".join([
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<svg xmlns="http://www.w3.org/2000/svg" width="800" height="480" viewBox="0 0 800 480">',
        "  <title>RECONSTRUCTED LAYERED MASTER — One Giant Stationary Delsarte Eye, Nine Gazes (v2.0.0)</title>",
        "  <desc>RECONSTRUCTED LAYERED MASTER (not an original 1886 vector file). "
        "Fixed stationary eye linework from Chart VIII Normo-normal (Genevieve Stebbins, "
        "Delsarte System of Dramatic Expression, Edgar S. Werner, 1886; illustrator uncertain). "
        "Isolated 1886 iris/pupil with symmetrically reconstructed upper arc, clipped strictly inside "
        "the registered sclera polygon at exactly 9 gaze positions. Default visible gaze: 04 center (Normo-normal).</desc>",
        "  <defs>",
        f'    <clipPath id="sclera-aperture"><polygon points="{poly_str}" /></clipPath>',
        f'    <image id="stationary-eye-linework" width="{W}" height="{H}" href="data:image/png;base64,{base_b64}" />',
        f'    <image id="authentic-iris-1886" width="{iw}" height="{ih}" href="data:image/png;base64,{iris_b64}" />',
        "  </defs>",
        '  <g id="layer-paper-ground">',
        '    <rect x="0" y="0" width="800" height="480" fill="#F8F8F4" />',
        "  </g>",
        '  <g id="layer-nine-gazes-clipped" clip-path="url(#sclera-aperture)">',
        *gaze_layers,
        "  </g>",
        '  <g id="layer-stationary-eye-outline">',
        '    <use href="#stationary-eye-linework" />',
        "  </g>",
        '  <g id="layer-reconstruction-guides" style="display:none">',
        f'    <polygon points="{poly_str}" fill="none" stroke="#224EA8" stroke-dasharray="5 3" stroke-width="1.5" />',
        "  </g>",
        "</svg>",
        "",
    ])
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(svg, encoding="utf-8")


def write_pack_header(
    out_path: Path,
    artwork_z: list[tuple[str, bytes]],
    prov_z: bytes,
) -> tuple[int, str]:
    blob = bytearray()
    offsets: list[tuple[int, int]] = []
    for _, zdata in artwork_z:
        offsets.append((len(blob), len(zdata)))
        blob.extend(zdata)
    prov_off = len(blob)
    prov_len = len(prov_z)
    blob.extend(prov_z)

    sha256 = hashlib.sha256(blob).hexdigest()
    lines = [
        "#pragma once",
        "// Generated by projects/reterminal-e1002/delsarte-loop/tools/build_delsarte_loop.py (v2.1.0)",
        "// Registered single giant stationary eyeball (Chart VIII Normo-normal, Stebbins 1886;",
        "//   illustrator uncertain/undocumented), EXACTLY 9 unique gaze images + 1 provenance card,",
        "//   played on the canonical 10-entry clockwise timeline [4,1,2,5,8,7,6,3,0,1].",
        "//   Verified zero pixel differences outside sclera_mask across all 9 unpacked frames.",
        f"// Total compressed bytes: {len(blob)} (uncompressed: {(len(artwork_z) + 1) * RAW_BYTES} B)",
        f"// Pack SHA-256: {sha256}",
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
        f"static constexpr uint8_t DELSARTE_ARTWORK_COUNT = {len(artwork_z)};",
        f"static constexpr uint8_t DELSARTE_PROVENANCE_INDEX = {len(artwork_z)};",
        f"static constexpr uint8_t DELSARTE_TOTAL_FRAMES = {len(artwork_z) + 1};",
        f"static constexpr uint8_t DELSARTE_TIMELINE_LENGTH = {len(CLOCKWISE_TIMELINE_INDICES)};",
        "static constexpr uint8_t DELSARTE_TIMELINE[DELSARTE_TIMELINE_LENGTH] = {"
        + ", ".join(str(i) for i in CLOCKWISE_TIMELINE_INDICES)
        + "};",
        f"static constexpr uint16_t DELSARTE_W = {W};",
        f"static constexpr uint16_t DELSARTE_H = {H};",
        f"static constexpr size_t DELSARTE_RAW_FRAME_BYTES = {RAW_BYTES};",
        f"static constexpr uint32_t DELSARTE_PACK_BYTES = {len(blob)}U;",
        f'static const char DELSARTE_PACK_SHA256[] = "{sha256}";',
        "",
        "struct DelsarteFrameMeta {",
        "    const char *slug;",
        "    uint32_t offset;",
        "    uint32_t comp_len;",
        "    uint16_t hold_seconds;",
        "    bool is_provenance;",
        "};",
        "",
        "static const DelsarteFrameMeta DELSARTE_FRAMES[DELSARTE_TOTAL_FRAMES] = {",
    ]
    for (slug, _), (off, clen) in zip(artwork_z, offsets):
        lines.append(f'    {{"{slug}", {off}U, {clen}U, 60U, false}},')
    lines.append(f'    {{"provenance", {prov_off}U, {prov_len}U, 60U, true}}')
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint8_t DELSARTE_PACK_BLOB[{len(blob)}] PROGMEM = {{")
    for off in range(0, len(blob), 20):
        chunk = blob[off : off + 20]
        row = ",".join(f"0x{b:02X}" for b in chunk)
        comma = "," if off + 20 < len(blob) else ""
        lines.append(f"    {row}{comma}")
    lines.append("};")
    lines.append("")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines), encoding="utf-8")
    return len(blob), sha256


def save_smooth_gif(
    plate_path: Path,
    timeline: list[int],
    out_path: Path,
    size: tuple[int, int],
) -> tuple[int, dict]:
    """Build a compact localized-rectangle smooth GIF directly at native output size.

    Encodes 10 exact clockwise anchors + 3 eased in-betweens per leg (40 frames total),
    using an 8-tone archival ink-to-paper palette and disposal=1 localized dirty-rectangle
    delta compression so every pixel outside sclera_mask stays bit-identical (0 diffs).
    """
    gw, gh = size
    inbetweens = int(SMOOTH_MOTION_SPEC["gif_inbetweens_per_leg"])
    inb_ms = int(SMOOTH_MOTION_SPEC["gif_inbetween_ms"])
    anchor_holds = list(SMOOTH_MOTION_SPEC["gif_anchor_hold_ms"])
    assert len(timeline) == 10 and len(anchor_holds) == 10

    res_g = render_target_nine_gaze(plate_path, gw, gh, rim_fill_x=0.97, max_fill_y=0.90)
    iris_luma = build_premultiplied_iris_luma(res_g.iris_patch_rgba)

    # 8-tone archival paper-to-ink palette (index 0 = paper, index 7 = ink)
    n_tones = 8
    palette = []
    for k in range(n_tones):
        t = k / float(n_tones - 1)
        r = int(round(248 + (18 - 248) * t))
        g = int(round(248 + (18 - 248) * t))
        b = int(round(244 + (22 - 244) * t))
        palette.extend([r, g, b])
    palette.extend([0, 0, 0] * (256 - n_tones))

    def gray_to_pal(gray_im: Image.Image) -> Image.Image:
        gp = gray_im.tobytes()
        # Deterministic 8-level quantization (no temporal dither flicker!)
        qbytes = bytes(min(n_tones - 1, max(0, int(round((255 - v) * (n_tones - 1) / 255.0)))) for v in gp)
        p_im = Image.frombytes("P", (gw, gh), qbytes)
        p_im.putpalette(palette)
        return p_im

    anchor_pals = [gray_to_pal(f) for f in res_g.frames_gray]
    anchor_rgb_hashes = [hashlib.sha256(p.convert("RGB").tobytes()).hexdigest() for p in anchor_pals]
    assert len(set(anchor_rgb_hashes)) == 9, f"Quantized anchors at {size} must remain 9 unique images"

    frames_gray_all: list[Image.Image] = []
    frames_pal: list[Image.Image] = []
    durations_ms: list[int] = []
    anchor_frame_positions: list[int] = []

    for step_i, a_idx in enumerate(timeline):
        b_idx = timeline[(step_i + 1) % len(timeline)]
        # Exact anchor keyframe
        anchor_frame_positions.append(len(frames_pal))
        frames_gray_all.append(res_g.frames_gray[a_idx])
        frames_pal.append(anchor_pals[a_idx])
        durations_ms.append(anchor_holds[step_i])

        # Smooth eased in-betweens moving single iris inside fixed sclera_mask
        ax, ay = res_g.gaze_centers_px[a_idx]
        bx, by = res_g.gaze_centers_px[b_idx]
        for k in range(1, inbetweens + 1):
            u = ease_in_out_cubic(k / float(inbetweens + 1))
            fg = composite_smooth_frame_gray(res_g, iris_luma, ax + (bx - ax) * u, ay + (by - ay) * u)
            frames_gray_all.append(fg)
            frames_pal.append(gray_to_pal(fg))
            durations_ms.append(inb_ms)

    inv_smooth = verify_smooth_sequence_invariants(
        frames_gray_all, res_g.frames_gray[4], res_g.sclera_mask, f"gif-{gw}x{gh}-smooth"
    )

    out_path.parent.mkdir(parents=True, exist_ok=True)
    # disposal=1 leaves previous stationary exterior intact so Pillow stores localized sclera deltas
    frames_pal[0].save(
        out_path,
        format="GIF",
        save_all=True,
        append_images=frames_pal[1:],
        duration=durations_ms,
        loop=0,
        optimize=True,
        disposal=1,
    )

    # Independently decode saved GIF and verify every anchor + zero outside-mask diff across ALL frames!
    sm_bytes = res_g.sclera_mask.tobytes()
    ref_rgb = anchor_pals[4].convert("RGB").tobytes()
    decoded_anchors: list[int] = []
    decoded_durations: list[int] = []
    outside_diff_px = 0
    with Image.open(out_path) as gif_im:
        assert gif_im.n_frames == len(frames_pal), f"GIF frame count mismatch: {gif_im.n_frames}"
        assert gif_im.info.get("loop", -1) == 0, "GIF must loop infinitely (loop=0)"
        for f_i in range(gif_im.n_frames):
            gif_im.seek(f_i)
            decoded_durations.append(int(gif_im.info.get("duration", 0)))
            rgb_b = gif_im.convert("RGB").tobytes()
            # Check outside sclera_mask identical to stationary exterior
            for p_i in range(gw * gh):
                if sm_bytes[p_i] == 0:
                    o = p_i * 3
                    if rgb_b[o : o + 3] != ref_rgb[o : o + 3]:
                        outside_diff_px += 1
            if f_i in anchor_frame_positions:
                h = hashlib.sha256(rgb_b).hexdigest()
                matched = anchor_rgb_hashes.index(h)
                decoded_anchors.append(matched)

    assert outside_diff_px == 0, f"Decoded GIF {out_path.name} had {outside_diff_px} outside-mask pixel diffs!"
    assert decoded_anchors == list(timeline), f"Decoded GIF anchors {decoded_anchors} != {timeline}"
    assert decoded_durations == durations_ms, f"Decoded GIF durations mismatch"

    return out_path.stat().st_size, {
        "n_frames": len(frames_pal),
        "anchor_frames": len(timeline),
        "inbetweens_per_leg": inbetweens,
        "unique_anchors": 9,
        "decoded_anchor_order": decoded_anchors,
        "outside_mask_diff_pixels": outside_diff_px,
        "total_cycle_ms": sum(decoded_durations),
        "loop": 0,
        "smooth_audit": inv_smooth,
        "sha256": hashlib.sha256(out_path.read_bytes()).hexdigest(),
    }


def write_offline_viewer(
    out_path: Path,
    manifest: dict,
    artwork_imgs: list[Image.Image],
    prov_img: Image.Image,
    base_sclera_gray: Image.Image,
    iris_luma: Image.Image,
    sclera_poly_px: list[tuple[float, float]],
    gaze_centers_px: list[tuple[float, float]],
) -> None:
    """Standalone offline HTML/CSS/JS viewer/editor supporting BOTH Smooth Glide (Nesso/GIF) and Discrete E1002 modes."""
    # Archival base RGB + transparent ink iris PNG for crisp HTML5 canvas smooth compositing
    base_rgb = Image.new("RGB", (W, H), (248, 248, 244))
    bp, brp = base_sclera_gray.load(), base_rgb.load()
    for y in range(H):
        for x in range(W):
            t = bp[x, y] / 255.0
            brp[x, y] = (int(round(18 + 230 * t)), int(round(18 + 230 * t)), int(round(22 + 222 * t)))

    iw, ih = iris_luma.size
    iris_rgba = Image.new("RGBA", (iw, ih), (0, 0, 0, 0))
    lp, ip = iris_luma.load(), iris_rgba.load()
    for y in range(ih):
        for x in range(iw):
            v = lp[x, y]
            if v < 252:
                ip[x, y] = (18, 18, 22, min(255, 255 - v))

    frames_bundle = [
        {**meta, "dataUri": "data:image/png;base64," + img_to_b64_png(im)}
        for meta, im in zip(manifest["gaze_states"], artwork_imgs)
    ]
    bundle_json = json.dumps({
        "manifest": manifest,
        "frames": frames_bundle,
        "timeline": manifest["timeline"],
        "motion": SMOOTH_MOTION_SPEC,
        "baseDataUri": "data:image/png;base64," + img_to_b64_png(base_rgb),
        "irisDataUri": "data:image/png;base64," + img_to_b64_png(iris_rgba),
        "irisSize": [iw, ih],
        "scleraPoly": [[round(x, 2), round(y, 2)] for x, y in sclera_poly_px],
        "anchors": [[round(x, 2), round(y, 2)] for x, y in gaze_centers_px],
        "provenanceDataUri": "data:image/png;base64," + img_to_b64_png(prov_img),
    })

    html = f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8" />
<meta name="viewport" content="width=device-width,initial-scale=1" />
<title>Delsarte Smooth-Gaze &amp; E1002 Anchor Viewer (v2.2.0) — Offline Timeline Editor</title>
<style>
  :root {{ --bg:#151618; --panel:#1f2226; --border:#333840; --ink:#ecebe6; --muted:#9ea3ab; --accent:#c83e37; --green:#388e52; --blue:#4f80d8; }}
  * {{ box-sizing:border-box; }}
  body {{ margin:0; font-family:Georgia,serif; background:var(--bg); color:var(--ink); line-height:1.45; }}
  header {{ padding:16px 24px; border-bottom:1px solid var(--border); display:flex; flex-wrap:wrap; align-items:baseline; justify-content:space-between; gap:12px; }}
  header h1 {{ margin:0; font-size:1.2rem; }}
  header .sub {{ color:var(--muted); font-size:0.85rem; font-family:-apple-system,system-ui,sans-serif; }}
  main {{ max-width:1180px; margin:0 auto; padding:20px 24px 48px; }}
  .stage-wrap {{ display:grid; grid-template-columns:minmax(0,824px) minmax(260px,1fr); gap:20px; align-items:start; }}
  @media (max-width:1020px) {{ .stage-wrap {{ grid-template-columns:1fr; }} }}
  .bezel {{ background:#2b2d31; border-radius:14px; padding:12px; border:2px solid #444850; }}
  .top-buttons {{ display:flex; gap:10px; padding:0 4px 10px; font-family:-apple-system,system-ui,sans-serif; }}
  .hw-btn {{ border:1px solid #555; border-radius:6px; padding:6px 12px; cursor:pointer; font-size:0.78rem; font-weight:600; color:#fff; background:#3c4048; }}
  .hw-btn.green {{ background:var(--green); border-color:#53b56f; }}
  .hw-btn.white {{ background:#e6e6e0; color:#1a1b1e; border-color:#fff; }}
  .screen-frame {{ width:100%; aspect-ratio:800/480; background:#f8f8f4; border:2px solid #111; overflow:hidden; }}
  .screen-frame canvas {{ width:100%; height:100%; display:block; }}
  .panel {{ background:var(--panel); border:1px solid var(--border); border-radius:10px; padding:16px; font-family:-apple-system,system-ui,sans-serif; font-size:0.86rem; }}
  .panel h2 {{ margin:0 0 10px; font-size:0.95rem; font-family:Georgia,serif; }}
  .row {{ display:flex; gap:8px; flex-wrap:wrap; align-items:center; margin-bottom:10px; }}
  button, select, input {{ font-family:-apple-system,system-ui,sans-serif; font-size:0.84rem; background:#2a2e35; color:var(--ink); border:1px solid var(--border); border-radius:6px; padding:6px 10px; }}
  button {{ cursor:pointer; }}
  button.primary {{ background:var(--blue); border-color:#6d98e6; color:#fff; }}
  .badge {{ display:inline-block; padding:2px 7px; border-radius:999px; font-size:0.74rem; background:#2c313a; color:var(--muted); border:1px solid var(--border); }}
  .meta-list {{ margin:8px 0 0; padding:0; list-style:none; color:var(--muted); }}
  .meta-list li {{ margin:4px 0; }}
  .meta-list strong {{ color:var(--ink); }}
  .timeline {{ margin-top:22px; background:var(--panel); border:1px solid var(--border); border-radius:10px; padding:16px; font-family:-apple-system,system-ui,sans-serif; }}
  .tl-strip {{ display:grid; grid-template-columns:repeat(5,minmax(0,1fr)); gap:8px; margin:12px 0 18px; }}
  @media (max-width:860px) {{ .tl-strip {{ grid-template-columns:repeat(2,minmax(0,1fr)); }} }}
  .grid3x3 {{ display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:10px; margin-top:12px; }}
  .card {{ background:#17191c; border:1px solid var(--border); border-radius:8px; padding:8px; display:flex; flex-direction:column; gap:6px; }}
  .card.active {{ border-color:var(--accent); box-shadow:0 0 0 1px var(--accent); }}
  .card img {{ width:100%; aspect-ratio:800/480; background:#f8f8f4; border-radius:4px; cursor:pointer; display:block; }}
  .card-title {{ font-size:0.76rem; font-weight:600; }}
  .card-sub {{ font-size:0.72rem; color:var(--muted); }}
  .card-controls {{ display:flex; gap:4px; align-items:center; justify-content:space-between; }}
  .card-controls input[type=number] {{ width:62px; padding:2px 5px; font-size:0.74rem; }}
  textarea {{ width:100%; min-height:84px; margin-top:10px; background:#111316; color:#d5d9e0; border:1px solid var(--border); border-radius:6px; padding:8px; font-family:ui-monospace,Menlo,monospace; font-size:0.75rem; }}
</style>
</head>
<body>
<header>
  <div>
    <h1>Delsarte Smooth-Gaze &amp; E1002 Clockwise Viewer (v2.2.0) — Offline Timeline Editor</h1>
    <div class="sub">One giant stationary 1886 eyeball · 9 exact anchor keyframes · 10-step clockwise timeline · Smooth iris glide (Nesso/GIF) or Discrete E1002 anchors · 100% offline</div>
  </div>
  <div class="sub" id="statusPill">Artwork-only · Smooth glide</div>
</header>
<main>
  <div class="stage-wrap">
    <div class="bezel">
      <div class="top-buttons">
        <button class="hw-btn green" id="btnGreen">GPIO3 Green: Provenance / Return</button>
        <button class="hw-btn white" id="btnWhiteL">GPIO4 White-L: Pause / Resume</button>
        <button class="hw-btn white" id="btnWhiteR">GPIO5 White-R: Next Clockwise Step</button>
      </div>
      <div class="screen-frame"><canvas id="screenCanvas" width="800" height="480"></canvas></div>
    </div>
    <div class="panel">
      <h2>Playback, Motion &amp; Cadence</h2>
      <div class="row">
        <button class="primary" id="btnPlayPause">Pause Preview</button>
        <button id="btnPrev">Prev</button>
        <button id="btnNext">Next</button>
        <button id="btnReset">Reset</button>
      </div>
      <div class="row">
        <label for="motionSel">Motion:</label>
        <select id="motionSel">
          <option value="smooth" selected>Smooth Iris Glide (Nesso / GIF)</option>
          <option value="discrete">Discrete Anchors (E1002 E-Paper)</option>
        </select>
      </div>
      <div class="row">
        <label for="speedSel">Preview speed:</label>
        <select id="speedSel">
          <option value="1100" selected>Brisk preview (1.1 s/step)</option>
          <option value="2200">Nesso calm cadence (2.2 s/step)</option>
          <option value="60000">E1002 e-paper hold (60 s/step)</option>
        </select>
      </div>
      <div class="row"><span class="badge" id="modeBadge">ARTWORK ONLY</span></div>
      <ul class="meta-list" id="frameMeta"></ul>
    </div>
  </div>
  <section class="timeline">
    <div class="row" style="justify-content:space-between;margin:0">
      <strong>Canonical 10-Step Clockwise Timeline ([4,1,2,5,8,7,6,3,0,1] — 9 Exact Anchors, Top Bridges Center)</strong>
      <div class="row" style="margin:0">
        <button id="btnExport">Export Portable Smooth/Clockwise JSON</button>
        <button id="btnImport">Import JSON</button>
      </div>
    </div>
    <div class="tl-strip" id="tlStrip"></div>
    <strong>Registered 3×3 Unique Gaze Anchors (Click to Retarget Smoothly)</strong>
    <div class="grid3x3" id="grid"></div>
    <textarea id="jsonBox" placeholder="Export or paste portable clockwise/smooth timeline JSON here..."></textarea>
  </section>
</main>
<script>
const B = {bundle_json};
const initialTimeline = B.timeline.map(t => ({{ ...t, enabled: true }}));
let timeline = structuredClone(initialTimeline);
let cursor = 0; // Step 0 -> Center (asset 4)
let showingProv = false, paused = false;

function loadImg(src) {{ const i = new Image(); i.src = src; return i; }}
const baseImg = loadImg(B.baseDataUri);
const irisImg = loadImg(B.irisDataUri);
const provImg = loadImg(B.provenanceDataUri);
const anchorImgs = B.frames.map(f => loadImg(f.dataUri));

const cv = document.getElementById("screenCanvas"), ctx = cv.getContext("2d");
const frameMeta = document.getElementById("frameMeta");
const modeBadge = document.getElementById("modeBadge");
const statusPill = document.getElementById("statusPill");
const tlStripEl = document.getElementById("tlStrip");
const gridEl = document.getElementById("grid");
const speedSel = document.getElementById("speedSel");
const motionSel = document.getElementById("motionSel");
const btnPlayPause = document.getElementById("btnPlayPause");
const jsonBox = document.getElementById("jsonBox");

let curX = B.anchors[4][0], curY = B.anchors[4][1];
let startX = curX, startY = curY, targetX = curX, targetY = curY;
let animStart = 0, animDur = 0, animActive = false, settledAnchor = 4;
let lastStepMs = performance.now();

function easeInOutCubic(t) {{
  if (t <= 0) return 0; if (t >= 1) return 1;
  return t < 0.5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2;
}}
function snapToAnchor(aIdx, now) {{
  const idx = (typeof aIdx === "number" && aIdx >= 0 && aIdx < B.anchors.length) ? aIdx : 4;
  const pos = B.anchors[idx];
  curX = pos[0]; curY = pos[1];
  startX = curX; startY = curY;
  targetX = curX; targetY = curY;
  animActive = false; animDur = 0;
  settledAnchor = idx;
  lastStepMs = now;
}}
function updateMotion(now) {{
  if (!animActive || showingProv) return;
  const elapsed = now - animStart;
  if (elapsed >= animDur || animDur <= 0) {{
    curX = targetX; curY = targetY;
    animActive = false; settledAnchor = timeline[cursor].asset_index;
  }} else {{
    const u = easeInOutCubic(elapsed / animDur);
    curX = startX + (targetX - startX) * u;
    curY = startY + (targetY - startY) * u;
    settledAnchor = -1;
  }}
}}
function retarget(newCursor, now, isManual) {{
  updateMotion(now);
  cursor = ((newCursor % timeline.length) + timeline.length) % timeline.length;
  const aIdx = timeline[cursor].asset_index;
  startX = curX; startY = curY;
  targetX = B.anchors[aIdx][0]; targetY = B.anchors[aIdx][1];
  const smoothOn = motionSel.value === "smooth";
  const dur = smoothOn ? (isManual ? B.motion.manual_transition_ms : Math.min(B.motion.auto_transition_ms, parseInt(speedSel.value, 10) * 0.45)) : 0;
  if (!smoothOn || dur <= 0 || Math.hypot(targetX - startX, targetY - startY) < 0.5) {{
    snapToAnchor(aIdx, now);
  }} else {{
    animStart = now; animDur = dur; animActive = true; settledAnchor = -1;
    lastStepMs = now;
  }}
  showingProv = false;
  renderCards();
}}
function validateImportedTimeline(payload) {{
  if (!payload || typeof payload !== "object" || !Array.isArray(payload.timeline) || payload.timeline.length === 0) {{
    throw new Error("Expected non-empty timeline array");
  }}
  const candidate = [];
  for (let idx = 0; idx < payload.timeline.length; idx++) {{
    const row = payload.timeline[idx];
    if (!row || typeof row !== "object") {{
      throw new Error(`Invalid timeline entry at index ${{idx}}`);
    }}
    const rawIdx = row.asset_index;
    if (typeof rawIdx !== "number" || !Number.isInteger(rawIdx) || rawIdx < 0 || rawIdx >= B.frames.length) {{
      throw new Error(`Invalid asset_index at step ${{idx}}: ${{String(rawIdx)}}`);
    }}
    const rawHold = row.hold_s === undefined ? 60 : Number(row.hold_s);
    if (!Number.isFinite(rawHold)) {{
      throw new Error(`Invalid hold_s at step ${{idx}}`);
    }}
    const rawPrev = row.preview_ms === undefined ? 1100 : Number(row.preview_ms);
    if (!Number.isFinite(rawPrev)) {{
      throw new Error(`Invalid preview_ms at step ${{idx}}`);
    }}
    const roleStr = (typeof row.role === "string" && row.role.trim().length > 0)
      ? row.role.trim()
      : B.frames[rawIdx].direction;
    candidate.push({{
      step: idx,
      asset_index: rawIdx,
      role: roleStr,
      hold_s: Math.max(60, Math.round(rawHold)),
      preview_ms: Math.max(200, Math.round(rawPrev)),
      enabled: row.enabled === undefined ? true : Boolean(row.enabled),
    }});
  }}
  if (!candidate.some(c => c.enabled)) {{
    throw new Error("Timeline must contain at least one enabled step");
  }}
  return candidate;
}}
function syncCursorToAsset(assetIdx) {{
  if (timeline[cursor] && timeline[cursor].asset_index === assetIdx) return cursor;
  const found = timeline.findIndex(t => t.asset_index === assetIdx);
  return found >= 0 ? found : 0;
}}
function step(delta, isManual) {{
  const en = timeline.map((t, i) => t.enabled ? i : -1).filter(i => i >= 0);
  if (!en.length) return;
  const pos = en.indexOf(cursor);
  const next = en[pos === -1 ? 0 : (pos + delta + en.length) % en.length];
  retarget(next, performance.now(), isManual);
}}
function renderCards() {{
  const entry = timeline[cursor] || timeline[0];
  const s = B.frames[entry.asset_index] || B.frames[4];
  if (showingProv) {{
    modeBadge.textContent = "PROVENANCE CARD (GPIO3)";
    statusPill.textContent = `Showing provenance · Press GPIO3/4/5 to return to step ${{cursor + 1}}/10 (${{s.slug}})`;
  }} else {{
    const mTag = motionSel.value === "smooth" ? "SMOOTH GLIDE" : "DISCRETE E1002";
    modeBadge.textContent = paused ? `ARTWORK ONLY (PAUSED · ${{mTag}})` : `ARTWORK ONLY (${{mTag}})`;
    statusPill.textContent = `Step ${{cursor + 1}}/10 (${{entry.role}}) · Anchor ${{s.index + 1}}/9 (${{s.label}})`;
  }}
  btnPlayPause.textContent = paused ? "Resume Preview" : "Pause Preview";
  frameMeta.innerHTML = [
    `<li><strong>Timeline step:</strong> ${{cursor + 1}} / ${{timeline.length}} — ${{entry.role}}</li>`,
    `<li><strong>Anchor keyframe:</strong> ${{s.index + 1}} / 9 — ${{s.label}} [${{s.row}}, ${{s.col}}]</li>`,
    `<li><strong>Motion curve:</strong> ${{motionSel.value === "smooth" ? "easeInOutCubic inside fixed sclera (Nesso/GIF)" : "Discrete full-refresh anchors (E1002 v2.1.0)"}}</li>`,
    `<li><strong>Registration invariant:</strong> 0 px diff outside sclera aperture</li>`,
    `<li><strong>E1002 hardware cadence:</strong> ED2208 full refresh + ${{entry.hold_s}} s deep-sleep hold</li>`,
  ].join("");

  tlStripEl.innerHTML = "";
  timeline.forEach((item, i) => {{
    const g = B.frames[item.asset_index];
    const card = document.createElement("div");
    card.className = "card" + (i === cursor ? " active" : "");
    const img = document.createElement("img");
    img.src = g.dataUri; img.alt = g.slug;
    img.onclick = () => retarget(i, performance.now(), true);
    const ttl = document.createElement("div");
    ttl.className = "card-title";
    ttl.textContent = `${{i + 1}}/10 · ${{item.role}}`;
    const sub = document.createElement("div");
    sub.className = "card-sub";
    sub.textContent = `anchor #${{item.asset_index}} [${{g.row}},${{g.col}}]`;
    const ctrl = document.createElement("div");
    ctrl.className = "card-controls";
    const hold = document.createElement("input");
    hold.type = "number"; hold.min = "60"; hold.step = "10"; hold.value = String(item.hold_s);
    hold.onchange = () => {{ item.hold_s = Math.max(60, parseInt(hold.value || "60", 10)); renderCards(); }};
    ctrl.append(Object.assign(document.createElement("span"), {{ textContent: "E1002 (s):" }}), hold);
    card.append(img, ttl, sub, ctrl);
    tlStripEl.append(card);
  }});

  gridEl.innerHTML = "";
  B.frames.forEach((item, i) => {{
    const card = document.createElement("div");
    card.className = "card" + (i === entry.asset_index ? " active" : "");
    const img = document.createElement("img");
    img.src = item.dataUri; img.alt = item.slug;
    img.onclick = () => retarget(syncCursorToAsset(i), performance.now(), true);
    const ttl = document.createElement("div");
    ttl.className = "card-title";
    ttl.textContent = `${{i + 1}}/9 · ${{item.label}} (${{item.direction}})`;
    card.append(img, ttl);
    gridEl.append(card);
  }});
}}
function animate(now) {{
  const stepMs = parseInt(speedSel.value, 10);
  if (!paused && !showingProv && !animActive && (now - lastStepMs >= stepMs)) {{
    step(+1, false);
  }}
  updateMotion(now);
  ctx.clearRect(0, 0, 800, 480);
  if (showingProv) {{
    if (provImg.complete) ctx.drawImage(provImg, 0, 0);
  }} else if (settledAnchor >= 0 && anchorImgs[settledAnchor].complete) {{
    ctx.drawImage(anchorImgs[settledAnchor], 0, 0);
  }} else if (baseImg.complete && irisImg.complete) {{
    ctx.drawImage(baseImg, 0, 0);
    ctx.save();
    ctx.beginPath();
    B.scleraPoly.forEach((p, idx) => idx === 0 ? ctx.moveTo(p[0], p[1]) : ctx.lineTo(p[0], p[1]));
    ctx.closePath();
    ctx.clip();
    ctx.drawImage(irisImg, curX - B.irisSize[0] / 2, curY - B.irisSize[1] / 2);
    ctx.restore();
  }}
  requestAnimationFrame(animate);
}}
document.getElementById("btnGreen").onclick = () => {{ showingProv = !showingProv; lastStepMs = performance.now(); renderCards(); }};
document.getElementById("btnWhiteL").onclick = () => {{ if (showingProv) showingProv = false; else paused = !paused; lastStepMs = performance.now(); renderCards(); }};
document.getElementById("btnWhiteR").onclick = () => {{ if (showingProv) {{ showingProv = false; renderCards(); }} else step(+1, true); }};
btnPlayPause.onclick = () => {{ paused = !paused; lastStepMs = performance.now(); renderCards(); }};
document.getElementById("btnPrev").onclick = () => step(-1, true);
document.getElementById("btnNext").onclick = () => step(+1, true);
document.getElementById("btnReset").onclick = () => {{ timeline = structuredClone(initialTimeline); paused = false; showingProv = false; retarget(0, performance.now(), false); }};
motionSel.onchange = () => {{
  if (motionSel.value === "discrete") {{
    const aIdx = (timeline[cursor] || timeline[0]).asset_index;
    snapToAnchor(aIdx, performance.now());
  }}
  renderCards();
}};
speedSel.onchange = () => {{ lastStepMs = performance.now(); }};
document.getElementById("btnExport").onclick = () => {{
  jsonBox.value = JSON.stringify({{
    schema: "opentoy-delsarte-smooth-v2.2",
    unique_gaze_count: B.frames.length,
    timeline_length: timeline.length,
    timeline_indices: timeline.map(t => t.asset_index),
    smooth_motion: B.motion,
    timeline: timeline.map(({{ step: st, asset_index, role, hold_s, preview_ms }}) => ({{ step: st, asset_index, role, hold_s, preview_ms }})),
  }}, null, 2);
}};
document.getElementById("btnImport").onclick = () => {{
  try {{
    const p = JSON.parse(jsonBox.value);
    const validated = validateImportedTimeline(p);
    timeline = validated;
    cursor = 0;
    showingProv = false;
    snapToAnchor(timeline[0].asset_index, performance.now());
    renderCards();
  }} catch (e) {{ alert("Invalid JSON: " + e.message); }}
}};
renderCards();
requestAnimationFrame(animate);
</script>
</body>
</html>
"""
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(html, encoding="utf-8")


def main() -> None:
    proj = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description="Build E1002 v2.1.0 clockwise nine-gaze giant eye pack & media.")
    parser.add_argument("--plate", type=Path, default=proj / "artwork" / "delsarte-1886-eyeball-plate.jpg")
    parser.add_argument("--viewer-only", action="store_true", help="Regenerate only viewer/index.html without touching pack, GIFs, PNGs, or manifest.")
    args = parser.parse_args()

    if args.viewer_only:
        manifest = json.loads((proj / "manifest.json").read_text(encoding="utf-8"))
        res = render_target_nine_gaze(args.plate, W, H, rim_fill_x=0.97, max_fill_y=0.90)
        decoded_imgs = [Image.open(proj / s["preview_png"]).convert("RGB") for s in manifest["gaze_states"]]
        prov_im = Image.open(proj / manifest["deliverables"]["provenance_png"]).convert("RGB")
        iris_luma_e1002 = build_premultiplied_iris_luma(res.iris_patch_rgba)
        write_offline_viewer(
            proj / "viewer" / "index.html",
            manifest,
            decoded_imgs,
            prov_im,
            res.base_sclera_gray,
            iris_luma_e1002,
            res.sclera_poly_px,
            res.gaze_centers_px,
        )
        print("REGENERATED_VIEWER_ONLY=1")
        return

    timeline_audit = verify_clockwise_timeline(CLOCKWISE_TIMELINE_INDICES)
    res = render_target_nine_gaze(args.plate, W, H, rim_fill_x=0.97, max_fill_y=0.90)
    inv_gray = verify_nine_gaze_invariants(
        [f.tobytes() for f in res.frames_gray], W, H, res.sclera_mask, "e1002-native-gray"
    )
    grids = dither_bw_locked_exterior(res.frames_gray, res.sclera_mask, S6_BLACK, S6_WHITE)

    # Clean frames dir so previews/frames holds ONLY the exact 9 unique gazes + provenance
    frames_dir = proj / "previews" / "frames"
    frames_dir.mkdir(parents=True, exist_ok=True)
    for old_png in frames_dir.glob("*.png"):
        old_png.unlink()

    artwork_z: list[tuple[str, bytes]] = []
    unpacked_flat: list[bytes] = []
    decoded_imgs: list[Image.Image] = []
    manifest_states: list[dict] = []

    for g, grid, (gx, gy) in zip(NINE_GAZES, grids, res.gaze_centers_px):
        slug = f"{g['index']+1:02d}-{g['direction']}"
        raw = pack_spectra6_4bpp(grid)
        z = zlib.compress(raw, level=9)
        dec_raw = zlib.decompress(z)
        assert dec_raw == raw
        dec_grid = unpack_spectra6_4bpp(dec_raw)
        assert dec_grid == grid

        used_codes = {code for row in dec_grid for code in row}
        assert used_codes.issubset({S6_BLACK, S6_WHITE}), f"Non-BW pixel on artwork {slug}"

        unpacked_flat.append(bytes(code for row in dec_grid for code in row))
        prev_im = render_preview(dec_grid)
        prev_im.save(frames_dir / f"{slug}.png", format="PNG", optimize=True)
        artwork_z.append((slug, z))
        decoded_imgs.append(prev_im)
        manifest_states.append({
            "index": g["index"],
            "row": g["row"],
            "col": g["col"],
            "id": g["id"],
            "slug": slug,
            "label": g["label"],
            "direction": g["direction"],
            "plane": g["plane"],
            "prior_17_slot": g["prior_17_slot"],
            "artwork_only": True,
            "hold_s": 60,
            "iris_center_crop_px": list(g["iris_xy"]),
            "iris_center_800x480_px": [round(gx, 2), round(gy, 2)],
            "compressed_bytes": len(z),
            "raw_bytes": RAW_BYTES,
            "sha256_raw": hashlib.sha256(raw).hexdigest(),
            "preview_png": f"previews/frames/{slug}.png",
        })
        print(f"  [{g['index']}] {slug:18s} ({g['label']:20s}): {len(z):6d} B")

    # Independently enforce ZERO pixel differences outside sclera_mask on PACKED & UNPACKED device bytes!
    inv_packed = verify_nine_gaze_invariants(unpacked_flat, W, H, res.sclera_mask, "e1002-packed-4bpp")
    print("E1002 INVARIANT CHECK:", inv_packed)

    # Provenance frame (button-triggered ONLY)
    prov_grid = render_provenance_frame(res.frames_gray[4])
    prov_raw = pack_spectra6_4bpp(prov_grid)
    prov_z = zlib.compress(prov_raw, level=9)
    assert zlib.decompress(prov_z) == prov_raw
    assert unpack_spectra6_4bpp(zlib.decompress(prov_z)) == prov_grid
    prov_im = render_preview(prov_grid)
    prov_im.save(frames_dir / "provenance-800x480.png", format="PNG", optimize=True)

    # Write C firmware pack
    header_path = proj / "firmware" / "ReTerminalE1002DelsarteLoop" / "delsarte_loop_pack.h"
    pack_bytes, pack_sha = write_pack_header(header_path, artwork_z, prov_z)

    # 3x3 contact sheet (exact 9 unique gazes)
    tw, th, pad = 400, 240, 10
    sheet = Image.new("RGB", (3 * tw + 4 * pad, 3 * th + 4 * pad), (32, 34, 38))
    for i, im in enumerate(decoded_imgs):
        r, c = divmod(i, 3)
        sheet.paste(im.resize((tw, th), Image.Resampling.LANCZOS), (pad + c * (tw + pad), pad + r * (th + pad)))
    sheet.save(proj / "previews" / "delsarte-loop-sheet.png", format="PNG", optimize=True)
    sheet.save(proj / "previews" / "delsarte-nine-gaze-3x3-sheet.png", format="PNG", optimize=True)

    # Diff audit overlay (zero red pixels outside sclera_mask)
    audit_im = render_diff_audit_overlay(decoded_imgs, res.sclera_mask, res.sclera_poly_px, res.gaze_centers_px)
    audit_im.save(proj / "previews" / "delsarte-diff-audit-800x480.png", format="PNG", optimize=True)

    # Smooth 40-frame clockwise GIFs (10 exact anchors + 30 eased localized-rect in-betweens) & static PNG fallback
    large_gif = proj / "previews" / "delsarte-peeking-loop-640x384.gif"
    large_gif_b, large_gif_audit = save_smooth_gif(args.plate, CLOCKWISE_TIMELINE_INDICES, large_gif, (640, 384))
    sig_gif = proj / "previews" / "delsarte-signature-280x168.gif"
    sig_gif_b, sig_gif_audit = save_smooth_gif(args.plate, CLOCKWISE_TIMELINE_INDICES, sig_gif, (280, 168))
    sig_png = proj / "previews" / "delsarte-signature-280x168.png"
    decoded_imgs[4].resize((280, 168), Image.Resampling.LANCZOS).save(sig_png, format="PNG", optimize=True)

    # Preserve editable layered SVG reconstruction master (same visual master)
    svg_path = proj / "artwork" / "delsarte-peeking-master-reconstruction.svg"
    write_reconstructed_svg_master(svg_path, res.base_sclera_gray, res.iris_patch_rgba, res.sclera_poly_px, res.gaze_centers_px)

    timeline_entries = [
        {
            "step": step_i,
            "asset_index": asset_idx,
            "slug": manifest_states[asset_idx]["slug"],
            "label": manifest_states[asset_idx]["label"],
            "direction": manifest_states[asset_idx]["direction"],
            "row": manifest_states[asset_idx]["row"],
            "col": manifest_states[asset_idx]["col"],
            "role": CLOCKWISE_TIMELINE_ROLES[step_i],
            "hold_s": 60,
            "preview_ms": PREVIEW_MS[step_i],
        }
        for step_i, asset_idx in enumerate(CLOCKWISE_TIMELINE_INDICES)
    ]

    manifest = {
        "schema": "opentoy-delsarte-smooth-v2.2",
        "project": "OpenToy reTerminal E1002 Delsarte Clockwise Nine-Gaze Giant Eye (Shared Browser/GIF Smooth v2.2)",
        "version": "2.1.0",
        "media_motion_version": "2.2.0",
        "date": "2026-12-09",
        "unique_gaze_count": 9,
        "timeline_length": len(CLOCKWISE_TIMELINE_INDICES),
        "timeline_indices": list(CLOCKWISE_TIMELINE_INDICES),
        "smooth_motion": SMOOTH_MOTION_SPEC,
        "target": {
            "board": "Seeed Studio reTerminal E1002",
            "mcu": "ESP32-S3",
            "display": "7.3-inch 800x480 Spectra 6 (ED2208)",
            "firmware_version": "2.1.0",
            "refresh_policy": "full_refresh_only_existing_waveform_discrete_anchors",
            "documented_typical_refresh_s": [15, 20],
            "hold_after_refresh_s": 60,
            "network": "offline",
            "camera_or_tracking": False,
        },
        "source": {
            "title": "Chart VIII: Attitudes of the Eyeball",
            "author": "Genevieve Stebbins",
            "work": "Delsarte System of Dramatic Expression",
            "publisher": "Edgar S. Werner (New York)",
            "year": 1886,
            "illustrator": "uncertain / undocumented in 1886 edition",
            "rights": "Public domain",
            "file": "artwork/delsarte-1886-eyeball-plate.jpg",
            "sha256": res.plate_sha256,
            "reconstruction_note": "Single giant stationary eyeball registered from Normo-normal (prior slide 13/17); isolated authentic 1886 iris/pupil with symmetrically reconstructed upper arc, clipped strictly inside fixed sclera at 9 exact anchor keyframes; smooth in-betweens generated procedurally for Nesso/browser/GIF while E1002 retains discrete 60 s anchor refreshes.",
        },
        "registration_audit": {
            "native_gray": inv_gray,
            "packed_4bpp_roundtrip": inv_packed,
            "stationary_eye_bbox_px": list(res.eye_bbox_px),
            "horizontal_rim_fill_ratio": round((res.eye_bbox_px[2] - res.eye_bbox_px[0] + 1) / W, 3),
        },
        "timeline_audit": timeline_audit,
        "pack": {
            "header": "firmware/ReTerminalE1002DelsarteLoop/delsarte_loop_pack.h",
            "artwork_frame_count": 9,
            "timeline_length": len(CLOCKWISE_TIMELINE_INDICES),
            "provenance_frame_index": 9,
            "compressed_bytes": pack_bytes,
            "sha256": pack_sha,
        },
        "deliverables": {
            "contact_sheet_3x3": "previews/delsarte-nine-gaze-3x3-sheet.png",
            "diff_audit_overlay": "previews/delsarte-diff-audit-800x480.png",
            "provenance_png": "previews/frames/provenance-800x480.png",
            "preview_gif_640x384": {"path": "previews/delsarte-peeking-loop-640x384.gif", "bytes": large_gif_b, **large_gif_audit},
            "email_signature_gif_280x168": {"path": "previews/delsarte-signature-280x168.gif", "bytes": sig_gif_b, **sig_gif_audit},
            "email_signature_png_280x168": {"path": "previews/delsarte-signature-280x168.png", "bytes": sig_png.stat().st_size},
            "layered_svg_master": {"path": "artwork/delsarte-peeking-master-reconstruction.svg", "status": "RECONSTRUCTED LAYERED MASTER"},
            "offline_viewer": "viewer/index.html",
        },
        "timeline": timeline_entries,
        "gaze_states": manifest_states,
    }
    (proj / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    iris_luma_e1002 = build_premultiplied_iris_luma(res.iris_patch_rgba)
    write_offline_viewer(
        proj / "viewer" / "index.html",
        manifest,
        decoded_imgs,
        prov_im,
        res.base_sclera_gray,
        iris_luma_e1002,
        res.sclera_poly_px,
        res.gaze_centers_px,
    )

    print(
        f"E1002 v2.1.0 PACK (unchanged discrete) = {pack_bytes} B, sha256={pack_sha[:16]}... | "
        f"Smooth GIF640={large_gif_b} B (40f/9a) | Smooth SigGIF280={sig_gif_b} B (40f/9a)"
    )


if __name__ == "__main__":
    main()
