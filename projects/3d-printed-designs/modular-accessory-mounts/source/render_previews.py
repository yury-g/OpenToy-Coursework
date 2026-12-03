#!/usr/bin/env python3
"""Render standalone Blender 5.1.1 + Pillow annotated preview PNGs for ModMount v0.1."""

from __future__ import annotations

import json
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

MOD_DIR = Path(__file__).resolve().parent.parent
WORK_ROOT = MOD_DIR.parents[2]
IMAGES_DIR = MOD_DIR / "images"
PRINT_DIR = MOD_DIR / "print"
SCAD_PATH = MOD_DIR / "cad" / "modmount.scad"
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
scene.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE'
scene.render.resolution_x = spec.get("width", 1600)
scene.render.resolution_y = spec.get("height", 1000)
scene.render.film_transparent = False

world = bpy.data.worlds.new("StudioWorld")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
if bg:
    bg.inputs[0].default_value = (0.92, 0.935, 0.952, 1.0)
    bg.inputs[1].default_value = 0.65

def make_mat(name, rgba, rough=0.38, metal=0.05):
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
    bpy.ops.object.shade_auto_smooth() if hasattr(bpy.ops.object, "shade_auto_smooth") else None
    mat = make_mat(f"mat_{idx}", item["rgba"], item.get("rough", 0.36), item.get("metal", 0.05))
    obj.data.materials.append(mat)

# Ground shadow catcher plane
bpy.ops.mesh.primitive_plane_add(size=2.0, location=(0, 0, spec.get("ground_z_mm", 0.0) * MM - 0.0002))
plane = bpy.context.selected_objects[0]
pmat = make_mat("ground", (0.89, 0.91, 0.93, 1.0), rough=0.85, metal=0.0)
plane.data.materials.append(pmat)

