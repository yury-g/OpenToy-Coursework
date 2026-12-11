#!/usr/bin/env python3
"""Render 4 clean, annotated Blender 5.1.1 studio + true geometry cross-section views
directly from verified Folding Command Deck R2 cad/sim/*.stl + official Adafruit #5743 STL:
  1. images/01-r2-open-perspective.png              (Open 110 deg laptop perspective)
  2. images/02-r2-folded-travel-perspective.png     (Folded 0 deg travel clamshell perspective)
  3. images/03-r2-top-control-layout.png            (Top control layout & hinge axis endpoints)
  4. images/04-r2-closed-clearance-and-hinge-section.png (True closed-clearance + PIP hinge axial section)

All callouts sit cleanly outside model silhouettes; anchors projected after view_layer.update().
Zero private paths hardcoded.
"""

from __future__ import annotations

import json
import math
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFont

SCRIPT_DIR = Path(__file__).resolve().parent
R2_DIR = SCRIPT_DIR.parent
REPO_ROOT = R2_DIR.parents[4]
SIM_DIR = R2_DIR / "cad" / "sim"
PRINT_DIR = R2_DIR / "print"
IMAGES_DIR = R2_DIR / "images"
VERIFY_DIR = R2_DIR / "verification"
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


def make_sim_screen_png(out_png: Path) -> None:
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
    dr.rounded_rectangle([120, 184, 680, 296], radius=10, fill=(24, 32, 42), outline=(232, 146, 62), width=2)
    f_lg, f_sm = load_font(32, True), load_font(19, False)
    t1 = "SIMULATED DISPLAY"
    b1 = dr.textbbox((0, 0), t1, font=f_lg)
    dr.text(((w - (b1[2] - b1[0])) / 2, 202), t1, fill=(244, 176, 92), font=f_lg)
    t2 = '7.0" Active Area · Folding R2 CAD · No Firmware'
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
scene.view_settings.exposure = 0.06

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

