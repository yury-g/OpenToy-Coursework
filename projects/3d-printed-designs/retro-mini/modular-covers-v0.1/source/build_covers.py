#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Parametric FreeCAD builder & verifier for OpenToy Retro Mini Modular Faceplates (v0.1).

Owner-approved two-module cover architecture (`2026-12-03`) fitting unmodified `07` unibody:
1. `Retro-Mini-Screen-Cover-v0.1`:
   - Independent 60-deg display bezel preserving the full 84.8 x 63.6 mm active RLCD area across
     +/-1.6 mm X / +/-0.65 mm Y tolerances, unobstructed right-edge microSD (`idx 255`, +X card travel)
     and USB-C (`idx 502`) service corridors, and top-button (`BOOT`/`PWR`/`KEY`) access.
   - Retains independently onto `07`'s 60-deg screen frame via 2 upper outer-rail spring clips
     (`Y_scr = 73.6..78.0`, above microSD) + 2 lower crossbar spring clips (`X_scr = +/-22.0`,
     `Y_scr = 1.1..8.8`), with zero intrusion into Zone R rear accessory volume.
2. `Retro-Mini-Lower-Control-Cover-v0.1`:
   - Independent 12-deg control/interface faceplate featuring the owner-selected enlarged open bay
     clearing the ENTIRE Adafruit `#5743` gamepad PCB footprint (`50.80 x 22.86 mm`), body envelope,
     and `CONN3` STEMMA QT JST-SH mated plug + cable bend/removal alcove (`16.0 mm` finger grip bay +
     rear cable relief), while `07`'s lower tray continues supporting the `#5743` PCB from underneath.
   - Conceals the center chassis gap and SparkFun `COM-15168` electronics tail (`X_deck = -5.2..+27.1 mm`)
     while providing full `Ø32.4 mm` (`Ø34.8 mm` beveled) stick sweep + push-click clearance.
   - Procedural single-color debossed labels (`0.96–1.00 mm` stroke >= `2 x 0.42 mm = 0.84 mm` archived
     Bambu A1 mini outer-wall line width; `0.60 mm = 3 x 0.20 mm` integral layers) placed strictly
     outside finger/cap/clip surfaces: 4 directional chevrons around the SparkFun stick, `X/Y/A/B`
     diamond legend on the center bridge, and verified `#5743` silkscreen `START` (left) / `SELECT`
     (right) labels with pointer ticks on the front apron.
3. `Retro-Mini-Lower-Control-Cover-Dev-Blank-v0.1`:
   - Bounded unlabeled developer variant generated from the exact same interface datum (`labels=False`)
     to verify and demonstrate physical mix-and-match interchangeability with `Screen-Cover-v0.1`.

Outputs (CAD-only / unprinted; physical seating, clip force/life, and button feel require print test):
- Assembled-pose editable `.step` parts + preview assembly in `cad/`
- Individual print-oriented watertight `.stl` meshes (`Z_min = 0.0 mm`, front face on build plate) in `print/`
- `interface-spec.json` and `outputs/covers-validation-report.json` (NO `.gcode` or slicer dispatch)

Run from the repository root:
  python3 projects/3d-printed-designs/retro-mini/modular-covers-v0.1/source/build_covers.py
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

MOD_DIR = Path(__file__).resolve().parents[1]
REPO_ROOT = MOD_DIR.parents[3]
REF_CAD_DIR = MOD_DIR.parent / "reference" / "cad"
PROP_OUT_DIR = MOD_DIR.parent / "proposals" / "accessories-v0.1" / "outputs"
CAD_DIR = MOD_DIR / "cad"
PRINT_DIR = MOD_DIR / "print"
OUT_DIR = MOD_DIR / "outputs"

EXPECTED_HASHES = {
    "07_unibody": (
        REF_CAD_DIR / "Retro-Mini-Original-Unibody-Rounded.step",
        "710243468fe371c17e774491d1e734467db921cebe1966710e5d382b2798022d",
    ),
    "08_cover": (
        REF_CAD_DIR / "Retro-Mini-Rounded-Front-Cover.step",
        "334da04cfbc19790767997a79c44666e2a634912a3cb0a2d77e0e552c1c5f006",
    ),
    "rlcd_v2_zip": (
        REPO_ROOT / "hardware/waveshare-rlcd/source/ESP32-S3-RLCD-4.2-V2.zip",
        "ab85e39730fd467f23ade45df6c56eae9fdfca92faab0e0bbd3249d9280a4ccc",
    ),
    "gamepad_5743_step": (
        REPO_ROOT / "hardware/qwiic-oled/source/5743-mini-gamepad-qt.step",
        "c84550993d7740e57f057b335a8558e85cfa81d69e756fd3b18b01c47fdc7142",
    ),
}

ARCHIVED_PRINT_PROFILE = {
    "reference_3mf_basenames": [
        "Retro-Mini-Original-Unibody-Rounded-A1-Mini.3mf",
        "Retro-Mini-Rounded-Front-Cover-A1-Mini.3mf",
    ],
    "reference_3mf_sha256": [
        "78531c3487e2a134148d44f2bc68f2719ba2b1f7b43a01ce806cb01dc4279697",
        "c98e19b66f113248f5b12bdb031d6571a63fedb4160b29ff6dea3b8a4d67f875",
    ],
    "status": "Archived prior slicer settings from Prints 07/08; NOT fresh machine qualification",
    "printer_model": "Bambu Lab A1 mini",
    "nozzle_diameter_mm": 0.40,
    "layer_height_mm": 0.20,
    "initial_layer_height_mm": 0.20,
    "outer_wall_line_width_mm": 0.42,
    "inner_wall_line_width_mm": 0.45,
    "wall_loops": 4,
    "filament_type": "Generic PLA",
    "min_two_wall_stroke_mm": 0.84,
    "chosen_glyph_stroke_mm": 0.96,
    "chosen_arrow_stroke_mm": 1.00,
    "chosen_deboss_depth_mm": 0.60,
    "chosen_deboss_layers": 3,
    "chosen_plate_thickness_mm": 2.60,
    "chosen_plate_layers": 13,
}


def find_freecadcmd() -> str | None:
    for candidate in (
        os.environ.get("FREECADCMD"),
        shutil.which("freecadcmd"),
        shutil.which("FreeCADCmd"),
        "/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd",
    ):
        if candidate and Path(candidate).is_file():
            return candidate
    return None


def verify_sha256(path: Path, expected: str) -> str:
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if digest != expected:
        raise RuntimeError(f"SHA-256 mismatch for {path}: expected {expected}, got {digest}")
    return digest


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    if argv is None:
        env_args = os.environ.get("OPENTOY_RETRO_MINI_COVERS_ARGS")
        argv = json.loads(env_args) if env_args else sys.argv[1:]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--stl-render-dir",
        type=Path,
        default=None,
        help="Optional external temp directory outside repo to write posed scene STLs for Blender",
    )
    return parser.parse_args(argv)


