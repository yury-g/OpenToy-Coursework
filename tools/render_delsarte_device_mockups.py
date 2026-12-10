#!/usr/bin/env python3
"""Generate manufacturer-proportioned device-framed screen previews and family
cards for the Delsarte Giant Eye ports across:
  - Seeed Studio reTerminal E1002 (176 x 120 mm front-on, top White-L/White-R/Green buttons)
  - Arduino Nesso N1 (48 x 24 mm black case, off-center 240x135 screen, front user button)
    + Modulino Knob ABX00107 (41 x 25.36 mm) at matching scale
  - Waveshare 1.85C BOX Rev 2 (Ø58 mm housing, Ø46.08 mm active 360x360 circle,
    clock-accurate rim landmarks per waveshare-185c-modulino-wiring.svg)

Every output is explicitly labeled as a dimension-based device mockup
compositing exact installed firmware framebuffers or exact archival smooth
iris compositor — never a camera photograph or live device video.
"""
from __future__ import annotations

import math
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]

E1002_DIR = ROOT / "projects/reterminal-e1002/delsarte-loop"
NESSO_DIR = ROOT / "projects/nesso-n1/delsarte-loop"
ROUND_DIR = ROOT / "projects/waveshare-1.85c/delsarte-loop"
WS7_DIR = ROOT / "projects/waveshare-7/delsarte-loop"
HUB_IMAGES = ROOT / "projects/delsarte-eye/images"

