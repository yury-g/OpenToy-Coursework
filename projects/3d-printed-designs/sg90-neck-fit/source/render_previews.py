#!/usr/bin/env python3
"""Headless Blender high-contrast CAD renders, clean part/horn ID annotations, and
36-frame motion-sweep GIF for sg90-neck-fit R2.
Uses exact exported CAD STLs (mm * 0.001 -> meters in Blender) and exact R2 kinematics.
"""

from __future__ import annotations

import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

PROJ_DIR = Path(__file__).resolve().parent.parent
PRINT_DIR = PROJ_DIR / "print"
ASSETS_DIR = PROJ_DIR / "viewer" / "assets"
IMAGES_DIR = PROJ_DIR / "images"

BLENDER_SCRIPT = r'''
import math
import sys
from pathlib import Path
import bpy
from mathutils import Vector

argv = sys.argv
args = argv[argv.index("--") + 1:]
mode = args[0]
assets_dir = Path(args[1])
print_dir = Path(args[2])
out_dir = Path(args[3])

MM = 0.001
PITCH_AXIS_Z = 98.0
BROW_PIVOT_X = 15.5
BROW_PIVOT_Z = 17.5

def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.length_unit = "MILLIMETERS"
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 900
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass
    scene.view_settings.exposure = -0.35
    world = bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        # Contrasting mid-cool studio slate backdrop so light cream/grey PLA parts pop cleanly
        bg.inputs[0].default_value = (0.38, 0.44, 0.51, 1.0)
        bg.inputs[1].default_value = 0.28

def make_mat(name, hex_rgb, roughness=0.42, metallic=0.0):
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    r = int(hex_rgb[1:3], 16) / 255.0
    g = int(hex_rgb[3:5], 16) / 255.0
    b = int(hex_rgb[5:7], 16) / 255.0
    def s2l(c):
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    bsdf.inputs["Base Color"].default_value = (s2l(r), s2l(g), s2l(b), 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    return mat

def add_lights_and_floor(floor_z=0.0):
    for name, loc, rot, energy, size in [
        ("Key",  (0.28,  0.32, 0.36), (math.radians(50), 0, math.radians(138)), 11.0, 0.26),
        ("Fill", (-0.34, 0.20, 0.24), (math.radians(66), 0, math.radians(-125)), 4.5, 0.40),
        ("Rim",  (0.05, -0.34, 0.32), (math.radians(56), 0, math.radians(10)),   6.5, 0.30),
    ]:
        ldata = bpy.data.lights.new(name=name, type="AREA")
        ldata.energy = energy
        ldata.size = size
        lobj = bpy.data.objects.new(name, ldata)
        bpy.context.collection.objects.link(lobj)
        lobj.location = loc
        lobj.rotation_euler = rot

    bpy.ops.mesh.primitive_plane_add(size=1.4, location=(0, 0, floor_z - 0.0002))
    fl = bpy.context.active_object
    fl.data.materials.append(make_mat("Floor", "#9AAAB8", roughness=0.82))

def import_stl(path, mat, name):
    bpy.ops.wm.stl_import(filepath=str(path), global_scale=MM)
    obj = bpy.context.active_object
    obj.name = name
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    return obj

def setup_camera(loc, target, lens=52.0):
    cdata = bpy.data.cameras.new("Cam")
    cdata.lens = lens
    cobj = bpy.data.objects.new("Cam", cdata)
    bpy.context.collection.objects.link(cobj)
    cobj.location = Vector(loc)
    direction = Vector(target) - Vector(loc)
    cobj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.camera = cobj
    return cobj

def right_brow_deg(left_deg):
    rad = math.radians(left_deg)
    return -math.degrees(math.atan2(math.sin(rad), 2.0 - math.cos(rad)))

def build_assembled_rig():
    mats = {
        "m1a": make_mat("M1A_Base", "#5E7789", 0.45),
        "m1b": make_mat("M1B_Turn", "#1C6B82", 0.40),
        "m2a": make_mat("M2A_Yoke", "#CF721E", 0.40),
        "m2b": make_mat("M2B_Pitch", "#B53E24", 0.40),
        "m3f": make_mat("M3_Face", "#DECBA6", 0.46),
        "m3b": make_mat("M3_Brow", "#1D2C3C", 0.38),
        "srv": make_mat("SG90_Blue", "#0F54A8", 0.28),
        "hrn": make_mat("Horn_White", "#F4F4EE", 0.34),
        "wir": make_mat("Wire_Dark", "#20252C", 0.55),
    }

    root = bpy.data.objects.new("Root", None)
    bpy.context.collection.objects.link(root)

    yaw_grp = bpy.data.objects.new("YawGroup", None)
    bpy.context.collection.objects.link(yaw_grp)
    yaw_grp.parent = root

    yoke_grp = bpy.data.objects.new("YokeGroup", None)
    bpy.context.collection.objects.link(yoke_grp)
    yoke_grp.parent = yaw_grp

    pitch_grp = bpy.data.objects.new("PitchGroup", None)
    bpy.context.collection.objects.link(pitch_grp)
    pitch_grp.parent = yoke_grp
    pitch_grp.location = (0, 0, PITCH_AXIS_Z * MM)

    face_grp = bpy.data.objects.new("FaceGroup", None)
    bpy.context.collection.objects.link(face_grp)
    face_grp.parent = pitch_grp

    brow_l_grp = bpy.data.objects.new("BrowLGroup", None)
    bpy.context.collection.objects.link(brow_l_grp)
    brow_l_grp.parent = face_grp
    brow_l_grp.location = (-BROW_PIVOT_X * MM, 0, BROW_PIVOT_Z * MM)

    brow_r_grp = bpy.data.objects.new("BrowRGroup", None)
    bpy.context.collection.objects.link(brow_r_grp)
    brow_r_grp.parent = face_grp
    brow_r_grp.location = (BROW_PIVOT_X * MM, 0, BROW_PIVOT_Z * MM)

    objs = {}
    def add_p(fname, mat_k, parent):
        o = import_stl(assets_dir / f"{fname}.stl", mats[mat_k], fname)
        o.parent = parent
        objs[fname] = o
        return o

    add_p("asm_m1a_base", "m1a", root)
    add_p("asm_servo_yaw", "srv", root)
    add_p("asm_wire_yaw", "wir", root)

    add_p("asm_m1b_yaw_turn", "m1b", yaw_grp)
    add_p("asm_horn_yaw", "hrn", yaw_grp)

    add_p("asm_m2a_neck_yoke", "m2a", yoke_grp)
    add_p("asm_servo_pitch", "srv", yoke_grp)
    add_p("asm_wire_pitch", "wir", yoke_grp)

    add_p("asm_m2b_pitch_carrier", "m2b", pitch_grp)
    add_p("asm_horn_pitch", "hrn", pitch_grp)

    add_p("asm_m3_face_body", "m3f", face_grp)
    add_p("asm_servo_exp", "srv", face_grp)
    add_p("asm_wire_exp", "wir", face_grp)

    add_p("asm_m3_brow_l", "m3b", brow_l_grp)
    add_p("asm_horn_exp", "hrn", brow_l_grp)
    add_p("asm_m3_brow_r", "m3b", brow_r_grp)

    return {
        "objs": objs,
        "yaw_grp": yaw_grp,
        "yoke_grp": yoke_grp,
        "pitch_grp": pitch_grp,
        "face_grp": face_grp,
        "brow_l_grp": brow_l_grp,
        "brow_r_grp": brow_r_grp,
    }

def set_pose(rig, yaw_deg=0.0, pitch_deg=0.0, brow_deg=0.0, explode=0.0):
    rig["yaw_grp"].rotation_euler = (0, 0, math.radians(yaw_deg))
    rig["yaw_grp"].location = (0, 0, explode * 20.0 * MM)
    rig["yoke_grp"].location = (0, 0, explode * 32.0 * MM)
    rig["pitch_grp"].location = (0, 0, (PITCH_AXIS_Z + explode * 22.0) * MM)
    rig["pitch_grp"].rotation_euler = (math.radians(pitch_deg), 0, 0)
    rig["face_grp"].location = (0, explode * 36.0 * MM, 0)
    rig["brow_l_grp"].rotation_euler = (0, math.radians(-brow_deg), 0)
    rig["brow_r_grp"].rotation_euler = (0, math.radians(-right_brow_deg(brow_deg)), 0)
    # R2 exact straight-line servicing explode vectors!
    rig["objs"]["asm_servo_yaw"].location = (0, 0, -explode * 20.0 * MM)
    rig["objs"]["asm_wire_yaw"].location = (0, 0, -explode * 20.0 * MM)
    rig["objs"]["asm_horn_yaw"].location = (0, 0, -explode * 12.0 * MM)
    rig["objs"]["asm_servo_pitch"].location = (0, 0, explode * 26.0 * MM)
    rig["objs"]["asm_wire_pitch"].location = (0, 0, explode * 26.0 * MM)
    rig["objs"]["asm_horn_pitch"].location = (0, 0, explode * 16.0 * MM)
    rig["objs"]["asm_servo_exp"].location = (0, -explode * 26.0 * MM, 0)
    rig["objs"]["asm_wire_exp"].location = (0, -explode * 26.0 * MM, 0)
    rig["objs"]["asm_horn_exp"].location = (0, -explode * 12.0 * MM, 0)

def render_to(path):
    bpy.context.scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)

if mode == "stills":
    clear_scene()
    add_lights_and_floor(0.0)
    rig = build_assembled_rig()
    set_pose(rig, yaw_deg=14.0, pitch_deg=6.0, brow_deg=16.0, explode=0.0)
    setup_camera((0.15, 0.25, 0.145), (-0.01, 0.0, 0.068), lens=50.0)
    render_to(out_dir / "01-assembled-front.png")

    set_pose(rig, yaw_deg=-10.0, pitch_deg=0.0, brow_deg=0.0, explode=0.0)
    setup_camera((-0.18, -0.24, 0.145), (-0.015, 0.0, 0.068), lens=50.0)
    render_to(out_dir / "02-assembled-rear.png")

    # Lift floor slightly lower for exploded view so bottom-entry Yaw servo is fully visible!
    clear_scene()
    add_lights_and_floor(-0.024)
    rig = build_assembled_rig()
    set_pose(rig, yaw_deg=0.0, pitch_deg=0.0, brow_deg=-14.0, explode=1.0)
    setup_camera((0.24, 0.35, 0.245), (-0.015, 0.015, 0.105), lens=46.0)
    render_to(out_dir / "03-exploded-modules.png")

    clear_scene()
    add_lights_and_floor(0.0)
    fit_items = [
        ("fit_pockets.stl",     76.0,  48.0, "#246F84"),
        ("shim_wedge_s1.stl",  146.0,  26.0, "#CF6035"),
        ("shim_wedge_s2.stl",  146.0,  52.0, "#A83B1F"),
        ("fit_horns.stl",       52.0, 104.0, "#CF721E"),
        ("fit_pip_pivot.stl",  124.0, 100.0, "#223446"),
        ("fit_duplo_base.stl",  54.0, 149.0, "#5E7789"),
        ("fit_duplo_plate.stl",104.0, 149.0, "#7E95A5"),
    ]
    for fname, tx, ty, col in fit_items:
        o = import_stl(print_dir / fname, make_mat(fname, col, 0.42), fname)
        o.location = ((tx - 91.0) * MM, (ty - 94.0) * MM, 0.0)
    setup_camera((0.0, -0.185, 0.215), (0.0, 0.005, 0.006), lens=48.0)
    render_to(out_dir / "04-fit-plate.png")

    clear_scene()
    add_lights_and_floor(0.0)
    full_items = [
        ("m1a_base.stl",          82.0,  76.0, "#5E7789"),
        ("m1b_yaw_turn.stl",     178.0,  66.0, "#1C6B82"),
        ("shim_wedge_s1.stl",    228.0,  42.0, "#CF6035"),
        ("shim_wedge_s1.stl",    228.0,  68.0, "#CF6035"),
        ("shim_wedge_s2.stl",    228.0,  94.0, "#A83B1F"),
        ("shim_wedge_s2.stl",    228.0, 120.0, "#A83B1F"),
        ("m2a_neck_yoke.stl",    116.0, 150.0, "#CF721E"),
        ("m3_face_brow_pip.stl", 206.0, 186.0, "#DECBA6"),
        ("m2b_pitch_carrier.stl", 96.0, 198.0, "#B53E24"),
    ]
    for idx, (fname, tx, ty, col) in enumerate(full_items):
        o = import_stl(print_dir / fname, make_mat(f"{fname}_{idx}", col, 0.42), f"{fname}_{idx}")
        o.location = ((tx - 136.0) * MM, (ty - 131.0) * MM, 0.0)
    setup_camera((0.0, -0.28, 0.30), (0.0, 0.0, 0.02), lens=46.0)
    render_to(out_dir / "05-print-plate-full.png")

elif mode == "gif_frames":
    clear_scene()
    bpy.context.scene.render.resolution_x = 640
    bpy.context.scene.render.resolution_y = 480
    add_lights_and_floor(0.0)
    rig = build_assembled_rig()
    setup_camera((0.14, 0.25, 0.145), (-0.01, 0.0, 0.068), lens=50.0)

    n_frames = 36
    for i in range(n_frames):
        t = i / float(n_frames)
        yaw = 40.0 * math.sin(2.0 * math.pi * t)
        pitch = 22.0 * math.sin(4.0 * math.pi * t)
        brow = 24.0 * math.sin(4.0 * math.pi * t + 0.6)
        set_pose(rig, yaw_deg=yaw, pitch_deg=pitch, brow_deg=brow, explode=0.0)
        render_to(out_dir / f"frame_{i:03d}.png")
'''


