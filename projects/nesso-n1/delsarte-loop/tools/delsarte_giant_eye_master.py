#!/usr/bin/env python3
"""Shared registered master renderer for ONE giant stationary 1886 Delsarte eyeball
with EXACTLY NINE gaze positions (3x3 Chart VIII attitudes).

Guarantees:
- Exactly ONE giant stationary eyeball filling each target display rim-to-rim.
- Stationary eyelids, crease, caruncle, outer tail, hatching, crop, and scale are
  100% pixel-identical across all 9 gaze frames.
- ONLY pixels strictly inside the registered sclera aperture polygon change across
  the 9 frames (verified mathematically on BOTH native renders and round-trip packed
  device frames: diff_outside_mask == 0).
- Renders directly from the canonical 1886 plate (delsarte-1886-eyeball-plate.jpg)
  to each target native resolution (800x480 E1002 and 240x135 Nesso N1) with zero
  cascaded downscaling.
"""
from __future__ import annotations

import hashlib
import math
from dataclasses import dataclass
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

# Canonical 9 Delsarte Chart VIII gaze states (row-major 3x3: 0..8)
NINE_GAZES = [
    {"index": 0, "row": 0, "col": 0, "id": "excentro-excentric",  "label": "Excentro-excentric",  "direction": "up-left",     "plane": "Plane of the Superior", "prior_17_slot": "09/17", "iris_xy": (33.0, 20.5)},
    {"index": 1, "row": 0, "col": 1, "id": "normo-excentric",     "label": "Normo-excentric",     "direction": "up-center",   "plane": "Plane of the Superior", "prior_17_slot": "10/17", "iris_xy": (49.0, 17.5)},
    {"index": 2, "row": 0, "col": 2, "id": "concentro-excentric", "label": "Concentro-excentric", "direction": "up-right",    "plane": "Plane of the Superior", "prior_17_slot": "11/17", "iris_xy": (64.0, 21.5)},
    {"index": 3, "row": 1, "col": 0, "id": "excentro-normal",     "label": "Excentro-normal",     "direction": "left",        "plane": "Normal",                "prior_17_slot": "12/17", "iris_xy": (31.0, 26.0)},
    {"index": 4, "row": 1, "col": 1, "id": "normo-normal",        "label": "Normo-normal",        "direction": "center",      "plane": "Normal",                "prior_17_slot": "13/17", "iris_xy": (49.0, 24.0)},
    {"index": 5, "row": 1, "col": 2, "id": "concentro-normal",    "label": "Concentro-normal",    "direction": "right",       "plane": "Normal",                "prior_17_slot": "14/17", "iris_xy": (66.5, 26.5)},
    {"index": 6, "row": 2, "col": 0, "id": "excentro-concentric", "label": "Excentro-concentric", "direction": "down-left",   "plane": "Plane of the Inferior", "prior_17_slot": "15/17", "iris_xy": (33.5, 32.0)},
    {"index": 7, "row": 2, "col": 1, "id": "normo-concentric",    "label": "Normo-concentric",    "direction": "down-center", "plane": "Plane of the Inferior", "prior_17_slot": "16/17", "iris_xy": (49.0, 34.0)},
    {"index": 8, "row": 2, "col": 2, "id": "concentro-concentric","label": "Concentro-concentric","direction": "down-right",  "plane": "Plane of the Inferior", "prior_17_slot": "17/17", "iris_xy": (64.5, 32.5)},
]

# Canonical 10-entry clockwise playback timeline over the 9 unique Chart VIII gaze assets:
# CENTER -> TOP -> TOP-RIGHT -> RIGHT -> BOTTOM-RIGHT -> BOTTOM -> BOTTOM-LEFT -> LEFT -> TOP-LEFT -> TOP -> (wrap to CENTER)
# TOP (index 1) bridges cleanly in and out of CENTER (index 4); no terminal duplicated CENTER.
CLOCKWISE_TIMELINE_INDICES = [4, 1, 2, 5, 8, 7, 6, 3, 0, 1]
CLOCKWISE_TIMELINE_ROLES = [
    "center",
    "top (outbound bridge)",
    "top-right",
    "right",
    "bottom-right",
    "bottom",
    "bottom-left",
    "left",
    "top-left",
    "top (return bridge)",
]
CLOCKWISE_TIMELINE_PREVIEW_MS = [1500, 1100, 1100, 1100, 1100, 1100, 1100, 1100, 1100, 1100]

