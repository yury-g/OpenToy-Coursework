#!/usr/bin/env python3
"""Render standalone Blender 5.1.1 + Pillow annotated preview PNGs for ModMount v0.2 (R2)."""

from __future__ import annotations

import json
import shutil
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

REV_DIR = Path(__file__).resolve().parent.parent
MOD_DIR = REV_DIR.parent.parent
WORK_ROOT = MOD_DIR.parents[2]
IMAGES_V02 = REV_DIR / "images"
PRINT_V02 = REV_DIR / "print"
SIM_V02 = REV_DIR / "cad" / "sim"
SCAD_V02 = REV_DIR / "cad" / "modmount_v02.scad"

DITHERCAM_CAD = WORK_ROOT / "projects" / "3d-printed-designs" / "ditherCam" / "cad"
RETRO_STEP = (
    WORK_ROOT
    / "projects"
    / "3d-printed-designs"
    / "retro-mini"
    / "reference"
    / "cad"
    / "Retro-Mini-Original-Unibody-Rounded.step"
)

BLENDER_SCRIPT = r"""
import bpy, sys, json, math
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
spec = json.loads(open(argv[0]).read())

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
engines = [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]
scene.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in engines else 'BLENDER_EEVEE'
scene.render.resolution_x = spec.get("width", 1600)
scene.render.resolution_y = spec.get("height", 960)
scene.render.film_transparent = False

world = bpy.data.worlds.new("StudioWorld")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
if bg:
    bg.inputs[0].default_value = (0.90, 0.92, 0.945, 1.0)
    bg.inputs[1].default_value = 0.45

def make_mat(name, rgba, rough=0.32, metal=0.06):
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
    kind = item.get("kind", "stl")
    if kind == "stl":
        bpy.ops.wm.stl_import(filepath=item["path"], global_scale=MM)
        obj = bpy.context.selected_objects[0]
    elif kind == "box":
        lo = item["min_mm"]
        hi = item["max_mm"]
        cx = (lo[0] + hi[0]) * 0.5 * MM
        cy = (lo[1] + hi[1]) * 0.5 * MM
        cz = (lo[2] + hi[2]) * 0.5 * MM
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=(cx, cy, cz))
        obj = bpy.context.selected_objects[0]
        obj.scale = ((hi[0] - lo[0]) * MM, (hi[1] - lo[1]) * MM, (hi[2] - lo[2]) * MM)
    obj.name = f"item_{idx}"
    rx, ry, rz = item.get("rot_deg", [0.0, 0.0, 0.0])
    obj.rotation_euler = (math.radians(rx), math.radians(ry), math.radians(rz))
    tx, ty, tz = item.get("loc_mm", [0.0, 0.0, 0.0])
    if kind == "stl":
        obj.location = (tx * MM, ty * MM, tz * MM)
    mat = make_mat(f"mat_{idx}", item["rgba"], item.get("rough", 0.32), item.get("metal", 0.06))
    obj.data.materials.append(mat)

# Ground plane
bpy.ops.mesh.primitive_plane_add(size=3.0, location=(0, 0, spec.get("ground_z_mm", 0.0) * MM - 0.0002))
plane = bpy.context.selected_objects[0]
pmat = make_mat("ground", (0.87, 0.895, 0.92, 1.0), rough=0.88, metal=0.0)
plane.data.materials.append(pmat)

# Grazing studio lights for crisp relief shadows on R2 embossed/debossed block strokes
for lname, loc, energy, col in [
    ("Key", (0.42, -0.30, 0.28), 3.8, (1.0, 0.985, 0.96)),
    ("Fill", (-0.36, -0.22, 0.32), 1.35, (0.90, 0.95, 1.0)),
    ("Rim", (-0.08, 0.40, 0.26), 2.1, (0.97, 0.98, 1.0)),
]:
    ld = bpy.data.lights.new(name=lname, type='SUN')
    ld.energy = energy
    ld.color = col
    ld.angle = math.radians(7.0)
    lo = bpy.data.objects.new(name=lname, object_data=ld)
    scene.collection.objects.link(lo)
    direction = (Vector((0, 0, 0)) - Vector(loc)).normalized()
    lo.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()

cam_data = bpy.data.cameras.new("Cam")
cam_data.type = 'ORTHO'
cam_data.ortho_scale = spec["ortho_scale_m"]
cam_obj = bpy.data.objects.new("Cam", cam_data)
scene.collection.objects.link(cam_obj)
cpos = Vector([x * MM for x in spec["cam_pos_mm"]])
ctgt = Vector([x * MM for x in spec["cam_target_mm"]])
cam_obj.location = cpos
cam_obj.rotation_euler = (ctgt - cpos).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam_obj

scene.render.filepath = spec["out_png"]
bpy.ops.render.render(write_still=True)
"""