CLOCKWISE_INDICES = [4, 1, 2, 5, 8, 7, 6, 3, 0, 1]
FRAME_FILES = [
    "01-up-left.png",
    "02-up-center.png",
    "03-up-right.png",
    "04-left.png",
    "05-center.png",
    "06-right.png",
    "07-down-left.png",
    "08-down-center.png",
    "09-down-right.png",
]
GAZE_SHORT_LABELS = [
    "TOP-LEFT",
    "TOP",
    "TOP-RIGHT",
    "LEFT",
    "CENTER",
    "RIGHT",
    "BOTTOM-LEFT",
    "BOTTOM",
    "BOTTOM-RIGHT",
]


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    candidates = (
        [
            "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        ]
        if bold
        else [
            "/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        ]
    )
    for path in candidates:
        p = Path(path)
        if p.is_file():
            try:
                return ImageFont.truetype(str(p), size)
            except OSError:
                continue
    return ImageFont.load_default()


def text_size(draw: ImageDraw.ImageDraw, text: str, font: ImageFont.ImageFont) -> tuple[int, int]:
    bbox = draw.textbbox((0, 0), text, font=font)
    return bbox[2] - bbox[0], bbox[3] - bbox[1]


def draw_centered_text(
    draw: ImageDraw.ImageDraw,
    cx: int,
    cy: int,
    text: str,
    font: ImageFont.ImageFont,
    fill: tuple[int, int, int],
) -> None:
    w, h = text_size(draw, text, font)
    draw.text((cx - w // 2, cy - h // 2 - 1), text, font=font, fill=fill)


def draw_canvas_header_footer(
    img: Image.Image,
    title: str,
    subtitle: str,
    badge_text: str,
    badge_bg: tuple[int, int, int],
    badge_fg: tuple[int, int, int],
    footer_text: str,
) -> None:
    w, h = img.size
    draw = ImageDraw.Draw(img)
    f_title = load_font(23, bold=True)
    f_sub = load_font(14, bold=False)
    f_badge = load_font(13, bold=True)
    f_foot = load_font(13, bold=False)

    draw.rectangle((0, 0, w, 78), fill=(18, 22, 28))
    draw.line((0, 78, w, 78), fill=(46, 54, 66), width=1)
    draw.text((28, 14), title, font=f_title, fill=(242, 244, 247))
    draw.text((28, 46), subtitle, font=f_sub, fill=(168, 178, 192))

    bw, bh = text_size(draw, badge_text, f_badge)
    pill_w = bw + 24
    pill_h = bh + 12
    px = w - 28 - pill_w
    py = 22
    draw.rounded_rectangle((px, py, px + pill_w, py + pill_h), radius=pill_h // 2, fill=badge_bg)
    draw.text((px + 12, py + 5), badge_text, font=f_badge, fill=badge_fg)

    draw.rectangle((0, h - 38, w, h), fill=(18, 22, 28))
    draw.line((0, h - 38, w, h - 38), fill=(46, 54, 66), width=1)
    draw.text((28, h - 27), footer_text, font=f_foot, fill=(168, 178, 192))


# ---------------------------------------------------------------------------
# 1. Seeed Studio reTerminal E1002 (176 x 120 mm front-on @ 5.0 px/mm = 880 x 600)
#    Display: 800 x 480 px exact 1:1 native pixels (~160 x 96 mm active glass)
#    Top buttons (Seeed Hardware Overview front view):
#      [White-L GPIO4] [White-R GPIO5]  gap  [Green GPIO3] (right-of-center cluster)
# ---------------------------------------------------------------------------

def render_e1002_mockup(
    screen_img: Image.Image,
    mode_label: str,
    badge_text: str,
    footer_text: str,
    highlight_green_btn: bool = False,
    step_text: str | None = None,
) -> Image.Image:
    W, H = 1120, 820
    canvas = Image.new("RGB", (W, H), (24, 28, 36))
    draw = ImageDraw.Draw(canvas)

    draw_canvas_header_footer(
        canvas,
        "Seeed Studio reTerminal E1002 — Delsarte Giant Eye (v2.1.0)",
        f"7.3\" Spectra 6 E-Paper (800 × 480 px) · 176 × 120 mm front profile · {mode_label}",
        badge_text,
        (42, 74, 56),
        (194, 245, 212),
        footer_text,
    )

    # 176 x 120 mm at 5.0 px/mm -> 880 x 600 px chassis around exact 800 x 480 viewport
    body_w, body_h = 880, 600
    bx0 = (W - body_w) // 2
    by0 = 154
    bx1 = bx0 + body_w
    by1 = by0 + body_h

    # Shadow
    draw.rounded_rectangle((bx0 + 6, by0 + 10, bx1 + 6, by1 + 10), radius=12, fill=(12, 14, 19))

    # Verified top button grouping (per Seeed Hardware Overview front view):
    # Right of top-center: White-L (GPIO4 Pause), White-R (GPIO5 Step), gap, Green (GPIO3 Provenance)
    f_call = load_font(13, bold=True)
    f_sub = load_font(12, bold=False)
    buttons = [
        (bx0 + 474, 40, (232, 234, 237), "White-L · GPIO4 (Pause)", False, bx0 + 170, by0 - 44),
        (bx0 + 518, 40, (232, 234, 237), "White-R · GPIO5 (Step)", False, bx0 + 430, by0 - 52),
        (bx0 + 576, 42, (46, 158, 90), "Green · GPIO3 (Provenance)", highlight_green_btn, bx0 + 650, by0 - 44),
    ]
    for btn_x, btn_w, btn_col, label, active, label_x, label_y in buttons:
        draw.rounded_rectangle((btn_x, by0 - 7, btn_x + btn_w, by0 + 6), radius=4, fill=btn_col, outline=(85, 92, 102), width=2)
        cx = btn_x + btn_w // 2
        if active:
            draw.rounded_rectangle((btn_x - 5, by0 - 12, btn_x + btn_w + 5, by0 + 8), radius=6, outline=(92, 224, 140), width=2)
        line_col = (118, 226, 154) if active else (130, 142, 160)
        tx = label_x
        tw, _ = text_size(draw, label, f_call if active else f_sub)
        anchor_x = tx + tw // 2
        draw.line((cx, by0 - 7, cx, label_y + 18, anchor_x, label_y + 18), fill=line_col, width=2)
        draw.text((tx, label_y), label, font=f_call if active else f_sub, fill=(198, 248, 214) if active else (210, 218, 228))

    # Crisp light off-white rectangular housing (176 x 120 mm front silhouette)
    draw.rounded_rectangle((bx0, by0, bx1, by1), radius=10, fill=(238, 240, 242), outline=(172, 178, 186), width=2)
    draw.rounded_rectangle((bx0 + 4, by0 + 4, bx1 - 4, by1 - 4), radius=8, outline=(224, 227, 230), width=1)

    # Active 800 x 480 viewport (1:1 exact pixels, thin 40 px L/R bezel, ~35 px top, ~85 px blank chin)
    scr_w, scr_h = 800, 480
    sx0 = bx0 + 40
    sy0 = by0 + 35
    draw.rectangle((sx0 - 3, sy0 - 3, sx0 + scr_w + 3, sy0 + scr_h + 3), fill=(214, 218, 222), outline=(146, 152, 160), width=1)

    scr_rgb = screen_img.convert("RGB")
    if scr_rgb.size != (scr_w, scr_h):
        scr_rgb = scr_rgb.resize((scr_w, scr_h), Image.Resampling.LANCZOS)
    canvas.paste(scr_rgb, (sx0, sy0))

    # Clean bottom annotation below bezel (inside canvas background, not invented front-case branding)
    if step_text:
        draw_centered_text(draw, W // 2, by1 + 16, step_text, f_sub, (186, 198, 214))

    return canvas


# ---------------------------------------------------------------------------
# 2. Arduino Nesso N1 (48 x 24 mm front-on, black enclosure, off-center 240x135 LCD,
#    vertical front user button) + Modulino Knob ABX00107 (41 x 25.36 mm) at exact 10 px/mm
# ---------------------------------------------------------------------------

def render_nesso_mockup(
    screen_img: Image.Image,
    mode_label: str,
    badge_text: str,
    footer_text: str,
    knob_angle_deg: float = -90.0,
    highlight_press: bool = False,
    step_text: str | None = None,
) -> Image.Image:
    W, H = 1120, 560
    canvas = Image.new("RGB", (W, H), (22, 26, 34))
    draw = ImageDraw.Draw(canvas)

    draw_canvas_header_footer(
        canvas,
        "Arduino Nesso N1 + Modulino Knob — Delsarte Smooth-Gaze (v2.3.0)",
        f"Nesso N1 (48 × 24 mm black case, 240 × 135 TFT) + Modulino Knob (41 × 25.36 mm, 0x3A) · {mode_label}",
        badge_text,
        (36, 78, 86),
        (178, 240, 244),
        footer_text,
    )

    f_bold = load_font(14, bold=True)
    f_sub = load_font(13, bold=False)

    # Exact 10 px/mm shared physical scale:
    # Nesso N1 48 x 24 mm -> 480 x 240 px (4x R3 mm corners -> radius 30 px)
    nx0, ny0 = 56, 178
    nw, nh = 480, 240
    nx1, ny1 = nx0 + nw, ny0 + nh

    # Drop shadow + matte black rounded Nesso case (TPX00227 mechanical drawing p. 25)
    draw.rounded_rectangle((nx0 + 6, ny0 + 9, nx1 + 6, ny1 + 9), radius=30, fill=(10, 12, 16))
    draw.rounded_rectangle((nx0, ny0, nx1, ny1), radius=30, fill=(24, 27, 32), outline=(88, 96, 108), width=2)
    draw.rounded_rectangle((nx0 + 8, ny0 + 8, nx1 - 8, ny1 - 8), radius=24, outline=(52, 58, 68), width=1)

    # Front user button (KEY1 / BtnA) on left: 10 mm tall x 2.3 mm wide -> 100 x 22 px pill at x=7 mm (70 px)
    bx_c = nx0 + 70
    by_c = ny0 + nh // 2
    draw.rounded_rectangle((bx_c - 15, by_c - 54, bx_c + 15, by_c + 54), radius=14, fill=(14, 16, 20), outline=(66, 74, 84), width=1)
    draw.rounded_rectangle((bx_c - 10, by_c - 49, bx_c + 10, by_c + 49), radius=10, fill=(154, 212, 186), outline=(82, 134, 114), width=1)
    # Front button callout above left side
    draw.line((bx_c, by_c - 54, bx_c, ny0 - 26), fill=(150, 198, 182), width=2)
    draw.text((nx0 + 8, ny0 - 48), "Front Button KEY1 (BtnA · Gaze Step)", font=f_sub, fill=(198, 236, 218))

    # Top-edge Qwiic J3 port (matches TPX00227 p. 11 & p. 15 top UI photo)
    qx_c = nx0 + 354
    draw.rounded_rectangle((qx_c - 22, ny0 - 7, qx_c + 22, ny0 + 5), radius=3, fill=(238, 236, 228), outline=(136, 136, 128), width=1)
    draw.text((qx_c - 144, ny0 - 24), "Qwiic J3 (Top Edge)", font=f_sub, fill=(176, 214, 220))

    # Bottom-edge User Button KEY2 / BtnB callout (matches TPX00227 p. 11 & p. 15)
    k2_x = nx0 + 188
    draw.rounded_rectangle((k2_x - 20, ny1 - 4, k2_x + 20, ny1 + 5), radius=3, fill=(196, 204, 214), outline=(88, 96, 108), width=1)
    draw.line((k2_x, ny1 + 5, k2_x, ny1 + 26), fill=(140, 152, 168), width=2)
    draw.text((nx0 + 96, ny1 + 30), "Bottom Edge KEY2 (BtnB · Provenance)", font=f_sub, fill=(198, 208, 222))

    # Off-center 1.14" display cavity on right side of front face:
    # 29.28 x 16.5 mm -> 293 x 165 px glass bezel inset 6.39 mm (64 px) from right edge,
    # framing exact 240 x 135 native framebuffer pixels (1:1 zero scaling distortion!)
    glass_w, glass_h = 294, 166
    gx0 = nx1 - 64 - glass_w  # 122 px from left edge, leaving 70 px front button cleanly clear!
    gy0 = ny0 + (nh - glass_h) // 2
    draw.rounded_rectangle((gx0, gy0, gx0 + glass_w, gy0 + glass_h), radius=8, fill=(10, 12, 16), outline=(72, 80, 92), width=2)

    scr_w, scr_h = 240, 135
    sx0 = gx0 + (glass_w - scr_w) // 2
    sy0 = gy0 + (glass_h - scr_h) // 2
    scr_rgb = screen_img.convert("RGB")
    if scr_rgb.size != (scr_w, scr_h):
        scr_rgb = scr_rgb.resize((scr_w, scr_h), Image.Resampling.NEAREST)
    canvas.paste(scr_rgb, (sx0, sy0))

    # Subtle USB-C note below left end
    draw.text((nx0, ny1 + 58), "48 × 24 mm · Off-center 240×135 native LCD", font=f_sub, fill=(154, 166, 182))

    # Modulino Knob ABX00107 (41 x 25.36 mm at same 10 px/mm scale -> 410 x 254 px!)
    kx0, ky0 = 646, 171
    kw, kh = 410, 254
    kx1, ky1 = kx0 + kw, ky0 + kh

    # 4-wire Qwiic harness routing cleanly from Nesso top Qwiic J3 to Modulino J1 (left edge)
    draw.rounded_rectangle((kx0 - 10, ky0 + 107, kx0 + 4, ky0 + 147), radius=3, fill=(238, 236, 228), outline=(140, 140, 134))
    wire_colors = [(30, 32, 36), (210, 56, 56), (76, 134, 214), (228, 186, 52)]
    for wi, col in enumerate(wire_colors):
        wx0 = qx_c - 9 + wi * 6
        wy0 = ny0 - 7
        elbow_y = ny0 - 52 - wi * 5
        wx1 = kx0 - 44 - wi * 5
        wy1 = ky0 + 115 + wi * 6
        draw.line((wx0, wy0, wx0, elbow_y, wx1, elbow_y, wx1, wy1, kx0 - 10, wy1), fill=col, width=4)
    draw.text((kx0 - 104, ky0 + 178), "100 kHz I²C", font=f_sub, fill=(162, 176, 192))

    # Modulino PCB shadow & teal body
    draw.rounded_rectangle((kx0 + 5, ky0 + 8, kx1 + 5, ky1 + 8), radius=18, fill=(10, 12, 16))
    draw.rounded_rectangle((kx0, ky0, kx1, ky1), radius=18, fill=(0, 118, 124), outline=(74, 190, 194), width=2)

    for hx, hy in ((kx0 + 20, ky0 + 20), (kx1 - 20, ky0 + 20), (kx0 + 20, ky1 - 20), (kx1 - 20, ky1 - 20)):
        draw.ellipse((hx - 9, hy - 9, hx + 9, hy + 9), fill=(214, 184, 96))
        draw.ellipse((hx - 5, hy - 5, hx + 5, hy + 5), fill=(22, 26, 34))

    # Parallel empty J2 socket on right edge
    draw.rounded_rectangle((kx1 - 4, ky0 + 107, kx1 + 8, ky0 + 147), radius=3, fill=(238, 236, 228), outline=(140, 140, 134))

    # Encoder & knurled dial
    ecx, ecy = kx0 + kw // 2 + 6, ky0 + kh // 2
    draw.rounded_rectangle((ecx - 72, ecy - 70, ecx + 72, ecy + 70), radius=12, fill=(182, 188, 194), outline=(110, 116, 124), width=2)
    r_knob = 58
    draw.ellipse((ecx - r_knob - 6, ecy - r_knob - 6, ecx + r_knob + 6, ecy + r_knob + 6), fill=(32, 36, 42), outline=(104, 114, 126), width=2)
    draw.ellipse((ecx - r_knob, ecy - r_knob, ecx + r_knob, ecy + r_knob), fill=(52, 58, 68), outline=(150, 162, 176), width=2)
    draw.ellipse((ecx - 42, ecy - 42, ecx + 42, ecy + 42), fill=(40, 44, 52), outline=(92, 100, 112), width=1)

    rad = math.radians(knob_angle_deg)
    draw.line(
        (ecx + int(math.cos(rad) * 16), ecy + int(math.sin(rad) * 16), ecx + int(math.cos(rad) * 51), ecy + int(math.sin(rad) * 51)),
        fill=(246, 206, 98),
        width=5,
    )
    if highlight_press:
        draw.ellipse((ecx - 72, ecy - 72, ecx + 72, ecy + 72), outline=(120, 236, 184), width=3)

    draw.ellipse((kx0 + 42, ky0 + 28, kx0 + 52, ky0 + 38), fill=(72, 235, 116))
    draw.text((kx0 + 58, ky0 + 26), "PWR", font=load_font(12, bold=True), fill=(210, 245, 220))
    draw.text((kx0 + 42, ky1 - 26), "MODULINO KNOB (41 × 25.36 mm · 0x3A)", font=load_font(12, bold=True), fill=(224, 244, 244))

    draw.text((kx0 + 18, ky0 - 32), "Turn CW/CCW: Scrub 10-step loop", font=f_bold, fill=(235, 238, 244))
    press_lbl = "Press knob: Provenance modal (active)" if highlight_press else "Press knob: Toggle Provenance modal"
    draw.text((kx0 + 18, ky1 + 18), press_lbl, font=f_bold if highlight_press else f_sub, fill=(154, 238, 206) if highlight_press else (196, 204, 216))

    if step_text:
        sw, _ = text_size(draw, step_text, f_sub)
        draw.text((kx1 - sw, ky1 + 58), step_text, font=f_sub, fill=(196, 206, 218))

    return canvas


# ---------------------------------------------------------------------------
# 3. Waveshare 1.85C BOX Rev 2 (Ø58 mm chassis, Ø46.08 mm 360x360 round TFT)
#    Clock positions aligned strictly with waveshare-185c-modulino-wiring.svg:
#    USB-C = 6 o'clock (+90 deg), J6 I2C = +46 deg, RESET = +12 deg,
#    BOOT = -24 deg, J8 UART = +134 deg
# ---------------------------------------------------------------------------

def render_round_mockup(
    screen_img: Image.Image,
    mode_label: str,
    badge_text: str,
    footer_text: str,
    highlight_long_press: bool = False,
    step_text: str | None = None,
) -> Image.Image:
    W, H = 1160, 780
    canvas = Image.new("RGB", (W, H), (22, 25, 32))
    draw = ImageDraw.Draw(canvas)

    draw_canvas_header_footer(
        canvas,
        "Waveshare 1.85C BOX (Rev 2) — Delsarte Smooth-Gaze (v1.0.0)",
        f"Ø58 mm enclosure · Ø46.08 mm ST77916 Round Touch LCD (360 × 360 px) · {mode_label}",
        badge_text,
        (68, 56, 92),
        (224, 208, 252),
        footer_text,
    )

    f_bold = load_font(14, bold=True)
    f_sub = load_font(13, bold=False)

    cx, cy = W // 2, 396
    scr_d = 390
    scr_r = scr_d // 2
    outer_r = int(round(scr_r * (58.0 / 46.08)))  # 245 px -> bezel x = 335..825

    draw.ellipse((cx - outer_r + 8, cy - outer_r + 12, cx + outer_r + 8, cy + outer_r + 12), fill=(10, 12, 16))
    draw.ellipse((cx - outer_r, cy - outer_r, cx + outer_r, cy + outer_r), fill=(42, 46, 54), outline=(92, 98, 110), width=3)
    draw.ellipse((cx - scr_r - 12, cy - scr_r - 12, cx + scr_r + 12, cy + scr_r + 12), fill=(18, 20, 24), outline=(66, 72, 82), width=2)

    scr_rgb = screen_img.convert("RGB")
    if scr_rgb.size != (scr_d, scr_d):
        scr_rgb = scr_rgb.resize((scr_d, scr_d), Image.Resampling.LANCZOS)
    mask = Image.new("L", (scr_d, scr_d), 0)
    ImageDraw.Draw(mask).ellipse((0, 0, scr_d - 1, scr_d - 1), fill=255)
    canvas.paste(scr_rgb, (cx - scr_r, cy - scr_r), mask)

    draw.ellipse((cx - scr_r, cy - scr_r, cx + scr_r, cy + scr_r), outline=(88, 94, 106), width=2)
    if highlight_long_press:
        draw.ellipse((cx - scr_r - 5, cy - scr_r - 5, cx + scr_r + 5, cy + scr_r + 5), outline=(188, 148, 250), width=3)

    # Clock-matched landmarks per waveshare-185c-modulino-wiring.svg (USB-C at 6 o'clock = +90 deg)
    callouts = [
        (-24, (876, 224), "BOOT Button (display-side rim)", "Upper-right recovery button", (152, 166, 186), "right"),
        (12, (876, 366), "RESET Button (display-side rim)", "Right rim reset button", (152, 166, 186), "right"),
        (46, (876, 514), "J6 I²C Port (4-pin SH1.0)", "Optional Modulino Knob 0x3A (shared bus)", (126, 224, 186), "right"),
        (134, (32, 514), "J8 UART Port (Leave Empty)", "Speaker-side rim · never connect I²C knob", (236, 134, 134), "left"),
    ]
    for deg, (tx, ty), t_main, t_sub, accent, side in callouts:
        rad = math.radians(deg)
        px = cx + int(math.cos(rad) * (outer_r - 2))
        py = cy + int(math.sin(rad) * (outer_r - 2))
        ly = ty + 18
        lx = 312 if side == "left" else 858
        draw.ellipse((px - 4, py - 4, px + 4, py + 4), fill=accent)
        draw.line((px, py, lx, ly), fill=accent, width=2)
        if side == "left":
            mw, _ = text_size(draw, t_main, f_bold)
            sw, _ = text_size(draw, t_sub, f_sub)
            draw.text((302 - mw, ty), t_main, font=f_bold, fill=accent)
            draw.text((302 - sw, ty + 20), t_sub, font=f_sub, fill=(186, 194, 208))
        else:
            draw.text((tx, ty), t_main, font=f_bold, fill=accent)
            draw.text((tx, ty + 20), t_sub, font=f_sub, fill=(186, 194, 208))

    # USB-C port landmark directly at 6 o'clock (+90 deg)
    uy = cy + outer_r - 2
    draw.rounded_rectangle((cx - 16, uy - 2, cx + 16, uy + 7), radius=3, fill=(136, 146, 160), outline=(88, 96, 108))
    draw.line((cx, uy + 7, cx, uy + 24), fill=(152, 166, 186), width=2)
    draw_centered_text(draw, cx, uy + 36, "Type-C USB (6 o'clock)", f_bold, (176, 188, 206))

    bottom_note = (
        step_text
        if step_text
        else "CST816 Touch: Center disk (r<=58 px) + 8 compass sectors · Long-press 1.2 s: Provenance · Speaker amp OFF"
    )
    draw_centered_text(draw, cx, H - 56, bottom_note, f_sub, (206, 214, 226))
    return canvas


# ---------------------------------------------------------------------------
# 4. Waveshare ESP32-S3-Touch-LCD-7 SKU 27078 (192.96 x 110.76 mm cover glass,
#    4 x R7.89 corners, 154.88 x 86.72 mm lens VA: 19.04 mm L/R, 11.00 mm top,
#    13.04 mm bottom; rear PCB 106.01 x 65.65 mm on 4 x M3.00 standoffs)
# ---------------------------------------------------------------------------

def render_ws7_mockup(
    screen_img: Image.Image,
    mode_label: str,
    badge_text: str,
    footer_text: str,
    highlight_long_press: bool = False,
    step_text: str | None = None,
) -> Image.Image:
    W, H = 1120, 820
    canvas = Image.new("RGB", (W, H), (22, 26, 34))
    draw = ImageDraw.Draw(canvas)

    draw_canvas_header_footer(
        canvas,
        'Waveshare 7" Touch LCD — Delsarte Eye (v1.0.0)',
        f"ESP32-S3-Touch-LCD-7 (192.96 × 110.76 mm cover, 154.88 × 86.72 mm VA, 800 × 480 ST7262 + GT911) · {mode_label}",
        badge_text,
        (38, 72, 108),
        (200, 232, 255),
        footer_text,
    )

    f_sub = load_font(13, bold=False)

    # Exact 800 x 480 native pixels inside proportional 192.96 x 110.76 mm capacitive cover glass
    scr_w, scr_h = 800, 480
    inset_lr, inset_top, inset_bot = 98, 61, 72
    body_w = scr_w + inset_lr * 2        # 996 px (~192.96 mm)
    body_h = scr_h + inset_top + inset_bot  # 613 px (~110.76 mm)
    bx0 = (W - body_w) // 2
    by0 = 104
    bx1 = bx0 + body_w
    by1 = by0 + body_h

    # Drop shadow + thin rear metallic rim + black capacitive cover glass (4 x R7.89 corners)
    draw.rounded_rectangle((bx0 + 6, by0 + 10, bx1 + 6, by1 + 10), radius=42, fill=(10, 12, 16))
    draw.rounded_rectangle((bx0, by0, bx1, by1), radius=42, fill=(16, 18, 22), outline=(88, 96, 110), width=2)
    draw.rounded_rectangle((bx0 + 3, by0 + 3, bx1 - 3, by1 - 3), radius=39, outline=(38, 44, 52), width=1)

    # Exact 800 x 480 active viewport (1:1 native pixels, asymmetric 11.00 mm top / 13.04 mm bottom bezel)
    sx0 = bx0 + inset_lr
    sy0 = by0 + inset_top
    scr_rgb = screen_img.convert("RGB")
    if scr_rgb.size != (scr_w, scr_h):
        scr_rgb = scr_rgb.resize((scr_w, scr_h), Image.Resampling.LANCZOS)
    canvas.paste(scr_rgb, (sx0, sy0))

    if highlight_long_press:
        draw.rectangle((sx0 - 3, sy0 - 3, sx0 + scr_w + 2, sy0 + scr_h + 2), outline=(138, 206, 255), width=3)

    # Front-plane notes below cover glass (4 x M3.00 standoffs + 106.01 x 65.65 mm PCB sit behind glass)
    rear_note = (
        step_text
        if step_text
        else "GT911 Touch (0x5D): 3 × 3 retarget (120 ms saccade) · Long-press 1.2 s: Provenance · 4 s hold -> Autoplay"
    )
    draw_centered_text(draw, W // 2, by1 + 22, rear_note, f_sub, (206, 214, 226))
    draw_centered_text(
        draw,
        W // 2,
        by1 + 42,
        "Rear V1.2 PCB (106.01 × 65.65 mm, 4×M3 behind glass): CH422G, UART1 (CH343P), H2 (3V3/5V) + H1 HY2.0",
        f_sub,
        (154, 166, 182),
    )
    return canvas


# ---------------------------------------------------------------------------
# 5. Four-Device Family Hero (1440 x 780) & Root Gallery Card (960 x 540)
# ---------------------------------------------------------------------------

def draw_mini_devices(
    canvas: Image.Image,
    e_box: tuple[int, int, int, int],
    n_pos: tuple[int, int, float],
    r_pos: tuple[int, int, int],
    e_center: Image.Image,
    n_center: Image.Image,
    r_center: Image.Image,
) -> None:
    draw = ImageDraw.Draw(canvas)

    # Mini E1002 (176 x 120 ratio, thin bezels, top buttons White-L/White-R then Green right)
    ex0, ey0, ew, eh = e_box
    draw.rounded_rectangle((ex0, ey0, ex0 + ew, ey0 + eh), radius=7, fill=(238, 240, 242), outline=(172, 178, 186), width=2)
    draw.rounded_rectangle((ex0 + int(ew * 0.54), ey0 - 4, ex0 + int(ew * 0.585), ey0 + 3), radius=2, fill=(224, 226, 230))
    draw.rounded_rectangle((ex0 + int(ew * 0.595), ey0 - 4, ex0 + int(ew * 0.64), ey0 + 3), radius=2, fill=(224, 226, 230))
    draw.rounded_rectangle((ex0 + int(ew * 0.66), ey0 - 4, ex0 + int(ew * 0.708), ey0 + 3), radius=2, fill=(46, 158, 90))
    sw = int(round(ew * (160.0 / 176.0)))
    sh = int(round(eh * (96.0 / 120.0)))
    sx = ex0 + (ew - sw) // 2
    sy = ey0 + int(round(eh * (7.0 / 120.0)))
    canvas.paste(e_center.convert("RGB").resize((sw, sh), Image.Resampling.LANCZOS), (sx, sy))

    # Mini Nesso N1 (48 x 24 black case, front pill button on left, off-center LCD on right) + Modulino Knob
    nx0, ny0, scale = n_pos
    nw = int(round(48.0 * scale))
    nh = int(round(24.0 * scale))
    rad = int(round(3.0 * scale))
    draw.rounded_rectangle((nx0, ny0, nx0 + nw, ny0 + nh), radius=rad, fill=(24, 27, 32), outline=(88, 96, 108), width=2)
    bx = nx0 + int(round(7.0 * scale))
    by = ny0 + nh // 2
    bh_half = int(round(5.0 * scale))
    bw_half = max(3, int(round(1.15 * scale)))
    draw.rounded_rectangle((bx - bw_half, by - bh_half, bx + bw_half, by + bh_half), radius=bw_half, fill=(154, 212, 186))
    gw = int(round(29.28 * scale))
    gh = int(round(16.5 * scale))
    gx0 = nx0 + nw - int(round(6.39 * scale)) - gw
    gy0 = ny0 + (nh - gh) // 2
    draw.rounded_rectangle((gx0, gy0, gx0 + gw, gy0 + gh), radius=4, fill=(10, 12, 16))
    nsw = int(round(gw * 0.84))
    nsh = int(round(nsw * 135.0 / 240.0))
    canvas.paste(n_center.convert("RGB").resize((nsw, nsh), Image.Resampling.LANCZOS), (gx0 + (gw - nsw) // 2, gy0 + (gh - nsh) // 2))

    kw = int(round(41.0 * scale))
    kh = int(round(25.36 * scale))
    kx0 = nx0 + nw + int(round(4.5 * scale))
    ky0 = ny0 + (nh - kh) // 2
    q_x = nx0 + int(round(35.4 * scale))
    for wi, col in enumerate(((30, 32, 36), (210, 56, 56), (76, 134, 214), (228, 186, 52))):
        ox = q_x - 3 + wi * 2
        ey = ny0 - 10 - wi * 2
        draw.line((ox, ny0, ox, ey, kx0 - 8, ey, kx0 - 8, ky0 + kh // 2 - 3 + wi * 2, kx0, ky0 + kh // 2 - 3 + wi * 2), fill=col, width=2)
    draw.rounded_rectangle((kx0, ky0, kx0 + kw, ky0 + kh), radius=8, fill=(0, 118, 124), outline=(74, 190, 194), width=2)
    kr = max(12, int(round(kh * 0.28)))
    ecx, ecy = kx0 + kw // 2, ky0 + kh // 2
    draw.ellipse((ecx - kr, ecy - kr, ecx + kr, ecy + kr), fill=(52, 58, 68), outline=(150, 162, 176), width=2)
    draw.line((ecx, ecy, ecx + int(kr * 0.55), ecy - int(kr * 0.55)), fill=(246, 206, 98), width=3)

    # Mini Waveshare 1.85C BOX Rev 2 (Ø58 mm / Ø46.08 mm)
    rcx, rcy, r_scr = r_pos
    r_out = int(round(r_scr * (58.0 / 46.08)))
    draw.ellipse((rcx - r_out, rcy - r_out, rcx + r_out, rcy + r_out), fill=(42, 46, 54), outline=(92, 98, 110), width=3)
    draw.ellipse((rcx - r_scr - 4, rcy - r_scr - 4, rcx + r_scr + 4, rcy + r_scr + 4), fill=(18, 20, 24))
    r_thumb = r_center.convert("RGB").resize((2 * r_scr, 2 * r_scr), Image.Resampling.LANCZOS)
    rmask = Image.new("L", (2 * r_scr, 2 * r_scr), 0)
    ImageDraw.Draw(rmask).ellipse((0, 0, 2 * r_scr - 1, 2 * r_scr - 1), fill=255)
    canvas.paste(r_thumb, (rcx - r_scr, rcy - r_scr), rmask)
    draw.ellipse((rcx - r_scr, rcy - r_scr, rcx + r_scr, rcy + r_scr), outline=(88, 94, 106), width=2)


def draw_mini_ws7(canvas: Image.Image, box: tuple[int, int, int, int], ws7_center: Image.Image) -> None:
    draw = ImageDraw.Draw(canvas)
    wx0, wy0, ww, wh = box
    rad = max(8, int(round(ww * (7.89 / 192.96))))
    draw.rounded_rectangle((wx0, wy0, wx0 + ww, wy0 + wh), radius=rad, fill=(16, 18, 22), outline=(92, 98, 110), width=2)
    sw = int(round(ww * (154.88 / 192.96)))
    sh = int(round(wh * (86.72 / 110.76)))
    sx = wx0 + int(round(ww * (19.04 / 192.96)))
    sy = wy0 + int(round(wh * (11.00 / 110.76)))
    canvas.paste(ws7_center.convert("RGB").resize((sw, sh), Image.Resampling.LANCZOS), (sx, sy))


def render_family_hero(
    e1002_center: Image.Image,
    nesso_center: Image.Image,
    round_center: Image.Image,
    ws7_center: Image.Image,
) -> Image.Image:
    W, H = 1440, 820
    canvas = Image.new("RGB", (W, H), (20, 24, 32))
    draw = ImageDraw.Draw(canvas)

    draw_canvas_header_footer(
        canvas,
        "Delsarte Giant Eye — Four-Device OpenToy Family",
        "One shared 1886 Stebbins stationary eyeball across E1002 E-Paper, Nesso N1 + Knob, Waveshare 1.85C Round, and Waveshare 7\" LCD",
        "4 INSTALLED PORTS",
        (46, 82, 114),
        (206, 232, 252),
        "Manufacturer-proportioned device mockups with exact native framebuffers (E1002 v2.1.0, Nesso v2.3.0, 1.85C v1.0.0, 7\" v1.0.0) · Not photos.",
    )

    f_hdr = load_font(18, bold=True)
    f_sub = load_font(13, bold=False)

    # 2x2 balanced grid
    cards = [
        (28, 96, 706, 424, "1. reTerminal E1002 (v2.1.0)", "800×480 Spectra 6 E-Paper · 176×120 mm", "Top buttons: White-L/White-R/Green · 60 s hold"),
        (734, 96, 1412, 424, "2. Arduino Nesso N1 + Modulino Knob (v2.3.0)", "240×135 TFT (48×24 mm) + 0x3A Knob (41×25.36 mm)", "Front KEY1 + Touch + Knob scrub · 120 ms saccade"),
        (28, 444, 706, 772, "3. Waveshare 1.85C BOX Rev 2 (v1.0.0)", "360×360 Round QSPI LCD · Ø58 mm housing", "Circular touch + 1.2 s long-press · Optional J6 0x3A knob"),
        (734, 444, 1412, 772, "4. Waveshare 7\" Touch LCD (v1.0.0)", "800×480 ST7262 RGB LCD + GT911 · 192.96×110.76 mm", "3×3 capacitive touch + 1.2 s long-press · Optional H1/H2 3.3V knob"),
    ]
    for x0, y0, x1, y1, title, spec, ctrl in cards:
        draw.rounded_rectangle((x0, y0, x1, y1), radius=14, fill=(30, 35, 45), outline=(60, 68, 82), width=1)
        draw.text((x0 + 20, y0 + 14), title, font=f_hdr, fill=(242, 244, 248))
        draw.text((x0 + 20, y0 + 40), spec, font=f_sub, fill=(162, 198, 224))
        draw.text((x0 + 20, y1 - 30), ctrl, font=f_sub, fill=(184, 194, 208))

    draw_mini_devices(
        canvas,
        e_box=(206, 168, 322, 219),
        n_pos=(858, 226, 4.7),
        r_pos=(367, 608, 92),
        e_center=e1002_center,
        n_center=nesso_center,
        r_center=round_center,
    )
    draw_mini_ws7(canvas, (894, 514, 358, 211), ws7_center)
    return canvas


def render_root_card(
    e1002_center: Image.Image,
    nesso_center: Image.Image,
    round_center: Image.Image,
    ws7_center: Image.Image,
) -> Image.Image:
    W, H = 960, 540
    img = Image.new("RGB", (W, H), (22, 26, 34))
    draw = ImageDraw.Draw(img)
    draw.rectangle((0, 0, W, 62), fill=(18, 22, 28))
    draw.text((22, 12), "Delsarte Giant Eye · Four-Device Family", font=load_font(22, bold=True), fill=(242, 244, 248))
    draw.text((22, 38), "E1002 (v2.1.0) · Nesso N1 + Knob (v2.3.0) · Waveshare Round (v1.0.0) · Waveshare 7\" Touch LCD (v1.0.0)", font=load_font(13, bold=False), fill=(168, 182, 200))

    draw_mini_devices(
        img,
        e_box=(20, 152, 200, 136),
        n_pos=(242, 198, 2.25),
        r_pos=(556, 220, 68),
        e_center=e1002_center,
        n_center=nesso_center,
        r_center=round_center,
    )
    draw_mini_ws7(img, (664, 152, 276, 158), ws7_center)

    f_lbl = load_font(13, bold=True)
    draw.text((20, 342), "E1002 (800×480 E-Paper)", font=f_lbl, fill=(224, 232, 240))
    draw.text((242, 342), "Nesso N1 + Knob", font=f_lbl, fill=(224, 232, 240))
    draw.text((470, 342), "Waveshare 1.85C (360×360)", font=f_lbl, fill=(224, 232, 240))
    draw.text((688, 342), "Waveshare 7\" (800×480)", font=f_lbl, fill=(224, 232, 240))

    draw.rectangle((0, H - 36, W, H), fill=(18, 22, 28))
    draw.text((22, H - 25), "DEVICE MOCKUPS · Manufacturer-proportioned frames with exact framebuffers · Not hardware photos", font=load_font(12, bold=False), fill=(176, 186, 200))
    return img


# ---------------------------------------------------------------------------
# Animation helpers
# ---------------------------------------------------------------------------

def save_gif(frames: list[Image.Image], durations_ms: list[int], out_path: Path, resize_to: tuple[int, int]) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    resized = [f.resize(resize_to, Image.Resampling.LANCZOS) for f in frames]
    pal_frames = [rf.convert("P", palette=Image.Palette.ADAPTIVE, colors=128) for rf in resized]
    pal_frames[0].save(
        out_path,
        save_all=True,
        append_images=pal_frames[1:],
        duration=durations_ms,
        loop=0,
        optimize=True,
    )


def main() -> None:
    sys.path.insert(0, str(E1002_DIR / "tools"))
    sys.path.insert(0, str(NESSO_DIR / "tools"))
    sys.path.insert(0, str(ROUND_DIR / "tools"))
    sys.path.insert(0, str(WS7_DIR / "tools"))

    from delsarte_giant_eye_master import (
        build_premultiplied_iris_luma,
        composite_smooth_frame_gray,
        ease_in_out_cubic,
        render_target_nine_gaze,
    )
    from build_nesso_delsarte import build_archival_lut as build_nesso_lut, gray_to_archival_rgb as nesso_gray_to_rgb
    from build_round_delsarte import (
        apply_circular_preview_mask,
        build_archival_lut_be as build_round_lut,
        gray_to_archival_rgb as round_gray_to_rgb,
    )

    plate_path = E1002_DIR / "artwork/delsarte-1886-eyeball-plate.jpg"
    assert plate_path.is_file(), f"Missing plate: {plate_path}"

    # 1. E1002 previews
    e_frames = [Image.open(E1002_DIR / "previews/frames" / f).convert("RGB") for f in FRAME_FILES]
    e_center = e_frames[4]
    e_prov = Image.open(E1002_DIR / "previews/frames/provenance-800x480.png").convert("RGB")

    render_e1002_mockup(
        e_center,
        "Default Artwork View (Step 1/10 · Center)",
        "DEVICE MOCKUP · EXACT FRAMEBUFFER",
        "Dimension-based E1002 mockup (176×120 mm) · Exact installed 800×480 Spectra 6 framebuffer (v2.1.0) · Not a camera photograph.",
        highlight_green_btn=False,
    ).save(E1002_DIR / "previews/e1002-device-framed-center.png", optimize=True)

    render_e1002_mockup(
        e_prov,
        "Provenance Screen (Green GPIO3 Toggle)",
        "DEVICE MOCKUP · PROVENANCE MODAL",
        "Dimension-based E1002 mockup (176×120 mm) · Exact installed 800×480 provenance framebuffer (v2.1.0) · Not a camera photograph.",
        highlight_green_btn=True,
    ).save(E1002_DIR / "previews/e1002-device-framed-provenance.png", optimize=True)

    e_gif_frames, e_gif_durs = [], []
    for step_idx, asset_idx in enumerate(CLOCKWISE_INDICES):
        lbl = GAZE_SHORT_LABELS[asset_idx]
        e_gif_frames.append(
            render_e1002_mockup(
                e_frames[asset_idx],
                f"Accelerated Discrete E-Paper Simulation ({step_idx + 1}/10 · {lbl})",
                "ACCELERATED DISCRETE SIMULATION",
                "Simulated clockwise sequence · Real E1002 executes ~22.1 s ED2208 full refresh + 60 s deep-sleep hold per frame.",
                step_text=f"Step {step_idx + 1}/10 ({lbl}) · Real device holds 60 s",
            )
        )
        e_gif_durs.append(900 if step_idx == 0 else 650)
    save_gif(e_gif_frames, e_gif_durs, E1002_DIR / "previews/e1002-device-framed-discrete.gif", (760, 556))

    # 2. Nesso N1 + Modulino Knob previews
    n_res = render_target_nine_gaze(plate_path, 240, 135, rim_fill_x=0.97, max_fill_y=0.90)
    _, n_lut_rgb = build_nesso_lut()
    n_iris_luma = build_premultiplied_iris_luma(n_res.iris_patch_rgba)
    n_anchor_rgbs = [nesso_gray_to_rgb(im, n_lut_rgb) for im in n_res.frames_gray]
    n_center = Image.open(NESSO_DIR / "previews/gaze/gaze-11-center.png").convert("RGB")
    n_prov = Image.open(NESSO_DIR / "previews/frames/provenance-240x135.png").convert("RGB")

    render_nesso_mockup(
        n_center,
        "Default Artwork View (Step 0/9 · Center)",
        "DEVICE MOCKUP · EXACT FRAMEBUFFER",
        "Dimension-based Nesso N1 (48×24 mm) + Modulino Knob (41×25.36 mm) mockup · Exact 240×135 RGB565 LUT output (v2.3.0) · Not a photo.",
        knob_angle_deg=-90.0,
    ).save(NESSO_DIR / "previews/nesso-device-framed-center.png", optimize=True)

    render_nesso_mockup(
        n_prov,
        "Provenance Modal (Knob Press / KEY2 BtnB)",
        "DEVICE MOCKUP · PROVENANCE MODAL",
        "Dimension-based Nesso N1 (48×24 mm) + Modulino Knob (41×25.36 mm) mockup · Exact 240×135 provenance card (v2.3.0) · Not a photo.",
        knob_angle_deg=-90.0,
        highlight_press=True,
    ).save(NESSO_DIR / "previews/nesso-device-framed-provenance.png", optimize=True)

    n_gif_frames, n_gif_durs = [], []
    sub_steps = [0.0, 0.34, 0.68, 1.0]
    for leg_idx, a_idx in enumerate(CLOCKWISE_INDICES):
        b_idx = CLOCKWISE_INDICES[(leg_idx + 1) % len(CLOCKWISE_INDICES)]
        ax, ay = n_res.gaze_centers_px[a_idx]
        bx, by = n_res.gaze_centers_px[b_idx]
        for s_i, t in enumerate(sub_steps):
            if s_i == len(sub_steps) - 1:
                continue
            if t == 0.0:
                scr_rgb = n_anchor_rgbs[a_idx]
            else:
                u = ease_in_out_cubic(t)
                scr_rgb = nesso_gray_to_rgb(
                    composite_smooth_frame_gray(n_res, n_iris_luma, ax + (bx - ax) * u, ay + (by - ay) * u),
                    n_lut_rgb,
                )
            n_gif_frames.append(
                render_nesso_mockup(
                    scr_rgb,
                    f"Simulated Smooth Motion ({leg_idx + 1}/10 · {GAZE_SHORT_LABELS[a_idx]})",
                    "SIMULATED SMOOTH MOTION",
                    "Simulated smooth motion using exact archival compositor (120 ms saccade / 480 ms idle glide) · Not a video.",
                    knob_angle_deg=-90.0 + (leg_idx + t) * 36.0,
                    step_text=f"Step {leg_idx + 1}/10 · 146×65 dirty-rect",
                )
            )
            n_gif_durs.append(480 if t == 0.0 else 90)
    save_gif(n_gif_frames, n_gif_durs, NESSO_DIR / "previews/nesso-device-framed-smooth.gif", (760, 380))

    # 3. Waveshare 1.85C BOX Rev 2 previews
    r_res = render_target_nine_gaze(plate_path, 360, 360, rim_fill_x=0.94, max_fill_y=0.90)
    _, r_lut_rgb = build_round_lut()
    r_iris_luma = build_premultiplied_iris_luma(r_res.iris_patch_rgba)
    r_anchor_rgbs = [apply_circular_preview_mask(round_gray_to_rgb(im, r_lut_rgb)) for im in r_res.frames_gray]
    r_center = r_anchor_rgbs[4]
    r_prov = Image.open(ROUND_DIR / "previews/round-provenance-360x360.png").convert("RGB")

    render_round_mockup(
        r_center,
        "Default Artwork View (Step 0/9 · Center)",
        "DEVICE MOCKUP · EXACT FRAMEBUFFER",
        "Dimension-based Waveshare 1.85C BOX Rev 2 mockup (Ø58 mm / Ø46.08 mm) · Exact 360×360 circular framebuffer (v1.0.0) · Not a photo.",
    ).save(ROUND_DIR / "previews/round-device-framed-center.png", optimize=True)

    render_round_mockup(
        r_prov,
        "Provenance Modal (1.2 s Long-Press / Knob Press)",
        "DEVICE MOCKUP · PROVENANCE MODAL",
        "Dimension-based Waveshare 1.85C BOX Rev 2 mockup (Ø58 mm / Ø46.08 mm) · Exact 360×360 provenance card (v1.0.0) · Not a photo.",
        highlight_long_press=True,
    ).save(ROUND_DIR / "previews/round-device-framed-provenance.png", optimize=True)

    r_gif_frames, r_gif_durs = [], []
    for leg_idx, a_idx in enumerate(CLOCKWISE_INDICES):
        b_idx = CLOCKWISE_INDICES[(leg_idx + 1) % len(CLOCKWISE_INDICES)]
        ax, ay = r_res.gaze_centers_px[a_idx]
        bx, by = r_res.gaze_centers_px[b_idx]
        for s_i, t in enumerate(sub_steps):
            if s_i == len(sub_steps) - 1:
                continue
            if t == 0.0:
                scr_rgb = r_anchor_rgbs[a_idx]
            else:
                u = ease_in_out_cubic(t)
                scr_rgb = apply_circular_preview_mask(
                    round_gray_to_rgb(
                        composite_smooth_frame_gray(r_res, r_iris_luma, ax + (bx - ax) * u, ay + (by - ay) * u),
                        r_lut_rgb,
                    )
                )
            lbl = GAZE_SHORT_LABELS[a_idx]
            r_gif_frames.append(
                render_round_mockup(
                    scr_rgb,
                    f"Simulated Smooth Motion ({leg_idx + 1}/10 · {lbl})",
                    "SIMULATED SMOOTH MOTION",
                    "Simulated smooth motion using exact 360×360 compositor (120 ms saccade / 480 ms idle glide) · Not a video.",
                    step_text=f"Step {leg_idx + 1}/10 ({lbl}) · 2 ST77916 QSPI DMA strips",
                )
            )
            r_gif_durs.append(480 if t == 0.0 else 90)
    save_gif(r_gif_frames, r_gif_durs, ROUND_DIR / "previews/round-device-framed-smooth.gif", (660, 444))

    # 4. Waveshare 7" Touch LCD previews (Toronto 2174x3158 leaf 162 -> exact 800x480 archival LUT compositor)
    from build_ws7_delsarte import render_ws7_toronto_nine_gaze

    toronto_crop = WS7_DIR / "artwork/delsarte-1886-toronto-chart-viii-normo.png"
    ws7_res = render_ws7_toronto_nine_gaze(toronto_crop, plate_path, 800, 480, rim_fill_x=0.96, max_fill_y=0.90)
    ws7_iris_luma = build_premultiplied_iris_luma(ws7_res.iris_patch_rgba)
    ws7_anchor_rgbs = [Image.open(WS7_DIR / "previews/frames" / f).convert("RGB") for f in FRAME_FILES]
    ws7_center = ws7_anchor_rgbs[4]
    ws7_prov = Image.open(WS7_DIR / "previews/ws7-provenance-800x480.png").convert("RGB")

    render_ws7_mockup(
        ws7_center,
        "Default Artwork View (Step 0/9 · Center)",
        "DEVICE MOCKUP · EXACT FRAMEBUFFER",
        'Dimension-based Touch SKU 27078 mockup (192.96×110.76 mm) · Exact 800×480 RGB565 LUT output (v1.0.0) · Not a photo.',
    ).save(WS7_DIR / "previews/ws7-device-framed-center.png", optimize=True)

    render_ws7_mockup(
        ws7_prov,
        "Provenance Modal (1.2 s Long-Press / Knob Press)",
        "DEVICE MOCKUP · PROVENANCE MODAL",
        'Dimension-based Touch SKU 27078 mockup (192.96×110.76 mm) · Exact 800×480 provenance card (v1.0.0) · Not a photo.',
        highlight_long_press=True,
    ).save(WS7_DIR / "previews/ws7-device-framed-provenance.png", optimize=True)

    ws7_gif_frames, ws7_gif_durs = [], []
    for leg_idx, a_idx in enumerate(CLOCKWISE_INDICES):
        b_idx = CLOCKWISE_INDICES[(leg_idx + 1) % len(CLOCKWISE_INDICES)]
        ax, ay = ws7_res.gaze_centers_px[a_idx]
        bx, by = ws7_res.gaze_centers_px[b_idx]
        for s_i, t in enumerate([0.0, 0.34, 0.68, 1.0]):
            if s_i == 3:
                continue
            if t == 0.0:
                scr_rgb = ws7_anchor_rgbs[a_idx]
            else:
                u = ease_in_out_cubic(t)
                scr_rgb = nesso_gray_to_rgb(
                    composite_smooth_frame_gray(ws7_res, ws7_iris_luma, ax + (bx - ax) * u, ay + (by - ay) * u),
                    n_lut_rgb,
                )
            lbl = GAZE_SHORT_LABELS[a_idx]
            ws7_gif_frames.append(
                render_ws7_mockup(
                    scr_rgb,
                    f"Simulated Smooth Motion ({leg_idx + 1}/10 · {lbl})",
                    "SIMULATED SMOOTH MOTION",
                    "Simulated smooth motion using exact 800×480 archival compositor (120 ms saccade / 480 ms idle glide) · Not a video.",
                    step_text=f"Step {leg_idx + 1}/10 ({lbl}) · 482×210 sclera PSRAM blit",
                )
            )
            ws7_gif_durs.append(480 if t == 0.0 else 90)
    save_gif(ws7_gif_frames, ws7_gif_durs, WS7_DIR / "previews/ws7-device-framed-smooth.gif", (760, 556))

    # 5. Four-Device Family Hero & Root Gallery Card
    HUB_IMAGES.mkdir(parents=True, exist_ok=True)
    render_family_hero(e_center, n_center, r_center, ws7_center).save(HUB_IMAGES / "delsarte-eye-devices-family.png", optimize=True)
    render_root_card(e_center, n_center, r_center, ws7_center).save(HUB_IMAGES / "delsarte-eye-card.png", optimize=True)
    print("Regenerated all manufacturer-proportioned 4-device mockups cleanly.")


if __name__ == "__main__":
    main()
