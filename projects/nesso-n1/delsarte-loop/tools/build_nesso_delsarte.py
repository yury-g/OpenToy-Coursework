#!/usr/bin/env python3
"""Build all native 240x135 offline v2.2.0 smooth-gaze assets for Arduino Nesso N1.

Owner refinement (v2.2.0):
- Preserves EXACTLY ONE giant stationary 1886 eyeball rim-to-rim and EXACTLY NINE approved
  registered anchor keyframes (bit-identical hashes to v2.0.0/v2.1.0 at settled endpoints).
- Packs a compact layered representation (~195 KiB vs ~357 KiB in v2.1.0):
    1. One full 240x135 stationary base frame (outer eye + clean sclera).
    2. One 1-bit cropped sclera aperture mask (146x65 = 1,187 B).
    3. One premultiplied sharpened 1886 iris/pupil luma patch (74x74 = 5,476 B).
    4. Exact 9 approved anchor crops strictly inside the 146x65 sclera bbox (85,410 B).
    5. Provenance card (240x135 RGB565) disclosing original source, uncertain artist,
       registered reconstruction, and procedural smooth in-betweens.
- Enables fast dirty-rectangle continuous compositing on Nesso with ZERO outside-mask diffs.
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import io
import json
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

from delsarte_giant_eye_master import (
    CLOCKWISE_TIMELINE_INDICES,
    CLOCKWISE_TIMELINE_ROLES,
    NINE_GAZES,
    SMOOTH_MOTION_SPEC,
    build_premultiplied_iris_luma,
    composite_smooth_frame_gray,
    ease_in_out_cubic,
    render_diff_audit_overlay,
    render_target_nine_gaze,
    verify_clockwise_timeline,
    verify_nine_gaze_invariants,
    verify_smooth_sequence_invariants,
)

W = 240
H = 135
PAPER_RGB = (248, 248, 244)
INK_RGB = (18, 18, 22)
RED_RGB = (186, 38, 34)
BLUE_RGB = (34, 78, 168)


def rgb_to_565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def build_archival_lut() -> tuple[list[int], list[tuple[int, int, int]]]:
    lut565, lutrgb = [], []
    for v in range(256):
        t = v / 255.0
        r = int(round(INK_RGB[0] + (PAPER_RGB[0] - INK_RGB[0]) * t))
        g = int(round(INK_RGB[1] + (PAPER_RGB[1] - INK_RGB[1]) * t))
        b = int(round(INK_RGB[2] + (PAPER_RGB[2] - INK_RGB[2]) * t))
        lutrgb.append((r, g, b))
        lut565.append(rgb_to_565(r, g, b))
    return lut565, lutrgb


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


def gray_to_archival_rgb(gray: Image.Image, lutrgb: list[tuple[int, int, int]]) -> Image.Image:
    im = Image.new("RGB", gray.size)
    gp, op = gray.load(), im.load()
    gw, gh = gray.size
    for y in range(gh):
        for x in range(gw):
            op[x, y] = lutrgb[gp[x, y]]
    return im


def img_to_b64_png(im: Image.Image) -> str:
    bio = io.BytesIO()
    im.save(bio, format="PNG", optimize=True)
    return base64.b64encode(bio.getvalue()).decode("ascii")


def render_provenance_card_240x135(center_gray: Image.Image) -> Image.Image:
    im = Image.new("RGB", (W, H), PAPER_RGB)
    d = ImageDraw.Draw(im)
    d.rectangle([3, 3, W - 4, H - 4], outline=INK_RGB, width=1)
    d.rectangle([5, 5, W - 6, H - 6], outline=INK_RGB, width=1)

    f_kick = load_font(8, bold=True)
    f_title = load_font(12, bold=True)
    f_sub = load_font(9, bold=False)
    f_body = load_font(9, bold=False)
    f_bold = load_font(9, bold=True)

    d.text((10, 8), "PROVENANCE · SMOOTH GAZE (v2.2.0)", fill=RED_RGB, font=f_kick)
    d.text((10, 19), "Chart VIII: Attitudes of Eyeball", fill=INK_RGB, font=f_title)
    d.text((10, 33), "G. Stebbins, Delsarte System (1886)", fill=BLUE_RGB, font=f_sub)
    d.line([(10, 46), (W - 10, 46)], fill=INK_RGB, width=1)

    em = center_gray.crop((4, 22, 234, 113)).resize((36, 14), Image.Resampling.LANCZOS)
    ep, ip = em.load(), im.load()
    ex0, ey0 = W - 10 - 36, 8
    for yy in range(14):
        for xx in range(36):
            if ep[xx, yy] < 220:
                t = ep[xx, yy] / 255.0
                ip[ex0 + xx, ey0 + yy] = (
                    int(INK_RGB[0] + (PAPER_RGB[0] - INK_RGB[0]) * t),
                    int(INK_RGB[1] + (PAPER_RGB[1] - INK_RGB[1]) * t),
                    int(INK_RGB[2] + (PAPER_RGB[2] - INK_RGB[2]) * t),
                )

    d.text((10, 49), "Pub: Edgar S. Werner, NY · Public Domain", fill=INK_RGB, font=f_body)
    d.text((10, 60), "Artist: uncertain / undocumented (1886)", fill=INK_RGB, font=f_body)
    d.text((10, 71), "Recon: 9 anchors + procedural iris glide", fill=INK_RGB, font=f_body)
    d.line([(10, 84), (W - 10, 84)], fill=RED_RGB, width=1)
    d.text((10, 88), "Touch: 3x3 gaze   Knob: CW/CCW scrub", fill=INK_RGB, font=f_bold)
    d.text((10, 99), "4 s hold · smooth CW resume from live eye", fill=BLUE_RGB, font=f_body)

    d.rectangle([8, 116, W - 9, 128], fill=INK_RGB)
    d.text((28, 118), "PRESS KNOB / BtnB / TAP TO RETURN", fill=PAPER_RGB, font=f_kick)
    return im


def pack_mask_bits(sclera_mask: Image.Image, bbox: tuple[int, int, int, int]) -> bytes:
    x0, y0, x1, y1 = bbox
    bw, bh = x1 - x0, y1 - y0
    mp = sclera_mask.load()
    n_bytes = (bw * bh + 7) // 8
    buf = bytearray(n_bytes)
    bit_idx = 0
    for y in range(y0, y1):
        for x in range(x0, x1):
            if mp[x, y] > 0:
                buf[bit_idx >> 3] |= (1 << (bit_idx & 7))
            bit_idx += 1
    return bytes(buf)


def write_c_pack(
    out_path: Path,
    lut565: list[int],
    base_frame: bytes,
    bbox: tuple[int, int, int, int],
    mask_bits: bytes,
    iris_luma: Image.Image,
    gaze_centers_px: list[tuple[float, float]],
    anchor_crops: list[tuple[str, bytes]],
    prov_rgb565: list[int],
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
    for px in prov_rgb565:
        hasher.update(px.to_bytes(2, "little"))
    pack_sha = hasher.hexdigest()

    total_bytes = (
        len(lut565) * 2
        + len(base_frame)
        + len(mask_bits)
        + len(iris_bytes)
        + sum(len(b) for _, b in anchor_crops)
        + len(prov_rgb565) * 2
    )

    anchor_x16 = [int(round(gx * 16.0)) for gx, _ in gaze_centers_px]
    anchor_y16 = [int(round(gy * 16.0)) for _, gy in gaze_centers_px]

    lines = [
        "#pragma once",
        "// Generated by projects/nesso-n1/delsarte-loop/tools/build_nesso_delsarte.py (v2.2.0)",
        "// Compact layered smooth-motion pack: 1 stationary 240x135 base + 1-bit cropped sclera mask +",
        "//   1 authentic 1886 iris patch + exact 9 approved anchor crops + 1 provenance card.",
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
        f"static constexpr uint16_t NESSO_ART_W = {W};",
        f"static constexpr uint16_t NESSO_ART_H = {H};",
        f"static constexpr size_t NESSO_GRAY_FRAME_BYTES = {W * H};",
        "static constexpr uint8_t NESSO_GAZE_COUNT = 9;",
        f"static constexpr uint8_t NESSO_TIMELINE_LENGTH = {len(CLOCKWISE_TIMELINE_INDICES)};",
        "static constexpr uint8_t NESSO_TIMELINE[NESSO_TIMELINE_LENGTH] = {"
        + ", ".join(str(i) for i in CLOCKWISE_TIMELINE_INDICES)
        + "};",
        f"static constexpr uint16_t NESSO_SCLERA_X0 = {x0};",
        f"static constexpr uint16_t NESSO_SCLERA_Y0 = {y0};",
        f"static constexpr uint16_t NESSO_SCLERA_W = {bw};",
        f"static constexpr uint16_t NESSO_SCLERA_H = {bh};",
        f"static constexpr size_t NESSO_SCLERA_PIXELS = {bw * bh};",
        f"static constexpr size_t NESSO_SCLERA_MASK_BYTES = {len(mask_bits)};",
        f"static constexpr uint16_t NESSO_IRIS_W = {iw};",
        f"static constexpr uint16_t NESSO_IRIS_H = {ih};",
        f"static constexpr size_t NESSO_IRIS_BYTES = {len(iris_bytes)};",
        f"static constexpr uint32_t NESSO_PACK_TOTAL_BYTES = {total_bytes}U;",
        f'static const char NESSO_PACK_SHA256[] = "{pack_sha}";',
        "",
        "// Exact gaze iris centers in fixed-point 1/16 native pixels (matching 9 approved anchors)",
        "static constexpr int16_t NESSO_ANCHOR_X16[NESSO_GAZE_COUNT] = {"
        + ", ".join(str(v) for v in anchor_x16)
        + "};",
        "static constexpr int16_t NESSO_ANCHOR_Y16[NESSO_GAZE_COUNT] = {"
        + ", ".join(str(v) for v in anchor_y16)
        + "};",
        "",
        "static const char *const NESSO_GAZE_SLUGS[NESSO_GAZE_COUNT] = {",
    ]
    for i, (slug, _) in enumerate(anchor_crops):
        comma = "," if i + 1 < len(anchor_crops) else ""
        lines.append(f'    "{slug}"{comma}')
    lines.append("};")
    lines.append("")

    lines.append("static const uint16_t NESSO_ARCHIVAL_LUT[256] PROGMEM = {")
    for off in range(0, 256, 16):
        row = ",".join(f"0x{v:04X}" for v in lut565[off : off + 16])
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

    emit_byte_array("static const uint8_t NESSO_BASE_FRAME[NESSO_GRAY_FRAME_BYTES] PROGMEM", base_frame)
    emit_byte_array("static const uint8_t NESSO_SCLERA_MASK_BITS[NESSO_SCLERA_MASK_BYTES] PROGMEM", mask_bits)
    emit_byte_array("static const uint8_t NESSO_IRIS_LUMA[NESSO_IRIS_BYTES] PROGMEM", iris_bytes)

    lines.append("static const uint8_t NESSO_ANCHOR_CROPS[NESSO_GAZE_COUNT][NESSO_SCLERA_PIXELS] PROGMEM = {")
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

    lines.append(f"static const uint16_t NESSO_PROVENANCE_RGB565[{W * H}] PROGMEM = {{")
    for off in range(0, len(prov_rgb565), 16):
        chunk = prov_rgb565[off : off + 16]
        row = ",".join(f"0x{v:04X}" for v in chunk)
        comma = "," if off + 16 < len(prov_rgb565) else ""
        lines.append(f"    {row}{comma}")
    lines.append("};")
    lines.append("")

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines), encoding="utf-8")
    return total_bytes, pack_sha


def write_offline_simulator(
    out_path: Path,
    base_rgb: Image.Image,
    iris_luma: Image.Image,
    sclera_poly_px: list[tuple[float, float]],
    gaze_centers_px: list[tuple[float, float]],
    gaze_imgs: list[tuple[str, str, Image.Image]],
    prov_img: Image.Image,
) -> None:
    # Build archival transparent iris RGBA for crisp HTML5 canvas compositing
    iw, ih = iris_luma.size
    iris_rgba = Image.new("RGBA", (iw, ih), (0, 0, 0, 0))
    lp, rp = iris_luma.load(), iris_rgba.load()
    for y in range(ih):
        for x in range(iw):
            v = lp[x, y]
            if v < 252:
                rp[x, y] = (INK_RGB[0], INK_RGB[1], INK_RGB[2], min(255, 255 - v))

    bundle = {
        "baseUri": "data:image/png;base64," + img_to_b64_png(base_rgb),
        "irisUri": "data:image/png;base64," + img_to_b64_png(iris_rgba),
        "irisSize": [iw, ih],
        "scleraPoly": [[round(x, 2), round(y, 2)] for x, y in sclera_poly_px],
        "anchors": [[round(x, 2), round(y, 2)] for x, y in gaze_centers_px],
        "gaze": [
            {"slug": slug, "label": lbl, "uri": "data:image/png;base64," + img_to_b64_png(im)}
            for slug, lbl, im in gaze_imgs
        ],
        "timeline": list(CLOCKWISE_TIMELINE_INDICES),
        "roles": list(CLOCKWISE_TIMELINE_ROLES),
        "motion": SMOOTH_MOTION_SPEC,
        "provUri": "data:image/png;base64," + img_to_b64_png(prov_img),
    }

    html = f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8" />
<meta name="viewport" content="width=device-width,initial-scale=1" />
<title>Nesso N1 Delsarte Smooth-Gaze Giant Eye (v2.3.0) — Offline Simulator</title>
<style>
  body {{ margin:0; background:#141619; color:#ecebe6; font-family:-apple-system,system-ui,sans-serif; padding:20px; }}
  .wrap {{ max-width:780px; margin:0 auto; }}
  h1 {{ font-family:Georgia,serif; font-size:1.18rem; margin:0 0 6px; }}
  .sub {{ color:#9aa0a8; font-size:0.84rem; margin-bottom:16px; }}
  .device {{ display:flex; flex-wrap:wrap; gap:18px; align-items:center; background:#202328; border:1px solid #353a42; border-radius:14px; padding:18px; }}
  .screen-box {{ position:relative; width:480px; height:270px; border:3px solid #111; border-radius:6px; overflow:hidden; cursor:crosshair; user-select:none; touch-action:none; background:#f8f8f4; }}
  .screen-box canvas {{ width:100%; height:100%; display:block; image-rendering:pixelated; pointer-events:none; }}
  .grid-overlay {{ position:absolute; inset:0; display:grid; grid-template-columns:repeat(3,1fr); grid-template-rows:repeat(3,1fr); pointer-events:none; opacity:0; transition:opacity .15s; }}
  .grid-overlay.show {{ opacity:1; }}
  .grid-overlay div {{ border:1px dashed rgba(186,38,34,0.45); }}
  .controls {{ flex:1; min-width:210px; display:flex; flex-direction:column; gap:10px; }}
  .row {{ display:flex; gap:6px; flex-wrap:wrap; }}
  button {{ background:#2d323b; color:#ecebe6; border:1px solid #444b57; border-radius:6px; padding:6px 10px; cursor:pointer; font-size:0.82rem; }}
  button.accent {{ background:#224ea8; border-color:#4b78d6; }}
  .stat {{ font-family:ui-monospace,Menlo,monospace; font-size:0.78rem; color:#c8cdd6; background:#141619; padding:10px; border-radius:8px; border:1px solid #2e333b; white-space:pre-line; }}
</style>
</head>
<body>
<div class="wrap">
  <h1>Arduino Nesso N1 (240×135, Rotation 1) — Smooth-Gaze Simulator (v2.3.0)</h1>
  <div class="sub">100% offline simulator matching NessoDelsarteLogic.h v2.3.0: ONE giant stationary eyeball, exact 9 anchor keyframes on the 10-step clockwise timeline [4,1,2,5,8,7,6,3,0,1], 120 ms saccadic easeOutCubic manual retargeting, immediate knob takeover, and 480 ms calm easeInOutCubic autoplay.</div>
  <div class="device">
    <div class="screen-box" id="screen">
      <canvas id="cv" width="240" height="135"></canvas>
      <div class="grid-overlay" id="grid"><div></div><div></div><div></div><div></div><div></div><div></div><div></div><div></div><div></div></div>
    </div>
    <div class="controls">
      <div class="row">
        <button id="ccw4">Knob -4</button><button id="ccw1">Knob -1</button>
        <button id="cw1">Knob +1</button><button id="cw4">Knob +4</button>
      </div>
      <div class="row">
        <button class="accent" id="press">Knob Press (Provenance)</button>
        <button id="btnA">BtnA (+1 CW)</button><button id="btnB">BtnB (Prov)</button>
      </div>
      <div class="row">
        <button id="toggleGrid">Toggle 3×3 Grid Guide</button>
        <button id="hotplug">Toggle Knob Unplugged</button>
      </div>
      <div class="stat" id="stat"></div>
    </div>
  </div>
</div>
<script>
const B = {json.dumps(bundle)};
const TL = B.timeline, TL_LEN = TL.length;
const HOLD_MS = B.motion.manual_hold_ms;
const AUTO_STEP_MS = B.motion.auto_transition_ms + B.motion.auto_hold_ms;
const AUTO_DUR = B.motion.auto_transition_ms;
const MAN_DUR = 120;

const cv = document.getElementById("cv"), ctx = cv.getContext("2d");
const screen = document.getElementById("screen"), stat = document.getElementById("stat"), grid = document.getElementById("grid");

function loadImg(src) {{ const i = new Image(); i.src = src; return i; }}
const baseImg = loadImg(B.baseUri);
const irisImg = loadImg(B.irisUri);
const provImg = loadImg(B.provUri);
const anchorImgs = B.gaze.map(g => loadImg(g.uri));

let timelineIdx = 0; // step 0 -> Center (4)
let curX = B.anchors[4][0], curY = B.anchors[4][1];
let startX = curX, startY = curY, targetX = curX, targetY = curY;
let animStartMs = 0, animDurMs = 0, animActive = false, animCurve = "calm", settledAnchor = 4;
let provenance = false, touchDown = false, suppressUntilRelease = false, knobConnected = true;
let lastManualMs = -10000, lastAutoMs = performance.now(), lastTouch = null;

function wrap(i, n) {{ return ((i % n) + n) % n; }}
function easeInOutCubic(t) {{
  if (t <= 0) return 0; if (t >= 1) return 1;
  return t < 0.5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2;
}}
function easeOutCubic(t) {{
  if (t <= 0) return 0; if (t >= 1) return 1;
  const inv = 1 - t;
  return 1 - inv * inv * inv;
}}
function syncTimelineToGaze(curIdx, targetGaze) {{
  if (TL[curIdx] === targetGaze) return curIdx;
  const first = TL.indexOf(targetGaze);
  return first >= 0 ? first : 0;
}}
function updateMotion(now) {{
  if (!animActive || provenance) return;
  const elapsed = now - animStartMs;
  if (elapsed >= animDurMs || animDurMs <= 0) {{
    curX = targetX; curY = targetY;
    animActive = false;
    settledAnchor = TL[timelineIdx];
  }} else {{
    const s = elapsed / animDurMs;
    const u = animCurve === "saccade" ? easeOutCubic(s) : easeInOutCubic(s);
    curX = startX + (targetX - startX) * u;
    curY = startY + (targetY - startY) * u;
    settledAnchor = -1;
  }}
}}
function retarget(newTlIdx, now, durMs, curve) {{
  updateMotion(now);
  timelineIdx = wrap(newTlIdx, TL_LEN);
  const g = TL[timelineIdx];
  startX = curX; startY = curY;
  targetX = B.anchors[g][0]; targetY = B.anchors[g][1];
  const dist = Math.hypot(targetX - startX, targetY - startY);
  if (dist < 0.25 || durMs <= 0) {{
    curX = targetX; curY = targetY;
    animActive = false; settledAnchor = g;
  }} else {{
    animStartMs = now; animDurMs = durMs; animCurve = curve || "saccade";
    animActive = true; settledAnchor = -1;
  }}
}}
function mapTouch(ev) {{
  const r = screen.getBoundingClientRect();
  const x = Math.max(0, Math.min(239, Math.floor((ev.clientX - r.left) * 240 / r.width)));
  const y = Math.max(0, Math.min(134, Math.floor((ev.clientY - r.top) * 135 / r.height)));
  const col = Math.min(2, Math.floor(x * 3 / 240));
  const row = Math.min(2, Math.floor(y * 3 / 135));
  return {{ x, y, row, col, idx: row * 3 + col }};
}}
function scrub(delta) {{
  if (!knobConnected || provenance || delta === 0) return;
  const now = performance.now();
  if (touchDown) {{ touchDown = false; suppressUntilRelease = true; }}
  const next = wrap(timelineIdx + delta, TL_LEN);
  if (next !== timelineIdx || animActive) retarget(next, now, MAN_DUR, "saccade");
  lastManualMs = now; lastAutoMs = now;
}}
function toggleProv() {{
  const now = performance.now();
  provenance = !provenance;
  if (provenance && touchDown) {{ touchDown = false; suppressUntilRelease = true; }}
  if (!provenance) {{
    const g = TL[timelineIdx];
    curX = B.anchors[g][0]; curY = B.anchors[g][1];
    animActive = false; settledAnchor = g;
    lastManualMs = now; lastAutoMs = now;
  }}
}}
screen.onpointerdown = (ev) => {{
  screen.setPointerCapture(ev.pointerId);
  const now = performance.now();
  if (suppressUntilRelease) return;
  if (provenance) {{ toggleProv(); suppressUntilRelease = true; return; }}
  const isNew = !touchDown;
  touchDown = true;
  const t = mapTouch(ev); lastTouch = t;
  const nextTl = syncTimelineToGaze(timelineIdx, t.idx);
  if (nextTl !== timelineIdx || (isNew && animActive && animCurve === "calm")) {{
    retarget(nextTl, now, MAN_DUR, "saccade");
  }}
  lastManualMs = now; lastAutoMs = now;
}};
screen.onpointermove = (ev) => {{
  if (!touchDown || provenance || suppressUntilRelease) return;
  const now = performance.now();
  const t = mapTouch(ev); lastTouch = t;
  const nextTl = syncTimelineToGaze(timelineIdx, t.idx);
  if (nextTl !== timelineIdx) retarget(nextTl, now, MAN_DUR, "saccade");
  lastManualMs = now; lastAutoMs = now;
}};
screen.onpointerup = () => {{
  suppressUntilRelease = false;
  if (!touchDown) return;
  touchDown = false;
  lastManualMs = performance.now(); lastAutoMs = lastManualMs;
}};
document.getElementById("ccw4").onclick = () => scrub(-4);
document.getElementById("ccw1").onclick = () => scrub(-1);
document.getElementById("cw1").onclick = () => scrub(+1);
document.getElementById("cw4").onclick = () => scrub(+4);
document.getElementById("press").onclick = () => {{ if (knobConnected) toggleProv(); }};
document.getElementById("btnA").onclick = () => {{
  const now = performance.now();
  if (provenance) toggleProv();
  else {{
    if (touchDown) {{ touchDown = false; suppressUntilRelease = true; }}
    retarget(timelineIdx + 1, now, MAN_DUR, "saccade");
    lastManualMs = now; lastAutoMs = now;
  }}
}};
document.getElementById("btnB").onclick = toggleProv;
document.getElementById("toggleGrid").onclick = () => grid.classList.toggle("show");
document.getElementById("hotplug").onclick = () => {{ knobConnected = !knobConnected; }};

function drawFrame(now) {{
  if (!provenance && !touchDown && !animActive && (now - lastManualMs >= HOLD_MS) && (now - lastAutoMs >= AUTO_STEP_MS)) {{
    retarget(timelineIdx + 1, now, AUTO_DUR, "calm");
    lastAutoMs = now;
  }}
  updateMotion(now);
  ctx.clearRect(0, 0, 240, 135);
  if (provenance) {{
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
  const gIdx = TL[timelineIdx];
  const holdRem = touchDown ? HOLD_MS : Math.max(0, Math.round(HOLD_MS - (now - lastManualMs)));
  stat.textContent = [
    `mode: ${{provenance ? "PROVENANCE" : (touchDown ? "ACTIVE_TOUCH" : (animActive ? "SMOOTH_GLIDE" : "ANCHOR_HOLD"))}}`,
    `timeline_step: ${{timelineIdx + 1}}/${{TL_LEN}} (${{B.roles[timelineIdx]}})`,
    `target_anchor: ${{gIdx + 1}}/9 [${{Math.floor(gIdx/3)}},${{gIdx%3}}] ${{B.gaze[gIdx].label}}`,
    `pupil_xy: (${{curX.toFixed(1)}}, ${{curY.toFixed(1)}}) settled=${{settledAnchor >= 0}}`,
    `knob: ${{knobConnected ? "connected @ 0x3A" : "DISCONNECTED"}} | hold_rem_ms: ${{provenance ? "paused" : holdRem}}`
  ].join("\\n");
  requestAnimationFrame(drawFrame);
}}
requestAnimationFrame(drawFrame);
</script>
</body>
</html>
"""
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(html, encoding="utf-8")


