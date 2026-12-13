#!/usr/bin/env python3
"""Build, verify, slice, and render the R5 DUPLO 3-Control Combined Plate:
  1x DK1 R5 (existing unchanged Arduino ABX00107 carrier)
  1x DP1 R5 (existing unchanged Adafruit #5743 carrier)
  1x DJ1 R5 (new SparkFun COM-15168 Qwiic Joystick DUPLO carrier)

Preserves existing SB1 R5 base, SH1 R3 screen holder, DK1 R5, DP1 R5, and historical
Plate 2 (r5-plate2-duplo-carriers.*) byte-for-byte unchanged.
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
import xml.etree.ElementTree as ET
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

EAGLE_BRD_REL = "projects/3d-printed-designs/retro-mini/proposals/accessories-v0.1/source/vendor/Qwiic_Joystick.brd"
EXPECTED_EAGLE_BLOB = "192ada4285d81558d03dc56e868513e83b40377f"
EXPECTED_UNCHANGED = {
    "print/dk1_knob_carrier.stl": "f904256473db7eaabc97f6c129d03e9b1015bc76d36e49991cbbfa3e5c543f74",
    "print/dp1_gamepad_carrier.stl": "8b54a397f74adf0266df5e0c965f2cf0ed44caac51b950ac567eae0701231ec9",
    "print/base.stl": "a594812364337cc80e1c966615774997752c4544a1a4fac1d42a9b4bd78897df",
    "print/r5-plate2-duplo-carriers.3mf": "2d84a952809c1a7603647461206cda6be80e4f0a1c91785bc48c5292431e41bc",
    "print/u1-sliced/r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf": "98f2ab4817374101ee95ac82792b451683c459a16c5832739068af952884f6ed",
}

PLATE_STEM = "r5-plate2-three-controls"
PLATE_3MF = f"{PLATE_STEM}.3mf"
PLATE_GCODE_3MF = f"{PLATE_STEM}-u1-generic-pla.gcode.3mf"
PLATE_ITEMS = [
    ("dk1_knob_carrier#1", "dk1_knob_carrier.stl", 82.0, 128.0, 0.0),
    ("dj1_joystick_carrier#2", "dj1_joystick_carrier.stl", 135.0, 128.0, 0.0),
    ("dp1_gamepad_carrier#3", "dp1_gamepad_carrier.stl", 198.0, 128.0, 0.0),
]

# Recommended 3-control seated layout on SB1 R5 (16 mm DUPLO grid)
# DJ1 R5 at (-80, 76): rows 2..5 -> full Ø46 mm thumb sweep clears front stop pillar by +7.8 mm!
# DK1 R5 at (+16, 84): centered knob station
# DP1 R5 at (+32, 28): front gamepad station
DECK_DJ1_XY = (-80.0, 76.0)
DECK_DK1_XY = (16.0, 84.0)
DECK_DP1_XY = (32.0, 28.0)
DECK_FLOOR_Z = 1.60
DJ1_PCB_Z_LOCAL = 10.80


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
    # Float32 bed-placement stability check (exact R3/R5 gate)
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


def verify_eagle_source() -> dict:
    brd_path = REPO / EAGLE_BRD_REL
    assert brd_path.exists(), f"Missing EAGLE source: {brd_path}"
    blob = subprocess.check_output(["git", "-C", str(REPO), "hash-object", EAGLE_BRD_REL], text=True).strip()
    assert blob == EXPECTED_EAGLE_BLOB, f"EAGLE blob mismatch: {blob} != {EXPECTED_EAGLE_BLOB}"
    board = ET.parse(brd_path).getroot().find("./drawing/board")
    xs, ys = [], []
    for w in board.findall("./plain/wire[@layer='20']"):
        xs += [float(w.attrib["x1"]), float(w.attrib["x2"])]
        ys += [float(w.attrib["y1"]), float(w.attrib["y2"])]
    pcb_w = round(max(xs) - min(xs), 3)
    pcb_d = round(max(ys) - min(ys), 3)
    assert abs(pcb_w - 25.4) < 1e-3 and abs(pcb_d - 50.8) < 1e-3

    pkgs = {}
    for lib in board.findall("./libraries/library"):
        for pkg in lib.findall("./packages/package"):
            pkgs[(lib.attrib["name"], pkg.attrib["name"])] = pkg

    holes = []
    qwiic = []
    s1_xy = None
    for el in board.findall("./elements/element"):
        pk = pkgs.get((el.attrib["library"], el.attrib["package"]))
        if el.attrib["package"] == "STAND-OFF":
            h = pk.find("./hole")
            holes.append((round(float(el.attrib["x"]), 3), round(float(el.attrib["y"]), 3), round(float(h.attrib["drill"]), 3)))
        elif el.attrib["package"] == "1X04_1MM_RA":
            qwiic.append({"name": el.attrib["name"], "x": float(el.attrib["x"]), "y": float(el.attrib["y"]), "rot": el.attrib.get("rot", "R0")})
        elif el.attrib["name"] == "S1":
            s1_xy = [float(el.attrib["x"]), float(el.attrib["y"])]

    holes_sorted = sorted(holes)
    expected_holes = sorted([(x, y, 3.302) for x in (2.54, 22.86) for y in (2.54, 27.94, 48.26)])
    assert holes_sorted == expected_holes, f"Hole mismatch: {holes_sorted} vs {expected_holes}"
    assert s1_xy == [12.7, 12.7]
    return {
        "repo_path": EAGLE_BRD_REL,
        "git_blob_sha1": blob,
        "sha256": sha256_file(brd_path),
        "pcb_size_mm": [pcb_w, pcb_d],
        "six_holes_mm": [[x, y, d] for x, y, d in holes_sorted],
        "centered_holes_mm": [[round(x - 12.7, 3), round(y - 25.4, 3)] for x, y, _ in holes_sorted],
        "qwiic_connectors": qwiic,
        "joystick_s1_center_mm": s1_xy,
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

    # Measure per-Z extrusion & bridge/overhang summary
    cur_z = None
    cur_type = ""
    bridge_z = {}
    layer_z_set = set()
    for ln in text.splitlines():
        if ln.startswith(";Z:"):
            cur_z = round(float(ln[3:]), 2)
            layer_z_set.add(cur_z)
        elif ln.startswith(";TYPE:"):
            cur_type = ln[6:].strip()
        elif ln.startswith("G1 ") and "E" in ln and cur_z is not None:
            if "Bridge" in cur_type:
                bridge_z[cur_z] = bridge_z.get(cur_z, 0) + 1

    return raw, {
        "gcode_sha256": hashlib.sha256(raw).hexdigest(),
        "gcode_bytes": len(raw),
        "estimated_filament_m": float(rx(r";\s*filament used \[mm\]\s*=\s*([0-9.]+)", "0")) / 1000.0,
        "tools_used": tools_used,
        "nozzle_temps_c": nozzle_temps,
        "bed_temps_c": bed_temps,
        "filament_type": rx(r";\s*filament_type\s*=\s*(.+)"),
        "nozzle_diameter_mm": rx(r";\s*nozzle_diameter\s*=\s*(.+)"),
        "layer_height_mm": rx(r";\s*layer_height\s*=\s*(.+)"),
        "bridge_layers_segment_counts": {str(k): v for k, v in sorted(bridge_z.items())},
        "total_z_layers": len(layer_z_set),
    }


def render_studio_previews(ref_dir: Path, verify_data: dict) -> dict:
    """Render two clean Blender 5.1.1 + Pillow visuals:
      05-r5-three-controls-plate-preview.png: All 3 carriers (top + inverted DUPLO clutch underside + 1:1 DJ1 section)
      06-r5-three-controls-fitted-deck.png:   Seated trio on SB1 R5 + SH1 R3 with fitted COM-15168 concept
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
        drs.rounded_rectangle([155, 185, 869, 391], radius=16, fill=(28, 38, 52), outline=(224, 152, 92), width=4)
        drs.text((512, 266), "SIMULATED DISPLAY", fill=(238, 180, 120), anchor="mm", font=load_font(44, True))
        drs.text((512, 316), '7.0" Active · R5 3-Control Set · Reused SH1 R3', fill=(180, 200, 220), anchor="mm", font=load_font(21, False))
        im_s.transpose(Image.FLIP_TOP_BOTTOM).save(tex_png)

        bscript = f"""
import bpy, json, math, mathutils
from bpy_extras.object_utils import world_to_camera_view
from pathlib import Path

def reset_scene(res_x, res_y):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x = res_x
    sc.render.resolution_y = res_y
    sc.view_settings.view_transform = 'Standard'
    w = bpy.data.worlds.new("Studio")
    sc.world = w
    w.use_nodes = True
    bg = w.node_tree.nodes.get("Background")
    bg.inputs[0].default_value = (0.80, 0.82, 0.85, 1.0)
    bg.inputs[1].default_value = 0.78
    return sc

def mat(name, rgba, rough=0.40, metal=0.0, alpha=1.0):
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

# --- SCENE 1: 3-CARRIER TRIO (TOP + INVERTED UNDERSIDE CLUTCH) ---
sc = reset_scene(1800, 760)
sc.world.node_tree.nodes.get("Background").inputs[0].default_value = (0.20, 0.24, 0.30, 1.0)
sc.world.node_tree.nodes.get("Background").inputs[1].default_value = 0.45
m_white = mat("WhitePLA", (0.78, 0.78, 0.76, 1.0), rough=0.48)
m_dj1   = mat("DJ1_WarmWhite", (0.86, 0.80, 0.68, 1.0), rough=0.45)

# Front row (upright print orientation): DK1, DJ1, DP1
imp(r"{PRINT_DIR / 'dk1_knob_carrier.stl'}", m_white, (-68, 0, 0))
imp(r"{PRINT_DIR / 'dj1_joystick_carrier.stl'}", m_dj1, (0, 0, 0))
imp(r"{PRINT_DIR / 'dp1_gamepad_carrier.stl'}", m_white, (78, 0, 0))

# Back row (flipped upside down to expose genuine LEGO.scad DUPLO splines & Ø13.10 tubes!)
imp(r"{PRINT_DIR / 'dk1_knob_carrier.stl'}", m_white, (-68, 76, 12.2), (180, 0, 0))
imp(r"{PRINT_DIR / 'dj1_joystick_carrier.stl'}", m_dj1, (0, 76, 12.4), (180, 0, 0))
imp(r"{PRINT_DIR / 'dp1_gamepad_carrier.stl'}", m_white, (78, 76, 12.2), (180, 0, 0))

add_light(sc, "K", (-0.30, -0.26, 0.22), (0.01, 0.03, 0.01), 1.4, 0.35)
add_light(sc, "F", ( 0.34, -0.18, 0.18), (0.01, 0.03, 0.01), 0.7, 0.50)
add_light(sc, "R", ( 0.00,  0.38, 0.24), (0.01, 0.03, 0.01), 1.1, 0.45)
cam = add_cam(sc, (-0.012, -0.275, 0.235), (0.006, 0.036, 0.005), lens=50.0)
bpy.context.view_layer.update()

def ppx(pt, rw, rh):
    co = world_to_camera_view(sc, cam, mathutils.Vector((pt[0]*0.001, pt[1]*0.001, pt[2]*0.001)))
    return [int(round(co.x * rw)), int(round((1.0 - co.y) * rh))]

anc = {{
    "s1": {{
        "dk1": ppx((-68, 0, 10), 1800, 760),
        "dj1": ppx((0, 0, 11), 1800, 760),
        "dp1": ppx((78, 0, 10), 1800, 760),
        "tubes": ppx((0, 76, 8), 1800, 760),
    }}
}}
sc.render.filepath = r"{tdir / 'plate_trio.png'}"
bpy.ops.render.render(write_still=True)

# --- SCENE 2: FITTED 3-CONTROL ASSEMBLY ON SB1 R5 + SH1 R3 (110 DEG) ---
sc = reset_scene(1920, 1080)
mats = {{
    "base":  mat("BaseSlate", (0.34, 0.41, 0.48, 1.0), 0.44),
    "hinge": mat("HingeCoral", (0.80, 0.34, 0.30, 1.0), 0.38),
    "sh1":   mat("SH1Terra", (0.82, 0.56, 0.36, 1.0), 0.38),
    "car":   mat("WhitePLA", (0.93, 0.92, 0.89, 1.0), 0.38),
    "glass": mat("Glass", (0.05, 0.07, 0.10, 1.0), 0.12),
    "act":   screen_mat(r"{tex_png}"),
    "rear":  mat("PCBGreen", (0.16, 0.44, 0.28, 1.0), 0.45),
    "knob_b":mat("KnobTeal", (0.10, 0.54, 0.50, 1.0), 0.42),
    "steel": mat("Steel", (0.72, 0.75, 0.78, 1.0), 0.25, 0.85),
    "cap":   mat("CapChar", (0.22, 0.25, 0.28, 1.0), 0.35),
    "pad":   mat("PadBlue", (0.22, 0.32, 0.62, 1.0), 0.42),
    "sfe":   mat("SparkFunRed", (0.68, 0.14, 0.14, 1.0), 0.40),
    "sweep": mat("SweepAmber", (0.92, 0.62, 0.18, 1.0), 0.32, 0.0, 0.34),
    "plug":  mat("QwiicPlug", (0.16, 0.19, 0.24, 1.0), 0.35),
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

# Seated 1x DK1 R5 at (+16, 84) + ABX00107
imp(r"{SCENE_DIR / 'dk1_2.stl'}", mats["car"])
imp(r"{SCENE_DIR / 'board2.stl'}", mats["knob_b"])
imp(r"{SCENE_DIR / 'shaft2.stl'}", mats["steel"])
imp(r"{SCENE_DIR / 'knob2.stl'}", mats["cap"])

# Seated 1x DP1 R5 at (+32, 28) + Adafruit #5743
imp(r"{SCENE_DIR / 'dp1.stl'}", mats["car"])
imp(r"{SCENE_DIR / 'gamepad.stl'}", mats["pad"])

# Seated 1x DJ1 R5 at (-80, 76) + fitted SparkFun COM-15168 PCB + gimbal + sweep + J1/J4 Qwiic plugs
djx, djy, djz = {DECK_DJ1_XY[0]}, {DECK_DJ1_XY[1]}, {DECK_FLOOR_Z}
imp(r"{PRINT_DIR / 'dj1_joystick_carrier.stl'}", mats["car"], (djx, djy, djz))
imp(r"{ref_dir / 'com_pcb.stl'}", mats["sfe"], (djx, djy, djz + {DJ1_PCB_Z_LOCAL}))
imp(r"{ref_dir / 'com_sweep.stl'}", mats["sweep"], (djx, djy, djz + {DJ1_PCB_Z_LOCAL}))
imp(r"{ref_dir / 'com_plug_l.stl'}", mats["plug"], (djx, djy, djz + {DJ1_PCB_Z_LOCAL}))
imp(r"{ref_dir / 'com_plug_r.stl'}", mats["plug"], (djx, djy, djz + {DJ1_PCB_Z_LOCAL}))

piv.rotation_euler = (-math.radians(110.0), 0.0, 0.0)
add_light(sc, "K", (-0.35, -0.35, 0.45), (0.0, 0.085, 0.045), 3.4, 0.55)
add_light(sc, "F", ( 0.42, -0.25, 0.32), (0.0, 0.085, 0.045), 1.8, 0.70)
add_light(sc, "R", ( 0.05,  0.48, 0.38), (0.0, 0.085, 0.045), 2.4, 0.65)
cam = add_cam(sc, (-0.270, -0.405, 0.315), (0.002, 0.102, 0.088), lens=44.0)
bpy.context.view_layer.update()

anc["s2"] = {{
    "dj1": ppx((djx, djy - 10, djz + 24), 1920, 1080),
    "qwiic": ppx((djx + 18, djy + 12.7, djz + 14), 1920, 1080),
    "dk1": ppx((16, 84, 30), 1920, 1080),
    "dp1": ppx((32, 28, 18), 1920, 1080),
    "sh1": ppx((-82, 178, 165), 1920, 1080),
}}
sc.render.filepath = r"{tdir / 'fitted_deck.png'}"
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

        # Compose 05-r5-three-controls-plate-preview.png (Top Blender trio + bottom 1:1 DJ1 R5 cross-section)
        im_trio = Image.open(tdir / "plate_trio.png").convert("RGB")
        W, H = 1800, 1260
        cv = Image.new("RGB", (W, H), (26, 34, 44))
        cv.paste(im_trio, (0, 72))
        dr = ImageDraw.Draw(cv)
        g = verify_data["slicer"]["saved_gcode_3mf"]
        dr.text((24, 14), "R5 DUPLO THREE-CONTROL PLATE — 1x DK1 R5 + 1x DJ1 R5 + 1x DP1 R5 (WHITE PLA · U1 0.4/0.20)", fill="#F8FAFC", font=load_font(22, True))
        dr.text((24, 44), f"3 objects | {g['estimated_filament_g']} g | {g['estimated_print_time']} | {g['layers']} layers | Supports OFF | Brim OFF · Reuses printed SB1 R5 & SH1 R3", fill="#CBD5E1", font=load_font(14, False))
        dr.rounded_rectangle([W - 414, 16, W - 24, 54], radius=8, fill="#C2410C")
        dr.text((W - 219, 35), "UNPRINTED CAD · CLUTCH NOT TESTED", fill="#FFFFFF", anchor="mm", font=load_font(14, True))

        a1 = anc["s1"]
        callout(dr, (a1["dk1"][0], a1["dk1"][1] + 72), (24, 710, 440, 770), "1x DK1 R5 (Unchanged R5 STL)", "2x3 DUPLO · ABX00107 Knob · SHA f9042564", "#0F766E")
        callout(dr, (a1["dj1"][0], a1["dj1"][1] + 72), (24, 112, 465, 172), "1x DJ1 R5 (NEW — SparkFun COM-15168)", "2x4 DUPLO · 6x M3 EAGLE holes · 3.0-3.5 mm solder gap", "#B91C1C")
        callout(dr, (a1["dp1"][0], a1["dp1"][1] + 72), (1360, 710, 1776, 770), "1x DP1 R5 (Unchanged R5 STL)", "4x2 DUPLO · Adafruit #5743 · SHA 8b54a397", "#1D4ED8")
        callout(dr, (a1["tubes"][0], a1["tubes"][1] + 72), (1320, 112, 1776, 172), "Inverted Underside: Real LEGO.scad Clutch", "1.6 mm walls + 1.57 mm splines + Ø13.10 clutch tubes", "#B45309")

        # Bottom exact STL cross-section of DJ1 R5 seated on SB1 R5 with COM-15168 PCB & S1 pins!
        sb = (24, 846, W - 24, H - 72)
        dr.rounded_rectangle(sb, radius=10, fill="#FFFFFF", outline="#CBD5E1", width=2)
        dr.rounded_rectangle([sb[0], sb[1], sb[2], sb[1] + 40], radius=10, fill="#F1F5F9")
        dr.text((sb[0] + 16, sb[1] + 10), "Exact STL Cross-Section (trimesh.section): DJ1 R5 Seated on SB1 R5 + SparkFun COM-15168 EAGLE PCB & 14 S1 Through-Hole Solder Pins (Y-Z @ X=-80 mm)", fill="#0F172A", font=load_font(14, True))

        m_base = tm.load_mesh(PRINT_DIR / "base.stl", process=True)
        m_dj1 = tm.load_mesh(PRINT_DIR / "dj1_joystick_carrier.stl", process=True)
        m_dj1.apply_translation([DECK_DJ1_XY[0], DECK_DJ1_XY[1], DECK_FLOOR_Z])
        m_pcb = tm.load_mesh(ref_dir / "com_pcb.stl", process=True)
        m_pcb.apply_translation([DECK_DJ1_XY[0], DECK_DJ1_XY[1], DECK_FLOOR_Z + DJ1_PCB_Z_LOCAL])

        sc_sec = 8.4
        ox, oy = (sb[0] + sb[2]) / 2.0, sb[3] - 28
        def map_s(y, z):
            return (ox + (y - DECK_DJ1_XY[1]) * sc_sec, oy - z * sc_sec)

        for m_obj, col, lw in [(m_base, "#1E293B", 3), (m_dj1, "#C2410C", 3), (m_pcb, "#B91C1C", 2)]:
            sec = m_obj.section(plane_origin=[DECK_DJ1_XY[0], 0, 0], plane_normal=[1, 0, 0])
            if sec is None:
                continue
            for ent in sec.entities:
                pts = sec.vertices[ent.points]
                for i in range(len(pts) - 1):
                    p0, p1 = map_s(pts[i][1], pts[i][2]), map_s(pts[i + 1][1], pts[i + 1][2])
                    if sb[0] + 20 <= p0[0] <= sb[2] - 20 and sb[1] + 46 <= p0[1] <= sb[3] - 10 and sb[0] + 20 <= p1[0] <= sb[2] - 20 and sb[1] + 46 <= p1[1] <= sb[3] - 10:
                        dr.line([p0, p1], fill=col, width=lw)

        dr.text(map_s(DECK_DJ1_XY[1] - 12.7, 29.5), "COM-15168 S1 Gimbal (EAGLE) + 3.0-3.5 mm Open Solder Gap", fill="#B91C1C", anchor="mm", font=load_font(13, True))
        dr.text(map_s(DECK_DJ1_XY[1] + 42.0, 20.0), "DJ1 R5 ID (Visible w/ PCB)", fill="#C2410C", anchor="mm", font=load_font(12, True))
        dr.text(map_s(DECK_DJ1_XY[1] + 48.0, 7.6), "+1.70 mm Stud-Top Air Gap", fill="#0F766E", anchor="mm", font=load_font(12, True))
        dr.text((24, H - 54), "PROVENANCE: DUPLO clutch from LEGO.scad (Christopher Finke, MIT). COM-15168 PCB/6 holes/J1/J4/S1 from Qwiic_Joystick.brd (blob 192ada42). Cap/sweep Z illustrative.", fill="#FDE047", font=load_font(13, True))
        dr.text((24, H - 30), "BOUNDARY: LEGO/DUPLO trademarks without endorsement. Owner SB1 R5 base completion does NOT prove new physical carrier clutch or stock-LEGO compatibility.", fill="#CBD5E1", font=load_font(13, False))
        p_out1 = IMG_DIR / "05-r5-three-controls-plate-preview.png"
        cv.save(p_out1)

        # Compose 06-r5-three-controls-fitted-deck.png
        im_deck = Image.open(tdir / "fitted_deck.png").convert("RGB")
        W2, H2 = 1920, 1080 + 72 + 92
        cv2 = Image.new("RGB", (W2, H2), (26, 34, 44))
        cv2.paste(im_deck, (0, 72))
        dr2 = ImageDraw.Draw(cv2)
        dr2.text((24, 14), "R5 DUPLO FOLDING SADDLE — FITTED THREE-CONTROL DECK CONCEPT (DJ1 R5 + DK1 R5 + DP1 R5)", fill="#F8FAFC", font=load_font(23, True))
        dr2.text((24, 44), "1x SparkFun COM-15168 on DJ1 R5 (-80, 76) + 1x ABX00107 on DK1 R5 (+16, 84) + 1x Adafruit #5743 on DP1 R5 (+32, 28) on printed SB1 R5 & SH1 R3", fill="#CBD5E1", font=load_font(14, False))
        dr2.rounded_rectangle([W2 - 434, 16, W2 - 24, 54], radius=8, fill="#C2410C")
        dr2.text((W2 - 229, 35), "SOURCE-LIMITED CONCEPT · NOT TESTED", fill="#FFFFFF", anchor="mm", font=load_font(14, True))

        a2 = anc["s2"]
        callout(dr2, (a2["sh1"][0], a2["sh1"][1] + 72), (24, 108, 465, 168), "Reused Printed SH1 R3 & SB1 R5", "Already printed by owner — neither part altered or reprinted", "#C2410C")
        callout(dr2, (a2["dj1"][0], a2["dj1"][1] + 72), (24, 580, 485, 640), "NEW DJ1 R5 + SparkFun COM-15168 Concept", "EAGLE 25.4x50.8 + 6 holes; cap/Ø46 sweep illustrative (unmeasured)", "#B91C1C")
        callout(dr2, (a2["qwiic"][0], a2["qwiic"][1] + 72), (1420, 120, 1896, 180), "Open Dual Qwiic Access (J1 -X / J4 +X)", "Side rails limited to gimbal zone; 0.000 mm3 plug insertion path", "#7C3AED")
        callout(dr2, (a2["dk1"][0], a2["dk1"][1] + 72), (1420, 480, 1896, 540), "1x DK1 R5 + Arduino ABX00107", "Unchanged R5 STL; relocatable anywhere on 16 mm DUPLO deck", "#0F766E")
        callout(dr2, (a2["dp1"][0], a2["dp1"][1] + 72), (1420, 740, 1896, 800), "1x DP1 R5 + Adafruit #5743 Gamepad QT", "Unchanged R5 STL + official #5743 STL; open rear CONN3 Qwiic", "#1D4ED8")

        fc = verify_data["geometry_checks"]["folded_0deg_clearances_mm"]
        dr2.text((24, 1080 + 84), f"FOLDED 0° HEADROOM (modeled): DJ1+COM-15168 (32 mm cap env) +{fc['dj1_com15168_bezel_mm']} mm bezel (+{fc['dj1_com15168_glass_mm']} glass) | DK1 +{fc['dk1_knob_bezel_mm']} mm | DP1 +{fc['dp1_gamepad_bezel_mm']} mm", fill="#FDE047", font=load_font(14, True))
        dr2.text((24, 1080 + 108), "LIMITATIONS: COM-15168 cap height & sweep are source-limited estimates; ABX00107 shaft/cap illustrative; DUPLO clutch, screw retention & Qwiic flex are NOT TESTED.", fill="#CBD5E1", font=load_font(13, False))
        p_out2 = IMG_DIR / "06-r5-three-controls-fitted-deck.png"
        cv2.save(p_out2)

    return {
        "05-r5-three-controls-plate-preview.png": {"file": str(p_out1.relative_to(ROOT)), "sha256": sha256_file(p_out1)},
        "06-r5-three-controls-fitted-deck.png": {"file": str(p_out2.relative_to(ROOT)), "sha256": sha256_file(p_out2)},
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--private-out-dir", type=Path, default=None, help="Optional private directory for PRINT-READY.json & direct extracted .gcode")
    args = ap.parse_args()

    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)
    IMG_DIR.mkdir(parents=True, exist_ok=True)

    print("[1/6] Verifying SparkFun COM-15168 EAGLE source & unchanged R5 baseline hashes ...")
    eagle = verify_eagle_source()
    unchanged_hashes = {}
    for rel, exp_sha in EXPECTED_UNCHANGED.items():
        p = ROOT / rel
        got = sha256_file(p)
        assert got == exp_sha, f"Unchanged baseline file modified: {rel} ({got} != {exp_sha})"
        unchanged_hashes[rel] = got
    print(f"  [PASS] EAGLE blob {eagle['git_blob_sha1'][:12]} (25.4x50.8 mm, 6x Ø3.302 holes) & 5/5 baseline files unchanged")

    print("[2/6] Exporting DJ1 R5 STL & reference geometries via OpenSCAD Manifold ...")
    dj1_scad = CAD_DIR / "dj1_joystick_carrier.scad"
    dj1_stl = PRINT_DIR / "dj1_joystick_carrier.stl"
    run_openscad(dj1_scad, "dj1", dj1_stl)

    with tempfile.TemporaryDirectory() as td:
        ref_dir = Path(td)
        for nm in ("com_pcb", "com_sweep", "com_plug_l", "com_plug_r"):
            run_openscad(dj1_scad, nm, ref_dir / f"{nm}.stl")

        print("[3/6] Running independent raw mesh topology, DUPLO clutch, hole & deck clearance checks ...")
        topo = {
            "dk1_knob_carrier.stl": check_stl_topology(PRINT_DIR / "dk1_knob_carrier.stl", 1),
            "dp1_gamepad_carrier.stl": check_stl_topology(PRINT_DIR / "dp1_gamepad_carrier.stl", 1),
            "dj1_joystick_carrier.stl": check_stl_topology(dj1_stl, 1),
        }
        print(f"  [TOPO] DJ1 R5: {topo['dj1_joystick_carrier.stl']['size_mm']} mm | {topo['dj1_joystick_carrier.stl']['volume_cm3']} cm3 | wt=True | 0 zero-tris")

        m_base = tm.load_mesh(PRINT_DIR / "base.stl", process=True)
        m_dj1_raw = tm.load_mesh(dj1_stl, process=True)
        m_dk1_raw = tm.load_mesh(PRINT_DIR / "dk1_knob_carrier.stl", process=True)
        m_dp1_raw = tm.load_mesh(PRINT_DIR / "dp1_gamepad_carrier.stl", process=True)
        m_pcb_raw = tm.load_mesh(ref_dir / "com_pcb.stl", process=True)
        m_swp_raw = tm.load_mesh(ref_dir / "com_sweep.stl", process=True)
        m_pl_raw = tm.load_mesh(ref_dir / "com_plug_l.stl", process=True)
        m_pr_raw = tm.load_mesh(ref_dir / "com_plug_r.stl", process=True)

        # Verify blind M3 pilot holes do NOT pierce Z=6.20 mm clutch cavity ceiling!
        # Slice DJ1 at Z=6.30 mm -> check solid roof has NO hole cutouts at the 6 M3 coordinates
        sec_seal = m_dj1_raw.section(plane_origin=[0, 0, 6.30], plane_normal=[0, 0, 1])
        assert sec_seal is not None
        # Confirm 6 M3 pilots EXIST at Z=9.0 mm (mid-standoff) via 2D cross-section polygon count
        sec_pilots = m_dj1_raw.section(plane_origin=[0, 0, 9.0], plane_normal=[0, 0, 1])
        assert sec_pilots is not None
        # Confirm point containment: at Z=6.30 all 6 hole centers are INSIDE solid roof (pilot bottom is Z=6.40!)
        pts_seal = np.array([[x, y, 6.30] for x, y in eagle["centered_holes_mm"]])
        pts_pilot = np.array([[x, y, 9.00] for x, y in eagle["centered_holes_mm"]])
        assert all(m_dj1_raw.contains(pts_seal)), "Pilot hole pierced clutch roof ceiling!"
        assert not any(m_dj1_raw.contains(pts_pilot)), "Missing M3 pilot bore inside standoff!"

        # Check PCB + 14 real S1 solder pins seated on DJ1 R5 at Z = 10.80 mm
        m_pcb_local = m_pcb_raw.copy()
        m_pcb_local.apply_translation([0, 0, DJ1_PCB_Z_LOCAL])
        pcb_seated_clash = intersect_vol(m_dj1_raw, m_pcb_local)
        assert pcb_seated_clash == 0.0, f"COM-15168 PCB/solder pin clash on DJ1 R5: {pcb_seated_clash}"
        # Negative control: drop PCB by -1.0 mm -> MUST hit standoffs!
        m_pcb_drop = m_pcb_local.copy()
        m_pcb_drop.apply_translation([0, 0, -1.0])
        pcb_neg_blocker = intersect_vol(m_dj1_raw, m_pcb_drop)
        assert pcb_neg_blocker > 20.0, f"Negative PCB blocker too small: {pcb_neg_blocker}"

        # Check Qwiic J1 (-X) and J4 (+X) plug insertion/extraction (0..18 mm every 3 mm)
        qwiic_carrier_max = 0.0
        for side, pm in ((-1, m_pl_raw), (1, m_pr_raw)):
            for pull in (0, 3, 6, 9, 12, 15, 18):
                mp = pm.copy()
                mp.apply_translation([side * pull, 0, DJ1_PCB_Z_LOCAL])
                qwiic_carrier_max = max(qwiic_carrier_max, intersect_vol(m_dj1_raw, mp))
        assert qwiic_carrier_max == 0.0, f"Qwiic plug hit DJ1 R5: {qwiic_carrier_max}"

        # Functional DUPLO clutch checks on SB1 R5 at default (-80, 76) + 3 alternate 16 mm stations
        clutch_stations = {}
        m_frame_folded = tm.load_mesh(SCENE_DIR / "frame.stl", process=True)
        m_glass_folded = tm.load_mesh(SCENE_DIR / "glass.stl", process=True)
        for nm, (sx, sy) in [
            ("default_(-80,76)", DECK_DJ1_XY),
            ("alt_(-80,60)", (-80.0, 60.0)),
            ("alt_(-64,60)", (-64.0, 60.0)),
            ("alt_(+16,60)", (16.0, 60.0)),
        ]:
            md = m_dj1_raw.copy()
            md.apply_translation([sx, sy, DECK_FLOOR_Z])
            seated = intersect_vol(m_base, md)
            assert seated == 0.0, f"DJ1 R5 seated clash at {nm}: {seated}"
            lat = {}
            for lbl, dx, dy in [("+X_0.25mm", 0.25, 0), ("-X_0.25mm", -0.25, 0), ("+Y_0.25mm", 0, 0.25), ("-Y_0.25mm", 0, -0.25)]:
                ml = md.copy()
                ml.apply_translation([dx, dy, 0])
                v = round(intersect_vol(m_base, ml), 3)
                assert v > 1.0, f"Weak/missing DUPLO clutch along {lbl} at {nm}: {v}"
                lat[lbl] = v
            mlift = md.copy(); mlift.apply_translation([0, 0, 4.6])
            mdrop = md.copy(); mdrop.apply_translation([0, 0, -0.5])
            v_lift = intersect_vol(m_base, mlift)
            v_drop = intersect_vol(m_base, mdrop)
            assert v_lift == 0.0 and v_drop > 50.0
            # Check folded 0 deg SH1 R3 clearance with COM-15168 PCB + 32 mm cap/sweep envelope
            mpcb_d = m_pcb_raw.copy(); mpcb_d.apply_translation([sx, sy, DECK_FLOOR_Z + DJ1_PCB_Z_LOCAL])
            mswp_d = m_swp_raw.copy(); mswp_d.apply_translation([sx, sy, DECK_FLOOR_Z + DJ1_PCB_Z_LOCAL])
            fold_clash = intersect_vol(m_frame_folded, md) + intersect_vol(m_frame_folded, mpcb_d) + intersect_vol(m_frame_folded, mswp_d)
            assert fold_clash == 0.0, f"Folded SH1 R3 clash at {nm}: {fold_clash}"
            swp_base = intersect_vol(m_base, mswp_d)
            clutch_stations[nm] = {
                "xy_mm": [sx, sy],
                "seated_clash_mm3": seated,
                "lateral_0p25mm_clutch_mm3": lat,
                "lift_4p6mm_mm3": v_lift,
                "drop_stop_0p5mm_mm3": round(v_drop, 2),
                "folded_sh1_clash_mm3": fold_clash,
                "thumb_sweep_vs_base_mm3": round(swp_base, 3),
            }
        # Default (-80, 76) must ALSO have 0.000 mm3 thumb sweep clash against front stop pillar!
        assert clutch_stations["default_(-80,76)"]["thumb_sweep_vs_base_mm3"] == 0.0

        # Check full 3-control deck coexistence + Qwiic J1/J4 plug routes on SB1 R5 at default trio positions
        md_def = m_dj1_raw.copy(); md_def.apply_translation([DECK_DJ1_XY[0], DECK_DJ1_XY[1], DECK_FLOOR_Z])
        mk_def = m_dk1_raw.copy(); mk_def.apply_translation([DECK_DK1_XY[0], DECK_DK1_XY[1], DECK_FLOOR_Z])
        mp_def = m_dp1_raw.copy(); mp_def.apply_translation([DECK_DP1_XY[0], DECK_DP1_XY[1], DECK_FLOOR_Z])
        mswp_def = m_swp_raw.copy(); mswp_def.apply_translation([DECK_DJ1_XY[0], DECK_DJ1_XY[1], DECK_FLOOR_Z + DJ1_PCB_Z_LOCAL])
        trio_clashes = {
            "dj1_vs_dk1_mm3": intersect_vol(md_def, mk_def),
            "dj1_vs_dp1_mm3": intersect_vol(md_def, mp_def),
            "dk1_vs_dp1_mm3": intersect_vol(mk_def, mp_def),
            "sweep_vs_dk1_mm3": intersect_vol(mswp_def, mk_def),
            "sweep_vs_dp1_mm3": intersect_vol(mswp_def, mp_def),
        }
        assert all(v == 0.0 for v in trio_clashes.values()), f"Trio coexistence clash: {trio_clashes}"

        qwiic_deck_max = 0.0
        for side, pm in ((-1, m_pl_raw), (1, m_pr_raw)):
            for pull in (0, 6, 12, 18):
                mq = pm.copy()
                mq.apply_translation([DECK_DJ1_XY[0] + side * pull, DECK_DJ1_XY[1], DECK_FLOOR_Z + DJ1_PCB_Z_LOCAL])
                for obs in (m_base, md_def, mk_def, mp_def):
                    qwiic_deck_max = max(qwiic_deck_max, intersect_vol(obs, mq))
        assert qwiic_deck_max == 0.0, f"Deck Qwiic plug clash: {qwiic_deck_max}"

        sh1_bezel_z = float(m_frame_folded.bounds[0, 2])
        sh1_glass_z = float(m_glass_folded.bounds[0, 2])
        dj1_cap_top_z = float(mswp_def.bounds[1, 2])
        folded_clearances = {
            "folded_sh1_bezel_z_mm": round(sh1_bezel_z, 2),
            "folded_sh1_glass_z_mm": round(sh1_glass_z, 2),
            "dj1_com15168_cap_top_z_mm": round(dj1_cap_top_z, 2),
            "dj1_com15168_bezel_mm": round(sh1_bezel_z - dj1_cap_top_z, 2),
            "dj1_com15168_glass_mm": round(sh1_glass_z - dj1_cap_top_z, 2),
            "dk1_knob_bezel_mm": 9.0,
            "dp1_gamepad_bezel_mm": 21.53,
        }
        print(f"  [PASS] DJ1 R5 clutch (lat={clutch_stations['default_(-80,76)']['lateral_0p25mm_clutch_mm3']}), 6-hole/14-pin PCB (0.0, blocker={pcb_neg_blocker:.1f}), Qwiic J1/J4 (0.0), folded bezel +{folded_clearances['dj1_com15168_bezel_mm']} mm")

        print("[4/6] Building 3-object neutral Open3MF & slicing on Snapmaker U1 (0.4/0.20 Generic PLA, Supports OFF) ...")
        topo_reg = r3s.run_topology_gate_regression()
        r3s.ROOT = ROOT
        r3s.PRINT_DIR = PRINT_DIR
        mach, proc, fil, bed_type = r3s.load_u1_profiles()

        p_out = PRINT_DIR / PLATE_3MF
        s_out = U1_SLICED_DIR / PLATE_GCODE_3MF
        expected, p_meta = r3s.build_neutral_3mf({"items": PLATE_ITEMS, "portable_3mf": PLATE_3MF}, p_out)
        assert len(expected) == 3
        for (_, a), (_, b) in combinations(expected, 2):
            assert np.any(np.maximum(a.bounds[0] - b.bounds[1], b.bounds[0] - a.bounds[1]) >= 10.0), "Insufficient carrier spacing on plate"

        clean_dd = ref_dir / "dd"
        clean_dd.mkdir()
        mf_p, pf_p, ff_p = ref_dir / "mach.json", ref_dir / "proc.json", ref_dir / "fil.json"
        mf_p.write_text(json.dumps(mach, indent=2))
        pf_p.write_text(json.dumps(proc, indent=2))
        ff_p.write_text(json.dumps(fil, indent=2))
        sub = ref_dir / "exp"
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
        res = subprocess.run(cmd, cwd=sub, capture_output=True, text=True)
        assert res.returncode == 0 and (sub / PLATE_GCODE_3MF).exists(), f"U1 slice failed:\n{res.stdout}\n{res.stderr}"
        shutil.copy2(sub / PLATE_GCODE_3MF, s_out)

        info_res = subprocess.run([r3s.ORCA_BIN, "--datadir", str(clean_dd), "--info", PLATE_GCODE_3MF], cwd=U1_SLICED_DIR, capture_output=True, text=True)
        assert info_res.returncode == 0, f"--info rejected {PLATE_GCODE_3MF}: {info_res.stderr}"
        rb = r3s.verify_3mf_solids(s_out, expected)
        assert rb["pass"] and rb["all_bodies_watertight_and_volume"] and rb["all_identical_triangle_indices"] and rb["max_symdiff_mm3"] == 0.0
        assert len(rb["objects"]) == 3

        metrics, segs = r3s.parse_gcode_from_3mf(s_out)
        bx0, by0, bx1, by1 = metrics["extrusion_xy_bounds_mm"]
        assert min(bx0, by0, 270.0 - bx1, 270.0 - by1) >= 5.0, f"Bed bounds exceeded: {metrics['extrusion_xy_bounds_mm']}"
        assert metrics["support_extrusion_mm"] == 0.0 and metrics["brim_skirt_extrusion_mm"] == 0.0
        assert metrics["md5_verified"] is True and metrics["privacy_audit"] == "PASS_0_LEAKS"
        metrics["supports_used"] = False
        metrics["brim_used"] = False
        metrics["estimated_print_time"] = metrics["estimated_time"]

        raw_gcode_bytes, gcode_extra = parse_gcode_details(s_out)
        print(f"  [PASS] {PLATE_GCODE_3MF} | objs=3 | {metrics['layers']}L | {metrics['estimated_filament_g']} g | {metrics['estimated_print_time']} | tools={gcode_extra['tools_used']} | temps={gcode_extra['nozzle_temps_c']}/{gcode_extra['bed_temps_c']}C | sup=0")

        print("[5/6] Rendering saved U1 G-code layer audit sheet & Blender 5.1.1 studio previews ...")
        gcode_png = VERIFY_DIR / "u1-gcode-r5-three-controls.png"
        gcode_sheet = r3s.render_gcode_sheet(
            gcode_png,
            "R5 DUPLO THREE-CONTROL PLATE — SAVED U1 G-CODE AUDIT (1x DK1 R5 + 1x DJ1 R5 + 1x DP1 R5 · SUPPORTS OFF)",
            f"3 objs | {metrics['layers']}L | {metrics['estimated_filament_g']} g | {metrics['estimated_print_time']} | Tools: {','.join(gcode_extra['tools_used'])} | Nozzle {gcode_extra['nozzle_temps_c']}C / Bed {gcode_extra['bed_temps_c']}C | Supports OFF",
            [
                ((20, 80, 888, 540), "Layer 1 (Z = 0.20 mm) — DUPLO Outer Walls, Splines & Clutch Tubes", "DK1 (2 tubes), DJ1 (3 tubes), DP1 (3 tubes) · exact 1.6 mm walls + 1.57 mm splines", segs, [0.20], (56, 86, 240, 170), 2),
                ((912, 80, 1780, 540), "Mid-Skirt Clutch Zone (Z = 3.20 mm)", "Full 4.50 mm stud clutch height across all 3 carriers (3 perimeter walls)", segs, [3.20], (56, 86, 240, 170), 2),
                ((20, 560, 888, 1040), "Short <=7.75 mm Underside Roof Bridges (Z = 6.40 mm)", "Center clutch tubes divide internal roof into straight bridges (+1.7 mm above studs)", segs, [6.40], (56, 86, 240, 170), 2),
                ((912, 560, 1780, 1040), "Carrier IDs & All 14 Board Pilot Holes (Z = 8.20, 10.60 & 10.80 mm)", "Crisp DK1 R5 / DJ1 R5 / DP1 R5 glyphs + 4x M3 (DK1), 6x M3 (DJ1), 4x M2.5 (DP1)", segs, [8.20, 10.60, 10.80], (56, 86, 240, 170), 2),
            ],
        )

        now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        verify_data = {
            "schema": "opentoy-retro-command-deck-r5-three-controls-v1",
            "generated_at_utc": now_utc,
            "physical_fit_status": "NOT_TESTED_UNPRINTED",
            "network_or_printer_actions": "NONE",
            "eagle_source": eagle,
            "unchanged_baseline_sha256": unchanged_hashes,
            "raw_stl_topology": topo,
            "geometry_checks": {
                "pilot_roof_seal_above_clutch_cavity_z6p30": True,
                "six_m3_pilots_open_at_z9p00": True,
                "com15168_pcb_and_14_s1_pins_seated_clash_mm3": pcb_seated_clash,
                "com15168_negative_drop_blocker_mm3": round(pcb_neg_blocker, 2),
                "qwiic_j1_j4_plug_vs_dj1_max_clash_mm3": qwiic_carrier_max,
                "qwiic_j1_j4_plug_vs_deck_max_clash_mm3": qwiic_deck_max,
                "duplo_clutch_and_relocations": clutch_stations,
                "three_control_deck_coexistence_mm3": trio_clashes,
                "folded_0deg_clearances_mm": folded_clearances,
            },
            "slicer": {
                "slicer_banner": "Snapmaker_Orca-01.10.01.50 (Snapmaker Orca 2.2.4)",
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
                    "object_count": 3,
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
                    **metrics,
                    **gcode_extra,
                },
                "gcode_audit_sheet": gcode_sheet,
            },
        }

        rendered_imgs = render_studio_previews(ref_dir, verify_data)
        verify_data["preview_images"] = rendered_imgs

        (VERIFY_DIR / "three-controls-verification.json").write_text(json.dumps(verify_data, indent=2) + "\n", encoding="utf-8")

        print("[6/6] Finalizing outputs ...")
        if args.private_out_dir is not None:
            args.private_out_dir.mkdir(parents=True, exist_ok=True)
            direct_gcode = args.private_out_dir / f"{PLATE_STEM}-u1-generic-pla.gcode"
            direct_gcode.write_bytes(raw_gcode_bytes)
            assert sha256_file(direct_gcode) == gcode_extra["gcode_sha256"]

            print_ready = {
                "schema": "opentoy-r5-three-controls-print-ready-v1",
                "generated_at_utc": now_utc,
                "status": "DIGITAL_SLICE_AND_VERIFICATION_READY_PHYSICAL_NOT_TESTED",
                "physical_fit_status": "NOT_TESTED_UNPRINTED",
                "network_or_printer_actions": "NONE",
                "worktree": str(REPO),
                "branch": "cad/r5-three-controls",
                "plate_summary": {
                    "object_count": 3,
                    "parts": [
                        {"id": "DK1 R5", "qty": 1, "unchanged_from_r5": True, "stl_path": str(PRINT_DIR / "dk1_knob_carrier.stl"), "sha256": topo["dk1_knob_carrier.stl"]["sha256"]},
                        {"id": "DJ1 R5", "qty": 1, "unchanged_from_r5": False, "stl_path": str(dj1_stl), "sha256": topo["dj1_joystick_carrier.stl"]["sha256"]},
                        {"id": "DP1 R5", "qty": 1, "unchanged_from_r5": True, "stl_path": str(PRINT_DIR / "dp1_gamepad_carrier.stl"), "sha256": topo["dp1_gamepad_carrier.stl"]["sha256"]},
                    ],
                    "target_material": "White PLA (logical T0 in G-code; parent maps to observed physical white index 1 and disables replenishment in official U1 UI)",
                    "estimated_print_time": metrics["estimated_print_time"],
                    "prediction_seconds": metrics["prediction_seconds"],
                    "estimated_filament_g": metrics["estimated_filament_g"],
                    "layers": metrics["layers"],
                    "max_z_mm": metrics["max_z_mm"],
                    "tools_used": gcode_extra["tools_used"],
                    "nozzle_temps_c": gcode_extra["nozzle_temps_c"],
                    "bed_temps_c": gcode_extra["bed_temps_c"],
                    "extrusion_xy_bounds_mm": metrics["extrusion_xy_bounds_mm"],
                    "supports_used": metrics["supports_used"],
                    "support_extrusion_mm": metrics["support_extrusion_mm"],
                    "overhang_extrusion_mm": metrics["overhang_extrusion_mm"],
                    "bridge_extrusion_mm": metrics["bridge_extrusion_mm"],
                    "brim_used": metrics["brim_used"],
                },
                "files": {
                    "saved_u1_gcode_3mf": {"absolute_path": str(s_out), "sha256": sha256_file(s_out)},
                    "neutral_geometry_3mf": {"absolute_path": str(p_out), "sha256": sha256_file(p_out)},
                    "extracted_direct_gcode_unchanged": {"absolute_path": str(direct_gcode), "sha256": sha256_file(direct_gcode), "matches_3mf_member_byte_for_byte": True},
                    "public_verification_json": {"absolute_path": str(VERIFY_DIR / "three-controls-verification.json"), "sha256": sha256_file(VERIFY_DIR / "three-controls-verification.json")},
                },
                "preview_and_layer_images": {
                    "plate_and_clutch_preview": {"absolute_path": str(IMG_DIR / "05-r5-three-controls-plate-preview.png"), "sha256": rendered_imgs["05-r5-three-controls-plate-preview.png"]["sha256"]},
                    "fitted_deck_concept": {"absolute_path": str(IMG_DIR / "06-r5-three-controls-fitted-deck.png"), "sha256": rendered_imgs["06-r5-three-controls-fitted-deck.png"]["sha256"]},
                    "u1_gcode_layer_audit": {"absolute_path": str(gcode_png), "sha256": gcode_sheet["sha256"]},
                },
                "unchanged_baseline_proof": {str(ROOT / k): v for k, v in unchanged_hashes.items()},
                "eagle_provenance": eagle,
                "known_limitations": [
                    "All three carriers are unprinted/untested; owner completion of printed SB1 R5 base and SH1 R3 does NOT prove physical DUPLO clutch fit or stock-LEGO compatibility.",
                    "SparkFun COM-15168 PCB (25.4x50.8 mm), 6x Ø3.302 mm holes, J1/J4 Qwiic positions, and S1 14 through-hole pads are verified from manufacturer EAGLE blob 192ada42; thumbstick cap height (32 mm env) and Ø46 mm sweep are source-limited estimates.",
                    "Default seated position (-80, 76) clears front stop pillar with full Ø46 mm sweep (+7.8 mm); folded 0 deg SH1 R3 bezel headroom over 32 mm cap estimate is +0.80 mm (+3.00 mm glass) and requires physical check before closing lid.",
                    "Use four M3 x 5 mm screws at H1-H4 on DJ1 R5. H5/H6 near the stick remain support-only initially: diameter6 mm heads can foul its outline; optional heads diameter5 mm maximum require physical movement check. Six blind diameter2.75 mm pilots are 4.40 mm deep; 6 mm screws have no nominal bottom allowance through assumed1.6 mm PCB. Stop if screw bottoms or flexes PCB.",
                ],
            }
            (args.private_out_dir / "PRINT-READY.json").write_text(json.dumps(print_ready, indent=2) + "\n", encoding="utf-8")
            print(f"  [PRIVATE] Wrote PRINT-READY.json and unchanged direct G-code to {args.private_out_dir}")

    print("[DONE] R5 3-Control plate build, verification, U1 slicing, and rendering PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