def load_font(size: int, bold: bool = False):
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


def annotate_image(img_path: Path, header: str, sub: str, legend_items: list[tuple[str, str]]) -> None:
    """Add crisp non-overlapping header banner & part/horn color legend bar without altering CAD geometry."""
    im = Image.open(img_path).convert("RGB")
    w, h = im.size
    bar_h = 56
    leg_h = 40 if legend_items else 0
    out = Image.new("RGB", (w, h + bar_h + leg_h), "#0f172a")
    out.paste(im, (0, bar_h))
    d = ImageDraw.Draw(out)
    d.rectangle((0, 0, w, bar_h), fill="#0f172a")
    d.text((18, 8), header, fill="#f8fafc", font=load_font(18, True))
    d.text((18, 32), sub, fill="#cbd5e1", font=load_font(12, False))

    if legend_items:
        y0 = bar_h + h
        d.rectangle((0, y0, w, y0 + leg_h), fill="#1e293b")
        cx = 18
        font_l = load_font(12, True)
        for lbl, col in legend_items:
            d.rounded_rectangle((cx, y0 + 13, cx + 14, y0 + 27), radius=3, fill=col, outline="#e2e8f0", width=1)
            d.text((cx + 20, y0 + 13), lbl, fill="#f1f5f9", font=font_l)
            tb = d.textbbox((0, 0), lbl, font=font_l)
            cx += (tb[2] - tb[0]) + 36
    out.save(img_path, optimize=True)


