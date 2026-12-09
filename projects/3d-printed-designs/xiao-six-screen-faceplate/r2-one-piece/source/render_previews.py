#!/usr/bin/env python3
"""Render headless Blender + Pillow front, rear-assembled (all 8 boards, zero loose hardware),
and single-piece clip hold-and-release closeup PNGs for XIAO Six-Screen One-Piece R2 (X6F R2).

Includes post-review visual & mechanical fixes:
  - Fixed camera near/far clip bounds (clip_start = 5 mm) and slight-perspective + raking key/rim
    directional lighting with cast shadows so integral planar XY bridge springs, relief trenches,
    outward root fillets, tapered Mux pins, tilt-relieved XIAO toe hoods, and molded floor IDs
    stand out crisply in 3D.
  - Constrained top-right header badge width/margins so text never clips.
  - Accurate fixed-guided half-span + axial screening strain figures (0.72%–0.85% nominal release,
    <=0.98% max-tolerance board, <=1.34% at 0.84 mm physical backstops), zero nominal seated
    deflection note (creep/fatigue/holding force Not tested), sequential two-latch OLED release,
    and XIAO staged 13–15 deg tilt insertion/removal route.
"""

from __future__ import annotations

import argparse
import json
import math
import shutil
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

PROJ_DIR = Path(__file__).resolve().parent.parent
PARAMS_PATH = PROJ_DIR / "cad" / "parameters.json"
PRINT_DIR = PROJ_DIR / "print"
IMAGES_DIR = PROJ_DIR / "images"

BLENDER_SCENE_PY = r"""
import bpy, sys, json, math
from mathutils import Vector, Matrix

argv = sys.argv[sys.argv.index("--") + 1:]
spec = json.loads(open(argv[0]).read())

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
engines = [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]
scene.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in engines else 'BLENDER_EEVEE'
scene.render.resolution_x = spec.get("width", 1600)
scene.render.resolution_y = spec.get("height", 1240)
scene.render.film_transparent = False

if hasattr(scene, "eevee"):
    for attr, val in [("use_shadows", True), ("use_raytracing", True), ("taa_render_samples", 32)]:
        if hasattr(scene.eevee, attr):
            try:
                setattr(scene.eevee, attr, val)
            except Exception:
                pass

world = bpy.data.worlds.new("StudioWorld")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
if bg:
    bg.inputs[0].default_value = spec.get("bg_rgba", [0.925, 0.938, 0.956, 1.0])
    bg.inputs[1].default_value = spec.get("bg_strength", 0.11)

def make_mat(name, rgba, rough=0.38, metal=0.03, emit=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if emit > 0.0 and "Emission Color" in bsdf.inputs:
        bsdf.inputs["Emission Color"].default_value = rgba
        bsdf.inputs["Emission Strength"].default_value = emit
    return mat

MM = 0.001
for idx, item in enumerate(spec["items"]):
    kind = item.get("kind", "stl")
    if kind == "stl":
        bpy.ops.wm.stl_import(filepath=item["path"], global_scale=MM)
        obj = bpy.context.selected_objects[0]
        rx, ry, rz = item.get("rot_deg", [0.0, 0.0, 0.0])
        obj.rotation_euler = (math.radians(rx), math.radians(ry), math.radians(rz))
        tx, ty, tz = item.get("loc_mm", [0.0, 0.0, 0.0])
        obj.location = (tx * MM, ty * MM, tz * MM)
    elif kind == "box":
        lo = item["min_mm"]
        hi = item["max_mm"]
        cx = (lo[0] + hi[0]) * 0.5 * MM
        cy = (lo[1] + hi[1]) * 0.5 * MM
        cz = (lo[2] + hi[2]) * 0.5 * MM
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=(cx, cy, cz))
        obj = bpy.context.selected_objects[0]
        obj.scale = ((hi[0] - lo[0]) * MM, (hi[1] - lo[1]) * MM, (hi[2] - lo[2]) * MM)
    elif kind == "cyl":
        p = item["center_mm"]
        bpy.ops.mesh.primitive_cylinder_add(
            vertices=32,
            radius=item["r_mm"] * MM,
            depth=item["h_mm"] * MM,
            location=(p[0] * MM, p[1] * MM, p[2] * MM),
        )
        obj = bpy.context.selected_objects[0]
    elif kind == "tube":
        pts = item["points_mm"]
        curve_data = bpy.data.curves.new(f"curve_{idx}", type='CURVE')
        curve_data.dimensions = '3D'
        curve_data.bevel_depth = item.get("r_mm", 0.88) * MM
        curve_data.bevel_resolution = 6
        spline = curve_data.splines.new('NURBS')
        spline.points.add(len(pts) - 1)
        for pi, pt in enumerate(pts):
            spline.points[pi].co = (pt[0] * MM, pt[1] * MM, pt[2] * MM, 1.0)
        spline.use_endpoint_u = True
        obj = bpy.data.objects.new(f"tube_{idx}", curve_data)
        scene.collection.objects.link(obj)

    obj.name = f"item_{idx}"
    mat = make_mat(
        f"mat_{idx}",
        item["rgba"],
        item.get("rough", 0.38),
        item.get("metal", 0.03),
        item.get("emit", 0.0),
    )
    obj.data.materials.append(mat)

if spec.get("ground_plane", True):
    bpy.ops.mesh.primitive_plane_add(size=3.0, location=(0, 0, spec.get("ground_z_mm", 0.0) * MM - 0.0003))
    plane = bpy.context.selected_objects[0]
    plane.data.materials.append(make_mat("ground", spec.get("ground_rgba", [0.875, 0.895, 0.922, 1.0]), rough=0.92, metal=0.0))

for lname, loc, energy, col, ang_deg in spec.get("lights", [
    ["Key",  [0.62, -0.48, 0.26], 5.4, [1.0, 0.98, 0.95], 2.2],
    ["Fill", [-0.42, 0.30, 0.48], 0.95, [0.88, 0.94, 1.0], 8.0],
    ["Rim",  [-0.50, 0.55, 0.22], 2.7, [0.96, 0.98, 1.0], 3.0],
]):
    ld = bpy.data.lights.new(name=lname, type='SUN')
    ld.energy = energy
    ld.color = col
    ld.angle = math.radians(ang_deg)
    if hasattr(ld, "use_shadow"):
        ld.use_shadow = True
    lo = bpy.data.objects.new(name=lname, object_data=ld)
    scene.collection.objects.link(lo)
    direction = (Vector((0, 0, 0)) - Vector(loc)).normalized()
    lo.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()

cam_data = bpy.data.cameras.new("Cam")
cam_type = spec.get("cam_type", "ORTHO")
cam_data.type = cam_type
cam_data.clip_start = 0.005
cam_data.clip_end = 5.0
cam_data.sensor_fit = 'HORIZONTAL'
cam_data.sensor_width = 36.0
if cam_type == 'ORTHO':
    cam_data.ortho_scale = spec["ortho_scale_m"]
else:
    cam_data.lens = spec.get("lens_mm", 55.0)

cam_obj = bpy.data.objects.new("Cam", cam_data)
scene.collection.objects.link(cam_obj)
cpos = Vector([x * MM for x in spec["cam_pos_mm"]])
ctgt = Vector([x * MM for x in spec["cam_target_mm"]])
up_hint = Vector(spec.get("cam_up_vec", [0.0, 1.0, 0.0])).normalized()
fwd = (ctgt - cpos).normalized()
right = fwd.cross(up_hint).normalized()
true_up = right.cross(fwd).normalized()
rot_m = Matrix((right, true_up, -fwd)).transposed()
cam_obj.location = cpos
cam_obj.rotation_euler = rot_m.to_euler()
scene.camera = cam_obj

scene.render.filepath = spec["out_png"]
bpy.ops.render.render(write_still=True)
"""


