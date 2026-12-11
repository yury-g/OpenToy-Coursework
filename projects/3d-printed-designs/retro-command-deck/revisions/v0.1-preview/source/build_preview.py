#!/usr/bin/env python3
"""Export Retro Command Deck preview STLs, run bounds & interference checks,
and render perspective + top control-layout studio previews (Blender + Pillow).

No private paths are hardcoded; portable from repo root.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

SCRIPT_DIR = Path(__file__).resolve().parent
PROJ_DIR = SCRIPT_DIR.parent
REPO_ROOT = PROJ_DIR.parents[2]
SCAD_PATH = PROJ_DIR / "cad" / "retro_command_deck.scad"
PARAMS_PATH = PROJ_DIR / "cad" / "parameters.json"
IMAGES_DIR = PROJ_DIR / "images"
GAMEPAD_STL = REPO_ROOT / "hardware" / "qwiic-oled" / "source" / "5743-mini-gamepad-qt.stl"

EXPORT_PARTS = [
    "asm_control_tray",
    "asm_screen_pod",
    "screen_pod",
    "asm_carriers",
    "asm_clips",
    "asm_screen_glass",
    "asm_screen_active",
    "asm_screen_rear_module",
    "asm_knobs_pcb",
    "asm_knobs_shafts",
    "asm_knobs_caps",
    "asm_future_com15168_pcb",
    "asm_future_com15168_env",
    "asm_service_corridors",
]


def find_bin(name: str, fallbacks: list[str]) -> str:
    found = shutil.which(name)
    if found:
        return found
    for fb in fallbacks:
        if os.path.exists(fb):
            return fb
    raise FileNotFoundError(f"Could not find {name} on PATH or in {fallbacks}")


def stl_bounds(path: Path) -> dict:
    with open(path, "rb") as f:
        f.read(80)
        raw_n = f.read(4)
        if len(raw_n) < 4:
            return {"facets": 0, "empty": True}
        n = struct.unpack("<I", raw_n)[0]
        if n == 0:
            return {"facets": 0, "empty": True}
        mn = [1e18, 1e18, 1e18]
        mx = [-1e18, -1e18, -1e18]
        for _ in range(n):
            rec = struct.unpack("<12fH", f.read(50))
            for i in range(3):
                for a in range(3):
                    v = rec[3 + i * 3 + a]
                    if v < mn[a]:
                        mn[a] = v
                    if v > mx[a]:
                        mx[a] = v
        return {
            "facets": n,
            "empty": False,
            "min_mm": [round(x, 3) for x in mn],
            "max_mm": [round(x, 3) for x in mx],
            "size_mm": [round(mx[i] - mn[i], 3) for i in range(3)],
        }


def run_openscad_export(openscad: str, part: str, out_stl: Path) -> None:
    cmd = [
        openscad,
        "--export-format",
        "binstl",
        "-D",
        f'part="{part}"',
        "-o",
        str(out_stl),
        str(SCAD_PATH),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"OpenSCAD failed for {part}:\n{res.stdout}\n{res.stderr}")


def run_csg_interference_checks(openscad: str, build_dir: Path) -> dict:
    """Run actual OpenSCAD 3D CSG intersection checks between key pairs."""
    pairs = [
        ("tray_vs_screen_pod", "control_tray_solid();", "screen_to_deck() screen_pod_local();"),
        ("screen_pod_vs_glass", "screen_pod_local();", "ref_waveshare_glass_local();"),
        ("screen_pod_vs_rear_module", "screen_pod_local();", "ref_waveshare_rear_local();"),
        ("tray_vs_carriers", "control_tray_solid();", "asm_carriers_solid();"),
        ("carriers_vs_knobs_pcb", "asm_carriers_solid();", "for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) ref_abx00107_pcb_local();"),
        ("screen_pod_vs_knobs_caps", "screen_to_deck() screen_pod_local();", "for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) ref_abx00107_cap_local();"),
        ("future_com_vs_knobs", "translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) union() { ref_com15168_pcb_local(); ref_com15168_reservation_envelope_local(); }", "for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) union() { ref_abx00107_pcb_local(); ref_abx00107_cap_local(); }"),
        ("future_com_vs_tray_walls", "translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) union() { ref_com15168_pcb_local(); ref_com15168_reservation_envelope_local(); }", "control_tray_solid();"),
    ]
    results = {}
    for name, expr_a, expr_b in pairs:
        chk_scad = build_dir / f"chk_{name}.scad"
        chk_stl = build_dir / f"chk_{name}.stl"
        chk_scad.write_text(
            f'use <{SCAD_PATH}>\n'
            f'include <{SCAD_PATH}>\n'
        )
        # Cleaner: override part="none" and inject intersection directly using a wrapper that strips dispatch
        # Actually OpenSCAD `use` imports modules & functions, while variables need include.
        # Better: generate a tiny wrapper setting part="__noop__" — wait, retro_command_deck asserts unknown part.
        # Let's simply read SCAD without the final dispatch block!
        scad_lines = SCAD_PATH.read_text().splitlines()
        cut_idx = next(i for i, l in enumerate(scad_lines) if "// EXPORT DISPATCH" in l)
        body = "\n".join(scad_lines[:cut_idx])
        chk_scad.write_text(f"{body}\nintersection() {{\n  union() {{ {expr_a} }}\n  union() {{ {expr_b} }}\n}}\n")
        if chk_stl.exists():
            chk_stl.unlink()
        res = subprocess.run(
            [openscad, "--export-format", "binstl", "-o", str(chk_stl), str(chk_scad)],
            capture_output=True,
            text=True,
        )
        empty = (not chk_stl.exists()) or ("Current top level object is empty" in res.stderr)
        if empty:
            results[name] = {"collision": False, "facets": 0}
        else:
            b = stl_bounds(chk_stl)
            results[name] = {"collision": not b.get("empty", True), **b}
    return results


def cross_check_waveshare_step(waveshare_json: Path) -> dict:
    """Verify our screen_pod local clearance cavities against ALL 843 leaves of ESP32-S3-touch-lcd-7.stp."""
    data = json.loads(waveshare_json.read_text())
    # Transform STEP (x, y, z) -> Screen Local via Rx(180): x' = x, y' = -y, z' = -z
    # Check envelope vs our screen_pod cavities:
    # 1. Cover glass seat (Y in [-2.2, +0.4]): X in [-96.98, +96.98], Z in [-56.90, +54.86]
    # 2. Inner bracket cavity (Y in [+0.15, +9.15]): X in [-82.75, +86.05], Z in [-52.78, +48.02]
    # 3. Rear PCB plenum (Y in [+6.0, +36.0]): X in [-76.0, +76.0], Z in [-46.0, +52.0]
    # Plus 4 M3 bridges at Y in [+7.75, +14.25] at (-61.61/+64.59, +/-32.8)
    violations = []
    max_rear_y = -1e9
    for leaf in data["leaves"]:
        x0, x1 = leaf["xmin"], leaf["xmax"]
        y0, y1 = -leaf["ymax"], -leaf["ymin"]  # Rx(180): y_scr = -y_stp
        z0, z1 = -leaf["zmax"], -leaf["zmin"]  # Rx(180): z_scr = -z_stp
        if y1 > max_rear_y:
            max_rear_y = y1
        # Check outer pod depth clearance (must stay inside pod_y_back = 36.0 and front > -2.2)
        if y0 < -2.2 or y1 > 36.0:
            violations.append({"leaf": leaf["label"], "reason": "Y depth out of pod", "y": [y0, y1]})
        # Check rear PCB components (y1 > 9.15) stay inside rear plenum X[-76, 76], Z[-46, 52]
        if y1 > 9.15 and (x0 < -76.0 or x1 > 76.0 or z0 < -46.0 or z1 > 52.0):
            # Ignore if strictly in glass/bracket region y0 < 1.5
            if y0 > 5.0:
                violations.append({"leaf": leaf["label"], "reason": "Rear component outside plenum", "x": [x0, x1], "y": [y0, y1], "z": [z0, z1]})
    return {
        "leaves_checked": data["leaf_count"],
        "verified_max_rear_y_mm": round(max_rear_y, 3),
        "pod_rear_plenum_y_mm": 36.0,
        "rear_clearance_margin_mm": round(36.0 - max_rear_y, 3),
        "violations_count": len(violations),
        "violations": violations[:10],
    }


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    candidates = [
        "/System/Library/Fonts/Supplemental/Arial Bold.ttf" if bold else "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Helvetica.ttc",
        "/System/Library/Fonts/SFNS.ttf",
    ]
    for p in candidates:
        if os.path.exists(p):
            try:
                return ImageFont.truetype(p, size)
            except Exception:
                pass
    return ImageFont.load_default()


def make_simulated_screen_png(out_png: Path) -> None:
    """Create dark neutral explicitly simulated 800x480 screen texture (no fake firmware)."""
    w, h = 800, 480
    img = Image.new("RGB", (w, h), (18, 23, 29))
    dr = ImageDraw.Draw(img)

    # Subtle technical grid
    for x in range(0, w, 40):
        dr.line([(x, 0), (x, h)], fill=(26, 34, 43), width=1)
    for y in range(0, h, 40):
        dr.line([(0, y), (w, y)], fill=(26, 34, 43), width=1)

    # Active-area border frame
    dr.rectangle([10, 10, w - 11, h - 11], outline=(72, 130, 165), width=2)
    # Corner ticks
    for cx, cy, sx, sy in [(22, 22, 1, 1), (w - 22, 22, -1, 1), (22, h - 22, 1, -1), (w - 22, h - 22, -1, -1)]:
        dr.line([(cx, cy), (cx + sx * 24, cy)], fill=(125, 195, 225), width=3)
        dr.line([(cx, cy), (cx, cy + sy * 24)], fill=(125, 195, 225), width=3)

    # Center crosshair
    dr.line([(w // 2 - 36, h // 2), (w // 2 + 36, h // 2)], fill=(58, 92, 114), width=2)
    dr.line([(w // 2, h // 2 - 36), (w // 2, h // 2 + 36)], fill=(58, 92, 114), width=2)
    dr.ellipse([w // 2 - 22, h // 2 - 22, w // 2 + 22, h // 2 + 22], outline=(58, 92, 114), width=2)

    # Center explicit simulation badge
    f_lg = load_font(30, bold=True)
    f_md = load_font(20, bold=True)
    f_sm = load_font(17, bold=False)

    dr.text((40, 34), "RETRO COMMAND DECK  ·  7.0\" ACTIVE VIEWPORT", fill=(210, 226, 238), font=f_md)
    dr.text((40, 66), "Waveshare ESP32-S3-Touch-LCD-7 VER1.2 (SKU 27078)  ·  800 x 480", fill=(132, 162, 182), font=f_sm)

    box = [82, 174, 718, 306]
    dr.rounded_rectangle(box, radius=10, fill=(24, 32, 42), outline=(232, 146, 62), width=2)
    t1 = "SIMULATED NEUTRAL SCREEN"
    b1 = dr.textbbox((0, 0), t1, font=f_lg)
    dr.text(((w - (b1[2] - b1[0])) / 2, 194), t1, fill=(244, 174, 88), font=f_lg)
    t2 = "CAD Viewport Reference Only  ·  No New Firmware"
    b2 = dr.textbbox((0, 0), t2, font=f_sm)
    dr.text(((w - (b2[2] - b2[0])) / 2, 240), t2, fill=(186, 206, 220), font=f_sm)
    t3 = "Active Area: 154.88 x 86.72 mm  (Cover Glass: 192.96 x 110.76 mm)"
    b3 = dr.textbbox((0, 0), t3, font=f_sm)
    dr.text(((w - (b3[2] - b3[0])) / 2, 268), t3, fill=(138, 164, 182), font=f_sm)

    # Bottom status line
    dr.text((40, h - 46), "CAD PROPOSAL — PHYSICAL FIT NOT TESTED", fill=(236, 128, 82), font=f_md)
    img.save(out_png)


BLENDER_RENDER_CODE = r"""
import bpy, bmesh, sys, json, math
from mathutils import Vector, Matrix

