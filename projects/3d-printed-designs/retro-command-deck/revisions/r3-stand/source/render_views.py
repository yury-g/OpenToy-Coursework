#!/usr/bin/env python3
"""Render Stand-Style R3 Blender studio views + exact trimesh STL cross-sections."""

from __future__ import annotations

import json
import math
import subprocess
import tempfile
from pathlib import Path

import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[4]
CAD_DIR = ROOT / "cad"
SIM_DIR = CAD_DIR / "sim"
PRINT_DIR = ROOT / "print"
IMG_DIR = ROOT / "images"
VERIFY_DIR = ROOT / "verification"
BLENDER_BIN = "/Applications/Blender.app/Contents/MacOS/Blender"
ADAFRUIT_5743_STL = REPO / "hardware/qwiic-oled/source/5743-mini-gamepad-qt.stl"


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


def build_simulated_screen_png(out_png: Path) -> None:
    w, h = 1024, 576
    im = Image.new("RGB", (w, h), (22, 30, 42))
    dr = ImageDraw.Draw(im)
    for x in range(0, w, 48):
        dr.line([(x, 0), (x, h)], fill=(30, 42, 58), width=1)
    for y in range(0, h, 48):
        dr.line([(0, y), (w, y)], fill=(30, 42, 58), width=1)
    dr.rectangle([28, 28, w - 28, h - 28], outline=(96, 128, 168), width=4)
    dr.rounded_rectangle([190, 195, w - 190, h - 195], radius=16, fill=(28, 38, 52), outline=(224, 152, 92), width=4)
    dr.text((w // 2, h // 2 - 22), "SIMULATED DISPLAY", fill=(238, 180, 120), anchor="mm", font=load_font(44, True))
    dr.text((w // 2, h // 2 + 28), '7.0" Active Area · Stand-Style R3 CAD · No Firmware', fill=(180, 200, 220), anchor="mm", font=load_font(22, False))
    im.save(out_png)


def run_blender_renders(raw_dir: Path, tex_png: Path) -> None:
    raw_dir.mkdir(parents=True, exist_ok=True)
    script = f"""
import bpy, math, mathutils
from pathlib import Path

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_EEVEE'
scene.render.resolution_x = 1920
scene.render.resolution_y = 1080
scene.render.film_transparent = False
scene.view_settings.view_transform = 'Standard'
scene.view_settings.look = 'None'

world = bpy.data.worlds.new("Studio")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
if bg:
    bg.inputs[0].default_value = (0.76, 0.78, 0.80, 1.0)
    bg.inputs[1].default_value = 0.75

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
    mp.inputs["Location"].default_value = (0.0, 0.0, 0.0)
    nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], tex.inputs["Vector"])
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = 0.85
    bsdf.inputs["Roughness"].default_value = 0.15
    return m

mats = {{
    "sh1":     make_mat("SH1_Terracotta", (0.82, 0.56, 0.36, 1.0), rough=0.38),
    "base":    make_mat("BS1_Slate",      (0.36, 0.42, 0.48, 1.0), rough=0.45),
    "carrier": make_mat("Carrier_Warm",   (0.76, 0.74, 0.70, 1.0), rough=0.45),
    "clip":    make_mat("Clip_Red",       (0.78, 0.30, 0.28, 1.0), rough=0.40),
    "glass":   make_mat("Glass_Dark",     (0.05, 0.07, 0.10, 1.0), rough=0.12),
    "active":  make_screen_mat(),
    "rear":    make_mat("PCB_Green",      (0.16, 0.44, 0.28, 1.0), rough=0.45),
    "metal":   make_mat("Metal_Steel",    (0.72, 0.75, 0.78, 1.0), rough=0.25, metallic=0.85),
    "knobpcb": make_mat("Knob_Teal",      (0.10, 0.54, 0.50, 1.0), rough=0.42),
    "cap":     make_mat("Cap_Charcoal",   (0.22, 0.25, 0.28, 1.0), rough=0.35),
    "gp":      make_mat("Gamepad_Blue",   (0.22, 0.32, 0.62, 1.0), rough=0.42),
    "com":     make_mat("COM_Amber",      (0.92, 0.62, 0.18, 1.0), rough=0.35, alpha=0.42),
}}

def add_light(name, loc, energy, size=0.6):
    ld = bpy.data.lights.new(name, type='AREA')
    ld.energy = energy
    ld.size = size
    obj = bpy.data.objects.new(name, ld)
    scene.collection.objects.link(obj)
    obj.location = loc
    d = mathutils.Vector((0.0, 0.08, 0.04)) - obj.location
    obj.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()

add_light("Key",  (-0.35, -0.35, 0.45), 3.4, 0.55)
add_light("Fill", ( 0.42, -0.25, 0.32), 1.8, 0.70)
add_light("Rim",  ( 0.05,  0.48, 0.38), 2.4, 0.65)

cam_d = bpy.data.cameras.new("Cam")
cam = bpy.data.objects.new("Cam", cam_d)
scene.collection.objects.link(cam)
scene.camera = cam

def set_cam(loc, target, lens=55.0, ortho=False, ortho_scale=0.35):
    cam.location = mathutils.Vector(loc)
    d = mathutils.Vector(target) - cam.location
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    cam_d.type = 'ORTHO' if ortho else 'PERSP'
    if ortho:
        cam_d.ortho_scale = ortho_scale
    else:
        cam_d.lens = lens

def import_stl(path, mat_key, loc=(0,0,0), rot=(0,0,0)):
    bpy.ops.wm.stl_import(filepath=str(path), global_scale=0.001)
    obj = bpy.context.active_object
    obj.location = loc
    obj.rotation_euler = rot
    obj.data.materials.clear()
    obj.data.materials.append(mats[mat_key])
    return obj

def clear_meshes():
    for o in list(bpy.data.objects):
        if o.type == 'MESH':
            bpy.data.objects.remove(o, do_unlink=True)

# --- SCENE 1 & 3: FULL ASSEMBLED R3 CONSOLE (NOMINAL 116 DEG SEAT) ---
import_stl(r"{PRINT_DIR / 'base_stand.stl'}", "base")
import_stl(r"{SIM_DIR / 'asm_sh1_seated_116.stl'}", "sh1")
import_stl(r"{SIM_DIR / 'asm_screen_glass_116.stl'}", "glass")
import_stl(r"{SIM_DIR / 'asm_screen_active_116.stl'}", "active")
import_stl(r"{SIM_DIR / 'asm_screen_rear_116.stl'}", "rear")
import_stl(r"{SIM_DIR / 'asm_sh1_fasteners_116.stl'}", "metal")
import_stl(r"{SIM_DIR / 'asm_carriers.stl'}", "carrier")
import_stl(r"{SIM_DIR / 'asm_clips.stl'}", "clip")
import_stl(r"{SIM_DIR / 'asm_knobs_pcb.stl'}", "knobpcb")
import_stl(r"{SIM_DIR / 'asm_knobs_shafts.stl'}", "metal")
import_stl(r"{SIM_DIR / 'asm_knobs_caps.stl'}", "cap")
import_stl(r"{SIM_DIR / 'asm_com_pcb.stl'}", "com")
import_stl(r"{SIM_DIR / 'asm_com_env.stl'}", "com")
# Official Adafruit #5743 STL placed at Station GP (32, 26, pcb_z=11.82)
gp_obj = import_stl(r"{ADAFRUIT_5743_STL}", "gp")
gp_bb = [gp_obj.matrix_world @ mathutils.Vector(c) for c in gp_obj.bound_box]
gp_cx = 0.5 * (min(v.x for v in gp_bb) + max(v.x for v in gp_bb))
gp_cy = 0.5 * (min(v.y for v in gp_bb) + max(v.y for v in gp_bb))
gp_z0 = min(v.z for v in gp_bb)
gp_obj.location = (0.032 - gp_cx, 0.026 - gp_cy, 0.01182 - gp_z0)

set_cam((-0.245, -0.355, 0.275), (0.002, 0.105, 0.052), lens=50.0)
scene.render.filepath = r"{raw_dir / '01_assembled.png'}"
bpy.ops.render.render(write_still=True)

set_cam((0.0, 0.105, 0.48), (0.0, 0.105, 0.02), ortho=True, ortho_scale=0.43)
scene.render.filepath = r"{raw_dir / '03_top.png'}"
bpy.ops.render.render(write_still=True)

# --- SCENE 2A & 2B: STANDALONE SH1 R3 FRONT & REAR 3/4 (PLATE 1 FIRST PRINT!) ---
clear_meshes()
import_stl(r"{PRINT_DIR / 'screen_holder.stl'}", "sh1")
import_stl(r"{SIM_DIR / 'asm_sh1_local_glass.stl'}", "glass")
import_stl(r"{SIM_DIR / 'asm_sh1_local_active.stl'}", "active")
import_stl(r"{SIM_DIR / 'asm_sh1_local_rear.stl'}", "rear")
import_stl(r"{SIM_DIR / 'asm_sh1_local_fasteners.stl'}", "metal")

scene.render.resolution_x = 960
scene.render.resolution_y = 920
set_cam((-0.195, -0.305, 0.145), (0.0, 0.0, 0.058), lens=50.0)
scene.render.filepath = r"{raw_dir / '02a_sh1_front.png'}"
bpy.ops.render.render(write_still=True)

set_cam((0.205, 0.315, 0.145), (0.0, 0.0, 0.058), lens=50.0)
scene.render.filepath = r"{raw_dir / '02b_sh1_rear.png'}"
bpy.ops.render.render(write_still=True)
"""
    with tempfile.NamedTemporaryFile("w", suffix=".py", delete=False) as tf:
        tf.write(script)
        script_path = Path(tf.name)
    try:
        subprocess.run([BLENDER_BIN, "--background", "--python", str(script_path)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    finally:
        script_path.unlink(missing_ok=True)


def add_header_footer(im: Image.Image, title: str, subtitle: str, badge: str, footer_lines: list[tuple[str, str]], legend: list[tuple[str, str]] | None = None) -> Image.Image:
    W, H = im.size
    top_h = 72
    bot_h = 92
    canvas = Image.new("RGB", (W, H + top_h + bot_h), (26, 34, 44))
    canvas.paste(im, (0, top_h))
    dr = ImageDraw.Draw(canvas)
    dr.text((24, 14), title, fill="#F8FAFC", font=load_font(26, True))
    dr.text((24, 45), subtitle, fill="#CBD5E1", font=load_font(15, False))
    bw = 420
    dr.rounded_rectangle([W - bw - 24, 16, W - 24, 56], radius=8, fill="#C2410C")
    dr.text((W - bw // 2 - 24, 36), badge, fill="#FFFFFF", anchor="mm", font=load_font(15, True))
    y0 = top_h + H + 12
    if legend:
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
    # Pick closest left/right edge midpoint
    mid_y = (y0 + y1) // 2
    ex = x1 if anchor[0] > x1 else x0
    dr.line([(ex, mid_y), anchor], fill="#FFFFFF", width=4)
    dr.line([(ex, mid_y), anchor], fill=color, width=2)
    dr.ellipse([anchor[0] - 6, anchor[1] - 6, anchor[0] + 6, anchor[1] + 6], fill=color, outline="#FFFFFF", width=2)
    dr.rounded_rectangle([x0, y0, x1, y1], radius=8, fill=(248, 250, 252), outline=color, width=2)
    dr.text((x0 + 12, y0 + 9), title, fill="#0F172A", font=load_font(16, True))
    dr.text((x0 + 12, y0 + 31), body, fill="#334155", font=load_font(13, False))


def render_true_cross_sections(out_png: Path, params: dict, geom: dict, motion: dict, slicer: dict | None) -> None:
    W, H = 1920, 1180
    im = Image.new("RGB", (W, H), (26, 34, 44))
    dr = ImageDraw.Draw(im)
    dr.text((24, 14), "STAND-STYLE COMMAND DECK (R3) — TRUE STL CROSS-SECTIONS: 3 ANGLES & INTEGRAL M3 RETENTION", fill="#F8FAFC", font=load_font(23, True))
    dr.text((24, 45), "Exact planar slices through exported R3 STLs (trimesh.section) · Left: Y-Z 3-angle stand cradle (X=+82 mm) · Right: SH1 R3 X-Y top-M3 plane (Z_s=+32.78 mm)", fill="#CBD5E1", font=load_font(14, False))
    dr.rounded_rectangle([W - 414, 16, W - 24, 54], radius=8, fill="#C2410C")
    dr.text((W - 219, 35), "EXACT STL SECTION · PHYSICAL FIT NOT TESTED", fill="#FFFFFF", anchor="mm", font=load_font(14, True))

    lp = (22, 86, 1126, 1094)
    rp = (1148, 86, 1898, 1094)
    for box in (lp, rp):
        dr.rounded_rectangle(box, radius=10, fill="#FFFFFF", outline="#CBD5E1", width=2)

    # --- LEFT PANEL: Y-Z SECTION AT X = +82 mm (THROUGH STAND CRADLE + KNOB K3 + ALL 3 SEATS!) ---
    dr.rounded_rectangle([lp[0], lp[1], lp[2], lp[1] + 54], radius=10, fill="#F1F5F9")
    dr.text((lp[0] + 16, lp[1] + 8), "A. Three Stepped Laptop Angles (108° / 116° / 124°) — True Y-Z Section (X = +82 mm)", fill="#0F172A", font=load_font(16, True))
    dr.text((lp[0] + 16, lp[1] + 30), "NO hinges, NO pins, NO latches · SH1 R3 lifts out freely & rests on 3 stepped front stops + rounded rear backrest", fill="#475569", font=load_font(12, False))

    # Info header card (dedicated white-space above plot)
    st = motion["statics_and_cg_stability_screening"]["seated_in_bs1_r3"]
    dr.rounded_rectangle([lp[0] + 14, lp[1] + 62, lp[2] - 14, lp[1] + 132], radius=6, fill="#F8FAFC", outline="#CBD5E1")
    dr.text((lp[0] + 24, lp[1] + 70), f"Seat 1 (108° upright):  toe={st['seat_0_108deg']['toe_yz_mm']} | CG_Y={st['seat_0_108deg']['projected_cg_y_mm']} mm (+{st['seat_0_108deg']['cg_margin_inside_base_rear_mm']} mm inside base)", fill="#0369A1", font=load_font(13, True))
    dr.text((lp[0] + 24, lp[1] + 90), f"Seat 2 (116° nominal): toe={st['seat_1_116deg']['toe_yz_mm']} | CG_Y={st['seat_1_116deg']['projected_cg_y_mm']} mm (+{st['seat_1_116deg']['cg_margin_inside_base_rear_mm']} mm inside base) — primary pose", fill="#B45309", font=load_font(13, True))
    dr.text((lp[0] + 24, lp[1] + 110), f"Seat 3 (124° reclined): toe={st['seat_2_124deg']['toe_yz_mm']} | CG_Y={st['seat_2_124deg']['projected_cg_y_mm']} mm (+{st['seat_2_124deg']['cg_margin_inside_base_rear_mm']} mm inside base)", fill="#7C3AED", font=load_font(13, True))

    def map_yz(y, z):
        px = lp[0] + 54 + (y + 5.0) * 4.25
        py = lp[3] - 62 - (z + 4.0) * 4.25
        return (px, py)

    # Grid
    for yv in range(0, 241, 20):
        x = map_yz(yv, 0)[0]
        dr.line([(x, map_yz(0, 0)[1]), (x, map_yz(0, 155)[1])], fill="#E2E8F0", width=1)
        dr.text((x, lp[3] - 44), f"{yv}", fill="#64748B", anchor="mm", font=load_font(11, False))
    for zv in range(0, 151, 20):
        y = map_yz(0, zv)[1]
        dr.line([(map_yz(0, 0)[0], y), (map_yz(240, 0)[0], y)], fill="#E2E8F0", width=1)
        dr.text((lp[0] + 34, y), f"Z={zv}", fill="#64748B", anchor="rm", font=load_font(11, False))

    def draw_yz_slice(stl_path: Path, x_cut: float, color: str, width: int = 2):
        m = trimesh.load_mesh(stl_path, process=True)
        sec = m.section(plane_origin=[x_cut, 0, 0], plane_normal=[1, 0, 0])
        if sec is None:
            return
        for ent in sec.entities:
            pts = sec.vertices[ent.points]
            for i in range(len(pts) - 1):
                p0 = map_yz(pts[i][1], pts[i][2])
                p1 = map_yz(pts[i + 1][1], pts[i + 1][2])
                dr.line([p0, p1], fill=color, width=width)

    draw_yz_slice(PRINT_DIR / "base_stand.stl", 82.0, "#1E293B", 3)
    draw_yz_slice(SIM_DIR / "asm_carriers.stl", 88.0, "#475569", 2)
    draw_yz_slice(SIM_DIR / "asm_knobs_pcb.stl", 88.0, "#0F766E", 2)
    draw_yz_slice(SIM_DIR / "asm_knobs_shafts.stl", 88.0, "#334155", 2)
    draw_yz_slice(SIM_DIR / "asm_knobs_caps.stl", 88.0, "#0F766E", 2)
    draw_yz_slice(SIM_DIR / "asm_sh1_seated_108.stl", 82.0, "#0369A1", 2)
    draw_yz_slice(SIM_DIR / "asm_sh1_seated_124.stl", 82.0, "#7C3AED", 2)
    draw_yz_slice(SIM_DIR / "asm_sh1_seated_116.stl", 82.0, "#D97706", 4)
    draw_yz_slice(SIM_DIR / "asm_screen_glass_116.stl", 82.0, "#0F172A", 2)

    # Clean non-overlapping pointers inside left plot
    dr.text(map_yz(88, 48), "K3 Knob (Illus. Cap)", fill="#0F766E", anchor="mm", font=load_font(12, True))
    dr.text(map_yz(132, 134), "108°", fill="#0369A1", anchor="mm", font=load_font(14, True))
    dr.text(map_yz(176, 136), "116° (Nominal)", fill="#B45309", anchor="mm", font=load_font(14, True))
    dr.text(map_yz(218, 126), "124°", fill="#7C3AED", anchor="mm", font=load_font(14, True))
    dr.text(map_yz(197, 57), "R3 Rounded Backrest", fill="#1E293B", anchor="mm", font=load_font(12, True))
    dr.text(map_yz(125, 16), "3 Stepped Front Stops", fill="#1E293B", anchor="mm", font=load_font(12, True))

    # --- RIGHT PANEL: X-Y SECTION OF SH1 R3 AT Z_s = +32.78 mm (UPPER M3 STANDOFF PLANE!) ---
    dr.rounded_rectangle([rp[0], rp[1], rp[2], rp[1] + 54], radius=10, fill="#F1F5F9")
    dr.text((rp[0] + 16, rp[1] + 8), "B. SH1 R3 Upper M3 Standoff Plane (X-Y Slice at Z_s = +32.78 mm)", fill="#0F172A", font=load_font(16, True))
    dr.text((rp[0] + 16, rp[1] + 30), "One-piece top-loading frame: integral rear M3 bosses + Left Rear Spine w/ Ø8.2 mm driver port", fill="#475569", font=load_font(12, False))

    dr.rounded_rectangle([rp[0] + 14, rp[1] + 62, rp[2] - 14, rp[1] + 132], radius=6, fill="#F8FAFC", outline="#CBD5E1")
    dr.text((rp[0] + 24, rp[1] + 70), "ZERO loose straps · 4x M3 x 8 mm screws into factory metal bracket standoffs", fill="#B45309", font=load_font(13, True))
    dr.text((rp[0] + 24, rp[1] + 90), "Front 3.0 mm lip (+0.20 mm clear of glass) · +0.50 mm/side radial glass cavity", fill="#0F766E", font=load_font(13, True))
    dr.text((rp[0] + 24, rp[1] + 110), "Top-slide verified against all 843 leaves / 157,789 STEP verts (0 penetrations)", fill="#1E293B", font=load_font(13, True))

    # Map X in [-108, +108], Y_print in [-15, +15] (which is y_s in [-5.8, +24.2]) -> scale nicely!
    def map_xy(x, yp):
        px = (rp[0] + rp[2]) / 2.0 + x * 3.15
        py = rp[1] + 500 - yp * 14.0  # stretched slightly in Y? No, keep 1:1? At 3.15x, 24.4mm=77px — let's do 3.15x X and 10.0x Y with explicit aspect label!
        return (px, py)

    # Actually let's render TWO clean 1:1 zoomed crops stacked vertically in Right Panel:
    # Top sub-box: LEFT M3 Boss + Left Rear Offset Spine + Ø8.2 Driver Port (X in [-105, -45], y_s in [-5, +24], 1:1 isotropic!)
    # Bottom sub-box: RIGHT M3 Boss + Right Glass Channel (X in [+45, +105], y_s in [-5, +24], 1:1 isotropic!)
    y_center = (params["screen_holder_mm"]["y_front"] + params["screen_holder_mm"]["y_back"]) / 2.0
    z_cut_print = 32.78 - params["screen_holder_mm"]["z_bottom"]  # 94.28 mm

    m_sh = trimesh.load_mesh(PRINT_DIR / "screen_holder.stl", process=True)
    m_gl = trimesh.load_mesh(SIM_DIR / "asm_sh1_local_glass.stl", process=True)
    m_rr = trimesh.load_mesh(SIM_DIR / "asm_sh1_local_rear.stl", process=True)
    m_fs = trimesh.load_mesh(SIM_DIR / "asm_sh1_local_fasteners.stl", process=True)

    sub_specs = [
        ("LEFT Upper M3 Standoff & Ø8.2 mm Rear Driver Port (1:1 isotropic · X in [-104, -46])", -104.0, -46.0, rp[1] + 165, rp[1] + 540),
        ("RIGHT Upper M3 Standoff & Broad 3 mm Front Lip (1:1 isotropic · X in [+46, +104])", 46.0, 104.0, rp[1] + 585, rp[1] + 950),
    ]
    for title_sub, x0, x1, y_top, y_bot in sub_specs:
        dr.rounded_rectangle([rp[0] + 14, y_top, rp[2] - 14, y_bot], radius=6, fill="#FFFFFF", outline="#E2E8F0")
        dr.text((rp[0] + 24, y_top + 8), title_sub, fill="#334155", font=load_font(13, True))
        sc = 10.6  # 1:1 isotropic px/mm (58 mm -> 615 px; 28 mm -> 297 px!)
        ox = rp[0] + 62
        oy = y_bot - 42

        def m_iso(x, yp):
            ys = yp + y_center
            return (ox + (x - x0) * sc, oy - (ys + 4.0) * sc)

        for y_tick in [0, 8, 16, 21.4]:
            py = m_iso(x0, y_tick - y_center)[1]
            dr.line([(ox, py), (ox + (x1 - x0) * sc, py)], fill="#F1F5F9", width=1)
            dr.text((ox - 6, py), f"Y={y_tick:g}", fill="#94A3B8", anchor="rm", font=load_font(10, False))

        for mesh_obj, col, lw in [(m_sh, "#C2410C", 3), (m_gl, "#0F172A", 3), (m_rr, "#15803D", 2), (m_fs, "#475569", 2)]:
            sec = mesh_obj.section(plane_origin=[0, 0, z_cut_print], plane_normal=[0, 0, 1])
            if sec is None:
                continue
            for ent in sec.entities:
                pts = sec.vertices[ent.points]
                for i in range(len(pts) - 1):
                    if (x0 - 1 <= pts[i][0] <= x1 + 1) and (x0 - 1 <= pts[i + 1][0] <= x1 + 1):
                        dr.line([m_iso(pts[i][0], pts[i][1]), m_iso(pts[i + 1][0], pts[i + 1][1])], fill=col, width=lw)

        if x0 < 0:
            dr.text(m_iso(-61.61, 22.8 - y_center), "Ø8.2 Driver Port -> M3x8", fill="#C2410C", anchor="mm", font=load_font(11, True))
            dr.text(m_iso(-84.0, -3.6 - y_center), "3 mm Front Lip (+0.20 gap)", fill="#0F172A", anchor="mm", font=load_font(11, True))
        else:
            dr.text(m_iso(64.59, 15.5 - y_center), "Integral M3 Boss (3.4 mm)", fill="#C2410C", anchor="mm", font=load_font(11, True))
            dr.text(m_iso(84.0, -3.6 - y_center), "Glass +0.50/side Cavity", fill="#0F172A", anchor="mm", font=load_font(11, True))

    dr.text((rp[0] + 20, rp[3] - 28), "Orange = SH1 R3 · Black = Cover Glass · Green = Waveshare Bracket/PCB · Gray = M3x8", fill="#475569", font=load_font(12, False))

    # Footer
    sh_vol = geom["raw_print_stls"]["screen_holder.stl"]["volume_cm3"]
    bs_vol = geom["raw_print_stls"]["base_stand.stl"]["volume_cm3"]
    slice_note = ""
    if slicer and "saved_machine_specific_u1_plates" in slicer:
        p1 = slicer["saved_machine_specific_u1_plates"].get("r3-plate1-sh1-screen-holder-u1-generic-pla.gcode.3mf")
        p2 = slicer["saved_machine_specific_u1_plates"].get("r3-plate2-bs1-base-stand-u1-generic-pla.gcode.3mf")
        if p1 and p2:
            slice_note = f" | U1 PLA: SH1 R3 = {p1['estimated_filament_g']} g ({p1['estimated_print_time']}), BS1 R3 = {p2['estimated_filament_g']} g ({p2['estimated_print_time']})"
    dr.text((24, 1114), f"VOLUMES: SH1 R3 = {sh_vol:.2f} cm3 (1 piece, 0 straps) | BS1 R3 = {bs_vol:.2f} cm3 (3-angle stand + 6 ModMount stations){slice_note}", fill="#FDE047", font=load_font(14, True))
    dr.text((24, 1140), "BOUNDARY: Modeled CAD clearances & CG screening ONLY — physical fit, glass stress, factory standoff thread depth, & desk touch stability remain NOT TESTED.", fill="#CBD5E1", font=load_font(13, False))
    im.save(out_png)


def main() -> int:
    IMG_DIR.mkdir(parents=True, exist_ok=True)
    params = json.loads((CAD_DIR / "parameters.json").read_text(encoding="utf-8"))
    geom = json.loads((VERIFY_DIR / "geometry-verification.json").read_text(encoding="utf-8"))
    motion = json.loads((VERIFY_DIR / "motion-clearance.json").read_text(encoding="utf-8"))
    slicer_path = VERIFY_DIR / "slicer-verification.json"
    slicer = json.loads(slicer_path.read_text(encoding="utf-8")) if slicer_path.exists() else None

    sh_vol = geom["raw_print_stls"]["screen_holder.stl"]["volume_cm3"]
    bs_vol = geom["raw_print_stls"]["base_stand.stl"]["volume_cm3"]
    env = motion["assembled_116deg_envelope_mm"]

    with tempfile.TemporaryDirectory() as td:
        raw_dir = Path(td)
        tex_png = raw_dir / "sim_screen.png"
        build_simulated_screen_png(tex_png)
        run_blender_renders(raw_dir, tex_png)

        legend = [
            ("#D18F5C", "SH1 R3 Screen Holder (1-Piece)"),
            ("#5C6B7A", "BS1 R3 Open Control Base"),
            ("#1A8A80", "3x ABX00107 (Illus. Cap/Z)"),
            ("#38529E", "Adafruit #5743 (Official STL)"),
            ("#EB9E2E", "Future COM-15168 (Reserved)"),
        ]

        # 01: Assembled perspective
        im1 = Image.open(raw_dir / "01_assembled.png").convert("RGB")
        im1 = add_header_footer(
            im1,
            "STAND-STYLE COMMAND DECK (R3) — ASSEMBLED DESK CONSOLE (116° NOMINAL SEAT)",
            f"Two-part simple stand ({env[0]:.0f} W x {env[1]:.1f} D x {env[2]:.1f} H mm): ONE-PIECE SH1 R3 resting freely in BS1 R3 (108° / 116° / 124°; NO hinges/pins)",
            "STAND-STYLE R3 CAD · PHYSICAL FIT NOT TESTED",
            [
                ("#FDE047", f"FIRST PRINT PRIORITY: Plate 1 prints ONE complete standalone SH1 R3 ({sh_vol:.1f} cm3, zero loose straps, enable_support=0)."),
                ("#CBD5E1", "BOUNDARY: R1 & R2 preserved intact. Neutral simulated display (no firmware). Modeled clearances & CG stability ONLY; physical fit NOT TESTED."),
            ],
            legend=legend,
        )
        dr1 = ImageDraw.Draw(im1)
        draw_callout(dr1, (655, 290), (24, 108, 465, 168), "SH1 R3 — ONE-PIECE Screen Holder (Plate 1)", "Top-loading 204x24.4x117.5 mm; 4 integral M3 bosses (0 straps)", "#C2410C")
        draw_callout(dr1, (1120, 225), (1440, 108, 1896, 168), "Open Top Slot & Exposed Rear", "Screen slides straight down; BOOT/RESET/SW1 & H1 wide open", "#0369A1")
        draw_callout(dr1, (1330, 560), (1440, 440, 1896, 500), "3 Stepped Laptop-Like Seats (BS1 R3)", "Rest freely at 108° / 116° / 124°; instant one-hand lift-out", "#B45309")
        draw_callout(dr1, (755, 790), (24, 660, 465, 720), "RESERVED FUTURE BAY: SparkFun COM-15168", "Translucent ONLY (not installed): 25.4x50.8 PCB + Ø46 sweep", "#D97706")
        draw_callout(dr1, (1245, 745), (1440, 710, 1896, 770), "3x ABX00107 Knobs + Adafruit #5743", "6 designed ModMount v0.1 stations (open bay, no fixed plate)", "#0F766E")
        im1.save(IMG_DIR / "01-r3-stand-assembled-perspective.png")
        print("  Rendered -> 01-r3-stand-assembled-perspective.png")

        # 02: Standalone SH1 R3 Front & Back Dual View (Plate 1 First Print!)
        im2a = Image.open(raw_dir / "02a_sh1_front.png").convert("RGB")
        im2b = Image.open(raw_dir / "02b_sh1_rear.png").convert("RGB")
        dual = Image.new("RGB", (1920, 920), (195, 200, 204))
        dual.paste(im2a, (0, 0))
        dual.paste(im2b, (960, 0))
        ImageDraw.Draw(dual).line([(960, 0), (960, 920)], fill="#475569", width=3)
        im2 = add_header_footer(
            dual,
            "PLATE 1 FIRST PRINT: SH1 R3 — ONE-PIECE STANDALONE 7-INCH SCREEN HOLDER (FRONT & BACK)",
            f"Prints upright on flat 204 x 24.4 mm desk foot ({sh_vol:.2f} cm3, 1 body, enable_support=0, 0 loose straps) · Holds Waveshare VER1.2 with 4x M3 x 8 mm",
            "PLATE 1 PRIMARY PART · PHYSICAL FIT NOT TESTED",
            [
                ("#FDE047", "STANDALONE USEFUL FIRST: Flat 24.4 mm bottom foot stands upright on a desk by itself AND drops into BS1 R3 at 108° / 116° / 124°."),
                ("#CBD5E1", "RETENTION & LIMITS: Designed metal-standoff load path (4x M3 x 8 mm); stop physical test if glass feels stress or any screw bottoms out."),
            ],
        )
        dr2 = ImageDraw.Draw(im2)
        draw_callout(dr2, (460, 310), (24, 94, 460, 152), "A. Front View — Open Top Load", "3 mm broad lip (+0.20 gap); +0.50/side glass channel", "#C2410C")
        draw_callout(dr2, (360, 740), (24, 820, 470, 878), "Flat 204 x 24.4 mm Stand Foot (Bed Side)", "Prints upright Support-OFF; flush SH1 R3 ID on bottom", "#334155")
        draw_callout(dr2, (1180, 455), (1440, 94, 1896, 152), "B. Rear View — 4 Integral M3 Bosses", "ZERO loose straps; 4x M3 x 8 mm into factory standoffs", "#C2410C")
        draw_callout(dr2, (1620, 475), (1440, 225, 1896, 283), "Left Rear Spine & Ø8.2 Driver Ports", "45° self-supporting corbel clears dual USB-C (-X)", "#0369A1")
        draw_callout(dr2, (1440, 690), (1440, 820, 1896, 878), "Open Rear PCB, H1 & Bottom SD1 Notch", "100% open center window + bottom microSD finger slot", "#0F766E")
        im2.save(IMG_DIR / "02-r3-sh1-front-and-back-standalone.png")
        print("  Rendered -> 02-r3-sh1-front-and-back-standalone.png")

        # 03: Top Control Layout
        im3 = Image.open(raw_dir / "03_top.png").convert("RGB")
        im3 = add_header_footer(
            im3,
            "STAND-STYLE COMMAND DECK (R3) — TOP CONTROL LAYOUT & 3-STEP STAND CRADLES",
            f"BS1 R3 thin-shell base (246 x 202 x 51 mm, {bs_vol:.1f} cm3) · 6 ModMount v0.1 stations + 128 mm open central rear bus/cable bay",
            "STAND-STYLE R3 CAD · PHYSICAL FIT NOT TESTED",
            [
                ("#FDE047", "NO HINGES / NO AXLE: Left & Right 3-step stand cradles leave a 128 x 74 mm wide-open rear accessory bus & cable corridor."),
                ("#CBD5E1", "ELECTRICAL PENDING: 3-knob I2C isolation (CH422G 0x38-0x3B) & H1 HY2.0 vs JST-SH 3.3 V crossover remain pending. Zero servos inside."),
            ],
            legend=legend,
        )
        dr3 = ImageDraw.Draw(im3)
        draw_callout(dr3, (675, 250), (24, 108, 450, 166), "Left 3-Step Stand Cradle (X=-106..-64)", "3 stepped toe stops + R3 rounded rear backrest", "#B45309")
        draw_callout(dr3, (960, 410), (1450, 108, 1896, 166), "Open 128 x 74 mm Rear Bus/Cable Bay", "Unobstructed center span + rear cable exit notch", "#7C3AED")
        draw_callout(dr3, (615, 760), (24, 650, 450, 708), "Station J: Future COM-15168 (Reserved)", "25.4x50.8 EAGLE PCB + Ø46 sweep + ±X plug space", "#D97706")
        draw_callout(dr3, (1240, 620), (1450, 560, 1896, 618), "Stations K1..K3: 3x ABX00107 Knobs", "56 mm pitch · +Y Qwiic exits into open cable bay", "#0F766E")
        draw_callout(dr3, (1095, 865), (1450, 820, 1896, 878), "Station GP: Adafruit #5743 Gamepad", "Official STL · 24.1 mm rear CONN3 corridor to K2", "#1D4ED8")
        im3.save(IMG_DIR / "03-r3-top-control-layout.png")
        print("  Rendered -> 03-r3-top-control-layout.png")

    # 04: True STL Cross-Sections
    render_true_cross_sections(IMG_DIR / "04-r3-three-angle-section-and-insertion.png", params, geom, motion, slicer)
    print("  Rendered -> 04-r3-three-angle-section-and-insertion.png")
    print("[DONE] All 4 Stand-Style R3 studio & section views rendered.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