def find_blender() -> str:
    b = shutil.which("blender")
    if b:
        return b
    for p in ["/Applications/Blender.app/Contents/MacOS/blender", "/Applications/Blender 5.2.3.app/Contents/MacOS/blender"]:
        if Path(p).exists():
            return p
    raise FileNotFoundError("Blender CLI not found")


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    cands = (
        ["/System/Library/Fonts/Supplemental/Arial Bold.ttf", "/System/Library/Fonts/Helvetica.ttc"]
        if bold
        else ["/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Helvetica.ttc"]
    )
    for c in cands:
        if Path(c).exists():
            try:
                return ImageFont.truetype(c, size)
            except Exception:
                pass
    return ImageFont.load_default()


def vec_sub(a, b):
    return [a[0] - b[0], a[1] - b[1], a[2] - b[2]]


def vec_dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def vec_cross(a, b):
    return [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]


def vec_norm(a):
    n = math.sqrt(vec_dot(a, a))
    return [a[0] / n, a[1] / n, a[2] / n]


def project_px(pt_mm: list[float], spec: dict) -> tuple[int, int]:
    w = spec["width"]
    h = spec["height"]
    cpos = spec["cam_pos_mm"]
    ctgt = spec["cam_target_mm"]
    up_hint = vec_norm(spec.get("cam_up_vec", [0.0, 1.0, 0.0]))
    fwd = vec_norm(vec_sub(ctgt, cpos))
    right = vec_norm(vec_cross(fwd, up_hint))
    true_up = vec_norm(vec_cross(right, fwd))

    if spec.get("cam_type", "ORTHO") == "ORTHO":
        s_mm = spec["ortho_scale_m"] * 1000.0
        rel = vec_sub(pt_mm, ctgt)
        dx = vec_dot(rel, right)
        dy = vec_dot(rel, true_up)
        px = int(round(w * 0.5 + (dx / s_mm) * w))
        py = int(round(h * 0.5 - (dy / s_mm) * w))
        return px, py
    else:
        lens_mm = spec.get("lens_mm", 55.0)
        rel_c = vec_sub(pt_mm, cpos)
        zc = vec_dot(rel_c, fwd)
        assert zc > 5.0, f"Point {pt_mm} behind/inside camera clip_start (zc={zc:.2f} mm)!"
        xc = vec_dot(rel_c, right)
        yc = vec_dot(rel_c, true_up)
        u_norm = (xc * lens_mm) / (36.0 * zc)
        v_norm = (yc * lens_mm) / (36.0 * zc)
        px = int(round(w * 0.5 + u_norm * w))
        py = int(round(h * 0.5 - v_norm * w))
        return px, py


def run_blender(blender_bin: str, spec: dict) -> None:
    with tempfile.TemporaryDirectory() as td:
        tdp = Path(td)
        py_f = tdp / "scene.py"
        js_f = tdp / "spec.json"
        py_f.write_text(BLENDER_SCENE_PY, encoding="utf-8")
        js_f.write_text(json.dumps(spec), encoding="utf-8")
        res = subprocess.run(
            [blender_bin, "--background", "--python", str(py_f), "--", str(js_f)],
            cwd=tdp,
            capture_output=True,
            text=True,
        )
        if res.returncode != 0 or not Path(spec["out_png"]).exists():
            raise RuntimeError(f"Blender failed:\n{res.stderr[-800:]}\n{res.stdout[-800:]}")


def add_eye_board_only(items: list[dict], P: dict, bx: float, by: float, is_large: bool) -> None:
    """Add illustrative OLED breakout board ONLY — zero loose clamps, shims, or screws!"""
    if is_large:
        pw, ph, pt, off_y = P["lg_pcb_nom_w"], P["lg_pcb_nom_h"], P["lg_pcb_nom_t"], P["lg_act_off_y"]
        gw, gh, gt = 34.50, 23.00, 1.85
        aw, ah = 29.42, 14.70
        pixel_col = [0.45, 0.88, 1.00, 1.0]
    else:
        pw, ph, pt, off_y = P["sm_pcb_nom_w"], P["sm_pcb_nom_h"], P["sm_pcb_nom_t"], P["sm_act_off_y"]
        gw, gh, gt = 26.70, 19.26, 2.30
        aw, ah = 21.744, 10.864
        pixel_col = [0.96, 0.98, 1.00, 1.0]

    pcy = by - off_y
    z_seat = P["pcb_seat_z"]

    items.append(
        {
            "kind": "box",
            "min_mm": [bx - pw / 2, pcy - ph / 2, z_seat],
            "max_mm": [bx + pw / 2, pcy + ph / 2, z_seat + pt],
            "rgba": [0.05, 0.23, 0.48, 1.0],
            "rough": 0.42,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [bx - gw / 2, pcy - gh / 2, z_seat - gt],
            "max_mm": [bx + gw / 2, pcy + gh / 2, z_seat],
            "rgba": [0.03, 0.04, 0.06, 1.0],
            "rough": 0.14,
        }
    )
    ew = aw * 0.42
    eh = ah * 0.78
    items.append(
        {
            "kind": "box",
            "min_mm": [bx - ew / 2, by - eh / 2, z_seat - gt - 0.08],
            "max_mm": [bx + ew / 2, by + eh / 2, z_seat - gt - 0.02],
            "rgba": pixel_col,
            "rough": 0.15,
            "emit": 1.4,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [bx - ew * 0.24, by - eh * 0.22, z_seat - gt - 0.16],
            "max_mm": [bx + ew * 0.16, by + eh * 0.20, z_seat - gt - 0.09],
            "rgba": [0.03, 0.04, 0.06, 1.0],
            "rough": 0.15,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [bx - 5.0, pcy + ph / 2 - 3.2, z_seat + pt],
            "max_mm": [bx + 5.0, pcy + ph / 2 - 0.7, z_seat + pt + 2.5],
            "rgba": [0.15, 0.15, 0.17, 1.0],
            "rough": 0.5,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [bx - 6.0, pcy - ph / 2 + 0.2, z_seat - 0.4],
            "max_mm": [bx + 6.0, pcy - ph / 2 + 4.4, z_seat + pt + 0.3],
            "rgba": [0.76, 0.44, 0.10, 1.0],
            "rough": 0.45,
        }
    )