def main() -> None:
    IMAGES_DIR.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        bscript = tmp / "run_blender.py"
        bscript.write_text(BLENDER_SCRIPT)

        print("1. Rendering 5 high-contrast studio CAD stills in headless Blender...")
        cmd1 = ["blender", "--background", "--python", str(bscript), "--", "stills", str(ASSETS_DIR), str(PRINT_DIR), str(IMAGES_DIR)]
        res1 = subprocess.run(cmd1, capture_output=True, text=True)
        if res1.returncode != 0:
            raise RuntimeError(f"Blender stills failed:\n{res1.stderr[-1500:]}")

        asm_leg = [
            ("B1 R2 Base", "#5E7789"),
            ("Y1 R2 Yaw", "#1C6B82"),
            ("N1 R2 Yoke", "#CF721E"),
            ("P1 R2 Pitch", "#B53E24"),
            ("F1 R2 Face (PIP)", "#DECBA6"),
            ("Brows L/R (PIP)", "#1D2C3C"),
            ("SG90 Ref (Non-Print)", "#0F54A8"),
            ("Stock Horns H1-H3 (Non-Print)", "#F4F4EE"),
        ]
        annotate_image(
            IMAGES_DIR / "01-assembled-front.png",
            "SG90 Neck & Linked-Eyebrow Prototype (R2) — Assembled Front CAD Render",
            "Actual exported CAD STLs | Yaw +14°, Pitch +6°, Linked Brows +16° | Simulation only (Not printed)",
            asm_leg,
        )
        annotate_image(
            IMAGES_DIR / "02-assembled-rear.png",
            "SG90 Neck & Linked-Eyebrow Prototype (R2) — Assembled Rear CAD Render",
            "Shows roomy open servo cradles, lower external hot-glue windows, 11.2 mm JR plug exits & 2×2 DUPLO joints",
            asm_leg,
        )
        annotate_image(
            IMAGES_DIR / "03-exploded-modules.png",
            "SG90 Neck & Linked-Eyebrow Prototype (R2) — Exploded 3 Functional Modules (5 Structural Prints)",
            "Straight-line pre-mounted servo + single-arm horn servicing: Yaw (-Z), Pitch (+Z), Expression (-Y) | Zero spline twist",
            asm_leg,
        )
        annotate_image(
            IMAGES_DIR / "04-fit-plate.png",
            "First-Print Fit Plate (R2) — print/fit-plate-r2.3mf & print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf",
            "7 printable objects (Supports OFF, 0 reference horns): PKT R2, HRN R2, PIP R2, DB2 R2, DP2 R2, S1 R2, S2 R2",
            [
                ("PKT R2 (P.40/P.75/P1.1)", "#246F84"),
                ("HRN R2 (S.40/S.60/D.55)", "#CF721E"),
                ("PIP R2 (G.45 R2)", "#223446"),
                ("DB2 / DP2 R2 (16MM DUPLO)", "#5E7789"),
                ("S1 / S2 R2 Shims", "#CF6035"),
            ],
        )
        annotate_image(
            IMAGES_DIR / "05-print-plate-full.png",
            "Full Prototype Plate (R2) — 5 Structural Prints (F1 R2 has 3 PIP Bodies) + 4 Wedge Shims",
            "print/prototype-full-r2.3mf & print/u1-sliced/prototype-full-r2-u1-generic-pla.gcode.3mf | Supports OFF | 0 reference horns",
            [
                ("B1 R2 Base", "#5E7789"),
                ("Y1 R2 Yaw", "#1C6B82"),
                ("N1 R2 Yoke", "#CF721E"),
                ("P1 R2 Pitch", "#B53E24"),
                ("F1 R2 Face+Brows (PIP)", "#DECBA6"),
                ("2× S1 R2 / 2× S2 R2 Shims", "#CF6035"),
            ],
        )
        print("   Rendered & annotated 01..05 PNGs successfully.")

        frames_dir = tmp / "frames"
        frames_dir.mkdir()
        print("2. Rendering 36-frame high-contrast motion sweep in headless Blender...")
        cmd2 = ["blender", "--background", "--python", str(bscript), "--", "gif_frames", str(ASSETS_DIR), str(PRINT_DIR), str(frames_dir)]
        res2 = subprocess.run(cmd2, capture_output=True, text=True)
        if res2.returncode != 0:
            raise RuntimeError(f"Blender gif frames failed:\n{res2.stderr[-1500:]}")

        gif_out = IMAGES_DIR / "06-motion-sweep.gif"
        frames = sorted(frames_dir.glob("frame_*.png"))
        assert len(frames) == 36
        cmd3 = ["magick", "-delay", "8", "-loop", "0", *[str(f) for f in frames], "-layers", "Optimize", str(gif_out)]
        res3 = subprocess.run(cmd3, capture_output=True, text=True)
        if res3.returncode != 0:
            raise RuntimeError(f"ImageMagick GIF build failed:\n{res3.stderr}")
        print(f"   Wrote {gif_out} ({gif_out.stat().st_size / 1024:.1f} KB)")


if __name__ == "__main__":
    main()