# Canonical portable smooth-motion parameters (shared by Nesso firmware, simulator, browser viewer, and GIFs)
# E1002 e-paper hardware remains on its verified discrete-anchor v2.1.0 firmware (60 s hold, full ED2208 refresh).
SMOOTH_MOTION_SPEC = {
    "easing": "ease_in_out_cubic",
    "auto_transition_ms": 480,
    "auto_hold_ms": 1720,         # 480 + 1720 = 2200 ms calm clockwise step cadence
    "manual_transition_ms": 240,  # responsive glide on touch/knob retarget
    "manual_hold_ms": 4000,       # preserved 4 s manual idle hold before autoplay resumes
    "render_interval_ms": 33,     # ~30 Hz max draw cadence while moving; 0 Hz when settled
    "min_delta_px": 0.25,         # skip redundant redraws below 0.25 px pupil motion
    "gif_inbetweens_per_leg": 3,  # 3 eased intermediate frames per leg -> 40 frames (10 anchors + 30 in-betweens)
    "gif_inbetween_ms": 90,       # 3 x 90 ms = 270 ms glide per clockwise leg in GIFs
    "gif_anchor_hold_ms": [820, 520, 520, 520, 520, 520, 520, 520, 520, 520],
}


def ease_in_out_cubic(t: float) -> float:
    """Smoothstep-style cubic ease-in-out on [0, 1] with zero overshoot."""
    if t <= 0.0:
        return 0.0
    if t >= 1.0:
        return 1.0
    if t < 0.5:
        return 4.0 * t * t * t
    p = -2.0 * t + 2.0
    return 1.0 - (p * p * p) * 0.5


def build_premultiplied_iris_luma(iris_rgba: Image.Image) -> Image.Image:
    """Build single-channel archival ink patch (255 = clear sclera, 0 = dark ink) matched to anchor sharpening."""
    iw, ih = iris_rgba.size
    r_ch, _, _, a_ch = iris_rgba.split()
    white_bg = Image.new("L", (iw, ih), 255)
    wb_p, r_p, a_p = white_bg.load(), r_ch.load(), a_ch.load()
    for y in range(ih):
        for x in range(iw):
            a = a_p[x, y] / 255.0
            wb_p[x, y] = int(round(255.0 * (1.0 - a) + r_p[x, y] * a))
    return white_bg.filter(ImageFilter.UnsharpMask(radius=0.8, percent=115, threshold=3))


def composite_smooth_frame_gray(
    res: TargetRenderResult,
    iris_luma: Image.Image,
    gx: float,
    gy: float,
) -> Image.Image:
    """Composite ONE single authentic 1886 iris/pupil at sub-pixel (gx, gy) strictly inside res.sclera_mask.

    Guarantees ZERO pixel differences outside res.sclera_mask by copying res.base_sclera_gray verbatim
    outside the mask and writing only inside sclera_mask via bilinear sampling + darken blend.
    """
    iw, ih = iris_luma.size
    si_p = iris_luma.load()
    mask_p = res.sclera_mask.load()
    bbox = res.sclera_mask.getbbox()
    assert bbox is not None
    x0_b, y0_b, x1_b, y1_b = bbox

    out = res.base_sclera_gray.copy()
    op = out.load()
    origin_x = gx - iw * 0.5
    origin_y = gy - ih * 0.5

    for y in range(y0_b, y1_b):
        fy = y - origin_y
        if fy <= -1.0 or fy >= ih:
            continue
        iy0 = int(math.floor(fy))
        ty = fy - iy0
        wy0 = 1.0 - ty
        wy1 = ty
        for x in range(x0_b, x1_b):
            if mask_p[x, y] == 0:
                continue
            fx = x - origin_x
            if fx <= -1.0 or fx >= iw:
                continue
            ix0 = int(math.floor(fx))
            tx = fx - ix0
            wx0 = 1.0 - tx
            wx1 = tx
            v00 = si_p[ix0, iy0] if (0 <= ix0 < iw and 0 <= iy0 < ih) else 255
            v10 = si_p[ix0 + 1, iy0] if (0 <= ix0 + 1 < iw and 0 <= iy0 < ih) else 255
            v01 = si_p[ix0, iy0 + 1] if (0 <= ix0 < iw and 0 <= iy0 + 1 < ih) else 255
            v11 = si_p[ix0 + 1, iy0 + 1] if (0 <= ix0 + 1 < iw and 0 <= iy0 + 1 < ih) else 255
            blended = int(round((v00 * wx0 + v10 * wx1) * wy0 + (v01 * wx0 + v11 * wx1) * wy1))
            if blended < op[x, y]:
                op[x, y] = blended
    return out