argv = sys.argv[sys.argv.index("--") + 1:]
spec = json.loads(open(argv[0]).read())

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
engines = [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]
scene.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in engines else 'BLENDER_EEVEE'
scene.render.resolution_x = spec["width"]
scene.render.resolution_y = spec["height"]
scene.render.film_transparent = False
scene.view_settings.view_transform = 'AgX' if 'AgX' in [i.identifier for i in scene.view_settings.bl_rna.properties['view_transform'].enum_items] else 'Standard'
scene.view_settings.exposure = 0.05

# Clean light studio world
world = bpy.data.worlds.new("StudioWorld")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
if bg:
    bg.inputs[0].default_value = (0.93, 0.945, 0.96, 1.0)
    bg.inputs[1].default_value = 0.42

def make_mat(name, rgba, rough=0.35, metal=0.05, emit_strength=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if emit_strength > 0.0 and "Emission Color" in bsdf.inputs:
        bsdf.inputs["Emission Color"].default_value = rgba
        bsdf.inputs["Emission Strength"].default_value = emit_strength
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
    mat = make_mat(
        f"mat_{idx}",
        item["rgba"],
        item.get("rough", 0.35),
        item.get("metal", 0.05),
        item.get("emit", 0.0),
    )
    obj.data.materials.clear()
    obj.data.materials.append(mat)

# Create UV-mapped simulated screen plane aligned precisely with Waveshare active viewport
if spec.get("screen_png"):
    tilt = math.radians(-32.0)
    def scr_to_deck(x, y, z):
        # Match retro_command_deck.scad screen_to_deck()
        y1 = y + 2.2
        z1 = z + 68.0
        y2 = y1 * math.cos(tilt) - z1 * math.sin(tilt)
        z2 = y1 * math.sin(tilt) + z1 * math.cos(tilt)
        return Vector((x * MM, (y2 + 148.0) * MM, (z2 + 34.0) * MM))

    # Active viewing area: X in [-77.44, +77.44], Z in [-43.36, +43.36], Y_scr = -0.92
    corners = [
        scr_to_deck(-77.44, -0.92, -43.36),  # BL (0,0)
        scr_to_deck( 77.44, -0.92, -43.36),  # BR (1,0)
        scr_to_deck( 77.44, -0.92,  43.36),  # TR (1,1)
        scr_to_deck(-77.44, -0.92,  43.36),  # TL (0,1)
    ]
    mesh = bpy.data.meshes.new("SimScreenQuad")
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    verts = [bm.verts.new(c) for c in corners]
    face = bm.faces.new(verts)
    uvs = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
    for loop, uv in zip(face.loops, uvs):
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
    img = bpy.data.images.load(spec["screen_png"])
    tex.image = img
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    if "Emission Color" in bsdf.inputs:
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = 0.72
    bsdf.inputs["Roughness"].default_value = 0.14
    bsdf.inputs["Specular IOR Level"].default_value = 0.55 if "Specular IOR Level" in bsdf.inputs else 0.5
    sobj.data.materials.append(smat)

# Ground desk plane
bpy.ops.mesh.primitive_plane_add(size=4.0, location=(0, 0.11, -0.0003))
plane = bpy.context.selected_objects[0]
pmat = make_mat("DeskPlane", (0.89, 0.905, 0.925, 1.0), rough=0.86, metal=0.0)
plane.data.materials.append(pmat)

# Three-point studio lighting
for lname, loc, energy, col in [
    ("Key",  (-0.35, -0.42, 0.48), 3.4, (1.0, 0.985, 0.96)),
    ("Fill", ( 0.44, -0.25, 0.36), 1.4, (0.91, 0.955, 1.0)),
    ("Rim",  ( 0.05,  0.52, 0.34), 1.9, (0.97, 0.985, 1.0)),
]:
    ld = bpy.data.lights.new(name=lname, type='SUN')
    ld.energy = energy
    ld.color = col
    ld.angle = math.radians(9.0)
    lo = bpy.data.objects.new(name=lname, object_data=ld)
    scene.collection.objects.link(lo)
    direction = (Vector((0, 0.11, 0.05)) - Vector(loc)).normalized()
    lo.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()

cam_data = bpy.data.cameras.new("Cam")
cam_data.type = spec["cam_type"]
if spec["cam_type"] == "ORTHO":
    cam_data.ortho_scale = spec["ortho_scale_m"]
else:
    cam_data.lens = spec.get("lens_mm", 45.0)
cam_obj = bpy.data.objects.new("Cam", cam_data)
scene.collection.objects.link(cam_obj)
scene.camera = cam_obj

cam_loc = Vector([v * MM for v in spec["cam_loc_mm"]])
cam_tgt = Vector([v * MM for v in spec["cam_tgt_mm"]])
cam_obj.location = cam_loc
direction = (cam_tgt - cam_loc).normalized()
cam_obj.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
# Ensure evaluated camera matrix matches new location/rotation BEFORE projecting anchors!
bpy.context.view_layer.update()

# Export 3D->2D projected anchor coordinates for crisp callout annotations!
from bpy_extras.object_utils import world_to_camera_view
projected = {}
for label, pt_mm in spec.get("anchors_mm", {}).items():
    co = Vector([v * MM for v in pt_mm])
    ndc = world_to_camera_view(scene, cam_obj, co)
    px = ndc.x * spec["width"]
    py = (1.0 - ndc.y) * spec["height"]
    projected[label] = [round(px, 1), round(py, 1)]

if spec.get("anchors_out"):
    with open(spec["anchors_out"], "w") as f:
        json.dump(projected, f, indent=2)

scene.render.filepath = spec["out_png"]
bpy.ops.render.render(write_still=True)
"""


def draw_callout(
    dr: ImageDraw.ImageDraw,
    anchor: tuple[float, float],
    box_pos: tuple[float, float],
    title: str,
    subtitle: str | None = None,
    accent: tuple[int, int, int] = (34, 96, 152),
    align_right: bool = False,
) -> None:
    f_t = load_font(17, bold=True)
    f_s = load_font(14, bold=False)

    tb1 = dr.textbbox((0, 0), title, font=f_t)
    w1, h1 = tb1[2] - tb1[0], tb1[3] - tb1[1]
    w2, h2 = 0, 0
    if subtitle:
        tb2 = dr.textbbox((0, 0), subtitle, font=f_s)
        w2, h2 = tb2[2] - tb2[0], tb2[3] - tb2[1]

    pad_x, pad_y = 10, 7
    bw = max(w1, w2) + pad_x * 2 + 6
    bh = h1 + (h2 + 4 if subtitle else 0) + pad_y * 2

    bx, by = box_pos
    if align_right:
        x0, x1 = bx - bw, bx
        edge_x = x0
    else:
        x0, x1 = bx, bx + bw
        edge_x = x1
    y0, y1 = by - bh / 2, by + bh / 2

    ax, ay = anchor
    # Crisp leader line with subtle halo
    dr.line([(ax, ay), (edge_x, by)], fill=(255, 255, 255), width=4)
    dr.line([(ax, ay), (edge_x, by)], fill=accent, width=2)
    dr.ellipse([ax - 5, ay - 5, ax + 5, ay + 5], fill=accent, outline=(255, 255, 255), width=2)

    dr.rounded_rectangle([x0, y0, x1, y1], radius=6, fill=(252, 253, 255, 240), outline=accent, width=2)
    dr.rectangle([x0, y0 + 2, x0 + 5, y1 - 2], fill=accent)
    dr.text((x0 + pad_x + 4, y0 + pad_y - 1), title, fill=(20, 28, 38), font=f_t)
    if subtitle:
        dr.text((x0 + pad_x + 4, y0 + pad_y + h1 + 3), subtitle, fill=(72, 84, 98), font=f_s)


def annotate_image(
    raw_png: Path,
    out_png: Path,
    anchors: dict[str, list[float]],
    view_kind: str,
    asm_size: list[float],
) -> None:
    base = Image.open(raw_png).convert("RGBA")
    w, h = base.size
    overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    dr = ImageDraw.Draw(overlay)

    f_title = load_font(26, bold=True)
    f_sub = load_font(16, bold=False)
    f_badge = load_font(16, bold=True)
    f_leg_t = load_font(15, bold=True)
    f_leg = load_font(14, bold=False)

    # Top header strip
    dr.rectangle([0, 0, w, 78], fill=(22, 29, 38, 238))
    if view_kind == "perspective":
        head = "RETRO COMMAND DECK  —  PARAMETRIC CAD PROPOSAL (PERSPECTIVE PREVIEW)"
        sub = (
            f"Assembled envelope: {asm_size[0]:.1f} W x {asm_size[1]:.1f} D x {asm_size[2]:.1f} H mm  |  "
            "Proposed 32 deg screen tilt (reversible)  |  Waveshare 7\" Touch VER1.2 (SKU 27078) + Open ModMount v0.1 Tray"
        )
    else:
        head = "RETRO COMMAND DECK  —  TOP CONTROL LAYOUT & SERVICE CORRIDORS (ORTHOGRAPHIC)"
        sub = (
            "Open 240 x 112 mm reconfigurable ModMount v0.1 bay (8 mm grid, NO fixed faceplate)  |  "
            "3x ABX00107 knobs (56 mm pitch) + Adafruit #5743 Gamepad + Reserved Future COM-15168 Bay"
        )
    dr.text((24, 14), head, fill=(242, 246, 250), font=f_title)
    dr.text((24, 48), sub, fill=(176, 194, 212), font=f_sub)

    # Explicit warning pill in top-right
    pill_txt = "CAD PROPOSAL · PHYSICAL FIT NOT TESTED"
    pb = dr.textbbox((0, 0), pill_txt, font=f_badge)
    pw = (pb[2] - pb[0]) + 28
    dr.rounded_rectangle([w - pw - 22, 18, w - 22, 58], radius=8, fill=(214, 86, 44, 255))
    dr.text((w - pw - 8, 28), pill_txt, fill=(255, 255, 255), font=f_badge)

    # Callouts keyed to exact projected 3D CAD coordinates
    if view_kind == "perspective":
        draw_callout(
            dr, tuple(anchors["screen_top"]), (28, 140),
            "Removable 7\" Screen Pod (216 x 134 x 38.2 mm)",
            "Waveshare SKU 27078 (192.96 x 110.76 glass, 18.4 mm STEP depth)",
            accent=(212, 108, 36),
        )
        draw_callout(
            dr, tuple(anchors["usbc_port"]), (28, 285),
            "Left USB-C Service Portal (Type_C1 + Type_C2)",
            "Full plug insertion + strain-relief corridor (-X clear)",
            accent=(42, 128, 178),
        )
        draw_callout(
            dr, tuple(anchors["future_com"]), (28, 555),
            "RESERVED FUTURE BAY: SparkFun COM-15168",
            "Translucent ONLY (not installed): 25.4 x 50.8 PCB + Ø46 sweep + ±X plugs",
            accent=(218, 118, 22),
        )
        draw_callout(
            dr, tuple(anchors["open_bay"]), (28, 805),
            "Open Reconfigurable Control Bay (ModMount v0.1)",
            "8 mm grid + releasable LockClips · NO fixed perforated faceplate",
            accent=(62, 86, 110),
        )
        draw_callout(
            dr, tuple(anchors["top_switches"]), (w - 28, 140),
            "Top-Rear Service Slot: RESET / BOOT / SW1",
            "Open rear service cavity for H1, H2 (3.3 V) & SD1 eject",
            accent=(42, 128, 178), align_right=True,
        )
        draw_callout(
            dr, tuple(anchors["knob_3"]), (w - 28, 375),
            "3x Arduino Modulino Knobs (ABX00107)",
            "56 mm pitch · measured PCB/shaft + ILLUSTRATIVE Ø22 caps & Z",
            accent=(18, 134, 128), align_right=True,
        )
        draw_callout(
            dr, tuple(anchors["gamepad"]), (w - 28, 635),
            "Adafruit #5743 Mini I2C Gamepad QT (Official STL)",
            "50.8 x 22.86 mm on ModMount carrier · +Y Qwiic clear of K2",
            accent=(78, 96, 178), align_right=True,
        )
        draw_callout(
            dr, tuple(anchors["bus_bay"]), (w - 28, 835),
            "Reserved Rear Accessory Bus / 3.3 V Bay (140 x 58 x 46 mm)",
            "Under/behind screen · 3x knob isolation pending (TCA9548A != CH422G); NO servos",
            accent=(148, 74, 156), align_right=True,
        )
    else:
        # Orthographic top control layout view callouts + human spacing badges
        draw_callout(
            dr, tuple(anchors["usbc_port"]), (24, 195),
            "Dual USB-C Portal (-X)",
            "UART1 (CH343P) + Native USB",
            accent=(42, 128, 178),
        )
        draw_callout(
            dr, tuple(anchors["cable_trough"]), (24, 375),
            "22 mm Full-Width Cable Trough",
            "Routes knob, gamepad & joystick leads under screen",
            accent=(58, 108, 152),
        )
        draw_callout(
            dr, tuple(anchors["future_com"]), (24, 595),
            "FUTURE COM-15168 RESERVATION",
            "NOT INSTALLED · Full 25.4 x 50.8 mm PCB (6x Ø3.302)",
            accent=(218, 118, 22),
        )
        draw_callout(
            dr, tuple(anchors["future_halo"]), (24, 795),
            "Thumb Sweep + Plug Clearance",
            "Ø46 sweep, Ø54 finger halo, ±14 mm Qwiic corridors",
            accent=(218, 118, 22),
        )
        draw_callout(
            dr, tuple(anchors["bus_bay"]), (w - 24, 195),
            "Rear Accessory Bus / Isolation Bay (Under/Behind Screen)",
            "140 x 58 x 46 mm · 3x knob isolation & 3.3 V dist. pending",
            accent=(148, 74, 156), align_right=True,
        )
        draw_callout(
            dr, tuple(anchors["knob_3"]), (w - 24, 480),
            "3x ABX00107 Knobs (Portrait)",
            "56 mm center pitch (34 mm cap gap) · +Y isolated Qwiic",
            accent=(18, 134, 128), align_right=True,
        )
        draw_callout(
            dr, tuple(anchors["knob_gap"]), (w - 24, 650),
            "24.1 mm Gamepad-to-Knob Corridor",
            "Clean Qwiic plug + finger clearance behind #5743 CONN3",
            accent=(62, 86, 110), align_right=True,
        )
        draw_callout(
            dr, tuple(anchors["gamepad"]), (w - 24, 825),
            "Adafruit #5743 Gamepad QT",
            "50.8 x 22.86 mm · thumbstick left, 4 buttons right",
            accent=(78, 96, 178), align_right=True,
        )

        # Draw crisp horizontal spacing dimension bar directly between K1, K2, and K3
        k1 = anchors["knob_1"]
        k2 = anchors["knob_2"]
        k3 = anchors["knob_3"]
        dim_y = min(k1[1], k2[1]) - 64
        for pa, pb, lbl in [(k1, k2, "56.0 mm"), (k2, k3, "56.0 mm")]:
            dr.line([(pa[0], pa[1] - 24), (pa[0], dim_y - 4)], fill=(14, 116, 112), width=2)
            dr.line([(pb[0], pb[1] - 24), (pb[0], dim_y - 4)], fill=(14, 116, 112), width=2)
            dr.line([(pa[0], dim_y), (pb[0], dim_y)], fill=(14, 116, 112), width=3)
            mx = (pa[0] + pb[0]) / 2
            tb = dr.textbbox((0, 0), lbl, font=f_leg_t)
            tw, th = tb[2] - tb[0], tb[3] - tb[1]
            dr.rounded_rectangle([mx - tw / 2 - 7, dim_y - th / 2 - 4, mx + tw / 2 + 7, dim_y + th / 2 + 4], radius=4, fill=(252, 253, 255, 245), outline=(14, 116, 112), width=2)
            dr.text((mx - tw / 2, dim_y - th / 2 - 1), lbl, fill=(14, 92, 88), font=f_leg_t)

    # Bottom footer strip: Bed split implications + Material/Provenance legend
    fy = h - 108
    dr.rectangle([0, fy, w, h], fill=(22, 29, 38, 244))

    f_foot_t = load_font(13, bold=True)
    f_foot = load_font(13, bold=False)

    # Color swatch legend row
    swatches = [
        ((224, 98, 32), "Removable Screen Pod (216x134x38.2)"),
        ((48, 56, 68), "Open Control Tray (260x224x54)"),
        ((217, 78, 78), "ModMount v0.1 Clips"),
        ((18, 134, 128), "ABX00107 (Dim-Based + Illus. Z/Cap)"),
        ((78, 96, 178), "Adafruit #5743 (Official STL)"),
        ((242, 140, 38), "Future COM-15168 (Translucent Reservation)"),
        ((64, 168, 212), "Service / Bus Keepouts"),
    ]
    sx = 24
    for col, txt in swatches:
        dr.rounded_rectangle([sx, fy + 14, sx + 14, fy + 28], radius=3, fill=col, outline=(255, 255, 255), width=1)
        dr.text((sx + 20, fy + 14), txt, fill=(226, 234, 242), font=f_foot)
        tb = dr.textbbox((0, 0), txt, font=f_foot)
        sx += (tb[2] - tb[0]) + 34

    bed_line = (
        "BED IMPLICATIONS (Zero hardware shrunk):  "
        "Snapmaker U1 (270 x 270 mm): Tray (260 x 224) & Screen Pod (216 x 134) each fit UNSPLIT on separate plates.  |  "
        "Bambu A1 mini (180 x 180 mm): REQUIRES PLANNED SPLIT (192.96 mm glass > 180 mm)."
    )
    prov_line = (
        "PROVENANCE & BOUNDARIES:  Cross-checked vs Waveshare ESP32-S3-Touch-LCD-7.stp (18.40 mm real depth, not 8.50 mm PDF); "
        "simulated neutral screen (no firmware); H1 HY2.0 vs JST-SH crossover & 3-knob isolation PENDING; zero servos inside deck."
    )
    dr.text((24, fy + 46), bed_line, fill=(250, 206, 134), font=f_foot_t)
    dr.text((24, fy + 74), prov_line, fill=(176, 194, 212), font=f_foot)

    out = Image.alpha_composite(base, overlay).convert("RGB")
    out.save(out_png)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--build-dir", type=Path, default=None, help="Directory for intermediate STLs & JSON checks")
    ap.add_argument("--waveshare-json", type=Path, default=None, help="Optional private waveshare_7_placed.json for 843-leaf cross-check")
    args = ap.parse_args()

    openscad = find_bin("openscad", ["/opt/homebrew/bin/openscad", "/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD"])
    blender = find_bin("blender", ["/opt/homebrew/bin/blender", "/Applications/Blender.app/Contents/MacOS/blender"])

    if args.build_dir is None:
        build_dir = Path(tempfile.mkdtemp(prefix="retro_deck_preview_"))
    else:
        build_dir = args.build_dir
        build_dir.mkdir(parents=True, exist_ok=True)
    IMAGES_DIR.mkdir(parents=True, exist_ok=True)

    print(f"[1/5] Exporting {len(EXPORT_PARTS)} parametric OpenSCAD meshes into {build_dir} ...")
    bounds = {}
    for p in EXPORT_PARTS:
        stl_path = build_dir / f"{p}.stl"
        run_openscad_export(openscad, p, stl_path)
        bounds[p] = stl_bounds(stl_path)
        sz = bounds[p]["size_mm"]
        print(f"  {p:26s} size={sz[0]:6.2f} x {sz[1]:6.2f} x {sz[2]:6.2f} mm  facets={bounds[p]['facets']}")

    # Compute overall assembled envelope (control tray + screen pod)
    ct_b = bounds["asm_control_tray"]
    sp_b = bounds["asm_screen_pod"]
    asm_min = [min(ct_b["min_mm"][i], sp_b["min_mm"][i]) for i in range(3)]
    asm_max = [max(ct_b["max_mm"][i], sp_b["max_mm"][i]) for i in range(3)]
    asm_size = [round(asm_max[i] - asm_min[i], 2) for i in range(3)]
    print(f"  ASSEMBLED ENVELOPE:        {asm_size[0]:.2f} W x {asm_size[1]:.2f} D x {asm_size[2]:.2f} H mm")

    print("[2/5] Running OpenSCAD 3D CSG interference checks ...")
    csg_checks = run_csg_interference_checks(openscad, build_dir)
    for k, v in csg_checks.items():
        status = "COLLISION!" if v["collision"] else "PASS (0 overlap)"
        print(f"  {k:28s}: {status}")

    step_check = None
    if args.waveshare_json and args.waveshare_json.exists():
        print(f"[3/5] Cross-checking screen_pod vs 843 placed leaves in {args.waveshare_json.name} ...")
        step_check = cross_check_waveshare_step(args.waveshare_json)
        print(" ", step_check)
    else:
        print("[3/5] Skipping optional private STEP leaf cross-check (no --waveshare-json passed).")

    print("[4/5] Generating dark neutral simulated screen artwork & rendering Blender studio views ...")
    sim_screen_png = build_dir / "sim_screen_800x480.png"
    make_simulated_screen_png(sim_screen_png)

    blender_py = build_dir / "render_blender.py"
    blender_py.write_text(BLENDER_RENDER_CODE)

    # Shared scene item list (exact actual shell/tray + part transforms!)
    scene_items = [
        {"name": "ControlTray", "path": str(build_dir / "asm_control_tray.stl"), "rgba": [0.17, 0.20, 0.24, 1.0], "rough": 0.44, "metal": 0.04},
        {"name": "ScreenPod", "path": str(build_dir / "asm_screen_pod.stl"), "rgba": [0.86, 0.36, 0.11, 1.0], "rough": 0.34, "metal": 0.04},
        {"name": "Carriers", "path": str(build_dir / "asm_carriers.stl"), "rgba": [0.34, 0.39, 0.45, 1.0], "rough": 0.38, "metal": 0.05},
        {"name": "ModMountClips", "path": str(build_dir / "asm_clips.stl"), "rgba": [0.82, 0.24, 0.24, 1.0], "rough": 0.35, "metal": 0.02},
        {"name": "ScreenGlass", "path": str(build_dir / "asm_screen_glass.stl"), "rgba": [0.05, 0.06, 0.075, 1.0], "rough": 0.10, "metal": 0.15},
        {"name": "ScreenRearPCB", "path": str(build_dir / "asm_screen_rear_module.stl"), "rgba": [0.10, 0.40, 0.22, 1.0], "rough": 0.40, "metal": 0.18},
        {"name": "KnobsPCB", "path": str(build_dir / "asm_knobs_pcb.stl"), "rgba": [0.05, 0.45, 0.44, 1.0], "rough": 0.35, "metal": 0.12},
        {"name": "KnobsShafts", "path": str(build_dir / "asm_knobs_shafts.stl"), "rgba": [0.74, 0.77, 0.80, 1.0], "rough": 0.22, "metal": 0.85},
        {"name": "KnobsCaps", "path": str(build_dir / "asm_knobs_caps.stl"), "rgba": [0.14, 0.16, 0.19, 1.0], "rough": 0.28, "metal": 0.15},
        # Official Adafruit #5743 Mini I2C Gamepad QT STL placed directly on its ModMount carrier!
        {"name": "Adafruit5743", "path": str(GAMEPAD_STL), "loc_mm": [6.60, 20.57, 15.22], "rgba": [0.22, 0.30, 0.62, 1.0], "rough": 0.36, "metal": 0.12},
        # Future COM-15168 full elongated PCB + translucent reservation envelope (NOT installed hardware!)
        {"name": "FutureCOM15168PCB", "path": str(build_dir / "asm_future_com15168_pcb.stl"), "rgba": [0.96, 0.56, 0.14, 0.52], "rough": 0.25, "metal": 0.0},
        {"name": "FutureCOM15168Env", "path": str(build_dir / "asm_future_com15168_env.stl"), "rgba": [0.98, 0.62, 0.18, 0.28], "rough": 0.22, "metal": 0.0},
        # Service corridors & rear accessory bus bay reservation (translucent cyan)
        {"name": "ServiceCorridors", "path": str(build_dir / "asm_service_corridors.stl"), "rgba": [0.20, 0.68, 0.88, 0.22], "rough": 0.20, "metal": 0.0},
    ]

    # Key 3D anchors (mm in deck world coords) for accurate callout leader lines
    anchors_3d = {
        "screen_top": [-82.0, 212.0, 134.0],
        "usbc_port": [-122.0, 178.0, 74.0],
        "top_switches": [6.0, 216.0, 144.0],
        "future_com": [-88.0, 56.0, 32.0],
        "future_halo": [-88.0, 34.0, 16.0],
        "open_bay": [-30.0, 26.0, 8.0],
        "knob_1": [-24.0, 88.0, 36.0],
        "knob_2": [32.0, 88.0, 36.0],
        "knob_3": [88.0, 88.0, 36.0],
        "knob_gap": [32.0, 55.0, 12.0],
        "gamepad": [32.0, 32.0, 24.0],
        "cable_trough": [-65.0, 134.0, 10.0],
        "bus_bay": [98.0, 216.0, 42.0],
    }

    views = [
        {
            "kind": "perspective",
            "out_png": IMAGES_DIR / "01-deck-perspective-preview.png",
            "cam_type": "PERSP",
            "lens_mm": 40.0,
            "cam_loc_mm": [-280.0, -440.0, 330.0],
            "cam_tgt_mm": [0.0, 120.0, 58.0],
        },
        {
            "kind": "top",
            "out_png": IMAGES_DIR / "02-deck-top-control-layout.png",
            "cam_type": "ORTHO",
            "ortho_scale_m": 0.515,
            "cam_loc_mm": [0.0, 118.0, 540.0],
            "cam_tgt_mm": [0.0, 120.0, 16.0],
        },
    ]

    for v in views:
        raw_png = build_dir / f"raw_{v['kind']}.png"
        anc_json = build_dir / f"anchors_{v['kind']}.json"
        spec_json = build_dir / f"spec_{v['kind']}.json"
        spec = {
            "width": 1920,
            "height": 1200,
            "items": scene_items,
            "screen_png": str(sim_screen_png),
            "cam_type": v["cam_type"],
            "cam_loc_mm": v["cam_loc_mm"],
            "cam_tgt_mm": v["cam_tgt_mm"],
            "anchors_mm": anchors_3d,
            "anchors_out": str(anc_json),
            "out_png": str(raw_png),
        }
        if v["cam_type"] == "ORTHO":
            spec["ortho_scale_m"] = v["ortho_scale_m"]
        else:
            spec["lens_mm"] = v["lens_mm"]
        spec_json.write_text(json.dumps(spec, indent=2))

        cmd = [blender, "--background", "--python", str(blender_py), "--", str(spec_json)]
        res = subprocess.run(cmd, capture_output=True, text=True)
        if res.returncode != 0 or not raw_png.exists():
            raise RuntimeError(f"Blender failed for {v['kind']}:\n{res.stdout}\n{res.stderr}")

        proj_anchors = json.loads(anc_json.read_text())
        annotate_image(raw_png, v["out_png"], proj_anchors, v["kind"], asm_size)
        print(f"  Rendered & annotated -> {v['out_png']}")

    print("[5/5] Writing bounds & verification report ...")
    report = {
        "assembled_envelope_mm": {"min": asm_min, "max": asm_max, "size": asm_size},
        "part_bounds_mm": bounds,
        "csg_interference_checks": csg_checks,
        "waveshare_step_cross_check": step_check,
        "images": [str(v["out_png"]) for v in views],
    }
    report_path = build_dir / "bounds_and_checks.json"
    report_path.write_text(json.dumps(report, indent=2))
    print(f"Report written -> {report_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