def find_freecadcmd() -> str:
    env_fc = shutil.which("freecadcmd")
    if env_fc:
        return env_fc
    mac_fc = Path("/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd")
    if mac_fc.exists():
        return str(mac_fc)
    raise FileNotFoundError("freecadcmd not found")


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    candidates = (
        [
            "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
        ]
        if bold
        else [
            "/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
        ]
    )
    for c in candidates:
        if Path(c).exists():
            try:
                return ImageFont.truetype(c, size)
            except Exception:
                pass
    return ImageFont.load_default()


def draw_header_and_badges(
    img: Image.Image,
    title: str,
    subtitle: str,
    badge_text: str,
    callouts: list[tuple[int, int, int, int, str, tuple[int, int, int]]],
) -> None:
    draw = ImageDraw.Draw(img, "RGBA")
    w, h = img.size

    draw.rectangle([0, 0, w, 90], fill=(20, 28, 40, 244))
    f_title = load_font(29, bold=True)
    f_sub = load_font(18, bold=False)
    f_badge = load_font(17, bold=True)
    f_call = load_font(18, bold=True)

    draw.text((26, 15), title, fill=(248, 251, 255, 255), font=f_title)
    draw.text((26, 54), subtitle, fill=(186, 204, 224, 255), font=f_sub)

    bbox = draw.textbbox((0, 0), badge_text, font=f_badge)
    bw = bbox[2] - bbox[0] + 28
    draw.rounded_rectangle([w - bw - 22, 20, w - 22, 66], radius=8, fill=(198, 92, 24, 255))
    draw.text((w - bw - 8, 32), badge_text, fill=(255, 255, 255, 255), font=f_badge)

    for lx, ly, tx, ty, label, color in callouts:
        draw.line([(lx, ly), (tx, ty)], fill=(*color, 235), width=3)
        draw.ellipse([tx - 5, ty - 5, tx + 5, ty + 5], fill=(*color, 255))
        tb = draw.textbbox((0, 0), label, font=f_call)
        tw, th = tb[2] - tb[0], tb[3] - tb[1]
        bx0, by0 = lx - 10, ly - th // 2 - 8
        bx1, by1 = lx + tw + 12, ly + th // 2 + 9
        draw.rounded_rectangle(
            [bx0, by0, bx1, by1], radius=7, fill=(255, 255, 255, 242), outline=(*color, 255), width=2
        )
        draw.text((lx, ly - th // 2), label, fill=(18, 26, 36, 255), font=f_call)

    draw.rectangle([0, h - 34, w, h], fill=(228, 234, 242, 248))
    draw.text(
        (24, h - 26),
        "Blender 5.1.1 CAD simulation of ModMount v0.2 (R2) print STLs · Not print/hardware photography · Physical PLA fit & legibility pending",
        fill=(56, 68, 84, 255),
        font=load_font(16, bold=False),
    )


def run_blender(spec: dict, script_path: Path, spec_path: Path) -> None:
    spec_path.write_text(json.dumps(spec, indent=2))
    res = subprocess.run(
        ["blender", "--background", "--python", str(script_path), "--", str(spec_path)],
        capture_output=True,
        text=True,
    )
    if res.returncode != 0 or not Path(spec["out_png"]).exists():
        raise RuntimeError(f"Blender failed: {res.stderr[-800:]}\n{res.stdout[-800:]}")


def main() -> None:
    IMAGES_V02.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        bscript = tmp / "render_scene.py"
        bscript.write_text(BLENDER_SCRIPT)

        for p_name, out_f, extra in [
            ("ref_pcb_haptic_rob17590", "ref_hap_dc.stl", ["-D", "include_fwd_plug=false"]),
            ("section_retromini_staggered", "rm_case.stl", ["-D", 'pose="case"']),
            ("section_dithercam_rear_sole", "dc_use.stl", ["-D", 'pose="dithercam_use"']),
        ]:
            subprocess.run(
                [
                    "openscad",
                    "--backend=Manifold",
                    "--export-format",
                    "binstl",
                    "-o",
                    str(tmp / out_f),
                    "-D",
                    f'part="{p_name}"',
                    *extra,
                    str(SCAD_V02),
                ],
                check=True,
                capture_output=True,
            )

        fc_bin = find_freecadcmd()
        s07_stl = tmp / "s07.stl"
        fc_py = tmp / "tess07.py"
        fc_py.write_text(
            f"import Part, MeshPart\n"
            f"s = Part.read({str(RETRO_STEP)!r})\n"
            f"MeshPart.meshFromShape(Shape=s, LinearDeflection=0.08, AngularDeflection=0.25).write({str(s07_stl)!r})\n"
        )
        subprocess.run([fc_bin, str(fc_py)], check=True, capture_output=True)

        TEAL = [0.14, 0.45, 0.54, 1.0]
        SLATE = [0.25, 0.33, 0.43, 1.0]
        ORANGE = [0.90, 0.42, 0.12, 1.0]
        BLUE_FOOT = [0.20, 0.48, 0.78, 1.0]
        GREEN_PCB = [0.12, 0.48, 0.28, 1.0]
        RED_PCB = [0.68, 0.16, 0.18, 1.0]
        GOLD_BLANK = [0.86, 0.66, 0.16, 1.0]
        DUPLO_GRAY = [0.54, 0.58, 0.63, 1.0]

        # 1. Stage 1 First-Print R2 Coupons & DUPLO Comparator (180x180 + 270x270 compatible)
        png1 = IMAGES_V02 / "01-first-print-coupons-v02.png"
        run_blender(
            {
                "width": 1600,
                "height": 960,
                "ground_z_mm": 0.0,
                "ortho_scale_m": 0.185,
                "cam_pos_mm": [18.0, -148.0, 128.0],
                "cam_target_mm": [8.0, 2.0, 4.0],
                "out_png": str(png1),
                "items": [
                    {"path": str(PRINT_V02 / "coupon_substrate_3x3.stl"), "loc_mm": [-54, 20, 0], "rgba": TEAL},
                    {"path": str(PRINT_V02 / "coupon_foot_T1_tight.stl"), "loc_mm": [-14, 22, 0], "rgba": BLUE_FOOT},
                    {"path": str(PRINT_V02 / "coupon_foot_T2_nominal.stl"), "loc_mm": [20, 22, 0], "rgba": BLUE_FOOT},
                    {"path": str(PRINT_V02 / "coupon_foot_T3_loose.stl"), "loc_mm": [54, 22, 0], "rgba": BLUE_FOOT},
                    {"path": str(PRINT_V02 / "modmount_clip.stl"), "loc_mm": [-52, -20, 0], "rgba": ORANGE},
                    {"path": str(PRINT_V02 / "modmount_clip.stl"), "loc_mm": [-16, -20, 0], "rgba": ORANGE},
                    {"path": str(PRINT_V02 / "duplo_comparator_base_2x2.stl"), "loc_mm": [28, -20, 0], "rgba": DUPLO_GRAY},
                    {"path": str(PRINT_V02 / "duplo_comparator_plate_2x2.stl"), "loc_mm": [68, -20, 0], "rgba": DUPLO_GRAY},
                ],
            },
            bscript,
            tmp / "s1.json",
        )
        im1 = Image.open(png1)
        draw_header_and_badges(
            im1,
            "Stage 1 (v0.2 · R2) — Identified Tolerance Coupons & 16 mm Comparator",
            "first-print-coupons-v02.3mf fits A1 mini (180x180) & Snapmaker U1 (270x270) · 0.4 mm nozzle · 0.20 mm PLA · Supports OFF",
            "U1 + A1M SLICED · PRINT FIT PENDING",
            [
                (45, 138, 330, 395, "SUB R2 Common 3x3 Substrate (N ▲ key)", (28, 102, 122)),
                (535, 138, 820, 315, "FT1 R2 (0.12) · FT2 R2 (0.20 default) · FT3 R2 (0.28)", (42, 104, 176)),
                (45, 835, 360, 625, "CLP R2 LockClip (+0.40 mm spine ID; specimen #1..#3 in UI)", (206, 88, 24)),
                (855, 835, 1065, 625, "DB2 R2 ID underneath · DP2 R2 top (16 mm comparator)", (96, 104, 116)),
            ],
        )
        im1.save(png1)

        # 2. Candidate R2 Carriers — Clear 3/4 Isometric Exploded & Seated View (Zero Clipping)
        png2 = IMAGES_V02 / "02-carriers-exploded-and-seated-v02.png"
        run_blender(
            {
                "width": 1600,
                "height": 960,
                "ground_z_mm": 0.0,
                "ortho_scale_m": 0.205,
                "cam_pos_mm": [52.0, -165.0, 125.0],
                "cam_target_mm": [2.0, 4.0, 14.0],
                "out_png": str(png2),
                "items": [
                    {"path": str(PRINT_V02 / "coupon_substrate_3x3.stl"), "loc_mm": [-54, 0, 0], "rgba": TEAL},
                    {"path": str(PRINT_V02 / "carrier_imu_4503.stl"), "loc_mm": [-54, 0, 11], "rgba": SLATE},
                    {"path": str(PRINT_V02 / "modmount_clip.stl"), "loc_mm": [-54, 24, 13.45], "rgba": ORANGE},
                    {"path": str(SIM_V02 / "sim_ref_pcb_imu_4503.stl"), "loc_mm": [-54, 0, 25], "rgba": GREEN_PCB},
                    {"path": str(PRINT_V02 / "coupon_substrate_3x3.stl"), "loc_mm": [0, 0, 0], "rgba": TEAL},
                    {"path": str(PRINT_V02 / "carrier_pressure_blank_open.stl"), "loc_mm": [0, 0, 2.2], "rgba": GOLD_BLANK},
                    {"path": str(PRINT_V02 / "modmount_clip.stl"), "loc_mm": [0, 0, 4.65], "rgba": ORANGE},
                    {"path": str(PRINT_V02 / "coupon_substrate_3x3.stl"), "loc_mm": [54, 0, 0], "rgba": TEAL},
                    {"path": str(PRINT_V02 / "carrier_haptic_rob17590.stl"), "loc_mm": [54, 0, 11], "rgba": SLATE},
                    {"path": str(PRINT_V02 / "modmount_clip.stl"), "loc_mm": [54, 24, 13.45], "rgba": ORANGE},
                    {"path": str(SIM_V02 / "sim_ref_pcb_haptic_rob17590.stl"), "loc_mm": [54, 0, 25], "rgba": RED_PCB},
                ],
            },
            bscript,
            tmp / "s2.json",
        )
        im2 = Image.open(png2)
        draw_header_and_badges(
            im2,
            "Stage 3 (v0.2 · R2) — Identified Candidate Carriers & Open Blank",
            "Suite 0.2.9 detected 0x6A IMU, 0x77 BMP390 (ID 0x60), 0x4A DA7280 (ID 0xBA); physical breakout outlines/holes still gated",
            "CANDIDATE SKUs · DRY FIT GATED",
            [
                (38, 136, 365, 315, "IMU R2 (#4503 candidate: +X lip + 2x M2x4mm)", (30, 118, 68)),
                (38, 835, 502, 348, "CLP R2 slides in from +Y; 2.6 mm PTH gap", (206, 88, 24)),
                (555, 835, 780, 585, "BLK R2 (BMP390 chip / unknown breakout SKU; 0 pins)", (176, 128, 20)),
                (915, 136, 1205, 315, "HAP R2 (ROB-17590 + LRA: 3x M2.5, 0 can contact)", (168, 42, 46)),
            ],
        )
        im2.save(png2)

        # 3. Retro Mini Staggered Section (RMS R2) & Full Two-Leg Removal to Y=150 mm (Wide Unclipped Frame)
        png3 = IMAGES_V02 / "03-retromini-staggered-and-removal-v02.png"
        run_blender(
            {
                "width": 1600,
                "height": 960,
                "ground_z_mm": 0.0,
                "ortho_scale_m": 0.235,
                "cam_pos_mm": [132.0, 222.0, 136.0],
                "cam_target_mm": [0.0, 102.0, 42.0],
                "out_png": str(png3),
                "items": [
                    {"path": str(s07_stl), "loc_mm": [0, 0, 0], "rgba": [0.68, 0.73, 0.79, 0.24]},
                    {"path": str(tmp / "rm_case.stl"), "loc_mm": [0, 0, 0.02], "rgba": TEAL},
                    {"path": str(PRINT_V02 / "carrier_imu_4503.stl"), "loc_mm": [-24, 112, 6.4], "rgba": SLATE},
                    {"path": str(SIM_V02 / "sim_ref_pcb_imu_4503.stl"), "loc_mm": [-24, 112, 6.4], "rgba": GREEN_PCB},
                    {"path": str(PRINT_V02 / "modmount_clip.stl"), "loc_mm": [-24, 112, 8.85], "rgba": ORANGE},
                    {"path": str(PRINT_V02 / "carrier_haptic_rob17590.stl"), "loc_mm": [24, 112, 6.4], "rgba": SLATE},
                    {"path": str(SIM_V02 / "sim_ref_pcb_haptic_rob17590.stl"), "loc_mm": [24, 112, 6.4], "rgba": RED_PCB},
                    {"path": str(PRINT_V02 / "modmount_clip.stl"), "loc_mm": [24, 112, 8.85], "rgba": ORANGE},
                    {"path": str(PRINT_V02 / "carrier_pressure_blank_open.stl"), "loc_mm": [0, 80, 6.4], "rgba": GOLD_BLANK},
                    # Verified Two-Leg Route: dz=16 mm (Z=22.40, top 30.20 < 32.01 crossbar) -> +Y=150 mm full rear exit!
                    {"path": str(PRINT_V02 / "carrier_pressure_blank_open.stl"), "loc_mm": [0, 80, 22.4], "rgba": [0.20, 0.62, 0.92, 0.48]},
                    {"path": str(SIM_V02 / "sim_modmount_clip_full_pinch_1p40mm.stl"), "loc_mm": [0, 80, 24.85], "rgba": [0.96, 0.52, 0.14, 0.62]},
                    {"path": str(PRINT_V02 / "carrier_pressure_blank_open.stl"), "loc_mm": [0, 150, 22.4], "rgba": [0.20, 0.62, 0.92, 0.50]},
                    {"path": str(SIM_V02 / "sim_modmount_clip_full_pinch_1p40mm.stl"), "loc_mm": [0, 150, 24.85], "rgba": [0.96, 0.52, 0.14, 0.62]},
                    # Forward crossbar ceiling Z=32.01 mm + 18650 + MicroSD keepouts
                    {"kind": "box", "min_mm": [-45.0, 60.8, 32.01], "max_mm": [45.0, 89.1, 35.0], "rgba": [0.95, 0.62, 0.12, 0.25]},
                    {"kind": "box", "min_mm": [-43.5, 76.26, 42.42], "max_mm": [43.5, 99.98, 68.29], "rgba": [0.90, 0.35, 0.35, 0.18]},
                    {"kind": "box", "min_mm": [30.2, 94.21, 82.11], "max_mm": [68.0, 109.08, 101.66], "rgba": [0.55, 0.30, 0.85, 0.26]},
                ],
            },
            bscript,
            tmp / "s3.json",
        )
        im3 = Image.open(png3)
        draw_header_and_badges(
            im3,
            "Stage 2A (v0.2 · R2) — Retro Mini RMS R2 Section & Two-Leg Removal",
            "Pinch 1.40 mm/side -> Lift dz=16 mm (BLK R2 top 30.20 < 32.01 mm crossbar) -> Slide +Y to Y_case=150 mm",
            "ATTACHMENT UNQUALIFIED (0 HOLES)",
            [
                (45, 136, 525, 250, "RLCD MicroSD Corridor (Z=82..102 mm, >45 mm clear)", (115, 62, 178)),
                (45, 222, 650, 425, "Z=32.01 mm Crossbar & Z>=42.4 mm 18650 Keepout", (185, 95, 22)),
                (45, 835, 685, 675, "RMS R2 Loose Tray: Slot R HAP R2 & Slot L IMU R2", (42, 58, 76)),
                (835, 835, 1035, 660, "Two-Leg Exit: dz=16 mm -> +Y=150 mm (dz=18 hits!)", (35, 118, 185)),
            ],
        )
        im3.save(png3)

        # 4. ditherCam Vertical-Print Rear-Sole Section (DCS R2) — Unclipped Full Pod + Both Coupon Sides
        png4 = IMAGES_V02 / "04-dithercam-vertical-sole-and-keepouts-v02.png"
        run_blender(
            {
                "width": 1600,
                "height": 960,
                "ground_z_mm": 0.0,
                "ortho_scale_m": 0.312,
                "cam_pos_mm": [165.0, 195.0, 128.0],
                "cam_target_mm": [-8.0, 22.0, 58.0],
                "out_png": str(png4),
                "items": [
                    # Show vertical-print coupon from BOTH interior bay side AND exterior DCS R2 ID side!
                    {"path": str(PRINT_V02 / "section_dithercam_rear_sole.stl"), "rot_deg": [0, 0, 180], "loc_mm": [-82, 22, 0], "rgba": TEAL},
                    {"path": str(PRINT_V02 / "section_dithercam_rear_sole.stl"), "rot_deg": [0, 0, 0], "loc_mm": [-124, 38, 0], "rgba": TEAL},
                    # Full ditherCam in Tabletop Use Pose + seated HAP R2 on Right Rear Sole
                    {"path": str(DITHERCAM_CAD / "body.stl"), "rot_deg": [-90, 0, 0], "loc_mm": [28, 0, 104.5], "rgba": [0.22, 0.36, 0.44, 0.30]},
                    {"path": str(DITHERCAM_CAD / "pod.stl"), "rot_deg": [-90, 0, 0], "loc_mm": [28, 0, 104.5], "rgba": [0.88, 0.48, 0.18, 0.44]},
                    {"path": str(DITHERCAM_CAD / "hw_rlcd.stl"), "rot_deg": [-90, 0, 0], "loc_mm": [28, 0, 104.5], "rgba": [0.16, 0.55, 0.34, 0.44]},
                    {"path": str(tmp / "dc_use.stl"), "loc_mm": [28, 0, 0], "rgba": TEAL},
                    {"path": str(PRINT_V02 / "carrier_haptic_rob17590.stl"), "loc_mm": [28 + 33.0, 45.5, 2.4], "rgba": SLATE},
                    {"path": str(tmp / "ref_hap_dc.stl"), "loc_mm": [28 + 33.0, 45.5, 2.4], "rgba": RED_PCB},
                    {"path": str(PRINT_V02 / "modmount_clip.stl"), "loc_mm": [28 + 33.0, 45.5, 4.85], "rgba": ORANGE},
                ],
            },
            bscript,
            tmp / "s4.json",
        )
        im4 = Image.open(png4)
        draw_header_and_badges(
            im4,
            "Stage 2B (v0.2 · R2) — ditherCam Vertical-Print DCS R2 Sole & Keepouts",
            "Vertical print (Z_print up, Supports OFF) · -0.40 mm debossed DCS R2 exterior ID (2.0 mm residual wall, 0 mm growth)",
            "PROPOSAL ON FULL CASE · COUPON FIRST",
            [
                (735, 136, 565, 255, "Camera Pod (XIAO Side): Sense SD (-X) & Exp Base J3 (+X)", (205, 102, 32)),
                (735, 222, 435, 485, "Body RLCD SD1 (+X portal Z_use=30.5..72 mm, >13 mm clear)", (36, 125, 78)),
                (38, 835, 615, 768, "Seated HAP R2 at (33,45.5,2.4): Rear +Y Qwiic Only w/ 18650", (168, 42, 46)),
                (895, 835, 1225, 650, "DCS R2 Vertical Print Pose (Bay Face + Exterior ID Face)", (28, 102, 122)),
            ],
        )
        im4.save(png4)

    print("ALL 4 v0.2 R2 ANNOTATED PREVIEWS RENDERED ->", [p.name for p in sorted(IMAGES_V02.glob("*.png"))])


if __name__ == "__main__":
    main()