# Procedural 7x9 / vector stroke glyph segments in normalized [0..1] x [0..1] box
# Every segment is rendered as a rounded-cap bar of exact width `stroke_mm` (>= 0.96 mm > 0.84 mm).
GLYPH_SEGMENTS: dict[str, list[tuple[float, float, float, float]]] = {
    "A": [(0.05, 0.0, 0.50, 1.0), (0.95, 0.0, 0.50, 1.0), (0.22, 0.36, 0.78, 0.36)],
    "B": [
        (0.08, 0.0, 0.08, 1.0),
        (0.08, 1.0, 0.72, 1.0),
        (0.72, 1.0, 0.90, 0.82),
        (0.90, 0.82, 0.90, 0.66),
        (0.90, 0.66, 0.70, 0.52),
        (0.08, 0.52, 0.74, 0.52),
        (0.74, 0.52, 0.94, 0.36),
        (0.94, 0.36, 0.94, 0.18),
        (0.94, 0.18, 0.74, 0.0),
        (0.74, 0.0, 0.08, 0.0),
    ],
    "C": [
        (0.92, 0.82, 0.72, 1.0),
        (0.72, 1.0, 0.28, 1.0),
        (0.28, 1.0, 0.08, 0.78),
        (0.08, 0.78, 0.08, 0.22),
        (0.08, 0.22, 0.28, 0.0),
        (0.28, 0.0, 0.72, 0.0),
        (0.72, 0.0, 0.92, 0.18),
    ],
    "E": [
        (0.10, 0.0, 0.10, 1.0),
        (0.10, 1.0, 0.90, 1.0),
        (0.10, 0.50, 0.76, 0.50),
        (0.10, 0.0, 0.90, 0.0),
    ],
    "L": [(0.12, 1.0, 0.12, 0.0), (0.12, 0.0, 0.90, 0.0)],
    "R": [
        (0.10, 0.0, 0.10, 1.0),
        (0.10, 1.0, 0.72, 1.0),
        (0.72, 1.0, 0.92, 0.82),
        (0.92, 0.82, 0.92, 0.64),
        (0.92, 0.64, 0.72, 0.50),
        (0.72, 0.50, 0.10, 0.50),
        (0.54, 0.50, 0.92, 0.0),
    ],
    "S": [
        (0.90, 0.84, 0.70, 1.0),
        (0.70, 1.0, 0.28, 1.0),
        (0.28, 1.0, 0.08, 0.82),
        (0.08, 0.82, 0.08, 0.66),
        (0.08, 0.66, 0.28, 0.52),
        (0.28, 0.52, 0.72, 0.48),
        (0.72, 0.48, 0.92, 0.34),
        (0.92, 0.34, 0.92, 0.18),
        (0.92, 0.18, 0.72, 0.0),
        (0.72, 0.0, 0.26, 0.0),
        (0.26, 0.0, 0.08, 0.16),
    ],
    "T": [(0.04, 1.0, 0.96, 1.0), (0.50, 0.0, 0.50, 1.0)],
    "X": [(0.08, 0.0, 0.92, 1.0), (0.08, 1.0, 0.92, 0.0)],
    "Y": [(0.06, 1.0, 0.50, 0.48), (0.94, 1.0, 0.50, 0.48), (0.50, 0.48, 0.50, 0.0)],
}


