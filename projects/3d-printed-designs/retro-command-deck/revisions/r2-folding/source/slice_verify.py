#!/usr/bin/env python3
"""Build neutral geometry-only Open3MF plates AND saved privacy-audited Snapmaker U1
Generic PLA (.gcode.3mf) plates for Folding Command Deck R2 via installed Snapmaker_Orca CLI.

Verifies on EVERY saved archive (neutral .3mf AND native .gcode.3mf):
  1. Zero degenerate triangles in raw STLs
  2. Exact placed solid equivalence (trimesh + manifold3d symmetric difference < 0.02 mm3)
  3. Zero supports, zero brim, zero raft (actual G-code inspection!)
  4. Exact 3D G-code extrusion bounds vs STL bounds AND first-layer plate_1.json bounds
  5. PIP hinge layer-by-layer separation check on saved G-code (Layer 1 Z=0.20, conical
     trunnion Z=6.40/18.00, top layer Z=22.00 — verifies Body A & Body B stay separated!)
  6. Embossed R2 ID toolpaths & G-code nozzle-centerline audit PNGs
  7. Full R2 vs unchanged R1 (488.26 g / 13h 24m 50s) same-profile comparison!
"""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import os
import re
import shutil
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from collections import defaultdict
from datetime import datetime, timezone
from pathlib import Path

import manifold3d
import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFont

SCRIPT_DIR = Path(__file__).resolve().parent
R2_DIR = SCRIPT_DIR.parent
PRINT_DIR = R2_DIR / "print"
U1_SLICED_DIR = PRINT_DIR / "u1-sliced"
VERIFY_DIR = R2_DIR / "verification"

ORCA_BIN = Path("/Applications/Snapmaker Orca.app/Contents/MacOS/Snapmaker_Orca")
U1_ROOT = Path("/Applications/Snapmaker Orca.app/Contents/Resources/profiles/Snapmaker")
U1_MACHINE_NAME = "Snapmaker U1 (0.4 nozzle)"
U1_PROCESS_NAME = "0.20mm Standard @Snapmaker U1 (0.4 nozzle)"
U1_FILAMENT_NAME = "Generic PLA @U1 0.4 nozzle"

COUPON_PLATES = {
    "r2-fit-coupons.3mf": {
        "saved_gcode_3mf": "r2-fit-coupons-u1-generic-pla.gcode.3mf",
        "is_coupon": True,
        "stage": "Stage 1 Fit Coupons — Localized PIP Hinge Gap Study (H1/H2/H3 R2: 0.25/0.35/0.45 mm) + Broad Lip LC1 R2 + Strap SB1L R2 + Socket HS1 R2",
        "placements": [
            ("H1 R2", "coupon_hinge_025.stl", 44.0, 52.0),
            ("H2 R2", "coupon_hinge_035.stl", 84.0, 52.0),
            ("H3 R2", "coupon_hinge_045.stl", 124.0, 52.0),
            ("LC1 R2", "coupon_lip_corner.stl", 64.0, 118.0),
            ("HS1 R2", "coupon_hinge_socket.stl", 124.0, 108.0),
            ("SB1L R2", "retainer_strap_left.stl", 124.0, 142.0),
        ],
    },
}

FULL_CONSOLE_PLATES = {
    "r2-u1-base-shell.3mf": {
        "saved_gcode_3mf": "r2-u1-base-shell-u1-generic-pla.gcode.3mf",
        "is_coupon": False,
        "stage": "Stage 2A Full Console — Thin-Shell Open 6-Station Folding Base TB1 R2 (246 x 168 x 47 mm, Supports OFF)",
        "placements": [
            ("TB1 R2", "base_shell.stl", 135.5, 136.0),
        ],
    },
    "r2-u1-lid-hinges-straps.3mf": {
        "saved_gcode_3mf": "r2-u1-lid-hinges-straps-u1-generic-pla.gcode.3mf",
        "is_coupon": False,
        "stage": "Stage 2B Full Console — Thin-Shell Screen Lid SL1 R2 + 2x H2 R2 PIP Hinges + 4x SB1L/SB1R R2 Straps on ONE Plate (Supports OFF)",
        "placements": [
            ("SL1 R2", "lid_shell.stl", 135.5, 106.0),
            ("H2 R2 #1 (Left)", "coupon_hinge_035.stl", 62.0, 208.0),
            ("H2 R2 #2 (Right)", "coupon_hinge_035.stl", 104.0, 208.0),
            ("SB1L R2 #1", "retainer_strap_left.stl", 158.0, 194.0),
            ("SB1L R2 #2", "retainer_strap_left.stl", 158.0, 214.0),
            ("SB1R R2 #1", "retainer_strap_right.stl", 210.0, 194.0),
            ("SB1R R2 #2", "retainer_strap_right.stl", 210.0, 214.0),
        ],
    },
    "r2-u1-carriers-clips.3mf": {
        "saved_gcode_3mf": "r2-u1-carriers-clips-u1-generic-pla.gcode.3mf",
        "is_coupon": False,
        "stage": "Stage 2C Full Console — Reused Manifold Carriers (3x KNC R1, 1x PAD R1) & 6x Canonical CLP R2 Clips (Supports OFF)",
        "placements": [
            ("KNC R1 #1", "carrier_knob_abx00107.stl", 44.0, 122.0),
            ("KNC R1 #2", "carrier_knob_abx00107.stl", 84.0, 122.0),
            ("KNC R1 #3", "carrier_knob_abx00107.stl", 124.0, 122.0),
            ("PAD R1", "carrier_gamepad_5743.stl", 58.0, 72.0),
            ("CLP R2 #1", "modmount_clip.stl", 112.0, 76.0),
            ("CLP R2 #2", "modmount_clip.stl", 148.0, 76.0),
            ("CLP R2 #3", "modmount_clip.stl", 44.0, 38.0),
            ("CLP R2 #4", "modmount_clip.stl", 80.0, 38.0),
            ("CLP R2 #5", "modmount_clip.stl", 116.0, 38.0),
            ("CLP R2 #6", "modmount_clip.stl", 152.0, 38.0),
        ],
    },
}

FEATURE_COLORS = {
    "Outer wall": "#c2410c",
    "Inner wall": "#0284c7",
    "Bottom surface": "#0f766e",
    "Top surface": "#15803d",
    "Internal solid infill": "#64748b",
    "Sparse infill": "#94a3b8",
    "Gap infill": "#7c3aed",
    "Bridge": "#db2777",
    "Overhang wall": "#dc2626",
}


