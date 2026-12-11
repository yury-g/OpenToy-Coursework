#!/usr/bin/env python3
"""Render 4 clean, annotated Blender 5.1.1 studio views directly from verified
cad/sim/*.stl + official Adafruit #5743 STL for Retro Command Deck (v0.2.1 / R1):
  1. images/01-deck-perspective-preview.png   (3/4 front-left perspective)
  2. images/02-deck-top-control-layout.png    (orthographic top control layout)
  3. images/03-deck-rear-service-view.png     (3/4 rear service & retention view)
  4. images/04-deck-exploded-assembly.png     (exploded rear-load & extraction view)

All callout labels sit strictly outside the model silhouette; anchors projected
after bpy.context.view_layer.update(). Zero private paths hardcoded.
"""

from __future__ import annotations

import json
import math
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

SCRIPT_DIR = Path(__file__).resolve().parent
PROJ_DIR = SCRIPT_DIR.parent
REPO_ROOT = PROJ_DIR.parents[2]
SIM_DIR = PROJ_DIR / "cad" / "sim"
IMAGES_DIR = PROJ_DIR / "images"
GAMEPAD_STL = REPO_ROOT / "hardware" / "qwiic-oled" / "source" / "5743-mini-gamepad-qt.stl"


def find_blender() -> str:
    found = shutil.which("blender")
    if found:
        return found
    for fb in ["/opt/homebrew/bin/blender", "/Applications/Blender.app/Contents/MacOS/Blender"]:
        if os.path.exists(fb):
            return fb
    raise FileNotFoundError("Blender binary not found")


def load_font(size: int, bold: bool = False):
    cands = (
        ["/System/Library/Fonts/Supplemental/Arial Bold.ttf", "/System/Library/Fonts/Helvetica.ttc"]
        if bold
        else ["/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Helvetica.ttc"]
    )
    for p in cands:
        if os.path.exists(p):
            try:
                return ImageFont.truetype(p, size)
            except Exception:
                pass
    return ImageFont.load_default()