# Three-point studio lighting
for lname, loc, energy, col in [
    ("Key", (0.28, -0.32, 0.42), 3.2, (1.0, 0.99, 0.97)),
    ("Fill", (-0.34, -0.18, 0.28), 1.6, (0.92, 0.96, 1.0)),
    ("Rim", (0.05, 0.36, 0.34), 2.0, (0.98, 0.98, 1.0)),
]:
    ld = bpy.data.lights.new(name=lname, type='SUN')
    ld.energy = energy
    ld.color = col
    ld.angle = math.radians(12.0)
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

    # Top crisp title banner
    draw.rectangle([0, 0, w, 92], fill=(22, 30, 42, 242))
    f_title = load_font(30, bold=True)
    f_sub = load_font(19, bold=False)
    f_badge = load_font(18, bold=True)
    f_call = load_font(19, bold=True)

    draw.text((28, 16), title, fill=(248, 251, 255, 255), font=f_title)
    draw.text((28, 55), subtitle, fill=(186, 204, 224, 255), font=f_sub)

    # Top-right unproven physical fit warning pill
    bbox = draw.textbbox((0, 0), badge_text, font=f_badge)
    bw = bbox[2] - bbox[0] + 28
    draw.rounded_rectangle([w - bw - 24, 22, w - 24, 68], radius=8, fill=(198, 92, 24, 255))
    draw.text((w - bw - 10, 33), badge_text, fill=(255, 255, 255, 255), font=f_badge)

    # Callout boxes + leader lines
    for lx, ly, tx, ty, label, color in callouts:
        draw.line([(lx, ly), (tx, ty)], fill=(*color, 235), width=3)
        draw.ellipse([tx - 5, ty - 5, tx + 5, ty + 5], fill=(*color, 255))
        tb = draw.textbbox((0, 0), label, font=f_call)
        tw, th = tb[2] - tb[0], tb[3] - tb[1]
        bx0, by0 = lx - 10, ly - th // 2 - 8
        bx1, by1 = lx + tw + 12, ly + th // 2 + 10
        draw.rounded_rectangle(
            [bx0, by0, bx1, by1], radius=7, fill=(255, 255, 255, 238), outline=(*color, 255), width=2
        )
        draw.text((lx, ly - th // 2), label, fill=(20, 28, 38, 255), font=f_call)

    # Bottom provenance footer
    draw.rectangle([0, h - 36, w, h], fill=(232, 237, 244, 245))
    draw.text(
        (24, h - 27),
        "Blender 5.1.1 CAD simulation (1 BU = 1 m, STL * 0.001 mm) · Not hardware/print photography · Physical PLA fit & cycling pending",
        fill=(62, 75, 92, 255),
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
    IMAGES_DIR.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        bscript = tmp / "render_scene.py"
        bscript.write_text(BLENDER_SCRIPT)

        # Export helper reference STLs into tmp
        for p_name, out_f, extra in [
            ("ref_pcb_imu_4503", "ref_imu.stl", []),
            ("ref_pcb_haptic_rob17590", "ref_hap.stl", []),
            ("ref_pcb_haptic_rob17590", "ref_hap_dc.stl", ["-D", "include_fwd_plug=false"]),
            ("modmount_clip", "clip_pinched.stl", ["-D", "pinch_paddle_mm=1.40"]),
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
                    str(SCAD_PATH),
                ],
                check=True,
                capture_output=True,
            )

        # Tessellate 07_unibody in FreeCAD for Scene 3
        fc_bin = "/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd"
        s07_stl = tmp / "s07.stl"
        fc_py = tmp / "tess07.py"
        fc_py.write_text(
            f"import Part, MeshPart\n"
            f"s = Part.read({str(RETRO_STEP)!r})\n"
            f"MeshPart.meshFromShape(Shape=s, LinearDeflection=0.08, AngularDeflection=0.25).write({str(s07_stl)!r})\n"
        )
        subprocess.run([fc_bin, str(fc_py)], check=True, capture_output=True)

        # Color palette (RGBA)
        TEAL = [0.16, 0.46, 0.54, 1.0]
        SLATE = [0.26, 0.33, 0.42, 1.0]
        ORANGE = [0.88, 0.43, 0.14, 1.0]
        AMBER = [0.86, 0.62, 0.15, 1.0]
        BLUE_FOOT = [0.22, 0.50, 0.78, 1.0]
        GREEN_PCB = [0.12, 0.48, 0.28, 1.0]
        RED_PCB = [0.68, 0.16, 0.18, 1.0]
        GOLD_BLANK = [0.85, 0.68, 0.18, 1.0]
        DUPLO_GRAY = [0.56, 0.59, 0.63, 1.0]

        # 1. Stage 1 First-Print Coupons & DUPLO Comparator
        png1 = IMAGES_DIR / "01-first-print-coupons.png"
        run_blender(
            {
                "width": 1600,
                "height": 960,
                "ground_z_mm": 0.0,
                "ortho_scale_m": 0.175,
                "cam_pos_mm": [15.0, -145.0, 125.0],
                "cam_target_mm": [8.0, 5.0, 6.0],
                "out_png": str(png1),
                "items": [
                    {"path": str(PRINT_DIR / "coupon_substrate_3x3.stl"), "loc_mm": [-52, 18, 0], "rgba": TEAL},
                    {"path": str(PRINT_DIR / "coupon_foot_T1_tight.stl"), "loc_mm": [-14, 22, 0], "rgba": BLUE_FOOT},
                    {"path": str(PRINT_DIR / "coupon_foot_T2_nominal.stl"), "loc_mm": [18, 22, 0], "rgba": BLUE_FOOT},
                    {"path": str(PRINT_DIR / "coupon_foot_T3_loose.stl"), "loc_mm": [50, 22, 0], "rgba": BLUE_FOOT},
                    {"path": str(PRINT_DIR / "modmount_clip.stl"), "loc_mm": [-48, -22, 0], "rgba": ORANGE},
                    {"path": str(PRINT_DIR / "modmount_clip.stl"), "loc_mm": [-12, -22, 0], "rgba": ORANGE},
                    {"path": str(PRINT_DIR / "duplo_comparator_base_2x2.stl"), "loc_mm": [30, -22, 0], "rgba": DUPLO_GRAY},
                    {"path": str(PRINT_DIR / "duplo_comparator_plate_2x2.stl"), "loc_mm": [68, -22, 0], "rgba": DUPLO_GRAY},
                ],
            },
            bscript,
            tmp / "s1.json",
        )
        im1 = Image.open(png1)
        draw_header_and_badges(
            im1,
            "Stage 1 — First-Print Tolerance Coupons & 16 mm Comparator",
            "Print print/first-print-coupons.3mf first · Snapmaker U1 · 0.4 mm nozzle · 0.20 mm PLA · 4 walls · Supports OFF",
            "CAD/SLICER CHECKED · PRINT FIT PENDING",
            [
                (55, 165, 345, 345, "Common 3x3 Substrate (N ▲ key, 8/16 mm)", (32, 108, 128)),
                (535, 150, 640, 330, "T1 (0.12 mm/side) · T2 (0.20) · T3 (0.28)", (48, 110, 180)),
                (65, 815, 380, 650, "Replaceable LockClip (2.1 mm flat, 1.40 mm pinch)", (210, 95, 28)),
                (915, 815, 1055, 635, "MIT LEGO.scad DUPLO 2x2 Comparator (12.2 vs 8.4 mm)", (105, 112, 122)),
            ],
        )
        im1.save(png1)

        # 2. Candidate Carriers — Exploded & Seated
        png2 = IMAGES_DIR / "02-carriers-exploded-and-seated.png"
        run_blender(
            {
                "width": 1600,
                "height": 960,
                "ground_z_mm": 0.0,
                "ortho_scale_m": 0.165,
                "cam_pos_mm": [0.0, -155.0, 115.0],
                "cam_target_mm": [0.0, 0.0, 14.0],
                "out_png": str(png2),
                "items": [
                    # Left: Exploded #4503 IMU carrier
                    {"path": str(PRINT_DIR / "coupon_substrate_3x3.stl"), "loc_mm": [-50, 0, 0], "rgba": TEAL},
                    {"path": str(PRINT_DIR / "carrier_imu_4503.stl"), "loc_mm": [-50, 0, 12], "rgba": SLATE},
                    {"path": str(PRINT_DIR / "modmount_clip.stl"), "loc_mm": [-50, 26, 14.45], "rgba": ORANGE},
                    {"path": str(tmp / "ref_imu.stl"), "loc_mm": [-50, 0, 28], "rgba": GREEN_PCB},
                    # Center: Open Blank Reservation (Seated)
                    {"path": str(PRINT_DIR / "coupon_substrate_3x3.stl"), "loc_mm": [0, 0, 0], "rgba": TEAL},
                    {"path": str(PRINT_DIR / "carrier_pressure_blank_open.stl"), "loc_mm": [0, 0, 2.2], "rgba": GOLD_BLANK},
                    {"path": str(PRINT_DIR / "modmount_clip.stl"), "loc_mm": [0, 0, 4.65], "rgba": ORANGE},
                    # Right: Exploded ROB-17590 Haptic + factory LRA carrier
                    {"path": str(PRINT_DIR / "coupon_substrate_3x3.stl"), "loc_mm": [50, 0, 0], "rgba": TEAL},
                    {"path": str(PRINT_DIR / "carrier_haptic_rob17590.stl"), "loc_mm": [50, 0, 12], "rgba": SLATE},
                    {"path": str(PRINT_DIR / "modmount_clip.stl"), "loc_mm": [50, 26, 14.45], "rgba": ORANGE},
                    {"path": str(tmp / "ref_hap.stl"), "loc_mm": [50, 0, 28], "rgba": RED_PCB},
                ],
            },
            bscript,
            tmp / "s2.json",
        )
        im2 = Image.open(png2)
        draw_header_and_badges(
            im2,
            "Stage 3 — Candidate Accessory Carriers & Open Blank Reservation",
            "Exploded & seated views · Board standoffs + fasteners avoid PCB flex; ±Y Qwiic corridors stay clear of ±X pinch paddles",
            "CANDIDATE SKUs · UNVERIFIED ON BENCH",
            [
                (36, 155, 330, 290, "Candidate #4503 IMU (+X lip + 2x M2x4mm, 4x4 cells)", (30, 118, 68)),
                (36, 795, 330, 560, "LockClip slides from +Y; 2.6 mm PTH gap", (210, 95, 28)),
                (635, 795, 795, 595, "Pressure 'BMP3090' Blank (4x3 cells, 0 pins)", (180, 132, 22)),
                (945, 155, 1265, 285, "ROB-17590 + G1040003D LRA (3x M2.5, 0 can contact)", (168, 42, 46)),
            ],
        )
        im2.save(png2)

        # 3. Retro Mini Staggered Section, Overhead Keepouts & Pinched Two-Leg Removal Route
        png3 = IMAGES_DIR / "03-retromini-staggered-and-removal.png"
        run_blender(
            {
                "width": 1600,
                "height": 960,
                "ground_z_mm": 0.0,
                "ortho_scale_m": 0.165,
                "cam_pos_mm": [115.0, 205.0, 118.0],
                "cam_target_mm": [0.0, 98.0, 28.0],
                "out_png": str(png3),
                "items": [
                    {"path": str(s07_stl), "loc_mm": [0, 0, 0], "rgba": [0.68, 0.73, 0.79, 0.26]},
                    {"path": str(tmp / "rm_case.stl"), "loc_mm": [0, 0, 0.02], "rgba": TEAL},
                    # Seated Slot L, Slot R, Slot C
                    {"path": str(PRINT_DIR / "carrier_imu_4503.stl"), "loc_mm": [-24, 112, 6.4], "rgba": SLATE},
                    {"path": str(tmp / "ref_imu.stl"), "loc_mm": [-24, 112, 6.4], "rgba": GREEN_PCB},
                    {"path": str(PRINT_DIR / "modmount_clip.stl"), "loc_mm": [-24, 112, 8.85], "rgba": ORANGE},
                    {"path": str(PRINT_DIR / "carrier_haptic_rob17590.stl"), "loc_mm": [24, 112, 6.4], "rgba": SLATE},
                    {"path": str(tmp / "ref_hap.stl"), "loc_mm": [24, 112, 6.4], "rgba": RED_PCB},
                    {"path": str(PRINT_DIR / "modmount_clip.stl"), "loc_mm": [24, 112, 8.85], "rgba": ORANGE},
                    {"path": str(PRINT_DIR / "carrier_pressure_blank_open.stl"), "loc_mm": [0, 80, 6.4], "rgba": GOLD_BLANK},
                    # Ghosted two-leg removal poses for Slot C (lift dz=16 -> Z=22.4 < 32.01 crossbar, then +Y -> 142)
                    {"path": str(PRINT_DIR / "carrier_pressure_blank_open.stl"), "loc_mm": [0, 80, 22.4], "rgba": [0.20, 0.62, 0.92, 0.45]},
                    {"path": str(tmp / "clip_pinched.stl"), "loc_mm": [0, 80, 24.85], "rgba": [0.95, 0.50, 0.15, 0.55]},
                    {"path": str(PRINT_DIR / "carrier_pressure_blank_open.stl"), "loc_mm": [0, 140, 22.4], "rgba": [0.20, 0.62, 0.92, 0.45]},
                    # Overhead keepout prisms (18650 & RLCD right-edge MicroSD finger corridor)
                    {"kind": "box", "min_mm": [-43.5, 76.26, 42.42], "max_mm": [43.5, 99.98, 68.29], "rgba": [0.90, 0.35, 0.35, 0.22]},
                    {"kind": "box", "min_mm": [30.2, 94.21, 82.11], "max_mm": [68.0, 109.08, 101.66], "rgba": [0.55, 0.30, 0.85, 0.28]},
                ],
            },
            bscript,
            tmp / "s3.json",
        )
        im3 = Image.open(png3)
        draw_header_and_badges(
            im3,
            "Stage 2A — Retro Mini Staggered Floor Section & Pinched Removal Route",
            "Pinch ±1.40 mm -> Lift dz=+16 mm (Z_top=30.20 < 32.01 mm crossbar) -> Slide +Y out open back above neighbors (0.00 mm³ hit)",
            "0 FLOOR HOLES IN 07 · ATTACHMENT GATED",
            [
                (55, 155, 420, 215, "RLCD MicroSD + Finger Corridor (Z=82..102 mm, >61 mm seated clearance)", (115, 62, 178)),
                (55, 250, 560, 325, "RLCD 18650 Keepout (Z>=42.4 mm; 19/854 STEP solids checked)", (185, 62, 62)),
                (55, 795, 625, 655, "Slot R Haptic (+24,112) & Slot L IMU (-24,112)", (42, 58, 76)),
                (855, 795, 660, 445, "Slot C Two-Leg Exit: dz=16 mm under crossbar -> +Y rear", (35, 118, 185)),
            ],
        )
        im3.save(png3)

        # 4. ditherCam Vertical-Print Rear-Sole Section & 3-Socket Keepouts
        png4 = IMAGES_DIR / "04-dithercam-vertical-sole-and-keepouts.png"
        run_blender(
            {
                "width": 1600,
                "height": 960,
                "ground_z_mm": 0.0,
                "ortho_scale_m": 0.225,
                "cam_pos_mm": [145.0, 175.0, 108.0],
                "cam_target_mm": [-5.0, 20.0, 52.0],
                "out_png": str(png4),
                "items": [
                    # Right of frame (-X world): Standalone vertical-print coupon rotated 180 around Z so bosses face camera!
                    {"path": str(PRINT_DIR / "section_dithercam_rear_sole.stl"), "rot_deg": [0, 0, 180], "loc_mm": [-92, 25, 0], "rgba": TEAL},
                    # Left/center of frame: Full ditherCam in Tabletop Use Pose + seated ROB-17590 on Right Rear Sole
                    {"path": str(DITHERCAM_CAD / "body.stl"), "rot_deg": [-90, 0, 0], "loc_mm": [24, 0, 104.5], "rgba": [0.22, 0.36, 0.44, 0.32]},
                    {"path": str(DITHERCAM_CAD / "pod.stl"), "rot_deg": [-90, 0, 0], "loc_mm": [24, 0, 104.5], "rgba": [0.88, 0.48, 0.18, 0.45]},
                    {"path": str(DITHERCAM_CAD / "hw_rlcd.stl"), "rot_deg": [-90, 0, 0], "loc_mm": [24, 0, 104.5], "rgba": [0.16, 0.55, 0.34, 0.46]},
                    {"path": str(tmp / "dc_use.stl"), "loc_mm": [24, 0, 0], "rgba": TEAL},
                    {"path": str(PRINT_DIR / "carrier_haptic_rob17590.stl"), "loc_mm": [24 + 33.0, 45.5, 2.4], "rgba": SLATE},
                    {"path": str(tmp / "ref_hap_dc.stl"), "loc_mm": [24 + 33.0, 45.5, 2.4], "rgba": RED_PCB},
                    {"path": str(PRINT_DIR / "modmount_clip.stl"), "loc_mm": [24 + 33.0, 45.5, 4.85], "rgba": ORANGE},
                ],
            },
            bscript,
            tmp / "s4.json",
        )
        im4 = Image.open(png4)
        draw_header_and_badges(
            im4,
            "Stage 2B — ditherCam Vertical-Print Rear-Sole Section & Keepouts",
            "Prints vertically (Z_print up, Supports OFF) preserving captive cone hinge · Rear +Y_bay Qwiic exit clears RLCD 18650",
            "PROPOSAL ON FULL CASE · COUPON FIRST",
            [
                (760, 150, 565, 210, "Camera Pod (XIAO Side): Sense SD (-X) & Exp Base J3 SD (+X)", (205, 102, 32)),
                (760, 245, 365, 485, "Body RLCD SD1 (+X portal Z_use=30.5..72 mm, >13 mm above mount)", (36, 125, 78)),
                (42, 835, 590, 862, "Right Rear Sole Bay (33,45.5,2.4): Rear +Y Qwiic Only w/ 18650", (168, 42, 46)),
                (925, 835, 1265, 675, "Standalone Coupon in Vertical Print Pose (Supports OFF)", (32, 108, 128)),
            ],
        )
        im4.save(png4)

    print("ALL 4 ANNOTATED PNG PREVIEWS RENDERED ->", [p.name for p in sorted(IMAGES_DIR.glob("*.png"))])


if __name__ == "__main__":
    main()
