#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Headless Blender 5.x + exact orthographic SVG/PNG callout renderer for Retro Mini Modular Faceplates v0.1.

Renders four 1200x1200 Cycles studio views (plus `*-annotated.svg` and `*-annotated.png` overlays) in `outputs/`:
1. `01-assembled-modular-covers` — Both v0.1 modules installed on unchanged 07 base with hardware & SD corridor
2. `02-separated-exploded-modules` — Screen & Lower covers translated along their exact independent removal vectors
3. `03-interchangeable-configurations` — 3-up studio comparison: Screen-Only, Control-Only, and Dev-Blank Mix
4. `04-lower-cover-cutout-and-labels` — Normal-to-deck close-up of enlarged #5743 bay, JST-SH alcove, and >=0.96 mm labels

Run from the repository root:
  python3 projects/3d-printed-designs/retro-mini/modular-covers-v0.1/source/render_covers.py
"""
from __future__ import annotations

import base64
import html
import json
import math
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

MOD_DIR = Path(__file__).resolve().parents[1]
REPO_ROOT = MOD_DIR.parents[3]
OUT_DIR = MOD_DIR / "outputs"
BUILD_SCRIPT = MOD_DIR / "source" / "build_covers.py"

W_PX, H_PX = 1200, 1200

VIEWS = [
    {
        "id": "01-assembled-modular-covers",
        "mode": "assembled",
        "title": "RETRO MINI MODULAR COVERS v0.1 — ASSEMBLED ON UNCHANGED 07 BASE",
        "subtitle": "Two independent cover candidates: Screen Faceplate (60°) + Lower Control Faceplate (12°) with full #5743 cutout.",
        "cam_pos": [165.0, -235.0, 185.0],
        "cam_look": [0.0, 58.0, 54.0],
        "cam_up": [0.0, 0.0, 1.0],
        "ortho_scale": 236.0,
        "callouts": [
            {
                "pt": [0.0, 84.0, 82.0],
                "box": [18, 120],
                "tag": "SCREEN FACEPLATE MODULE (v0.1)",
                "detail": "91.0x69.4 window clears 84.8x63.6 active RLCD",
                "color": "#1d6fb8",
            },
            {
                "pt": [52.0, 101.5, 92.0],
                "box": [846, 150],
                "tag": "RIGHT-EDGE microSD & USB-C CLEAR",
                "detail": "Socket idx 255 +X card travel unobstructed",
                "color": "#7b3fa0",
            },
            {
                "pt": [0.0, 61.0, 41.0],
                "box": [846, 360],
                "tag": "4.02 mm INDEPENDENT SEAM GAP",
                "detail": "Independent paths sampled; physical test pending",
                "color": "#334155",
            },
            {
                "pt": [43.3, 35.0, 35.0],
                "box": [846, 940],
                "tag": "SPARKFUN JOYSTICK + ARROWS",
                "detail": "Ø32.4/34.4 beveled opening + 1.0 mm chevrons",
                "color": "#7f1d1d",
            },
            {
                "pt": [-31.6, 34.0, 34.0],
                "box": [18, 940],
                "tag": "ENLARGED #5743 FULL-MODULE BAY",
                "detail": "52.8x25.4 bay + 16x14 JST-SH plug alcove",
                "color": "#1b7f5a",
            },
            {
                "pt": [-46.0, 14.0, 30.0],
                "box": [432, 1065],
                "tag": "VERIFIED SILKSCREEN LABELS",
                "detail": "START / SELECT + X/Y/A/B (>=0.96 mm stroke)",
                "color": "#c95f0c",
            },
        ],
    },
    {
        "id": "02-separated-exploded-modules",
        "mode": "exploded",
        "title": "RETRO MINI MODULAR COVERS v0.1 — SEPARATED / EXPLODED PATHS",
        "subtitle": "Screen module translates along +Z_screen (38 mm); Lower module lifts along +Z_deck (34 mm). 07 seats stay intact.",
        "cam_pos": [185.0, -255.0, 205.0],
        "cam_look": [0.0, 46.0, 62.0],
        "cam_up": [0.0, 0.0, 1.0],
        "ortho_scale": 265.0,
        "callouts": [
            {
                "pt": [0.0, 84.0 - 38.0 * 0.866, 82.0 + 38.0 * 0.5],
                "box": [18, 115],
                "tag": "SCREEN MODULE (+Z_scr REMOVAL)",
                "detail": "Screen hooks; elastic release unverified",
                "color": "#1d6fb8",
            },
            {
                "pt": [0.0, 30.0 - 34.0 * 0.208, 34.0 + 34.0 * 0.978],
                "box": [18, 430],
                "tag": "LOWER CONTROL MODULE (+Z_deck LIFT)",
                "detail": "4 friction legs; retention unverified",
                "color": "#1b7f5a",
            },
            {
                "pt": [-31.6, 35.0, 32.0],
                "box": [18, 990],
                "tag": "UNCHANGED 07 UNDERLYING SEATS",
                "detail": "Supports #5743 (-7.1 mm) & COM-15168 (-15.6 mm)",
                "color": "#334155",
            },
            {
                "pt": [46.0, 96.0, 86.0],
                "box": [846, 220],
                "tag": "EXPOSED RLCD SLIDE RAILS & SD",
                "detail": "Full board service without touching lower cover",
                "color": "#7b3fa0",
            },
            {
                "pt": [0.0, 108.0, 8.0],
                "box": [846, 990],
                "tag": "OPEN ZONE R ACCESSORY FLOOR",
                "detail": "0.0 mm^3 cover intrusion into Z = 4.20 mm bay",
                "color": "#c95f0c",
            },
        ],
    },
    {
        "id": "03-interchangeable-configurations",
        "mode": "three_up",
        "title": "RETRO MINI MODULAR COVERS v0.1 — INTERCHANGEABLE MIX-AND-MATCH",
        "subtitle": "Same unchanged 07 base supports Screen-Only, Control-Only, and Dev-Blank / Labeled lower module swaps.",
        "cam_pos": [0.0, -360.0, 250.0],
        "cam_look": [0.0, 56.0, 52.0],
        "cam_up": [0.0, 0.0, 1.0],
        "ortho_scale": 470.0,
        "callouts": [
            {
                "pt": [-155.0, 74.0, 82.0],
                "box": [24, 150],
                "tag": "1. SCREEN-ONLY INSTALLED",
                "detail": "Bezel protects RLCD; lower tray open for dev",
                "color": "#1d6fb8",
            },
            {
                "pt": [0.0, 84.0, 82.0],
                "box": [432, 150],
                "tag": "2. OPEN DISPLAY / RAIL ACCESS",
                "detail": "Screen cover off; inspect RLCD, USB-C & SD",
                "color": "#1b7f5a",
            },
            {
                "pt": [155.0, 84.0, 82.0],
                "box": [840, 150],
                "tag": "3. SCREEN + DEV-BLANK MIX",
                "detail": "Unlabeled lower variant on shared v0.1 datum",
                "color": "#7b3fa0",
            },
            {
                "pt": [-185.0, 34.0, 32.0],
                "box": [24, 980],
                "tag": "OPEN I2C / QWIIC ACCESS",
                "detail": "Probe #5743 & COM-15168 with bezel on",
                "color": "#334155",
            },
            {
                "pt": [0.0, 28.0, 34.0],
                "box": [432, 980],
                "tag": "CONTROL-ONLY INSTALLED",
                "detail": "Lower deck stays mounted independently",
                "color": "#1b7f5a",
            },
            {
                "pt": [165.0, 28.0, 33.0],
                "box": [840, 980],
                "tag": "SHARED SLOT INTERFACE v0.1",
                "detail": "Future control modules swap without base edit",
                "color": "#7b3fa0",
            },
        ],
    },
    {
        "id": "04-lower-cover-cutout-and-labels",
        "mode": "deck_closeup",
        "title": "LOWER CONTROL COVER v0.1 — FULL-GAMEPAD CUTOUT, JST-SH & LABELS",
        "subtitle": "Normal to 12° deck: clears entire #5743 + mated plug; >=0.96 mm (2+ walls @ 0.42 mm) x 0.60 mm (3 layers) deboss.",
        "cam_pos": [0.0, 32.0 - 200.0 * math.sin(math.radians(12.0)), 34.0 + 200.0 * math.cos(math.radians(12.0))],
        "cam_look": [0.0, 32.0, 34.0],
        "cam_up": [0.0, math.cos(math.radians(12.0)), math.sin(math.radians(12.0))],
        "ortho_scale": 168.0,
        "callouts": [
            {
                "pt": [-31.6, 3 + 45.0 * 0.978, 28 + 45.0 * 0.208],
                "box": [18, 115],
                "tag": "16x14 mm STEMMA QT PLUG ALCOVE",
                "detail": "Clears mated CONN3 JST-SH + bend + pinch",
                "color": "#7b3fa0",
            },
            {
                "pt": [-45.6, 3 + 31.4 * 0.978, 28 + 31.4 * 0.208],
                "box": [18, 260],
                "tag": "52.8 x 25.4 mm OPEN GAMEPAD BAY",
                "detail": "Clears entire #5743 PCB; 07 supports below",
                "color": "#1b7f5a",
            },
            {
                "pt": [-17.0, 3 + 31.4 * 0.978, 28 + 31.4 * 0.208],
                "box": [432, 115],
                "tag": "UNOBSTRUCTED X/Y/A/B & SMALL BTNS",
                "detail": "Designed for finger access; test pending",
                "color": "#1d6fb8",
            },
            {
                "pt": [9.5, 3 + 31.4 * 0.978, 28 + 31.4 * 0.208],
                "box": [846, 115],
                "tag": "CONCEALED BRIDGE + X/Y/A/B LEGEND",
                "detail": "Hides chassis gap & COM-15168 Qwiic tail",
                "color": "#c95f0c",
            },
            {
                "pt": [43.3, 3 + 52.4 * 0.978, 28 + 52.4 * 0.208],
                "box": [846, 260],
                "tag": "1.00 mm STROKE CONSOLE CHEVRONS",
                "detail": "^ v < > outside Ø34.4 mm stick bevel",
                "color": "#7f1d1d",
            },
            {
                "pt": [-46.8, 3 + 10.2 * 0.978, 28 + 10.2 * 0.208],
                "box": [18, 1030],
                "tag": "START (LEFT SW7) + POINTER TICK",
                "detail": "Verified in 5743-mini-gamepad-qt.brd layer 172",
                "color": "#c95f0c",
            },
            {
                "pt": [-17.2, 3 + 10.2 * 0.978, 28 + 10.2 * 0.208],
                "box": [450, 1030],
                "tag": "SELECT (RIGHT SW6) + POINTER TICK",
                "detail": "0.96 mm stroke (>=0.84 mm) x 0.60 mm (3 layers)",
                "color": "#c95f0c",
            },
        ],
    },
]

BLENDER_INNER = r"""
import json, math, os
from pathlib import Path
import bpy
from mathutils import Matrix, Vector

