#!/usr/bin/env python3
"""Render headless Blender + Pillow front, rear-assembled, dimensioned ortho, and first-fit coupon inspection PNGs
from single-source cad/parameters.json coordinates."""

from __future__ import annotations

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
scene.render.resolution_y = spec.get("height", 1180)
scene.render.film_transparent = False

world = bpy.data.worlds.new("StudioWorld")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
if bg:
    bg.inputs[0].default_value = spec.get("bg_rgba", [0.915, 0.93, 0.95, 1.0])
    bg.inputs[1].default_value = spec.get("bg_strength", 0.24)

def make_mat(name, rgba, rough=0.36, metal=0.04, emit=0.0):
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
        curve_data.bevel_depth = item.get("r_mm", 0.95) * MM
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
        item.get("rough", 0.36),
        item.get("metal", 0.04),
        item.get("emit", 0.0),
    )
    obj.data.materials.append(mat)

if spec.get("ground_plane", True):
    bpy.ops.mesh.primitive_plane_add(size=3.0, location=(0, 0, spec.get("ground_z_mm", 0.0) * MM - 0.0003))
    plane = bpy.context.selected_objects[0]
    plane.data.materials.append(make_mat("ground", [0.89, 0.908, 0.932, 1.0], rough=0.90, metal=0.0))

for lname, loc, energy, col in spec.get("lights", [
    ["Key", [0.46, -0.36, 0.24], 4.2, [1.0, 0.985, 0.96]],
    ["Fill", [-0.38, 0.26, 0.34], 1.25, [0.90, 0.95, 1.0]],
    ["Rim", [-0.08, 0.44, 0.22], 1.9, [0.97, 0.98, 1.0]],
]):
    ld = bpy.data.lights.new(name=lname, type='SUN')
    ld.energy = energy
    ld.color = col
    ld.angle = math.radians(5.0)
    lo = bpy.data.objects.new(name=lname, object_data=ld)
    scene.collection.objects.link(lo)
    direction = (Vector((0, 0, 0)) - Vector(loc)).normalized()
    lo.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()

# Roll-free orthonormal camera basis (zero gimbal flip on -Z front ortho and zero Dutch roll!)
cam_data = bpy.data.cameras.new("Cam")
cam_data.type = 'ORTHO'
cam_data.ortho_scale = spec["ortho_scale_m"]
cam_data.sensor_fit = 'HORIZONTAL'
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
    """Exact pixel projection matching Blender's roll-free HORIZONTAL ortho camera."""
    w = spec["width"]
    h = spec["height"]
    s_mm = spec["ortho_scale_m"] * 1000.0
    cpos = spec["cam_pos_mm"]
    ctgt = spec["cam_target_mm"]
    up_hint = vec_norm(spec.get("cam_up_vec", [0.0, 1.0, 0.0]))
    fwd = vec_norm(vec_sub(ctgt, cpos))
    right = vec_norm(vec_cross(fwd, up_hint))
    true_up = vec_norm(vec_cross(right, fwd))
    rel = vec_sub(pt_mm, ctgt)
    dx = vec_dot(rel, right)
    dy = vec_dot(rel, true_up)
    px = int(round(w * 0.5 + (dx / s_mm) * w))
    py = int(round(h * 0.5 - (dy / s_mm) * w))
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