def make_clean_simulated_screen_png(out_png: Path) -> None:
    """Clean, minimal dark neutral simulated 800x480 screen (simple calibration reticle;
    technical details live in external legend per review guidance). No fake firmware."""
    w, h = 800, 480
    img = Image.new("RGB", (w, h), (20, 26, 33))
    dr = ImageDraw.Draw(img)
    for x in range(0, w, 40):
        dr.line([(x, 0), (x, h)], fill=(28, 36, 46), width=1)
    for y in range(0, h, 40):
        dr.line([(0, y), (w, y)], fill=(28, 36, 46), width=1)
    dr.rectangle([14, 14, w - 15, h - 15], outline=(76, 136, 170), width=2)
    for cx, cy, sx, sy in [(26, 26, 1, 1), (w - 26, 26, -1, 1), (26, h - 26, 1, -1), (w - 26, h - 26, -1, -1)]:
        dr.line([(cx, cy), (cx + sx * 24, cy)], fill=(130, 198, 228), width=3)
        dr.line([(cx, cy), (cx, cy + sy * 24)], fill=(130, 198, 228), width=3)
    dr.ellipse([w // 2 - 28, h // 2 - 28, w // 2 + 28, h // 2 + 28], outline=(64, 102, 126), width=2)
    dr.line([(w // 2 - 44, h // 2), (w // 2 + 44, h // 2)], fill=(64, 102, 126), width=2)
    dr.line([(w // 2, h // 2 - 44), (w // 2, h // 2 + 44)], fill=(64, 102, 126), width=2)

    f_lg = load_font(32, bold=True)
    f_sm = load_font(19, bold=False)
    box = [130, 186, 670, 294]
    dr.rounded_rectangle(box, radius=10, fill=(24, 32, 42), outline=(232, 146, 62), width=2)
    t1 = "SIMULATED DISPLAY"
    b1 = dr.textbbox((0, 0), t1, font=f_lg)
    dr.text(((w - (b1[2] - b1[0])) / 2, 204), t1, fill=(244, 176, 92), font=f_lg)
    t2 = "7.0\" Active Area · No New Firmware"
    b2 = dr.textbbox((0, 0), t2, font=f_sm)
    dr.text(((w - (b2[2] - b2[0])) / 2, 250), t2, fill=(182, 202, 218), font=f_sm)
    img.save(out_png)


BLENDER_CODE = r"""
import bpy, bmesh, sys, json, math
from mathutils import Vector
from bpy_extras.object_utils import world_to_camera_view

argv = sys.argv[sys.argv.index("--") + 1:]
spec = json.loads(open(argv[0]).read())

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
engines = [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]
scene.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in engines else 'BLENDER_EEVEE'
scene.render.resolution_x = spec["width"]
scene.render.resolution_y = spec["height"]
scene.render.film_transparent = False
if 'AgX' in [i.identifier for i in scene.view_settings.bl_rna.properties['view_transform'].enum_items]:
    scene.view_settings.view_transform = 'AgX'
scene.view_settings.exposure = 0.05

world = bpy.data.worlds.new("StudioWorld")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
if bg:
    bg.inputs[0].default_value = (0.935, 0.948, 0.962, 1.0)
    bg.inputs[1].default_value = 0.44

def make_mat(name, rgba, rough=0.36, metal=0.05):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if rgba[3] < 0.99:
        bsdf.inputs["Alpha"].default_value = rgba[3]
        if hasattr(mat, "blend_method"):
            mat.blend_method = 'BLEND'
        if hasattr(mat, "surface_render_method"):
            mat.surface_render_method = 'BLENDED'
    return mat

MM = 0.001
for idx, item in enumerate(spec["items"]):
    bpy.ops.wm.stl_import(filepath=item["path"], global_scale=MM)
    obj = bpy.context.selected_objects[0]
    obj.name = item.get("name", f"item_{idx}")
    rx, ry, rz = item.get("rot_deg", [0.0, 0.0, 0.0])
    obj.rotation_euler = (math.radians(rx), math.radians(ry), math.radians(rz))
    tx, ty, tz = item.get("loc_mm", [0.0, 0.0, 0.0])
    obj.location = (tx * MM, ty * MM, tz * MM)
    mat = make_mat(f"mat_{idx}", item["rgba"], item.get("rough", 0.36), item.get("metal", 0.05))
    obj.data.materials.clear()
    obj.data.materials.append(mat)

if spec.get("screen_png"):
    tilt = math.radians(-32.0)
    pod_lift = spec.get("screen_pod_lift_mm", 0.0)
    disp_pull = spec.get("screen_disp_pull_mm", 0.0)
    def scr_to_deck(x, y, z):
        y1 = (y + disp_pull) + 2.2
        z1 = z + 68.0 + pod_lift
        y2 = y1 * math.cos(tilt) - z1 * math.sin(tilt)
        z2 = y1 * math.sin(tilt) + z1 * math.cos(tilt)
        return Vector((x * MM, (y2 + 148.0) * MM, (z2 + 34.0) * MM))

    corners = [
        scr_to_deck(-77.44, -0.92, -43.36),
        scr_to_deck( 77.44, -0.92, -43.36),
        scr_to_deck( 77.44, -0.92,  43.36),
        scr_to_deck(-77.44, -0.92,  43.36),
    ]
    mesh = bpy.data.meshes.new("SimScreenQuad")
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    verts = [bm.verts.new(c) for c in corners]
    face = bm.faces.new(verts)
    for loop, uv in zip(face.loops, [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]):
        loop[uv_layer].uv = uv
    bm.to_mesh(mesh)
    bm.free()
    sobj = bpy.data.objects.new("SimScreenQuad", mesh)
    scene.collection.objects.link(sobj)
    smat = bpy.data.materials.new("SimScreenMat")
    smat.use_nodes = True
    nt = smat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(spec["screen_png"])
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    if "Emission Color" in bsdf.inputs:
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = 0.72
    bsdf.inputs["Roughness"].default_value = 0.14
    sobj.data.materials.append(smat)

bpy.ops.mesh.primitive_plane_add(size=4.5, location=(0, 0.12, -0.0003))
plane = bpy.context.selected_objects[0]
plane.data.materials.append(make_mat("DeskPlane", (0.895, 0.91, 0.928, 1.0), rough=0.88, metal=0.0))

for lname, loc, energy, col in spec["lights"]:
    ld = bpy.data.lights.new(name=lname, type='SUN')
    ld.energy = energy
    ld.color = col
    ld.angle = math.radians(9.0)
    lo = bpy.data.objects.new(name=lname, object_data=ld)
    scene.collection.objects.link(lo)
    direction = (Vector((0, 0.12, 0.06)) - Vector(loc)).normalized()
    lo.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()

cam_data = bpy.data.cameras.new("Cam")
cam_data.type = spec["cam_type"]
if spec["cam_type"] == "ORTHO":
    cam_data.ortho_scale = spec["ortho_scale_m"]
else:
    cam_data.lens = spec.get("lens_mm", 40.0)
cam_obj = bpy.data.objects.new("Cam", cam_data)
scene.collection.objects.link(cam_obj)
scene.camera = cam_obj
cam_loc = Vector([v * MM for v in spec["cam_loc_mm"]])
cam_tgt = Vector([v * MM for v in spec["cam_tgt_mm"]])
cam_obj.location = cam_loc
cam_obj.rotation_euler = (cam_tgt - cam_loc).normalized().to_track_quat('-Z', 'Y').to_euler()
bpy.context.view_layer.update()

projected = {}
for label, pt_mm in spec.get("anchors_mm", {}).items():
    ndc = world_to_camera_view(scene, cam_obj, Vector([v * MM for v in pt_mm]))
    projected[label] = [round(ndc.x * spec["width"], 1), round((1.0 - ndc.y) * spec["height"], 1)]
if spec.get("anchors_out"):
    open(spec["anchors_out"], "w").write(json.dumps(projected, indent=2))

scene.render.filepath = spec["out_png"]
bpy.ops.render.render(write_still=True)
"""


def draw_callout(dr, anchor, box_pos, title, subtitle, accent, align_right=False):
    f_t = load_font(16, bold=True)
    f_s = load_font(13, bold=False)
    tb1 = dr.textbbox((0, 0), title, font=f_t)
    w1, h1 = tb1[2] - tb1[0], tb1[3] - tb1[1]
    tb2 = dr.textbbox((0, 0), subtitle, font=f_s)
    w2, h2 = tb2[2] - tb2[0], tb2[3] - tb2[1]
    pad_x, pad_y = 10, 7
    bw = max(w1, w2) + pad_x * 2 + 6
    bh = h1 + h2 + 4 + pad_y * 2
    bx, by = box_pos
    if align_right:
        x0, x1, edge_x = bx - bw, bx, bx - bw
    else:
        x0, x1, edge_x = bx, bx + bw, bx + bw
    y0, y1 = by - bh / 2, by + bh / 2
    ax, ay = anchor
    dr.line([(ax, ay), (edge_x, by)], fill=(255, 255, 255), width=4)
    dr.line([(ax, ay), (edge_x, by)], fill=accent, width=2)
    dr.ellipse([ax - 5, ay - 5, ax + 5, ay + 5], fill=accent, outline=(255, 255, 255), width=2)
    dr.rounded_rectangle([x0, y0, x1, y1], radius=6, fill=(252, 253, 255, 242), outline=accent, width=2)
    dr.rectangle([x0, y0 + 2, x0 + 5, y1 - 2], fill=accent)
    dr.text((x0 + pad_x + 4, y0 + pad_y - 1), title, fill=(20, 28, 38), font=f_t)
    dr.text((x0 + pad_x + 4, y0 + pad_y + h1 + 3), subtitle, fill=(72, 84, 98), font=f_s)


def annotate(raw_png: Path, out_png: Path, anchors: dict, title: str, subtitle: str, callouts: list, extra_fn=None) -> None:
    base = Image.open(raw_png).convert("RGBA")
    w, h = base.size
    ov = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    dr = ImageDraw.Draw(ov)

    dr.rectangle([0, 0, w, 76], fill=(22, 29, 38, 242))
    dr.text((24, 13), title, fill=(244, 248, 252), font=load_font(24, True))
    dr.text((24, 46), subtitle, fill=(176, 194, 212), font=load_font(14, False))

    pill_txt = "CAD FIRST-FIT R1 · PHYSICAL FIT NOT TESTED"
    pb = dr.textbbox((0, 0), pill_txt, font=load_font(15, True))
    pw = (pb[2] - pb[0]) + 26
    dr.rounded_rectangle([w - pw - 22, 18, w - 22, 56], radius=8, fill=(214, 86, 44, 255))
    dr.text((w - pw - 9, 28), pill_txt, fill=(255, 255, 255), font=load_font(15, True))

    for ak, pos, t, sub, acc, ar in callouts:
        draw_callout(dr, tuple(anchors[ak]), pos, t, sub, acc, ar)

    if extra_fn:
        extra_fn(dr, anchors)

    fy = h - 98
    dr.rectangle([0, fy, w, h], fill=(22, 29, 38, 244))
    f_ft = load_font(12, True)
    f_f = load_font(12, False)
    swatches = [
        ((224, 98, 32), "SP1 R1 Pod (216x134 bezel / 145.5 full)"),
        ((74, 84, 98), "SP2L/R M3 Bars"),
        ((48, 56, 68), "TR1 R1 Tray (260x240x54)"),
        ((217, 78, 78), "CLP R2 Canonical Clips"),
        ((18, 134, 128), "ABX00107 (Sourced PCB + Illus. Z/Cap)"),
        ((78, 96, 178), "Adafruit #5743 (Official STL)"),
        ((242, 140, 38), "Future COM-15168 (Reservation)"),
    ]
    sx = 22
    for col, txt in swatches:
        dr.rounded_rectangle([sx, fy + 12, sx + 13, fy + 25], radius=3, fill=col, outline=(255, 255, 255), width=1)
        dr.text((sx + 18, fy + 12), txt, fill=(226, 234, 242), font=f_f)
        tb = dr.textbbox((0, 0), txt, font=f_f)
        sx += (tb[2] - tb[0]) + 30

    dr.text((22, fy + 40), "U1 PRIMARY (270 x 270 mm): ALL 5 plates slice 100% SUPPORTS OFF & BRIM OFF (TR1 260x240, SP1+4xSP2 216x199, Fit 1A 17.4 g, Fit 1B 80.3 g). | A1 MINI: Dimension assessment only (no A1 slices; full split pending).", fill=(250, 206, 134), font=f_ft)
    dr.text((22, fy + 66), "PROVENANCE: Waveshare SKU 27078 843 STEP leaf AABBs checked inside SP1 cavity (18.40 mm real depth); routes use dimension-based envelope (modeled sampled clearance, physical fit pending); neutral display; zero servos.", fill=(176, 194, 212), font=f_f)

    Image.alpha_composite(base, ov).convert("RGB").save(out_png)


def scr_offset_vec(pod_lift: float, pull_y: float) -> list[float]:
    """Deck-world displacement matching screen_to_deck(pod_lift) + translate([0, pull_y, 0])."""
    tilt = math.radians(-32.0)
    dy = pull_y * math.cos(tilt) - pod_lift * math.sin(tilt)
    dz = pull_y * math.sin(tilt) + pod_lift * math.cos(tilt)
    return [0.0, round(dy, 3), round(dz, 3)]


def main() -> int:
    blender = find_blender()
    IMAGES_DIR.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        sim_png = tmp / "sim_screen.png"
        make_clean_simulated_screen_png(sim_png)
        bpy_script = tmp / "render.py"
        bpy_script.write_text(BLENDER_CODE, encoding="utf-8")

        def base_items(pod_lift=0.0, disp_pull=0.0, ret_pull=0.0, car_lift=0.0, show_corridors=True):
            pod_loc = scr_offset_vec(pod_lift, 0.0)
            disp_loc = scr_offset_vec(pod_lift, disp_pull)
            ret_loc = scr_offset_vec(pod_lift, ret_pull)
            rscrew_loc = scr_offset_vec(pod_lift, ret_pull + (14.0 if ret_pull > 0 else 0.0))
            clips_stl = "asm_clips_pinched.stl" if car_lift > 0.5 else "asm_clips.stl"
            items = [
                {"name": "ControlTray", "path": str(SIM_DIR / "asm_control_tray.stl"), "rgba": [0.17, 0.20, 0.24, 1.0], "rough": 0.44, "metal": 0.04},
                {"name": "ScreenPod", "path": str(SIM_DIR / "asm_screen_pod.stl"), "loc_mm": pod_loc, "rgba": [0.86, 0.36, 0.11, 1.0], "rough": 0.34, "metal": 0.04},
                {"name": "ScreenRetainers", "path": str(SIM_DIR / "asm_screen_retainers.stl"), "loc_mm": ret_loc, "rgba": [0.30, 0.35, 0.42, 1.0], "rough": 0.36, "metal": 0.08},
                {"name": "Carriers", "path": str(SIM_DIR / "asm_carriers.stl"), "loc_mm": [0.0, 0.0, car_lift], "rgba": [0.35, 0.41, 0.48, 1.0], "rough": 0.38, "metal": 0.05},
                {"name": "Clips", "path": str(SIM_DIR / clips_stl), "loc_mm": [0.0, 0.0, car_lift], "rgba": [0.82, 0.24, 0.24, 1.0], "rough": 0.35, "metal": 0.02},
                {"name": "ScreenGlass", "path": str(SIM_DIR / "asm_screen_glass.stl"), "loc_mm": disp_loc, "rgba": [0.05, 0.06, 0.075, 1.0], "rough": 0.10, "metal": 0.15},
                {"name": "ScreenRear", "path": str(SIM_DIR / "asm_screen_rear_module.stl"), "loc_mm": disp_loc, "rgba": [0.10, 0.42, 0.22, 1.0], "rough": 0.38, "metal": 0.18},
                {"name": "KnobsPCB", "path": str(SIM_DIR / "asm_knobs_pcb.stl"), "loc_mm": [0.0, 0.0, car_lift], "rgba": [0.05, 0.46, 0.44, 1.0], "rough": 0.35, "metal": 0.12},
                {"name": "KnobsShafts", "path": str(SIM_DIR / "asm_knobs_shafts.stl"), "loc_mm": [0.0, 0.0, car_lift], "rgba": [0.74, 0.77, 0.80, 1.0], "rough": 0.22, "metal": 0.85},
                {"name": "KnobsCaps", "path": str(SIM_DIR / "asm_knobs_caps.stl"), "loc_mm": [0.0, 0.0, car_lift], "rgba": [0.14, 0.16, 0.19, 1.0], "rough": 0.28, "metal": 0.15},
                {"name": "Adafruit5743", "path": str(GAMEPAD_STL), "loc_mm": [6.60, 20.57, 15.82 + car_lift], "rgba": [0.22, 0.30, 0.62, 1.0], "rough": 0.36, "metal": 0.12},
                {"name": "FastenersNuts", "path": str(SIM_DIR / "asm_fasteners_nuts.stl"), "loc_mm": pod_loc, "rgba": [0.72, 0.75, 0.80, 1.0], "rough": 0.22, "metal": 0.90},
                {"name": "FastenersRetainers", "path": str(SIM_DIR / "asm_fasteners_retainers.stl"), "loc_mm": rscrew_loc, "rgba": [0.78, 0.80, 0.84, 1.0], "rough": 0.20, "metal": 0.90},
                {"name": "FastenersBoards", "path": str(SIM_DIR / "asm_fasteners_boards.stl"), "loc_mm": [0.0, 0.0, car_lift], "rgba": [0.78, 0.80, 0.84, 1.0], "rough": 0.20, "metal": 0.90},
                {"name": "FastenersCheekL", "path": str(SIM_DIR / "asm_fasteners_cheek_left.stl"), "loc_mm": [-18.0 if pod_lift > 0.5 else 0.0, 0.0, 0.0], "rgba": [0.78, 0.80, 0.84, 1.0], "rough": 0.20, "metal": 0.90},
                {"name": "FastenersCheekR", "path": str(SIM_DIR / "asm_fasteners_cheek_right.stl"), "loc_mm": [18.0 if pod_lift > 0.5 else 0.0, 0.0, 0.0], "rgba": [0.78, 0.80, 0.84, 1.0], "rough": 0.20, "metal": 0.90},
                {"name": "FutureCOMPCB", "path": str(SIM_DIR / "asm_future_com15168_pcb.stl"), "rgba": [0.96, 0.56, 0.14, 0.52], "rough": 0.25, "metal": 0.0},
                {"name": "FutureCOMEnv", "path": str(SIM_DIR / "asm_future_com15168_env.stl"), "rgba": [0.98, 0.62, 0.18, 0.28], "rough": 0.22, "metal": 0.0},
            ]
            if show_corridors:
                items.append({"name": "Corridors", "path": str(SIM_DIR / "asm_service_corridors.stl"), "rgba": [0.20, 0.68, 0.88, 0.20], "rough": 0.20, "metal": 0.0})
            return items

        front_lights = [
            ("Key", (-0.35, -0.45, 0.50), 3.3, (1.0, 0.985, 0.96)),
            ("Fill", (0.45, -0.25, 0.36), 1.4, (0.91, 0.955, 1.0)),
            ("Rim", (0.05, 0.52, 0.34), 1.9, (0.97, 0.985, 1.0)),
        ]
        rear_lights = [
            ("Key", (0.38, 0.50, 0.48), 3.3, (1.0, 0.985, 0.96)),
            ("Fill", (-0.42, 0.32, 0.36), 1.5, (0.91, 0.955, 1.0)),
            ("Rim", (-0.05, -0.45, 0.34), 1.6, (0.97, 0.985, 1.0)),
        ]

        # 1. Perspective Front Preview
        def run_view(tag, out_png, cam_type, cam_loc, cam_tgt, items, lights, anchors, title, subtitle, callouts, lens=40.0, ortho=0.52, pod_lift=0.0, disp_pull=0.0, extra_fn=None):
            raw = tmp / f"raw_{tag}.png"
            anc = tmp / f"anc_{tag}.json"
            sp = {
                "width": 1920, "height": 1200, "items": items, "screen_png": str(sim_png),
                "screen_pod_lift_mm": pod_lift, "screen_disp_pull_mm": disp_pull,
                "cam_type": cam_type, "lens_mm": lens, "ortho_scale_m": ortho,
                "cam_loc_mm": cam_loc, "cam_tgt_mm": cam_tgt, "lights": lights,
                "anchors_mm": anchors, "anchors_out": str(anc), "out_png": str(raw),
            }
            sf = tmp / f"spec_{tag}.json"
            sf.write_text(json.dumps(sp))
            res = subprocess.run([blender, "--background", "--python", str(bpy_script), "--", str(sf)], capture_output=True, text=True)
            if res.returncode != 0 or not raw.exists():
                raise RuntimeError(f"Blender failed ({tag}): {res.stderr[-800:]}")
            annotate(raw, out_png, json.loads(anc.read_text()), title, subtitle, callouts, extra_fn=extra_fn)
            print(f"  Rendered -> {out_png.name}")

        run_view(
            "persp", IMAGES_DIR / "01-deck-perspective-preview.png",
            "PERSP", [-290.0, -455.0, 340.0], [0.0, 122.0, 58.0],
            base_items(), front_lights,
            {
                "pod": [-82.0, 212.0, 134.0], "usbc": [-124.0, 178.0, 74.0], "com": [-88.0, 56.0, 32.0],
                "bay": [-30.0, 26.0, 8.0], "top_sw": [6.0, 216.0, 144.0], "k3": [88.0, 88.0, 38.0],
                "gp": [32.0, 32.0, 24.0], "cheek": [116.0, 180.0, 42.0],
            },
            "RETRO COMMAND DECK (R1) — ASSEMBLED PERSPECTIVE PREVIEW",
            "Assembled: 260.0 W x 250.5 D x 146.9 H mm | 32 deg tilt (reversible) | 5-Piece Rear-Loading Pod (SP1 + 4x SP2) + Open 6-Station ModMount Tray",
            [
                ("pod", (26, 145), "5-Piece Screen Pod: SP1 R1 + 4x SP2L/R Bars", "216x134 bezel (145.5 full); designed metal-standoff load path (fit pending)", (212, 108, 36), False),
                ("usbc", (26, 295), "Dual USB-C Portal (-X: Type_C1 + Type_C2)", "Modeled sampled 41 mm plug + strain-relief clearance (0.000 mm3)", (42, 128, 178), False),
                ("com", (26, 560), "RESERVED FUTURE BAY: SparkFun COM-15168", "Translucent ONLY (not installed): 25.4x50.8 PCB + Ø46 sweep + ±X plugs", (218, 118, 22), False),
                ("bay", (26, 815), "Open 6-Station ModMount v0.1 Tray (TR1 R1)", "Canonical CLP R2 at 6 designed lock stations; NO fixed perforated faceplate", (62, 86, 110), False),
                ("top_sw", (1894, 145), "Top-Rear Access: K1 RESET / K2 BOOT / SW1", "Plus rear H1/H2/J3..J8 & seated-clear downward SD1 microSD eject", (42, 128, 178), True),
                ("k3", (1894, 375), "3x ABX00107 Knobs on Supportless KNC R1 Carriers", "56 mm pitch · sourced PCB/shaft + ILLUSTRATIVE Ø22 caps & Z", (18, 134, 128), True),
                ("gp", (1894, 635), "Adafruit #5743 Gamepad QT on PAD R1 (Official STL)", "4x M2.5x6 bosses · +Y CONN3 Qwiic clear of K2 & front pinch reach", (78, 96, 178), True),
                ("cheek", (1894, 835), "Captive M3x16 Cheek Lock + Rear 132x44x39 Bus Bay", "Drop-in M3 hex nuts in SP1; 3-knob isolation & 3.3 V dist. PENDING", (148, 74, 156), True),
            ],
        )

        # 2. Top Control Layout (Orthographic)
        def draw_pitch_bars(dr, anchors):
            f_p = load_font(14, True)
            k1, k2, k3 = anchors["k1"], anchors["k2"], anchors["k3"]
            dy = min(k1[1], k2[1]) - 64
            for pa, pb in [(k1, k2), (k2, k3)]:
                dr.line([(pa[0], pa[1] - 24), (pa[0], dy - 4)], fill=(14, 116, 112), width=2)
                dr.line([(pb[0], pb[1] - 24), (pb[0], dy - 4)], fill=(14, 116, 112), width=2)
                dr.line([(pa[0], dy), (pb[0], dy)], fill=(14, 116, 112), width=3)
                mx = (pa[0] + pb[0]) / 2
                lbl = "56.0 mm"
                tb = dr.textbbox((0, 0), lbl, font=f_p)
                tw, th = tb[2] - tb[0], tb[3] - tb[1]
                dr.rounded_rectangle([mx - tw / 2 - 7, dy - th / 2 - 4, mx + tw / 2 + 7, dy + th / 2 + 4], radius=4, fill=(252, 253, 255, 245), outline=(14, 116, 112), width=2)
                dr.text((mx - tw / 2, dy - th / 2 - 1), lbl, fill=(14, 92, 88), font=f_p)

        run_view(
            "top", IMAGES_DIR / "02-deck-top-control-layout.png",
            "ORTHO", [0.0, 122.0, 560.0], [0.0, 124.0, 16.0],
            base_items(), front_lights,
            {
                "usbc": [-124.0, 178.0, 74.0], "trough": [-65.0, 134.0, 10.0], "com": [-88.0, 56.0, 32.0],
                "sp": [-24.0, 32.0, 8.0], "bus": [40.0, 218.0, 24.0], "k1": [-24.0, 88.0, 38.0],
                "k2": [32.0, 88.0, 38.0], "k3": [88.0, 88.0, 38.0], "gap": [32.0, 55.0, 12.0], "gp": [32.0, 32.0, 24.0],
            },
            "RETRO COMMAND DECK (R1) — TOP CONTROL LAYOUT & 6 DESIGNED LOCK STATIONS",
            "Open 240 x 112 mm bay: 6 designed ModMount v0.1 lock stations (J, K1, K2, K3, SP, GP; physical fit pending) + interstitial 8 mm indexing bosses",
            [
                ("usbc", (24, 195), "Dual USB-C Portal (-X)", "Modeled sampled 41 mm plug extraction clear of TR1 & SP1", (42, 128, 178), False),
                ("trough", (24, 370), "22 mm Full-Width Cable Trough", "Routes isolated knob & gamepad Qwiic leads under screen", (58, 108, 152), False),
                ("com", (24, 580), "Station J: FUTURE COM-15168 (NOT INSTALLED)", "Full 25.4x50.8 mm PCB (6x Ø3.302) + Ø46 sweep + ±14 mm plugs", (218, 118, 22), False),
                ("sp", (24, 800), "Station SP: Spare Designed Lock Station (-24, 32)", "Fits <=32 mm carrier (knob/sensor) w/ >=16 mm clearance to GP", (62, 86, 110), False),
                ("bus", (1896, 195), "Rear Bus / Isolation Bay (132 x 44 x 39 mm)", "Open behind tilted pod; 3-knob isolation & 3.3 V dist. PENDING", (148, 74, 156), True),
                ("k3", (1896, 470), "Stations K1..K3: 3x ABX00107 Knobs (KNC R1)", "56 mm pitch (34 mm cap gap) · +Y isolated JST-SH trajectories", (18, 134, 128), True),
                ("gap", (1896, 650), "24.1 mm Gamepad-to-Knob Corridor", "Modeled sampled 0..15 mm +Y JST-SH plug pull behind #5743 CONN3", (62, 86, 110), True),
                ("gp", (1896, 825), "Station GP: Adafruit #5743 Gamepad (PAD R1)", "50.8 x 22.86 mm · official STL · front-lower CLP R2 pinch reach", (78, 96, 178), True),
            ],
            ortho=0.535, extra_fn=draw_pitch_bars,
        )

        # 3. Rear Service & Retention View (3/4 rear-right looking forward!)
        run_view(
            "rear", IMAGES_DIR / "03-deck-rear-service-view.png",
            "PERSP", [245.0, 495.0, 275.0], [0.0, 155.0, 68.0],
            base_items(show_corridors=True), rear_lights,
            {
                "sp2r": [82.0, 198.0, 112.0], "sp2l": [-82.0, 198.0, 112.0], "h1": [48.0, 198.0, 82.0],
                "sd1": [-36.0, 172.0, 56.0], "top_sw": [5.0, 212.0, 134.0], "bus": [10.0, 222.0, 24.0],
                "nut": [104.0, 180.0, 40.0], "usbc": [-120.0, 178.0, 76.0],
            },
            "RETRO COMMAND DECK (R1) — REAR SERVICEABILITY & DESIGNED STANDOFF RETENTION",
            "Full open rear plenum (18.4 mm past deepest 17.6 mm STEP AABB), 4x SP2L/SP2R M3 clamp bars, captive M3 cheek nuts & open bus bay",
            [
                ("sp2r", (26, 165), "SP2R R1 Rear M3 Clamp Bars (Qty 2, Supports OFF)", "M3x8 into Waveshare standoffs + M3x12 into SP1 wall (fit/engagement pending)", (74, 84, 98), False),
                ("h1", (26, 355), "H1 HY2.0 I2C, H2 (3.3 V), J3/J6/J7/J8 Access", "Open straight-back +Y plug trajectory; H1 vs JST-SH power crossover", (42, 128, 178), False),
                ("nut", (26, 595), "Captive M3 Hex Nut Drop-In + M3x16 Cheek Bolt", "Drop-in rear slot at X=+/-101.5 (zero heat-set tool); 0.000 mm coaxial", (148, 74, 156), False),
                ("bus", (26, 820), "Open Rear Accessory Bus Bay (132 x 44 x 39 mm)", "Clear behind tilted pod + under-pod cable plenum (zero servos inside)", (148, 74, 156), False),
                ("top_sw", (1894, 165), "Top-Rear Service Slot: K1 RESET / K2 BOOT / SW1", "Direct top-rear finger/tool access without removing screen pod", (42, 128, 178), True),
                ("sp2l", (1894, 365), "SP2L R1 Left M3 Clamp Bars (Qty 2)", "Straddles 43 mm dual USB-C portal cleanly; zero modeled PCB overlap", (74, 84, 98), True),
                ("usbc", (1894, 595), "Left Dual USB-C Portal (-X)", "Type_C1 (UART1 CH343P) + Type_C2 (Native USB) full plug extraction", (42, 128, 178), True),
                ("sd1", (1894, 820), "SD1 microSD Downward Eject Corridor", "Modeled sampled 0.000 mm3 card + 20 mm finger block clearance", (18, 134, 128), True),
            ],
        )

        # 4. Exploded Rear-Loading & Extraction View (proves real P1 display assembly + pod/carrier lift!)
        run_view(
            "exploded", IMAGES_DIR / "04-deck-exploded-assembly.png",
            "PERSP", [-365.0, -475.0, 395.0], [10.0, 155.0, 92.0],
            base_items(pod_lift=48.0, disp_pull=55.0, ret_pull=100.0, car_lift=28.0, show_corridors=False), front_lights,
            {
                "sp1": [-86.0, 232.0, 175.0], "disp": [20.0, 265.0, 148.0], "sp2": [96.0, 300.0, 138.0],
                "tongues": [-86.0, 174.0, 74.0], "knc": [88.0, 88.0, 62.0], "pad": [32.0, 32.0, 50.0],
                "tr1": [-90.0, 18.0, 12.0],
            },
            "RETRO COMMAND DECK (R1) — ILLUSTRATIVE EXPLODED REAR-LOAD & EXTRACTION VIEW",
            "Modeled discrete-sampled 0.000 mm3 sequential routes: Display envelope into SP1 -> 4x SP2 bars -> 5-piece pod into TR1 saddle (fit pending)",
            [
                ("sp1", (26, 150), "1. SP1 R1 Front Pod Shell (193.96 x 111.76 Cavity)", "Prints front-down Supports OFF; 3 mm front lip frames glass perimeter", (212, 108, 36), False),
                ("tongues", (26, 420), "4. Rigid Pod-to-Tray Slide Extraction (+Z_scr)", "Unlock cheek bolts first -> tongues slide clear of seated controls", (62, 86, 110), False),
                ("tr1", (26, 770), "5. TR1 R1 Open Control Tray (Supports OFF)", "6 designed ModMount v0.1 lock stations + rear bus bay", (48, 56, 68), False),
                ("disp", (1894, 150), "2. Modeled Waveshare 7\" Display Envelope Slides In", "Dimension-based glass+rear envelope: 0.000 mm3 across 6 sampled poses", (18, 134, 128), True),
                ("sp2", (1894, 370), "3. SP2L/SP2R Rear M3 Clamp Bars (Qty 4)", "Designed metal-standoff load path (stop test if glass stressed/bottoms)", (74, 84, 98), True),
                ("knc", (1894, 600), "6. KNC R1 Knob Carriers + Pinched CLP R2 Clips", "Canonical 1.40 mm/side pinched state -> straight +Z lift (sampled 0.000)", (18, 134, 128), True),
                ("pad", (1894, 810), "7. PAD R1 Gamepad Carrier + #5743 STL", "Canonical pinched CLP R2 -> straight +Z lift clear of neighbors", (78, 96, 178), True),
            ],
            lens=38.0, pod_lift=48.0, disp_pull=55.0,
        )

    print("[DONE] All 4 clean studio views rendered.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