cfg = json.loads(os.environ["OPENTOY_RENDER_COVERS_CFG"])
stl_dir = Path(cfg["stl_dir"])
out_dir = Path(cfg["out_dir"])
MM = 0.001

def srgb_to_lin(hex_str):
    rgb = [int(hex_str[i:i+2], 16) / 255.0 for i in (1, 3, 5)]
    return tuple(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in rgb)

def make_mat(name, hex_color, alpha=1.0, rough=0.42, metal=0.0):
    m = bpy.data.materials.new(name)
    rgba = (*srgb_to_lin(hex_color), alpha)
    m.diffuse_color = rgba
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if alpha < 0.999:
        bsdf.inputs["Alpha"].default_value = alpha
    return m

STYLE = {
    "SCENE_07_Unibody": ("#3f4a50", 1.0, 0.52, 0.0),
    "SCENE_Screen_Cover_v01": ("#dfd8c8", 1.0, 0.38, 0.0),
    "SCENE_Lower_Cover_Labeled_v01": ("#d8d0be", 1.0, 0.36, 0.0),
    "SCENE_Lower_Cover_DevBlank_v01": ("#c5d1d8", 1.0, 0.38, 0.0),
    "SCENE_RLCD_Body": ("#243342", 1.0, 0.40, 0.1),
    "SCENE_RLCD_ActiveArea": ("#9fb1a6", 1.0, 0.28, 0.05),
    "SCENE_Gamepad_5743": ("#1e293b", 1.0, 0.40, 0.08),
    "SCENE_Gamepad_JST_Plug": ("#eab308", 0.92, 0.38, 0.0),
    "SCENE_Joystick_15168": ("#881c1c", 1.0, 0.40, 0.08),
    "SCENE_MicroSD_Corridor": ("#8e44ad", 0.36, 0.45, 0.0),
}