def add_oled_assembly_items(items: list[dict], P: dict, bx: float, by: float, is_large: bool, with_s04_demo: bool = False) -> None:
    if is_large:
        pw, ph, pt, off_y = 35.40, 33.50, 1.20, 2.05
        gw, gh, gt = 34.50, 23.00, 1.85
        aw, ah = 29.42, 14.70
        boss_dx, stag_y = P["lg_boss_dx"], P["lg_boss_stag_y"]
        by_mid_off = ((P["lg_pad_y_top0"] + P["lg_bay_y_top"]) / 2 + (P["lg_bay_y_bot"] + P["lg_pad_y_bot1"]) / 2) / 2
        clamp_stl = str(PRINT_DIR / "clamp_large_oled.stl")
        pixel_col = [0.45, 0.88, 1.00, 1.0]
    else:
        pw, ph, pt, off_y = 27.50, 27.80, 1.20, 2.10
        gw, gh, gt = 26.70, 19.26, 2.30
        aw, ah = 21.744, 10.864
        boss_dx, stag_y = P["sm_boss_dx"], P["sm_boss_stag_y"]
        by_mid_off = ((P["sm_pad_y_top0"] + P["sm_bay_y_top"]) / 2 + (P["sm_bay_y_bot"] + P["sm_pad_y_bot1"]) / 2) / 2
        clamp_stl = str(PRINT_DIR / "clamp_small_oled.stl")
        pixel_col = [0.96, 0.98, 1.00, 1.0]

    shim_dz = 0.40 if with_s04_demo else 0.0
    pcy = by - off_y
    z_seat = P["pcb_seat_z"] + shim_dz
    z_boss_top = P["oled_boss_z"] + shim_dz
    z_clamp_top = z_boss_top + P["clamp_tab_t"]

    if with_s04_demo:
        shim_stl = str(PRINT_DIR / "shim_corner_0p4mm.stl")
        shim_col = [0.88, 0.70, 0.16, 1.0]
        bmid = by + by_mid_off
        items.append({"kind": "stl", "path": shim_stl, "loc_mm": [bx - boss_dx, bmid + stag_y, P["oled_boss_z"]], "rot_deg": [0.0, 0.0, 90.0], "rgba": shim_col, "rough": 0.34})
        items.append({"kind": "stl", "path": shim_stl, "loc_mm": [bx + boss_dx, bmid - stag_y, P["oled_boss_z"]], "rot_deg": [0.0, 0.0, -90.0], "rgba": shim_col, "rough": 0.34})

    items.append(
        {
            "kind": "box",
            "min_mm": [bx - pw / 2, pcy - ph / 2, z_seat],
            "max_mm": [bx + pw / 2, pcy + ph / 2, z_seat + pt],
            "rgba": [0.06, 0.25, 0.52, 1.0],
            "rough": 0.42,
        }
    )
    items.append(
        {
            "kind": "box",
            "min_mm": [bx - gw / 2, pcy - gh / 2, z_seat - gt],
            "max_mm": [bx + gw / 2, pcy + gh / 2, z_seat],
            "rgba": [0.03, 0.04, 0.06, 1.0],
            "rough": 0.12,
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
            "rgba": [0.16, 0.16, 0.18, 1.0],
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

    clamp_col = [0.18, 0.23, 0.30, 1.0]
    screw_col = [0.76, 0.79, 0.83, 1.0]
    by_mid = by + by_mid_off
    items.append(
        {
            "kind": "stl",
            "path": clamp_stl,
            "loc_mm": [bx - boss_dx, by_mid + stag_y, z_clamp_top],
            "rot_deg": [180.0, 0.0, 0.0],
            "rgba": clamp_col,
            "rough": 0.36,
        }
    )
    items.append(
        {
            "kind": "stl",
            "path": clamp_stl,
            "loc_mm": [bx + boss_dx, by_mid - stag_y, z_clamp_top],
            "rot_deg": [180.0, 0.0, 180.0],
            "rgba": clamp_col,
            "rough": 0.36,
        }
    )
    for sx, sy in [(-1, 1), (1, -1)]:
        items.append(
            {
                "kind": "cyl",
                "center_mm": [bx + sx * boss_dx, by_mid + sy * stag_y, z_clamp_top + 1.00],
                "r_mm": 2.75,
                "h_mm": 2.00,
                "rgba": screw_col,
                "rough": 0.22,
                "metal": 0.85,
            }
        )


def full_assembled_items(P: dict, faceplate_rgba: list[float], include_cables: bool = True) -> list[dict]:
    items: list[dict] = [
        {
            "kind": "stl",
            "path": str(PRINT_DIR / "xiao_five_eye_faceplate.stl"),
            "loc_mm": [0.0, 0.0, 0.0],
            "rot_deg": [0.0, 0.0, 0.0],
            "rgba": faceplate_rgba,
            "rough": 0.35,
        }
    ]
    for bx in [P["lg_pitch_x"], 0.0, -P["lg_pitch_x"]]:
        add_oled_assembly_items(items, P, bx, P["lg_row_y"], is_large=True, with_s04_demo=(bx == 0.0 and include_cables))
    for bx in [P["sm_offset_x"], -P["sm_offset_x"]]:
        add_oled_assembly_items(items, P, bx, P["sm_row_y"], is_large=False, with_s04_demo=False)

    # SparkFun BOB-16784 Qwiic Mux + 4x MW1 stepped 2.60 mm spacers + 4x M3x8 screws
    mux_cx, mux_cy, mux_bz = P["mux_cx"], P["mux_cy"], P["mux_boss_z"]
    z_mux_top = mux_bz + 1.60
    items.append(
        {
            "kind": "box",
            "min_mm": [mux_cx - 17.78, mux_cy - 27.305, mux_bz],
            "max_mm": [mux_cx + 17.78, mux_cy + 27.305, z_mux_top],
            "rgba": [0.72, 0.09, 0.12, 1.0],
            "rough": 0.40,
        }
    )
    for sx in [-1, 1]:
        for y_brd in [10.16, 20.32, 30.48, 40.64]:
            cy = mux_cy - (y_brd - 27.305)
            # Source-derived JST04_1MM_RA body spans 13.05..17.30 mm from center (mouth 0.48 mm inside +/-17.78 PCB edge)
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
        # Source-derived 1X04_1MM_RA body spans 22.575..26.825 mm from center (J3 +Y mouth at mux_cy+26.825, J2 -Y mouth at mux_cy-26.825)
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

    mw1_stl = str(PRINT_DIR / "spacer_mux_2p6mm.stl")
    z_mw1_top = z_mux_top + P["mux_spacer_t"]
    for sx in [-1, 1]:
        for sy in [-1, 1]:
            hx = mux_cx + sx * P["mux_hole_dx"]
            hy = mux_cy + sy * P["mux_hole_dy"]
            rz = 180.0 if sx == -1 else 0.0
            items.append(
                {
                    "kind": "stl",
                    "path": mw1_stl,
                    "loc_mm": [hx, hy, z_mw1_top],
                    "rot_deg": [180.0, 0.0, rz],
                    "rgba": [0.22, 0.46, 0.48, 1.0],
                    "rough": 0.35,
                }
            )
            items.append(
                {
                    "kind": "cyl",
                    "center_mm": [hx, hy, z_mw1_top + 1.00],
                    "r_mm": 2.75,
                    "h_mm": 2.00,
                    "rgba": [0.74, 0.77, 0.81, 1.0],
                    "rough": 0.22,
                    "metal": 0.85,
                }
            )

    # XIAO ESP32-S3 Base + USB-C + RF shield + CXO1 clamp
    x_usb, x_cy, x_sz = P["xiao_usb_edge_x"], P["xiao_cy"], P["xiao_seat_z"]
    x_top = x_sz + P["xiao_pcb_t"]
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
    items.append(
        {
            "kind": "stl",
            "path": str(PRINT_DIR / "clamp_xiao.stl"),
            "loc_mm": [P["xiao_boss_x"], P["xiao_boss_y"], x_top + 3.80],
            "rot_deg": [180.0, 0.0, 0.0],
            "rgba": [0.18, 0.23, 0.30, 1.0],
            "rough": 0.36,
        }
    )
    items.append(
        {
            "kind": "cyl",
            "center_mm": [P["xiao_boss_x"], P["xiao_boss_y"], x_top + 4.80],
            "r_mm": 2.75,
            "h_mm": 2.00,
            "rgba": [0.74, 0.77, 0.81, 1.0],
            "rough": 0.22,
            "metal": 0.85,
        }
    )

    if include_cables:
        # Illustrative harness tubes entering active upper MAIN J3 and 5 side Qwiic ports
        cable_col = [0.13, 0.15, 0.19, 1.0]
        routes = [
            [[x_usb + 15.0, x_cy + 4.0, 8.2], [-37.5, -56.0, 4.2], [-8.0, -10.0, 8.2], [0.0, mux_cy + 25.5, 9.0]],
            [[P["lg_pitch_x"], 60.0, 6.8], [66.0, 52.0, 5.0], [56.0, 16.5, 4.3], [38.0, -26.5, 4.3], [20.0, mux_cy - 13.3, 9.0]],
            [[P["sm_offset_x"], 17.5, 6.8], [46.0, 10.0, 4.8], [38.0, -26.5, 4.3], [20.0, mux_cy - 3.2, 9.0]],
            [[0.0, 60.0, 6.8], [0.0, 19.5, 4.3], [-16.0, -12.0, 6.0], [-20.0, mux_cy - 13.3, 9.0]],
            [[-P["sm_offset_x"], 17.5, 6.8], [-46.0, 10.0, 4.8], [-38.0, -26.5, 4.3], [-20.0, mux_cy - 3.2, 9.0]],
            [[-P["lg_pitch_x"], 60.0, 6.8], [-66.0, 52.0, 5.0], [-56.0, 16.5, 4.3], [-38.0, -26.5, 4.3], [-20.0, mux_cy + 7.0, 9.0]],
        ]
        for pts in routes:
            items.append({"kind": "tube", "points_mm": pts, "r_mm": 0.90, "rgba": cable_col, "rough": 0.55})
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
    draw.rectangle([0, 0, w, 92], fill=(20, 28, 40, 245))
    f_title = load_font(26, bold=True)
    f_sub = load_font(16, bold=False)
    f_badge = load_font(15, bold=True)
    f_call = load_font(15, bold=True)

    draw.text((26, 15), title, fill=(248, 251, 255, 255), font=f_title)
    draw.text((26, 53), subtitle, fill=(186, 204, 224, 255), font=f_sub)

    bw = draw.textbbox((0, 0), badge, font=f_badge)
    tw = bw[2] - bw[0]
    bx0 = w - tw - 48
    draw.rounded_rectangle([bx0, 24, w - 22, 66], radius=8, fill=(214, 102, 28, 255))
    draw.text((bx0 + 13, 35), badge, fill=(255, 255, 255, 255), font=f_badge)

    for tx, ty, px, py, text, rgb in callouts:
        assert 0 <= px < w and 92 <= py < h, f"Projected anchor {(px, py)} out of visible viewport for '{text}'!"
        draw.line([(tx, ty), (px, py)], fill=(*rgb, 235), width=3)
        draw.ellipse([px - 5, py - 5, px + 5, py + 5], fill=(*rgb, 255), outline=(255, 255, 255, 255), width=2)
        tb = draw.textbbox((0, 0), text, font=f_call)
        cw, ch = tb[2] - tb[0], tb[3] - tb[1]
        rx0 = max(12, min(w - cw - 32, tx - cw // 2 - 10))
        ry0 = max(100, min(h - ch - 26, ty - ch // 2 - 7))
        rx1, ry1 = rx0 + cw + 20, ry0 + ch + 14
        draw.rounded_rectangle([rx0, ry0, rx1, ry1], radius=6, fill=(20, 28, 40, 235), outline=(*rgb, 255), width=2)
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


def main() -> None:
    IMAGES_DIR.mkdir(parents=True, exist_ok=True)
    P = json.loads(PARAMS_PATH.read_text(encoding="utf-8"))["scad_authoritative_scalars_mm"]
    blender = find_blender()
    orange_rgba = [0.90, 0.39, 0.10, 1.0]

    # 1. 01-front-exterior.png — Complete uncropped upright front exterior view (+X_print = viewer LEFT)
    out1 = IMAGES_DIR / "01-front-exterior.png"
    spec1 = {
        "width": 1600,
        "height": 1180,
        "ortho_scale_m": 0.315,
        "cam_pos_mm": [10.0, -14.0, -320.0],
        "cam_target_mm": [0.0, 6.0, 2.0],
        "cam_up_vec": [0.0, 1.0, 0.0],
        "ground_plane": False,
        "bg_strength": 0.22,
        "lights": [
            ["Key", [0.42, 0.30, -0.35], 3.8, [1.0, 0.985, 0.96]],
            ["Fill", [-0.38, -0.22, -0.45], 1.35, [0.90, 0.95, 1.0]],
            ["Rim", [0.0, 0.48, -0.18], 1.8, [0.98, 0.98, 1.0]],
        ],
        "items": full_assembled_items(P, orange_rgba, include_cables=False),
        "out_png": str(out1),
    }
    run_blender(blender, spec1)
    im1 = Image.open(out1).convert("RGBA")
    draw_banner(
        im1,
        "XIAO 5-Eye Open-Back Faceplate (X5F R1) — Complete Upright Exterior Overview",
        "Upper row L->R: ch0 LEFT · ch7 THIRD · ch5 RIGHT (1.30\" SH1106)  |  Lower row: ch1 FOURTH · ch6 FIFTH (0.96\" GME12864-11)",
        "CAD SIMULATION · UNPRINTED",
        [
            (255, 155, *project_px([P["lg_pitch_x"], P["lg_row_y"], 0.0], spec1), "ch0 LEFT (1.30\" SH1106)", (56, 189, 248)),
            (800, 140, *project_px([0.0, P["lg_row_y"], 0.0], spec1), "ch7 THIRD (1.30\" SH1106)", (56, 189, 248)),
            (1345, 155, *project_px([-P["lg_pitch_x"], P["lg_row_y"], 0.0], spec1), "ch5 RIGHT (1.30\" SH1106)", (56, 189, 248)),
            (230, 585, *project_px([P["sm_offset_x"], P["sm_row_y"], 0.0], spec1), "ch1 FOURTH (0.96\" GME12864-11)", (250, 204, 21)),
            (1370, 585, *project_px([-P["sm_offset_x"], P["sm_row_y"], 0.0], spec1), "ch6 FIFTH (0.96\" GME12864-11)", (250, 204, 21)),
            (1355, 885, *project_px([-P["plate_w"] / 2, P["xiao_cy"], 8.0], spec1), "Side USB-C U-port (behind 4.4 mm front lip)", (74, 222, 128)),
            (720, 1110, *project_px([0.0, -48.0, 0.0], spec1), "168 x 157 mm flat Z=0 exterior (zero front text; rear deck concealed)", (244, 114, 36)),
        ],
    )
    im1.convert("RGB").save(out1, optimize=True)
    print(f"Rendered {out1.name}")

    # 2. 02-rear-assembled-electronics.png — Complete uncropped rear assembly with MW1 spacers, S04 shims & illustrative wiring
    out2 = IMAGES_DIR / "02-rear-assembled-electronics.png"
    spec2 = {
        "width": 1600,
        "height": 1180,
        "ortho_scale_m": 0.315,
        "cam_pos_mm": [-10.0, -16.0, 320.0],
        "cam_target_mm": [0.0, 6.0, 5.0],
        "cam_up_vec": [0.0, 1.0, 0.0],
        "ground_plane": True,
        "ground_z_mm": 0.0,
        "bg_strength": 0.20,
        "items": full_assembled_items(P, orange_rgba, include_cables=True),
        "out_png": str(out2),
    }
    run_blender(blender, spec2)
    im2 = Image.open(out2).convert("RGBA")
    draw_banner(
        im2,
        "Open-Back Rear Assembly — Clamps, MW1 Mux Spacers, S04 Shims & Illustrative Wiring",
        "Rear view (+Z up): CH5 · CH7 (shown w/ S04 boss shims) · CH0 | CH6 · CH1 | 15x M3x8 screws | Illustrative Qwiic tubes via upper MAIN J3",
        "CAD SIMULATION · UNPRINTED",
        [
            (250, 155, *project_px([-P["lg_pitch_x"] - P["lg_boss_dx"], P["lg_row_y"] + 4.2, 10.8], spec2), "CH5 (Right) + 2x CLG1 clamps", (56, 189, 248)),
            (800, 140, *project_px([-P["lg_boss_dx"], P["lg_row_y"] + 8.0, 7.2], spec2), "CH7 + S04 boss shim L-handles", (250, 204, 21)),
            (1345, 155, *project_px([P["lg_pitch_x"] + P["lg_boss_dx"], P["lg_row_y"] - 8.2, 10.8], spec2), "CH0 (Left) + 2x CLG1 clamps", (56, 189, 248)),
            (215, 540, *project_px([-P["sm_offset_x"] - P["sm_boss_dx"], P["sm_row_y"] + 2.35, 10.8], spec2), "CH6 + 2x CSM1 clamps", (56, 189, 248)),
            (1385, 540, *project_px([P["sm_offset_x"] + P["sm_boss_dx"], P["sm_row_y"] - 6.45, 10.8], spec2), "CH1 + 2x CSM1 clamps", (56, 189, 248)),
            (235, 910, *project_px([P["xiao_boss_x"], P["xiao_boss_y"], 11.2], spec2), "XIAO ESP32-S3 + CXO1 bare-end clamp", (74, 222, 128)),
            (515, 1115, *project_px([-P["mux_hole_dx"] - 4.0, P["mux_cy"] - P["mux_hole_dy"], 10.2], spec2), "4x MW1 2.60 mm Mux spacers (required w/ M3x8)", (45, 212, 191)),
            (1140, 1115, *project_px([0.0, P["mux_cy"] - 24.7, 9.5], spec2), "Lower MAIN J2 blocked by rim (use upper MAIN J3)", (248, 113, 113)),
            (1345, 765, *project_px([0.0, P["mux_cy"] + 24.7, 10.2], spec2), "Active upper MAIN J3 (7.8 mm central aisle)", (74, 222, 128)),
            (1365, 955, *project_px([52.0, -64.0, 6.6], spec2), "7x 45-deg cable tie / strap arches", (250, 204, 21)),
        ],
    )
    im2.convert("RGB").save(out2, optimize=True)
    print(f"Rendered {out2.name}")

    # 3. 03-faceplate-and-dimensions.png — Complete Upright Front & Rear Ortho + Updated 2.80 mm Pocket Cross-Section
    with tempfile.TemporaryDirectory() as td:
        tdp = Path(td)
        front_ortho = tdp / "front_ortho.png"
        rear_ortho = tdp / "rear_ortho.png"
        neutral_pla = [0.93, 0.46, 0.15, 1.0]
        run_blender(
            blender,
            {
                "width": 800,
                "height": 740,
                "ortho_scale_m": 0.220,
                "cam_pos_mm": [0.0, 0.0, -250.0],
                "cam_target_mm": [0.0, 0.0, 0.0],
                "cam_up_vec": [0.0, 1.0, 0.0],
                "ground_plane": False,
                "bg_rgba": [0.955, 0.965, 0.98, 1.0],
                "bg_strength": 0.20,
                "lights": [
                    ["Key", [0.45, 0.35, -0.35], 3.8, [1.0, 0.99, 0.97]],
                    ["Fill", [-0.35, -0.25, -0.45], 1.4, [0.92, 0.96, 1.0]],
                ],
                "items": [{"kind": "stl", "path": str(PRINT_DIR / "xiao_five_eye_faceplate.stl"), "rgba": neutral_pla, "rough": 0.38}],
                "out_png": str(front_ortho),
            },
        )
        run_blender(
            blender,
            {
                "width": 800,
                "height": 740,
                "ortho_scale_m": 0.220,
                "cam_pos_mm": [0.0, 0.0, 250.0],
                "cam_target_mm": [0.0, 0.0, 0.0],
                "cam_up_vec": [0.0, 1.0, 0.0],
                "ground_plane": False,
                "bg_rgba": [0.955, 0.965, 0.98, 1.0],
                "bg_strength": 0.16,
                "lights": [
                    ["Key", [0.62, -0.48, 0.16], 4.6, [1.0, 0.99, 0.96]],
                    ["Fill", [-0.40, 0.30, 0.38], 1.1, [0.90, 0.95, 1.0]],
                ],
                "items": [{"kind": "stl", "path": str(PRINT_DIR / "xiao_five_eye_faceplate.stl"), "rgba": neutral_pla, "rough": 0.36}],
                "out_png": str(rear_ortho),
            },
        )

        sheet = Image.new("RGBA", (1640, 1180), (246, 248, 252, 255))
        sheet.paste(Image.open(front_ortho).convert("RGBA"), (15, 120))
        sheet.paste(Image.open(rear_ortho).convert("RGBA"), (825, 120))

        d = ImageDraw.Draw(sheet, "RGBA")
        f_sec = load_font(19, bold=True)
        f_dim = load_font(14, bold=True)
        f_small = load_font(14, bold=False)

        ppm = 800.0 / 220.0
        fcx, fcy = 415, 490
        rcx, rcy = 1225, 490

        d.text((35, 102), "A. Exterior Front Ortho (upright: ch0 / ch7 / ch5 top, ch1 / ch6 lower)", fill=(20, 28, 40, 255), font=f_sec)
        d.text((845, 102), "B. Open-Back Rear Ortho (molded CH5 / CH7 / CH0, MUX, XIAO, X5F R1)", fill=(20, 28, 40, 255), font=f_sec)

        hw = 0.5 * P["plate_w"]
        hh = 0.5 * P["plate_h"]
        x_l = int(fcx - hw * ppm)
        x_r = int(fcx + hw * ppm)
        y_t = int(fcy - hh * ppm)
        y_b = int(fcy + hh * ppm)
        draw_dim_arrow(d, x_l, y_b + 26, x_r, y_b + 26, "168.0 mm (fits 180x180 A1 mini + 270x270 U1)", f_dim)
        draw_dim_arrow(d, x_l - 34, y_t, x_l - 34, y_b, "157.0 mm", f_dim)

        y_lg = int(fcy - P["lg_row_y"] * ppm)
        draw_dim_arrow(d, int(fcx - P["lg_pitch_x"] * ppm), y_t - 22, fcx, y_t - 22, "52.0 mm", f_dim)
        draw_dim_arrow(d, fcx, y_t - 22, int(fcx + P["lg_pitch_x"] * ppm), y_t - 22, "52.0 mm", f_dim)
        y_sm = int(fcy - P["sm_row_y"] * ppm)
        draw_dim_arrow(d, int(fcx - P["sm_offset_x"] * ppm), y_sm + 40, int(fcx + P["sm_offset_x"] * ppm), y_sm + 40, "56.4 mm (ch1 <-> ch6)", f_dim)
        d.text((fcx - 110, y_lg + 36), "3x Large throat: 30.80 x 16.10 mm", fill=(30, 58, 138, 255), font=f_dim)
        d.text((fcx - 110, y_sm + 64), "2x Small throat: 23.10 x 12.20 mm", fill=(30, 58, 138, 255), font=f_dim)

        rx_l = int(rcx - hw * ppm)
        draw_dim_arrow(d, int(rcx - P["mux_hole_dx"] * ppm), int(rcy + hh * ppm) + 26, int(rcx + P["mux_hole_dx"] * ppm), int(rcy + hh * ppm) + 26, "Mux M3 pitch 30.48 x 49.53 mm", f_dim)
        d.text((rx_l - 6, int(rcy - P["xiao_cy"] * ppm) - 54), "USB-C U-port\n15.6 x 11.6 mm", fill=(180, 52, 20, 255), font=f_dim)

        # Bottom Cross-Section & Spec Box
        d.rounded_rectangle([28, 865, 1612, 1160], radius=10, fill=(255, 255, 255, 255), outline=(180, 195, 215, 255), width=2)
        d.text((48, 878), "C. 2.80 mm Deep Pocket Z-Stackup & Checked Coupled Envelope Summary", fill=(20, 28, 40, 255), font=f_sec)

        sy_z0 = 1118
        z_scale = 10.6
        d.line([(65, sy_z0), (775, sy_z0)], fill=(100, 116, 139, 255), width=2)
        d.text((68, sy_z0 + 6), "Z = 0.00 mm (Build Plate / Smooth Exterior Face — Zero Front Text)", fill=(71, 85, 105, 255), font=f_small)
        d.rectangle([95, int(sy_z0 - 16.0 * z_scale), 135, sy_z0], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        d.rectangle([135, int(sy_z0 - 6.6 * z_scale), 205, sy_z0], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        d.rectangle([205, int(sy_z0 - 4.2 * z_scale), 285, sy_z0], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        d.rectangle([285, int(sy_z0 - 1.4 * z_scale), 330, sy_z0], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        d.rectangle([520, int(sy_z0 - 1.4 * z_scale), 565, sy_z0], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        d.rectangle([565, int(sy_z0 - 4.2 * z_scale), 645, sy_z0], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        d.rectangle([645, int(sy_z0 - 6.6 * z_scale), 715, sy_z0], fill=(242, 128, 48, 255), outline=(120, 53, 15, 255), width=2)
        for bx_b in [162, 672]:
            d.rectangle([bx_b, int(sy_z0 - 6.6 * z_scale), bx_b + 16, int(sy_z0 - 1.6 * z_scale)], fill=(246, 248, 252, 255), outline=(100, 116, 139, 255), width=1)
        # PCB at Z=4.2..5.4 mm; front display envelope at Z=1.75..4.20 mm (0.35..0.50 mm front margin above Z=1.40 floor!)
        d.rectangle([235, int(sy_z0 - 5.4 * z_scale), 615, int(sy_z0 - 4.2 * z_scale)], fill=(29, 78, 216, 255), outline=(15, 23, 42, 255), width=2)
        d.rectangle([292, int(sy_z0 - 4.2 * z_scale), 558, int(sy_z0 - 1.9 * z_scale)], fill=(30, 41, 59, 255), outline=(14, 165, 233, 255), width=2)
        d.polygon([(142, int(sy_z0 - 10.8 * z_scale)), (272, int(sy_z0 - 10.8 * z_scale)), (272, int(sy_z0 - 5.4 * z_scale)), (238, int(sy_z0 - 5.4 * z_scale)), (224, int(sy_z0 - 6.6 * z_scale)), (142, int(sy_z0 - 6.6 * z_scale))], fill=(51, 65, 85, 240), outline=(15, 23, 42, 255))
        d.polygon([(708, int(sy_z0 - 10.8 * z_scale)), (578, int(sy_z0 - 10.8 * z_scale)), (578, int(sy_z0 - 5.4 * z_scale)), (612, int(sy_z0 - 5.4 * z_scale)), (626, int(sy_z0 - 6.6 * z_scale)), (708, int(sy_z0 - 6.6 * z_scale))], fill=(51, 65, 85, 240), outline=(15, 23, 42, 255))
        d.text((298, int(sy_z0 - 3.6 * z_scale)), "2.80 mm Pocket (clears GME 2.30-2.45 mm max)", fill=(224, 242, 254, 255), font=load_font(11, bold=True))
        d.text((310, int(sy_z0 - 8.4 * z_scale)), "Header / FPC / SMDs Open Rearward", fill=(30, 58, 138, 255), font=f_dim)
        d.text((142, int(sy_z0 - 12.8 * z_scale)), "M3x8 + CLG1/CSM1 Bare-Corner Clamp", fill=(51, 65, 85, 255), font=f_dim)
        d.text((92, int(sy_z0 - 17.8 * z_scale)), "16.0 mm Protective Rim", fill=(154, 52, 18, 255), font=f_dim)

        spec_lines = [
            "• Overall Envelope: 168.0 x 157.0 x 16.0 mm (R14.0 corners, 2.80 mm rim, 2.00 mm floor, 1.40 mm bezel skin)",
            "• Printer Fit: Bambu A1 mini (180x180 mm, 6.0x11.5 mm/side margin) & Snapmaker U1 (270x270 mm)",
            "• Coupled XY Alignment: +/-0.50 mm X & Y checked on candidate 35.4x33.5 (measure unknown 1.30\" on CPN R1!)",
            "• Small GME12864-11: +/-0.50 mm XY checked across full 27.5+/-0.5 x 27.8+/-0.2 mm PCB tol & 3.50 mm max thickness",
            "• Discrete Z Stacks (boss_shim - seat_shim = t_pcb - 1.20): 1.20 / 1.60 / 2.00 mm w/ S04 & S08 (+ shim_custom)",
            "• Fasteners: 15x M3 x 8 mm screws (requires 4x MW1 2.60 mm spacers on Mux; blind 1.60 mm floor stop rules)",
            "• Qwiic Routing: 9 usable ports in-place (8 side ch0..7 + upper MAIN J3; lower MAIN J2 blocked by bottom rim)",
        ]
        for idx_l, ln in enumerate(spec_lines):
            d.text((818, 912 + idx_l * 33), ln, fill=(30, 41, 59, 255), font=f_small)

        draw_banner(
            sheet,
            "Orthographic Inspection & Dimension Sheet — XIAO 5-Eye Faceplate (X5F R1)",
            "Single-source geometry from cad/xiao_five_eye_faceplate.scad & cad/parameters.json · Digital CAD check (Not printed)",
            "CAD DIMENSIONS · mm",
            [],
        )
        out3 = IMAGES_DIR / "03-faceplate-and-dimensions.png"
        sheet.convert("RGB").save(out3, optimize=True)
        print(f"Rendered {out3.name}")

    # 4. 04-first-fit-coupon-and-clamps.png — Complete R1 First-Fit Coupon & Coded Hardware Family (CPN R1, CLG1, CSM1, CXO1, MW1, S04, S08)
    out4 = IMAGES_DIR / "04-first-fit-coupon-and-clamps.png"
    cpn_items = [
        {"kind": "stl", "path": str(PRINT_DIR / "fit_coupon_dual_eye.stl"), "loc_mm": [0.0, 24.0, 0.0], "rgba": orange_rgba, "rough": 0.35},
        {"kind": "stl", "path": str(PRINT_DIR / "clamp_large_oled.stl"), "loc_mm": [-50.0, -34.0, 0.0], "rgba": [0.20, 0.26, 0.34, 1.0], "rough": 0.35},
        {"kind": "stl", "path": str(PRINT_DIR / "clamp_large_oled.stl"), "loc_mm": [-30.0, -34.0, 0.0], "rgba": [0.20, 0.26, 0.34, 1.0], "rough": 0.35},
        {"kind": "stl", "path": str(PRINT_DIR / "clamp_small_oled.stl"), "loc_mm": [-8.0, -34.0, 0.0], "rgba": [0.22, 0.34, 0.44, 1.0], "rough": 0.35},
        {"kind": "stl", "path": str(PRINT_DIR / "clamp_small_oled.stl"), "loc_mm": [12.0, -34.0, 0.0], "rgba": [0.22, 0.34, 0.44, 1.0], "rough": 0.35},
        {"kind": "stl", "path": str(PRINT_DIR / "clamp_xiao.stl"), "loc_mm": [42.0, -18.0, 0.0], "rgba": [0.18, 0.40, 0.32, 1.0], "rough": 0.35},
        {"kind": "stl", "path": str(PRINT_DIR / "spacer_mux_2p6mm.stl"), "loc_mm": [36.0, -32.0, 0.0], "rgba": [0.22, 0.46, 0.48, 1.0], "rough": 0.35},
        {"kind": "stl", "path": str(PRINT_DIR / "spacer_mux_2p6mm.stl"), "loc_mm": [52.0, -32.0, 0.0], "rgba": [0.22, 0.46, 0.48, 1.0], "rough": 0.35},
        {"kind": "stl", "path": str(PRINT_DIR / "shim_corner_0p4mm.stl"), "loc_mm": [34.0, -47.0, 0.0], "rgba": [0.82, 0.65, 0.16, 1.0], "rough": 0.35},
        {"kind": "stl", "path": str(PRINT_DIR / "shim_corner_0p8mm.stl"), "loc_mm": [54.0, -47.0, 0.0], "rgba": [0.76, 0.46, 0.14, 1.0], "rough": 0.35},
    ]
    spec4 = {
        "width": 1600,
        "height": 1120,
        "ortho_scale_m": 0.225,
        "cam_pos_mm": [-8.0, -48.0, 220.0],
        "cam_target_mm": [0.0, -3.0, 2.0],
        "cam_up_vec": [0.0, 1.0, 0.0],
        "ground_plane": True,
        "ground_z_mm": 0.0,
        "bg_strength": 0.20,
        "items": cpn_items,
        "out_png": str(out4),
    }
    run_blender(blender, spec4)
    im4 = Image.open(out4).convert("RGBA")
    draw_banner(
        im4,
        "First-Fit Dual-Eye Coupon (CPN R1) & All R1 Molded-ID Hardware Parts",
        "Print first (~57 min, ~30 g PLA, 0 supports) to qualify unknown 1.30\" SH1106 + 0.96\" GME12864-11 fit & M3x8 thread bite",
        "FIRST-FIT COUPON · R1",
        [
            (290, 145, *project_px([P["cpn_lg_x"], 24.0 + P["cpn_bay_y"] + 12.0, 4.2], spec4), "1:1 Large 1.30\" Bay (measure unknown SKU first!)", (56, 189, 248)),
            (1290, 145, *project_px([P["cpn_sm_x"], 24.0 + P["cpn_bay_y"] + 10.0, 4.2], spec4), "1:1 Small 0.96\" GME12864-11 Bay + M3 Test Boss", (250, 204, 21)),
            (260, 560, *project_px([-24.0, 24.0 - 26.2, 2.6], spec4), "Rear Floor IDs: CPN R1 & LG SM", (244, 114, 36)),
            (285, 1030, *project_px([-47.6, -34.0 + 12.0, 4.8], spec4), "2x CLG1 (Large Twin-Corner Clamps)", (56, 189, 248)),
            (745, 1030, *project_px([-5.0, -34.0 + 10.0, 4.8], spec4), "2x CSM1 (Small Twin-Corner Clamps)", (56, 189, 248)),
            (1345, 600, *project_px([51.0, -18.0, 2.8], spec4), "CXO1 (XIAO Bare-End Clamp)", (74, 222, 128)),
            (1355, 785, *project_px([56.0, -32.0, 1.6], spec4), "MW1 (2.60 mm Stepped Mux Spacers)", (45, 212, 191)),
            (1330, 1030, *project_px([54.0 + 7.4, -47.0 + 3.0, 1.7], spec4), "S04 (0.4 mm) & S08 (0.8 mm) L-Handle Shims", (250, 204, 21)),
        ],
    )
    im4.convert("RGB").save(out4, optimize=True)
    print(f"Rendered {out4.name}")


if __name__ == "__main__":
    main()
