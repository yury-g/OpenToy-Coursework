#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Headless Blender 5.x + exact orthographic SVG/PNG callout renderer for Retro Mini accessories v0.1.

Workflow:
1. Exports temporary per-solid render STLs into an external `tempfile.TemporaryDirectory()` outside Git
   via `build_layout.py --stl-render-dir`.
2. Renders three studio Cycles 1200x1200 orthographic views in `outputs/`:
   - `01-top-rear-plan.png` (plan view into Zone R rear bay; upper display hidden to expose full floor)
   - `02-rear-elevation.png` (rear elevation looking -Y into open rear bay, showing Z stack & microSD/USB-C)
   - `03-oblique-cutaway.png` (rear-right 3/4 oblique view of case, RLCD, keepouts, and reference islands)
3. Computes exact 3D-to-2D orthographic pixel projections from the Blender camera transforms, writes
   companion vector SVGs (`*-annotated.svg`), and rasterizes full-frame `*-annotated.png` images so
   labels and status badges render visibly both on GitHub Markdown and in standalone SVG viewers.

Run from the repository root:
  python3 projects/3d-printed-designs/retro-mini/proposals/accessories-v0.1/source/render_layout.py
"""
from __future__ import annotations

import base64
import html
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

PROP_DIR = Path(__file__).resolve().parents[1]
REPO_ROOT = PROP_DIR.parents[4]
OUT_DIR = PROP_DIR / "outputs"
BUILD_SCRIPT = PROP_DIR / "source" / "build_layout.py"

W_PX, H_PX = 1200, 1200

VIEWS = [
    {
        "id": "01-top-rear-plan",
        "title": "RETRO MINI ACCESSORIES v0.1 — TOP / REAR FLOOR PLAN (CAD-ONLY)",
        "subtitle": "Upper RLCD/bezel hidden to expose Zone R floor (Z = 4.20 mm, 90.0 mm span). Reusable grid owned by separate chat.",
        "cam_pos": [0.0, 74.0, 320.0],
        "cam_look": [0.0, 74.0, 10.0],
        "cam_up": [0.0, 1.0, 0.0],
        "ortho_scale": 236.0,
        "hide_prefixes": [
            "REF_08_",
            "REF_RLCD_42_",
            "REF_RLCD_18650_",
            "REF_RLCD_GPIO_",
        ],
        "callouts": [
            {
                "pt": [-29.1, 111.7, 11.5],
                "box": [18, 120],
                "tag": "CANDIDATE IMU (#4503)",
                "detail": "25.4x17.8 mm, 2x Ø2.50 holes; unverified",
                "color": "#1d6fb8",
            },
            {
                "pt": [0.0, 111.8, 15.0],
                "box": [432, 104],
                "tag": "UNKNOWN PRESSURE ('MP BPM 3090')",
                "detail": "NOT-TO-SCALE placeholder; 0 pins; fit omitted",
                "color": "#c95f0c",
            },
            {
                "pt": [29.4, 110.7, 12.0],
                "box": [846, 120],
                "tag": "CANDIDATE HAPTIC (ROB-17590)",
                "detail": "25.4x29.2 mm, 3x Ø3.05 holes; rev pending",
                "color": "#1b7f5a",
            },
            {
                "pt": [37.9, 110.7, 15.1],
                "box": [846, 250],
                "tag": "FACTORY-ATTACHED G1040003D LRA",
                "detail": "Owner confirmed; coupled at X=33.2..42.4",
                "color": "#1b7f5a",
            },
            {
                "pt": [54.0, 101.5, 92.0],
                "box": [846, 515],
                "tag": "RLCD microSD & USB-C CORRIDOR",
                "detail": "Socket idx 255 +X card travel & pinch clear",
                "color": "#7b3fa0",
            },
            {
                "pt": [-45.0, 105.0, 4.2],
                "box": [18, 490],
                "tag": "ZONE R: 90.0 mm SPAN, Z=4.20 mm",
                "detail": "89x32 strip < 3x 32 mm carriers (96 mm)",
                "color": "#334155",
            },
            {
                "pt": [-31.6, 35.0, 32.0],
                "box": [18, 1040],
                "tag": "LEFT DECK GAMEPAD (#5743)",
                "detail": "08 seating/button fault -> modular covers v0.1",
                "color": "#3d4f5f",
            },
            {
                "pt": [30.6, 35.0, 28.0],
                "box": [846, 1040],
                "tag": "RIGHT JOYSTICK (COM-15168)",
                "detail": "Verified Rz(+90) tray pose (56-y, 20+x)",
                "color": "#7f1d1d",
            },
        ],
    },
    {
        "id": "02-rear-elevation",
        "title": "RETRO MINI ACCESSORIES v0.1 — OPEN REAR BAY ELEVATION (-Y VIEW)",
        "subtitle": "Vertical Z stack above Z = 4.20 mm floor: 2.50 mm PTH gap, 18650 holder, GPIO I2C header, USB-C & microSD.",
        "cam_pos": [0.0, 340.0, 56.0],
        "cam_look": [0.0, 95.0, 56.0],
        "cam_up": [0.0, 0.0, 1.0],
        "ortho_scale": 236.0,
        "hide_prefixes": [],
        "callouts": [
            {
                "pt": [45.2, 101.5, 92.4],
                "box": [18, 180],
                "tag": "microSD SOCKET (idx 255) & +X EJECT",
                "detail": "Z = 85.2..99.5 mm; unobstructed +X access",
                "color": "#7b3fa0",
            },
            {
                "pt": [46.0, 92.0, 75.4],
                "box": [18, 360],
                "tag": "USB-C PORT (idx 502) KEEP-OUT",
                "detail": "Z = 70.5..80.3 mm on +X display edge",
                "color": "#7b3fa0",
            },
            {
                "pt": [0.0, 95.0, 73.0],
                "box": [432, 110],
                "tag": "RLCD GPIO / I2C HEADER (GPIO 13/14)",
                "detail": "Z = 68.8..78.2 mm; 3.3V / GND / SDA / SCL",
                "color": "#2b5b84",
            },
            {
                "pt": [-22.0, 88.0, 55.0],
                "box": [846, 260],
                "tag": "18650 BATTERY HOLDER (idx 843)",
                "detail": "Z >= 42.42 mm (>31.5 mm above Zone R)",
                "color": "#8a5a19",
            },
            {
                "pt": [29.4, 110.7, 12.5],
                "box": [18, 960],
                "tag": "RIGHT: ROB-17590 + FACTORY LRA",
                "detail": "Reference sled only (Z_floor = 4.20 mm)",
                "color": "#1b7f5a",
            },
            {
                "pt": [0.0, 111.8, 13.0],
                "box": [432, 1050],
                "tag": "CENTER: NOT-TO-SCALE PRESSURE",
                "detail": "Open ambient frame; SKU & port unknown",
                "color": "#c95f0c",
            },
            {
                "pt": [-29.1, 111.7, 11.5],
                "box": [846, 960],
                "tag": "LEFT: CANDIDATE IMU (#4503)",
                "detail": "Z_pcb = 9.50 mm (2.50 mm PTH solder gap)",
                "color": "#1d6fb8",
            },
        ],
    },
    {
        "id": "03-oblique-cutaway",
        "title": "RETRO MINI ACCESSORIES v0.1 — REAR-RIGHT OBLIQUE REFERENCE VIEW",
        "subtitle": "Unchanged 07 unibody + translucent 08 historical cover + RLCD V2 keepouts + Zone R candidate/placeholder islands.",
        "cam_pos": [210.0, 265.0, 175.0],
        "cam_look": [0.0, 74.0, 48.0],
        "cam_up": [0.0, 0.0, 1.0],
        "ortho_scale": 252.0,
        "hide_prefixes": [],
        "callouts": [
            {
                "pt": [48.0, 101.5, 92.4],
                "box": [18, 150],
                "tag": "RIGHT-EDGE microSD & USB-C",
                "detail": "Preserved in Zone R & new Screen Cover",
                "color": "#7b3fa0",
            },
            {
                "pt": [0.0, 88.0, 56.0],
                "box": [432, 108],
                "tag": "RLCD REAR: 18650 + SPEAKER + GPIO",
                "detail": "19 major/port solids checked (0.0 overlap)",
                "color": "#2b5b84",
            },
            {
                "pt": [30.6, 35.0, 34.0],
                "box": [18, 330],
                "tag": "COM-15168 JOYSTICK (Rz +90°)",
                "detail": "Seated in right tray; 0.0 mm^3 overlap",
                "color": "#7f1d1d",
            },
            {
                "pt": [29.4, 110.7, 13.0],
                "box": [18, 955],
                "tag": "ROB-17590 + FACTORY LRA",
                "detail": "Coupled near +X=45 upright; 35 mm to IMU",
                "color": "#1b7f5a",
            },
            {
                "pt": [0.0, 111.8, 13.5],
                "box": [432, 1050],
                "tag": "UNKNOWN PRESSURE PLACEHOLDER",
                "detail": "NOT TO SCALE — awaiting 'MP BPM 3090' ID",
                "color": "#c95f0c",
            },
            {
                "pt": [-29.1, 111.7, 12.0],
                "box": [846, 955],
                "tag": "ADAFRUIT #4503 IMU (CANDIDATE)",
                "detail": "R_case_from_pcb documented; cal pending",
                "color": "#1d6fb8",
            },
            {
                "pt": [-60.0, 126.0, 15.0],
                "box": [846, 760],
                "tag": "CASE TRIAD (+X, +Y, +Z)",
                "detail": "Accessory mounting floor datum Z = 4.20 mm",
                "color": "#334155",
            },
        ],
    },
]

BLENDER_INNER = r"""
import json, os
from pathlib import Path
import bpy
from mathutils import Matrix, Vector