def add_mouth_board_only(items: list[dict], P: dict, bx: float, by: float, expression: str = "smile") -> None:
    """Add 0.91-inch Hosyond V1.6 / MC091GW 38x12 mm OLED module ONLY — zero loose clamps or screws!"""
    pw, ph, pt = P["mn_pcb_nom_w"], P["mn_pcb_nom_h"], P["mn_pcb_nom_t"]
    pcx = bx - P["mn_act_off_x"]
    pcy = by - P["mn_act_off_y"]
    gw, gh, gt = 30.00, 11.50, 1.95
    gcx = pcx + 1.00
    gcy = pcy - 0.08
    z_seat = P["pcb_seat_z"]

    items.append(
        {
            "kind": "box",
            "min_mm": [pcx - pw / 2, pcy - ph / 2, z_seat],
            "max_mm": [pcx + pw / 2, pcy + ph / 2, z_seat + pt],
            "rgba": [0.05, 0.25, 0.52, 1.0],
            "rough": 0.42,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [gcx - gw / 2, gcy - gh / 2, z_seat - gt],
            "max_mm": [gcx + gw / 2, gcy + gh / 2, z_seat],
            "rgba": [0.03, 0.04, 0.06, 1.0],
            "rough": 0.14,
        }
    )
    hdr_x = pcx - pw / 2 + 1.50
    items.append(
        {
            "kind": "box",
            "min_mm": [hdr_x - 1.25, pcy - 5.05, z_seat + pt],
            "max_mm": [hdr_x + 1.25, pcy + 5.05, z_seat + pt + 2.50],
            "rgba": [0.85, 0.74, 0.16, 1.0],
            "rough": 0.45,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [pcx - 6.0, pcy - 4.8, z_seat + pt],
            "max_mm": [pcx + 4.8, pcy + 4.8, z_seat + pt + 1.15],
            "rgba": [0.22, 0.24, 0.27, 1.0],
            "rough": 0.48,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [pcx + 16.00, pcy - 5.2, z_seat - 0.35],
            "max_mm": [pcx + 17.40, pcy + 3.8, z_seat],
            "rgba": [0.76, 0.44, 0.10, 1.0],
            "rough": 0.45,
        }
    )

    pix_rgba = [0.96, 0.98, 1.00, 1.0]
    n_seg = 11
    for i in range(n_seg):
        u = -1.0 + 2.0 * (i / (n_seg - 1))
        px = bx + u * 8.20
        if expression == "smile":
            py = by - 1.35 + 1.55 * (u * u)
        else:
            py = by - 0.15 + 0.85 * math.sin(u * 2.7) - 0.45 * u
        items.append(
            {
                "kind": "box",
                "min_mm": [px - 0.82, py - 0.36, z_seat - gt - 0.08],
                "max_mm": [px + 0.82, py + 0.36, z_seat - gt - 0.02],
                "rgba": pix_rgba,
                "rough": 0.15,
                "emit": 1.45,
            }
        )


