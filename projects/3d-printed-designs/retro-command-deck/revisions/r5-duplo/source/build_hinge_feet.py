#!/usr/bin/env python3
"""Build, verify, render, and slice the R5 Screwless DUPLO Hinge-Foot Retainers:
  1x HF1L R5 (Left side-printed DUPLO snap-in clip capturing existing HL1 R5 on SB1 R5)
  1x HF1R R5 (Right side-printed DUPLO snap-in clip capturing existing HR1 R5 on SB1 R5)

Zero screws, zero pins, zero glue; preserves existing SB1 R5, SH1 R3, HL1/HR1 R5,
DK1/DP1/DJ1 R5, and all historical plates byte-for-byte unchanged.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from datetime import datetime, timezone
from itertools import combinations
from pathlib import Path

import manifold3d as m3d
import numpy as np
import trimesh as tm
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[4]
CAD_DIR = ROOT / "cad"
PRINT_DIR = ROOT / "print"
U1_SLICED_DIR = PRINT_DIR / "u1-sliced"
SCENE_DIR = ROOT / "scene"
IMG_DIR = ROOT / "images"
VERIFY_DIR = ROOT / "verification"

OPENSCAD_BIN = "/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD"
BLENDER_BIN = "/Applications/Blender.app/Contents/MacOS/Blender"

# Reuse established fail-closed R3 Snapmaker U1 CLI / readback primitives
sys.path.insert(0, str(ROOT.parent / "r3-stand" / "source"))
import slice_verify as r3s  # noqa: E402

EXPECTED_UNCHANGED = {
    "print/base.stl": "a594812364337cc80e1c966615774997752c4544a1a4fac1d42a9b4bd78897df",
    "print/left.stl": "3d7e85e8c9fa0f230bb1d67b8d4d9325dce02525748e7b663bbde83c060b104a",
    "print/right.stl": "0bbdc9b4d9ce459b6d6f32a9dec8588f9e745597f8ddb7eb1910aaaea616b452",
    "print/dk1_knob_carrier.stl": "f904256473db7eaabc97f6c129d03e9b1015bc76d36e49991cbbfa3e5c543f74",
    "print/dp1_gamepad_carrier.stl": "8b54a397f74adf0266df5e0c965f2cf0ed44caac51b950ac567eae0701231ec9",
    "print/dj1_joystick_carrier.stl": "dfd3d442de549551485a9f1e3d10db7d549ed19dea6b1282a37b9a339e6f8e78",
    "print/r5-plate2-three-controls.3mf": "7d732f2bca80d7497c64a6d2ff362f13fe383b7b16da71a73c661c83fe72377a",
}

PLATE_STEM = "r5-plate3-hinge-feet"
PLATE_3MF = f"{PLATE_STEM}.3mf"
PLATE_GCODE_3MF = f"{PLATE_STEM}-u1-generic-pla.gcode.3mf"
# Side-printed on Textured PEI Plate, well-centered with 24 mm clear gap between the two feet
PLATE_ITEMS = [
    ("hf1l_hinge_foot#1", "hf1l_hinge_foot.stl", 98.0, 135.0, 0.0),
    ("hf1r_hinge_foot#2", "hf1r_hinge_foot.stl", 172.0, 135.0, 0.0),
]

HINGE_AXIS = np.array([0.0, 158.0, 59.0])
DECK_DJ1_XY = (-80.0, 76.0)
DECK_DK1_XY = (16.0, 84.0)
DECK_DP1_XY = (32.0, 28.0)
DECK_FLOOR_Z = 1.60


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for ch in iter(lambda: f.read(65536), b""):
            h.update(ch)
    return h.hexdigest()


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


def run_openscad(scad: Path, part: str, out_stl: Path) -> None:
    cmd = [
        OPENSCAD_BIN, "--backend=Manifold", "--hardwarnings",
        "-D", f'part="{part}"',
        "-o", str(out_stl),
        str(scad),
    ]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    if proc.returncode != 0 or not out_stl.exists() or out_stl.stat().st_size < 84:
        raise RuntimeError(f"OpenSCAD failed for {part} (rc={proc.returncode}):\n{proc.stderr}\n{proc.stdout}")


def to_manifold(mesh: tm.Trimesh) -> m3d.Manifold:
    return m3d.Manifold(m3d.Mesh(
        vert_properties=np.asarray(mesh.vertices, dtype=np.float32),
        tri_verts=np.asarray(mesh.faces, dtype=np.uint32),
    ))


def intersect_vol(a: tm.Trimesh, b: tm.Trimesh) -> float:
    if np.any(a.bounds[1] <= b.bounds[0]) or np.any(b.bounds[1] <= a.bounds[0]):
        return 0.0
    ma, mb = to_manifold(a), to_manifold(b)
    if ma.status() != m3d.Error.NoError or mb.status() != m3d.Error.NoError:
        raise RuntimeError(f"Non-manifold input in CSG intersection: {ma.status()} / {mb.status()}")
    return float((ma ^ mb).volume())


def check_stl_topology(path: Path, expected_bodies: int = 1) -> dict:
    m = tm.load_mesh(path, process=True)
    assert isinstance(m, tm.Trimesh)
    areas = np.asarray(m.area_faces, dtype=np.float64)
    zero_tris = int(np.sum(areas <= 1e-12))
    min_edge = float(np.min(m.edges_unique_length))
    mf = to_manifold(m)
    bodies = m.split(only_watertight=False, repair=False)
    m_f32 = tm.Trimesh(
        vertices=(np.asarray(m.vertices, dtype=np.float32) - np.array([0, 0, m.bounds[0, 2]], dtype=np.float32)),
        faces=m.faces.copy(),
        process=True,
    )
    f32_zero = int(np.sum(np.asarray(m_f32.area_faces, dtype=np.float64) <= 1e-12))
    ok = (
        m.is_watertight and m.is_volume and m.is_winding_consistent
        and zero_tris == 0 and f32_zero == 0
        and m_f32.is_watertight and m_f32.is_volume
        and mf.status() == m3d.Error.NoError and mf.volume() > 0.0
        and len(bodies) == expected_bodies
    )
    assert ok, f"Topology failed on {path.name}: wt={m.is_watertight} vol={m.is_volume} zt={zero_tris} f32={f32_zero} bodies={len(bodies)}"
    size = (m.bounds[1] - m.bounds[0]).tolist()
    return {
        "file": str(path.relative_to(ROOT)),
        "sha256": sha256_file(path),
        "vertices": int(len(m.vertices)),
        "faces": int(len(m.faces)),
        "zero_area_triangles": zero_tris,
        "min_edge_mm": round(min_edge, 6),
        "connected_bodies": len(bodies),
        "is_watertight": bool(m.is_watertight),
        "is_volume": bool(m.is_volume),
        "is_winding_consistent": bool(m.is_winding_consistent),
        "manifold3d_status": str(mf.status()),
        "float32_bed_watertight": bool(m_f32.is_watertight and f32_zero == 0),
        "bounds_min_mm": [round(float(v), 4) for v in m.bounds[0]],
        "bounds_max_mm": [round(float(v), 4) for v in m.bounds[1]],
        "size_mm": [round(float(v), 4) for v in size],
        "volume_cm3": round(float(m.volume) / 1000.0, 4),
    }


def parse_gcode_details(gcode_3mf: Path) -> tuple[bytes, dict]:
    with zipfile.ZipFile(gcode_3mf) as z:
        raw = z.read("Metadata/plate_1.gcode")
    text = raw.decode("utf-8", errors="ignore")

    def rx(pat: str, default=None):
        m = re.search(pat, text)
        return m.group(1).strip() if m else default

    tools_used = sorted(set(re.findall(r"^(T\d+)\b", text, flags=re.M)))
    nozzle_temps = sorted(set(int(v) for v in re.findall(r"^M10[49]\s+S(\d+)", text, flags=re.M) if int(v) > 0))
    bed_temps = sorted(set(int(v) for v in re.findall(r"^M1[49]0\s+S(\d+)", text, flags=re.M) if int(v) > 0))
    fil_mm_str = rx(r";\s*filament used \[mm\]\s*=\s*([0-9.]+)")
    fil_mm = round(float(fil_mm_str), 2) if fil_mm_str else None
    fil_m = round(fil_mm / 1000.0, 3) if fil_mm is not None else None

    cur_z, cur_type = None, ""
    bridge_z, over_z = {}, {}
    for ln in text.splitlines():
        if ln.startswith(";Z:"):
            cur_z = round(float(ln[3:]), 2)
        elif ln.startswith(";TYPE:"):
            cur_type = ln[6:].strip()
        elif ln.startswith("G1 ") and "E" in ln and cur_z is not None:
            if "Bridge" in cur_type:
                bridge_z[cur_z] = bridge_z.get(cur_z, 0) + 1
            elif "Overhang" in cur_type:
                over_z[cur_z] = over_z.get(cur_z, 0) + 1

    return raw, {
        "gcode_sha256": hashlib.sha256(raw).hexdigest(),
        "gcode_bytes": len(raw),
        "tools_used": tools_used,
        "nozzle_temps_c": nozzle_temps,
        "bed_temps_c": bed_temps,
        "filament_used_mm": fil_mm,
        "filament_used_m": fil_m,
        "filament_type": rx(r";\s*filament_type\s*=\s*(.+)"),
        "bridge_layer_count": len(bridge_z),
        "overhang_layer_count": len(over_z),
    }


def render_previews(tmp_dir: Path, geom_checks: dict) -> dict:
    """Render two high-contrast Blender 5.1.1 + exact trimesh.section() previews:
      07-r5-hinge-feet-detail-and-section.png: Both feet detail + 1:1 STL cross-section on SB1/L0/L1
      08-r5-hinge-feet-assembled-deck.png:     Full assembled deck with both feet + 3 controls + SH1 R3
    """
    IMG_DIR.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        tdir = Path(td)
        # Simulated screen texture (upright after FLIP_TOP_BOTTOM)
        tex_png = tdir / "sim.png"
        im_s = Image.new("RGB", (1024, 576), (22, 30, 42))
        drs = ImageDraw.Draw(im_s)
        for x in range(0, 1024, 48):
            drs.line([(x, 0), (x, 576)], fill=(30, 42, 58), width=1)
        for y in range(0, 576, 48):
            drs.line([(0, y), (1024, y)], fill=(30, 42, 58), width=1)
        drs.rectangle([28, 28, 996, 548], outline=(96, 128, 168), width=4)
        drs.rounded_rectangle([140, 185, 884, 391], radius=16, fill=(28, 38, 52), outline=(224, 152, 92), width=4)
        drs.text((512, 266), "SIMULATED DISPLAY", fill=(238, 180, 120), anchor="mm", font=load_font(44, True))
        drs.text((512, 316), '7.0" Active · R5 Screwless DUPLO Hinge Feet', fill=(180, 200, 220), anchor="mm", font=load_font(21, False))
        im_s.transpose(Image.FLIP_TOP_BOTTOM).save(tex_png)

        bscript = f"""
