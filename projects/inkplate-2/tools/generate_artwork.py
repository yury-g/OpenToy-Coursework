#!/usr/bin/env python3
"""Generate the original 212x104 coastal lighthouse landscape artwork for Inkplate 2.

Produces a clean RGB PNG (212x104) with continuous grayscale tonal values for
black-and-white dithering plus pure red (#FF0000) pixels reserved for small red
accents (rising sun, lighthouse lantern, water glint, and caption separator dot)
and crisp non-dithered caption text ("OpenToy · Inkplate 2") in a footer band.
"""
from __future__ import annotations

import argparse
import math
from pathlib import Path
from PIL import Image, ImageDraw

WIDTH = 212
HEIGHT = 104
ART_H = 92  # y = 0..91 illustration, y = 92 hairline rule, y = 93..103 caption band

# Compact, razor-sharp 5x7 bitmap glyphs (each row is 5 bits wide, MSB on left)
FONT_5X7: dict[str, list[str]] = {
    "O": ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    "p": ["00000", "00000", "11110", "10001", "11110", "10000", "10000"],
    "e": ["00000", "00000", "01110", "10001", "11111", "10000", "01110"],
    "n": ["00000", "00000", "11110", "10001", "10001", "10001", "10001"],
    "T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    "o": ["00000", "00000", "01110", "10001", "10001", "10001", "01110"],
    "y": ["00000", "00000", "10001", "10001", "01111", "00001", "01110"],
    "I": ["01110", "00100", "00100", "00100", "00100", "00100", "01110"],
    "k": ["10000", "10000", "10010", "10100", "11000", "10100", "10010"],
    "l": ["01100", "00100", "00100", "00100", "00100", "00100", "01110"],
    "a": ["00000", "00000", "01110", "00001", "01111", "10001", "01111"],
    "t": ["00100", "00100", "11110", "00100", "00100", "00101", "00010"],
    "2": ["01110", "10001", "00001", "00110", "01000", "10000", "11111"],
    "·": ["00000", "00000", "00110", "00110", "00000", "00000", "00000"],
    " ": ["000", "000", "000", "000", "000", "000", "000"],
}


def clamp(v: float, lo: float = 0.0, hi: float = 255.0) -> int:
    return int(max(lo, min(hi, round(v))))