cfg = json.loads(os.environ["OPENTOY_RENDER_LAYOUT_CFG"])
stl_dir = Path(cfg["stl_dir"])
out_dir = Path(cfg["out_dir"])
MM = 0.001

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 28
scene.cycles.use_denoising = True
scene.view_settings.view_transform = "AgX"
scene.render.resolution_x = cfg["w_px"]
scene.render.resolution_y = cfg["h_px"]
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.compression = 90

def srgb_to_lin(hex_str):
    rgb = [int(hex_str[i:i+2], 16) / 255.0 for i in (1, 3, 5)]
    return tuple(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in rgb)

def make_mat(name, hex_color, alpha=1.0, rough=0.45, metal=0.0):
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
    "REF_07_Unibody_Unchanged": ("#4a555b", 1.0, 0.52, 0.0),
    "REF_08_Front_Cover_Historical_Unchanged": ("#cfc7b8", 0.24, 0.45, 0.0),
    "REF_RLCD_42_V2_Envelope_Unverified": ("#2c3e50", 0.85, 0.38, 0.1),
    "REF_RLCD_18650_Battery_Keepout_Unverified": ("#d49b35", 0.38, 0.50, 0.0),
    "REF_RLCD_GPIO_I2C_Header_Keepout": ("#4b8bbe", 0.38, 0.50, 0.0),
    "REF_RLCD_USBC_Access_Keepout": ("#9b59b6", 0.35, 0.50, 0.0),
    "REF_RLCD_MicroSD_Service_Keepout": ("#8e44ad", 0.38, 0.45, 0.0),
    "REF_Deck_Left_Gamepad_5743": ("#22313f", 0.92, 0.42, 0.05),
    "REF_Deck_Right_Joystick_15168_RzPlus90": ("#7f1d1d", 0.92, 0.42, 0.05),
    "CONCEPT_Sled_Left_IMU_Reference_Only": ("#8ab6d6", 0.95, 0.48, 0.0),
    "CONCEPT_Sled_Center_Unpinned_Reference_Only": ("#e6b89c", 0.95, 0.48, 0.0),
    "CONCEPT_Sled_Right_Haptic_Reference_Only": ("#88c9a1", 0.95, 0.48, 0.0),
    "CANDIDATE_IMU_Adafruit_4503_Unverified": ("#1d6fb8", 1.0, 0.35, 0.15),
    "CANDIDATE_IMU_JST_SH_Plug_Keepouts": ("#5dade2", 0.42, 0.45, 0.0),
    "CANDIDATE_Haptic_SparkFun_ROB17590_FactoryLRA": ("#19724d", 1.0, 0.35, 0.15),
    "CANDIDATE_Haptic_Qwiic_Plug_Keepouts": ("#58d68d", 0.42, 0.45, 0.0),
    "PLACEHOLDER_NOT_TO_SCALE_Pressure_MP_BPM_3090_Unknown": ("#e67e22", 0.88, 0.40, 0.0),
    "TRIAD_Case_Axes_XYZ": ("#d35400", 1.0, 0.35, 0.2),
}