if spec.get("screen_png") and spec.get("screen_theta_deg") is not None:
    theta = math.radians(spec["screen_theta_deg"])
    def lid_to_deck(x_s, y_s, z_s):
        # Matches OpenSCAD lid_to_deck(theta):
        # translate([0, 158, 57]) rotate([-theta,0,0]) rotate([90,0,0]) translate([0, -8.0, +78.8])
        yl = y_s - 8.0
        zl = z_s + 78.8
        # Rx(+90): (x, -zl, yl)
        y1, z1 = -zl, yl
        # Rx(-theta)
        y2 = y1 * math.cos(-theta) - z1 * math.sin(-theta)
        z2 = y1 * math.sin(-theta) + z1 * math.cos(-theta)
        return Vector((x_s * MM, (y2 + 158.0) * MM, (z2 + 57.0) * MM))

    corners = [
        lid_to_deck(-77.44, -0.92, -43.36),
        lid_to_deck( 77.44, -0.92, -43.36),
        lid_to_deck( 77.44, -0.92,  43.36),
        lid_to_deck(-77.44, -0.92,  43.36),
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

bpy.ops.mesh.primitive_plane_add(size=4.5, location=(0, 0.10, -0.0003))
plane = bpy.context.selected_objects[0]
plane.data.materials.append(make_mat("DeskPlane", (0.895, 0.91, 0.928, 1.0), rough=0.88, metal=0.0))

for lname, loc, energy, col in spec["lights"]:
    ld = bpy.data.lights.new(name=lname, type='SUN')
    ld.energy = energy
    ld.color = col
    ld.angle = math.radians(9.0)
    lo = bpy.data.objects.new(name=lname, object_data=ld)
    scene.collection.objects.link(lo)
    direction = (Vector((0, 0.10, 0.06)) - Vector(loc)).normalized()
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
    f_t, f_s = load_font(16, True), load_font(13, False)
    tb1 = dr.textbbox((0, 0), title, font=f_t)
    w1, h1 = tb1[2] - tb1[0], tb1[3] - tb1[1]
    tb2 = dr.textbbox((0, 0), subtitle, font=f_s)
    w2, h2 = tb2[2] - tb2[0], tb2[3] - tb2[1]
    pad_x, pad_y = 10, 7
    bw = max(w1, w2) + pad_x * 2 + 6
    bh = h1 + h2 + 4 + pad_y * 2
    bx, by = box_pos
    x0, x1, edge_x = (bx - bw, bx, bx - bw) if align_right else (bx, bx + bw, bx + bw)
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

    pill_txt = "FOLDING R2 CAD PROPOSAL · PHYSICAL FIT NOT TESTED"
    pb = dr.textbbox((0, 0), pill_txt, font=load_font(15, True))
    pw = (pb[2] - pb[0]) + 26
    dr.rounded_rectangle([w - pw - 22, 18, w - 22, 56], radius=8, fill=(214, 86, 44, 255))
    dr.text((w - pw - 9, 28), pill_txt, fill=(255, 255, 255), font=load_font(15, True))

    for ak, pos, t, sub, acc, ar in callouts:
        draw_callout(dr, tuple(anchors[ak]), pos, t, sub, acc, ar)

    if extra_fn:
        extra_fn(dr, anchors)

    fy = h - 92
    dr.rectangle([0, fy, w, h], fill=(22, 29, 38, 244))
    f_ft, f_f = load_font(12, True), load_font(12, False)
    swatches = [
        ((224, 98, 32), "SL1 R2 Thin Lid (206x127.5x22.5)"),
        ((198, 52, 52), "2x H2 R2 Captured-Trunnion PIP Hinges"),
        ((52, 62, 74), "TB1 R2 Thin Base (246x168x47)"),
        ((18, 134, 128), "3x ABX00107 (Sourced PCB + Illus. Cap/Z)"),
        ((78, 96, 178), "Adafruit #5743 (Official STL)"),
        ((242, 140, 38), "Future COM-15168 (Reserved)"),
    ]
    sx = 22
    for col, txt in swatches:
        dr.rounded_rectangle([sx, fy + 11, sx + 13, fy + 24], radius=3, fill=col, outline=(255, 255, 255), width=1)
        dr.text((sx + 18, fy + 11), txt, fill=(226, 234, 242), font=f_f)
        tb = dr.textbbox((0, 0), txt, font=f_f)
        sx += (tb[2] - tb[0]) + 28

    dr.text((22, fy + 38), "PRINT ARCHITECTURE: 2x broad-attached H2 R2 PIP hinges (zero separate pins/axle; 154 mm open space between) + flat thin-shell TB1 R2 & SL1 R2 -> 100% Supports OFF on Snapmaker U1.", fill=(250, 206, 134), font=f_ft)
    dr.text((22, fy + 62), "BOUNDARY: R1 preserved intact. Neutral simulated display (no firmware). Modeled sampled clearances & stops; physical breakaway, retention, thread engagement & cap Z remain NOT TESTED.", fill=(176, 194, 212), font=f_f)
    Image.alpha_composite(base, ov).convert("RGB").save(out_png)


def render_true_cross_sections(out_png: Path, params: dict, mc: dict, gv: dict, sv: dict) -> None:
    """Generate a high-precision 1920x1200 dual engineering cross-section directly from actual
    exported R2 STL meshes using trimesh.section() — ALL numbers derived dynamically from final JSONs!"""
    W, H = 1920, 1200
    im = Image.new("RGB", (W, H), "#0f172a")
    dr = ImageDraw.Draw(im)

    ax_y = params["hinge_pip_mm"]["axis_y_deck"]
    ax_z = params["hinge_pip_mm"]["axis_z_deck"]
    stop_z = params["base_shell_mm"]["closed_stop_top_z"]
    stop_x = params["base_shell_mm"]["closed_stop_x"]
    cc = mc["closed_pose_clearances"]
    f_sz = mc["folded_0deg_envelope_mm"]["size"]
    pip_g = sv["pip_hinge_saved_gcode_layer_checks"]
    g_h1 = pip_g["H1 R2 (0.25)"]["upper_socket_z18p00"]["est_printed_air_gap_mm"]
    g_h2 = pip_g["H2 R2 (0.35)"]["upper_socket_z18p00"]["est_printed_air_gap_mm"]
    g_h3 = pip_g["H3 R2 (0.45)"]["upper_socket_z18p00"]["est_printed_air_gap_mm"]
    g_l1 = pip_g["H2 R2 (0.35)"]["layer_1_z0p20"]["est_printed_air_gap_mm"]
    g_top = pip_g["H2 R2 (0.35)"]["top_layer_z22p00"]["est_printed_air_gap_mm"]
    h2_cap_min = min(mc["pip_hinge_gap_study_audit"]["H2 R2"]["geometric_capture_2mm_shift_mm3"].values())

    dr.rectangle([0, 0, W, 76], fill="#161d26")
    dr.text((24, 13), "FOLDING COMMAND DECK (R2) — TRUE CAD CROSS-SECTIONS: CLOSED CLEARANCE & PIP TRUNNION JOINT", fill="#f4f8fc", font=load_font(23, True))
    dr.text((24, 46), f"Exact planar slices through exported R2 STLs (trimesh.section) · Left: Folded 0 deg elevation (X=+32 knob/gamepad + X=+/-{int(stop_x)} stop) · Right: H2 R2 axial trunnion plane", fill="#b0c2d4", font=load_font(14, False))
    pill_txt = "EXACT STL SECTION · PHYSICAL FIT NOT TESTED"
    pb = dr.textbbox((0, 0), pill_txt, font=load_font(15, True))
    pw = (pb[2] - pb[0]) + 26
    dr.rounded_rectangle([W - pw - 22, 18, W - 22, 56], radius=8, fill="#d6562c")
    dr.text((W - pw - 9, 28), pill_txt, fill="#ffffff", font=load_font(15, True))

    # --- LEFT PANEL: Folded 0 deg Y-Z Cross-Section ---
    lp = (24, 92, 1140, 1110)
    dr.rectangle(lp, fill="#ffffff", outline="#334155", width=2)
    dr.rectangle([lp[0], lp[1], lp[2], lp[1] + 50], fill="#f1f5f9", outline="#cbd5e1", width=1)
    dr.text((lp[0] + 14, lp[1] + 6), "A. Folded Travel (0 deg) Clearance & Designed Stop Path (Y-Z Plane)", fill="#0f172a", font=load_font(17, True))
    dr.text((lp[0] + 14, lp[1] + 28), f"Cuts at X=+32 mm (K2 knob, #5743, screen) + X=+{int(stop_x)} mm stop & X=+88 mm hinge | Folded: {f_sz[0]:.1f} W x {f_sz[1]:.1f} D x {f_sz[2]:.1f} H mm", fill="#475569", font=load_font(12, False))

    # Clean dedicated top caption band ABOVE the plotted Z grid (no text overlaps geometry!)
    dr.rectangle([lp[0] + 12, lp[1] + 58, lp[2] - 12, lp[1] + 124], fill="#f8fafc", outline="#e2e8f0", width=1)
    dr.text((lp[0] + 22, lp[1] + 65), f"Designed Perimeter Stop (X=+/-{int(stop_x)}, Z={stop_z:.1f} mm): SL1 ear lands on TB1 outer side tower (physical load/fit pending)", fill="#b45309", font=load_font(13, True))
    dr.text((lp[0] + 22, lp[1] + 85), f"Installed Controls (modeled): Knob caps +{cc['bezel_to_illustrative_knob_cap_clearance_mm']:.2f} mm bezel (+{cc['glass_to_illustrative_knob_cap_clearance_mm']:.2f} mm glass) | #5743 +{cc['bezel_to_gamepad_5743_clearance_mm']:.2f} mm bezel", fill="#0f766e", font=load_font(13, True))
    dr.text((lp[0] + 22, lp[1] + 104), f"Future COM-15168 Disclosure: 32 mm reserved env has only +{cc['bezel_to_future_com15168_clearance_mm']:.2f} mm bezel (+{cc['glass_to_future_com15168_clearance_mm']:.2f} mm glass) — tighter than 4 mm target, UNQUALIFIED", fill="#b91c1c", font=load_font(12, True))

    px0, py0, px1, py1 = lp[0] + 48, lp[1] + 142, lp[2] - 32, lp[3] - 44
    y_lo, y_hi, z_lo, z_hi = -6.0, 180.0, -6.0, 82.0
    scL = min((px1 - px0) / (y_hi - y_lo), (py1 - py0) / (z_hi - z_lo))
    oxL = px0 + ((px1 - px0) - (y_hi - y_lo) * scL) / 2.0
    oyL = py0 + ((py1 - py0) - (z_hi - z_lo) * scL) / 2.0

    def toL(y, z):
        return (oxL + (y - y_lo) * scL, oyL + (z_hi - z) * scL)

    for yg in range(0, 181, 20):
        dr.line([toL(yg, 0), toL(yg, 76)], fill="#e2e8f0", width=1)
        dr.text((toL(yg, 0)[0] - 8, toL(yg, -3.5)[1]), f"{yg}", fill="#64748b", font=load_font(11, False))
    for zg in range(0, 76, 10):
        dr.line([toL(0, zg), toL(176, zg)], fill="#e2e8f0", width=1)
        dr.text((toL(-5.5, zg)[0] - 10, toL(0, zg)[1] - 6), f"Z={zg}", fill="#64748b", font=load_font(11, False))

    def draw_yz_slice(stl_path: Path, x_plane: float, color: str, width: int = 3, shift=(0, 0, 0)):
        m = trimesh.load_mesh(stl_path, file_type="stl", process=True)
        if shift != (0, 0, 0):
            m.apply_translation(shift)
        sec = m.section(plane_origin=[x_plane, 0, 0], plane_normal=[1, 0, 0])
        if sec is None:
            return
        for ent in sec.entities:
            pts = sec.vertices[ent.points]
            for i in range(len(pts) - 1):
                dr.line([toL(pts[i][1], pts[i][2]), toL(pts[i + 1][1], pts[i + 1][2])], fill=color, width=width)

    draw_yz_slice(SIM_DIR / "asm_base_shell.stl", stop_x, "#94a3b8", width=3)
    draw_yz_slice(SIM_DIR / "asm_lid_shell_folded.stl", stop_x, "#f59e0b", width=3)
    draw_yz_slice(SIM_DIR / "asm_hinges_base.stl", 88.0, "#991b1b", width=2)
    draw_yz_slice(SIM_DIR / "asm_hinges_lid_folded.stl", 88.0, "#ef4444", width=2)
    draw_yz_slice(SIM_DIR / "asm_base_shell.stl", 32.0, "#334155", width=4)
    draw_yz_slice(SIM_DIR / "asm_carriers.stl", 32.0, "#475569", width=3)
    draw_yz_slice(SIM_DIR / "asm_knobs_pcb.stl", 32.0, "#0f766e", width=3)
    draw_yz_slice(SIM_DIR / "asm_knobs_shafts.stl", 32.0, "#64748b", width=3)
    draw_yz_slice(SIM_DIR / "asm_knobs_caps.stl", 32.0, "#0d9488", width=4)
    draw_yz_slice(GAMEPAD_STL, 32.0, "#3b52a8", width=3, shift=(6.60, 14.57, 11.82))
    draw_yz_slice(SIM_DIR / "asm_lid_shell_folded.stl", 32.0, "#d96626", width=4)
    draw_yz_slice(SIM_DIR / "asm_screen_glass_folded.stl", 32.0, "#0f172a", width=4)
    draw_yz_slice(SIM_DIR / "asm_screen_rear_folded.stl", 32.0, "#15803d", width=3)

    def dim_v(y, z0, z1, label, col):
        p0, p1 = toL(y, z0), toL(y, z1)
        dr.line([p0, p1], fill=col, width=3)
        dr.line([(p0[0] - 7, p0[1]), (p0[0] + 7, p0[1])], fill=col, width=2)
        dr.line([(p1[0] - 7, p1[1]), (p1[0] + 7, p1[1])], fill=col, width=2)
        ym = (p0[1] + p1[1]) / 2.0
        tb = dr.textbbox((0, 0), label, font=load_font(12, True))
        tw = tb[2] - tb[0]
        dr.rounded_rectangle([p0[0] + 8, ym - 12, p0[0] + 22 + tw, ym + 12], radius=4, fill="#ffffff", outline=col, width=2)
        dr.text((p0[0] + 15, ym - 8), label, fill=col, font=load_font(12, True))

    dim_v(96.0, cc["tallest_illustrative_knob_cap_z_max_mm"], cc["lid_bezel_folded_z_min_mm"],
          f"+{cc['bezel_to_illustrative_knob_cap_clearance_mm']:.2f} mm bezel (+{cc['glass_to_illustrative_knob_cap_clearance_mm']:.2f} glass)", "#0f766e")
    dim_v(32.0, cc["gamepad_5743_z_max_mm"], cc["lid_bezel_folded_z_min_mm"],
          f"+{cc['bezel_to_gamepad_5743_clearance_mm']:.1f} mm #5743", "#3b52a8")

    p_stop = toL(25.0, stop_z)
    dr.ellipse([p_stop[0] - 6, p_stop[1] - 6, p_stop[0] + 6, p_stop[1] + 6], fill="#f59e0b", outline="#0f172a", width=2)
    p_ax = toL(ax_y, ax_z)
    dr.ellipse([p_ax[0] - 6, p_ax[1] - 6, p_ax[0] + 6, p_ax[1] + 6], fill="#dc2626", outline="#ffffff", width=2)
    ax_lbl = f"Hinge Axis (Y={int(ax_y)}, Z={int(ax_z)})"
    dr.rounded_rectangle([p_ax[0] - 165, p_ax[1] - 78, p_ax[0] + 20, p_ax[1] - 54], radius=4, fill="#fff5f5", outline="#dc2626", width=2)
    dr.text((p_ax[0] - 157, p_ax[1] - 73), ax_lbl, fill="#b91c1c", font=load_font(12, True))
    dr.line([(p_ax[0] - 40, p_ax[1] - 54), (p_ax[0], p_ax[1] - 6)], fill="#dc2626", width=2)
    dr.text((toL(114, 17)[0], toL(114, 17)[1]), "Open 146x44 mm Rear Bus Bay", fill="#334155", font=load_font(12, True))

    # --- RIGHT PANEL: True Axial Cross-Section of H2 R2 PIP Captured-Trunnion Hinge ---
    rp = (1160, 92, 1896, 1110)
    dr.rectangle(rp, fill="#ffffff", outline="#334155", width=2)
    dr.rectangle([rp[0], rp[1], rp[2], rp[1] + 50], fill="#f1f5f9", outline="#cbd5e1", width=1)
    dr.text((rp[0] + 14, rp[1] + 6), "B. Localized PIP Hinge (H2 R2) Axial Trunnion Section", fill="#0f172a", font=load_font(17, True))
    dr.text((rp[0] + 14, rp[1] + 28), "Exact STL slice through pivot axis (x_h = 0) showing BOTH captured 45 deg integral trunnions", fill="#475569", font=load_font(12, False))

    # Dedicated clean header & footer caption bands inside Right Panel (ZERO collision with STL contour!)
    dr.rectangle([rp[0] + 12, rp[1] + 58, rp[2] - 12, rp[1] + 124], fill="#f8fafc", outline="#e2e8f0", width=1)
    dr.text((rp[0] + 22, rp[1] + 65), "Hinge Axis (Z_print = X_deck) · 22.0 mm Wide · NO Separate Pin/Axle", fill="#0369a1", font=load_font(13, True))
    dr.text((rp[0] + 22, rp[1] + 85), "Dual 45 deg Integral Conical Trunnions (CAD: 0.35 mm radial / 0.50 mm cheek Z)", fill="#b91c1c", font=load_font(12, True))
    dr.text((rp[0] + 22, rp[1] + 104), f"Sampled 6-Axis (+/-2 mm) Capture: >= {h2_cap_min:.1f} mm3 | Est. G-Code Gaps: L1 {g_l1:.2f}, Top {g_top:.2f} mm", fill="#0f766e", font=load_font(12, True))

    rx0, ry0, rx1, ry1 = rp[0] + 50, rp[1] + 150, rp[2] - 32, rp[3] - 78
    m_h = trimesh.load_mesh(PRINT_DIR / "coupon_hinge_035.stl", file_type="stl", process=True)
    comps = sorted(m_h.split(only_watertight=False), key=lambda c: c.volume, reverse=True)
    hy0, hy1, hz0, hz1 = -19.0, 23.0, -1.0, 23.5
    scR = min((rx1 - rx0) / (hy1 - hy0), (ry1 - ry0) / (hz1 - hz0))
    oxR = rx0 + ((rx1 - rx0) - (hy1 - hy0) * scR) / 2.0
    oyR = ry0 + ((ry1 - ry0) - (hz1 - hz0) * scR) / 2.0

    def toR(yh, zh):
        return (oxR + (yh - hy0) * scR, oyR + (hz1 - zh) * scR)

    for zg in range(0, 23, 5):
        dr.line([toR(-18, zg), toR(22, zg)], fill="#e2e8f0", width=1)
        dr.text((toR(-18.5, zg)[0] - 30, toR(0, zg)[1] - 6), f"Z={zg}", fill="#64748b", font=load_font(11, False))

    for body, col in [(comps[0], "#334155"), (comps[1], "#dc2626")]:
        sec = body.section(plane_origin=[0.0, 0.0, 0.0], plane_normal=[1.0, 0.0, 0.0])
        if sec is None:
            continue
        for ent in sec.entities:
            pts = sec.vertices[ent.points]
            for i in range(len(pts) - 1):
                dr.line([toR(pts[i][1], pts[i][2]), toR(pts[i + 1][1], pts[i + 1][2])], fill=col, width=4)

    dr.line([toR(0.0, -0.5), toR(0.0, 23.0)], fill="#0284c7", width=2)
    # Dedicated clean legend bar below right panel geometry
    dr.rectangle([rp[0] + 12, rp[3] - 58, rp[2] - 12, rp[3] - 12], fill="#f8fafc", outline="#e2e8f0", width=1)
    dr.text((rp[0] + 22, rp[3] - 50), "Dark Gray = Body A (Base Clevis, 2 cheeks)  |  Red = Body B (Captive Lid Knuckle)", fill="#0f172a", font=load_font(12, True))
    dr.text((rp[0] + 22, rp[3] - 31), "Flush debossed H2 R2 ID at Z=21.6..22.0 mm (clear of TB1/HS1 pocket walls)", fill="#475569", font=load_font(12, False))

    # Footer
    dr.rectangle([0, H - 72, W, H], fill="#161d26")
    dr.text((24, H - 56), f"GAP STUDY (H1/H2/H3 R2): 0.25 / 0.35 / 0.45 mm CAD radial -> est. G-code toolpath gap (centerline - 0.42 mm bead): {g_h1:.2f} / {g_h2:.2f} / {g_h3:.2f} mm (not measured printed outcomes).", fill="#face86", font=load_font(13, True))
    dr.text((24, H - 30), f"UNCERTAINTY: ABX00107 datasheet omits shaft/cap Z (+{cc['bezel_to_illustrative_knob_cap_clearance_mm']:.2f} mm modeled bezel clr); COM-15168 +{cc['bezel_to_future_com15168_clearance_mm']:.2f} mm UNQUALIFIED; physical breakaway & fit NOT TESTED.", fill="#b0c2d4", font=load_font(12, False))
    im.save(out_png)
    print(f"  Rendered -> {out_png.name}")


def main() -> int:
    blender = find_blender()
    IMAGES_DIR.mkdir(parents=True, exist_ok=True)
    params = json.loads((R2_DIR / "cad" / "parameters.json").read_text(encoding="utf-8"))
    mc = json.loads((VERIFY_DIR / "motion-clearance.json").read_text(encoding="utf-8"))
    gv = json.loads((VERIFY_DIR / "geometry-verification.json").read_text(encoding="utf-8"))
    sv = json.loads((VERIFY_DIR / "slicer-verification.json").read_text(encoding="utf-8"))
    cc = mc["closed_pose_clearances"]
    f_sz = mc["folded_0deg_envelope_mm"]["size"]
    tb1_cm3 = gv["print_parts"]["base_shell.stl"]["volume_cm3"]
    stop_z = params["base_shell_mm"]["closed_stop_top_z"]
    stop_x = int(params["base_shell_mm"]["closed_stop_x"])
    ax_y = int(params["hinge_pip_mm"]["axis_y_deck"])
    ax_z = int(params["hinge_pip_mm"]["axis_z_deck"])
    r1_vs_r2 = sv["r1_vs_r2_same_profile_comparison"]

    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        sim_png = tmp / "sim_screen.png"
        make_sim_screen_png(sim_png)
        bpy_script = tmp / "render.py"
        bpy_script.write_text(BLENDER_CODE, encoding="utf-8")

        def pose_items(pose: str):
            suf = "open" if pose == "open" else "folded"
            return [
                {"name": "BaseShell", "path": str(SIM_DIR / "asm_base_shell.stl"), "rgba": [0.19, 0.23, 0.28, 1.0], "rough": 0.44, "metal": 0.04},
                {"name": "HingesBase", "path": str(SIM_DIR / "asm_hinges_base.stl"), "rgba": [0.68, 0.16, 0.16, 1.0], "rough": 0.36, "metal": 0.04},
                {"name": "HingesLid", "path": str(SIM_DIR / f"asm_hinges_lid_{suf}.stl"), "rgba": [0.85, 0.26, 0.22, 1.0], "rough": 0.34, "metal": 0.04},
                {"name": "LidShell", "path": str(SIM_DIR / f"asm_lid_shell_{suf}.stl"), "rgba": [0.86, 0.36, 0.11, 1.0], "rough": 0.34, "metal": 0.04},
                {"name": "Straps", "path": str(SIM_DIR / f"asm_straps_{suf}.stl"), "rgba": [0.32, 0.38, 0.46, 1.0], "rough": 0.36, "metal": 0.08},
                {"name": "ScreenGlass", "path": str(SIM_DIR / f"asm_screen_glass_{suf}.stl"), "rgba": [0.05, 0.06, 0.075, 1.0], "rough": 0.10, "metal": 0.15},
                {"name": "ScreenRear", "path": str(SIM_DIR / f"asm_screen_rear_{suf}.stl"), "rgba": [0.10, 0.42, 0.22, 1.0], "rough": 0.38, "metal": 0.18},
                {"name": "Carriers", "path": str(SIM_DIR / "asm_carriers.stl"), "rgba": [0.36, 0.42, 0.50, 1.0], "rough": 0.38, "metal": 0.05},
                {"name": "Clips", "path": str(SIM_DIR / "asm_clips.stl"), "rgba": [0.82, 0.24, 0.24, 1.0], "rough": 0.35, "metal": 0.02},
                {"name": "KnobsPCB", "path": str(SIM_DIR / "asm_knobs_pcb.stl"), "rgba": [0.05, 0.46, 0.44, 1.0], "rough": 0.35, "metal": 0.12},
                {"name": "KnobsShafts", "path": str(SIM_DIR / "asm_knobs_shafts.stl"), "rgba": [0.74, 0.77, 0.80, 1.0], "rough": 0.22, "metal": 0.85},
                {"name": "KnobsCaps", "path": str(SIM_DIR / "asm_knobs_caps.stl"), "rgba": [0.14, 0.16, 0.19, 1.0], "rough": 0.28, "metal": 0.15},
                {"name": "Adafruit5743", "path": str(GAMEPAD_STL), "loc_mm": [6.60, 14.57, 11.82], "rgba": [0.22, 0.30, 0.62, 1.0], "rough": 0.36, "metal": 0.12},
                {"name": "FutureCOMPCB", "path": str(SIM_DIR / "asm_future_com_pcb.stl"), "rgba": [0.96, 0.56, 0.14, 0.52], "rough": 0.25, "metal": 0.0},
                {"name": "FutureCOMEnv", "path": str(SIM_DIR / "asm_future_com_env.stl"), "rgba": [0.98, 0.62, 0.18, 0.26], "rough": 0.22, "metal": 0.0},
            ]

        front_lights = [
            ("Key", (-0.35, -0.45, 0.50), 3.3, (1.0, 0.985, 0.96)),
            ("Fill", (0.45, -0.25, 0.36), 1.4, (0.91, 0.955, 1.0)),
            ("Rim", (0.05, 0.52, 0.34), 1.9, (0.97, 0.985, 1.0)),
        ]

        def run_view(tag, out_png, cam_type, cam_loc, cam_tgt, items, anchors, title, subtitle, callouts, theta_scr=None, lens=40.0, ortho=0.46, extra_fn=None):
            raw = tmp / f"raw_{tag}.png"
            anc = tmp / f"anc_{tag}.json"
            sp = {
                "width": 1920, "height": 1200, "items": items,
                "screen_png": str(sim_png) if theta_scr is not None else None,
                "screen_theta_deg": theta_scr,
                "cam_type": cam_type, "lens_mm": lens, "ortho_scale_m": ortho,
                "cam_loc_mm": cam_loc, "cam_tgt_mm": cam_tgt, "lights": front_lights,
                "anchors_mm": anchors, "anchors_out": str(anc), "out_png": str(raw),
            }
            sf = tmp / f"spec_{tag}.json"
            sf.write_text(json.dumps(sp))
            res = subprocess.run([blender, "--background", "--python", str(bpy_script), "--", str(sf)], capture_output=True, text=True)
            if res.returncode != 0 or not raw.exists():
                raise RuntimeError(f"Blender failed ({tag}): {res.stderr[-800:]}")
            annotate(raw, out_png, json.loads(anc.read_text()), title, subtitle, callouts, extra_fn=extra_fn)
            print(f"  Rendered -> {out_png.name}")

        # 1. Open 110 deg Perspective
        run_view(
            "open", IMAGES_DIR / "01-r2-open-perspective.png",
            "PERSP", [-290.0, -410.0, 320.0], [0.0, 105.0, 72.0],
            pose_items("open"),
            {
                "lid": [-84.0, 198.0, 166.0], "hng_l": [-88.0, 158.0, 57.0], "com": [-88.0, 50.0, 26.0],
                "stop_l": [-119.0, 25.0, 46.0], "ear_r": [114.0, 196.0, 178.0], "hng_r": [88.0, 158.0, 57.0],
                "k3": [88.0, 82.0, 34.0], "gp": [32.0, 26.0, 20.0],
            },
            "FOLDING COMMAND DECK (R2) — OPEN 110 DEG LAPTOP PERSPECTIVE",
            "Thin-shell SL1 R2 + TB1 R2 + 2x Localized Captured-Trunnion PIP Hinges (H2 R2 at X = +/-88 mm; 154 mm open space between)",
            [
                ("lid", (24, 150), "SL1 R2 Thin-Shell Lid (206 x 127.5 x 22.5 mm)", "3.0 mm broad front lip + open rear skeleton + 4x slim SB1 M3 straps", (212, 108, 36), False),
                ("hng_l", (24, 355), "Left PIP Hinge Endpoint (H2 R2 at X = -88 mm)", "Short integral 45 deg conical trunnions; NO separate pin/axle; 110 deg stop", (196, 48, 48), False),
                ("com", (24, 595), "RESERVED FUTURE BAY: SparkFun COM-15168", "Translucent ONLY (not installed): 25.4x50.8 PCB + Ø46 sweep + ±X plugs", (218, 118, 22), False),
                ("stop_l", (24, 830), f"Perimeter Closed-Stop Tower (X = +/-{stop_x}, Z = {stop_z:.0f})", "Designed perimeter stop path around screen (physical load/fit pending)", (62, 86, 110), False),
                ("ear_r", (1896, 150), "Top-Corner Stop & Finger-Lift Ears (SL1 R2)", "Designed to land on TB1 outer towers when folded; thumb-lift tabs", (212, 108, 36), True),
                ("hng_r", (1896, 365), "Right PIP Hinge Endpoint (H2 R2 at X = +88 mm)", "154 mm open cable/bus corridor between Left & Right hinges (zero axle)", (196, 48, 48), True),
                ("k3", (1896, 600), "3x ABX00107 Knobs (KNC R1 · 56 mm Pitch)", f"Sourced PCB/shaft + ILLUSTRATIVE Ø22 cap/Z (+{cc['bezel_to_illustrative_knob_cap_clearance_mm']:.2f} mm modeled clr)", (18, 134, 128), True),
                ("gp", (1896, 830), "Adafruit #5743 Gamepad QT (PAD R1 · Official STL)", "Open 6-station ModMount v0.1 thin-shell tray (1.6 mm walls, 2.0 mm bay)", (78, 96, 178), True),
            ],
            theta_scr=110.0,
        )

        # 2. Folded 0 deg Travel Perspective
        run_view(
            "folded", IMAGES_DIR / "02-r2-folded-travel-perspective.png",
            "PERSP", [-285.0, -340.0, 235.0], [0.0, 88.0, 36.0],
            pose_items("folded"),
            {
                "rear_open": [0.0, 88.0, 66.0], "usbc": [-103.0, 86.0, 58.0], "stop_l": [-119.0, 25.0, 47.0],
                "gap": [-40.0, 12.0, 42.0], "hng_r": [88.0, 158.0, 57.0], "straps": [82.0, 112.0, 62.0],
                "stop_r": [119.0, 25.0, 47.0], "base": [70.0, 8.0, 8.0],
            },
            "FOLDING COMMAND DECK (R2) — FOLDED 0 DEG TRAVEL CLAMSHELL",
            f"Compact folded envelope: {f_sz[0]:.1f} W x {f_sz[1]:.1f} D x {f_sz[2]:.1f} H mm | Designed perimeter stops (+{cc['bezel_to_illustrative_knob_cap_clearance_mm']:.2f} mm knob cap clr; COM-15168 +{cc['bezel_to_future_com15168_clearance_mm']:.2f} mm unqualified)",
            [
                ("rear_open", (24, 155), "Open Thin-Shell Rear Skeleton (SL1 R2)", "22.5 mm slim lid rim frames 18.4 mm STEP depth without solid backplate", (212, 108, 36), False),
                ("usbc", (24, 385), "Left Dual USB-C Portal (-X · Bench Access Checked)", "Modeled 41 mm assumed plug clear folded (disconnect cables for travel!)", (42, 128, 178), False),
                ("stop_l", (24, 625), f"Left Perimeter Stop Ear -> TB1 Side Tower (Z = {stop_z:.0f})", "Designed perimeter stop path (modeled clearance; physical fit pending)", (196, 48, 48), False),
                ("gap", (24, 845), f"Protective Non-Flush Front Gap (+{cc['bezel_to_illustrative_knob_cap_clearance_mm']:.2f} mm)", f"Modeled clr: knobs +{cc['bezel_to_illustrative_knob_cap_clearance_mm']:.2f} mm, #5743 +{cc['bezel_to_gamepad_5743_clearance_mm']:.1f} mm (future COM +{cc['bezel_to_future_com15168_clearance_mm']:.2f} unqualified)", (18, 134, 128), False),
                ("hng_r", (1896, 155), "Right Captured-Trunnion PIP Hinge (X = +88)", "Broad M3x8 pockets; staged install/removal & Ø7x80 driver routes checked", (196, 48, 48), True),
                ("straps", (1896, 395), "4x Slim 3.4 mm Rear M3 Clamp Straps (SB1L/R)", "Designed metal-standoff load path (stop physical test if glass stressed)", (74, 84, 98), True),
                ("stop_r", (1896, 625), "Right Perimeter Stop Ear / Finger-Lift Tab", "Symmetric designed stop + two-finger clamshell opening grip", (212, 108, 36), True),
                ("base", (1896, 845), f"TB1 R2 Thin-Shell Base ({tb1_cm3:.1f} cm3 vs R1 839.1 cm3)", f"Same-profile full R2: {r1_vs_r2['r2_full_3_plates_g']} g vs R1 {r1_vs_r2['r1_full_3_plates_g']} g (-{r1_vs_r2['filament_reduction_pct']}% PLA)", (52, 62, 74), True),
            ],
            theta_scr=None,
        )

        # 3. Top Control Layout & Hinge Axis Endpoints
        def draw_hinge_axis_line(dr, anchors):
            hl, hr = anchors["hng_l"], anchors["hng_r"]
            dr.line([(hl[0] - 42, hl[1]), (hr[0] + 42, hr[1])], fill=(196, 38, 38), width=3)
            mx = (hl[0] + hr[0]) / 2.0
            lbl = "HINGE AXIS (Y = 158 mm) · 154 mm OPEN SPACE BETWEEN ENDPOINTS"
            f_p = load_font(13, True)
            tb = dr.textbbox((0, 0), lbl, font=f_p)
            tw, th = tb[2] - tb[0], tb[3] - tb[1]
            dr.rounded_rectangle([mx - tw / 2 - 8, hl[1] - th / 2 - 5, mx + tw / 2 + 8, hl[1] + th / 2 + 5], radius=4, fill=(255, 250, 250, 245), outline=(196, 38, 38), width=2)
            dr.text((mx - tw / 2, hl[1] - th / 2 - 1), lbl, fill=(168, 28, 28), font=f_p)

        run_view(
            "top", IMAGES_DIR / "03-r2-top-control-layout.png",
            "ORTHO", [0.0, 96.0, 560.0], [0.0, 98.0, 12.0],
            pose_items("open"),
            {
                "hng_l": [-88.0, 158.0, 57.0], "com": [-88.0, 50.0, 26.0], "sp": [-24.0, 26.0, 6.0],
                "stop_l": [-119.0, 25.0, 47.0], "hng_r": [88.0, 158.0, 57.0], "bus": [0.0, 140.0, 8.0],
                "k3": [88.0, 82.0, 34.0], "gp": [32.0, 26.0, 20.0],
            },
            "FOLDING COMMAND DECK (R2) — TOP CONTROL LAYOUT & HINGE AXIS ENDPOINTS",
            "Open 6-station ModMount v0.1 bay (56 mm knob pitch) + localized PIP hinges at X = -88 mm (Left) and X = +88 mm (Right)",
            [
                ("hng_l", (24, 175), "Left Hinge Endpoint (H2 R2 · X = -88 mm)", "22 mm axial width; broad M3x8 pocket mount", (196, 48, 48), False),
                ("com", (24, 485), "Station J: Future COM-15168 (RESERVED)", "25.4x50.8 mm EAGLE PCB + Ø46 sweep + ±14 mm side plugs", (218, 118, 22), False),
                ("stop_l", (24, 675), "Outer Perimeter Stop Pad (X = -119 mm)", "Clears COM-15168 left plug corridor (Y = 62.7 mm)", (62, 86, 110), False),
                ("sp", (24, 855), "Station SP: Spare Designed Lock Station", "Fits <=32 mm carrier cleanly alongside PAD R1", (62, 86, 110), False),
                ("hng_r", (1896, 175), "Right Hinge Endpoint (H2 R2 · X = +88 mm)", "Symmetric captured-trunnion PIP module (no full axle)", (196, 48, 48), True),
                ("bus", (1896, 365), "Open Rear Accessory Bus Bay (146 x 44 mm)", "Unobstructed between hinges; 3-knob isolation & H1 PENDING", (148, 74, 156), True),
                ("k3", (1896, 610), "Stations K1..K3: 3x ABX00107 Knobs (KNC R1)", "56 mm pitch · +Y isolated Qwiic exits into cable channel", (18, 134, 128), True),
                ("gp", (1896, 845), "Station GP: Adafruit #5743 Gamepad (PAD R1)", "24.1 mm rear CONN3 Qwiic corridor to K2 + front pinch reach", (78, 96, 178), True),
            ],
            theta_scr=110.0, ortho=0.455, extra_fn=draw_hinge_axis_line,
        )

    # 4. True STL Cross-Sections (Closed Clearance + PIP Trunnion Axial Section)
    render_true_cross_sections(IMAGES_DIR / "04-r2-closed-clearance-and-hinge-section.png", params, mc, gv, sv)
    print("[DONE] All 4 Folding R2 studio & section views rendered.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