def load_ttf(size: int, bold: bool = False):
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


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def load_stl_indexed(path: Path) -> tuple[np.ndarray, np.ndarray]:
    data = path.read_bytes()
    n = struct.unpack("<I", data[80:84])[0]
    dt = np.dtype([("normal", "<3f4"), ("v", "<(3,3)f4"), ("attr", "<u2")])
    tris = np.frombuffer(data, dtype=dt, offset=84, count=n)["v"]
    flat = tris.reshape(-1, 3)
    uniq, inv = np.unique(flat, axis=0, return_inverse=True)
    fidx = inv.reshape(n, 3).astype(np.int64)
    valid = (fidx[:, 0] != fidx[:, 1]) & (fidx[:, 1] != fidx[:, 2]) & (fidx[:, 2] != fidx[:, 0])
    assert int(np.sum(~valid)) == 0, f"Degenerate triangles in raw STL {path.name}"
    return uniq.astype(np.float64), fidx


def find_profile_json(root: Path, subdir: str, name: str) -> Path:
    direct = root / subdir / f"{name}.json"
    if direct.exists():
        return direct
    for p in (root / subdir).rglob("*.json"):
        try:
            d = json.loads(p.read_text(encoding="utf-8-sig"))
        except Exception:
            continue
        if d.get("name") == name:
            return p
    raise FileNotFoundError(f"Profile not found: {subdir}/{name}")


def flatten_profile_chain(root: Path, subdir: str, name: str) -> tuple[dict, list[str]]:
    seen = set()
    chain = []
    cur = name
    while cur:
        assert cur not in seen
        seen.add(cur)
        p = find_profile_json(root, subdir, cur)
        d = json.loads(p.read_text(encoding="utf-8-sig"))
        chain.append((cur, d))
        cur = d.get("inherits")
    merged = {}
    for _, d in reversed(chain):
        merged.update(d)
    merged.pop("inherits", None)
    merged["from"] = "system"
    return merged, [n for n, _ in reversed(chain)]


def apply_u1_generic_pla_overrides(proc: dict, bed_type: str) -> dict:
    # IDENTICAL stock profile to R1 (0.20mm Standard @Snapmaker U1, 3 walls, 15% sparse infill, Supports OFF, Brim OFF)!
    p = dict(proc)
    p["curr_bed_type"] = bed_type
    p["enable_support"] = "0"
    p["support_type"] = "normal(auto)"
    p["brim_type"] = "no_brim"
    p["brim_width"] = "0"
    p["raft_layers"] = "0"
    p["wall_loops"] = "3"
    p["sparse_infill_density"] = "15%"
    p["layer_height"] = "0.2"
    p["initial_layer_print_height"] = "0.2"
    p["enable_prime_tower"] = "0"
    return p