def main() -> None:
    proj = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description="Build native 240x135 Nesso v2.2.0 smooth-gaze giant eye assets.")
    parser.add_argument("--plate", type=Path, default=proj / "artwork" / "delsarte-1886-eyeball-plate.jpg")
    parser.add_argument("--e1002-manifest", type=Path, default=None)
    args = parser.parse_args()

    timeline_audit = verify_clockwise_timeline(CLOCKWISE_TIMELINE_INDICES)
    res = render_target_nine_gaze(args.plate, W, H, rim_fill_x=0.97, max_fill_y=0.90)
    lut565, lutrgb = build_archival_lut()
    iris_luma = build_premultiplied_iris_luma(res.iris_patch_rgba)

    bbox = res.sclera_mask.getbbox()
    assert bbox is not None
    x0, y0, x1, y1 = bbox
    mask_bits = pack_mask_bits(res.sclera_mask, bbox)
    base_bytes = res.base_sclera_gray.tobytes()

    frames_dir = proj / "previews" / "frames"
    gaze_dir = proj / "previews" / "gaze"
    frames_dir.mkdir(parents=True, exist_ok=True)
    gaze_dir.mkdir(parents=True, exist_ok=True)
    for d in (frames_dir, gaze_dir):
        for old_png in d.glob("*.png"):
            old_png.unlink()

    gaze_full_bytes: list[bytes] = []
    anchor_crops: list[tuple[str, bytes]] = []
    gaze_imgs: list[tuple[str, str, Image.Image]] = []
    rgb_list: list[Image.Image] = []

    for g, gray in zip(NINE_GAZES, res.frames_gray):
        slug = f"gaze-{g['row']}{g['col']}-{g['direction']}"
        raw = gray.tobytes()
        assert len(raw) == W * H
        crop_raw = gray.crop(bbox).tobytes()
        # Verify exact full-frame reconstruction from base_bytes + crop_raw inside sclera_bbox
        rebuilt = res.base_sclera_gray.copy()
        rebuilt.paste(gray.crop(bbox), (x0, y0))
        assert rebuilt.tobytes() == raw, f"Anchor crop reconstruction mismatch for {slug}!"

        rgb = gray_to_archival_rgb(gray, lutrgb)
        rgb.save(gaze_dir / f"{slug}.png", format="PNG", optimize=True)
        gaze_full_bytes.append(raw)
        anchor_crops.append((slug, crop_raw))
        gaze_imgs.append((slug, g["label"], rgb))
        rgb_list.append(rgb)

    inv_anchors = verify_nine_gaze_invariants(gaze_full_bytes, W, H, res.sclera_mask, "nesso-9-anchors")
    print("NESSO ANCHOR INVARIANT CHECK:", inv_anchors)

    # Verify smooth intermediate frames along the entire 10-leg clockwise timeline!
    smooth_samples_gray: list[Image.Image] = []
    for step_i in range(len(CLOCKWISE_TIMELINE_INDICES)):
        a_idx = CLOCKWISE_TIMELINE_INDICES[step_i]
        b_idx = CLOCKWISE_TIMELINE_INDICES[(step_i + 1) % len(CLOCKWISE_TIMELINE_INDICES)]
        ax, ay = res.gaze_centers_px[a_idx]
        bx, by = res.gaze_centers_px[b_idx]
        for k in (1, 2, 3):
            u = ease_in_out_cubic(k / 4.0)
            gx = ax + (bx - ax) * u
            gy = ay + (by - ay) * u
            smooth_samples_gray.append(composite_smooth_frame_gray(res, iris_luma, gx, gy))

    inv_smooth = verify_smooth_sequence_invariants(
        smooth_samples_gray, res.frames_gray[4], res.sclera_mask, "nesso-30-smooth-inbetweens"
    )
    print("NESSO SMOOTH IN-BETWEEN CHECK:", inv_smooth)

    # Save native 240x135 motion strip preview (CENTER->TOP and TOP->TOP-RIGHT: 5 cols x 2 rows)
    strip_pad = 6
    strip = Image.new("RGB", (5 * W + 6 * strip_pad, 2 * H + 3 * strip_pad), (28, 30, 34))
    for row_i, (a_idx, b_idx) in enumerate([(4, 1), (1, 2)]):
        ax, ay = res.gaze_centers_px[a_idx]
        bx, by = res.gaze_centers_px[b_idx]
        for col_i, s in enumerate([0.0, 0.25, 0.50, 0.75, 1.0]):
            if s == 0.0:
                fg = res.frames_gray[a_idx]
            elif s == 1.0:
                fg = res.frames_gray[b_idx]
            else:
                u = ease_in_out_cubic(s)
                fg = composite_smooth_frame_gray(res, iris_luma, ax + (bx - ax) * u, ay + (by - ay) * u)
            strip.paste(
                gray_to_archival_rgb(fg, lutrgb),
                (strip_pad + col_i * (W + strip_pad), strip_pad + row_i * (H + strip_pad)),
            )
    strip.save(proj / "previews" / "nesso-smooth-motion-strip.png", format="PNG", optimize=True)

    prov_img = render_provenance_card_240x135(res.frames_gray[4])
    prov_img.save(frames_dir / "provenance-240x135.png", format="PNG", optimize=True)
    ppx = prov_img.load()
    prov_rgb565 = [rgb_to_565(*ppx[x, y]) for y in range(H) for x in range(W)]

    header_path = proj / "firmware" / "NessoDelsarteLoop" / "nesso_delsarte_pack.h"
    total_b, pack_sha = write_c_pack(
        header_path, lut565, base_bytes, bbox, mask_bits, iris_luma, res.gaze_centers_px, anchor_crops, prov_rgb565
    )

    pad = 8
    sheet = Image.new("RGB", (3 * W + 4 * pad, 3 * H + 4 * pad), (32, 34, 38))
    for i, im in enumerate(rgb_list):
        r, c = divmod(i, 3)
        sheet.paste(im, (pad + c * (W + pad), pad + r * (H + pad)))
    sheet.save(proj / "previews" / "nesso-gaze-3x3-sheet.png", format="PNG", optimize=True)

    audit_im = render_diff_audit_overlay(rgb_list, res.sclera_mask, res.sclera_poly_px, res.gaze_centers_px)
    audit_im.save(proj / "previews" / "nesso-diff-audit-240x135.png", format="PNG", optimize=True)

    src_meta = {
        "title": "Chart VIII: Attitudes of the Eyeball",
        "author": "Genevieve Stebbins",
        "work": "Delsarte System of Dramatic Expression",
        "publisher": "Edgar S. Werner (New York)",
        "year": 1886,
        "illustrator": "uncertain / undocumented in 1886 edition",
        "rights": "Public domain",
        "file": "artwork/delsarte-1886-eyeball-plate.jpg",
        "sha256": res.plate_sha256,
    }
    if args.e1002_manifest and args.e1002_manifest.is_file():
        m = json.loads(args.e1002_manifest.read_text(encoding="utf-8"))
        src_meta = m.get("source", src_meta)
        assert m.get("timeline_indices") == CLOCKWISE_TIMELINE_INDICES, "E1002 manifest timeline mismatch!"

    gaze_states = [
        {
            "index": g["index"],
            "row": g["row"],
            "col": g["col"],
            "id": g["id"],
            "slug": f"gaze-{g['row']}{g['col']}-{g['direction']}",
            "label": g["label"],
            "direction": g["direction"],
            "plane": g["plane"],
            "prior_17_slot": g["prior_17_slot"],
            "iris_center_240x135_px": [round(gx, 2), round(gy, 2)],
            "sha256_gray": hashlib.sha256(gaze_full_bytes[g["index"]]).hexdigest(),
        }
        for g, (gx, gy) in zip(NINE_GAZES, res.gaze_centers_px)
    ]
    timeline_entries = [
        {
            "step": step_i,
            "asset_index": asset_idx,
            "slug": gaze_states[asset_idx]["slug"],
            "label": gaze_states[asset_idx]["label"],
            "direction": gaze_states[asset_idx]["direction"],
            "row": gaze_states[asset_idx]["row"],
            "col": gaze_states[asset_idx]["col"],
            "role": CLOCKWISE_TIMELINE_ROLES[step_i],
            "transition_ms": SMOOTH_MOTION_SPEC["auto_transition_ms"],
            "hold_ms": SMOOTH_MOTION_SPEC["auto_hold_ms"],
        }
        for step_i, asset_idx in enumerate(CLOCKWISE_TIMELINE_INDICES)
    ]

    export = {
        "schema": "opentoy-delsarte-smooth-v2.2",
        "version": "2.2.0",
        "unique_gaze_count": 9,
        "timeline_length": len(CLOCKWISE_TIMELINE_INDICES),
        "timeline_indices": list(CLOCKWISE_TIMELINE_INDICES),
        "imported_from": "projects/reterminal-e1002/delsarte-loop/manifest.json",
        "source": src_meta,
        "target_canvas": {"width": W, "height": H, "rotation": 1},
        "layered_pack": {
            "sclera_bbox": list(bbox),
            "iris_size": list(iris_luma.size),
            "total_bytes": total_b,
            "sha256": pack_sha,
        },
        "smooth_motion": SMOOTH_MOTION_SPEC,
        "registration_audit": {
            **inv_anchors,
            "smooth_inbetweens": inv_smooth,
            "stationary_eye_bbox_px": list(res.eye_bbox_px),
            "horizontal_rim_fill_ratio": round((res.eye_bbox_px[2] - res.eye_bbox_px[0] + 1) / W, 3),
        },
        "timeline_audit": timeline_audit,
        "timeline": timeline_entries,
        "gaze_states": gaze_states,
    }
    (proj / "timeline-export.json").write_text(json.dumps(export, indent=2) + "\n", encoding="utf-8")
    base_rgb = gray_to_archival_rgb(res.base_sclera_gray, lutrgb)
    write_offline_simulator(
        proj / "simulator" / "index.html",
        base_rgb,
        iris_luma,
        res.sclera_poly_px,
        res.gaze_centers_px,
        gaze_imgs,
        prov_img,
    )

    print(
        f"NESSO v2.2.0 LAYERED PACK: base + mask + iris + 9 anchor crops + prov = {total_b} B "
        f"({total_b/1024:.1f} KiB), sha256={pack_sha[:16]}..."
    )


if __name__ == "__main__":
    main()