loaded = {}
for stl_path in sorted(stl_dir.glob("*.stl")):
    stem = stl_path.stem
    bpy.ops.wm.stl_import(filepath=str(stl_path), global_scale=MM)
    obj = bpy.context.object
    obj.name = stem
    hex_c, alpha, rough, metal = STYLE.get(stem, ("#888888", 1.0, 0.5, 0.0))
    obj.data.materials.clear()
    obj.data.materials.append(make_mat(stem, hex_c, alpha, rough, metal))
    loaded[stem] = obj

bpy.ops.mesh.primitive_plane_add(size=3.0, location=(0.0, 0.08, -0.0003))
floor = bpy.context.object
floor.data.materials.append(make_mat("StudioFloor", "#eceff1", 1.0, 0.78, 0.0))

world = bpy.data.worlds.new("StudioWorld")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
bg.inputs[0].default_value = (0.72, 0.75, 0.78, 1.0)
bg.inputs[1].default_value = 0.65

for lname, lpos, energy, size in [
    ("Key", (-0.22, 0.28, 0.38), 1.4, 0.28),
    ("Fill", (0.26, 0.22, 0.26), 0.9, 0.24),
    ("Rim", (0.0, -0.22, 0.34), 0.7, 0.22),
]:
    ldata = bpy.data.lights.new(lname, "AREA")
    ldata.energy = energy
    ldata.shape = "DISK"
    ldata.size = size
    lobj = bpy.data.objects.new(lname, ldata)
    scene.collection.objects.link(lobj)
    lobj.location = Vector(lpos)
    lobj.rotation_euler = (Vector((0.0, 0.08, 0.03)) - lobj.location).to_track_quat("-Z", "Y").to_euler()