proj_out = {}

for v in cfg["views"]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 30
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.render.resolution_x = cfg["w_px"]
    scene.render.resolution_y = cfg["h_px"]
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.compression = 90

    mats = {k: make_mat(k, *vals) for k, vals in STYLE.items()}

    def spawn_unit(dx_mm=0.0, show_scr=True, lower_kind="labeled", explode=False, show_sd=True):
        dir_scr = Vector((0.0, -math.sin(math.radians(60.0)), math.cos(math.radians(60.0))))
        dir_dck = Vector((0.0, -math.sin(math.radians(12.0)), math.cos(math.radians(12.0))))
        for stl_path in sorted(stl_dir.glob("*.stl")):
            stem = stl_path.stem
            if stem == "SCENE_Screen_Cover_v01" and not show_scr:
                continue
            if stem == "SCENE_Lower_Cover_Labeled_v01" and lower_kind != "labeled":
                continue
            if stem == "SCENE_Lower_Cover_DevBlank_v01" and lower_kind != "blank":
                continue
            if stem == "SCENE_MicroSD_Corridor" and not show_sd:
                continue
            bpy.ops.wm.stl_import(filepath=str(stl_path), global_scale=MM)
            obj = bpy.context.object
            shift = Vector((dx_mm, 0.0, 0.0))
            if explode and stem == "SCENE_Screen_Cover_v01":
                shift += dir_scr * 38.0
            elif explode and stem in ("SCENE_Lower_Cover_Labeled_v01", "SCENE_Lower_Cover_DevBlank_v01"):
                shift += dir_dck * 34.0
            obj.location = shift * MM
            obj.data.materials.clear()
            obj.data.materials.append(mats[stem])

    mode = v["mode"]
    if mode == "assembled":
        spawn_unit(0.0, show_scr=True, lower_kind="labeled", explode=False, show_sd=True)
    elif mode == "exploded":
        spawn_unit(0.0, show_scr=True, lower_kind="labeled", explode=True, show_sd=True)
    elif mode == "three_up":
        spawn_unit(-155.0, show_scr=True, lower_kind="none", explode=False, show_sd=False)
        spawn_unit(0.0, show_scr=False, lower_kind="labeled", explode=False, show_sd=False)
        spawn_unit(155.0, show_scr=True, lower_kind="blank", explode=False, show_sd=False)
    elif mode == "deck_closeup":
        spawn_unit(0.0, show_scr=False, lower_kind="labeled", explode=False, show_sd=False)

    bpy.ops.mesh.primitive_plane_add(size=4.0, location=(0.0, 0.06, -0.0003))
    floor = bpy.context.object
    floor.data.materials.append(make_mat("Floor", "#eef1f4", 1.0, 0.78, 0.0))

    world = bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    bg.inputs[0].default_value = (0.74, 0.77, 0.80, 1.0)
    bg.inputs[1].default_value = 0.62

    # Raking directional key light makes 0.60 mm debossed strokes cast crisp shadows!
    for lname, lpos, energy, size in [
        ("Key", (-0.28, -0.32, 0.36), 1.65, 0.16),
        ("Fill", (0.30, -0.18, 0.28), 0.85, 0.24),
        ("Rim", (0.0, 0.28, 0.36), 0.75, 0.22),
    ]:
        ldata = bpy.data.lights.new(lname, "AREA")
        ldata.energy = energy
        ldata.shape = "DISK"
        ldata.size = size
        lobj = bpy.data.objects.new(lname, ldata)
        scene.collection.objects.link(lobj)
        lobj.location = Vector(lpos)
        lobj.rotation_euler = (Vector((0.0, 0.05, 0.04)) - lobj.location).to_track_quat("-Z", "Y").to_euler()

    cam_data = bpy.data.cameras.new("OrthoCam")
    cam_data.type = "ORTHO"
    cam_data.clip_start = 0.001
    cam_data.clip_end = 5.0
    cam_obj = bpy.data.objects.new("OrthoCam", cam_data)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj

    pos = Vector(v["cam_pos"]) * MM
    look = Vector(v["cam_look"]) * MM
    up_hint = Vector(v["cam_up"])
    fwd = (look - pos).normalized()
    right = fwd.cross(up_hint).normalized()
    true_up = right.cross(fwd).normalized()

    rot_mat = Matrix((
        (right.x, true_up.x, -fwd.x),
        (right.y, true_up.y, -fwd.y),
        (right.z, true_up.z, -fwd.z),
    ))
    cam_obj.location = pos
    cam_obj.rotation_euler = rot_mat.to_euler()
    cam_data.ortho_scale = v["ortho_scale"] * MM

    out_png = out_dir / f"{v['id']}.png"
    scene.render.filepath = str(out_png)
    bpy.ops.render.render(write_still=True)

    span_x = v["ortho_scale"]
    span_y = v["ortho_scale"] * (cfg["h_px"] / cfg["w_px"])
    pts_2d = []
    for c in v["callouts"]:
        p_mm = Vector(c["pt"])
        rel = p_mm - Vector(v["cam_look"])
        x_cam = rel.dot(right)
        y_cam = rel.dot(true_up)
        u_px = (x_cam / span_x + 0.5) * cfg["w_px"]
        v_px = (0.5 - y_cam / span_y) * cfg["h_px"]
        pts_2d.append([round(u_px, 1), round(v_px, 1)])
    proj_out[v["id"]] = pts_2d