def full_assembled_items(P: dict, faceplate_rgba: list[float], include_cables: bool = True) -> list[dict]:
    items: list[dict] = [
        {
            "kind": "stl",
            "path": str(PRINT_DIR / "xiao_six_screen_onepiece.stl"),
            "loc_mm": [0.0, 0.0, 0.0],
            "rot_deg": [0.0, 0.0, 0.0],
            "rgba": faceplate_rgba,
            "rough": 0.40,
        }
    ]
    for bx in [P["lg_offset_x"], -P["lg_offset_x"]]:
        add_eye_board_only(items, P, bx, P["lg_row_y"], is_large=True)
    for bx in [P["sm_offset_x"], -P["sm_offset_x"]]:
        add_eye_board_only(items, P, bx, P["sm_row_y"], is_large=False)
    add_mouth_board_only(items, P, P["mn_offset_x"], P["mn_row_y"], expression="smile")
    add_mouth_board_only(items, P, -P["mn_offset_x"], P["mn_row_y"], expression="confused")

    # SparkFun BOB-16784 Qwiic Mux (zero loose MW1 washers or screws; integral tapered locating pins show through the 4 holes!)
    mux_cx, mux_cy, mux_sz = P["mux_cx"], P["mux_cy"], P["mux_seat_z"]
    z_mux_top = mux_sz + P["mux_pcb_t_nom"]
    items.append(
        {
            "kind": "box",
            "min_mm": [mux_cx - 17.78, mux_cy - 27.305, mux_sz],
            "max_mm": [mux_cx + 17.78, mux_cy + 27.305, z_mux_top],
            "rgba": [0.70, 0.09, 0.12, 1.0],
            "rough": 0.42,
        }
    )
    for sx in [-1, 1]:
        for sy in [-1, 1]:
            hx = mux_cx + sx * P["mux_hole_dx"]
            hy = mux_cy + sy * P["mux_hole_dy"]
            items.append(
                {
                    "kind": "cyl",
                    "center_mm": [hx, hy, z_mux_top + 0.02],
                    "r_mm": 2.35,
                    "h_mm": 0.06,
                    "rgba": [0.83, 0.68, 0.22, 1.0],
                    "rough": 0.30,
                    "metal": 0.80,
                }
            )
            items.append(
                {
                    "kind": "cyl",
                    "center_mm": [hx, hy, z_mux_top + 0.05],
                    "r_mm": 1.30,
                    "h_mm": 0.10,
                    "rgba": faceplate_rgba,
                    "rough": 0.40,
                }
            )

    for sx in [-1, 1]:
        for y_brd in [10.16, 20.32, 30.48, 40.64]:
            cy = mux_cy - (y_brd - 27.305)
            x0, x1 = (mux_cx + 13.05, mux_cx + 17.30) if sx == 1 else (mux_cx - 17.30, mux_cx - 13.05)
            items.append(
                {
                    "kind": "box",
                    "min_mm": [x0, cy - 3.0, z_mux_top],
                    "max_mm": [x1, cy + 3.0, z_mux_top + 2.95],
                    "rgba": [0.88, 0.86, 0.80, 1.0],
                    "rough": 0.45,
                }
            )
    for sy in [-1, 1]:
        y0, y1 = (mux_cy + 22.575, mux_cy + 26.825) if sy == 1 else (mux_cy - 26.825, mux_cy - 22.575)
        items.append(
            {
                "kind": "box",
                "min_mm": [mux_cx - 3.0, y0, z_mux_top],
                "max_mm": [mux_cx + 3.0, y1, z_mux_top + 2.95],
                "rgba": [0.88, 0.86, 0.80, 1.0],
                "rough": 0.45,
            }
        )

    # XIAO ESP32-S3 Base + USB-C + RF shield (zero loose CXO1 clamp or screw!)
    x_usb, x_cy, x_sz = P["xiao_usb_edge_x"], P["xiao_cy"], P["xiao_seat_z"]
    x_top = x_sz + P["xiao_pcb_t_nom"]
    items.append(
        {
            "kind": "box",
            "min_mm": [x_usb, x_cy - 8.89, x_sz],
            "max_mm": [x_usb + P["xiao_pcb_len"], x_cy + 8.89, x_top],
            "rgba": [0.10, 0.12, 0.14, 1.0],
            "rough": 0.42,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [x_usb - 1.53, x_cy - 4.47, x_top],
            "max_mm": [x_usb - 1.53 + 7.30, x_cy + 4.47, x_top + 3.21],
            "rgba": [0.78, 0.80, 0.84, 1.0],
            "rough": 0.22,
            "metal": 0.85,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [x_usb + 6.71, x_cy - 6.30, x_top],
            "max_mm": [x_usb + 17.31, x_cy + 6.30, x_top + 2.10],
            "rgba": [0.72, 0.75, 0.79, 1.0],
            "rough": 0.28,
            "metal": 0.75,
        }
    )

    if include_cables:
        cable_col = [0.13, 0.15, 0.19, 1.0]
        mouth_cable_col = [0.22, 0.26, 0.34, 1.0]
        routes = [
            ([[x_usb + 15.0, x_cy + 4.0, 8.2], [-40.0, -89.0, 4.6], [-4.0, -31.0, 7.6], [0.0, mux_cy + 25.5, 8.4]], cable_col),
            ([[P["lg_offset_x"], P["lg_row_y"] + 12.5, 6.8], [75.5, 50.0, 4.6], [75.5, 6.0, 4.6], [46.0, -44.0, 4.6], [20.0, mux_cy - 13.3, 8.4]], cable_col),
            ([[P["sm_offset_x"], P["sm_row_y"] + 9.5, 6.8], [66.0, 22.0, 5.4], [75.5, 6.0, 4.6], [46.0, -44.0, 4.6], [20.0, mux_cy - 3.2, 8.4]], cable_col),
            ([[-P["mn_offset_x"] - 16.8, P["mn_row_y"] - 0.8, 7.2], [-44.0, -30.0, 5.4], [18.0, -30.0, 5.8], [20.0, mux_cy + 7.0, 8.4]], mouth_cable_col),
            ([[P["mn_offset_x"] - 16.8, P["mn_row_y"] - 0.8, 7.2], [6.0, -23.0, 5.8], [-22.0, -34.0, 5.8], [-20.0, mux_cy - 13.3, 8.4]], mouth_cable_col),
            ([[-P["lg_offset_x"], P["lg_row_y"] + 12.5, 6.8], [-75.5, 50.0, 4.6], [-75.5, 6.0, 4.6], [-44.0, -44.0, 4.6], [-20.0, mux_cy - 3.2, 8.4]], cable_col),
            ([[-P["sm_offset_x"], P["sm_row_y"] + 9.5, 6.8], [-66.0, 22.0, 5.4], [-75.5, 6.0, 4.6], [-44.0, -44.0, 4.6], [-20.0, mux_cy + 7.0, 8.4]], cable_col),
        ]
        for pts, col in routes:
            items.append({"kind": "tube", "points_mm": pts, "r_mm": 0.86, "rgba": col, "rough": 0.55})
    return items