cam_data = bpy.data.cameras.new("OrthoCam")
cam_data.type = "ORTHO"
cam_data.clip_start = 0.001
cam_data.clip_end = 5.0
cam_obj = bpy.data.objects.new("OrthoCam", cam_data)
scene.collection.objects.link(cam_obj)
scene.camera = cam_obj

proj_out = {}
for v in cfg["views"]:
    for stem, obj in loaded.items():
        obj.hide_render = any(stem.startswith(pfx) for pfx in v["hide_prefixes"])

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
        f'  <text x="22" y="32" fill="#ffffff" font-family="system-ui, -apple-system, sans-serif" font-size="18.5" font-weight="700">{html.escape(view["title"])}</text>',
        f'  <text x="22" y="57" fill="#cbd5e1" font-family="system-ui, -apple-system, sans-serif" font-size="12.5">{html.escape(view["subtitle"])}</text>',
        f'  <rect x="920" y="14" width="262" height="50" rx="8" fill="#7c2d12" stroke="#fdba74" stroke-width="1.5" />',
        f'  <text x="1051" y="35" text-anchor="middle" fill="#ffedd5" font-family="system-ui, -apple-system, sans-serif" font-size="12.5" font-weight="700">CAD-ONLY / UNPRINTED</text>',
        f'  <text x="1051" y="53" text-anchor="middle" fill="#fed7aa" font-family="system-ui, -apple-system, sans-serif" font-size="10.5">Mount interface pending fit coupons</text>',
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
        f'Units: mm | Frame: +X right, +Y rear, +Z up (floor top Z = 4.20 mm) | Source date: 2026-12-03 | Physical accessory IDs &amp; fit PENDING</text>'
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
    with tempfile.TemporaryDirectory(prefix="opentoy-retro-mini-render-") as tmpdir:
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
        env["OPENTOY_RENDER_LAYOUT_CFG"] = json.dumps(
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