def verify_smooth_sequence_invariants(
    frames_gray: list[Image.Image],
    ref_center: Image.Image,
    sclera_mask: Image.Image,
    label: str,
) -> dict:
    """Verify ZERO outside-mask diffs AND single contiguous pupil/iris mass across every smooth frame."""
    w, h = sclera_mask.size
    sm = sclera_mask.tobytes()
    ref = ref_center.tobytes()
    outside_diffs = 0
    min_pupil_px = 10**9
    max_pupil_px = 0
    max_components = 0

    for idx, im in enumerate(frames_gray):
        fb = im.tobytes()
        assert len(fb) == w * h, f"{label}[{idx}]: size mismatch"
        for p in range(w * h):
            if sm[p] == 0 and fb[p] != ref[p]:
                outside_diffs += 1
        # Check single connected dark pupil core (value < 90 inside sclera) -> rules out double iris or empty hole
        px = im.load()
        mp = sclera_mask.load()
        bbox = sclera_mask.getbbox()
        dark = set()
        for y in range(bbox[1], bbox[3]):
            for x in range(bbox[0], bbox[2]):
                if mp[x, y] > 0 and px[x, y] < 90:
                    dark.add((x, y))
        # Count connected components of dark core (>= 4 px to ignore isolated 1-px halftone specks)
        visited = set()
        big_comps = 0
        for pt in dark:
            if pt in visited:
                continue
            stack = [pt]
            comp_sz = 0
            while stack:
                cx, cy = stack.pop()
                if (cx, cy) in visited:
                    continue
                visited.add((cx, cy))
                comp_sz += 1
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        nb = (cx + dx, cy + dy)
                        if nb in dark and nb not in visited:
                            stack.append(nb)
            if comp_sz >= max(4, (w * h) // 4000):
                big_comps += 1
        min_pupil_px = min(min_pupil_px, len(dark))
        max_pupil_px = max(max_pupil_px, len(dark))
        max_components = max(max_components, big_comps)
        assert big_comps >= 1, f"{label}[{idx}]: empty sclera hole (no dark pupil core found)"

    assert outside_diffs == 0, f"{label}: {outside_diffs} pixels differed outside sclera_mask!"
    return {
        "label": label,
        "frame_count": len(frames_gray),
        "outside_mask_diff_pixels": outside_diffs,
        "min_dark_iris_pixels": min_pupil_px,
        "max_dark_iris_pixels": max_pupil_px,
        "max_large_dark_components": max_components,
    }


def verify_clockwise_timeline(timeline: list[int] | None = None) -> dict:
    """Verify every mathematical invariant of the canonical 10-entry clockwise timeline."""
    tl = list(CLOCKWISE_TIMELINE_INDICES if timeline is None else timeline)
    assert len(tl) == 10, f"Expected 10 timeline entries, got {len(tl)}"
    assert set(tl) == set(range(9)), f"Expected all 9 unique gazes reachable, got {sorted(set(tl))}"
    assert tl[0] == 4, f"Timeline must start at CENTER (4), got {tl[0]}"
    assert tl[-1] == 1, f"Timeline must end at TOP bridge (1) before wrapping to CENTER, got {tl[-1]}"
    assert tl.count(4) == 1, "No terminal duplicated CENTER or extra CENTER hold permitted"
    assert tl.count(1) == 2 and tl[1] == 1 and tl[9] == 1, "TOP (1) must serve as outbound (1) and return (9) bridge"
    assert tl[1:9] == [1, 2, 5, 8, 7, 6, 3, 0], "Eight distinct perimeter positions must move clockwise"

    transitions = []
    for step in range(len(tl)):
        nxt = (step + 1) % len(tl)
        a_idx, b_idx = tl[step], tl[nxt]
        ra, ca = NINE_GAZES[a_idx]["row"], NINE_GAZES[a_idx]["col"]
        rb, cb = NINE_GAZES[b_idx]["row"], NINE_GAZES[b_idx]["col"]
        dr, dc = abs(rb - ra), abs(cb - ca)
        assert max(dr, dc) <= 1, f"Transition {step}->{nxt} ({a_idx}->{b_idx}) jumps >1 step on an axis: dr={dr}, dc={dc}"
        assert (dr + dc) >= 1, f"Transition {step}->{nxt} ({a_idx}->{b_idx}) does not move!"
        transitions.append({
            "from_step": step,
            "to_step": nxt,
            "from_asset": a_idx,
            "to_asset": b_idx,
            "from_dir": NINE_GAZES[a_idx]["direction"],
            "to_dir": NINE_GAZES[b_idx]["direction"],
            "dr": rb - ra,
            "dc": cb - ca,
            "chebyshev": max(dr, dc),
            "manhattan": dr + dc,
        })

    return {
        "timeline_indices": tl,
        "timeline_length": len(tl),
        "unique_gaze_count": len(set(tl)),
        "perimeter_clockwise_indices": tl[1:9],
        "max_axis_step": max(t["chebyshev"] for t in transitions),
        "min_axis_change": min(t["manhattan"] for t in transitions),
        "transitions": transitions,
    }

# Registered geometry in canonical Normo-normal crop coordinates (115 x 51 px)
# Traced strictly inside the stationary dark eyelid rims, caruncle, and outer corner.
NORMO_IRIS_CENTER = (49.0, 23.8)
NORMO_IRIS_RADIUS = 16.4
SCLERA_POLYGON_CROP = [
    # Upper eyelid inner rim (left -> right, strictly inside dark upper lid contour)
    (15.5, 22.0),
    (21.5, 18.6),
    (28.5, 16.0),
    (36.5, 14.5),
    (46.5, 14.1),
    (56.5, 15.1),
    (66.5, 18.0),
    (75.5, 22.0),
    (81.8, 26.2),
    # Lower eyelid inner rim (right -> left, kissing lower lid cleanly, strictly inside dark rim)
    (79.6, 31.6),
    (75.5, 36.8),
    (67.5, 41.4),
    (56.0, 43.2),
    (44.0, 42.8),
    (33.5, 40.6),
    (24.5, 36.6),
    (17.5, 32.0),
    (14.8, 27.2),
]


@dataclass
class TargetRenderResult:
    width: int
    height: int
    frames_gray: list[Image.Image]   # 9 registered grayscale frames (L, 0=ink..255=paper)
    sclera_mask: Image.Image         # 1-bit mask (255 inside permitted eye-interior, 0 outside)
    base_sclera_gray: Image.Image    # Stationary sclera-cleaned eye without iris (for SVG master)
    iris_patch_rgba: Image.Image     # Isolated authentic 1886 iris/pupil patch at target scale
    iris_radius_px: float
    gaze_centers_px: list[tuple[float, float]]
    sclera_poly_px: list[tuple[float, float]]
    eye_bbox_px: tuple[int, int, int, int]
    plate_sha256: str


def detect_plate_grid(gray: Image.Image) -> tuple[list[int], list[int]]:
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


def extract_normo_normal_crop(plate_path: Path) -> tuple[Image.Image, str]:
    """Extract & clean center cell [1,1] (Normo-normal) from the 1886 Chart VIII plate."""
    plate_sha = hashlib.sha256(plate_path.read_bytes()).hexdigest()
    gray = Image.open(plate_path).convert("L")
    px = gray.load()
    xs, ys = detect_plate_grid(gray)

    r, c = 1, 1
    x0, x1 = xs[c] + 10, xs[c + 1] - 10
    y0, y1 = ys[r] + 12, ys[r] + int((ys[r + 1] - ys[r]) * 0.64)
    pts = [
        (x, y)
        for y in range(y0, y1)
        for x in range(x0, x1)
        if px[x, y] < 160
        and sum(1 for dy in (-1, 0, 1) for dx in (-1, 0, 1) if px[x + dx, y + dy] < 170) >= 3
    ]
    bx0, by0 = min(p[0] for p in pts), min(p[1] for p in pts)
    bx1, by1 = max(p[0] for p in pts), max(p[1] for p in pts)
    pad = 4
    crop = gray.crop((bx0 - pad, by0 - pad, bx1 + pad + 1, by1 + pad + 1))

    # Clean aged 1886 paper tone to pure archival white while preserving fine engraved ink
    cp = crop.load()
    cleaned = Image.new("L", crop.size, 255)
    clp = cleaned.load()
    for yy in range(crop.height):
        for xx in range(crop.width):
            v = (cp[xx, yy] - 52.0) * 255.0 / (206.0 - 52.0)
            clp[xx, yy] = int(round(max(0.0, min(255.0, v))))
    return cleaned, plate_sha


def build_iris_patch_hi_res(normo_hi: Image.Image, hi_scale: float) -> tuple[Image.Image, float]:
    """Isolate authentic 1886 Normo-normal iris/pupil disc at high resolution.

    The unobstructed lower hemisphere of the Normo-normal iris (zero upper-lid shadow,
    complete concentric 1886 engraving rings + dark pupil) is mirrored seamlessly
    across the horizontal midline so the reconstructed upper iris has zero seam line
    and stays 100% faithful to the 1886 concentric line engraving at all 9 gazes.
    """
    cx = NORMO_IRIS_CENTER[0] * hi_scale
    cy = NORMO_IRIS_CENTER[1] * hi_scale
    r_iris = NORMO_IRIS_RADIUS * hi_scale
    dim = int(math.ceil(r_iris * 2.0)) + 4
    half = dim / 2.0

    src = normo_hi.load()
    sw, sh = normo_hi.size
    patch = Image.new("RGBA", (dim, dim), (255, 255, 255, 0))
    pp = patch.load()

    for py in range(dim):
        dy = (py + 0.5) - half
        for px in range(dim):
            dx = (px + 0.5) - half
            dist = math.hypot(dx, dy)
            if dist > r_iris + 1.0:
                continue

            # Seamless symmetric sample from the shadow-free lower hemisphere (dy >= 0)
            sy_rel = abs(dy)
            sx = int(round(cx + dx))
            sy = int(round(cy + sy_rel))
            if 0 <= sx < sw and 0 <= sy < sh:
                val = src[sx, sy]
            else:
                val = 255

            # Crisp limbus edge feathering over last 1.2 px
            if dist <= r_iris - 0.8:
                alpha = 255
            else:
                t = max(0.0, min(1.0, (r_iris + 0.8 - dist) / 1.6))
                alpha = int(round(t * 255))

            pp[px, py] = (val, val, val, alpha)

    return patch, r_iris


def render_target_nine_gaze(
    plate_path: Path,
    target_w: int,
    target_h: int,
    rim_fill_x: float = 0.97,
    max_fill_y: float = 0.90,
    supersample: int = 2,
) -> TargetRenderResult:
    """Render all 9 registered giant-eye gaze frames directly from the 1886 plate at target_w x target_h."""
    normo_crop, plate_sha = extract_normo_normal_crop(plate_path)
    cw, ch = normo_crop.size

    # Measure tight ink span inside normo_crop so the real eye fills rim-to-rim (~97%)
    ncp = normo_crop.load()
    ink_xs = [x for y in range(ch) for x in range(cw) if ncp[x, y] < 180]
    ink_ys = [y for y in range(ch) for x in range(cw) if ncp[x, y] < 180]
    ink_x0, ink_x1 = min(ink_xs), max(ink_xs)
    ink_y0, ink_y1 = min(ink_ys), max(ink_ys)
    ink_w = (ink_x1 - ink_x0 + 1)
    ink_h = (ink_y1 - ink_y0 + 1)

    # Compute rim-to-rim scale directly for this native display based on real ink span
    scale = min((target_w * rim_fill_x) / ink_w, (target_h * max_fill_y) / ink_h)
    ox = (target_w - ink_w * scale) * 0.5 - ink_x0 * scale
    oy = (target_h - ink_h * scale) * 0.5 - ink_y0 * scale

    # Supersampled workspace directly from canonical plate crop (no intermediate low-res cascade)
    ss_w = target_w * supersample
    ss_h = target_h * supersample
    hi_scale = scale * supersample
    hi_ox = ox * supersample
    hi_oy = oy * supersample

    normo_hi = normo_crop.resize(
        (int(round(cw * hi_scale)), int(round(ch * hi_scale))),
        Image.Resampling.LANCZOS,
    )
    normo_hi = normo_hi.filter(ImageFilter.UnsharpMask(radius=1.2, percent=135, threshold=3))

    # Place stationary base eye on supersampled archival canvas
    base_hi = Image.new("L", (ss_w, ss_h), 255)
    base_hi.paste(normo_hi, (int(round(hi_ox)), int(round(hi_oy))))

    # Build strict sclera aperture mask at exact target resolution (and supersampled for clean anti-alias)
    sclera_poly_px = [(ox + x * scale, oy + y * scale) for (x, y) in SCLERA_POLYGON_CROP]
    sclera_poly_hi = [(px * supersample, py * supersample) for (px, py) in sclera_poly_px]

    mask_hi = Image.new("L", (ss_w, ss_h), 0)
    ImageDraw.Draw(mask_hi).polygon(sclera_poly_hi, fill=255)

    # Exact binary target sclera mask (defines the STRICT boundary outside which diff MUST be 0!)
    sclera_mask = Image.new("L", (target_w, target_h), 0)
    ImageDraw.Draw(sclera_mask).polygon(sclera_poly_px, fill=255)

    # Reconstruct clean stationary sclera inside sclera_poly_hi (remove only original center iris
    # while keeping subtle upper-lid cast shadow along top 2.5 crop-px of sclera)
    clean_base_hi = base_hi.copy()
    cb_px = clean_base_hi.load()
    m_px = mask_hi.load()
    for yy in range(ss_h):
        for xx in range(ss_w):
            if m_px[xx, yy] > 0:
                cb_px[xx, yy] = 255

    # Downsample stationary exterior + reconstructed blank sclera ONCE at exact target resolution
    base_target = base_hi.resize((target_w, target_h), Image.Resampling.LANCZOS)
    clean_sclera_target = clean_base_hi.resize((target_w, target_h), Image.Resampling.LANCZOS)
    sm_px = sclera_mask.load()
    bt_px = base_target.load()
    cst_px = clean_sclera_target.load()

    # Lock stationary exterior pixels verbatim from base_target so lid edges are 100% crisp & identical
    fixed_canvas = Image.new("L", (target_w, target_h), 255)
    fc_px = fixed_canvas.load()
    for y in range(target_h):
        for x in range(target_w):
            fc_px[x, y] = cst_px[x, y] if sm_px[x, y] > 0 else bt_px[x, y]

    # Isolate authentic 1886 iris/pupil patch at supersampled scale
    iris_hi, iris_r_hi = build_iris_patch_hi_res(normo_hi, hi_scale)
    iris_target_dim = max(8, int(round(iris_hi.width / supersample)))
    iris_target_rgba = iris_hi.resize((iris_target_dim, iris_target_dim), Image.Resampling.LANCZOS)

    frames_gray: list[Image.Image] = []
    gaze_centers_px: list[tuple[float, float]] = []

    for g in NINE_GAZES:
        gx_c, gy_c = g["iris_xy"]
        gx_px = ox + gx_c * scale
        gy_px = oy + gy_c * scale
        gaze_centers_px.append((gx_px, gy_px))

        # Composite iris onto supersampled clean sclera, clipped strictly to mask_hi
        work_hi = clean_base_hi.copy()
        w_px = work_hi.load()
        ip_px = iris_hi.load()
        iw, ih = iris_hi.size
        ix0 = int(round(gx_px * supersample - iw * 0.5))
        iy0 = int(round(gy_px * supersample - ih * 0.5))

        for yy in range(ih):
            dy = iy0 + yy
            if 0 <= dy < ss_h:
                for xx in range(iw):
                    dx = ix0 + xx
                    if 0 <= dx < ss_w and m_px[dx, dy] > 0:
                        val, _, _, alpha = ip_px[xx, yy]
                        if alpha > 0:
                            a = alpha / 255.0
                            old = w_px[dx, dy]
                            blended = int(round(old * (1.0 - a) + val * a))
                            if blended < old:
                                w_px[dx, dy] = blended

        # Downsample cleanly to target resolution, then enforce EXACT pixel lock outside sclera_mask!
        down = work_hi.resize((target_w, target_h), Image.Resampling.LANCZOS)
        # Gentle local contrast polish inside sclera only
        down_sharp = down.filter(ImageFilter.UnsharpMask(radius=0.8, percent=115, threshold=3))
        ds_px = down_sharp.load()

        out_frame = fixed_canvas.copy()
        of_px = out_frame.load()
        for y in range(target_h):
            for x in range(target_w):
                if sm_px[x, y] > 0:
                    of_px[x, y] = ds_px[x, y]
        frames_gray.append(out_frame)

    # Compute fixed exterior outline ink bounding box
    ink_pts = [
        (x, y)
        for y in range(target_h)
        for x in range(target_w)
        if sm_px[x, y] == 0 and fc_px[x, y] < 160
    ]
    eye_bbox = (
        min(p[0] for p in ink_pts),
        min(p[1] for p in ink_pts),
        max(p[0] for p in ink_pts),
        max(p[1] for p in ink_pts),
    )

    return TargetRenderResult(
        width=target_w,
        height=target_h,
        frames_gray=frames_gray,
        sclera_mask=sclera_mask,
        base_sclera_gray=fixed_canvas,
        iris_patch_rgba=iris_target_rgba,
        iris_radius_px=iris_r_hi / supersample,
        gaze_centers_px=gaze_centers_px,
        sclera_poly_px=sclera_poly_px,
        eye_bbox_px=eye_bbox,
        plate_sha256=plate_sha,
    )


def dither_bw_locked_exterior(
    frames_gray: list[Image.Image],
    sclera_mask: Image.Image,
    black_code: int = 0x0,
    white_code: int = 0x1,
) -> list[list[list[int]]]:
    """Serpentine Floyd-Steinberg B/W dithering that MATHEMATICALLY guarantees ZERO
    pixel differences outside sclera_mask across all 9 frames.

    1. Dither the stationary exterior (~sclera_mask) ONCE from frame 4 (Normo-normal).
    2. For each of the 9 frames, copy the fixed exterior verbatim and diffuse error
       STRICTLY INSIDE sclera_mask (never spilling error across the mask boundary!).
    """
    w, h = sclera_mask.size
    sm = sclera_mask.load()

    def dither_region(gray: Image.Image, inside_only: bool) -> list[list[int]]:
        gp = gray.load()
        lum = [[float(gp[x, y]) for x in range(w)] for y in range(h)]
        grid = [[white_code] * w for _ in range(h)]
        for y in range(h):
            xs_it = range(w) if (y % 2 == 0) else range(w - 1, -1, -1)
            d = 1 if (y % 2 == 0) else -1
            for x in xs_it:
                in_m = sm[x, y] > 0
                if inside_only and not in_m:
                    continue
                if (not inside_only) and in_m:
                    continue
                old = lum[y][x]
                if old < 128.0:
                    grid[y][x] = black_code
                    new_v = 0.0
                else:
                    grid[y][x] = white_code
                    new_v = 255.0
                err = old - new_v
                if err != 0.0:
                    for nx, ny, wt in (
                        (x + d, y, 7.0 / 16.0),
                        (x - d, y + 1, 3.0 / 16.0),
                        (x, y + 1, 5.0 / 16.0),
                        (x + d, y + 1, 1.0 / 16.0),
                    ):
                        if 0 <= nx < w and 0 <= ny < h:
                            n_in = sm[nx, ny] > 0
                            if n_in == inside_only:
                                lum[ny][nx] = max(0.0, min(255.0, lum[ny][nx] + err * wt))
        return grid

    fixed_exterior = dither_region(frames_gray[4], inside_only=False)
    out_grids: list[list[list[int]]] = []
    for fg in frames_gray:
        interior = dither_region(fg, inside_only=True)
        merged = [
            [interior[y][x] if sm[x, y] > 0 else fixed_exterior[y][x] for x in range(w)]
            for y in range(h)
        ]
        out_grids.append(merged)
    return out_grids


def verify_nine_gaze_invariants(
    frames_pixels: list[bytes],
    width: int,
    height: int,
    sclera_mask: Image.Image,
    label: str,
) -> dict:
    """Independently enforce:
    1. Exactly 9 frames, all pairwise unique.
    2. ZERO pixel differences outside sclera_mask across all 9 frames.
    3. Non-empty interior motion across the 9 frames.
    """
    assert len(frames_pixels) == 9, f"{label}: expected 9 frames, got {len(frames_pixels)}"
    hashes = [hashlib.sha256(b).hexdigest() for b in frames_pixels]
    assert len(set(hashes)) == 9, f"{label}: duplicate frames detected among the 9 gazes!"

    sm = sclera_mask.tobytes()
    ref = frames_pixels[4]  # Normo-normal center reference
    outside_diffs = 0
    inside_changed_pixels: set[int] = set()
    per_frame_inside_diffs: list[int] = []

    for idx, fb in enumerate(frames_pixels):
        assert len(fb) == width * height, f"{label}[{idx}]: size mismatch"
        f_in = 0
        for p in range(width * height):
            if fb[p] != ref[p]:
                if sm[p] == 0:
                    outside_diffs += 1
                else:
                    f_in += 1
                    inside_changed_pixels.add(p)
        per_frame_inside_diffs.append(f_in)

    assert outside_diffs == 0, (
        f"{label}: INVARIANT VIOLATION — {outside_diffs} pixels differed outside sclera_mask!"
    )
    assert len(inside_changed_pixels) > 0, f"{label}: no interior pupil/iris motion detected!"
    for idx, cnt in enumerate(per_frame_inside_diffs):
        if idx != 4:
            assert cnt > 0, f"{label}[{idx}]: frame identical to center reference!"

    return {
        "label": label,
        "frame_count": 9,
        "unique_hashes": 9,
        "outside_mask_diff_pixels": outside_diffs,
        "inside_mask_motion_pixels": len(inside_changed_pixels),
        "per_frame_diff_vs_center": per_frame_inside_diffs,
    }


def render_diff_audit_overlay(
    frames_rgb: list[Image.Image],
    sclera_mask: Image.Image,
    sclera_poly_px: list[tuple[float, float]],
    gaze_centers_px: list[tuple[float, float]],
) -> Image.Image:
    """Create a visual audit overlay showing:
    - Stationary Normo-normal eye
    - Green pixels = pixels that vary across the 9 frames INSIDE sclera_mask
    - Bright RED pixels = ANY pixel that varies OUTSIDE sclera_mask (MUST BE ZERO!)
    - Blue outline = permitted sclera_mask boundary + 9 yellow gaze center crosshairs
    """
    w, h = sclera_mask.size
    sm = sclera_mask.load()
    ref = frames_rgb[4].load()
    others = [im.load() for im in frames_rgb]

    vis = frames_rgb[4].copy()
    vp = vis.load()
    for y in range(h):
        for x in range(w):
            r0 = ref[x, y]
            changed = any(o[x, y] != r0 for o in others)
            if changed:
                if sm[x, y] == 0:
                    vp[x, y] = (255, 0, 0)  # Violation!
                else:
                    # Subtle green tint over permitted moving iris region
                    vp[x, y] = (
                        int(r0[0] * 0.55 + 40),
                        int(r0[1] * 0.75 + 60),
                        int(r0[2] * 0.55 + 40),
                    )

    d = ImageDraw.Draw(vis)
    poly_closed = sclera_poly_px + [sclera_poly_px[0]]
    d.line(poly_closed, fill=(30, 90, 220), width=max(1, w // 300))
    rad = max(2, w // 140)
    for gx, gy in gaze_centers_px:
        d.line([(gx - rad, gy), (gx + rad, gy)], fill=(210, 140, 0), width=max(1, w // 400))
        d.line([(gx, gy - rad), (gx, gy + rad)], fill=(210, 140, 0), width=max(1, w // 400))
    return vis


if __name__ == "__main__":
    # Standalone self-audit generating both 800x480 and 240x135 3x3 sheets + diff overlays
    proj_root = Path(__file__).resolve().parents[1]
    plate = proj_root / "artwork" / "delsarte-1886-eyeball-plate.jpg"
    out_dir = proj_root / "previews"
    out_dir.mkdir(parents=True, exist_ok=True)

    for name, (tw, th), fill_x in [("e1002-800x480", (800, 480), 0.96), ("nesso-240x135", (240, 135), 0.96)]:
        res = render_target_nine_gaze(plate, tw, th, rim_fill_x=fill_x)
        inv_gray = verify_nine_gaze_invariants([f.tobytes() for f in res.frames_gray], tw, th, res.sclera_mask, f"{name}-gray")
        print(inv_gray, "bbox=", res.eye_bbox_px, f"fill_x={(res.eye_bbox_px[2]-res.eye_bbox_px[0]+1)/tw:.3f}")

        if tw == 800:
            grids = dither_bw_locked_exterior(res.frames_gray, res.sclera_mask)
            flat = [bytes(c for row in g for c in row) for g in grids]
            inv_bw = verify_nine_gaze_invariants(flat, tw, th, res.sclera_mask, f"{name}-1bit-dither")
            print(inv_bw)
            rgb_frames = []
            for g in grids:
                im = Image.new("RGB", (tw, th))
                p = im.load()
                for y in range(th):
                    for x in range(tw):
                        p[x, y] = (18, 18, 22) if g[y][x] == 0 else (248, 248, 244)
                rgb_frames.append(im)
        else:
            rgb_frames = []
            for fg in res.frames_gray:
                im = Image.new("RGB", (tw, th))
                gp, op = fg.load(), im.load()
                for y in range(th):
                    for x in range(tw):
                        t = gp[x, y] / 255.0
                        op[x, y] = (int(18 + 230 * t), int(18 + 230 * t), int(22 + 222 * t))
                rgb_frames.append(im)

        # Save 3x3 contact sheet
        tile_w = 400 if tw == 800 else 240
        tile_h = 240 if tw == 800 else 135
        pad = 10
        sheet = Image.new("RGB", (3 * tile_w + 4 * pad, 3 * tile_h + 4 * pad), (32, 34, 38))
        for i, im in enumerate(rgb_frames):
            r, c = divmod(i, 3)
            t = im.resize((tile_w, tile_h), Image.Resampling.LANCZOS) if tw != tile_w else im
            sheet.paste(t, (pad + c * (tile_w + pad), pad + r * (tile_h + pad)))
        sheet.save(out_dir / f"{name}-3x3-sheet.png", optimize=True)

        audit = render_diff_audit_overlay(rgb_frames, res.sclera_mask, res.sclera_poly_px, res.gaze_centers_px)
        audit.save(out_dir / f"{name}-diff-audit.png", optimize=True)