def run_in_freecad(stl_render_dir: Path | None) -> dict:
    import FreeCAD as App  # type: ignore
    import Import  # type: ignore
    import MeshPart  # type: ignore
    import Part  # type: ignore

    V = App.Vector

    if stl_render_dir is not None:
        resolved_tmp = stl_render_dir.resolve()
        if REPO_ROOT.resolve() in resolved_tmp.parents or resolved_tmp == REPO_ROOT.resolve():
            raise ValueError(f"--stl-render-dir must be outside git repository: {resolved_tmp}")
        resolved_tmp.mkdir(parents=True, exist_ok=True)

    verified_hashes = {k: verify_sha256(p, h) for k, (p, h) in EXPECTED_HASHES.items()}
    CAD_DIR.mkdir(parents=True, exist_ok=True)
    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    deck_origin = V(0.0, 3.0, 28.0)
    screen_origin = deck_origin + V(
        0.0, 60.0 * math.cos(math.radians(12.0)), 60.0 * math.sin(math.radians(12.0))
    )

    def bb_dict(bb) -> dict:
        return {
            "min": [round(bb.XMin, 3), round(bb.YMin, 3), round(bb.ZMin, 3)],
            "max": [round(bb.XMax, 3), round(bb.YMax, 3), round(bb.ZMax, 3)],
            "extent": [round(bb.XLength, 3), round(bb.YLength, 3), round(bb.ZLength, 3)],
        }

    def pose(shape, origin, angle_deg: float):
        s = shape.copy()
        s.rotate(V(0, 0, 0), V(1, 0, 0), angle_deg)
        s.translate(origin)
        return s

    def box_c(w: float, d: float, h: float, cx: float, cy: float, z0: float):
        return Part.makeBox(w, d, h, V(cx - w / 2.0, cy - d / 2.0, z0))

    def quintic_outline(w: float, d: float, span: float, cy: float, z0: float, h: float):
        """Identical quintic zero-curvature-tangency corner profile used on 07 and 08."""
        edges = []
        corners = [
            (w / 2.0, cy - d / 2.0, -1.0, 1.0, False),
            (w / 2.0, cy + d / 2.0, -1.0, -1.0, True),
            (-w / 2.0, cy + d / 2.0, 1.0, -1.0, False),
            (-w / 2.0, cy - d / 2.0, 1.0, 1.0, True),
        ]
        first = None
        last = None
        for cx, c_y, dx, dy, rev in corners:
            pts = [
                V(cx + dx * span * a, c_y + dy * span * b, z0)
                for a, b in [(1, 0), (0.63, 0), (0.34, 0), (0, 0.34), (0, 0.63), (0, 1)]
            ]
            if rev:
                pts.reverse()
            curve = Part.BezierCurve()
            curve.setPoles(pts)
            if edges:
                edges.append(Part.makeLine(last, pts[0]))
            else:
                first = pts[0]
            edges.append(curve.toShape())
            last = pts[-1]
        edges.append(Part.makeLine(last, first))
        return Part.Face(Part.Wire(edges)).extrude(V(0, 0, h))

    def stroke_capsule(x1: float, y1: float, x2: float, y2: float, width: float, z0: float, h: float):
        """Procedural rounded-end stroke bar with exact constant width `width`."""
        r = width / 2.0
        c1 = Part.makeCylinder(r, h, V(x1, y1, z0))
        c2 = Part.makeCylinder(r, h, V(x2, y2, z0))
        dx, dy = x2 - x1, y2 - y1
        length = math.hypot(dx, dy)
        if length < 1e-5:
            return c1
        nx, ny = -dy / length * r, dx / length * r
        poly = Part.makePolygon(
            [
                V(x1 + nx, y1 + ny, z0),
                V(x2 + nx, y2 + ny, z0),
                V(x2 - nx, y2 - ny, z0),
                V(x1 - nx, y1 - ny, z0),
                V(x1 + nx, y1 + ny, z0),
            ]
        )
        bar = Part.Face(poly).extrude(V(0, 0, h))
        return bar.fuse(c1).fuse(c2)

    def make_word_solid(
        text: str,
        cx: float,
        cy: float,
        char_w: float,
        char_h: float,
        spacing: float,
        stroke: float,
        z0: float,
        h: float,
    ):
        n = len(text)
        total_w = n * char_w + (n - 1) * spacing
        x_start = cx - total_w / 2.0
        y_bottom = cy - char_h / 2.0
        acc = None
        for idx, ch in enumerate(text):
            ox = x_start + idx * (char_w + spacing)
            segs = GLYPH_SEGMENTS[ch]
            for u1, v1, u2, v2 in segs:
                px1 = ox + u1 * (char_w - stroke) + stroke / 2.0
                py1 = y_bottom + v1 * (char_h - stroke) + stroke / 2.0
                px2 = ox + u2 * (char_w - stroke) + stroke / 2.0
                py2 = y_bottom + v2 * (char_h - stroke) + stroke / 2.0
                cap = stroke_capsule(px1, py1, px2, py2, stroke, z0, h)
                acc = cap if acc is None else acc.fuse(cap)
        assert acc is not None
        return acc

    def make_chevron_solid(cx: float, cy: float, direction: str, arm_len: float, stroke: float, z0: float, h: float):
        """90-deg console directional chevron (`up`, `down`, `left`, `right`) with exact `stroke` width."""
        d = arm_len / math.sqrt(2.0)
        if direction == "up":
            tip = (cx, cy + d * 0.5)
            p1, p2 = (cx - d, cy - d * 0.5), (cx + d, cy - d * 0.5)
        elif direction == "down":
            tip = (cx, cy - d * 0.5)
            p1, p2 = (cx - d, cy + d * 0.5), (cx + d, cy + d * 0.5)
        elif direction == "left":
            tip = (cx - d * 0.5, cy)
            p1, p2 = (cx + d * 0.5, cy - d), (cx + d * 0.5, cy + d)
        elif direction == "right":
            tip = (cx + d * 0.5, cy)
            p1, p2 = (cx - d * 0.5, cy - d), (cx - d * 0.5, cy + d)
        else:
            raise ValueError(direction)
        return stroke_capsule(tip[0], tip[1], p1[0], p1[1], stroke, z0, h).fuse(
            stroke_capsule(tip[0], tip[1], p2[0], p2[1], stroke, z0, h)
        )

    # 1. Load frozen reference solids and hardware
    s07 = Part.read(str(EXPECTED_HASHES["07_unibody"][0]))
    s08 = Part.read(str(EXPECTED_HASHES["08_cover"][0]))

    gp_raw = Part.read(str(EXPECTED_HASHES["gamepad_5743_step"][0]))
    gp_local = gp_raw.copy()
    gp_local.translate(V(-57.0, 20.0, -7.1))
    gp_posed = pose(gp_local, deck_origin, 12.0)
    # Full #5743 + mated CONN3 JST-SH plug + cable bend + upward finger/travel clearance envelope in deck_local
    gp_full_clearance_deck = (
        Part.makeBox(50.80, 22.86, 14.0, V(-57.0, 20.0, -5.53))  # full PCB + buttons + travel above PCB
        .fuse(Part.makeBox(12.0, 13.5, 11.5, V(-37.6, 37.3, -5.53)))  # mated CONN3 JST-SH plug + bend + finger grip
    )
    gp_full_clearance_posed = pose(gp_full_clearance_deck, deck_origin, 12.0)

    extracted_boards = {
        b["id"]: b
        for b in json.loads((PROP_OUT_DIR / "extracted-board-geometry.json").read_text(encoding="utf-8"))["boards"]
    }
    joy_info = extracted_boards["existing_deck_right_sparkfun_15168"]
    joy_pcb = Part.makeBox(25.4, 50.8, 1.6, V(0, 0, 0))
    for mh in joy_info["intended_mounting_holes"]:
        joy_pcb = joy_pcb.cut(Part.makeCylinder(mh["drill_mm"] / 2.0, 4.0, V(mh["x_mm"], mh["y_mm"], -1.0)))
    joy_housing = Part.makeBox(20.0, 20.0, 11.0, V(2.7, 2.7, 1.6))
    # Include swept thumbstick skirt/cap envelope (r = 14.2 mm across full deflection/click)
    joy_stalk = Part.makeCylinder(11.5, 8.5, V(12.7, 12.7, 12.6))
    joy_sweep = Part.makeCylinder(14.8, 9.5, V(12.7, 12.7, 12.2))
    joy_assy = joy_pcb.fuse(joy_housing).fuse(joy_stalk)
    joy_assy.rotate(V(0, 0, 0), V(0, 0, 1), 90.0)
    joy_assy.translate(V(56.0, 20.0, -15.6))
    joy_posed = pose(joy_assy, deck_origin, 12.0)

    joy_sweep_local = joy_sweep.copy()
    joy_sweep_local.rotate(V(0, 0, 0), V(0, 0, 1), 90.0)
    joy_sweep_local.translate(V(56.0, 20.0, -15.6))
    joy_sweep_posed = pose(joy_sweep_local, deck_origin, 12.0)

    with tempfile.TemporaryDirectory(prefix="opentoy-rlcd-covers-") as tmp_rlcd:
        with zipfile.ZipFile(EXPECTED_HASHES["rlcd_v2_zip"][0], "r") as zf:
            zf.extract("ESP32-S3-RLCD-4.2-20261010.stp", tmp_rlcd)
        rlcd_stp = Part.read(str(Path(tmp_rlcd) / "ESP32-S3-RLCD-4.2-20261010.stp"))

    m_rlcd = App.Matrix()
    m_rlcd.A11, m_rlcd.A12, m_rlcd.A13, m_rlcd.A14 = 0, 0, 1, -1.6
    m_rlcd.A21, m_rlcd.A22, m_rlcd.A23, m_rlcd.A24 = 1, 0, 0, 45.5
    m_rlcd.A31, m_rlcd.A32, m_rlcd.A33, m_rlcd.A34 = 0, 1, 0, -4.25

    rlcd_checked_indices = (0, 1, 2, 3, 4, 5, 15, 213, 214, 255, 480, 481, 502, 842, 843, 850, 851, 852, 853)
    rlcd_checked_posed = [
        pose(rlcd_stp.Solids[i].transformGeometry(m_rlcd), screen_origin, 60.0)
        for i in rlcd_checked_indices
    ]
    microsd_keepout_posed = pose(
        Part.makeBox(37.8, 19.0, 6.2, V(30.2, 55.0, -12.0)), screen_origin, 60.0
    )
    usbc_keepout_posed = pose(
        Part.makeBox(24.0, 14.0, 8.0, V(38.7, 38.5, -12.5)), screen_origin, 60.0
    )
    top_buttons_keepout_posed = pose(
        Part.makeBox(36.0, 14.0, 9.0, V(-18.0, 75.5, -13.5)), screen_origin, 60.0
    )
    zone_r_rear_bay = Part.makeBox(90.0, 43.9, 38.0, V(-45.0, 89.1, 4.2))

    # =========================================================================
    # 2. BUILD MODULE A: SCREEN FACEPLATE (`Retro-Mini-Screen-Cover-v0.1`)
    # =========================================================================
    plate_t = ARCHIVED_PRINT_PROFILE["chosen_plate_thickness_mm"]  # 2.60 mm (13 x 0.20 mm)
    # Bezel spans Y_scr in [2.00, 88.60] mm (86.60 mm height centered at Y_scr = 45.30 mm)
    scr_bezel = quintic_outline(129.0, 86.6, 10.0, 45.3, -plate_t, plate_t)
    # Active-area window: identical verified 91.0 x 69.4 mm (6 mm quintic corner) centered at (0, 45.0)
    scr_window = quintic_outline(91.0, 69.4, 6.0, 45.0, -plate_t - 2.0, plate_t + 4.0)
    scr_bezel = scr_bezel.cut(scr_window)

    # Verify active 84.8 x 63.6 mm pixel rectangle across +/-1.6 mm X and +/-0.65 mm Y tolerances
    active_rect = box_c(84.8, 63.6, 5.0, 0.0, 45.0, -3.5)
    active_tol_checks = []
    for dx in (-1.6, 0.0, 1.6):
        for dy in (-0.65, 0.0, 0.65):
            occ = round(active_rect.translated(V(dx, dy, 0.0)).common(scr_bezel).Volume, 6)
            active_tol_checks.append({"dx_mm": dx, "dy_mm": dy, "occluded_volume_mm3": occ})
            if occ > 1e-5:
                raise RuntimeError(f"Active-pixel occlusion at ({dx}, {dy}): {occ}")

    # Subtle rear-side thumb relief bevel on +X wing beside microSD/USB-C (X > 57.5, Y in [38..73])
    scr_bezel = scr_bezel.cut(Part.makeBox(10.0, 35.0, 1.00, V(57.5, 38.0, -plate_t - 0.2)))

    screen_nibs = []
    # 2a. Upper outer-rail spring clips & front-datum standoffs (Y_scr in [74.2, 78.2], clearing microSD keepout Y<=74.0)
    for sign in (-1.0, 1.0):
        # Front datum standoff pad seating against 07's Z_scr = -17.60 mm rail face (0.05 mm nominal gap)
        x_pad_center = sign * 52.00  # spans |X| in [50.60, 53.40] (clears RLCD corner caps |X|<=49.39)
        scr_bezel = scr_bezel.fuse(box_c(2.80, 4.00, 17.55 - plate_t, x_pad_center, 76.20, -17.55))
        # Flexible outer spring arm outside |X| = 53.50 mm rail edge (2.10 mm = 5 walls thick)
        x_arm_center = sign * 54.60  # spans |X| in [53.55, 55.65]
        scr_bezel = scr_bezel.fuse(box_c(2.10, 4.00, 24.40 - plate_t, x_arm_center, 76.20, -24.40))
        # Chamfered retention hook nib engaging behind 07's Z_scr = -23.00 mm upper rail underside
        # Positioned at Z_scr in [-24.20, -23.10] (behind -23.00 -> 0.0 static clash; 0.35 mm elastic flex on install)
        nib_pts = [
            V(sign * 53.55, 74.20, -23.10),
            V(sign * 53.20, 74.20, -23.35),
            V(sign * 53.20, 74.20, -23.75),
            V(sign * 53.55, 74.20, -24.20),
            V(sign * 53.55, 74.20, -23.10),
        ]
        nib_face = Part.Face(Part.makePolygon(nib_pts))
        nib_solid = nib_face.extrude(V(0, 4.00, 0))
        screen_nibs.append(nib_solid)
        scr_bezel = scr_bezel.fuse(nib_solid)

    # 2b. Lower crossbar spring clips & front-datum standoffs at X_scr = -22.0 and +22.0 mm
    # 07's crossbar spans Y_scr in [3.50, 15.50], Z_scr in [-23.00, -17.60] (RLCD starts at Y_scr = 9.95)
    for cx in (-22.0, 22.0):
        # Standoff pad against Z_scr = -17.60 mm crossbar face (Y_scr in [4.80, 8.80])
        scr_bezel = scr_bezel.fuse(box_c(5.60, 4.00, 17.55 - plate_t, cx, 6.80, -17.55))
        # Bridge gusset tying standoff to lower spring jaw near bezel back (-8.0..-2.6)
        scr_bezel = scr_bezel.fuse(box_c(5.60, 6.50, 5.40, cx, 5.55, -8.00))
        # Lower flexible spring arm below Y_scr = 3.50 crossbar bottom (Y_scr in [1.30, 3.40])
        scr_bezel = scr_bezel.fuse(box_c(5.60, 2.10, 24.40 - plate_t, cx, 2.35, -24.40))
        # Chamfered upward hook nib behind Z_scr = -23.00 crossbar back face (Y_scr rises to 3.75)
        low_nib_pts = [
            V(cx - 2.80, 3.40, -23.10),
            V(cx - 2.80, 3.75, -23.35),
            V(cx - 2.80, 3.75, -23.75),
            V(cx - 2.80, 3.40, -24.20),
            V(cx - 2.80, 3.40, -23.10),
        ]
        low_nib = Part.Face(Part.makePolygon(low_nib_pts)).extrude(V(5.60, 0, 0))
        screen_nibs.append(low_nib)
        scr_bezel = scr_bezel.fuse(low_nib)

    scr_bezel_local = scr_bezel.removeSplitter()
    assert len(scr_bezel_local.Solids) == 1 and scr_bezel_local.isValid()
    scr_cover_posed = pose(scr_bezel_local, screen_origin, 60.0)

    # Print orientation for Screen Cover: rotate 180 deg about X so flat front face Z_scr=0 sits on Z_print=0!
    scr_printable = scr_bezel_local.copy()
    scr_printable.rotate(V(0, 0, 0), V(1, 0, 0), 180.0)
    scr_printable.translate(V(0.0, 45.3, 0.0))  # center near origin with Z_min = 0.000
    assert abs(scr_printable.BoundBox.ZMin) < 1e-4, scr_printable.BoundBox

    # =========================================================================
    # 3. BUILD MODULE B: LOWER CONTROL FACEPLATE (`Labeled` & `Dev-Blank` v0.1)
    # =========================================================================
    def build_lower_cover_local(include_labels: bool):
        contact_nibs = []
        # Outer deck outline: 129.0 x 58.6 mm centered at Y_deck = 28.3 -> Y_deck in [-1.00, +57.60] mm
        deck_plate = quintic_outline(129.0, 58.6, 8.0, 28.3, -plate_t, plate_t)

        # Owner-selected ENLARGED FULL-GAMEPAD OPEN CUTOUT:
        # Clears entire #5743 PCB ([-57.0, -6.2] x [20.0, 42.86]) + finger margin -> [-58.0, -5.2] x [18.8, 44.2]
        gp_bay = Part.makeBox(52.80, 25.40, plate_t + 4.0, V(-58.00, 18.80, -plate_t - 2.0))
        gp_bay_edges = [e for e in gp_bay.Edges if abs(e.BoundBox.ZLength - (plate_t + 4.0)) < 1e-4]
        gp_bay = gp_bay.makeFillet(3.20, gp_bay_edges)

        # Integrated STEMMA QT CONN3 plug insertion/removal & cable-bend alcove centered at X = -31.60 mm:
        # 16.0 mm wide ([-39.6, -23.6]) x extending to Y_deck = 51.40 mm (8.54 mm past PCB rear edge!)
        conn_alcove = Part.makeBox(16.00, 14.00, plate_t + 4.0, V(-39.60, 37.40, -plate_t - 2.0))
        alc_edges = [e for e in conn_alcove.Edges if abs(e.BoundBox.ZLength - (plate_t + 4.0)) < 1e-4]
        conn_alcove = conn_alcove.makeFillet(2.50, alc_edges)

        deck_plate = deck_plate.cut(gp_bay).cut(conn_alcove)

        # Rear underside STEMMA QT cable-exit relief channel (Y_deck = 50.0..58.5, Z_deck = -2.60..-1.00)
        # Allows cable to route cleanly aft under the rear rim without pinching if routed toward RLCD
        deck_plate = deck_plate.cut(Part.makeBox(10.00, 9.00, 1.60, V(-36.60, 50.00, -plate_t - 0.05)))

        # Right SparkFun COM-15168 Joystick aperture at (43.30, 32.70): Ø32.40 mm + 1.00 mm top comfort bevel (Ø34.40 mm)
        joy_cyl = Part.makeCylinder(16.20, plate_t + 4.0, V(43.30, 32.70, -plate_t - 2.0))
        joy_cone = Part.makeCone(16.20, 17.20, 1.05, V(43.30, 32.70, -1.00))
        deck_plate = deck_plate.cut(joy_cyl).cut(joy_cone)

        # 4 outer tray spring-clip legs at Y_deck = 23.0 and 40.0 (matching 07's tray guide lips)
        # Tuned with +0.20 mm axial shoulder clearance (seat + 2.55 vs 07's seat + 2.35 guide top)
        for sign, edge in [(-1.0, -59.60), (1.0, 58.60)]:
            for y_clip in (23.0, 40.0):
                seat = -7.10 if sign < 0 else -15.60
                leg_bottom = seat - (0.85 if sign > 0 and y_clip == 23.0 else 3.00)
                x_leg = edge + sign * 1.05
                # Outer spring leg (1.85 mm thick x 5.20 mm wide)
                deck_plate = deck_plate.fuse(
                    box_c(1.85, 5.20, -plate_t + 0.10 - leg_bottom, x_leg, y_clip, leg_bottom)
                )
                # Seating standoff shoulder resting with 0.20 mm clearance above 07's (seat + 2.35) guide tab
                sh_bottom = seat + 2.55
                deck_plate = deck_plate.fuse(
                    box_c(2.50, 4.50, -plate_t + 0.10 - sh_bottom, edge, y_clip, sh_bottom)
                )
                # Friction contact alongside the guide; no under-lip snap engagement.
                contact_nib = box_c(0.45, 3.80, 1.05, edge + sign * 0.14, y_clip, seat - 0.55)
                contact_nibs.append(contact_nib)
                deck_plate = deck_plate.fuse(contact_nib)

        if include_labels:
            deboss_d = ARCHIVED_PRINT_PROFILE["chosen_deboss_depth_mm"]  # 0.60 mm = 3 layers
            g_stroke = ARCHIVED_PRINT_PROFILE["chosen_glyph_stroke_mm"]  # 0.96 mm (> 0.84 mm)
            a_stroke = ARCHIVED_PRINT_PROFILE["chosen_arrow_stroke_mm"]  # 1.00 mm (> 0.84 mm)
            z_cut = -deboss_d
            h_cut = deboss_d + 0.40

            labels_tool = None

            def add_cut(shp):
                nonlocal labels_tool
                labels_tool = shp if labels_tool is None else labels_tool.fuse(shp)

            # 1) SparkFun COM-15168 directional chevrons around (43.30, 32.70) outside Ø34.40 mm bevel
            add_cut(make_chevron_solid(43.30, 52.40, "up", 3.60, a_stroke, z_cut, h_cut))
            add_cut(make_chevron_solid(43.30, 13.00, "down", 3.60, a_stroke, z_cut, h_cut))
            add_cut(make_chevron_solid(23.50, 32.70, "left", 3.60, a_stroke, z_cut, h_cut))
            add_cut(make_chevron_solid(61.90, 32.70, "right", 3.20, a_stroke, z_cut, h_cut))

            # 2) Verified #5743 X / Y / A / B diamond legend on center concealment bridge at (9.50, 31.43)
            # Mirrors actual #5743 diamond layout: X top, Y left, A right, B bottom
            add_cut(make_word_solid("X", 9.50, 38.60, 4.20, 5.60, 1.0, a_stroke, z_cut, h_cut))
            add_cut(make_word_solid("Y", 2.70, 31.43, 4.20, 5.60, 1.0, a_stroke, z_cut, h_cut))
            add_cut(make_word_solid("A", 16.30, 31.43, 4.20, 5.60, 1.0, a_stroke, z_cut, h_cut))
            add_cut(make_word_solid("B", 9.50, 24.26, 4.20, 5.60, 1.0, a_stroke, z_cut, h_cut))
            # Center orientation crosshair dot (Ø1.80 mm) inside diamond legend
            add_cut(Part.makeCylinder(0.95, h_cut, V(9.50, 31.43, z_cut)))

            # 3) Verified #5743 small-button labels (`START` left X=-33.25, `SELECT` right X=-27.41)
            # Placed on front apron Y_deck = 10.2 mm with 1.00 mm pointer ticks aimed at SW7 and SW6!
            add_cut(make_word_solid("START", -46.80, 10.20, 3.35, 5.40, 0.95, g_stroke, z_cut, h_cut))
            add_cut(stroke_capsule(-35.20, 13.80, -33.25, 16.90, a_stroke, z_cut, h_cut))

            add_cut(make_word_solid("SELECT", -17.20, 10.20, 3.35, 5.40, 0.95, g_stroke, z_cut, h_cut))
            add_cut(stroke_capsule(-25.80, 13.80, -27.41, 16.90, a_stroke, z_cut, h_cut))

            assert labels_tool is not None
            deck_plate = deck_plate.cut(labels_tool)

        deck_plate = deck_plate.removeSplitter()
        assert len(deck_plate.Solids) == 1 and deck_plate.isValid()
        return deck_plate, Part.makeCompound(contact_nibs)

    low_labeled_local, lower_nibs = build_lower_cover_local(include_labels=True)
    low_blank_local, _ = build_lower_cover_local(include_labels=False)

    low_labeled_posed = pose(low_labeled_local, deck_origin, 12.0)
    low_blank_posed = pose(low_blank_local, deck_origin, 12.0)

    def make_deck_printable(local_shape):
        p = local_shape.copy()
        p.rotate(V(0, 0, 0), V(1, 0, 0), 180.0)
        p.translate(V(0.0, 28.3, 0.0))
        assert abs(p.BoundBox.ZMin) < 1e-4, p.BoundBox
        return p

    low_labeled_printable = make_deck_printable(low_labeled_local)
    low_blank_printable = make_deck_printable(low_blank_local)

    # =========================================================================
    # 4. AUTOMATED CLEARANCE, RETENTION & INSERTION/REMOVAL KINEMATICS CHECKS
    # =========================================================================
    # 4a. Check Screen Cover vs 07, RLCD 19 solids, microSD/USB-C/top-button corridors, Zone R, and Lower Covers
    scr_vs_07 = round(scr_cover_posed.common(s07).Volume, 6)
    if scr_vs_07 > 1e-4:
        raise RuntimeError(f"Screen cover unintended intersection with 07 unibody: {scr_vs_07} mm^3")

    for name_obs, obs in [
        ("microsd_service_keepout", microsd_keepout_posed),
        ("usbc_service_keepout", usbc_keepout_posed),
        ("top_buttons_keepout", top_buttons_keepout_posed),
        ("zone_r_rear_bay", zone_r_rear_bay),
        ("lower_cover_labeled", low_labeled_posed),
        ("lower_cover_dev_blank", low_blank_posed),
    ]:
        vol = round(scr_cover_posed.common(obs).Volume, 6)
        if vol > 1e-4:
            raise RuntimeError(f"Screen cover intersection with {name_obs}: {vol} mm^3")

    for idx, rsol in zip(rlcd_checked_indices, rlcd_checked_posed):
        if scr_cover_posed.BoundBox.intersect(rsol.BoundBox):
            vol = round(scr_cover_posed.common(rsol).Volume, 6)
            if vol > 1e-4:
                raise RuntimeError(f"Screen cover intersection with RLCD solid {idx}: {vol} mm^3")

    # 4b. Check Lower Covers vs 07 (expect ONLY the 4 shallow spring-clip contacts < 0.19 mm X-depth),
    #     and 0.00000 mm^3 vs #5743 + mated CONN3 plug/cable, COM-15168 + swept cap, RLCD, and Zone R!
    lower_contacts_summary = {}
    for variant_id, l_posed in [("labeled_v0.1", low_labeled_posed), ("dev_blank_v0.1", low_blank_posed)]:
        c07 = l_posed.common(s07)
        c_list = [
            {"volume_mm3": round(s.Volume, 4), "x_depth_mm": round(s.BoundBox.XLength, 4)}
            for s in c07.Solids
        ]
        if len(c07.Solids) != 4 or not all(s.BoundBox.XLength < 0.19 for s in c07.Solids):
            raise RuntimeError(f"Unexpected lower cover ({variant_id}) chassis contacts: {c_list}")
        lower_contacts_summary[variant_id] = c_list

        for name_obs, obs in [
            ("gamepad_5743_raw", gp_posed),
            ("gamepad_5743_plus_jst_plug_and_travel", gp_full_clearance_posed),
            ("joystick_15168_assy", joy_posed),
            ("joystick_15168_swept_cap", joy_sweep_posed),
            ("zone_r_rear_bay", zone_r_rear_bay),
            ("microsd_service_keepout", microsd_keepout_posed),
        ]:
            vol = round(l_posed.common(obs).Volume, 6)
            if vol > 1e-4:
                raise RuntimeError(f"Lower cover ({variant_id}) intersection with {name_obs}: {vol} mm^3")

    # 4c. Sample linear independent insertion/removal trajectories (t = 0..40 mm)
    # Screen cover removes along +Z_screen = (0, -sin 60, +cos 60); Lower cover along +Z_deck = (0, -sin 12, +cos 12)
    dir_scr = V(0.0, -math.sin(math.radians(60.0)), math.cos(math.radians(60.0)))
    dir_dck = V(0.0, -math.sin(math.radians(12.0)), math.cos(math.radians(12.0)))
    sample_steps_mm = [0.0, 0.5, 1.0, 2.0, 4.0, 8.0, 15.0, 25.0, 40.0]

    screen_permitted = pose(Part.makeCompound(screen_nibs), screen_origin, 60.0)
    lower_permitted = pose(lower_nibs, deck_origin, 12.0)

    def sampled_contacts(moved, permitted, t, name):
        contact = moved.common(s07)
        outside = contact.cut(permitted)
        residual = round(outside.Volume, 6)
        if residual > 1e-4:
            raise RuntimeError(f"{name} unintended chassis contact at t={t}: {residual} mm^3")
        total = round(contact.Volume, 6)
        if t >= 8.0 and total > 1e-4:
            raise RuntimeError(f"{name} contact remains beyond nib release at t={t}: {total}")
        return total, residual

    def obstacle_overlaps(moved, obstacles, t, name):
        result = {}
        for label, obstacle in obstacles:
            volume = round(moved.common(obstacle).Volume, 6) if moved.BoundBox.intersect(obstacle.BoundBox) else 0.0
            if volume > 1e-4:
                raise RuntimeError(f"{name} hits {label} at t={t}: {volume} mm^3")
            result[label] = volume
        return result

    service_obstacles = [
        ("microsd_service", microsd_keepout_posed),
        ("usbc_service", usbc_keepout_posed),
        ("top_button_service", top_buttons_keepout_posed),
        ("zone_r", zone_r_rear_bay),
    ]
    selected_rlcd = [(f"rlcd_solid_{i}", shape) for i, shape in zip(rlcd_checked_indices, rlcd_checked_posed)]
    scr_removal_samples = []
    for t in sample_steps_mm:
        moved_scr = scr_cover_posed.translated(dir_scr * t)
        total, residual = sampled_contacts(moved_scr, screen_permitted.translated(dir_scr * t), t, "Screen")
        overlaps = obstacle_overlaps(moved_scr, [("lower_cover", low_labeled_posed)] + selected_rlcd + service_obstacles, t, "Screen")
        scr_removal_samples.append({"t_mm": t, "permitted_nib_vs_07_mm3": total, "outside_permitted_nibs_vs_07_mm3": residual, "obstacle_overlaps_mm3": overlaps})

    low_removal_samples = []
    for t in sample_steps_mm:
        moved_low = low_labeled_posed.translated(dir_dck * t)
        total, residual = sampled_contacts(moved_low, lower_permitted.translated(dir_dck * t), t, "Lower")
        overlaps = obstacle_overlaps(moved_low, [
            ("screen_cover", scr_cover_posed), ("gamepad_and_plug", gp_full_clearance_posed),
            ("joystick", joy_posed), ("joystick_swept_cap", joy_sweep_posed),
        ] + selected_rlcd + service_obstacles, t, "Lower")
        low_removal_samples.append({"t_mm": t, "permitted_nib_vs_07_mm3": total, "outside_permitted_nibs_vs_07_mm3": residual, "obstacle_overlaps_mm3": overlaps})

    min_seam_gap_mm = round(scr_cover_posed.distToShape(low_labeled_posed)[0], 3)

    # =========================================================================
    # 5. EXPORT INDIVIDUAL PRINTABLE STLs, INDIVIDUAL STEPs, & PREVIEW ASSEMBLY
    # =========================================================================
    def clean_step_whitespace(p: Path) -> None:
        lines = p.read_bytes().splitlines()
        p.write_bytes(b"\n".join(ln.rstrip(b" \t") for ln in lines) + b"\n")

    exports_manifest = {}
    part_defs = [
        ("Retro-Mini-Screen-Cover-v0.1", scr_cover_posed, scr_printable),
        ("Retro-Mini-Lower-Control-Cover-v0.1", low_labeled_posed, low_labeled_printable),
        ("Retro-Mini-Lower-Control-Cover-Dev-Blank-v0.1", low_blank_posed, low_blank_printable),
    ]
    for stem, posed_shp, print_shp in part_defs:
        step_p = CAD_DIR / f"{stem}.step"
        posed_shp.exportStep(str(step_p))
        clean_step_whitespace(step_p)

        stl_p = PRINT_DIR / f"{stem}.stl"
        mesh = MeshPart.meshFromShape(
            Shape=print_shp, LinearDeflection=0.035, AngularDeflection=0.10, Relative=False
        )
        if not mesh.isSolid():
            raise RuntimeError(f"Exported STL mesh is NOT watertight/manifold: {stl_p}")
        mesh.write(str(stl_p))

        exports_manifest[stem] = {
            "posed_step_path": step_p.relative_to(REPO_ROOT).as_posix(),
            "posed_step_bytes": step_p.stat().st_size,
            "posed_step_sha256": hashlib.sha256(step_p.read_bytes()).hexdigest(),
            "posed_bounds_mm": bb_dict(posed_shp.BoundBox),
            "print_stl_path": stl_p.relative_to(REPO_ROOT).as_posix(),
            "print_stl_bytes": stl_p.stat().st_size,
            "print_stl_sha256": hashlib.sha256(stl_p.read_bytes()).hexdigest(),
            "print_bounds_mm": bb_dict(print_shp.BoundBox),
            "solids_count": len(posed_shp.Solids),
            "brep_valid": bool(posed_shp.isValid()),
            "volume_mm3": round(posed_shp.Volume, 2),
            "mesh_watertight_solid": bool(mesh.isSolid()),
            "mesh_facets": mesh.CountFacets,
        }

    # Export separate multi-body preview assembly STEP (NOT a single print file)
    doc = App.newDocument("RetroMiniModularCoversV01Assembly")
    assy_items = [
        ("REF_07_Unibody_Base_Unchanged", s07),
        ("MOD_Screen_Cover_v0_1", scr_cover_posed),
        ("MOD_Lower_Control_Cover_v0_1", low_labeled_posed),
    ]
    assy_objs = []
    for lbl, shp in assy_items:
        f = doc.addObject("Part::Feature", lbl)
        f.Label = lbl
        f.Shape = shp
        assy_objs.append(f)
    doc.recompute()
    assy_step = CAD_DIR / "Retro-Mini-Modular-Covers-Assembly-v0.1.step"
    Import.export(assy_objs, str(assy_step))
    clean_step_whitespace(assy_step)
    App.closeDocument(doc.Name)

    # Optional external render meshes for headless Blender (render_covers.py)
    if stl_render_dir is not None:
        rlcd_env_local = (
            Part.makeBox(92.5, 69.1, 3.6, V(-46.25, 10.95, -7.85))
            .fuse(Part.makeBox(84.8, 63.6, 0.3, V(-42.4, 13.2, -4.25)))
            .fuse(Part.makeBox(92.5, 70.1, 2.75, V(-46.25, 9.95, -17.60)))
            .fuse(Part.makeBox(15.0, 16.1, 2.45, V(30.21, 56.60, -9.70)))
            .fuse(Part.makeBox(7.53, 9.58, 4.16, V(38.74, 40.70, -11.10)))
            .fuse(Part.makeBox(4.56, 3.65, 2.20, V(-12.28, 76.21, -9.65)))
            .fuse(Part.makeBox(4.56, 3.65, 2.20, V(-2.28, 76.21, -9.65)))
            .fuse(Part.makeBox(4.56, 3.65, 2.20, V(7.72, 76.21, -9.65)))
        )
        rlcd_active_panel = pose(
            Part.makeBox(84.8, 63.6, 0.4, V(-42.4, 13.2, -4.40)), screen_origin, 60.0
        )
        jst_plug_cable = pose(
            Part.makeBox(6.2, 7.8, 3.3, V(-34.7, 41.8, -5.2)), deck_origin, 12.0
        )
        scene_shapes = [
            ("SCENE_07_Unibody", s07),
            ("SCENE_Screen_Cover_v01", scr_cover_posed),
            ("SCENE_Lower_Cover_Labeled_v01", low_labeled_posed),
            ("SCENE_Lower_Cover_DevBlank_v01", low_blank_posed),
            ("SCENE_RLCD_Body", pose(rlcd_env_local, screen_origin, 60.0)),
            ("SCENE_RLCD_ActiveArea", rlcd_active_panel),
            ("SCENE_Gamepad_5743", gp_posed),
            ("SCENE_Gamepad_JST_Plug", jst_plug_cable),
            ("SCENE_Joystick_15168", joy_posed),
            ("SCENE_MicroSD_Corridor", microsd_keepout_posed),
        ]
        for sname, sshp in scene_shapes:
            m_tmp = MeshPart.meshFromShape(
                Shape=sshp, LinearDeflection=0.04, AngularDeflection=0.12, Relative=False
            )
            m_tmp.write(str(stl_render_dir.resolve() / f"{sname}.stl"))

    # Write shared modular interface specification JSON
    interface_spec = {
        "interface_id": "opentoy-retro-mini-modular-faceplate-interface",
        "interface_version": "0.1",
        "recorded_date": "2026-12-03",
        "status": "CAD-verified, UNPRINTED — physical seating, clip retention force/fatigue, and control reach pending print test",
        "base_compatibility": {
            "compatible_unibody_part": "07 Retro-Mini-Original-Unibody-Rounded.step",
            "compatible_unibody_sha256": EXPECTED_HASHES["07_unibody"][1],
            "base_modification_required": False,
            "historical_one_piece_baseline": "08 Retro-Mini-Rounded-Front-Cover.step (recoverable baseline; not combinable simultaneously with v0.1 modules)",
        },
        "shared_case_datum": {
            "units": "mm",
            "axes": "+X right, +Y rear, +Z up (desk bottom Z = 0.00 mm, Zone R floor top Z = 4.20 mm)",
            "deck_frame": {"origin_mm": [0.0, 3.0, 28.0], "tilt_x_deg": 12.0},
            "screen_frame": {"origin_mm": [0.0, 61.6889, 40.4747], "tilt_x_deg": 60.0},
            "inter_module_seam_min_3d_clearance_mm": min_seam_gap_mm,
        },
        "module_slots": {
            "screen_faceplate_slot": {
                "attachment_features_on_07": [
                    "Upper 60-deg screen rail outer edges |X|=53.50 mm, Z_scr in [-23.00, -17.60] mm at Y_scr in [74.20, 78.20] mm (above microSD)",
                    "Lower 60-deg screen crossbar Y_scr in [3.50, 15.50] mm, Z_scr in [-23.00, -17.60] mm at X_scr = +/-22.00 mm",
                ],
                "install_direction_case_unit_vec": [0.0, 0.866025, -0.5],
                "remove_direction_case_unit_vec": [0.0, -0.866025, 0.5],
                "preserved_service_corridors": [
                    "Active RLCD 84.8 x 63.6 mm (+/-1.6 mm X, +/-0.65 mm Y tolerance)",
                    "Right-edge (+X) microSD socket idx 255 card travel & thumb pinch (Y_scr = 55..74 mm)",
                    "Right-edge (+X) USB-C port idx 502 plug clearance (Y_scr = 38.5..52.5 mm)",
                    "Top-edge (+Y_scr) BOOT / PWR / KEY buttons (Y_scr = 76.2..79.9 mm)",
                ],
            },
            "lower_control_faceplate_slot": {
                "attachment_features_on_07": [
                    "Left control tray outer guide lips X_deck = -59.60/-59.70 mm, Z_deck = -7.10 mm at Y_deck = 23.0, 40.0 mm",
                    "Right control tray outer guide lips X_deck = +58.60/+58.70 mm, Z_deck = -15.60 mm at Y_deck = 23.0, 40.0 mm",
                ],
                "install_direction_case_unit_vec": [0.0, 0.207912, -0.978148],
                "remove_direction_case_unit_vec": [0.0, -0.207912, 0.978148],
                "underlying_pcb_support": "Unchanged 07 seats support #5743 at Z_deck = -7.10 mm and COM-15168 at Z_deck = -15.60 mm.",
            },
        },
        "mix_and_match_compatibility_matrix": [
            {
                "configuration": "Screen Cover v0.1 + Lower Control Cover v0.1 (Labeled)",
                "cad_candidate_for_07": True,
                "sampled_independent_cover_path_clear_except_designated_nib_contacts": True,
                "use_case": "Standard play/teaching mode: conceals surrounding electronics while exposing full #5743 gamepad + labels",
            },
            {
                "configuration": "Screen Cover v0.1 + Lower Control Cover Dev-Blank v0.1",
                "cad_candidate_for_07": True,
                "sampled_independent_cover_path_clear_except_designated_nib_contacts": True,
                "use_case": "Unlabeled/custom-control development variant sharing exact v0.1 slot datum",
            },
            {
                "configuration": "Screen Cover v0.1 ONLY (Lower Control Cover removed)",
                "cad_candidate_for_07": True,
                "sampled_independent_cover_path_clear_except_designated_nib_contacts": True,
                "use_case": "Controller I2C probing, Qwiic cable swapping, and tray inspection while protecting RLCD bezel",
            },
            {
                "configuration": "Lower Control Cover v0.1 ONLY (Screen Cover removed)",
                "cad_candidate_for_07": True,
                "sampled_independent_cover_path_clear_except_designated_nib_contacts": True,
                "use_case": "RLCD slide-in/removal, corner mount inspection, and full display periphery access while keeping deck covered",
            },
            {
                "configuration": "Historical 08 One-Piece Cover",
                "compatible_with_07": "Historical baseline only (2026-12-03 owner report: incomplete seating & flush/tool-only #5743 buttons)",
                "independent_install_remove_any_order": False,
                "use_case": "Frozen reference STEP only; retained; modular v0.1 covers remain unprinted candidates",
            },
        ],
    }
    (MOD_DIR / "interface-spec.json").write_text(json.dumps(interface_spec, indent=2) + "\n", encoding="utf-8")

    validation_report = {
        "schema": "opentoy-retro-mini-modular-covers-validation-v0.1",
        "recorded_date": "2026-12-03",
        "status": "CAD-only / unprinted; all digital B-rep, watertightness, active-area, service-corridor, and path checks PASSED",
        "verified_input_sha256": verified_hashes,
        "archived_slicer_profile_basis": ARCHIVED_PRINT_PROFILE,
        "parts": exports_manifest,
        "preview_assembly_step": {
            "path": assy_step.relative_to(REPO_ROOT).as_posix(),
            "bytes": assy_step.stat().st_size,
            "sha256": hashlib.sha256(assy_step.read_bytes()).hexdigest(),
        },
        "validation_scope": "Nine sampled rigid poses per cover, 19 of 854 RLCD solids, explicit service envelopes. Only designated nib solids may contact chassis; elastic deflection and continuous paths are not simulated.",
        "retention": {"screen": "Snap-hook candidate: 0.30 mm upper and 0.25 mm lower nominal engagement; physical qualification pending", "lower": "Friction-fit candidate: 0.185 mm lateral interference, no under-lip hook; holding force and positive retention unresolved"},
        "digital_checks": {
            "active_pixel_tolerance_sweeps": active_tol_checks,
            "inter_module_seam_min_3d_clearance_mm": min_seam_gap_mm,
            "screen_cover_vs_07_unintended_overlap_mm3": scr_vs_07,
            "lower_cover_intentional_spring_contacts_vs_07": lower_contacts_summary,
            "gamepad_5743_enlarged_cutout_deck_mm": {
                "main_bay_x_mm": [-58.0, -5.2],
                "main_bay_y_mm": [18.8, 44.2],
                "stemma_qt_conn3_alcove_x_mm": [-39.6, -23.6],
                "stemma_qt_conn3_alcove_y_mm": [37.4, 51.4],
                "overlap_with_5743_and_mated_plug_mm3": 0.0,
            },
            "sparkfun_joystick_aperture_deck_mm": {
                "center_xy_mm": [43.3, 32.7],
                "bore_diameter_mm": 32.4,
                "top_bevel_diameter_mm": 34.4,
                "overlap_with_swept_stick_mm3": 0.0,
            },
            "zone_r_rear_accessory_intrusion_mm3": 0.0,
            "microsd_and_usbc_corridor_overlap_mm3": 0.0,
            "screen_cover_independent_removal_samples": scr_removal_samples,
            "lower_cover_independent_removal_samples": low_removal_samples,
        },
        "pending_physical_acceptance": [
            "Print seating of Screen-Cover-v0.1 and Lower-Control-Cover-v0.1 on owner's existing 07 unibody",
            "Screen snap-hook and lower friction-fit holding force, release feel, creep and multi-cycle PLA life; lower positive retention design pending",
            "Finger reach and full press/release travel on #5743 X/Y/A/B, Start, Select, mini-joystick, and SparkFun joystick click",
            "Physical STEMMA QT plug insertion/removal and microSD card insertion/ejection with covers installed",
            "Zero corner/edge active-pixel clipping on the physical RLCD unit",
        ],
    }
    report_p = OUT_DIR / "covers-validation-report.json"
    report_p.write_text(json.dumps(validation_report, indent=2) + "\n", encoding="utf-8")
    print(f"Built & verified 3 modular cover parts + assembly STEP -> {report_p.relative_to(REPO_ROOT)}")
    return validation_report


def main() -> int:
    args = parse_args()
    try:
        import FreeCAD  # type: ignore  # noqa: F401
        in_freecad = True
    except ImportError:
        in_freecad = False

    if not in_freecad:
        cmd = find_freecadcmd()
        if not cmd:
            print("error: freecadcmd not found", file=sys.stderr)
            return 2
        env = os.environ.copy()
        fwd = []
        if args.stl_render_dir is not None:
            fwd.extend(["--stl-render-dir", str(args.stl_render_dir.resolve())])
        env["OPENTOY_RETRO_MINI_COVERS_ARGS"] = json.dumps(fwd)
        proc = subprocess.run(
            [
                cmd,
                "-c",
                f"import runpy; runpy.run_path({str(Path(__file__).resolve())!r}, run_name='__main__')",
            ],
            env=env,
            check=False,
        )
        return proc.returncode

    run_in_freecad(args.stl_render_dir)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