Path(cfg["proj_json"]).write_text(json.dumps(proj_out, indent=2), encoding="utf-8")
"""


def find_blender() -> str | None:
    for c in (
        os.environ.get("BLENDER"),
        shutil.which("blender"),
        "/opt/homebrew/bin/blender",
        "/Applications/Blender.app/Contents/MacOS/Blender",
    ):
        if c and Path(c).is_file():
            return c
    return None


def write_annotated_svg(view: dict, projected_pts: list[list[float]]) -> Path:
    vid = view["id"]
    png_name = f"{vid}.png"
    svg_path = OUT_DIR / f"{vid}-annotated.svg"
    box_w, box_h = 336, 56

    lines = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W_PX} {H_PX}" width="{W_PX}" height="{H_PX}">',
        f'  <image href="data:image/png;base64,{base64.b64encode((OUT_DIR / png_name).read_bytes()).decode()}" x="0" y="0" width="{W_PX}" height="{H_PX}" />',
        f'  <rect x="0" y="0" width="{W_PX}" height="80" fill="#16202a" fill-opacity="0.90" />',
        f'  <text x="22" y="32" fill="#ffffff" font-family="system-ui, -apple-system, sans-serif" font-size="18" font-weight="700">{html.escape(view["title"])}</text>',
        f'  <text x="22" y="57" fill="#cbd5e1" font-family="system-ui, -apple-system, sans-serif" font-size="12.5">{html.escape(view["subtitle"])}</text>',
        f'  <rect x="920" y="14" width="262" height="50" rx="8" fill="#1e3a8a" stroke="#93c5fd" stroke-width="1.5" />',
        f'  <text x="1051" y="35" text-anchor="middle" fill="#eff6ff" font-family="system-ui, -apple-system, sans-serif" font-size="12.5" font-weight="700">CAD-ONLY / UNPRINTED</text>',
        f'  <text x="1051" y="53" text-anchor="middle" fill="#bfdbfe" font-family="system-ui, -apple-system, sans-serif" font-size="10.5">Physical seating &amp; feel pending print</text>',
    ]

    for callout, (tx, ty) in zip(view["callouts"], projected_pts):
        bx, by = callout["box"]
        col = callout["color"]
        if abs((bx + box_w / 2) - tx) < box_w * 0.48:
            cx = bx + box_w / 2
            cy = by + box_h if by + box_h / 2 < ty else by
        else:
            cx = bx + box_w if bx + box_w / 2 < tx else bx
            cy = by + box_h / 2
        lines.append(
            f'  <line x1="{cx:.1f}" y1="{cy:.1f}" x2="{tx:.1f}" y2="{ty:.1f}" stroke="#ffffff" stroke-width="4.0" stroke-linecap="round" opacity="0.88" />'
        )
        lines.append(
            f'  <line x1="{cx:.1f}" y1="{cy:.1f}" x2="{tx:.1f}" y2="{ty:.1f}" stroke="{col}" stroke-width="2.1" stroke-linecap="round" />'
        )
        lines.append(
            f'  <circle cx="{tx:.1f}" cy="{ty:.1f}" r="5.2" fill="{col}" stroke="#ffffff" stroke-width="2.0" />'
        )
        lines.append(
            f'  <rect x="{bx}" y="{by}" width="{box_w}" height="{box_h}" rx="7" fill="#ffffff" fill-opacity="0.94" stroke="{col}" stroke-width="2.0" />'
        )
        lines.append(
            f'  <text x="{bx + 11}" y="{by + 22}" fill="{col}" font-family="system-ui, -apple-system, sans-serif" font-size="13" font-weight="700">{html.escape(callout["tag"])}</text>'
        )
        lines.append(
            f'  <text x="{bx + 11}" y="{by + 42}" fill="#1e293b" font-family="system-ui, -apple-system, sans-serif" font-size="11.5">{html.escape(callout["detail"])}</text>'
        )

    lines.append(
        f'  <rect x="0" y="{H_PX - 34}" width="{W_PX}" height="34" fill="#0f172a" fill-opacity="0.88" />'
    )
    lines.append(
        f'  <text x="22" y="{H_PX - 12}" fill="#e2e8f0" font-family="system-ui, -apple-system, sans-serif" font-size="11.5">'
        f'Units: mm | Base: unchanged Print 07 | Slicer ref: Bambu A1 mini 0.4 nozzle, 0.20 layer, 0.42 outer wall | Physical fit PENDING</text>'
    )
    lines.append("</svg>\n")
    svg_path.write_text("\n".join(lines), encoding="utf-8")
    return svg_path


def rasterize_annotated_png(svg_path: Path, tmp_dir: Path) -> Path | None:
    ql = shutil.which("qlmanage") or "/usr/bin/qlmanage"
    out_png = OUT_DIR / (svg_path.stem + ".png")
    if not Path(ql).is_file():
        return None
    subprocess.run(
        [ql, "-t", "-s", str(W_PX), "-o", str(tmp_dir), str(svg_path)],
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    ql_png = tmp_dir / f"{svg_path.name}.png"
    if not ql_png.is_file():
        return None
    magick = shutil.which("magick") or "/opt/homebrew/bin/magick"
    if Path(magick).is_file():
        subprocess.run(
            [magick, str(ql_png), "-define", "png:compression-level=9", str(out_png)],
            check=True,
        )
    else:
        shutil.copy2(ql_png, out_png)
    return out_png


def main() -> int:
    blender = find_blender()
    if not blender:
        print("error: blender binary not found", file=sys.stderr)
        return 2

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="opentoy-covers-render-") as tmpdir:
        tmp_path = Path(tmpdir)
        stl_dir = tmp_path / "stls"
        proj_json = tmp_path / "projections.json"
        blender_py = tmp_path / "blender_job.py"
        blender_py.write_text(BLENDER_INNER, encoding="utf-8")

        subprocess.run(
            [sys.executable, str(BUILD_SCRIPT), "--stl-render-dir", str(stl_dir)],
            check=True,
        )

        env = os.environ.copy()
        env["OPENTOY_RENDER_COVERS_CFG"] = json.dumps(
            {
                "stl_dir": str(stl_dir),
                "out_dir": str(OUT_DIR),
                "proj_json": str(proj_json),
                "w_px": W_PX,
                "h_px": H_PX,
                "views": VIEWS,
            }
        )
        subprocess.run(
            [blender, "--background", "--factory-startup", "--python", str(blender_py)],
            env=env,
            check=True,
        )

        projections = json.loads(proj_json.read_text(encoding="utf-8"))
        for v in VIEWS:
            svg_p = write_annotated_svg(v, projections[v["id"]])
            ann_png = rasterize_annotated_png(svg_p, tmp_path)
            print(f"Rendered {v['id']}.png + {svg_p.name} + {ann_png.name if ann_png else 'svg-only'}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