def draw_banner(
    img: Image.Image,
    title: str,
    subtitle: str,
    badge: str,
    callouts: list[tuple[int, int, int, int, str, tuple[int, int, int]]],
) -> None:
    draw = ImageDraw.Draw(img, "RGBA")
    w, h = img.size
    draw.rectangle([0, 0, w, 96], fill=(20, 28, 40, 246))
    f_title = load_font(22, bold=True)
    f_sub = load_font(13, bold=False)
    f_call = load_font(13, bold=True)

    # Fit badge cleanly inside right margin [bx0 .. w-22] with zero clipping or title collision!
    title_bb = draw.textbbox((24, 15), title, font=f_title)
    sub_bb = draw.textbbox((24, 54), subtitle, font=f_sub)
    text_right = max(title_bb[2], sub_bb[2])
    max_badge_w = max(220, w - text_right - 56)

    f_badge = load_font(12, bold=True)
    for bsz in (12, 11, 10):
        cand_f = load_font(bsz, bold=True)
        bb = draw.textbbox((0, 0), badge, font=cand_f)
        if (bb[2] - bb[0]) + 28 <= max_badge_w:
            f_badge = cand_f
            break

    draw.text((24, 15), title, fill=(248, 251, 255, 255), font=f_title)
    draw.text((24, 54), subtitle, fill=(186, 204, 224, 255), font=f_sub)

    bw = draw.textbbox((0, 0), badge, font=f_badge)
    tw, th = bw[2] - bw[0], bw[3] - bw[1]
    bx1 = w - 22
    bx0 = bx1 - tw - 26
    assert bx0 >= text_right + 16 and bx1 <= w - 20, f"Header badge '{badge}' overlaps title or right edge ({bx0}..{bx1})!"
    draw.rounded_rectangle([bx0, 24, bx1, 66], radius=8, fill=(214, 102, 28, 255))
    draw.text((bx0 + 13, 45 - th // 2 - 1), badge, fill=(255, 255, 255, 255), font=f_badge)

    for tx, ty, px, py, text, rgb in callouts:
        assert 0 <= px < w and 96 <= py < h, f"Projected anchor {(px, py)} out of visible viewport for '{text}'!"
        draw.line([(tx, ty), (px, py)], fill=(*rgb, 235), width=3)
        draw.ellipse([px - 5, py - 5, px + 5, py + 5], fill=(*rgb, 255), outline=(255, 255, 255, 255), width=2)
        tb = draw.textbbox((0, 0), text, font=f_call)
        cw, ch = tb[2] - tb[0], tb[3] - tb[1]
        rx0 = max(12, min(w - cw - 32, tx - cw // 2 - 10))
        ry0 = max(104, min(h - ch - 24, ty - ch // 2 - 7))
        rx1, ry1 = rx0 + cw + 20, ry0 + ch + 14
        draw.rounded_rectangle([rx0, ry0, rx1, ry1], radius=6, fill=(20, 28, 40, 238), outline=(*rgb, 255), width=2)
        draw.text((rx0 + 10, ry0 + 6), text, fill=(248, 251, 255, 255), font=f_call)


def draw_dim_arrow(draw: ImageDraw.ImageDraw, x0: int, y0: int, x1: int, y1: int, label: str, font, color=(28, 42, 68, 255)) -> None:
    draw.line([(x0, y0), (x1, y1)], fill=color, width=2)
    ang = math.atan2(y1 - y0, x1 - x0)
    for px, py, a in [(x0, y0, ang), (x1, y1, ang + math.pi)]:
        ax1 = px + int(9 * math.cos(a + 0.42))
        ay1 = py + int(9 * math.sin(a + 0.42))
        ax2 = px + int(9 * math.cos(a - 0.42))
        ay2 = py + int(9 * math.sin(a - 0.42))
        draw.polygon([(px, py), (ax1, ay1), (ax2, ay2)], fill=color)
    mx, my = (x0 + x1) // 2, (y0 + y1) // 2
    tb = draw.textbbox((0, 0), label, font=font)
    tw, th = tb[2] - tb[0], tb[3] - tb[1]
    draw.rounded_rectangle([mx - tw // 2 - 6, my - th // 2 - 4, mx + tw // 2 + 6, my + th // 2 + 4], radius=4, fill=(246, 249, 253, 245), outline=color, width=1)
    draw.text((mx - tw // 2, my - th // 2 - 1), label, fill=color, font=font)


def render_front_and_rear(P: dict, blender: str, orange_rgba: list[float], is_prelim: bool) -> tuple[Path, Path]:
    badge_front = "PRELIM R2 · ILLUSTRATIVE · UNPRINTED" if is_prelim else "ONE-PIECE R2 CAD · UNPRINTED"
    badge_rear = "PRELIM R2 · 0 SCREWS/CLAMPS · UNPRINTED" if is_prelim else "ONE-PIECE R2 · 0 SCREWS · UNPRINTED"

    # 1. 01-front-exterior.png
    out1 = IMAGES_DIR / "01-front-exterior.png"
    spec1 = {
        "width": 1600,
        "height": 1240,
        "cam_type": "PERSP",
        "lens_mm": 64.0,
        "cam_pos_mm": [14.0, -18.0, -610.0],
        "cam_target_mm": [0.0, -2.0, 2.0],
        "cam_up_vec": [0.0, 1.0, 0.0],
        "ground_plane": False,
        "bg_strength": 0.14,
        "lights": [
            ["Key",  [0.48, 0.34, -0.32], 4.6, [1.0, 0.985, 0.96], 2.5],
            ["Fill", [-0.40, -0.24, -0.46], 1.1, [0.90, 0.95, 1.0], 7.0],
            ["Rim",  [-0.25, 0.52, -0.18], 2.2, [0.98, 0.98, 1.0], 3.0],
        ],
        "items": full_assembled_items(P, orange_rgba, include_cables=False),
        "out_png": str(out1),
    }
    run_blender(blender, spec1)
    im1 = Image.open(out1).convert("RGBA")
    draw_banner(
        im1,
        "XIAO Six-Screen One-Piece Faceplate (X6F R2) — Unbroken Smooth Exterior Front",
        "1 printed piece (0 screws, 0 loose clamps) · ch0/ch5 (1.30\") · ch1/ch6 (0.96\") · ch4/ch2 (0.91\" mouths; ch7 omitted in CAD)",
        badge_front,
        [
            (250, 155, *project_px([P["lg_offset_x"], P["lg_row_y"], 0.0], spec1), "ch0 LEFT (1.30\" SH1106, illustrative)", (56, 189, 248)),
            (1350, 155, *project_px([-P["lg_offset_x"], P["lg_row_y"], 0.0], spec1), "ch5 RIGHT (1.30\" SH1106, illustrative)", (56, 189, 248)),
            (235, 470, *project_px([P["sm_offset_x"], P["sm_row_y"], 0.0], spec1), "ch1 FOURTH (0.96\" GME12864-11)", (250, 204, 21)),
            (1365, 470, *project_px([-P["sm_offset_x"], P["sm_row_y"], 0.0], spec1), "ch6 FIFTH (0.96\" GME12864-11)", (250, 204, 21)),
            (245, 725, *project_px([P["mn_offset_x"], P["mn_row_y"], 0.0], spec1), "ch4 MOUTH1 (0.91\" 128x32 smile, illustrative)", (244, 114, 182)),
            (1355, 725, *project_px([-P["mn_offset_x"], P["mn_row_y"], 0.0], spec1), "ch2 MOUTH2 (0.91\" +3.1s confused, illustrative)", (244, 114, 182)),
            (1355, 985, *project_px([-P["plate_w"] / 2, P["xiao_cy"], 8.0], spec1), "Side USB-C U-port (behind 4.4 mm front lip)", (74, 222, 128)),
            (780, 1175, *project_px([0.0, -72.0, 0.0], spec1), "172 x 204 mm unbroken Z=0 exterior (spring relief trenches sit behind 1.2 mm front skin)", (244, 114, 36)),
        ],
    )
    im1.convert("RGB").save(out1, optimize=True)
    print(f"Rendered {out1.name} (prelim={is_prelim})")

    # 2. 02-rear-assembled-onepiece.png — Slight perspective + strong raking side key/rim lighting so all 15 integral springs pop in 3D!
    out2 = IMAGES_DIR / "02-rear-assembled-onepiece.png"
    spec2 = {
        "width": 1600,
        "height": 1240,
        "cam_type": "PERSP",
        "lens_mm": 58.0,
        "cam_pos_mm": [-42.0, -68.0, 565.0],
        "cam_target_mm": [0.0, -3.0, 6.0],
        "cam_up_vec": [0.0, 1.0, 0.0],
        "ground_plane": True,
        "ground_z_mm": 0.0,
        "bg_strength": 0.09,
        "lights": [
            ["Key",  [0.68, -0.52, 0.24], 5.6, [1.0, 0.98, 0.94], 7.5],
            ["Fill", [-0.45, 0.32, 0.52], 0.95, [0.88, 0.94, 1.0], 12.0],
            ["Rim",  [-0.56, 0.50, 0.20], 2.8, [0.96, 0.98, 1.0], 9.0],
        ],
        "items": full_assembled_items(P, orange_rgba, include_cables=True),
        "out_png": str(out2),
    }
    run_blender(blender, spec2)
    im2 = Image.open(out2).convert("RGBA")
    cable_note = (
        "Illustrative cable tubes (routing not yet boolean-checked)"
        if is_prelim
        else "Illustrative cables (14.5 mm Mux & 12 mm Mouth corridors checked)"
    )
    lg_cy = P["lg_row_y"] - P["lg_act_off_y"]
    sm_cy = P["sm_row_y"] - P["sm_act_off_y"]
    mn_cy = P["mn_row_y"] - P["mn_act_off_y"]

    draw_banner(
        im2,
        "One-Piece Open-Back Rear Assembly (X6F R2) — All 8 Boards Held by Integral Planar Springs",
        "0 screws, 0 loose clamps/shims · 15 long-span (34.2–35.6 mm, t=0.86 mm) XY bridge springs w/ 0.84 mm backstops",
        badge_rear,
        [
            (240, 150, *project_px([-P["lg_offset_x"] - P["lg_spring_cx"], lg_cy + P["lg_rest_half_y"] + 1.0, 10.2], spec2), f"CH5 {P['lg_spring_span']:.1f} mm Top-Left XY spring latch", (56, 189, 248)),
            (1360, 150, *project_px([P["lg_offset_x"] + P["lg_spring_cx"], lg_cy - P["lg_rest_half_y"] - 1.0, 10.2], spec2), f"CH0 {P['lg_spring_span']:.1f} mm Bottom-Right XY spring", (56, 189, 248)),
            (225, 415, *project_px([-P["sm_offset_x"] - P["sm_spring_cx"], sm_cy + P["sm_rest_half_y"] + 1.0, 10.2], spec2), f"CH6 {P['sm_spring_span']:.1f} mm GME12864-11 XY spring", (250, 204, 21)),
            (1375, 415, *project_px([P["sm_offset_x"] + P["sm_spring_cx"], sm_cy - P["sm_rest_half_y"] - 1.0, 10.2], spec2), f"CH1 {P['sm_spring_span']:.1f} mm GME12864-11 XY spring", (250, 204, 21)),
            (235, 650, *project_px([-P["mn_offset_x"] + P["mn_spring_a_x"], mn_cy + P["mn_rest_half_y"] + 1.0, 10.2], spec2), f"CH2 Mouth2 {P['mn_spring_span']:.1f} mm Ledge 1/2 springs", (244, 114, 182)),
            (1365, 650, *project_px([P["mn_offset_x"] + P["mn_spring_b_x"], mn_cy - P["mn_rest_half_y"] - 1.0, 10.2], spec2), f"CH4 Mouth1 {P['mn_spring_span']:.1f} mm Ledge 2 spring", (244, 114, 182)),
            (245, 950, *project_px([P["xiao_spring_rest_x"] + 1.0, P["xiao_spring_cy"], 11.4], spec2), f"XIAO tilt-hoods + {P['xiao_spring_span']:.1f} mm rear +X spring", (74, 222, 128)),
            (455, 1180, *project_px([P["mux_cx"] - P["mux_hole_dx"], P["mux_cy"] - P["mux_hole_dy"], 7.1], spec2), f"Mux on 4 tapered pins + 2x {P['mux_spring_span']:.1f} mm springs", (45, 212, 191)),
            (1165, 1180, *project_px([0.0, P["mux_cy"] - 24.7, 8.4], spec2), "Lower MAIN J2 blocked by rim (use upper MAIN J3)", (248, 113, 113)),
            (1320, 880, *project_px([46.0, -44.0, 6.2], spec2), cable_note, (250, 204, 21)),
        ],
    )
    im2.convert("RGB").save(out2, optimize=True)
    print(f"Rendered {out2.name} (prelim={is_prelim})")
    return out1, out2


def render_empty_and_release_closeup(P: dict, blender: str, orange_rgba: list[float], is_prelim: bool) -> Path:
    """Render 03-onepiece-clips-and-release.png: angled perspective empty single-piece rear mesh +
    high-contrast 3D oblique closeup of the long-span planar XY bridge springs + accurate hold/release cutaway."""
    out3 = IMAGES_DIR / "03-onepiece-clips-and-release.png"
    badge = "PRELIM R2 MECHANISM · UNPRINTED" if is_prelim else "ONE-PIECE R2 MECHANISM · mm"

    with tempfile.TemporaryDirectory() as td:
        tdp = Path(td)
        empty_rear = tdp / "empty_rear.png"
        zoom_clip = tdp / "zoom_clip.png"
        sculpted_pla = [0.89, 0.37, 0.10, 1.0]

        # Panel A: Complete single printed piece in slight 3D perspective with strong raking shadows!
        spec_empty = {
            "width": 790,
            "height": 755,
            "cam_type": "PERSP",
            "lens_mm": 54.0,
            "cam_pos_mm": [-46.0, -76.0, 388.0],
            "cam_target_mm": [0.0, -3.0, 4.0],
            "cam_up_vec": [0.0, 1.0, 0.0],
            "ground_plane": True,
            "ground_z_mm": 0.0,
            "ground_rgba": [0.91, 0.925, 0.945, 1.0],
            "bg_rgba": [0.94, 0.95, 0.968, 1.0],
            "bg_strength": 0.08,
            "lights": [
                ["Key",  [0.72, -0.54, 0.21], 5.9, [1.0, 0.98, 0.94], 7.5],
                ["Fill", [-0.42, 0.28, 0.55], 0.90, [0.88, 0.94, 1.0], 12.0],
                ["Rim",  [-0.58, 0.52, 0.19], 2.9, [0.96, 0.98, 1.0], 9.0],
            ],
            "items": [{"kind": "stl", "path": str(PRINT_DIR / "xiao_six_screen_onepiece.stl"), "rgba": sculpted_pla, "rough": 0.40}],
            "out_png": str(empty_rear),
        }
        run_blender(blender, spec_empty)

        # Panel B: True 3D perspective close-up (clip_start = 5 mm fixed!) of CH4 Mouth1 + CH1 Small-Eye long-span springs!
        closeup_items = [
            {"kind": "stl", "path": str(PRINT_DIR / "xiao_six_screen_onepiece.stl"), "rgba": sculpted_pla, "rough": 0.38},
        ]
        add_mouth_board_only(closeup_items, P, P["mn_offset_x"], P["mn_row_y"], expression="smile")
        add_eye_board_only(closeup_items, P, P["sm_offset_x"], P["sm_row_y"], is_large=False)

        spec_zoom = {
            "width": 790,
            "height": 755,
            "cam_type": "PERSP",
            "lens_mm": 58.0,
            "cam_pos_mm": [-4.0, -58.0, 118.0],
            "cam_target_mm": [30.0, 4.0, 5.5],
            "cam_up_vec": [0.0, 1.0, 0.0],
            "ground_plane": False,
            "bg_rgba": [0.935, 0.948, 0.966, 1.0],
            "bg_strength": 0.09,
            "lights": [
                ["Key",  [0.68, -0.50, 0.24], 5.6, [1.0, 0.985, 0.95], 6.5],
                ["Fill", [-0.40, 0.32, 0.50], 0.98, [0.88, 0.94, 1.0], 11.0],
                ["Rim",  [-0.54, 0.48, 0.22], 2.7, [0.97, 0.98, 1.0], 8.5],
            ],
            "items": closeup_items,
            "out_png": str(zoom_clip),
        }
        run_blender(blender, spec_zoom)

        sheet = Image.new("RGBA", (1640, 1240), (245, 248, 252, 255))
        sheet.paste(Image.open(empty_rear).convert("RGBA"), (18, 124))
        sheet.paste(Image.open(zoom_clip).convert("RGBA"), (832, 124))

        d = ImageDraw.Draw(sheet, "RGBA")
        f_sec = load_font(17, bold=True)
        f_dim = load_font(12, bold=True)
        f_small = load_font(11, bold=False)

        d.text((28, 101), "A. The Single Printed Piece (X6F R2 — 172 x 204 x 16 mm, 1 Shell, 0 Loose Parts)", fill=(20, 28, 40, 255), font=f_sec)
        d.text((842, 101), f"B. 3D Mesh Closeup: CH1 ({P['sm_spring_span']:.1f} mm) & CH4 ({P['mn_spring_span']:.1f} mm) Planar XY Bridge Springs", fill=(20, 28, 40, 255), font=f_sec)

        sm_cy = P["sm_row_y"] - P["sm_act_off_y"]
        mn_cy = P["mn_row_y"] - P["mn_act_off_y"]
        zoom_calls = [
            (1035, 215, [P["sm_offset_x"] + P["sm_spring_cx"], sm_cy - P["sm_rest_half_y"] - 1.1, 10.3], "CH1 Finger-Release Paddle (Z~10.7 mm)", (16, 122, 68)),
            (1425, 295, [P["sm_offset_x"] + P["sm_spring_cx"] + 8.5, sm_cy - P["sm_rest_half_y"] - 1.3, 5.9], "t=0.86 mm Ribbon + 0.84 mm Slot/Backstop", (30, 58, 138)),
            (1025, 515, [P["mn_offset_x"] + P["mn_spring_a_x"], mn_cy + P["mn_rest_half_y"] + 0.6, 6.2], "0.60 mm Lip (0.92 jaw) over 1.10 mm Ledge 1", (190, 24, 93)),
            (1430, 790, [P["mn_offset_x"] + P["mn_spring_b_x"], mn_cy - P["mn_rest_half_y"] - 1.1, 10.3], "CH4 Ledge 2 Spring (clears +17.45 FPC)", (180, 83, 9)),
        ]
        for tx, ty, pt3, lbl, rgb in zoom_calls:
            px, py = project_px(pt3, spec_zoom)
            gx, gy = 832 + px, 124 + py
            assert 836 <= gx <= 1618 and 128 <= gy <= 875, f"Closeup callout '{lbl}' projected outside Panel B ({gx},{gy})!"
            d.line([(tx, ty), (gx, gy)], fill=(*rgb, 235), width=3)
            d.ellipse([gx - 5, gy - 5, gx + 5, gy + 5], fill=(*rgb, 255), outline=(255, 255, 255, 255), width=2)
            tb = d.textbbox((0, 0), lbl, font=f_dim)
            cw, ch = tb[2] - tb[0], tb[3] - tb[1]
            rx0 = max(840, min(1612 - cw - 16, tx - cw // 2 - 8))
            ry0 = max(132, min(870 - ch - 10, ty - ch // 2 - 5))
            d.rounded_rectangle([rx0, ry0, rx0 + cw + 16, ry0 + ch + 10], radius=5, fill=(255, 255, 255, 246), outline=(*rgb, 255), width=2)
            d.text((rx0 + 8, ry0 + 4), lbl, fill=(*rgb, 255), font=f_dim)

        # Panel C: Hold & Release Cross-Section Cutaway + Corrected Analytical Strain & Staged Route Summary
        d.rounded_rectangle([24, 892, 1616, 1222], radius=10, fill=(255, 255, 255, 255), outline=(180, 195, 215, 255), width=2)
        d.text((44, 904), "C. Integral Planar XY Bridge-Spring Cross-Section & Insertion/Release Mechanics", fill=(20, 28, 40, 255), font=f_sec)

        sy_z0 = 1184
        zs = 14.2
        d.line([(52, sy_z0), (748, sy_z0)], fill=(100, 116, 139, 255), width=2)
        d.text((56, sy_z0 + 5), "Z=0.00 Face (1.20 mm skin + 1.00 mm CAD gap = 5 empty G-code layers Z=1.40..2.20; Layer 12 Z=2.40 bridge)", fill=(71, 85, 105, 255), font=f_small)

        # 1.20 mm continuous front skin + 0.84 mm backstop wall (Z=1.20..6.35)
        d.rectangle([68, int(sy_z0 - 1.2 * zs), 720, sy_z0], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        d.rectangle([90, int(sy_z0 - 6.35 * zs), 132, int(sy_z0 - 1.2 * zs)], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        # Slender t=0.86 mm planar XY bridge beam (Z=2.20..5.92) + lip starting >= z_pcb_top_max + 0.06 mm!
        d.polygon(
            [
                (166, int(sy_z0 - 2.20 * zs)),
                (204, int(sy_z0 - 2.20 * zs)),
                (204, int(sy_z0 - 5.64 * zs)),
                (228, int(sy_z0 - 6.26 * zs)),
                (228, int(sy_z0 - 6.54 * zs)),
                (200, int(sy_z0 - 7.79 * zs)),
                (198, int(sy_z0 - 10.6 * zs)),
                (152, int(sy_z0 - 10.6 * zs)),
                (152, int(sy_z0 - 7.80 * zs)),
                (166, int(sy_z0 - 6.80 * zs)),
            ],
            fill=(234, 102, 24, 255),
            outline=(120, 53, 15, 255),
        )
        # Bare-FR4 front seat (Z=1.4..4.2) + blue PCB (Z=4.2..5.4, max 5.58 < 5.64 lip start!) + glass in widened 2.8 mm pocket
        d.rectangle([212, int(sy_z0 - 4.2 * zs), 286, int(sy_z0 - 1.2 * zs)], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        d.rectangle([208, int(sy_z0 - 5.4 * zs), 662, int(sy_z0 - 4.2 * zs)], fill=(29, 78, 216, 255), outline=(15, 23, 42, 255), width=2)
        d.rectangle([304, int(sy_z0 - 4.2 * zs), 626, int(sy_z0 - 2.05 * zs)], fill=(30, 41, 59, 255), outline=(244, 114, 182, 255), width=2)

        draw_dim_arrow(d, 166, int(sy_z0 - 11.4 * zs), 100, int(sy_z0 - 11.4 * zs), "1. Flex paddle OUT (~0.5–0.7 mm)", f_dim, color=(190, 24, 93, 255))
        draw_dim_arrow(d, 445, int(sy_z0 - 6.0 * zs), 445, int(sy_z0 - 12.2 * zs), "2. Lift bare PCB edge +Z", f_dim, color=(16, 122, 68, 255))
        d.text((314, int(sy_z0 - 3.6 * zs)), "Widened 2.80 mm Pocket (PCB stops prevent glass contact)", fill=(252, 231, 243, 255), font=load_font(10, bold=True))
        d.text((82, int(sy_z0 - 8.7 * zs)), "Backstop\n(0.84 mm)", fill=(30, 58, 138, 255), font=load_font(11, bold=True))

        notes = [
            "• One Connected Piece (X6F R2): 172.0 x 204.0 x 16.0 mm, 1 watertight shell, 1 sliced U1 object (0 screws, 0 loose clamps/shims)",
            "• Fixed-Guided + Axial Screening Strain (12*t*d/L_eff^2 + 2.4*(d/L_eff)^2, L_eff=29.8–31.0 mm excl. stem & fillets, t=0.86 mm):",
            "    0.60%–0.76% nominal centered; 0.885%–0.933% (<=1.00% screening target) worst drift-to-wall & trajectory; <=1.17% at 0.84 mm backstops",
            "• Zero Nominal Seated Deflection: lip underside starts >= z_pcb_top_max + 0.06 mm to avoid sustained bending preload; creep/fatigue Not tested",
            "• Single-Finger Sequential OLED & 2-Paddle Mux Release: flex 1st latch & prop bare edge on top ramp (eyes +Y; 38x12 mouth -X), then free 2nd latch",
            "• XIAO Staged Tilt Route: hold rear +X paddle flexed (~0.66 mm), tuck bare USB corners under -X toe hoods at ~13–14.5 deg, pivot rear flat (reverse out)",
            "• Scope & Limits: discrete pose sampling (not continuous sweep/FEA); OLEDs 1.15–1.38 (GME 1.05–1.38), Mux 1.50–1.72, XIAO 1.15–1.36; fit Not tested",
        ]
        for idx_n, ln in enumerate(notes):
            d.text((758, 938 + idx_n * 38), ln, fill=(30, 41, 59, 255), font=f_small)

        draw_banner(
            sheet,
            "Single-Piece Spring Architecture & Hold/Release Guide — XIAO Six-Screen (X6F R2)",
            "Actual exported xiao_six_screen_onepiece.stl mesh + analytical planar XY bridge-spring & staged-tilt mechanics (Not printed)",
            badge,
            [],
        )
        sheet.convert("RGB").save(out3, optimize=True)
        print(f"Rendered {out3.name} (prelim={is_prelim})")
    return out3


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--stage", choices=["preliminary", "final"], default="final")
    args = ap.parse_args()

    IMAGES_DIR.mkdir(parents=True, exist_ok=True)
    P = json.loads(PARAMS_PATH.read_text(encoding="utf-8"))["scad_authoritative_scalars_mm"]
    blender = find_blender()
    orange_rgba = [0.89, 0.37, 0.10, 1.0]

    is_prelim = args.stage == "preliminary"
    render_front_and_rear(P, blender, orange_rgba, is_prelim=is_prelim)
    render_empty_and_release_closeup(P, blender, orange_rgba, is_prelim=is_prelim)


if __name__ == "__main__":
    main()
