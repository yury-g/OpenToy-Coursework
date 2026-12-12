#!/usr/bin/env python3
"""Render R5 DUPLO Folding Saddle Blender studio views + exact trimesh STL cross-sections."""

from __future__ import annotations

import json
import math
import subprocess
import tempfile
from pathlib import Path

import numpy as np
import trimesh as tm
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
CAD_DIR = ROOT / "cad"
SCENE_DIR = ROOT / "scene"
PRINT_DIR = ROOT / "print"
IMG_DIR = ROOT / "images"
VERIFY_DIR = ROOT / "verification"
BLENDER_BIN = "/Applications/Blender.app/Contents/MacOS/Blender"


def load_font(sz: int, bold: bool = False):
    cands = (
        ["/System/Library/Fonts/Supplemental/Arial Bold.ttf", "/System/Library/Fonts/Helvetica.ttc"]
        if bold
        else ["/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Helvetica.ttc"]
    )
    for p in cands:
        if Path(p).exists():
            try:
                return ImageFont.truetype(p, sz)
            except Exception:
                pass
    return ImageFont.load_default()


def build_sim_screen_png(out_png: Path) -> None:
    w, h = 1024, 576
    im = Image.new("RGB", (w, h), (22, 30, 42))
    dr = ImageDraw.Draw(im)
    for x in range(0, w, 48):
        dr.line([(x, 0), (x, h)], fill=(30, 42, 58), width=1)
    for y in range(0, h, 48):
        dr.line([(0, y), (w, y)], fill=(30, 42, 58), width=1)
    dr.rectangle([28, 28, w - 28, h - 28], outline=(96, 128, 168), width=4)
    dr.rounded_rectangle([165, 190, w - 165, h - 190], radius=16, fill=(28, 38, 52), outline=(224, 152, 92), width=4)
    dr.text((w // 2, h // 2 - 22), "SIMULATED DISPLAY", fill=(238, 180, 120), anchor="mm", font=load_font(44, True))
    dr.text((w // 2, h // 2 + 28), '7.0" Active Area · R5 DUPLO Saddle · Reused SH1 R3', fill=(180, 200, 220), anchor="mm", font=load_font(21, False))
    im.transpose(Image.FLIP_TOP_BOTTOM).save(out_png)


def run_blender_renders(raw_dir: Path, tex_png: Path, scene_doc: dict) -> None:
    raw_dir.mkdir(parents=True, exist_ok=True)
    ax = scene_doc["axis"]
    open_ang = scene_doc["open"]
    parts_json = json.dumps(scene_doc["parts"])
    script = f"""
import bpy, json, math, mathutils
from bpy_extras.object_utils import world_to_camera_view
from pathlib import Path

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_EEVEE'
scene.render.resolution_x = 1920
scene.render.resolution_y = 1080
scene.view_settings.view_transform = 'Standard'

world = bpy.data.worlds.new("Studio")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
if bg:
    bg.inputs[0].default_value = (0.78, 0.80, 0.82, 1.0)
    bg.inputs[1].default_value = 0.72

def make_mat(name, rgba, rough=0.42, metallic=0.0, alpha=1.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metallic
    if alpha < 0.99:
        bsdf.inputs["Alpha"].default_value = alpha
        if hasattr(m, "blend_method"):
            m.blend_method = 'BLEND'
    return m

def make_screen_mat():
    m = bpy.data.materials.new("ScreenSim")
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(r"{tex_png}")
    tex.extension = 'CLIP'
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], tex.inputs["Vector"])
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = 0.80
    bsdf.inputs["Roughness"].default_value = 0.15
    return m

mats = {{
    "base":    make_mat("Base_Slate",      (0.34, 0.41, 0.48, 1.0), rough=0.44),
    "pivot":   make_mat("Hinge_Coral",     (0.80, 0.34, 0.30, 1.0), rough=0.38),
    "lid":     make_mat("SH1_Terracotta",  (0.82, 0.56, 0.36, 1.0), rough=0.38),
    "carrier": make_mat("Carrier_Cream",   (0.86, 0.83, 0.76, 1.0), rough=0.42),
    "glass":   make_mat("Glass_Dark",      (0.05, 0.07, 0.10, 1.0), rough=0.12),
    "active":  make_screen_mat(),
    "rear":    make_mat("PCB_Green",       (0.16, 0.44, 0.28, 1.0), rough=0.45),
    "board":   make_mat("Knob_Teal",       (0.10, 0.54, 0.50, 1.0), rough=0.42),
    "shaft":   make_mat("Metal_Steel",     (0.72, 0.75, 0.78, 1.0), rough=0.25, metallic=0.85),
    "knob":    make_mat("Cap_Charcoal",    (0.22, 0.25, 0.28, 1.0), rough=0.35),
    "pad":     make_mat("Gamepad_Blue",    (0.22, 0.32, 0.62, 1.0), rough=0.42),
    "reserve": make_mat("COM_Amber",       (0.92, 0.62, 0.18, 1.0), rough=0.35, alpha=0.40),
}}

def add_light(name, loc, energy, size=0.6):
    ld = bpy.data.lights.new(name, type='AREA')
    ld.energy = energy
    ld.size = size
    obj = bpy.data.objects.new(name, ld)
    scene.collection.objects.link(obj)
    obj.location = loc
    d = mathutils.Vector((0.0, 0.085, 0.045)) - obj.location
    obj.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()

add_light("Key",  (-0.35, -0.35, 0.45), 3.4, 0.55)
add_light("Fill", ( 0.42, -0.25, 0.32), 1.8, 0.70)
add_light("Rim",  ( 0.05,  0.48, 0.38), 2.4, 0.65)

cam_d = bpy.data.cameras.new("Cam")
cam = bpy.data.objects.new("Cam", cam_d)
scene.collection.objects.link(cam)
scene.camera = cam

def set_cam(loc, target, lens=50.0, ortho=False, ortho_scale=0.38):
    cam.location = mathutils.Vector(loc)
    d = mathutils.Vector(target) - cam.location
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    cam_d.type = 'ORTHO' if ortho else 'PERSP'
    if ortho: cam_d.ortho_scale = ortho_scale
    else:     cam_d.lens = lens

root = Path(r"{ROOT}")
parts = json.loads(r'''{parts_json}''')
pivot_empty = bpy.data.objects.new("LidPivot", None)
scene.collection.objects.link(pivot_empty)
pivot_empty.location = ({ax[0]*0.001}, {ax[1]*0.001}, {ax[2]*0.001})

for p in parts:
    bpy.ops.wm.stl_import(filepath=str(root / p["file"]), global_scale=0.001)
    obj = bpy.context.active_object
    fn = Path(p["file"]).stem
    if fn == "glass": mkey = "glass"
    elif fn == "active": mkey = "active"
    elif fn == "rear": mkey = "rear"
    elif fn.startswith("board"): mkey = "board"
    elif fn.startswith("shaft"): mkey = "shaft"
    elif fn.startswith("knob"): mkey = "knob"
    else: mkey = p["role"]
    obj.data.materials.clear()
    obj.data.materials.append(mats[mkey])
    if p["lid"]:
        obj.parent = pivot_empty
        obj.matrix_parent_inverse = pivot_empty.matrix_world.inverted()

def proj(pt_mm):
    co = world_to_camera_view(scene, cam, mathutils.Vector((pt_mm[0]*0.001, pt_mm[1]*0.001, pt_mm[2]*0.001)))
    return [int(round(co.x * 1920)), int(round((1.0 - co.y) * 1080)) + 72]

anchors = {{}}

# 1. OPEN 110 DEG PERSPECTIVE (pulled back so full SH1 R3 top bezel fits cleanly)
pivot_empty.rotation_euler = (-math.radians({open_ang}), 0.0, 0.0)
bpy.context.view_layer.update()
set_cam((-0.275, -0.415, 0.320), (0.002, 0.105, 0.092), lens=44.0)
bpy.context.view_layer.update()
anchors["01"] = {{
    "sh1":     proj((-82.0, 178.0, 165.0)),
    "hinge":   proj(( 93.8, 158.0,  62.0)),
    "carrier": proj(( 64.0,  84.0,  26.0)),
    "future":  proj((-80.0,  58.0,  28.0)),
    "pad":     proj(( 32.0,  28.0,  18.0)),
}}
scene.render.filepath = r"{raw_dir / '01_open.png'}"
bpy.ops.render.render(write_still=True)

# 3. TOP ORTHOGRAPHIC LAYOUT (OPEN 110 DEG)
set_cam((0.0, 0.105, 0.48), (0.0, 0.105, 0.02), ortho=True, ortho_scale=0.41)
bpy.context.view_layer.update()
anchors["03"] = {{
    "hinge":   proj((-93.8, 158.0,  59.0)),
    "bus":     proj((  0.0, 150.0,   4.0)),
    "future":  proj((-80.0,  55.0,  25.0)),
    "knobs":   proj(( 64.0,  84.0,  37.0)),
    "pad":     proj(( 32.0,  28.0,  20.0)),
}}
scene.render.filepath = r"{raw_dir / '03_top.png'}"
bpy.ops.render.render(write_still=True)

# 2. FOLDED 0 DEG TRAVEL CLAMSHELL
pivot_empty.rotation_euler = (0.0, 0.0, 0.0)
bpy.context.view_layer.update()
set_cam((-0.220, -0.285, 0.205), (0.002, 0.088, 0.036), lens=50.0)
bpy.context.view_layer.update()
anchors["02"] = {{
    "stop":    proj((-99.5,  22.0,  32.0)),
    "sh1":     proj(( 68.0, 145.0,  68.0)),
    "bay":     proj(( 32.0,  28.0,  18.0)),
}}
scene.render.filepath = r"{raw_dir / '02_folded.png'}"
bpy.ops.render.render(write_still=True)

Path(r"{raw_dir / 'anchors.json'}").write_text(json.dumps(anchors))
"""
    with tempfile.NamedTemporaryFile("w", suffix=".py", delete=False) as tf:
        tf.write(script)
        sp = Path(tf.name)
    try:
        subprocess.run([BLENDER_BIN, "--background", "--python", str(sp)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    finally:
        sp.unlink(missing_ok=True)


def add_frame(im: Image.Image, title: str, subtitle: str, badge: str, footer_lines: list[tuple[str, str]], legend: list[tuple[str, str]]) -> Image.Image:
    W, H = im.size
    top_h, bot_h = 72, 92
    canvas = Image.new("RGB", (W, H + top_h + bot_h), (26, 34, 44))
    canvas.paste(im, (0, top_h))
    dr = ImageDraw.Draw(canvas)
    dr.text((24, 14), title, fill="#F8FAFC", font=load_font(25, True))
    dr.text((24, 45), subtitle, fill="#CBD5E1", font=load_font(14, False))
    bw = 430
    dr.rounded_rectangle([W - bw - 24, 16, W - 24, 56], radius=8, fill="#C2410C")
    dr.text((W - bw // 2 - 24, 36), badge, fill="#FFFFFF", anchor="mm", font=load_font(14, True))
    y0 = top_h + H + 12
    lx = 24
    for col, lbl in legend:
        dr.rounded_rectangle([lx, y0, lx + 14, y0 + 14], radius=3, fill=col, outline="#E2E8F0")
        dr.text((lx + 20, y0 - 1), lbl, fill="#E2E8F0", font=load_font(13, False))
        lx += 24 + int(dr.textlength(lbl, font=load_font(13, False))) + 18
    y0 += 24
    for col, txt in footer_lines:
        dr.text((24, y0), txt, fill=col, font=load_font(14, False))
        y0 += 22
    return canvas


def draw_callout(dr: ImageDraw.Draw, anchor: tuple[int, int], box: tuple[int, int, int, int], title: str, body: str, color: str) -> None:
    x0, y0, x1, y1 = box
    mid_y = (y0 + y1) // 2
    ex = x1 if anchor[0] > x1 else x0
    dr.line([(ex, mid_y), anchor], fill="#FFFFFF", width=4)
    dr.line([(ex, mid_y), anchor], fill=color, width=2)
    dr.ellipse([anchor[0] - 6, anchor[1] - 6, anchor[0] + 6, anchor[1] + 6], fill=color, outline="#FFFFFF", width=2)
    dr.rounded_rectangle([x0, y0, x1, y1], radius=8, fill=(248, 250, 252), outline=color, width=2)
    dr.text((x0 + 12, y0 + 9), title, fill="#0F172A", font=load_font(15, True))
    dr.text((x0 + 12, y0 + 30), body, fill="#334155", font=load_font(13, False))


def render_true_sections(out_png: Path, motion: dict, geom: dict, slicer: dict | None) -> None:
    W, H = 1920, 1180
    im = Image.new("RGB", (W, H), (26, 34, 44))
    dr = ImageDraw.Draw(im)
    dr.text((24, 14), "R5 DUPLO FOLDING SADDLE — TRUE STL CROSS-SECTIONS: FOLDED CLEARANCE & DUPLO CLUTCH", fill="#F8FAFC", font=load_font(23, True))
    dr.text((24, 45), "Exact planar cuts through exported R5 STLs (trimesh.section) · Left: Folded 0 deg Y-Z cut (X=+16 / +99.5 mm) · Right: 1:1 DUPLO stud/spline/tube clutch cuts", fill="#CBD5E1", font=load_font(14, False))
    dr.rounded_rectangle([W - 414, 16, W - 24, 54], radius=8, fill="#C2410C")
    dr.text((W - 219, 35), "EXACT STL SECTION · PHYSICAL FIT NOT TESTED", fill="#FFFFFF", anchor="mm", font=load_font(14, True))

    lp = (22, 86, 1126, 1094)
    rp = (1148, 86, 1898, 1094)
    for box in (lp, rp):
        dr.rounded_rectangle(box, radius=10, fill="#FFFFFF", outline="#CBD5E1", width=2)

    fc = motion["folded_0deg_clearances_mm"]
    cl_k = motion["duplo_clutch_checks"]["DK1_R5_at_K1"]["lateral_0p25mm_clutch_engagement_mm3"]

    # LEFT PANEL: FOLDED 0 DEG Y-Z SECTION
    dr.rounded_rectangle([lp[0], lp[1], lp[2], lp[1] + 54], radius=10, fill="#F1F5F9")
    dr.text((lp[0] + 16, lp[1] + 8), "A. Folded Travel (0°) Clearance & Front Stop Path (Y-Z Plane)", fill="#0F172A", font=load_font(16, True))
    dr.text((lp[0] + 16, lp[1] + 30), "Cuts at X=+16 (K2 knob on DK1 R5, #5743 on DP1 R5, SH1 R3) + X=+99.5 (front stop) + X=+93.8 (hinge)", fill="#475569", font=load_font(12, False))
    dr.rounded_rectangle([lp[0] + 14, lp[1] + 62, lp[2] - 14, lp[1] + 132], radius=6, fill="#F8FAFC", outline="#CBD5E1")
    dr.text((lp[0] + 24, lp[1] + 70), f"Front Stop Pillars (X=+/-99.5, Z={fc['folded_sh1_bezel_z_min_mm']} mm): catch SH1 R3 outer wall outside 12-col DUPLO bay", fill="#B45309", font=load_font(13, True))
    dr.text((lp[0] + 24, lp[1] + 90), f"Installed Controls (modeled): Knob caps +{fc['bezel_to_knob_cap_clearance_mm']} mm bezel (+{fc['glass_to_knob_cap_clearance_mm']} glass) | #5743 +{fc['bezel_to_gamepad_clearance_mm']} mm", fill="#0F766E", font=load_font(13, True))
    dr.text((lp[0] + 24, lp[1] + 110), f"Future COM-15168 (32 mm env): +{fc['bezel_to_future_com15168_clearance_mm']} mm bezel (+{fc['glass_to_future_com15168_clearance_mm']} mm glass) — unmeasured physical cap Z", fill="#7C3AED", font=load_font(13, True))

    def map_yz(y, z):
        return (lp[0] + 56 + (y + 4.0) * 5.65, lp[3] - 66 - (z + 4.0) * 8.4)

    for yv in range(0, 181, 20):
        x = map_yz(yv, 0)[0]
        dr.line([(x, map_yz(0, 0)[1]), (x, map_yz(0, 86)[1])], fill="#E2E8F0", width=1)
        dr.text((x, lp[3] - 46), f"{yv}", fill="#64748B", anchor="mm", font=load_font(11, False))
    for zv in range(0, 81, 10):
        y = map_yz(0, zv)[1]
        dr.line([(map_yz(0, 0)[0], y), (map_yz(180, 0)[0], y)], fill="#E2E8F0", width=1)
        dr.text((lp[0] + 36, y), f"Z={zv}", fill="#64748B", anchor="rm", font=load_font(11, False))

    def draw_yz(rel: str, xcut: float, col: str, lw: int = 2):
        m = tm.load_mesh(ROOT / rel, process=True)
        sec = m.section(plane_origin=[xcut, 0, 0], plane_normal=[1, 0, 0])
        if sec is None:
            return
        for ent in sec.entities:
            pts = sec.vertices[ent.points]
            for i in range(len(pts) - 1):
                dr.line([map_yz(pts[i][1], pts[i][2]), map_yz(pts[i + 1][1], pts[i + 1][2])], fill=col, width=lw)

    draw_yz("scene/tray.stl", 99.5, "#94A3B8", 2)  # front stop pillar silhouette
    draw_yz("scene/tray.stl", 16.0, "#1E293B", 3)  # DUPLO stud field
    draw_yz("scene/R0.stl", 93.8, "#B91C1C", 2)
    draw_yz("scene/R1.stl", 93.8, "#EA580C", 2)
    draw_yz("scene/dk1_2.stl", 16.0, "#B45309", 3)
    draw_yz("scene/dp1.stl", 16.0, "#1D4ED8", 3)
    draw_yz("scene/board2.stl", 16.0, "#0F766E", 2)
    draw_yz("scene/shaft2.stl", 16.0, "#334155", 2)
    draw_yz("scene/knob2.stl", 16.0, "#0F766E", 3)
    draw_yz("scene/frame.stl", 99.5, "#C2410C", 3)
    draw_yz("scene/glass.stl", 16.0, "#0F172A", 3)
    draw_yz("scene/rear.stl", 16.0, "#15803D", 2)

    dr.text(map_yz(84, 42.5), f"+{fc['bezel_to_knob_cap_clearance_mm']} mm Bezel Clr", fill="#0F766E", anchor="mm", font=load_font(12, True))
    dr.text(map_yz(29, 74.0), "SH1 R3 Reused Holder", fill="#C2410C", anchor="mm", font=load_font(12, True))
    dr.text(map_yz(158, 76.0), "Hinge Axis (Y=158, Z=59)", fill="#B91C1C", anchor="mm", font=load_font(12, True))
    dr.text(map_yz(28, 17.5), "DP1 R5 (#5743)", fill="#1D4ED8", anchor="mm", font=load_font(12, True))
    dr.text(map_yz(28, 39.5), "Front Stop (Z=46.8)", fill="#64748B", anchor="mm", font=load_font(11, True))

    # RIGHT PANEL: 1:1 TRUE DUPLO CLUTCH SECTIONS (X-Z VERTICAL + X-Y HORIZONTAL AT Z=4.0!)
    dr.rounded_rectangle([rp[0], rp[1], rp[2], rp[1] + 54], radius=10, fill="#F1F5F9")
    dr.text((rp[0] + 16, rp[1] + 8), "B. True 16 mm LEGO DUPLO-Compatible Clutch (LEGO.scad MIT)", fill="#0F172A", font=load_font(16, True))
    dr.text((rp[0] + 16, rp[1] + 30), "Exact slices of DK1 R5 seated on SB1 R5 (X=-32, Y=84) — NOT cosmetic studs", fill="#475569", font=load_font(12, False))
    dr.rounded_rectangle([rp[0] + 14, rp[1] + 62, rp[2] - 14, rp[1] + 132], radius=6, fill="#F8FAFC", outline="#CBD5E1")
    dr.text((rp[0] + 24, rp[1] + 70), "Hollow Ø9.40/Ø6.50 studs (4.50 mm tall) engage 1.57 mm splines + Ø13.10 tubes", fill="#0F766E", font=load_font(13, True))
    dr.text((rp[0] + 24, rp[1] + 90), "Nominal seated clash = 0.000 mm3 (0.03 mm stud play); +1.70 mm stud-top air gap", fill="#B45309", font=load_font(13, True))
    dr.text((rp[0] + 24, rp[1] + 110), f"Lateral ±0.25 mm clutch engagement: +/-X={cl_k['+X_0.25mm']} mm3, +/-Y={cl_k['+Y_0.25mm']} mm3", fill="#1E293B", font=load_font(13, True))

    m_tray = tm.load_mesh(ROOT / "scene/tray.stl", process=True)
    m_dk1 = tm.load_mesh(ROOT / "scene/dk1_1.stl", process=True)
    m_brd = tm.load_mesh(ROOT / "scene/board1.stl", process=True)

    # Top sub-panel: X-Z vertical section at Y = 84.0 (through 2 hollow DUPLO studs + wall splines + roof + PCB!)
    tb = (rp[0] + 16, rp[1] + 154, rp[2] - 16, rp[1] + 505)
    dr.rounded_rectangle(tb, radius=6, fill="#FFFFFF", outline="#E2E8F0")
    dr.text((tb[0] + 10, tb[1] + 8), "1. Vertical X-Z Cut Through Stud Centers (Y = 84.0 mm · 1:1 isotropic)", fill="#334155", font=load_font(13, True))
    sc1 = 15.5
    ox1, oy1 = (tb[0] + tb[2]) / 2.0, tb[3] - 42
    def map_xz(x, z):
        return (ox1 + (x + 32.0) * sc1, oy1 - z * sc1)
    for m_obj, col, lw in [(m_tray, "#1E293B", 3), (m_dk1, "#C2410C", 3), (m_brd, "#0F766E", 2)]:
        sec = m_obj.section(plane_origin=[0, 84.0, 0], plane_normal=[0, 1, 0])
        if sec is None: continue
        for ent in sec.entities:
            pts = sec.vertices[ent.points]
            for i in range(len(pts) - 1):
                if -52 <= pts[i][0] <= -12 and -52 <= pts[i + 1][0] <= -12 and pts[i][2] <= 18 and pts[i + 1][2] <= 18:
                    dr.line([map_xz(pts[i][0], pts[i][2]), map_xz(pts[i + 1][0], pts[i + 1][2])], fill=col, width=lw)
    dr.text(map_xz(-32.0, 15.4), "ABX00107 PCB (Z=12.2 mm; 2.8 mm solder gap)", fill="#0F766E", anchor="mm", font=load_font(11, True))
    dr.text(map_xz(-32.0, 7.0), "+1.70 mm Stud-Top Air Gap", fill="#C2410C", anchor="mm", font=load_font(11, True))
    dr.text(map_xz(-40.0, -1.4), "Open Ø6.5 Hollow Stud Bore", fill="#1E293B", anchor="mm", font=load_font(11, True))

    # Bottom sub-panel: X-Y horizontal cut at Z = 4.0 mm (MID-CLUTCH PLANE: studs + splines + Ø13.10 center tubes!)
    bb = (rp[0] + 16, rp[1] + 524, rp[2] - 16, rp[3] - 42)
    dr.rounded_rectangle(bb, radius=6, fill="#FFFFFF", outline="#E2E8F0")
    dr.text((bb[0] + 10, bb[1] + 8), "2. Horizontal X-Y Clutch Cut (Z = 4.0 mm · 1:1 isotropic — Studs, Splines & Tubes)", fill="#334155", font=load_font(13, True))
    sc2 = 7.0
    ox2, oy2 = (bb[0] + bb[2]) / 2.0, (bb[1] + bb[3]) / 2.0 + 4
    def map_xy(x, y):
        return (ox2 + (x + 32.0) * sc2, oy2 - (y - 84.0) * sc2)
    for m_obj, col, lw in [(m_tray, "#1E293B", 3), (m_dk1, "#C2410C", 3)]:
        sec = m_obj.section(plane_origin=[0, 0, 4.0], plane_normal=[0, 0, 1])
        if sec is None: continue
        for ent in sec.entities:
            pts = sec.vertices[ent.points]
            for i in range(len(pts) - 1):
                p0 = map_xy(pts[i][0], pts[i][1])
                p1 = map_xy(pts[i + 1][0], pts[i + 1][1])
                if (bb[0] + 18 <= p0[0] <= bb[2] - 18 and bb[1] + 34 <= p0[1] <= bb[3] - 32
                        and bb[0] + 18 <= p1[0] <= bb[2] - 18 and bb[1] + 34 <= p1[1] <= bb[3] - 32):
                    dr.line([p0, p1], fill=col, width=lw)
    dr.text((bb[0] + 16, bb[3] - 22), "Black = SB1 R5 Hollow Studs (Ø9.40/Ø6.50) | Orange = DK1 R5 Walls, 1.57 mm Splines & Ø13.10 Tubes", fill="#475569", font=load_font(11, False))

    dr.text((rp[0] + 20, rp[3] - 28), "LEGO.scad (MIT) geometry; stock-LEGO physical clutch force NOT TESTED", fill="#475569", font=load_font(12, False))

    slice_txt = ""
    if slicer and "r4_vs_r5_comparison" in slicer:
        c = slicer["r4_vs_r5_comparison"]
        slice_txt = f" | U1 Plate 1 (Base+2 Hinges): {c['r5_duplo_plate1_base_hinges_g']} g ({c['r5_duplo_plate1_base_hinges_time']}) vs R4 {c['r4_saddle_plate1_base_hinges_g']} g | Plate 2 Carriers: {c['r5_plate2_duplo_carriers_g']} g"
    dr.text((24, 1114), f"R5 DUPLO SADDLE: 12x7 (84) Hollow Studs + Reused Printed SH1 R3 (0 screen reprint){slice_txt}", fill="#FDE047", font=load_font(14, True))
    dr.text((24, 1140), "BOUNDARY: Discrete sampled rigid CAD checks ONLY. Physical DUPLO clutch force, hinge breakaway, screw retention & cable flex remain NOT TESTED.", fill="#CBD5E1", font=load_font(13, False))
    im.save(out_png)


def main() -> int:
    IMG_DIR.mkdir(parents=True, exist_ok=True)
    scene_doc = json.loads((ROOT / "scene.json").read_text(encoding="utf-8"))
    geom = json.loads((VERIFY_DIR / "geometry-verification.json").read_text(encoding="utf-8"))
    motion = json.loads((VERIFY_DIR / "motion-clearance.json").read_text(encoding="utf-8"))
    sp = VERIFY_DIR / "slicer-verification.json"
    slicer = json.loads(sp.read_text(encoding="utf-8")) if sp.exists() else None

    fc = motion["folded_0deg_clearances_mm"]
    env0 = motion["envelopes_mm"]["folded_0deg"]
    env110 = motion["envelopes_mm"]["open_110deg"]
    legend = [
        ("#57697A", "SB1 R5 Base (84 DUPLO Studs)"),
        ("#CC574D", "HL1/HR1 R5 PIP Hinges"),
        ("#D18F5C", "SH1 R3 (Reused Print)"),
        ("#DBD4C2", "DK1/DP1 R5 DUPLO Carriers"),
        ("#1A8A80", "3x ABX00107 (Illus. Cap/Z)"),
        ("#38529E", "Adafruit #5743 (STL)"),
        ("#EB9E2E", "Future COM-15168 (Reserved)"),
    ]

    with tempfile.TemporaryDirectory() as td:
        raw_dir = Path(td)
        tex_png = raw_dir / "sim_screen.png"
        build_sim_screen_png(tex_png)
        run_blender_renders(raw_dir, tex_png, scene_doc)
        anc = json.loads((raw_dir / "anchors.json").read_text(encoding="utf-8"))

        # 01 Open Perspective
        im1 = Image.open(raw_dir / "01_open.png").convert("RGB")
        im1 = add_frame(
            im1,
            "R5 DUPLO FOLDING SADDLE — OPEN 110° LAPTOP PERSPECTIVE",
            f"Open: {env110[0]:.0f} W x {env110[1]:.1f} D x {env110[2]:.1f} H mm · True 16 mm LEGO DUPLO-compatible clutch (84 studs) + reused printed SH1 R3",
            "R5 DUPLO CAD · PHYSICAL CLUTCH NOT TESTED",
            [
                ("#FDE047", "REUSES PRINTED SH1 R3 (59.03 g, Dec 12): No screen reprint! Plate 1 prints SB1 R5 + both hinges; Plate 2 prints 4 DUPLO carriers."),
                ("#CBD5E1", "PROVENANCE: DUPLO geometry from LEGO.scad (Christopher Finke, MIT). LEGO/DUPLO trademarks; no endorsement or stock-LEGO qualification."),
            ],
            legend=legend,
        )
        dr1 = ImageDraw.Draw(im1)
        a1 = anc["01"]
        draw_callout(dr1, tuple(a1["sh1"]), (24, 108, 465, 168), "Reused Printed SH1 R3 (No Reprint)", "Drops into rotating saddle cups; 46-step lift-out verified", "#C2410C")
        draw_callout(dr1, tuple(a1["hinge"]), (1440, 120, 1896, 180), "Localized Captive PIP Hinges (HL1/HR1 R5)", "R4 0.45/0.60 mm bearing; 0 pins; M3x8 vertical bolts", "#B91C1C")
        draw_callout(dr1, tuple(a1["carrier"]), (1440, 480, 1896, 540), "Removable DUPLO Carriers (DK1/DP1 R5)", "True LEGO.scad splines + Ø13.10 tubes; 16 mm relocatable", "#0F766E")
        draw_callout(dr1, tuple(a1["future"]), (24, 650, 465, 710), "RESERVED FUTURE BAY: SparkFun COM-15168", "2x4 DUPLO footprint (not installed): 25.4x50.8 + Ø46 sweep", "#D97706")
        draw_callout(dr1, tuple(a1["pad"]), (1440, 740, 1896, 800), "Adafruit #5743 on DP1 R5 (4x2 DUPLO)", "Official STL · 2.8 mm solder gap + open rear CONN3 Qwiic", "#1D4ED8")
        im1.save(IMG_DIR / "01-r5-duplo-open-perspective.png")
        print("  Rendered -> 01-r5-duplo-open-perspective.png")

        # 02 Folded Travel
        im2 = Image.open(raw_dir / "02_folded.png").convert("RGB")
        im2 = add_frame(
            im2,
            "R5 DUPLO FOLDING SADDLE — FOLDED 0° TRAVEL POSE",
            f"Folded: {env0[0]:.0f} W x {env0[1]:.0f} D x {env0[2]:.1f} H mm · Front stop pillars (Z=46.8 mm) clear knobs (+{fc['bezel_to_knob_cap_clearance_mm']} mm) & #5743 (+{fc['bezel_to_gamepad_clearance_mm']} mm)",
            "R5 DUPLO CAD · PHYSICAL CLUTCH NOT TESTED",
            [
                ("#FDE047", f"FOLDED CLEARANCE (56-pose sweep=0): Knob caps +{fc['bezel_to_knob_cap_clearance_mm']} mm bezel (+{fc['glass_to_knob_cap_clearance_mm']} glass) | #5743 +{fc['bezel_to_gamepad_clearance_mm']} mm | Future COM-15168 +{fc['bezel_to_future_com15168_clearance_mm']} mm."),
                ("#CBD5E1", "TRAVEL NOTE: No travel latch; unplug external cables before folding and secure shell or lift out SH1 R3 for transport."),
            ],
            legend=legend,
        )
        dr2 = ImageDraw.Draw(im2)
        a2 = anc["02"]
        draw_callout(dr2, tuple(a2["stop"]), (24, 110, 465, 170), "Front Closed-Stop Pillars (X=+/-99.5)", "Outside 12-col DUPLO bay; catch SH1 R3 frame at Z=46.8 mm", "#B45309")
        draw_callout(dr2, tuple(a2["sh1"]), (1440, 110, 1896, 170), "Open-Back SH1 R3 & Rotating Cups", "Axis Z=59 mm (+2 mm vs R4) for full DUPLO carrier headroom", "#C2410C")
        draw_callout(dr2, tuple(a2["bay"]), (1440, 720, 1896, 780), "Protected DUPLO Control Bay", "12x7 hollow stud deck + open rear cable/bus trough", "#0F766E")
        im2.save(IMG_DIR / "02-r5-duplo-folded-travel.png")
        print("  Rendered -> 02-r5-duplo-folded-travel.png")

        # 03 Top Layout
        im3 = Image.open(raw_dir / "03_top.png").convert("RGB")
        im3 = add_frame(
            im3,
            "R5 DUPLO FOLDING SADDLE — TOP 12x7 DUPLO GRID & CONTROL LAYOUT",
            "84 true 16.00 mm hollow DUPLO studs (Ø9.40 OD / Ø6.50 open bore) · NO custom grid, NO ModMount, NO mixed systems",
            "R5 DUPLO CAD · PHYSICAL CLUTCH NOT TESTED",
            [
                ("#FDE047", "RELOCATABLE ON 16 MM PITCH: 5/5 alternate carrier positions verified 0.000 mm3 vs base, front stops & folded SH1 R3."),
                ("#CBD5E1", "ELECTRICAL PENDING: 3 same-address ABX00107 knobs require isolation (CH422G 0x38-0x3B) & H1 3.3 V crossover pending. Zero servos inside."),
            ],
            legend=legend,
        )
        dr3 = ImageDraw.Draw(im3)
        a3 = anc["03"]
        draw_callout(dr3, tuple(a3["hinge"]), (24, 108, 455, 166), "Left Hinge Pedestal (X=-93.8)", "Hollow 45° arch + M3x8 vertical screw; 0.000 mm3 driver", "#B91C1C")
        draw_callout(dr3, tuple(a3["bus"]), (1450, 108, 1896, 166), "Open Rear Bus Bay & Cable Notch", "117 mm rear exit + hollow underside wire-tie bores", "#7C3AED")
        draw_callout(dr3, tuple(a3["future"]), (24, 620, 455, 678), "Future COM-15168 (2x4 DUPLO, -80,60)", "25.4x50.8 mm 6-hole EAGLE PCB + Ø46 sweep (not installed)", "#D97706")
        draw_callout(dr3, tuple(a3["knobs"]), (1450, 520, 1896, 578), "3x ABX00107 on DK1 R5 (2x3 DUPLO)", "48 mm pitch (-32, +16, +64); 16.2 mm carrier gap", "#0F766E")
        draw_callout(dr3, tuple(a3["pad"]), (1450, 790, 1896, 848), "Adafruit #5743 on DP1 R5 (4x2 DUPLO)", "Centered (+32, 28); 16.2 mm open row to knobs for CONN3", "#1D4ED8")
        im3.save(IMG_DIR / "03-r5-duplo-top-layout.png")
        print("  Rendered -> 03-r5-duplo-top-layout.png")

    render_true_sections(IMG_DIR / "04-r5-duplo-clutch-and-folded-section.png", motion, geom, slicer)
    print("  Rendered -> 04-r5-duplo-clutch-and-folded-section.png")
    print("[DONE] All 4 R5 DUPLO studio & cross-section renders complete.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