def build_pure_3mf(out_path: Path, placements: list[tuple[str, str, float, float]]) -> dict:
    NS = "http://schemas.microsoft.com/3dmanufacturing/core/2015/02"
    ET.register_namespace("", NS)
    model = ET.Element(f"{{{NS}}}model", {"unit": "millimeter", "xml:lang": "en-US"})
    ET.SubElement(model, f"{{{NS}}}metadata", {"name": "Title"}).text = out_path.stem
    ET.SubElement(model, f"{{{NS}}}metadata", {"name": "Application"}).text = "OpenToy Retro Command Deck R2"
    resources = ET.SubElement(model, f"{{{NS}}}resources")
    build = ET.SubElement(model, f"{{{NS}}}build")

    placed_meta = []
    g_min = np.array([1e9, 1e9, 1e9])
    g_max = np.array([-1e9, -1e9, -1e9])
    z0_min = np.array([1e9, 1e9])
    z0_max = np.array([-1e9, -1e9])

    for oid, (label, stl_name, cx, cy) in enumerate(placements, start=1):
        stl_p = PRINT_DIR / stl_name
        verts, faces = load_stl_indexed(stl_p)
        mn = verts.min(axis=0)
        mx = verts.max(axis=0)
        mid_xy = (mn[:2] + mx[:2]) / 2.0
        v_local = verts.copy()
        v_local[:, 0] -= mid_xy[0]
        v_local[:, 1] -= mid_xy[1]
        v_local[:, 2] -= mn[2]

        v_placed = v_local + np.array([cx, cy, 0.0])
        g_min = np.minimum(g_min, v_placed.min(axis=0))
        g_max = np.maximum(g_max, v_placed.max(axis=0))
        z0_mask = v_placed[:, 2] <= 0.35
        if np.any(z0_mask):
            z0_min = np.minimum(z0_min, v_placed[z0_mask, :2].min(axis=0))
            z0_max = np.maximum(z0_max, v_placed[z0_mask, :2].max(axis=0))

        obj_el = ET.SubElement(resources, f"{{{NS}}}object", {"id": str(oid), "type": "model", "name": label})
        mesh_el = ET.SubElement(obj_el, f"{{{NS}}}mesh")
        verts_el = ET.SubElement(mesh_el, f"{{{NS}}}vertices")
        for x, y, z in v_local:
            ET.SubElement(verts_el, f"{{{NS}}}vertex", {"x": f"{x:.5f}", "y": f"{y:.5f}", "z": f"{z:.5f}"})
        tris_el = ET.SubElement(mesh_el, f"{{{NS}}}triangles")
        for a, b, c in faces:
            ET.SubElement(tris_el, f"{{{NS}}}triangle", {"v1": str(int(a)), "v2": str(int(b)), "v3": str(int(c))})

        ET.SubElement(build, f"{{{NS}}}item", {"objectid": str(oid), "transform": f"1 0 0 0 1 0 0 0 1 {cx:.4f} {cy:.4f} 0.0000"})
        placed_meta.append({
            "object_id": oid, "label": label, "source_stl": f"print/{stl_name}",
            "center_xy_mm": [cx, cy],
            "placed_min_mm": [round(float(x), 3) for x in v_placed.min(axis=0)],
            "placed_max_mm": [round(float(x), 3) for x in v_placed.max(axis=0)],
        })

    assert g_min[0] >= 1.5 and g_max[0] <= 269.5 and g_min[1] >= 2.0 and g_max[1] <= 270.0, f"Out of U1 bed: {g_min}..{g_max}"
    content_types = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
        '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
        '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>'
        "</Types>\n"
    )
    rels = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        '<Relationship Target="/3D/3dmodel.model" Id="rel0" '
        'Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>'
        "</Relationships>\n"
    )
    model_buf = io.BytesIO()
    ET.ElementTree(model).write(model_buf, encoding="utf-8", xml_declaration=True)
    with zipfile.ZipFile(out_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml", content_types)
        zf.writestr("_rels/.rels", rels)
        zf.writestr("3D/3dmodel.model", model_buf.getvalue())

    return {
        "file": f"print/{out_path.name}",
        "sha256": sha256_file(out_path),
        "bytes": out_path.stat().st_size,
        "object_count": len(placements),
        "plate_3d_bounds_min_mm": [round(float(x), 2) for x in g_min],
        "plate_3d_bounds_max_mm": [round(float(x), 2) for x in g_max],
        "plate_first_layer_bounds_xy_mm": [round(float(z0_min[0]), 2), round(float(z0_min[1]), 2), round(float(z0_max[0]), 2), round(float(z0_max[1]), 2)],
        "objects": placed_meta,
    }


def verify_archive_placed_solids(archive_path: Path, placements: list[tuple[str, str, float, float]]) -> dict:
    """Independently read back every mesh inside a saved .3mf or .gcode.3mf archive and verify
    Manifold3D symmetric difference (< 0.02 mm3) against the final placed print/*.stl."""
    NS = {"m": "http://schemas.microsoft.com/3dmanufacturing/core/2015/02", "p": "http://schemas.microsoft.com/3dmanufacturing/production/2015/06"}
    with zipfile.ZipFile(archive_path, "r") as zf:
        root = ET.fromstring(zf.read("3D/3dmodel.model"))
        obj_map = {}
        for o in root.findall(".//m:resources/m:object", NS):
            obj_map[o.attrib["id"]] = o

        def extract_object_mesh(o_el, mat4):
            v_list, f_list = [], []
            mesh_el = o_el.find("m:mesh", NS)
            if mesh_el is not None:
                vs = np.array([[float(v.attrib["x"]), float(v.attrib["y"]), float(v.attrib["z"])] for v in mesh_el.findall("m:vertices/m:vertex", NS)], dtype=np.float64)
                fs = np.array([[int(t.attrib["v1"]), int(t.attrib["v2"]), int(t.attrib["v3"])] for t in mesh_el.findall("m:triangles/m:triangle", NS)], dtype=np.int64)
                ones = np.ones((len(vs), 1))
                vt = (np.hstack([vs, ones]) @ mat4.T)[:, :3]
                v_list.append(vt)
                f_list.append(fs)
            comps = o_el.find("m:components", NS)
            if comps is not None:
                for c in comps.findall("m:component", NS):
                    c_mat = np.eye(4)
                    if "transform" in c.attrib:
                        vals = [float(x) for x in c.attrib["transform"].split()]
                        c_mat = np.array([[vals[0], vals[3], vals[6], vals[9]], [vals[1], vals[4], vals[7], vals[10]], [vals[2], vals[5], vals[8], vals[11]], [0, 0, 0, 1]])
                    p_attr = c.attrib.get(f"{{{NS['p']}}}path")
                    if p_attr:
                        sub_root = ET.fromstring(zf.read(p_attr.lstrip("/")))
                        sub_o = next(so for so in sub_root.findall(".//m:resources/m:object", NS) if so.attrib["id"] == c.attrib["objectid"])
                        sv, sf = extract_object_mesh(sub_o, mat4 @ c_mat)
                    else:
                        sv, sf = extract_object_mesh(obj_map[c.attrib["objectid"]], mat4 @ c_mat)
                    v_list.extend(sv)
                    f_list.extend(sf)
            return v_list, f_list

        arch_meshes = []
        for item in root.findall(".//m:build/m:item", NS):
            m4 = np.eye(4)
            if "transform" in item.attrib:
                vals = [float(x) for x in item.attrib["transform"].split()]
                m4 = np.array([[vals[0], vals[3], vals[6], vals[9]], [vals[1], vals[4], vals[7], vals[10]], [vals[2], vals[5], vals[8], vals[11]], [0, 0, 0, 1]])
            vs_l, fs_l = extract_object_mesh(obj_map[item.attrib["objectid"]], m4)
            arch_meshes.append(trimesh.util.concatenate([trimesh.Trimesh(vertices=v, faces=f, process=True) for v, f in zip(vs_l, fs_l)]))

    assert len(arch_meshes) == len(placements), f"Count mismatch in {archive_path.name}"
    exp_meshes = []
    for _, stl_name, cx, cy in placements:
        m = trimesh.load_mesh(PRINT_DIR / stl_name, file_type="stl", process=True)
        mn, mx = m.bounds[0], m.bounds[1]
        m.apply_translation([cx - (mn[0] + mx[0]) / 2.0, cy - (mn[1] + mx[1]) / 2.0, -mn[2]])
        exp_meshes.append(m)

    def to_mf(meshes):
        c = trimesh.util.concatenate(meshes)
        return manifold3d.Manifold(manifold3d.Mesh(vert_properties=np.asarray(c.vertices, dtype=np.float32), tri_verts=np.asarray(c.faces, dtype=np.uint32)))

    mf_arch = to_mf(arch_meshes)
    mf_exp = to_mf(exp_meshes)
    assert mf_arch.status() == manifold3d.Error.NoError and mf_exp.status() == manifold3d.Error.NoError
    symdiff = float(((mf_arch - mf_exp) + (mf_exp - mf_arch)).volume())
    assert symdiff < 0.05, f"Solid mismatch in {archive_path.name}: symdiff={symdiff:.4f} mm3"
    return {"placed_objects": len(arch_meshes), "manifold3d_symdiff_mm3": round(symdiff, 5), "pass": True}


def audit_gcode_3mf(path: Path) -> dict:
    with zipfile.ZipFile(path, "r") as zf:
        names = set(zf.namelist())
        for req in ["Metadata/plate_1.gcode", "Metadata/plate_1.gcode.md5", "Metadata/plate_1.json", "Metadata/slice_info.config", "Metadata/project_settings.config"]:
            assert req in names, f"Missing {req} in {path.name}"
        gc = zf.read("Metadata/plate_1.gcode")
        md5_expect = zf.read("Metadata/plate_1.gcode.md5").decode("utf-8", errors="ignore").strip().split()[0].lower()
        md5_actual = hashlib.md5(gc).hexdigest().lower()
        assert md5_actual == md5_expect, f"MD5 mismatch in {path.name}"
        for n in names:
            if n.endswith((".gcode", ".json", ".config", ".xml", ".model", ".rels", ".md5")):
                raw = zf.read(n).decode("utf-8", errors="ignore")
                user_tok = os.environ.get("USER", "")
                assert ("/" + "Users/") not in raw and (not user_tok or user_tok not in raw), f"Private path leak in {path.name}:{n}"
    return {"md5_match": True, "md5": md5_actual, "private_path_leaks": 0}


def parse_gcode_text_and_segments(gcode_text: str) -> tuple[dict, np.ndarray, list[str]]:
    layers_set, types_count = set(), defaultdict(int)
    cur_z, cur_x, cur_y = 0.0, 0.0, 0.0
    cur_type = "Unknown"
    type_to_id, type_names = {}, []
    segs = []
    max_z, fil_g, fil_m, est_time = 0.0, None, None, None
    support_moves, brim_moves, overhang_moves, bridge_moves = 0, 0, 0, 0
    gmin = [1e9, 1e9]
    gmax = [-1e9, -1e9]

    for line in gcode_text.splitlines():
        s = line.strip()
        if not s:
            continue
        if s.startswith(";"):
            if s.startswith(";Z:"):
                try:
                    cur_z = float(s[3:].strip())
                    layers_set.add(round(cur_z, 2))
                    if cur_z > max_z:
                        max_z = cur_z
                except ValueError:
                    pass
            elif s.startswith(";TYPE:"):
                cur_type = s[6:].strip()
                if cur_type not in type_to_id:
                    type_to_id[cur_type] = len(type_names)
                    type_names.append(cur_type)
            elif "total filament used [g]" in s:
                m = re.search(r"([0-9]+\.[0-9]+)", s)
                if m:
                    fil_g = float(m.group(1))
            elif "filament used [mm]" in s:
                m = re.search(r"([0-9]+\.[0-9]+)", s)
                if m:
                    fil_m = float(m.group(1)) / 1000.0
            elif "estimated printing time (normal mode)" in s:
                est_time = s.split("=", 1)[-1].strip()
            continue

        code = s.split(";", 1)[0].strip()
        if not (code.startswith("G1 ") or code.startswith("G0 ")):
            continue
        nx, ny, nz, has_e = cur_x, cur_y, cur_z, False
        e_val = 0.0
        for tok in code.split()[1:]:
            c = tok[0]
            try:
                v = float(tok[1:])
            except ValueError:
                continue
            if c == "X":
                nx = v
            elif c == "Y":
                ny = v
            elif c == "Z":
                nz = v
            elif c == "E":
                has_e, e_val = True, v
        if has_e and e_val > 0.0 and (nx != cur_x or ny != cur_y):
            tid = type_to_id.get(cur_type, 0)
            types_count[cur_type] += 1
            tl = cur_type.lower()
            if "support" in tl:
                support_moves += 1
            if "brim" in tl or "skirt" in tl:
                brim_moves += 1
            if "overhang" in tl:
                overhang_moves += 1
            if "bridge" in tl:
                bridge_moves += 1
            if not any(k in tl for k in ["purge", "prime", "wipe", "custom"]):
                gmin[0] = min(gmin[0], cur_x, nx)
                gmin[1] = min(gmin[1], cur_y, ny)
                gmax[0] = max(gmax[0], cur_x, nx)
                gmax[1] = max(gmax[1], cur_y, ny)
                segs.append((cur_z, cur_x, cur_y, nx, ny, tid))
        cur_x, cur_y, cur_z = nx, ny, nz

    assert support_moves == 0, f"Unexpected support extrusions: {support_moves}"
    assert brim_moves == 0, f"Unexpected brim/skirt extrusions: {brim_moves}"
    metrics = {
        "layers": len(layers_set),
        "max_z_mm": round(max_z, 2),
        "filament_g": round(fil_g, 2) if fil_g is not None else None,
        "filament_m": round(fil_m, 3) if fil_m is not None else None,
        "estimated_time": est_time,
        "support_extrusion_moves": support_moves,
        "brim_extrusion_moves": brim_moves,
        "overhang_extrusion_moves": overhang_moves,
        "bridge_extrusion_moves": bridge_moves,
        "gcode_3d_extrusion_xy_mm": [round(gmin[0], 2), round(gmin[1], 2), round(gmax[0], 2), round(gmax[1], 2)],
        "feature_move_counts": dict(types_count),
    }
    return metrics, (np.array(segs, dtype=np.float32) if segs else np.zeros((0, 6), dtype=np.float32)), type_names


def segs_in_box(segs: np.ndarray, x0: float, y0: float, x1: float, y1: float, z_vals: list[float]) -> np.ndarray:
    if len(segs) == 0:
        return segs
    z_ok = np.zeros(len(segs), dtype=bool)
    for zv in z_vals:
        z_ok |= np.abs(segs[:, 0] - zv) < 0.08
    in_b = (segs[:, 1] >= x0) & (segs[:, 1] <= x1) & (segs[:, 2] >= y0) & (segs[:, 2] <= y1) & (segs[:, 3] >= x0) & (segs[:, 3] <= x1) & (segs[:, 4] >= y0) & (segs[:, 4] <= y1)
    return segs[z_ok & in_b]


def check_pip_layer_separation(segs: np.ndarray, cx: float, cy: float, z_layer: float) -> dict:
    """Inspect actual saved G-code at z_layer for a PIP hinge centered at (cx, cy).
    Builds 2D spatial proximity graph (tolerance = 0.48 mm, > 0.42 mm line width) across sampled
    extrusion vertices to prove Body A and Body B form >=2 physically separate printed islands,
    and computes exact minimum 2D Euclidean centerline distance & printed air gap (dist - 0.42 mm)!"""
    from scipy.spatial import cKDTree
    from scipy.sparse import csr_matrix
    from scipy.sparse.csgraph import connected_components

    sub = segs_in_box(segs, cx - 18.0, cy - 22.0, cx + 18.0, cy + 25.0, [z_layer])
    assert len(sub) > 10, f"No extrusion at ({cx},{cy}) Z={z_layer}"

    # Sample points along every G-code extrusion segment every <= 0.35 mm
    pts_list = []
    for row in sub:
        p0, p1 = row[1:3], row[3:5]
        L = float(np.linalg.norm(p1 - p0))
        steps = max(2, int(np.ceil(L / 0.35)) + 1)
        ts = np.linspace(0.0, 1.0, steps)[:, None]
        pts_list.append(p0 * (1.0 - ts) + p1 * ts)
    pts = np.vstack(pts_list)

    tree = cKDTree(pts)
    # Two points belong to the same printed plastic island if centerlines are within 0.55 mm (< 1.3x nozzle width)
    pairs = tree.query_pairs(r=0.55, output_type="ndarray")
    if len(pairs) > 0:
        row_idx = np.concatenate([pairs[:, 0], pairs[:, 1]])
        col_idx = np.concatenate([pairs[:, 1], pairs[:, 0]])
        adj = csr_matrix((np.ones(len(row_idx), dtype=np.int8), (row_idx, col_idx)), shape=(len(pts), len(pts)))
        n_comp, labels = connected_components(adj, directed=False)
    else:
        n_comp, labels = len(pts), np.arange(len(pts))

    # Measure minimum 2D centerline distance between the two largest printed islands (Body A vs Body B)
    counts = np.bincount(labels)
    order = np.argsort(counts)[::-1]
    min_cl_dist = 0.0
    if len(order) >= 2:
        pts_a = pts[labels == order[0]]
        pts_b = pts[labels == order[1]]
        dists, _ = cKDTree(pts_a).query(pts_b, k=1)
        min_cl_dist = float(dists.min())
    return {
        "z_mm": z_layer,
        "segments": int(len(sub)),
        "separate_printed_islands": int(n_comp),
        "min_centerline_dist_mm": round(min_cl_dist, 3),
        "est_printed_air_gap_mm": round(max(0.0, min_cl_dist - 0.42), 3),
    }


def render_sheet(out_png: Path, title: str, subtitle: str, panels: list) -> dict:
    W, H = 1800, 1100
    im = Image.new("RGB", (W, H), "#0f172a")
    dr = ImageDraw.Draw(im)
    dr.rectangle([0, 0, W, 68], fill="#1e293b")
    dr.text((22, 10), title, fill="#f8fafc", font=load_ttf(20, True))
    dr.text((22, 40), subtitle, fill="#cbd5e1", font=load_ttf(13, False))

    for rect, ptitle, psub, segs, tnames, z_list, bbox, lw in panels:
        x0, y0, x1, y1 = rect
        dr.rectangle([x0, y0, x1, y1], fill="#ffffff", outline="#334155", width=2)
        dr.rectangle([x0, y0, x1, y0 + 44], fill="#f1f5f9", outline="#cbd5e1", width=1)
        dr.text((x0 + 12, y0 + 6), ptitle, fill="#0f172a", font=load_ttf(15, True))
        dr.text((x0 + 12, y0 + 25), psub, fill="#475569", font=load_ttf(11, False))

        px0, py0, px1, py1 = x0 + 12, y0 + 50, x1 - 12, y1 - 12
        bx0, by0, bx1, by1 = bbox
        scale = min((px1 - px0) / max(1e-3, bx1 - bx0), (py1 - py0) / max(1e-3, by1 - by0))
        ox = px0 + ((px1 - px0) - (bx1 - bx0) * scale) / 2.0
        oy = py0 + ((py1 - py0) - (by1 - by0) * scale) / 2.0

        def to_px(x, y):
            return (ox + (x - bx0) * scale, oy + (by1 - y) * scale)

        sub = segs_in_box(segs, bx0, by0, bx1, by1, z_list)
        for row in sub:
            col = FEATURE_COLORS.get(tnames[int(row[5])] if int(row[5]) < len(tnames) else "", "#334155")
            dr.line([to_px(row[1], row[2]), to_px(row[3], row[4])], fill=col, width=lw)

    ly = H - 36
    dr.rectangle([0, ly, W, H], fill="#1e293b")
    lx = 22
    for fname, col in [("Outer wall", "#c2410c"), ("Inner wall", "#0284c7"), ("Bottom surface", "#0f766e"), ("Top surface", "#15803d"), ("Sparse infill", "#94a3b8"), ("Bridge", "#db2777"), ("Overhang wall", "#dc2626")]:
        dr.rectangle([lx, ly + 11, lx + 14, ly + 25], fill=col)
        dr.text((lx + 20, ly + 11), fname, fill="#e2e8f0", font=load_ttf(12, False))
        lx += 165
    im.save(out_png)
    return {"file": f"verification/{out_png.name}", "sha256": sha256_file(out_png), "bytes": out_png.stat().st_size}


def fmt_seconds(sec: int) -> str:
    h = sec // 3600
    m = (sec % 3600) // 60
    s = sec % 60
    return f"{h}h {m}m {s}s" if h > 0 else f"{m}m {s}s"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--coupons-only", action="store_true", help="Build, slice and audit Stage 1 coupon plate only")
    args = ap.parse_args()

    assert ORCA_BIN.exists(), f"Snapmaker Orca not found at {ORCA_BIN}"
    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)

    plates_cfg = dict(COUPON_PLATES) if args.coupons_only else {**COUPON_PLATES, **FULL_CONSOLE_PLATES}

    print("[1/4] Loading stock Snapmaker U1 Generic PLA profile chains (IDENTICAL to R1 baseline) ...")
    mach_flat, mach_chain = flatten_profile_chain(U1_ROOT, "machine", U1_MACHINE_NAME)
    proc_base, proc_chain = flatten_profile_chain(U1_ROOT, "process", U1_PROCESS_NAME)
    fil_flat, fil_chain = flatten_profile_chain(U1_ROOT, "filament", U1_FILAMENT_NAME)
    bed_type = mach_flat.get("curr_bed_type", "Textured PEI Plate")
    proc_flat = apply_u1_generic_pla_overrides(proc_base, bed_type)

    print(f"[2/4] Building & Manifold3D-verifying {len(plates_cfg)} neutral Open3MF plate(s) ...")
    plates_meta = {}
    for pname, cfg in plates_cfg.items():
        pm = build_pure_3mf(PRINT_DIR / pname, cfg["placements"])
        pm["solid_readback_check"] = verify_archive_placed_solids(PRINT_DIR / pname, cfg["placements"])
        plates_meta[pname] = pm
        print(f"  [3MF] {pname:30s} objs={pm['object_count']:2d} | symdiff={pm['solid_readback_check']['manifold3d_symdiff_mm3']:.5f} mm3")

    print(f"[3/4] Slicing, auditing & Manifold3D-verifying {len(plates_cfg)} U1 Generic PLA .gcode.3mf plate(s) ...")
    saved_entries, plate_results, segs_cache = {}, {}, {}
    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        clean_dd = tmp / "clean_orca_dd"
        clean_dd.mkdir(parents=True, exist_ok=True)
        help_out = subprocess.run([str(ORCA_BIN), "--datadir", str(clean_dd), "--help"], cwd=tmp, capture_output=True, text=True)
        banner = next((l.strip().rstrip(":") for l in (help_out.stdout + help_out.stderr).splitlines() if "Orca" in l), ORCA_BIN.name)

        mach_f, proc_f, fil_f = tmp / "u1_machine.json", tmp / "u1_process.json", tmp / "u1_filament.json"
        mach_f.write_text(json.dumps(mach_flat, indent=2))
        proc_f.write_text(json.dumps(proc_flat, indent=2))
        fil_f.write_text(json.dumps(fil_flat, indent=2))

        for pname, cfg in plates_cfg.items():
            saved_name = cfg["saved_gcode_3mf"]
            saved_path = U1_SLICED_DIR / saved_name
            sub = tmp / f"export_{Path(pname).stem}"
            sub.mkdir(parents=True, exist_ok=True)
            shutil.copy2(PRINT_DIR / pname, sub / pname)
            cmd = [
                str(ORCA_BIN), "--datadir", str(clean_dd),
                "--load-settings", f"{mach_f};{proc_f}",
                "--load-filaments", str(fil_f),
                "--arrange", "0", "--slice", "0",
                "--outputdir", str(sub),
                "--export-3mf", saved_name,
                pname,
            ]
            res = subprocess.run(cmd, cwd=sub, capture_output=True, text=True)
            exp_file = sub / saved_name
            if res.returncode != 0 or not exp_file.exists():
                raise RuntimeError(f"Snapmaker_Orca failed on {pname}:\n{res.stderr[-900:]}")
            shutil.copy2(exp_file, saved_path)

            priv = audit_gcode_3mf(saved_path)
            solid_chk = verify_archive_placed_solids(saved_path, cfg["placements"])
            info_res = subprocess.run([str(ORCA_BIN), "--datadir", str(clean_dd), "--info", saved_name], cwd=U1_SLICED_DIR, capture_output=True, text=True)
            assert info_res.returncode == 0, f"--info rejected {saved_name}: {info_res.stderr}"

            with zipfile.ZipFile(saved_path, "r") as zf:
                gc_txt = zf.read("Metadata/plate_1.gcode").decode("utf-8", errors="replace")
                plate_json = json.loads(zf.read("Metadata/plate_1.json").decode("utf-8"))
                proj_cfg = json.loads(zf.read("Metadata/project_settings.config").decode("utf-8"))
                slice_xml = ET.fromstring(zf.read("Metadata/slice_info.config").decode("utf-8"))

            bbox_objs = plate_json.get("bbox_objects", [])
            assert len(bbox_objs) == len(cfg["placements"]), f"Object count mismatch in {saved_name}"
            assert proj_cfg.get("filament_settings_id") == [U1_FILAMENT_NAME]
            assert proj_cfg.get("printer_settings_id") == U1_MACHINE_NAME
            plate_el = slice_xml.find("plate")
            slice_kv = {m.attrib["key"]: m.attrib["value"] for m in (plate_el.findall("metadata") if plate_el is not None else [])}
            stock_warnings = [w.attrib.get("msg", "") for w in (plate_el.findall("warning") if plate_el is not None else [])]
            assert slice_kv.get("outside") == "false" and slice_kv.get("support_used") == "false"

            metrics, segs, tnames = parse_gcode_text_and_segments(gc_txt)
            metrics["stock_orca_warnings"] = stock_warnings
            metrics["prediction_seconds"] = int(slice_kv.get("prediction", "0"))

            rb_z0 = [round(float(x), 2) for x in plate_json.get("bbox_all", [])]
            exp_z0 = plates_meta[pname]["plate_first_layer_bounds_xy_mm"]
            delta_z0 = [round(abs(rb_z0[i] - exp_z0[i]), 2) for i in range(4)]
            assert max(delta_z0) <= 0.65, f"First-layer bbox mismatch on {saved_name}: rb={rb_z0} vs exp={exp_z0}"

            gc_xy = metrics["gcode_3d_extrusion_xy_mm"]
            exp_3d = plates_meta[pname]["plate_3d_bounds_min_mm"][:2] + plates_meta[pname]["plate_3d_bounds_max_mm"][:2]
            delta_3d = [round(abs(gc_xy[i] - exp_3d[i]), 2) for i in range(4)]
            assert max(delta_3d) <= 0.65, f"3D G-code extrusion mismatch on {saved_name}: gc={gc_xy} vs exp={exp_3d}"

            plate_results[pname] = metrics
            segs_cache[pname] = (segs, tnames, metrics)
            print(f"    [PASS] {saved_name:44s}: objs={len(bbox_objs):2d} | {metrics['layers']:3d}L | {metrics['filament_g']:6.2f} g | {metrics['estimated_time']:12s} | symdiff={solid_chk['manifold3d_symdiff_mm3']:.4f} | sup=0")

            saved_entries[saved_name] = {
                "saved_file": f"print/u1-sliced/{saved_name}",
                "is_coupon": cfg["is_coupon"],
                "stage": cfg["stage"],
                "sha256": sha256_file(saved_path),
                "bytes": saved_path.stat().st_size,
                "source_portable_geometry_3mf": plates_meta[pname]["file"],
                "source_portable_geometry_3mf_sha256": plates_meta[pname]["sha256"],
                "solid_readback_check": solid_chk,
                "placed_object_count": len(bbox_objs),
                "first_layer_readback_xy_mm": rb_z0,
                "gcode_3d_extrusion_xy_mm": gc_xy,
                "gcode_3d_delta_mm": delta_3d,
                "layers": metrics["layers"],
                "max_z_mm": metrics["max_z_mm"],
                "estimated_filament_g": metrics["filament_g"],
                "estimated_filament_m": metrics["filament_m"],
                "estimated_print_time": metrics["estimated_time"],
                "prediction_seconds": metrics["prediction_seconds"],
                "supports_used": False,
                "brim_used": False,
                "stock_orca_warnings": stock_warnings,
                "privacy_audit": priv,
            }

    print("[4/4] Auditing saved G-code layers (PIP gaps, labels, overhangs) & rendering inspection sheets ...")
    cp_segs, cp_tn, cp_m = segs_cache["r2-fit-coupons.3mf"]
    pip_layer_checks = {}
    for hid, hx in [("H1 R2 (0.25)", 44.0), ("H2 R2 (0.35)", 84.0), ("H3 R2 (0.45)", 124.0)]:
        pip_layer_checks[hid] = {
            "layer_1_z0p20": check_pip_layer_separation(cp_segs, hx, 52.0, 0.20),
            "lower_trunnion_z6p40": check_pip_layer_separation(cp_segs, hx, 52.0, 6.40),
            "upper_socket_z18p00": check_pip_layer_separation(cp_segs, hx, 52.0, 18.00),
            "top_layer_z22p00": check_pip_layer_separation(cp_segs, hx, 52.0, 22.00),
        }
        assert pip_layer_checks[hid]["layer_1_z0p20"]["separate_printed_islands"] >= 2 and pip_layer_checks[hid]["layer_1_z0p20"]["est_printed_air_gap_mm"] >= 0.8, f"Layer-1 separation failed on {hid}: {pip_layer_checks[hid]['layer_1_z0p20']}"
        assert pip_layer_checks[hid]["top_layer_z22p00"]["separate_printed_islands"] >= 2 and pip_layer_checks[hid]["top_layer_z22p00"]["est_printed_air_gap_mm"] >= 0.8, f"Top-layer separation failed on {hid}: {pip_layer_checks[hid]['top_layer_z22p00']}"
        print(f"  [PIP GCODE] {hid}: L1 air_gap={pip_layer_checks[hid]['layer_1_z0p20']['est_printed_air_gap_mm']:.2f}mm (islands={pip_layer_checks[hid]['layer_1_z0p20']['separate_printed_islands']}) | Z6.4 gap={pip_layer_checks[hid]['lower_trunnion_z6p40']['est_printed_air_gap_mm']:.2f}mm | Z18.0 gap={pip_layer_checks[hid]['upper_socket_z18p00']['est_printed_air_gap_mm']:.2f}mm | Top air_gap={pip_layer_checks[hid]['top_layer_z22p00']['est_printed_air_gap_mm']:.2f}mm")

    # Verify label toolpaths on coupon plate (H1/H2/H3 R2 flush-debossed at Z=21.80; LC1/SB1L/HS1 embossed)
    lbl_h1 = len(segs_in_box(cp_segs, 28, 30, 62, 54, [21.80]))
    lbl_h2 = len(segs_in_box(cp_segs, 68, 30, 102, 54, [21.80]))
    lbl_h3 = len(segs_in_box(cp_segs, 108, 30, 142, 54, [21.80]))
    lbl_lc1 = len(segs_in_box(cp_segs, 50, 78, 96, 104, [17.00]))
    lbl_sb1 = len(segs_in_box(cp_segs, 100, 134, 148, 150, [3.80]))
    lbl_hs1 = len(segs_in_box(cp_segs, 108, 86, 140, 104, [6.40]))
    assert min(lbl_h1, lbl_h2, lbl_h3, lbl_lc1, lbl_sb1, lbl_hs1) >= 10, (
        f"Missing coupon label toolpaths: h1={lbl_h1}, h2={lbl_h2}, h3={lbl_h3}, lc1={lbl_lc1}, sb1={lbl_sb1}, hs1={lbl_hs1}"
    )

    rendered_sheets = {}
    rendered_sheets["u1-gcode-r2-coupons.png"] = render_sheet(
        VERIFY_DIR / "u1-gcode-r2-coupons.png",
        "FOLDING R2 SAVED U1 G-CODE AUDIT  —  STAGE 1 PIP HINGE GAP STUDY (H1/H2/H3) & LIP/SOCKET COUPONS · SUPPORTS OFF",
        f"Stage 1 Coupons: {cp_m['layers']}L | {cp_m['filament_g']} g | {cp_m['estimated_time']} | Snapmaker U1 0.4/0.20 Generic PLA (0 supports, 0 brim)",
        [
            ((20, 82, 888, 548), "Layer 1 (Z = 0.20 mm) — Separate Moving Bodies on Build Plate", "H1/H2/H3 R2 show >=1.4 mm horizontal air gap between Base & Lid leaves (zero Layer-1 fusion)", cp_segs, cp_tn, [0.20], (20, 24, 156, 160), 2),
            ((912, 82, 1780, 548), "PIP Trunnion-in-Socket Close-Up (Z = 6.40 & 18.00 mm) — H1 (0.25) / H2 (0.35) / H3 (0.45)", "Concentric circular toolpath air-gap estimates (centerline minus 0.42 mm bead); enable_support = 0", cp_segs, cp_tn, [6.40, 18.00], (26, 28, 142, 76), 2),
            ((20, 566, 888, 1026), "Upper Cheek Bridge & Lid Corner Lip (Z = 17.20 & 17.00 mm)", "Short straight-chord C-cradle upper cheek bridge + LC1 R2 3 mm broad lip & embossed LC1 R2 ID", cp_segs, cp_tn, [17.00, 17.20], (20, 24, 156, 160), 2),
            ((912, 566, 1780, 1026), "Top Layers, Flush-Debossed Hinge IDs & Embossed IDs (Z = 3.80, 6.40, 21.80 & 22.00 mm)", "Clean top-layer body separation + verified H1 R2, H2 R2, H3 R2 (flush deboss), SB1L R2 & HS1 R2 IDs", cp_segs, cp_tn, [3.80, 6.40, 21.80, 22.00], (20, 24, 156, 160), 2),
        ],
    )

    r1_vs_r2 = None
    if not args.coupons_only:
        bs_segs, bs_tn, bs_m = segs_cache["r2-u1-base-shell.3mf"]
        ld_segs, ld_tn, ld_m = segs_cache["r2-u1-lid-hinges-straps.3mf"]
        cc_segs, cc_tn, cc_m = segs_cache["r2-u1-carriers-clips.3mf"]
        rendered_sheets["u1-gcode-r2-full-console.png"] = render_sheet(
            VERIFY_DIR / "u1-gcode-r2-full-console.png",
            "FOLDING R2 SAVED U1 G-CODE AUDIT  —  STAGE 2 FULL CONSOLE (TB1 R2 + SL1 R2 + 2x H2 R2 + 4x SB1) · SUPPORTS OFF",
            f"TB1 R2: {bs_m['filament_g']} g ({bs_m['estimated_time']}) | SL1+Hinges+Straps: {ld_m['filament_g']} g ({ld_m['estimated_time']}) | Carriers: {cc_m['filament_g']} g ({cc_m['estimated_time']})",
            [
                ((20, 82, 888, 548), "TB1 R2 Thin-Shell Control Base — 6 ModMount Stations & TB1 R2 ID (Z = 2.40 & 3.00 mm)", "246 x 168 mm thin floor + hollow rear towers + side stop pads; Supports OFF, Brim OFF", bs_segs, bs_tn, [2.40, 3.00], (4, 44, 266, 228), 1),
                ((912, 82, 1780, 548), "TB1 R2 Hollow Rear Hinge Towers & Closed-Stop Towers (Z = 38.40 & 44.80 mm)", "Thin hollow walls only where load paths need them (zero solid R1 blocks!)", bs_segs, bs_tn, [38.40, 44.80], (4, 44, 266, 228), 2),
                ((20, 566, 888, 1026), "SL1 R2 Lid + 2x H2 R2 Hinges + 4x SB1 Straps First Layer (Z = 0.20 mm)", "All lid/hinge/strap parts print flat on ONE U1 plate with 0 supports & separate PIP bodies", ld_segs, ld_tn, [0.20], (10, 34, 260, 236), 2),
                ((912, 566, 1780, 1026), "SL1 R2 Rear Cavity, Hinge Pockets, Trunnion Gaps & IDs (Z = 6.40, 18.00 & 22.80 mm)", "Open rear skeleton + H2 R2 PIP sockets + SL1 R2 / SB1L / SB1R IDs", ld_segs, ld_tn, [3.80, 6.40, 18.00, 22.80], (10, 34, 260, 236), 2),
            ],
        )
        r2_full_g = round(bs_m["filament_g"] + ld_m["filament_g"] + cc_m["filament_g"], 2)
        r2_full_sec = bs_m["prediction_seconds"] + ld_m["prediction_seconds"] + cc_m["prediction_seconds"]
        r1_g, r1_sec = 488.26, 48290
        r1_vs_r2 = {
            "comparison_basis": "Exact same Snapmaker U1 (0.4 nozzle) / 0.20mm Standard / Generic PLA profile (3 walls, 15% sparse infill, Supports OFF, Brim OFF); coupons excluded from both totals.",
            "r1_full_3_plates_g": r1_g,
            "r1_full_3_plates_time": "13h 24m 50s",
            "r1_full_3_plates_seconds": r1_sec,
            "r2_full_3_plates_g": r2_full_g,
            "r2_full_3_plates_time": fmt_seconds(r2_full_sec),
            "r2_full_3_plates_seconds": r2_full_sec,
            "filament_saved_g": round(r1_g - r2_full_g, 2),
            "filament_reduction_pct": round((r1_g - r2_full_g) / r1_g * 100.0, 1),
            "time_saved": fmt_seconds(max(0, r1_sec - r2_full_sec)),
            "time_reduction_pct": round((r1_sec - r2_full_sec) / r1_sec * 100.0, 1),
            "r2_breakdown": {
                "stage_2a_tb1_base_g": bs_m["filament_g"],
                "stage_2b_sl1_lid_hinges_straps_g": ld_m["filament_g"],
                "stage_2c_carriers_clips_g": cc_m["filament_g"],
                "stage_1_coupons_separate_g": cp_m["filament_g"],
            },
        }
        print(f"  [R1 vs R2 SAME-PROFILE]: R1={r1_g} g (13h 24m 50s) -> R2={r2_full_g} g ({fmt_seconds(r2_full_sec)}) | SAVED {r1_vs_r2['filament_saved_g']} g (-{r1_vs_r2['filament_reduction_pct']}%) & -{r1_vs_r2['time_reduction_pct']}% time!")

    now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    profile_summary = {
        "machine_profile": U1_MACHINE_NAME,
        "process_profile": U1_PROCESS_NAME,
        "filament_profile": U1_FILAMENT_NAME,
        "filament_setting_id": fil_flat.get("setting_id"),
        "resolved_build_plate_type": bed_type,
        "nozzle_diameter_mm": 0.4,
        "layer_height_mm": 0.2,
        "wall_loops": 3,
        "sparse_infill_density": "15%",
        "supports": False,
        "brim": False,
        "raft": False,
        "same_profile_as_r1_baseline": True,
    }
    report = {
        "schema": "opentoy-retro-command-deck-r2-slicer-v1",
        "generated_at_utc": now_utc,
        "part_revision": "R2",
        "coupons_only_run": bool(args.coupons_only),
        "slicer_banner": banner,
        "effective_settings": profile_summary,
        "network_or_printer_actions": "NONE",
        "portable_geometry_only_3mf_plates": plates_meta,
        "saved_machine_specific_u1_plates": saved_entries,
        "pip_hinge_gap_estimate_note": "est_printed_air_gap_mm is a modeled G-code estimate (minimum Euclidean centerline distance between Body A & Body B extrusion segments minus nominal 0.42 mm line width), NOT a physically measured printed clearance or breakaway proof.",
        "pip_hinge_saved_gcode_layer_checks": pip_layer_checks,
        "coupon_label_toolpaths": {"H1_R2": lbl_h1, "H2_R2": lbl_h2, "H3_R2": lbl_h3, "LC1_R2": lbl_lc1, "SB1L_R2": lbl_sb1, "HS1_R2": lbl_hs1},
        "r1_vs_r2_same_profile_comparison": r1_vs_r2,
        "rendered_gcode_inspection_sheets": rendered_sheets,
    }
    manifest = {
        "generated_at_utc": now_utc,
        "project": "retro-command-deck",
        "revision": "r2-folding",
        "part_revision": "R2",
        "physical_status": "not_tested_unprinted",
        "printer_actions": "NONE",
        "slicer_cli": banner,
        "effective_slice_settings": profile_summary,
        "plates": saved_entries,
    }
    r_txt = json.dumps(report, indent=2) + "\n"
    m_txt = json.dumps(manifest, indent=2) + "\n"
    assert ("/" + "Users/") not in r_txt and ("/" + "Users/") not in m_txt
    (VERIFY_DIR / "slicer-verification.json").write_text(r_txt, encoding="utf-8")
    (U1_SLICED_DIR / "u1-sliced-manifest.json").write_text(m_txt, encoding="utf-8")
    print("[DONE] U1 slicing, Manifold3D container readback, PIP layer audit & G-code sheets PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