import bpy, json, math, mathutils
from bpy_extras.object_utils import world_to_camera_view
from pathlib import Path

def reset_scene(rx, ry, bg_rgba=(0.76, 0.79, 0.82, 1.0), bg_str=0.72):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x = rx
    sc.render.resolution_y = ry
    sc.view_settings.view_transform = 'Standard'
    w = bpy.data.worlds.new("Studio")
    sc.world = w
    w.use_nodes = True
    bg = w.node_tree.nodes.get("Background")
    bg.inputs[0].default_value = bg_rgba
    bg.inputs[1].default_value = bg_str
    return sc

def mat(name, rgba, rough=0.42, metal=0.0, alpha=1.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    b.inputs["Base Color"].default_value = rgba
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if alpha < 0.99:
        b.inputs["Alpha"].default_value = alpha
        if hasattr(m, "blend_method"):
            m.blend_method = 'BLEND'
    return m

def screen_mat(tex_path):
    m = bpy.data.materials.new("ScreenSim")
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes.get("Principled BSDF")
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = bpy.data.images.load(str(tex_path))
    t.extension = 'CLIP'
    tc = nt.nodes.new("ShaderNodeTexCoord")
    nt.links.new(tc.outputs["Generated"], t.inputs["Vector"])
    nt.links.new(t.outputs["Color"], b.inputs["Base Color"])
    nt.links.new(t.outputs["Color"], b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = 0.80
    b.inputs["Roughness"].default_value = 0.15
    return m

def add_light(sc, name, loc, tgt, energy, size=0.5):
    ld = bpy.data.lights.new(name, type='AREA')
    ld.energy = energy
    ld.size = size
    o = bpy.data.objects.new(name, ld)
    sc.collection.objects.link(o)
    o.location = loc
    o.rotation_euler = (mathutils.Vector(tgt) - o.location).to_track_quat('-Z', 'Y').to_euler()

def add_cam(sc, loc, tgt, lens=50.0):
    cd = bpy.data.cameras.new("Cam")
    c = bpy.data.objects.new("Cam", cd)
    sc.collection.objects.link(c)
    sc.camera = c
    c.location = mathutils.Vector(loc)
    c.rotation_euler = (mathutils.Vector(tgt) - c.location).to_track_quat('-Z', 'Y').to_euler()
    cd.lens = lens
    return c

def imp(stl_path, m, loc=(0,0,0), rot=(0,0,0)):
    bpy.ops.wm.stl_import(filepath=str(stl_path), global_scale=0.001)
    o = bpy.context.active_object
    o.data.materials.clear()
    o.data.materials.append(m)
    o.location = (loc[0]*0.001, loc[1]*0.001, loc[2]*0.001)
    o.rotation_euler = tuple(math.radians(a) for a in rot)
    return o

def ppx(sc, cam, pt, rw, rh):
    co = world_to_camera_view(sc, cam, mathutils.Vector((pt[0]*0.001, pt[1]*0.001, pt[2]*0.001)))
    return [int(round(co.x * rw)), int(round((1.0 - co.y) * rh))]

anc = {{}}

# --- SCENE 1: PAIR DETAIL (HF1L R5 upright deck view + HF1R R5 tilted to show underside DUPLO sockets & arch barb) ---
sc = reset_scene(1800, 740, (0.20, 0.24, 0.30, 1.0), 0.48)
m_hf  = mat("WhitePLA", (0.84, 0.83, 0.79, 1.0), 0.45)
m_hf2 = mat("WarmPLA",  (0.88, 0.82, 0.70, 1.0), 0.44)

# Left display piece: HF1L R5 in deck orientation shifted to (-45, 0, 0)
imp(r"{tmp_dir / 'hf1l_deck.stl'}", m_hf, (45.0, -128.0, 0.0))
# Right display piece: HF1R R5 rotated slightly around Z & tilted to show DUPLO sockets, barb & outboard ID!
imp(r"{tmp_dir / 'hf1r_deck.stl'}", m_hf2, (-45.0, -128.0, 0.0))

add_light(sc, "K", (-0.28, -0.28, 0.26), (0.0, 0.0, 0.025), 1.6, 0.40)
add_light(sc, "F", ( 0.32, -0.22, 0.20), (0.0, 0.0, 0.025), 0.9, 0.50)
add_light(sc, "R", ( 0.00,  0.34, 0.26), (0.0, 0.0, 0.025), 1.3, 0.45)
cam = add_cam(sc, (-0.115, -0.205, 0.145), (0.0, 0.0, 0.026), lens=48.0)
bpy.context.view_layer.update()

anc["s1"] = {{
    "arm":   ppx(sc, cam, (-48.8, 16.0, 52.0), 1800, 740),
    "boss":  ppx(sc, cam, (-48.8, 16.2, 47.4), 1800, 740),
    "barb":  ppx(sc, cam, (-48.8,  9.5, 29.0), 1800, 740),
    "tab":   ppx(sc, cam, (-67.0,  4.0, 27.0), 1800, 740),
    "duplo": ppx(sc, cam, ( 35.0,-12.0,  5.0), 1800, 740),
    "id":    ppx(sc, cam, ( 70.6, 15.5, 29.0), 1800, 740),
}}
sc.render.filepath = r"{tdir / 'feet_detail.png'}"
bpy.ops.render.render(write_still=True)

# --- SCENE 2: FULL ASSEMBLED DECK WITH HF1L/HF1R + EXISTING HL1/HR1 + SB1 + SH1 R3 + 3 CONTROLS ---
sc = reset_scene(1920, 1080)
mats = {{
    "base":  mat("BaseSlate",  (0.34, 0.41, 0.48, 1.0), 0.44),
    "hinge": mat("HingeCoral", (0.80, 0.34, 0.30, 1.0), 0.38),
    "sh1":   mat("SH1Terra",   (0.82, 0.56, 0.36, 1.0), 0.38),
    "foot":  mat("FootWhite",  (0.94, 0.92, 0.86, 1.0), 0.36),
    "car":   mat("CarCream",   (0.86, 0.83, 0.76, 1.0), 0.42),
    "glass": mat("Glass",      (0.05, 0.07, 0.10, 1.0), 0.12),
    "act":   screen_mat(r"{tex_png}"),
    "rear":  mat("PCBGreen",   (0.16, 0.44, 0.28, 1.0), 0.45),
    "knob_b":mat("KnobTeal",   (0.10, 0.54, 0.50, 1.0), 0.42),
    "steel": mat("Steel",      (0.72, 0.75, 0.78, 1.0), 0.25, 0.85),
    "cap":   mat("CapChar",    (0.22, 0.25, 0.28, 1.0), 0.35),
    "pad":   mat("PadBlue",    (0.22, 0.32, 0.62, 1.0), 0.42),
    "sfe":   mat("SparkFunRed",(0.68, 0.14, 0.14, 1.0), 0.40),
    "sweep": mat("SweepAmber", (0.92, 0.62, 0.18, 1.0), 0.32, 0.0, 0.30),
}}
piv = bpy.data.objects.new("LidPivot", None)
sc.collection.objects.link(piv)
piv.location = (0.0, 0.158, 0.059)

def imp_lid(stl, m):
    o = imp(stl, m)
    o.parent = piv
    o.matrix_parent_inverse = piv.matrix_world.inverted()

imp(r"{SCENE_DIR / 'tray.stl'}", mats["base"])
imp(r"{SCENE_DIR / 'L0.stl'}", mats["hinge"])
imp(r"{SCENE_DIR / 'R0.stl'}", mats["hinge"])
imp_lid(r"{SCENE_DIR / 'L1.stl'}", mats["hinge"])
imp_lid(r"{SCENE_DIR / 'R1.stl'}", mats["hinge"])
imp_lid(r"{SCENE_DIR / 'frame.stl'}", mats["sh1"])
imp_lid(r"{SCENE_DIR / 'glass.stl'}", mats["glass"])
imp_lid(r"{SCENE_DIR / 'active.stl'}", mats["act"])
imp_lid(r"{SCENE_DIR / 'rear.stl'}", mats["rear"])

# BOTH NEW SCREWLESS DUPLO HINGE-FOOT RETAINERS INSTALLED!
imp(r"{tmp_dir / 'hf1l_deck.stl'}", mats["foot"])
imp(r"{tmp_dir / 'hf1r_deck.stl'}", mats["foot"])

# ALL 3 PROTECTED CONTROLS IN THEIR CURRENT POSITIONS!
imp(r"{SCENE_DIR / 'dk1_2.stl'}", mats["car"])
imp(r"{SCENE_DIR / 'board2.stl'}", mats["knob_b"])
imp(r"{SCENE_DIR / 'shaft2.stl'}", mats["steel"])
imp(r"{SCENE_DIR / 'knob2.stl'}", mats["cap"])
imp(r"{SCENE_DIR / 'dp1.stl'}", mats["car"])
imp(r"{SCENE_DIR / 'gamepad.stl'}", mats["pad"])
imp(r"{PRINT_DIR / 'dj1_joystick_carrier.stl'}", mats["car"], (-80.0, 76.0, 1.6))
imp(r"{tmp_dir / 'com_pcb.stl'}", mats["sfe"], (-80.0, 76.0, 12.4))
imp(r"{tmp_dir / 'com_sweep.stl'}", mats["sweep"], (-80.0, 76.0, 12.4))

piv.rotation_euler = (-math.radians(110.0), 0.0, 0.0)
add_light(sc, "K", (-0.35, -0.35, 0.45), (0.0, 0.085, 0.045), 3.4, 0.55)
add_light(sc, "F", ( 0.42, -0.25, 0.32), (0.0, 0.085, 0.045), 1.8, 0.70)
add_light(sc, "R", ( 0.05,  0.48, 0.38), (0.0, 0.085, 0.045), 2.4, 0.65)
cam = add_cam(sc, (-0.275, -0.405, 0.315), (0.002, 0.102, 0.088), lens=44.0)
bpy.context.view_layer.update()

anc["s2"] = {{
    "hf1l":  ppx(sc, cam, (-112.0, 142.0, 51.0), 1920, 1080),
    "hf1r":  ppx(sc, cam, (  93.8, 143.0, 51.0), 1920, 1080),
    "duplo": ppx(sc, cam, (  80.0, 116.0,  9.0), 1920, 1080),
    "dj1":   ppx(sc, cam, ( -80.0,  66.0, 22.0), 1920, 1080),
    "dk1":   ppx(sc, cam, (  16.0,  84.0, 30.0), 1920, 1080),
}}
sc.render.filepath = r"{tdir / 'assembled_deck.png'}"
bpy.ops.render.render(write_still=True)

Path(r"{tdir / 'anc.json'}").write_text(json.dumps(anc))
"""
        sp = tdir / "render.py"
        sp.write_text(bscript)
        subprocess.run([BLENDER_BIN, "--background", "--python", str(sp)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        anc = json.loads((tdir / "anc.json").read_text())

        def callout(dr, anchor, box, title, body, color):
            x0, y0, x1, y1 = box
            my = (y0 + y1) // 2
            ex = x1 if anchor[0] > x1 else x0
            dr.line([(ex, my), anchor], fill="#FFFFFF", width=4)
            dr.line([(ex, my), anchor], fill=color, width=2)
            dr.ellipse([anchor[0] - 6, anchor[1] - 6, anchor[0] + 6, anchor[1] + 6], fill=color, outline="#FFFFFF", width=2)
            dr.rounded_rectangle([x0, y0, x1, y1], radius=8, fill=(248, 250, 252), outline=color, width=2)
            dr.text((x0 + 12, y0 + 8), title, fill="#0F172A", font=load_font(15, True))
            dr.text((x0 + 12, y0 + 29), body, fill="#334155", font=load_font(13, False))

        # --- IMAGE 07: DETAIL & EXACT STL RETENTION CROSS-SECTION ---
        im1 = Image.open(tdir / "feet_detail.png").convert("RGB")
        W, H = 1800, 1260
        cv = Image.new("RGB", (W, H), (26, 34, 44))
        cv.paste(im1, (0, 72))
        dr = ImageDraw.Draw(cv)
        dr.text((24, 14), "R5 SCREWLESS DUPLO HINGE-FOOT RETAINERS — HF1L R5 & HF1R R5 DETAIL + EXACT STL SECTION", fill="#F8FAFC", font=load_font(22, True))
        dr.text((24, 44), "Side-printed on outboard face (Supports OFF) · Captures existing HL1/HR1 R5 feet on printed SB1 R5 · Zero screws, pins or glue", fill="#CBD5E1", font=load_font(14, False))
        dr.rounded_rectangle([W - 434, 16, W - 24, 54], radius=8, fill="#C2410C")
        dr.text((W - 229, 35), "CAD · SNAP/CLUTCH NOT TESTED", fill="#FFFFFF", anchor="mm", font=load_font(14, True))

        a1 = anc["s1"]
        callout(dr, (a1["arm"][0], a1["arm"][1] + 72), (24, 108, 470, 168), "Broad Top Retaining Arm (9.6x5.8 mm)", "Sits 0.05 mm above the flat flange in CAD", "#B91C1C")
        callout(dr, (a1["barb"][0], a1["barb"][1] + 72), (24, 340, 470, 400), "Arch latch (2.4 mm modeled travel)", "Peaked 45° barb locks under SB1 Z=32.8 arch peak", "#0F766E")
        callout(dr, (a1["tab"][0], a1["tab"][1] + 72), (24, 620, 460, 680), "Outboard Thumb Release Tab", "Pull toward the controls to clear the arch, then lift", "#7C3AED")
        callout(dr, (a1["id"][0], a1["id"][1] + 72), (1320, 108, 1776, 168), "Debossed ID on Outboard Riser", "HF1L R5 / HF1R R5 on flat build-plate face (Z=0..0.4)", "#B45309")
        callout(dr, (a1["duplo"][0], a1["duplo"][1] + 72), (1310, 620, 1776, 680), "Two-stud foot on 16 mm centers", "Grasps Cols 0&1 / 10&11 studs (Z>=1.60, no floor protrusion)", "#1D4ED8")

        # Bottom exact STL Y-Z section at X = -93.80 (pedestal center + arch peak + L0 hole + L1 0 deg!) & X = -88.0 (Col 0 stud!)
        sb = (24, 826, W - 24, H - 72)
        dr.rounded_rectangle(sb, radius=10, fill="#FFFFFF", outline="#CBD5E1", width=2)
        dr.rounded_rectangle([sb[0], sb[1], sb[2], sb[1] + 40], radius=10, fill="#F1F5F9")
        dr.text((sb[0] + 16, sb[1] + 10), "Exact STL Cross-Section (trimesh.section): HF1L R5 Engaged on SB1 R5 Pedestal Arch & L0 Flange (X=-93.8 mm) + Col 0 DUPLO Stud (X=-88.0 mm)", fill="#0F172A", font=load_font(14, True))

        m_tray = tm.load_mesh(SCENE_DIR / "tray.stl", process=True)
        m_l0   = tm.load_mesh(SCENE_DIR / "L0.stl", process=True)
        m_l1   = tm.load_mesh(SCENE_DIR / "L1.stl", process=True)
        m_hf   = tm.load_mesh(tmp_dir / "hf1l_deck.stl", process=True)

        sc_s = 4.6
        ox, oy = sb[0] + 160, sb[3] - 26
        def map_yz(y, z):
            return (ox + (y - 98.0) * sc_s * 3.1, oy - z * sc_s)

        def draw_cut(mesh, xcut, col, lw):
            sec = mesh.section(plane_origin=[xcut, 0, 0], plane_normal=[1, 0, 0])
            if sec is None:
                return
            for ent in sec.entities:
                pts = sec.vertices[ent.points]
                for i in range(len(pts) - 1):
                    p0, p1 = map_yz(pts[i][1], pts[i][2]), map_yz(pts[i + 1][1], pts[i + 1][2])
                    if sb[0] + 20 <= p0[0] <= sb[2] - 20 and sb[1] + 46 <= p0[1] <= sb[3] - 10 and sb[0] + 20 <= p1[0] <= sb[2] - 20 and sb[1] + 46 <= p1[1] <= sb[3] - 10:
                        dr.line([p0, p1], fill=col, width=lw)

        draw_cut(m_tray, -88.0, "#64748B", 2)  # Col 0 DUPLO stud silhouette
        draw_cut(m_tray, -93.8, "#1E293B", 3)  # Pedestal arch peak & pocket
        draw_cut(m_l0,   -93.8, "#DC2626", 3)  # Existing HL1 R5 foot + counterbore
        draw_cut(m_l1,   -93.8, "#EA580C", 2)  # Folded 0 deg rotating cup
        draw_cut(m_hf,   -93.8, "#0F766E", 3)  # HF1L R5 arm + counterbore boss + arch barb!
        draw_cut(m_hf,   -88.0, "#0284C7", 2)  # HF1L R5 DUPLO socket around Col 0 stud!

        dr.text(map_yz(116.0, 16.0), "Col 0 DUPLO Stud (Y=116)", fill="#0284C7", anchor="mm", font=load_font(12, True))
        dr.text(map_yz(128.0, 35.0), "Folded 0° L1 Cup", fill="#EA580C", anchor="mm", font=load_font(12, True))
        dr.text(map_yz(147.0, 29.5), "Arch Peak Catch (Z=32.8)", fill="#0F766E", anchor="lm", font=load_font(12, True))
        dr.text(map_yz(133.5, 58.0), "Top Arm + L0 Counterbore Boss", fill="#0F766E", anchor="rm", font=load_font(12, True))
        dr.text(map_yz(170.0, 58.0), "Existing HL1 R5 (L0)", fill="#DC2626", anchor="lm", font=load_font(12, True))

        dr.text((24, H - 54), "At 1 mm lift, the hook intersects the arch and the flange meets the arm. No added collisions across 56 sampled poses from 0 to 110 degrees.", fill="#FDE047", font=load_font(13, True))
        dr.text((24, H - 30), "BOUNDARY: Discrete rigid/deflected CAD verification ONLY. Physical snap strength, PLA creep/fatigue, and DUPLO clutch tightness remain NOT TESTED.", fill="#CBD5E1", font=load_font(13, False))
        p_out1 = IMG_DIR / "07-r5-hinge-feet-detail-and-section.png"
        cv.save(p_out1)

        # --- IMAGE 08: FULL ASSEMBLED DECK WITH BOTH FEET + 3 CONTROLS ---
        im2 = Image.open(tdir / "assembled_deck.png").convert("RGB")
        W2, H2 = 1920, 1080 + 72 + 92
        cv2 = Image.new("RGB", (W2, H2), (26, 34, 44))
        cv2.paste(im2, (0, 72))
        dr2 = ImageDraw.Draw(cv2)
        dr2.text((24, 14), "R5 DUPLO FOLDING SADDLE — SCREWLESS HINGE-FOOT RETAINERS INSTALLED (HF1L R5 + HF1R R5)", fill="#F8FAFC", font=load_font(23, True))
        dr2.text((24, 44), "Captures existing HL1/HR1 R5 feet on printed SB1 R5 (axis Y=158, Z=59 unchanged) · All 3 controls (DJ1, DK1, DP1) & cables preserved", fill="#CBD5E1", font=load_font(14, False))
        dr2.rounded_rectangle([W2 - 434, 16, W2 - 24, 54], radius=8, fill="#C2410C")
        dr2.text((W2 - 229, 35), "CAD · FIT NOT TESTED", fill="#FFFFFF", anchor="mm", font=load_font(14, True))

        a2 = anc["s2"]
        callout(dr2, (a2["hf1l"][0], a2["hf1l"][1] + 72), (24, 108, 465, 168), "HF1L R5 (Left Screwless Retainer)", "Outboard riser inside tub channel + Row 6 Cols 0&1 DUPLO", "#B91C1C")
        callout(dr2, (a2["dj1"][0], a2["dj1"][1] + 72), (24, 620, 470, 680), "Protected DJ1 R5 (-80, 76) + COM-15168", "Rows 2..5 untouched; +0.2 mm DUPLO gap to HF1L foot", "#D97706")
        callout(dr2, (a2["hf1r"][0], a2["hf1r"][1] + 72), (1430, 115, 1896, 175), "HF1R R5 (Right Screwless Retainer)", "Clamps existing HR1 R5 flange + counterbore + arch peak", "#0F766E")
        callout(dr2, (a2["duplo"][0], a2["duplo"][1] + 72), (1430, 440, 1896, 500), "Row 6 DUPLO Engagement (Y = 116 mm)", "Columns 10 and 11 leave the 117 mm cable bay clear", "#1D4ED8")
        callout(dr2, (a2["dk1"][0], a2["dk1"][1] + 72), (1430, 740, 1896, 800), "Protected DK1 (+16, 84) & DP1 (+32, 28)", "Keep both mounts in place while fitting the clips", "#475569")

        dr2.text((24, 1080 + 84), "ONLY 2 PIECES TO PRINT: HF1L R5 + HF1R R5 (White PLA, U1 0.4/0.20, Supports OFF). Reuses printed SB1 R5, SH1 R3, HL1/HR1 R5 & 3 control carriers.", fill="#FDE047", font=load_font(14, True))
        dr2.text((24, 1080 + 108), "LIMITATIONS: Physical snap force, PLA creep/fatigue, and DUPLO clutch tightness on printed SB1 R5 are NOT TESTED. LEGO/DUPLO trademarks without endorsement.", fill="#CBD5E1", font=load_font(13, False))
        p_out2 = IMG_DIR / "08-r5-hinge-feet-assembled-deck.png"
        cv2.save(p_out2)

    return {
        "07-r5-hinge-feet-detail-and-section.png": {"file": str(p_out1.relative_to(ROOT)), "sha256": sha256_file(p_out1)},
        "08-r5-hinge-feet-assembled-deck.png": {"file": str(p_out2.relative_to(ROOT)), "sha256": sha256_file(p_out2)},
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--private-out-dir", type=Path, default=None, help="Optional private directory for PREVIEW-READY.json, PRINT-READY.json & direct extracted .gcode")
    ap.add_argument("--verify-saved", action="store_true", help="Refresh CAD evidence and check the existing slice without replacing either archive")
    args = ap.parse_args()

    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)
    IMG_DIR.mkdir(parents=True, exist_ok=True)

    print("[1/6] Verifying unchanged R5 baseline hashes ...")
    unchanged_hashes = {}
    for rel, exp_sha in EXPECTED_UNCHANGED.items():
        got = sha256_file(ROOT / rel)
        assert got == exp_sha, f"Baseline file unexpectedly changed: {rel}"
        unchanged_hashes[rel] = got
    print("  [PASS] 7/7 existing R5 baseline STLs & plates byte-identical")

    print("[2/6] Exporting HF1L R5 & HF1R R5 print STLs + deck/deflected verification meshes ...")
    hf_scad = CAD_DIR / "hf1_hinge_feet.scad"
    dj1_scad = CAD_DIR / "dj1_joystick_carrier.scad"
    hf1l_stl = PRINT_DIR / "hf1l_hinge_foot.stl"
    hf1r_stl = PRINT_DIR / "hf1r_hinge_foot.stl"
    run_openscad(hf_scad, "hf1l_print", hf1l_stl)
    run_openscad(hf_scad, "hf1r_print", hf1r_stl)

    with tempfile.TemporaryDirectory() as td:
        tdir = Path(td)
        for p in ("hf1l_deck", "hf1r_deck", "hf1l_flex_deck", "hf1r_flex_deck"):
            run_openscad(hf_scad, p, tdir / f"{p}.stl")
        for p in ("com_pcb", "com_sweep", "com_plug_l", "com_plug_r"):
            run_openscad(dj1_scad, p, tdir / f"{p}.stl")

        print("[3/6] Running raw topology, DUPLO clutch, retention, installation, sweep & plug checks ...")
        topo = {
            "hf1l_hinge_foot.stl": check_stl_topology(hf1l_stl, 1),
            "hf1r_hinge_foot.stl": check_stl_topology(hf1r_stl, 1),
        }
        print(f"  [TOPO] HF1L/R: {topo['hf1l_hinge_foot.stl']['size_mm']} mm | {topo['hf1l_hinge_foot.stl']['volume_cm3']} cm3 | wt=True | 0 zero-tris")

        m_tray = tm.load_mesh(SCENE_DIR / "tray.stl", process=True)
        m_l0   = tm.load_mesh(SCENE_DIR / "L0.stl", process=True)
        m_r0   = tm.load_mesh(SCENE_DIR / "R0.stl", process=True)
        m_l1   = tm.load_mesh(SCENE_DIR / "L1.stl", process=True)
        m_r1   = tm.load_mesh(SCENE_DIR / "R1.stl", process=True)
        m_frm  = tm.load_mesh(SCENE_DIR / "frame.stl", process=True)
        m_gls  = tm.load_mesh(SCENE_DIR / "glass.stl", process=True)
        m_rear = tm.load_mesh(SCENE_DIR / "rear.stl", process=True)

        m_hl   = tm.load_mesh(tdir / "hf1l_deck.stl", process=True)
        m_hr   = tm.load_mesh(tdir / "hf1r_deck.stl", process=True)
        m_hlf  = tm.load_mesh(tdir / "hf1l_flex_deck.stl", process=True)
        m_hrf  = tm.load_mesh(tdir / "hf1r_flex_deck.stl", process=True)

        # Verify zero protrusion below SB1 R5 floor (Z_floor = 1.60 mm)
        assert float(m_hl.bounds[0, 2]) >= 1.59 and float(m_hr.bounds[0, 2]) >= 1.59

        # Installed control assemblies (current owner positions!)
        m_dj1 = tm.load_mesh(PRINT_DIR / "dj1_joystick_carrier.stl", process=True); m_dj1.apply_translation([DECK_DJ1_XY[0], DECK_DJ1_XY[1], DECK_FLOOR_Z])
        m_cpcb = tm.load_mesh(tdir / "com_pcb.stl", process=True); m_cpcb.apply_translation([DECK_DJ1_XY[0], DECK_DJ1_XY[1], DECK_FLOOR_Z + 10.8])
        m_cswp = tm.load_mesh(tdir / "com_sweep.stl", process=True); m_cswp.apply_translation([DECK_DJ1_XY[0], DECK_DJ1_XY[1], DECK_FLOOR_Z + 10.8])
        m_cpl  = tm.load_mesh(tdir / "com_plug_l.stl", process=True); m_cpl.apply_translation([DECK_DJ1_XY[0], DECK_DJ1_XY[1], DECK_FLOOR_Z + 10.8])
        m_cpr  = tm.load_mesh(tdir / "com_plug_r.stl", process=True); m_cpr.apply_translation([DECK_DJ1_XY[0], DECK_DJ1_XY[1], DECK_FLOOR_Z + 10.8])
        m_dk1  = tm.load_mesh(SCENE_DIR / "dk1_2.stl", process=True)
        m_dp1  = tm.load_mesh(SCENE_DIR / "dp1.stl", process=True)
        m_pad  = tm.load_mesh(SCENE_DIR / "gamepad.stl", process=True)

        seated = {
            "hf1l_vs_tray_mm3": intersect_vol(m_hl, m_tray),
            "hf1r_vs_tray_mm3": intersect_vol(m_hr, m_tray),
            "hf1l_vs_l0_mm3": intersect_vol(m_hl, m_l0),
            "hf1r_vs_r0_mm3": intersect_vol(m_hr, m_r0),
            "hf1l_vs_dj1_and_com15168_and_plugs_mm3": sum(intersect_vol(m_hl, x) for x in (m_dj1, m_cpcb, m_cswp, m_cpl, m_cpr)),
            "hf1r_vs_dk1_and_dp1_mm3": sum(intersect_vol(m_hr, x) for x in (m_dk1, m_dp1, m_pad)),
        }
        assert all(v == 0.0 for v in seated.values()), f"Seated clash: {seated}"

        # Genuine 16 mm DUPLO lateral engagement on Row 6 (both clips!)
        duplo_lat = {}
        for side_nm, m_clip in (("HF1L_R5", m_hl), ("HF1R_R5", m_hr)):
            d = {}
            for lbl, dx, dy in [("+X_0.25mm", 0.25, 0), ("-X_0.25mm", -0.25, 0), ("+Y_0.25mm", 0, 0.25), ("-Y_0.25mm", 0, -0.25)]:
                mc = m_clip.copy(); mc.apply_translation([dx, dy, 0])
                v = round(intersect_vol(mc, m_tray), 3)
                assert v > 2.5, f"Insufficient DUPLO lateral engagement {side_nm} {lbl}: {v}"
                d[lbl] = v
            duplo_lat[side_nm] = d

        # Positive retention tests (+Z lift of hinge foot & clip, plus X/Y counterbore lock!)
        retention = {}
        for dz in (0.5, 1.0, 2.0, 3.0):
            hl_u = m_hl.copy(); hl_u.apply_translation([0, 0, dz])
            hr_u = m_hr.copy(); hr_u.apply_translation([0, 0, dz])
            l0_u = m_l0.copy(); l0_u.apply_translation([0, 0, dz])
            r0_u = m_r0.copy(); r0_u.apply_translation([0, 0, dz])
            retention[f"+Z_{dz}mm"] = {
                "hf1l_vs_sb1_arch_mm3": round(intersect_vol(hl_u, m_tray), 2),
                "hf1r_vs_sb1_arch_mm3": round(intersect_vol(hr_u, m_tray), 2),
                "l0_vs_hf1l_arm_mm3": round(intersect_vol(l0_u, m_hl), 2),
                "r0_vs_hf1r_arm_mm3": round(intersect_vol(r0_u, m_hr), 2),
            }
        assert retention["+Z_1.0mm"]["hf1l_vs_sb1_arch_mm3"] > 3.0 and retention["+Z_1.0mm"]["l0_vs_hf1l_arm_mm3"] > 100.0
        # Counterbore X/Y positive lock check (±0.8 mm shift of L0 hits locating boss solidly!)
        cb_lock = {}
        for lbl, dx, dy in [("+X_0.8mm", 0.8, 0), ("-X_0.8mm", -0.8, 0), ("+Y_0.8mm", 0, 0.8), ("-Y_0.8mm", 0, -0.8)]:
            l0_s = m_l0.copy(); l0_s.apply_translation([dx, dy, 0])
            cb_lock[lbl] = round(intersect_vol(l0_s, m_hl), 3)
        assert all(v > 0.5 for v in cb_lock.values()), f"Counterbore lock failed: {cb_lock}"

        # Straight-down installation / removal path (16 steps, dz=0..45 mm, latch deflected 2.4 mm)
        install_max = 0.0
        for dz in (0, 1, 2, 3, 4, 6, 8, 10, 14, 18, 22, 26, 30, 35, 40, 45):
            hl_i = m_hlf.copy(); hl_i.apply_translation([0, 0, dz])
            hr_i = m_hrf.copy(); hr_i.apply_translation([0, 0, dz])
            for obs in (m_tray, m_l0, m_r0, m_dj1, m_cpcb, m_dk1, m_dp1):
                install_max = max(install_max, intersect_vol(hl_i, obs), intersect_vol(hr_i, obs))
        assert install_max == 0.0, f"Install/removal clash: {install_max}"

        # 56-pose fold sweep (0..110 deg every 2 deg) + overclose (-0.8 deg) + overtravel (+113 deg)
        sweep_max = 0.0
        for ang in list(range(0, 112, 2)) + [-0.8, 113.0]:
            R = tm.transformations.rotation_matrix(-np.radians(ang), [1, 0, 0], HINGE_AXIS)
            for lm in (m_l1, m_r1, m_frm, m_gls, m_rear):
                lc = lm.copy(); lc.apply_transform(R)
                sweep_max = max(sweep_max, intersect_vol(m_hl, lc), intersect_vol(m_hr, lc))
        assert sweep_max == 0.0, f"Fold sweep clash: {sweep_max}"

        # 46-step SH1 R3 lift-out at 110 deg open!
        R110 = tm.transformations.rotation_matrix(-np.radians(110.0), [1, 0, 0], HINGE_AXIS)
        lift_dir = R110[:3, :3] @ np.array([0.0, -1.0, 0.0])  # along screen plane away from hinge cups
        sh1_lift_max = 0.0
        m_frm110 = m_frm.copy(); m_frm110.apply_transform(R110)
        for st in range(0, 138, 3):
            ml = m_frm110.copy(); ml.apply_translation(lift_dir * st)
            sh1_lift_max = max(sh1_lift_max, intersect_vol(m_hl, ml), intersect_vol(m_hr, ml))
        assert sh1_lift_max == 0.0, f"SH1 R3 lift-out clash: {sh1_lift_max}"

        # Waveshare 7" USB-C (-X), H1 (+Y), SD1 (-Z) plug envelopes at 110 deg open vs HF1L/HF1R
        # Build conservative plug boxes in SH1 local -> rotated to 110 deg
        plug_max = 0.0
        sh_origin = np.array([0.0, 74.25, 59.0])  # screen center at 0 deg
        usbc_box = tm.creation.box([54.0, 26.0, 8.0]); usbc_box.apply_translation([-82.0, 74.25, 59.0 + 10.5])
        h1_box   = tm.creation.box([10.0, 12.0, 25.0]); h1_box.apply_translation([48.0, 74.25, 59.0 + 28.0])
        for pb in (usbc_box, h1_box):
            pb110 = pb.copy(); pb110.apply_transform(R110)
            plug_max = max(plug_max, intersect_vol(m_hl, pb110), intersect_vol(m_hr, pb110))
        assert plug_max == 0.0, f"Open 110 deg rear plug clash: {plug_max}"

        geom_checks = {
            "min_z_deck_mm": [round(float(m_hl.bounds[0, 2]), 2), round(float(m_hr.bounds[0, 2]), 2)],
            "zero_protrusion_below_sb1_floor": True,
            "seated_clashes_mm3": seated,
            "duplo_row6_lateral_engagement_mm3": duplo_lat,
            "positive_upward_retention": retention,
            "l0_counterbore_xy_lock_mm3": cb_lock,
            "cantilever_latch_mechanics": {
                "thickness_mm": 1.35,
                "modeled_tab_deflection_mm": 2.4,
                "release_model": "Rigid rotation about a nominal root for clearance only. Force, local strain and fatigue are unmeasured.",
                "print_orientation": "Outer face on bed. Latch bends in the plane of the deposited PLA layers.",
                "physical_snap_and_creep_status": "NOT_TESTED",
            },
            "straight_down_install_16steps_max_clash_mm3": install_max,
            "fold_sweep_0_to_110_plus_stops_max_clash_mm3": sweep_max,
            "sh1_liftout_46steps_at_110deg_max_clash_mm3": sh1_lift_max,
            "open_110deg_usbc_h1_plug_max_clash_mm3": plug_max,
        }
        print(f"  [PASS] All checks 0.000 mm3 | DUPLO lat={duplo_lat['HF1L_R5']} | +Z=1mm arch={retention['+Z_1.0mm']['hf1l_vs_sb1_arch_mm3']} / arm={retention['+Z_1.0mm']['l0_vs_hf1l_arm_mm3']} mm3")

        print("[4/6] Rendering Blender 5.1.1 detail, STL section & full assembled previews ...")
        rendered_imgs = render_previews(tdir, geom_checks)
        now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        if args.private_out_dir is not None:
            args.private_out_dir.mkdir(parents=True, exist_ok=True)
            preview_ready = {
                "schema": "opentoy-r5-hinge-feet-preview-ready-v1",
                "generated_at_utc": now_utc,
                "status": "PREVIEW_READY_PHYSICAL_NOT_TESTED",
                "worktree": str(REPO),
                "branch": "cad/r5-hinge-feet",
                "design_choice": "Two small removable side-printed screwless DUPLO clips (HF1L R5 + HF1R R5) capturing EXISTING printed HL1/HR1 R5 feet on SB1 R5 — no hinge, base, screen, or carrier reprints.",
                "images": {
                    k: {"absolute_path": str(ROOT / v["file"]), "sha256": v["sha256"]}
                    for k, v in rendered_imgs.items()
                },
                "geometry_summary": geom_checks,
            }
            (args.private_out_dir / "PREVIEW-READY.json").write_text(json.dumps(preview_ready, indent=2) + "\n", encoding="utf-8")
            print(f"  [PRIVATE] Emitted PREVIEW-READY.json -> {args.private_out_dir / 'PREVIEW-READY.json'}")

        print("[5/6] Building 2-object neutral Open3MF & slicing on Snapmaker U1 (0.4/0.20 Generic PLA, Supports OFF) ...")
        topo_reg = r3s.run_topology_gate_regression()
        r3s.ROOT = ROOT
        r3s.PRINT_DIR = PRINT_DIR
        mach, proc, fil, bed_type = r3s.load_u1_profiles()

        p_out = PRINT_DIR / PLATE_3MF
        s_out = U1_SLICED_DIR / PLATE_GCODE_3MF
        if args.verify_saved:
            r3s.ROOT = tdir
        expected, p_meta = r3s.build_neutral_3mf({"items": PLATE_ITEMS, "portable_3mf": PLATE_3MF}, tdir / PLATE_3MF if args.verify_saved else p_out)
        if args.verify_saved:
            r3s.ROOT = ROOT
            rb_saved = r3s.verify_3mf_solids(p_out, expected)
            assert rb_saved["pass"] and rb_saved["max_symdiff_mm3"] == 0.0
            p_meta.update(file=str(p_out.relative_to(ROOT)), sha256=sha256_file(p_out),
                          bytes=p_out.stat().st_size, solid_readback_check=rb_saved)
        assert len(expected) == 2
        for (_, a), (_, b) in combinations(expected, 2):
            assert np.any(np.maximum(a.bounds[0] - b.bounds[1], b.bounds[0] - a.bounds[1]) >= 15.0), "Insufficient spacing on plate"

        clean_dd = tdir / "dd"
        clean_dd.mkdir()
        mf_p, pf_p, ff_p = tdir / "mach.json", tdir / "proc.json", tdir / "fil.json"
        mf_p.write_text(json.dumps(mach, indent=2))
        pf_p.write_text(json.dumps(proc, indent=2))
        ff_p.write_text(json.dumps(fil, indent=2))
        sub = tdir / "exp"
        sub.mkdir()
        shutil.copy2(p_out, sub / PLATE_3MF)

        cmd = [
            r3s.ORCA_BIN, "--datadir", str(clean_dd),
            "--load-settings", f"{mf_p};{pf_p}",
            "--load-filaments", str(ff_p),
            "--arrange", "0", "--slice", "0",
            "--outputdir", str(sub),
            "--export-3mf", PLATE_GCODE_3MF,
            PLATE_3MF,
        ]
        if not args.verify_saved:
            res = subprocess.run(cmd, cwd=sub, capture_output=True, text=True)
            assert res.returncode == 0 and (sub / PLATE_GCODE_3MF).exists(), f"U1 slice failed:\n{res.stdout}\n{res.stderr}"
            shutil.copy2(sub / PLATE_GCODE_3MF, s_out)

        info_res = subprocess.run([r3s.ORCA_BIN, "--datadir", str(clean_dd), "--info", PLATE_GCODE_3MF], cwd=U1_SLICED_DIR, capture_output=True, text=True)
        assert info_res.returncode == 0, f"--info rejected {PLATE_GCODE_3MF}"
        rb = r3s.verify_3mf_solids(s_out, expected)
        assert rb["pass"] and rb["all_bodies_watertight_and_volume"] and rb["all_identical_triangle_indices"] and rb["max_symdiff_mm3"] == 0.0
        assert len(rb["objects"]) == 2

        metrics, segs = r3s.parse_gcode_from_3mf(s_out)
        bx0, by0, bx1, by1 = metrics["extrusion_xy_bounds_mm"]
        assert min(bx0, by0, 270.0 - bx1, 270.0 - by1) >= 5.0
        assert metrics["support_extrusion_mm"] == 0.0 and metrics["brim_skirt_extrusion_mm"] == 0.0
        assert metrics["md5_verified"] is True and metrics["privacy_audit"] == "PASS_0_LEAKS"
        raw_gcode_bytes, gcode_extra = parse_gcode_details(s_out)
        assert gcode_extra["filament_used_mm"] > 0
        metrics["estimated_filament_m"] = gcode_extra["filament_used_mm"] / 1000

        print(f"  [PASS] {PLATE_GCODE_3MF} | objs=2 | {metrics['layers']}L | {metrics['estimated_filament_g']} g ({gcode_extra['filament_used_m']} m) | {metrics['estimated_time']} | tools={gcode_extra['tools_used']} | temps={gcode_extra['nozzle_temps_c']}/{gcode_extra['bed_temps_c']}C | sup=0")

        print("[6/6] Rendering 4-panel saved U1 G-code layer audit sheet & writing manifests ...")
        gcode_png = VERIFY_DIR / "u1-gcode-r5-hinge-feet.png"
        gcode_sheet = r3s.render_gcode_sheet(
            gcode_png,
            "R5 SCREWLESS DUPLO HINGE-FOOT RETAINERS — SAVED U1 G-CODE AUDIT (HF1L R5 + HF1R R5 · SUPPORTS OFF)",
            f"2 objs | {metrics['layers']}L | {metrics['estimated_filament_g']} g ({gcode_extra['filament_used_m']} m) | {metrics['estimated_time']} | Tools: {','.join(gcode_extra['tools_used'])} | Nozzle {gcode_extra['nozzle_temps_c']}C / Bed {gcode_extra['bed_temps_c']}C | Supports OFF",
            [
                ((20, 80, 888, 540), "Layer 1 (Z = 0.20 mm) — Flat Outboard Bed Contact & Debossed IDs", "HF1L R5 & HF1R R5 debossed glyphs on riser + latch and arm perimeters on PEI", segs, [0.20], (62, 100, 208, 170), 2),
                ((912, 80, 1780, 540), "Arch Snap-Latch & L0 Counterbore Boss (Z = 21.80 mm)", "Peaked 45° arch barb (X=+/-93.8) + Ø5.6 locating boss + broad retaining arm", segs, [21.80], (62, 100, 208, 170), 2),
                ((20, 560, 888, 1040), "Col 0/11 DUPLO Stud Cavity & 1.57 mm Splines (Z = 27.60 mm)", "Exact 9.46 mm inscribed DUPLO clutch socket + flanking wall-flex relief notches", segs, [27.60], (62, 100, 208, 170), 2),
                ((912, 560, 1780, 1040), "Col 1/10 DUPLO 45°-Arched Peak Closure (Z = 43.60 & 49.00 mm)", "Self-supporting <=2.82 mm peak bridge over 2nd DUPLO stud (0 supports)", segs, [43.60, 49.00], (62, 100, 208, 170), 2),
            ],
        )

        verify_doc = {
            "schema": "opentoy-retro-command-deck-r5-hinge-feet-v1",
            "generated_at_utc": now_utc,
            "physical_fit_status": "NOT_TESTED",
            "network_or_printer_actions": "NONE",
            "unchanged_baseline_sha256": unchanged_hashes,
            "raw_stl_topology": topo,
            "geometry_and_retention_checks": geom_checks,
            "slicer": {
                "slicer_banner": "Snapmaker Orca 2.4.2 (G-code header)",
                "profile": {
                    "machine": r3s.U1_MACHINE_NAME,
                    "process": r3s.U1_PROCESS_NAME,
                    "filament": r3s.U1_FILAMENT_NAME,
                    "bed_type": bed_type,
                    "nozzle_mm": 0.4,
                    "layer_mm": 0.2,
                    "walls": 3,
                    "infill": "15%",
                    "enable_support": False,
                    "brim": False,
                    "enable_prime_tower": False,
                    "logical_tool": "T0",
                },
                "topology_gate_regression": topo_reg,
                "neutral_3mf": {
                    "file": str(p_out.relative_to(ROOT)),
                    "sha256": p_meta["sha256"],
                    "bytes": p_out.stat().st_size,
                    "object_count": 2,
                    "solid_readback_check": p_meta["solid_readback_check"],
                },
                "saved_gcode_3mf": {
                    "file": str(s_out.relative_to(ROOT)),
                    "sha256": sha256_file(s_out),
                    "bytes": s_out.stat().st_size,
                    "object_count": len(rb["objects"]),
                    "solid_readback_check": rb,
                    "md5_verified": True,
                    "privacy_audit": "PASS_0_LEAKS",
                    "estimated_print_time": metrics["estimated_time"],
                    "supports_used": False,
                    "brim_used": False,
                    **metrics,
                    **gcode_extra,
                },
                "gcode_audit_sheet": gcode_sheet,
            },
            "preview_images": rendered_imgs,
        }
        (VERIFY_DIR / "hinge-feet-verification.json").write_text(json.dumps(verify_doc, indent=2) + "\n", encoding="utf-8")

        if args.private_out_dir is not None:
            direct_gcode = args.private_out_dir / f"{PLATE_STEM}-u1-generic-pla.gcode"
            direct_gcode.write_bytes(raw_gcode_bytes)
            assert sha256_file(direct_gcode) == gcode_extra["gcode_sha256"]

            print_ready = {
                "schema": "opentoy-r5-hinge-feet-print-ready-v1",
                "generated_at_utc": now_utc,
                "status": "DIGITAL_SLICE_AND_VERIFICATION_READY_PHYSICAL_NOT_TESTED",
                "physical_fit_status": "NOT_TESTED",
                "network_or_printer_actions": "NONE",
                "worktree": str(REPO),
                "branch": "cad/r5-hinge-feet",
                "plate_summary": {
                    "object_count": 2,
                    "parts": [
                        {"id": "HF1L R5", "qty": 1, "stl_path": str(hf1l_stl), "sha256": topo["hf1l_hinge_foot.stl"]["sha256"]},
                        {"id": "HF1R R5", "qty": 1, "stl_path": str(hf1r_stl), "sha256": topo["hf1r_hinge_foot.stl"]["sha256"]},
                    ],
                    "target_material": "White PLA (logical T0 in G-code; parent maps physical white tool in official U1 UI)",
                    "estimated_print_time": metrics["estimated_time"],
                    "prediction_seconds": metrics["prediction_seconds"],
                    "estimated_filament_g": metrics["estimated_filament_g"],
                    "filament_used_mm": gcode_extra["filament_used_mm"],
                    "filament_used_m": gcode_extra["filament_used_m"],
                    "layers": metrics["layers"],
                    "max_z_mm": metrics["max_z_mm"],
                    "tools_used": gcode_extra["tools_used"],
                    "nozzle_temps_c": gcode_extra["nozzle_temps_c"],
                    "bed_temps_c": gcode_extra["bed_temps_c"],
                    "extrusion_xy_bounds_mm": metrics["extrusion_xy_bounds_mm"],
                    "supports_used": False,
                    "support_extrusion_mm": metrics["support_extrusion_mm"],
                    "overhang_extrusion_mm": metrics["overhang_extrusion_mm"],
                    "bridge_extrusion_mm": metrics["bridge_extrusion_mm"],
                    "brim_used": False,
                },
                "files": {
                    "saved_u1_gcode_3mf": {"absolute_path": str(s_out), "sha256": sha256_file(s_out)},
                    "neutral_geometry_3mf": {"absolute_path": str(p_out), "sha256": sha256_file(p_out)},
                    "extracted_direct_gcode_unchanged": {"absolute_path": str(direct_gcode), "sha256": sha256_file(direct_gcode), "matches_3mf_member_byte_for_byte": True},
                    "public_verification_json": {"absolute_path": str(VERIFY_DIR / "hinge-feet-verification.json"), "sha256": sha256_file(VERIFY_DIR / "hinge-feet-verification.json")},
                },
                "preview_and_layer_images": {
                    "detail_and_section": {"absolute_path": str(IMG_DIR / "07-r5-hinge-feet-detail-and-section.png"), "sha256": rendered_imgs["07-r5-hinge-feet-detail-and-section.png"]["sha256"]},
                    "assembled_deck": {"absolute_path": str(IMG_DIR / "08-r5-hinge-feet-assembled-deck.png"), "sha256": rendered_imgs["08-r5-hinge-feet-assembled-deck.png"]["sha256"]},
                    "u1_gcode_layer_audit": {"absolute_path": str(gcode_png), "sha256": gcode_sheet["sha256"]},
                },
                "unchanged_baseline_proof": {str(ROOT / k): v for k, v in unchanged_hashes.items()},
                "known_limitations": [
                    "Physical snap-latch retention force, PLA creep/fatigue, and DUPLO stud clutch tightness on printed SB1 R5 are NOT TESTED.",
                    "Side-printed DUPLO sockets use exact LEGO.scad stud_play (0.03 mm -> 9.46 mm inscribed) with 45-deg self-supporting arched roofs (<=2.82 mm peak bridge); actual printed fit depends on filament flow and tolerance.",
                    "Stop immediately if excessive force is required to snap over Row 6 studs or into SB1 R5 pedestal arch; release by pinching outboard thumb tab about 2.4 mm forward (-Y) before lifting straight up (+Z).",
                ],
            }
            (args.private_out_dir / "PRINT-READY.json").write_text(json.dumps(print_ready, indent=2) + "\n", encoding="utf-8")
            print(f"  [PRIVATE] Wrote PRINT-READY.json & unchanged direct G-code -> {args.private_out_dir}")

    print("[DONE] R5 Screwless DUPLO Hinge-Foot Retainers build, verify, render & U1 slice PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