def smoothstep(edge0: float, edge1: float, x: float) -> float:
    if edge0 == edge1:
        return 0.0
    t = max(0.0, min(1.0, (x - edge0) / (edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)


def ridge_far(x: float) -> float:
    """Distant misty mountain silhouette (horizon around y=56)."""
    return (
        53.0
        - 10.0 * math.exp(-((x - 95.0) / 28.0) ** 2)
        - 15.0 * math.exp(-((x - 134.0) / 22.0) ** 2)
        - 12.0 * math.exp(-((x - 178.0) / 24.0) ** 2)
        - 6.0 * math.exp(-((x - 205.0) / 18.0) ** 2)
        - 1.6 * math.sin(x * 0.17)
        - 0.8 * math.cos(x * 0.37)
    )


def ridge_mid(x: float) -> float:
    """Closer sculpted mountain range on right/center."""
    base = (
        60.0
        - 14.0 * math.exp(-((x - 108.0) / 21.0) ** 2)
        - 22.0 * math.exp(-((x - 183.0) / 26.0) ** 2)
        - 9.0 * math.exp(-((x - 150.0) / 14.0) ** 2)
        - 1.8 * math.sin(x * 0.14 + 0.7)
        - 0.9 * math.sin(x * 0.31)
    )
    return base


def headland_top(x: float) -> float:
    """Rocky promontory on the left supporting the lighthouse."""
    if x > 86:
        return 999.0
    # Flat-ish bluff plateau near x=36 for the lighthouse, dropping into the bay around x=78
    slope = smoothstep(54.0, 82.0, x)
    plateau = 50.5 + 3.0 * math.sin(x * 0.08) + 1.4 * math.cos(x * 0.27)
    # Level pad under lighthouse at x=31..43
    pad_w = math.exp(-((x - 37.0) / 8.0) ** 2)
    plateau = plateau * (1.0 - pad_w) + 51.0 * pad_w
    return plateau + slope * 21.0


def cloud_density(x: float, y: float) -> float:
    """Soft volumetric cumulus cloud shapes in the upper sky."""
    puffs = [
        (78, 17, 19, 6.5),
        (94, 15, 16, 6.0),
        (108, 18, 14, 5.0),
        (65, 20, 13, 4.5),
        (178, 13, 18, 5.5),
        (194, 15, 16, 5.0),
        (164, 16, 12, 4.0),
        (18, 12, 16, 5.0),
        (33, 14, 13, 4.2),
    ]
    d = 0.0
    for cx, cy, rx, ry in puffs:
        val = 1.0 - (((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2)
        if val > 0.0:
            d = max(d, val)
    return d


def draw_pine(draw: ImageDraw.ImageDraw, cx: int, base_y: int, h: int, tone: int) -> None:
    """Draw a tiny crisp coastal pine tree silhouette."""
    col = (tone, tone, tone)
    # Trunk
    draw.line([(cx, base_y), (cx, base_y - 2)], fill=col)
    # 3 layered triangular boughs
    tiers = 3
    for i in range(tiers):
        ty = base_y - 2 - int(i * (h - 2) / tiers)
        top_y = ty - max(3, int(h / tiers) + 1)
        half_w = max(1, int((tiers - i) * (h * 0.19)))
        draw.polygon([(cx, top_y), (cx - half_w, ty), (cx + half_w, ty)], fill=col)


def draw_caption(img: Image.Image) -> None:
    """Render a crisp 1px rule and 'OpenToy · Inkplate 2' caption in the footer."""
    px = img.load()
    # Hairline rule at y = ART_H (92)
    for x in range(WIDTH):
        px[x, ART_H] = (0, 0, 0)
    # Pure white paper footer band y = 93..103
    for y in range(ART_H + 1, HEIGHT):
        for x in range(WIDTH):
            px[x, y] = (255, 255, 255)

    text = "OpenToy · Inkplate 2"
    # Measure width with 1px letter spacing
    char_widths = [len(FONT_5X7[ch][0]) for ch in text]
    total_w = sum(char_widths) + (len(text) - 1)
    start_x = (WIDTH - total_w) // 2
    start_y = ART_H + 3  # y = 95..101 (centered inside 93..103)

    cur_x = start_x
    for ch in text:
        glyph = FONT_5X7[ch]
        color = (255, 0, 0) if ch == "·" else (0, 0, 0)
        for gy, row in enumerate(glyph):
            for gx, bit in enumerate(row):
                if bit == "1":
                    px[cur_x + gx, start_y + gy] = color
        cur_x += len(glyph[0]) + 1


def generate_artwork() -> Image.Image:
    img = Image.new("RGB", (WIDTH, HEIGHT), (255, 255, 255))
    px = img.load()

    sun_x, sun_y, sun_r = 152.0, 34.0, 10.2
    horizon_y = 58.0

    # 1. Sky + volumetric clouds + subtle lighthouse beam
    for y in range(ART_H):
        for x in range(WIDTH):
            if y <= horizon_y:
                # Atmospheric sky gradient: darker slate top-left, luminous glow near rising sun
                vert = y / horizon_y
                dist_sun = math.hypot((x - sun_x) * 0.85, (y - sun_y) * 1.15)
                sun_glow = 62.0 * math.exp(-((dist_sun / 48.0) ** 2))
                base_sky = 122.0 + 96.0 * (vert ** 0.85) + 18.0 * (x / WIDTH) + sun_glow
                # Gentle bright halo behind lighthouse silhouette so tower and pines read crisply
                lh_dist = math.hypot((x - 37.0) * 0.8, (y - 34.0) * 0.9)
                base_sky += 24.0 * math.exp(-((lh_dist / 22.0) ** 2))

                # Subtle lighthouse beacon beam fanning right-upward from (37, 23)
                dx_b = x - 39.0
                dy_b = y - 23.0
                if dx_b > 0:
                    ang = math.atan2(dy_b, dx_b)
                    # Gentle upward-right beam centered at -0.14 rad
                    beam_ang = math.exp(-((ang + 0.14) / 0.14) ** 2)
                    beam_len = math.exp(-dx_b / 68.0) * smoothstep(2.0, 10.0, dx_b)
                    base_sky += 52.0 * beam_ang * beam_len

                # Soft clouds with lit top edges and shaded bases
                cd = cloud_density(x, y)
                if cd > 0.0:
                    # Estimate vertical shade inside cloud
                    cd_up = cloud_density(x, y - 2.0)
                    lit = 1.0 if cd_up < cd else 0.4
                    cloud_lum = 165.0 + 85.0 * lit * min(1.0, cd * 1.6)
                    alpha = min(1.0, cd * 2.2)
                    base_sky = base_sky * (1.0 - alpha) + cloud_lum * alpha

                g = clamp(base_sky, 30, 252)
                px[x, y] = (g, g, g)
            else:
                # 2. Calm bay water with atmospheric depth gradient + horizontal ripple modulation
                wt = (y - horizon_y) / (ART_H - horizon_y)
                # Subtle horizontal wave bands
                ripple = 10.0 * math.sin(y * 1.45 + 0.4 * math.sin(x * 0.09))
                # Bright specular path under the sun
                sun_path = math.exp(-((x - sun_x) / (10.0 + wt * 22.0)) ** 2)
                water_lum = 212.0 - 122.0 * (wt ** 0.78) + ripple * (0.4 + 0.6 * wt) + 52.0 * sun_path
                g = clamp(water_lum, 28, 250)
                px[x, y] = (g, g, g)

    # 3. Crisp Rising Red Sun (behind mountains, with subtle 1px luminous edge against darker sky)
    for y in range(int(sun_y - sun_r - 2), int(sun_y + sun_r + 3)):
        for x in range(int(sun_x - sun_r - 2), int(sun_x + sun_r + 3)):
            if 0 <= x < WIDTH and 0 <= y < ART_H:
                d = math.hypot(x - sun_x, y - sun_y)
                if d <= sun_r:
                    px[x, y] = (255, 0, 0)
                elif d <= sun_r + 1.25:
                    # Subtle crisp paper halo around sun
                    px[x, y] = (250, 250, 250)

    # 4. Distant Misty Mountain Range (overlaps lower edge of the red sun!)
    for x in range(WIDTH):
        rf = ridge_far(x)
        slope_f = ridge_far(x + 1.0) - ridge_far(x - 1.0)
        for y in range(max(0, int(math.floor(rf))), int(horizon_y) + 1):
            depth = (y - rf) / max(1.0, (horizon_y - rf))
            # Sun is at x=152; slopes facing sun are lighter
            facing = 1.0 if ((x < sun_x and slope_f > 0) or (x > sun_x and slope_f < 0)) else -1.0
            lum = 152.0 + 38.0 * depth + 22.0 * facing * min(1.0, abs(slope_f) * 1.4)
            # Subtle misty fade toward horizon
            g = clamp(lum, 105, 224)
            px[x, y] = (g, g, g)

    # 5. Midground Sculpted Mountain Range (richer tonal contrast!)
    for x in range(55, WIDTH):
        rm = ridge_mid(x)
        slope_m = ridge_mid(x + 1.0) - ridge_mid(x - 1.0)
        if rm < horizon_y + 1:
            for y in range(max(0, int(math.floor(rm))), int(horizon_y) + 2):
                depth = (y - rm) / max(1.0, (horizon_y - rm))
                # Dramatic sunlit right/sun-facing facets vs shaded dark slopes
                # Ridge crest lines run down diagonally for sculpted facets
                facet = math.sin((x - 108.0) * 0.11 + (y - rm) * 0.14)
                sun_dir = 1.0 if x < sun_x else -1.0
                shade = slope_m * sun_dir * 38.0 + facet * 14.0
                lum = 104.0 + shade + 34.0 * depth
                if y == int(math.floor(rm)):
                    lum = max(35.0, lum - 26.0)  # Crisp ridge contour
                g = clamp(lum, 24, 215)
                px[x, y] = (g, g, g)

    # 6. Water reflections of midground mountains + subtle red sun shimmer streaks
    for x in range(55, WIDTH):
        rm = ridge_mid(x)
        if rm < horizon_y:
            refl_h = (horizon_y - rm) * 0.72
            for dy in range(1, int(refl_h)):
                y = int(horizon_y) + dy
                if y >= ART_H:
                    break
                # Horizontal wave-broken reflection
                wobble = math.sin(y * 1.9 + x * 0.12)
                if wobble > -0.35:
                    fade = 1.0 - (dy / max(1.0, refl_h))
                    cur = px[x, y][0]
                    reflected = cur * (1.0 - 0.36 * fade) + 75.0 * (0.36 * fade)
                    g = clamp(reflected, 35, 240)
                    px[x, y] = (g, g, g)

    # Delicate red specular glints on water directly under the rising sun
    glint_rows = [
        (61, 146, 158),
        (64, 148, 156),
        (68, 149, 155),
        (73, 150, 154),
        (79, 151, 153),
    ]
    for gy, gx0, gx1 in glint_rows:
        for gx in range(gx0, gx1 + 1):
            if (gx + gy) % 2 == 0 or abs(gx - sun_x) <= 2:
                px[gx, gy] = (255, 0, 0)

    # 7. Left Rocky Headland & Cliff Face (foreground tonal anchor)
    for x in range(0, 86):
        ht = headland_top(x)
        if ht < ART_H:
            for y in range(max(0, int(math.floor(ht))), min(ART_H, 76)):
                # Jagged shoreline taper into the water around y=66..75
                shore_y = 74.0 - smoothstep(42.0, 82.0, x) * 14.0 + 1.4 * math.sin(x * 0.35)
                if y > shore_y:
                    continue
                dy = y - ht
                # Faceted rock planes: darker near left/base, lighter sunlit cliff edge on right
                rock_facet = math.sin(x * 0.24 - dy * 0.22) * 26.0
                sun_edge = 55.0 * smoothstep(45.0, 76.0, x)
                lum = 44.0 + rock_facet + sun_edge - dy * 0.7
                if y <= int(math.floor(ht)) + 1:
                    lum = min(lum, 36.0)
                g = clamp(lum, 10, 145)
                px[x, y] = (g, g, g)

    # Reflection of headland in left foreground water
    for x in range(0, 76):
        shore_y = int(74.0 - smoothstep(42.0, 82.0, x) * 14.0 + 1.4 * math.sin(x * 0.35))
        for y in range(shore_y + 1, ART_H):
            dy = y - shore_y
            if dy < 15 and math.sin(y * 2.1 + x * 0.15) > -0.25:
                fade = 1.0 - dy / 15.0
                cur = px[x, y][0]
                g = clamp(cur * (1.0 - 0.55 * fade) + 22.0 * (0.55 * fade), 18, 220)
                px[x, y] = (g, g, g)

    # Crisp shoreline foam highlight line along the rocky coast
    for x in range(0, 80):
        shore_y = int(74.0 - smoothstep(42.0, 82.0, x) * 14.0 + 1.4 * math.sin(x * 0.35))
        if 0 <= shore_y < ART_H:
            px[x, shore_y] = (238, 238, 238)

    draw = ImageDraw.Draw(img)

    # 8. Coastal Pine Trees along the bluff
    draw_pine(draw, 10, 52, 13, 18)
    draw_pine(draw, 18, 53, 16, 12)
    draw_pine(draw, 25, 52, 11, 24)
    draw_pine(draw, 50, 53, 12, 16)
    draw_pine(draw, 58, 55, 10, 22)

    # 9. Iconic Coastal Lighthouse (x center = 37, base y = 52, top y = 17)
    lx = 37
    # Small keeper's cottage beside lighthouse base (x=26..33, y=45..52)
    draw.rectangle([(26, 46), (33, 52)], fill=(235, 235, 235), outline=(20, 20, 20))
    draw.polygon([(25, 46), (29, 42), (34, 46)], fill=(30, 30, 30))
    draw.rectangle([(28, 48), (30, 50)], fill=(25, 25, 25))  # Cottage window

    # Tapered lighthouse tower (y = 27..52) with subtle cylindrical shading
    for y in range(27, 53):
        t = (y - 27) / 25.0
        half_w = 2.6 + 2.4 * t  # 2.6px at top -> 5.0px at base
        x_left = int(round(lx - half_w))
        x_right = int(round(lx + half_w))
        is_band = 35 <= y <= 38  # Classic dark horizontal stripe
        for x in range(x_left, x_right + 1):
            if x == x_left or x == x_right:
                px[x, y] = (15, 15, 15)  # Crisp tower outline
            elif is_band:
                px[x, y] = (20, 20, 20)
            else:
                # Cylindrical lighting: shaded on left, bright sunlit white on right
                nx = (x - lx) / max(1.0, half_w)  # -1..+1
                lum = 185.0 + 70.0 * ((nx + 1.0) * 0.5)
                g = clamp(lum, 130, 255)
                px[x, y] = (g, g, g)

    # Tiny dark door and window slits on tower
    px[lx, 47] = px[lx, 48] = px[lx, 49] = (20, 20, 20)
    px[lx, 31] = px[lx, 32] = (20, 20, 20)

    # Gallery deck & railing (y = 25..26)
    draw.rectangle([(lx - 4, 25), (lx + 4, 26)], fill=(15, 15, 15))
    # Lantern room frame (y = 21..24)
    draw.rectangle([(lx - 3, 21), (lx + 3, 24)], fill=(255, 255, 255), outline=(15, 15, 15))
    # Glowing RED beacon inside lantern room! (small crisp red accent)
    draw.rectangle([(lx - 1, 22), (lx + 1, 23)], fill=(255, 0, 0))
    # Cupola dome & lightning finial (y = 16..20)
    draw.polygon([(lx - 3, 20), (lx, 17), (lx + 3, 20)], fill=(15, 15, 15))
    draw.line([(lx, 15), (lx, 17)], fill=(15, 15, 15))

    # 10. Tiny Sailboat in the calm bay (x = 114, waterline y = 71)
    bx, by = 114, 71
    # Crisp calm white water band right under the boat for separation
    draw.line([(bx - 7, by + 2), (bx + 7, by + 2)], fill=(250, 250, 250))
    # Solid dark hull
    draw.polygon([(bx - 6, by - 1), (bx + 6, by - 1), (bx + 4, by + 1), (bx - 4, by + 1)], fill=(12, 12, 12))
    # Mast
    draw.line([(bx, by - 1), (bx, by - 14)], fill=(12, 12, 12))
    # Bright white mainsail (right of mast, sunlit)
    draw.polygon([(bx + 1, by - 13), (bx + 6, by - 3), (bx + 1, by - 3)], fill=(255, 255, 255), outline=(15, 15, 15))
    # Slightly shaded jib sail (left of mast)
    draw.polygon([(bx - 1, by - 11), (bx - 5, by - 3), (bx - 1, by - 3)], fill=(225, 225, 225), outline=(15, 15, 15))
    # Subtle water reflection below hull
    draw.line([(bx - 4, by + 3), (bx + 4, by + 3)], fill=(48, 48, 48))
    draw.line([(bx - 2, by + 5), (bx + 3, by + 5)], fill=(95, 95, 95))

    # 11. Distant seabird silhouettes in upper sky (with subtle bright breathing halo)
    birds = [(92, 26), (102, 22), (114, 27)]
    for bbx, bby in birds:
        for dy in range(-2, 3):
            for dx in range(-3, 4):
                if 0 <= bbx + dx < WIDTH and 0 <= bby + dy < ART_H:
                    cur = px[bbx + dx, bby + dy][0]
                    if cur < 235:
                        px[bbx + dx, bby + dy] = (242, 242, 242)
        px[bbx - 2, bby] = (10, 10, 10)
        px[bbx - 1, bby - 1] = (10, 10, 10)
        px[bbx, bby] = (10, 10, 10)
        px[bbx + 1, bby - 1] = (10, 10, 10)
        px[bbx + 2, bby] = (10, 10, 10)

    # 12. Discreet footer caption ("OpenToy · Inkplate 2")
    draw_caption(img)

    return img


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate original 212x104 Inkplate 2 landscape artwork.")
    parser.add_argument(
        "--output",
        type=Path,
        default=Path(__file__).resolve().parents[1] / "artwork" / "coastal-lighthouse-source.png",
        help="Output RGB PNG path (212x104).",
    )
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    img = generate_artwork()
    img.save(args.output, format="PNG")
    print(f"Wrote original artwork: {args.output} ({img.width}x{img.height})")


if __name__ == "__main__":
    main()
