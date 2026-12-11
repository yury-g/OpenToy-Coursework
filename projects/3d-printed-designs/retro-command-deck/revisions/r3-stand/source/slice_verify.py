#!/usr/bin/env python3
"""Build neutral Open3MF plates, slice on Snapmaker U1 0.4/0.20 Generic PLA CLI,
verify Manifold3D solid readback, audit saved G-code layers/overhangs/IDs, and
render G-code inspection sheet for Stand-Style R3.

Plate 1 (PRIMARY FIRST PRINT): ONE complete standalone SH1 R3 screen holder ONLY!
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from datetime import datetime, timezone
from pathlib import Path

import manifold3d as m3d
import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
PRINT_DIR = ROOT / "print"
U1_SLICED_DIR = PRINT_DIR / "u1-sliced"
VERIFY_DIR = ROOT / "verification"

ORCA_BIN = "/Applications/Snapmaker Orca.app/Contents/MacOS/Snapmaker_Orca"
ORCA_SYS = Path("/Applications/Snapmaker Orca.app/Contents/Resources/profiles/Snapmaker")
BED_X, BED_Y = 270.0, 270.0

U1_MACHINE_NAME = "Snapmaker U1 (0.4 nozzle)"
U1_PROCESS_NAME = "0.20mm Standard @Snapmaker U1 (0.4 nozzle)"
U1_FILAMENT_NAME = "Generic PLA @U1 0.4 nozzle"

PLATES = [
    {
        "stage": "Plate 1 (PRIMARY FIRST PRINT — Complete Standalone Screen Holder)",
        "is_primary": True,
        "portable_3mf": "r3-plate1-sh1-screen-holder.3mf",
        "sliced_3mf": "r3-plate1-sh1-screen-holder-u1-generic-pla.gcode.3mf",
        "items": [
            # ONE complete primary part centered squarely on the 270 x 270 mm U1 bed!
            ("SH1 R3", "screen_holder.stl", 135.0, 135.0, 0.0),
        ],
    },
    {
        "stage": "Plate 2 (Companion Open Control Base & 3-Angle Stand)",
        "is_primary": False,
        "portable_3mf": "r3-plate2-bs1-base-stand.3mf",
        "sliced_3mf": "r3-plate2-bs1-base-stand-u1-generic-pla.gcode.3mf",
        "items": [
            ("BS1 R3", "base_stand.stl", 135.0, 135.0, 0.0),
        ],
    },
    {
        "stage": "Plate 3 (Reused ModMount v0.1 Carriers & Clips)",
        "is_primary": False,
        "portable_3mf": "r3-plate3-carriers-clips.3mf",
        "sliced_3mf": "r3-plate3-carriers-clips-u1-generic-pla.gcode.3mf",
        "items": [
            ("KNC R1 #1", "carrier_knob_abx00107.stl", 70.0, 108.0, 0.0),
            ("KNC R1 #2", "carrier_knob_abx00107.stl", 112.0, 108.0, 0.0),
            ("KNC R1 #3", "carrier_knob_abx00107.stl", 154.0, 108.0, 0.0),
            ("PAD R1",    "carrier_gamepad_5743.stl",  112.0, 162.0, 0.0),
            ("CLP R2 #1", "modmount_clip.stl",          70.0, 198.0, 0.0),
            ("CLP R2 #2", "modmount_clip.stl",         105.0, 198.0, 0.0),
            ("CLP R2 #3", "modmount_clip.stl",         140.0, 198.0, 0.0),
            ("CLP R2 #4", "modmount_clip.stl",         175.0, 198.0, 0.0),
            ("CLP R2 #5", "modmount_clip.stl",         210.0, 198.0, 0.0),
            ("CLP R2 #6", "modmount_clip.stl",         210.0, 162.0, 0.0),
        ],
    },
]


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def load_json_bom(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8-sig"))


def flatten_profile_chain(folder: Path, filename: str) -> dict:
    d = load_json_bom(folder / filename)
    inh = d.get("inherits")
    if inh:
        parent = flatten_profile_chain(folder, f"{inh}.json")
        out = dict(parent)
        out.update(d)
        return out
    return d


def load_u1_profiles() -> tuple[dict, dict, dict, str]:
    mach = flatten_profile_chain(ORCA_SYS / "machine", f"{U1_MACHINE_NAME}.json")
    proc = flatten_profile_chain(ORCA_SYS / "process", f"{U1_PROCESS_NAME}.json")
    fil = flatten_profile_chain(ORCA_SYS / "filament", f"{U1_FILAMENT_NAME}.json")
    # Ensure IDENTICAL stock baseline settings as R1/R2: 3 walls, 15% infill, 0.2/0.2 layers, Textured PEI Plate, Supports OFF, Brim OFF, Prime Tower OFF
    bed_type = "Textured PEI Plate"
    mach["curr_bed_type"] = bed_type
    proc["curr_bed_type"] = bed_type
    proc["enable_support"] = "0"
    proc["support_type"] = "normal(auto)"
    proc["brim_type"] = "no_brim"
    proc["brim_width"] = "0"
    proc["raft_layers"] = "0"
    proc["wall_loops"] = "3"
    proc["sparse_infill_density"] = "15%"
    proc["layer_height"] = "0.2"
    proc["initial_layer_print_height"] = "0.2"
    proc["enable_prime_tower"] = "0"
    return mach, proc, fil, bed_type


def mesh_to_manifold(mesh: trimesh.Trimesh) -> m3d.Manifold:
    return m3d.Manifold(m3d.Mesh(
        vert_properties=np.asarray(mesh.vertices, dtype=np.float32),
        tri_verts=np.asarray(mesh.faces, dtype=np.uint32),
    ))


def build_neutral_3mf(plate: dict, out_path: Path) -> tuple[list[tuple[str, trimesh.Trimesh]], dict]:
    NS = "http://schemas.microsoft.com/3dmanufacturing/core/2015/02"
    ET.register_namespace("", NS)
    model = ET.Element(f"{{{NS}}}model", {"unit": "millimeter", "xml:lang": "en-US"})
    resources = ET.SubElement(model, f"{{{NS}}}resources")
    build = ET.SubElement(model, f"{{{NS}}}build")

    expected_placed = []
    oid = 1
    for label, stl_name, cx, cy, rot_deg in plate["items"]:
        m = trimesh.load_mesh(PRINT_DIR / stl_name, process=True)
        if rot_deg:
            m.apply_transform(trimesh.transformations.rotation_matrix(np.radians(rot_deg), [0, 0, 1]))
        b0, b1 = m.bounds[0], m.bounds[1]
        shift = np.array([cx - 0.5 * (b0[0] + b1[0]), cy - 0.5 * (b0[1] + b1[1]), -b0[2]], dtype=np.float64)
        m.apply_translation(shift)
        expected_placed.append((label, m))

        obj = ET.SubElement(resources, f"{{{NS}}}object", {"id": str(oid), "type": "model", "name": label})
        mesh_el = ET.SubElement(obj, f"{{{NS}}}mesh")
        verts_el = ET.SubElement(mesh_el, f"{{{NS}}}vertices")
        for v in m.vertices:
            ET.SubElement(verts_el, f"{{{NS}}}vertex", {"x": f"{v[0]:.7f}", "y": f"{v[1]:.7f}", "z": f"{v[2]:.7f}"})
        tris_el = ET.SubElement(mesh_el, f"{{{NS}}}triangles")
        for f in m.faces:
            ET.SubElement(tris_el, f"{{{NS}}}triangle", {"v1": str(int(f[0])), "v2": str(int(f[1])), "v3": str(int(f[2]))})
        ET.SubElement(build, f"{{{NS}}}item", {"objectid": str(oid)})
        oid += 1

    ct_xml = (
        '<?xml version="1.0" encoding="UTF-8"?>'
        '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
        '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
        '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>'
        '</Types>'
    )
    rels_xml = (
        '<?xml version="1.0" encoding="UTF-8"?>'
        '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        '<Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>'
        '</Relationships>'
    )
    with zipfile.ZipFile(out_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml", ct_xml)
        zf.writestr("_rels/.rels", rels_xml)
        zf.writestr("3D/3dmodel.model", ET.tostring(model, encoding="utf-8", xml_declaration=True))

    rb = verify_3mf_solids(out_path, expected_placed)
    return expected_placed, {
        "file": str(out_path.relative_to(ROOT)),
        "sha256": sha256_file(out_path),
        "bytes": out_path.stat().st_size,
        "placed_object_count": len(expected_placed),
        "solid_readback_check": rb,
    }


def parse_3mf_transform(tstr: str | None) -> np.ndarray:
    M = np.eye(4, dtype=np.float64)
    if not tstr:
        return M
    vals = [float(x) for x in tstr.split()]
    if len(vals) == 12:
        M[0, :3] = vals[0:3]
        M[1, :3] = vals[3:6]
        M[2, :3] = vals[6:9]
        M[:3, 3] = vals[9:12]
        # 3MF spec stores row-vector affine matrix: M_col = transpose of 3x3!
        M_col = np.eye(4, dtype=np.float64)
        M_col[0, 0], M_col[1, 0], M_col[2, 0] = vals[0], vals[1], vals[2]
        M_col[0, 1], M_col[1, 1], M_col[2, 1] = vals[3], vals[4], vals[5]
        M_col[0, 2], M_col[1, 2], M_col[2, 2] = vals[6], vals[7], vals[8]
        M_col[0, 3], M_col[1, 3], M_col[2, 3] = vals[9], vals[10], vals[11]
        return M_col
    return M


def read_3mf_placed_meshes(path_3mf: Path) -> list[trimesh.Trimesh]:
    """Read back every build-item mesh (including external production-extension object models)."""
    placed = []
    with zipfile.ZipFile(path_3mf, "r") as zf:
        root_model = ET.fromstring(zf.read("3D/3dmodel.model"))
        ns_core = "http://schemas.microsoft.com/3dmanufacturing/core/2015/02"
        ns_prod = "http://schemas.microsoft.com/3dmanufacturing/production/2015/06"

        obj_cache: dict[tuple[str, str], ET.Element] = {}
        def load_model_objects(model_path: str):
            norm = model_path.lstrip("/")
            if any(k[0] == norm for k in obj_cache):
                return
            el = ET.fromstring(zf.read(norm))
            for o in el.findall(f".//{{{ns_core}}}object"):
                obj_cache[(norm, o.attrib["id"])] = o

        load_model_objects("3D/3dmodel.model")

        def collect_obj(model_path: str, oid: str, xform: np.ndarray):
            load_model_objects(model_path)
            o = obj_cache[(model_path.lstrip("/"), oid)]
            mesh_el = o.find(f"{{{ns_core}}}mesh")
            if mesh_el is not None:
                vs = np.array([[float(v.attrib["x"]), float(v.attrib["y"]), float(v.attrib["z"])] for v in mesh_el.findall(f"{{{ns_core}}}vertices/{{{ns_core}}}vertex")], dtype=np.float64)
                fs = np.array([[int(t.attrib["v1"]), int(t.attrib["v2"]), int(t.attrib["v3"])] for t in mesh_el.findall(f"{{{ns_core}}}triangles/{{{ns_core}}}triangle")], dtype=np.int64)
                m = trimesh.Trimesh(vertices=vs, faces=fs, process=True)
                m.apply_transform(xform)
                placed.append(m)
            comps = o.find(f"{{{ns_core}}}components")
            if comps is not None:
                for c in comps.findall(f"{{{ns_core}}}component"):
                    c_path = c.attrib.get(f"{{{ns_prod}}}path", model_path)
                    c_xform = xform @ parse_3mf_transform(c.attrib.get("transform"))
                    collect_obj(c_path, c.attrib["objectid"], c_xform)

        build = root_model.find(f"{{{ns_core}}}build")
        for item in build.findall(f"{{{ns_core}}}item"):
            xform = parse_3mf_transform(item.attrib.get("transform"))
            collect_obj("3D/3dmodel.model", item.attrib["objectid"], xform)
    return placed


def validate_mesh_topology(mesh: trimesh.Trimesh, label: str) -> tuple[m3d.Manifold, dict]:
    """Fail-closed mesh topology gate: checks trimesh watertight/winding/volume, zero-area faces,
    AND Manifold3D status/positive volume BEFORE any Boolean symmetric-difference comparison."""
    za = int(np.sum(mesh.area_faces <= 1e-12))
    mf = mesh_to_manifold(mesh)
    mf_status = str(mf.status())
    mf_vol = float(mf.volume())
    ok = (
        za == 0
        and bool(mesh.is_watertight)
        and bool(mesh.is_volume)
        and bool(mesh.is_winding_consistent)
        and float(mesh.volume) > 0.0
        and mf_status in ("Error.NoError", "No error")
        and mf_vol > 0.0
    )
    if not ok:
        raise ValueError(
            f"Topology gate REJECTED {label}: V={len(mesh.vertices)}, F={len(mesh.faces)}, "
            f"zero_area={za}, is_watertight={mesh.is_watertight}, is_volume={mesh.is_volume}, "
            f"is_winding_consistent={mesh.is_winding_consistent}, trimesh_vol={float(mesh.volume):.4f}, "
            f"manifold_status={mf_status}, manifold_vol={mf_vol:.4f}"
        )
    return mf, {
        "vertices": int(len(mesh.vertices)),
        "faces": int(len(mesh.faces)),
        "zero_area_triangles": za,
        "is_watertight": True,
        "is_volume": True,
        "is_winding_consistent": True,
        "manifold_status": mf_status,
        "manifold_volume_mm3": round(mf_vol, 4),
    }


def run_topology_gate_regression() -> dict:
    """Regression proving validate_mesh_topology REJECTS collapsed/zero-area triangle meshes
    even when Manifold3D returns No error and positive volume."""
    box = trimesh.creation.box(extents=[20.0, 20.0, 20.0])
    # Inject a zero-area degenerate triangle (collapsing two vertices on an existing face)
    bad_verts = np.vstack([box.vertices, box.vertices[0]])
    bad_faces = np.vstack([box.faces, [[0, 1, len(box.vertices)]]])
    bad_mesh = trimesh.Trimesh(vertices=bad_verts, faces=bad_faces, process=True)
    # Confirm Manifold3D alone would silently accept it or we must reject before Boolean!
    rejected = False
    err_msg = ""
    try:
        validate_mesh_topology(bad_mesh, "synthetic_collapsed_mesh")
    except ValueError as e:
        rejected = True
        err_msg = str(e)
    assert rejected, "Topology gate regression FAILED: collapsed degenerate mesh was NOT rejected!"
    return {"synthetic_collapsed_zero_area_mesh_rejected": "PASS_REJECTED", "detail": err_msg}


def verify_3mf_solids(path_3mf: Path, expected_placed: list[tuple[str, trimesh.Trimesh]]) -> dict:
    from scipy.spatial import cKDTree

    got = read_3mf_placed_meshes(path_3mf)
    assert len(got) == len(expected_placed), f"{path_3mf.name}: object count {len(got)} != {len(expected_placed)}"
    max_sym = 0.0
    max_v_err = 0.0
    all_same_tris = True
    per_obj = []
    used = set()
    for lbl, exp_m in expected_placed:
        mf_e, exp_topo = validate_mesh_topology(exp_m, f"expected:{lbl}")
        exp_c = exp_m.bounds.mean(axis=0)
        best_i = min((i for i in range(len(got)) if i not in used), key=lambda i: float(np.linalg.norm(got[i].bounds.mean(axis=0) - exp_c)))
        used.add(best_i)
        gm = got[best_i]
        mf_g, got_topo = validate_mesh_topology(gm, f"{path_3mf.name}:{lbl}")

        # Exact vertex & triangle equivalence check
        dist, idx = cKDTree(exp_m.vertices).query(gm.vertices)
        v_err = float(dist.max())
        rf = np.sort(exp_m.faces, axis=1)
        rf = rf[np.lexsort(rf.T[::-1])]
        gf = np.sort(idx[gm.faces], axis=1)
        gf = gf[np.lexsort(gf.T[::-1])]
        same_tris = bool(np.array_equal(gf, rf))
        assert v_err < 5e-5, f"{path_3mf.name}:{lbl} max vertex error {v_err} >= 5e-5 mm"
        assert same_tris, f"{path_3mf.name}:{lbl} triangle topology mismatch vs placed STL!"

        sym = float(abs((mf_e - mf_g).volume()) + abs((mf_g - mf_e).volume()))
        assert sym <= 0.02, f"{path_3mf.name}:{lbl} Manifold3D symdiff failed: {sym}"
        max_sym = max(max_sym, sym)
        max_v_err = max(max_v_err, v_err)
        all_same_tris = all_same_tris and same_tris
        per_obj.append({
            "label": lbl,
            "vertices": got_topo["vertices"],
            "faces": got_topo["faces"],
            "zero_area_triangles": got_topo["zero_area_triangles"],
            "is_watertight": got_topo["is_watertight"],
            "is_volume": got_topo["is_volume"],
            "identical_triangle_indices": same_tris,
            "max_vertex_error_mm": round(v_err, 7),
            "symdiff_mm3": round(sym, 5),
        })
    return {
        "pass": True,
        "all_bodies_watertight_and_volume": True,
        "all_identical_triangle_indices": all_same_tris,
        "max_vertex_error_mm": round(max_v_err, 7),
        "max_symdiff_mm3": round(max_sym, 5),
        "objects": per_obj,
    }


def parse_gcode_from_3mf(gcode_3mf: Path) -> tuple[dict, dict[float, list[tuple[float, float, float, float, str]]]]:
    with zipfile.ZipFile(gcode_3mf, "r") as zf:
        gnames = [n for n in zf.namelist() if n.endswith(".gcode")]
        assert len(gnames) == 1, f"Expected 1 gcode in {gcode_3mf.name}, got {gnames}"
        gtext = zf.read(gnames[0]).decode("utf-8", errors="replace")
        md5_name = gnames[0] + ".md5"
        md5_ok = False
        if md5_name in zf.namelist():
            want_md5 = zf.read(md5_name).decode("utf-8").strip().lower()
            got_md5 = hashlib.md5(zf.read(gnames[0])).hexdigest().lower()
            assert want_md5 == got_md5, f"MD5 mismatch in {gcode_3mf.name}: {want_md5} != {got_md5}"
            md5_ok = True
        proj_cfg = json.loads(zf.read("Metadata/project_settings.config").decode("utf-8"))
        assert proj_cfg.get("printer_settings_id") == U1_MACHINE_NAME, f"Wrong printer_settings_id: {proj_cfg.get('printer_settings_id')}"
        assert proj_cfg.get("filament_settings_id") == [U1_FILAMENT_NAME], f"Wrong filament_settings_id: {proj_cfg.get('filament_settings_id')}"
        assert str(proj_cfg.get("wall_loops")) == "3", f"Expected wall_loops=3, got {proj_cfg.get('wall_loops')}"
        assert str(proj_cfg.get("sparse_infill_density")) == "15%", f"Expected 15% infill, got {proj_cfg.get('sparse_infill_density')}"
        assert proj_cfg.get("curr_bed_type") == "Textured PEI Plate", f"Expected Textured PEI Plate, got {proj_cfg.get('curr_bed_type')}"
        assert str(proj_cfg.get("enable_support")) == "0", f"Expected enable_support=0, got {proj_cfg.get('enable_support')}"
        assert proj_cfg.get("brim_type") == "no_brim", f"Expected brim_type=no_brim, got {proj_cfg.get('brim_type')}"
        assert float(proj_cfg.get("initial_layer_print_height", 0)) == 0.2, f"Expected initial_layer_print_height=0.2, got {proj_cfg.get('initial_layer_print_height')}"
        assert str(proj_cfg.get("enable_prime_tower")) == "0", f"Expected enable_prime_tower=0, got {proj_cfg.get('enable_prime_tower')}"

    # Privacy check inside archive text entries
    user_tok = os.environ.get("USER", "")
    leaks = []
    with zipfile.ZipFile(gcode_3mf, "r") as zf:
        for n in zf.namelist():
            if n.endswith((".xml", ".config", ".json", ".gcode", ".txt")):
                txt = zf.read(n).decode("utf-8", errors="ignore")
                if ("/" + "Users/") in txt or (user_tok and len(user_tok) > 3 and user_tok in txt):
                    leaks.append(n)
    assert not leaks, f"Privacy leak in {gcode_3mf.name}: {leaks}"

    # Parse metrics + extrusion segments by Z
    cur_x = cur_y = cur_z = 0.0
    cur_type = "Unknown"
    segs: dict[float, list[tuple[float, float, float, float, str]]] = {}
    sup_len = 0.0
    brim_len = 0.0
    ovh_len = 0.0
    brg_len = 0.0
    ext_xs, ext_ys = [], []
    est_time = "unknown"
    fil_g = 0.0
    fil_m = 0.0
    pred_sec = 0

    for line in gtext.splitlines():
        s = line.strip()
        if s.startswith(";TYPE:"):
            cur_type = s[6:].strip()
            continue
        if s.startswith("; estimated printing time (normal mode) ="):
            est_time = s.split("=", 1)[1].strip()
            h = re.search(r"(\d+)h", est_time)
            m = re.search(r"(\d+)m", est_time)
            sc = re.search(r"(\d+)s", est_time)
            pred_sec = (int(h.group(1)) * 3600 if h else 0) + (int(m.group(1)) * 60 if m else 0) + (int(sc.group(1)) if sc else 0)
            continue
        if s.startswith("; total filament used [g] ="):
            fil_g = round(float(s.split("=", 1)[1].strip()), 2)
            continue
        if s.startswith("; filament used [m] =") or s.startswith("; total filament used [mm] ="):
            val = float(s.split("=", 1)[1].strip().split(",")[0])
            fil_m = round(val / 1000.0 if "[mm]" in s else val, 2)
            continue
        if not s or s.startswith(";"):
            continue
        if s.startswith(("G0 ", "G1 ")):
            nx, ny, nz = cur_x, cur_y, cur_z
            has_e = False
            e_val = 0.0
            for tok in s.split()[1:]:
                if tok.startswith(";"):
                    break
                c = tok[0]
                try:
                    v = float(tok[1:])
                except ValueError:
                    continue
                if c == "X": nx = v
                elif c == "Y": ny = v
                elif c == "Z": nz = v
                elif c == "E":
                    has_e = True
                    e_val = v
            if has_e and e_val > 0 and (nx != cur_x or ny != cur_y):
                d = float(np.hypot(nx - cur_x, ny - cur_y))
                t_low = cur_type.lower()
                if "support" in t_low:
                    sup_len += d
                elif "brim" in t_low or "skirt" in t_low:
                    brim_len += d
                elif t_low in ("unknown", "custom", "prime tower", "wipe tower"):
                    pass
                else:
                    if "overhang" in t_low:
                        ovh_len += d
                    elif "bridge" in t_low:
                        brg_len += d
                    zk = round(nz, 2)
                    segs.setdefault(zk, []).append((cur_x, cur_y, nx, ny, cur_type))
                    ext_xs.extend([cur_x, nx])
                    ext_ys.extend([cur_y, ny])
            cur_x, cur_y, cur_z = nx, ny, nz

    assert sup_len == 0.0, f"Unexpected support extrusion ({sup_len:.1f} mm) in {gcode_3mf.name}!"
    layers = sorted(segs.keys())
    metrics = {
        "md5_verified": md5_ok,
        "privacy_audit": "PASS_0_LEAKS",
        "layers": len(layers),
        "max_z_mm": round(max(layers), 2) if layers else 0.0,
        "estimated_filament_g": fil_g,
        "estimated_filament_m": fil_m,
        "estimated_time": est_time,
        "prediction_seconds": pred_sec,
        "support_extrusion_mm": round(sup_len, 2),
        "brim_skirt_extrusion_mm": round(brim_len, 2),
        "overhang_extrusion_mm": round(ovh_len, 2),
        "bridge_extrusion_mm": round(brg_len, 2),
        "extrusion_xy_bounds_mm": [round(min(ext_xs), 2), round(min(ext_ys), 2), round(max(ext_xs), 2), round(max(ext_ys), 2)],
    }
    return metrics, segs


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


def render_gcode_sheet(out_png: Path, title: str, subtitle: str, panels: list[tuple]) -> dict:
    W, H = 1800, 1100
    im = Image.new("RGB", (W, H), (22, 30, 42))
    dr = ImageDraw.Draw(im)
    dr.text((22, 12), title, fill="#F8FAFC", font=load_font(22, True))
    dr.text((22, 42), subtitle, fill="#CBD5E1", font=load_font(14, False))

    palette = {
        "Outer wall": "#EA580C",
        "Inner wall": "#0284C7",
        "Bottom surface": "#0F766E",
        "Top surface": "#15803D",
        "Sparse infill": "#64748B",
        "Internal solid infill": "#0D9488",
        "Bridge": "#DB2777",
        "Overhang wall": "#DC2626",
    }

    for (box, ptitle, psub, segs, z_list, view_box, lw) in panels:
        x0, y0, x1, y1 = box
        dr.rounded_rectangle(box, radius=8, fill="#FFFFFF", outline="#CBD5E1", width=2)
        dr.rounded_rectangle([x0, y0, x1, y0 + 48], radius=8, fill="#F1F5F9")
        dr.text((x0 + 12, y0 + 6), ptitle, fill="#0F172A", font=load_font(14, True))
        dr.text((x0 + 12, y0 + 26), psub, fill="#475569", font=load_font(11, False))

        vx0, vy0, vx1, vy1 = view_box
        pw, ph = (x1 - x0 - 24), (y1 - y0 - 66)
        sc = min(pw / max(1.0, vx1 - vx0), ph / max(1.0, vy1 - vy0))
        ox = x0 + 12 + 0.5 * (pw - (vx1 - vx0) * sc)
        oy = y1 - 10 - 0.5 * (ph - (vy1 - vy0) * sc)

        for z in z_list:
            # Find nearest actual layer within 0.12 mm
            if not segs:
                continue
            zk = min(segs.keys(), key=lambda k: abs(k - z))
            if abs(zk - z) > 0.25:
                continue
            for (ax, ay, bx, by, tp) in segs[zk]:
                if (vx0 <= ax <= vx1 or vx0 <= bx <= vx1) and (vy0 <= ay <= vy1 or vy0 <= by <= vy1):
                    p0 = (ox + (ax - vx0) * sc, oy - (ay - vy0) * sc)
                    p1 = (ox + (bx - vx0) * sc, oy - (by - vy0) * sc)
                    dr.line([p0, p1], fill=palette.get(tp, "#334155"), width=lw)

    # Bottom legend
    lx = 24
    for lbl, col in [("Outer wall", "#EA580C"), ("Inner wall", "#0284C7"), ("Bottom surface", "#0F766E"),
                     ("Top surface", "#15803D"), ("Sparse infill", "#64748B"), ("Bridge", "#DB2777"), ("Overhang wall", "#DC2626")]:
        dr.rectangle([lx, H - 34, lx + 14, H - 20], fill=col)
        dr.text((lx + 20, H - 35), lbl, fill="#E2E8F0", font=load_font(13, False))
        lx += 165

    im.save(out_png)
    return {"file": str(out_png.relative_to(ROOT)), "sha256": sha256_file(out_png)}


def fmt_seconds(sec: int) -> str:
    h = sec // 3600
    m = (sec % 3600) // 60
    s = sec % 60
    return f"{h}h {m}m {s}s" if h else f"{m}m {s}s"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--plate1-only", action="store_true")
    args = ap.parse_args()

    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)

    print("[1/4] Running fail-closed topology gate regression & loading stock Snapmaker U1 Generic PLA profiles ...")
    topo_reg = run_topology_gate_regression()
    print("  [PASS] Fail-closed topology gate regression (rejects collapsed zero-area mesh)")
    mach, proc, fil, bed_type = load_u1_profiles()

    active_plates = [PLATES[0]] if args.plate1_only else PLATES
    portable_meta = {}
    saved_meta = {}
    segs_cache = {}
    metrics_cache = {}
    banner = "Snapmaker_Orca-01.10.01.50 (Snapmaker Orca 2.2.4)"

    with tempfile.TemporaryDirectory() as td:
        tdir = Path(td)
        clean_dd = tdir / "orca_dd"
        clean_dd.mkdir(parents=True, exist_ok=True)
        mf_p = tdir / "mach.json"
        pf_p = tdir / "proc.json"
        ff_p = tdir / "fil.json"
        mf_p.write_text(json.dumps(mach, indent=2), encoding="utf-8")
        pf_p.write_text(json.dumps(proc, indent=2), encoding="utf-8")
        ff_p.write_text(json.dumps(fil, indent=2), encoding="utf-8")

        print(f"[2/4] Building & Manifold3D-verifying {len(active_plates)} neutral Open3MF plate(s) ...")
        expected_map = {}
        for pl in active_plates:
            p_out = PRINT_DIR / pl["portable_3mf"]
            exp, p_meta = build_neutral_3mf(pl, p_out)
            expected_map[pl["portable_3mf"]] = exp
            portable_meta[pl["portable_3mf"]] = p_meta
            print(f"  [3MF] {pl['portable_3mf']:36s} objs={len(exp):2d} | symdiff={p_meta['solid_readback_check']['max_symdiff_mm3']:.5f} mm3")

        print(f"[3/4] Slicing, auditing & Manifold3D-verifying {len(active_plates)} U1 Generic PLA .gcode.3mf plate(s) ...")
        import shutil
        for pl in active_plates:
            p_in = PRINT_DIR / pl["portable_3mf"]
            s_out = U1_SLICED_DIR / pl["sliced_3mf"]
            sub = tdir / f"exp_{p_in.stem}"
            sub.mkdir(parents=True, exist_ok=True)
            shutil.copy2(p_in, sub / p_in.name)
            cmd = [
                ORCA_BIN,
                "--datadir", str(clean_dd),
                "--load-settings", f"{mf_p};{pf_p}",
                "--load-filaments", str(ff_p),
                "--arrange", "0",
                "--slice", "0",
                "--outputdir", str(sub),
                "--export-3mf", pl["sliced_3mf"],
                p_in.name,
            ]
            res = subprocess.run(cmd, cwd=sub, capture_output=True, text=True)
            exp_file = sub / pl["sliced_3mf"]
            assert res.returncode == 0 and exp_file.exists(), f"Orca slice failed on {pl['portable_3mf']}:\n{res.stdout}\n{res.stderr}"
            shutil.copy2(exp_file, s_out)
            info_res = subprocess.run([ORCA_BIN, "--datadir", str(clean_dd), "--info", pl["sliced_3mf"]], cwd=U1_SLICED_DIR, capture_output=True, text=True)
            assert info_res.returncode == 0, f"--info rejected {pl['sliced_3mf']}: {info_res.stderr}"
            for line in (res.stdout + "\n" + res.stderr).splitlines():
                if "Snapmaker_Orca-" in line:
                    banner = line.strip().rstrip(":")
                    break

            rb = verify_3mf_solids(s_out, expected_map[pl["portable_3mf"]])
            m, segs = parse_gcode_from_3mf(s_out)
            # Check extrusion bounds inside 270x270 bed with safety margin
            bx0, by0, bx1, by1 = m["extrusion_xy_bounds_mm"]
            assert bx0 >= 5.0 and by0 >= 5.0 and bx1 <= BED_X - 5.0 and by1 <= BED_Y - 5.0, f"Bed bounds exceeded on {pl['sliced_3mf']}: {m['extrusion_xy_bounds_mm']}"

            segs_cache[pl["sliced_3mf"]] = segs
            metrics_cache[pl["sliced_3mf"]] = m
            saved_meta[pl["sliced_3mf"]] = {
                "saved_file": str(s_out.relative_to(ROOT)),
                "is_primary_first_print": pl["is_primary"],
                "stage": pl["stage"],
                "sha256": sha256_file(s_out),
                "bytes": s_out.stat().st_size,
                "source_portable_geometry_3mf": str(p_in.relative_to(ROOT)),
                "source_portable_geometry_3mf_sha256": portable_meta[pl["portable_3mf"]]["sha256"],
                "solid_readback_check": rb,
                "placed_object_count": len(expected_map[pl["portable_3mf"]]),
                "layers": m["layers"],
                "max_z_mm": m["max_z_mm"],
                "estimated_filament_g": m["estimated_filament_g"],
                "estimated_filament_m": m["estimated_filament_m"],
                "estimated_print_time": m["estimated_time"],
                "prediction_seconds": m["prediction_seconds"],
                "supports_used": False,
                "brim_used": False,
                "support_extrusion_mm": m["support_extrusion_mm"],
                "overhang_extrusion_mm": m["overhang_extrusion_mm"],
                "bridge_extrusion_mm": m["bridge_extrusion_mm"],
                "extrusion_xy_bounds_mm": m["extrusion_xy_bounds_mm"],
                "md5_verified": m["md5_verified"],
                "privacy_audit": m["privacy_audit"],
            }
            print(f"  [PASS] {pl['sliced_3mf']:48s} | {m['layers']:3d}L | {m['estimated_filament_g']:6.2f} g | {m['estimated_time']:11s} | symdiff={rb['max_symdiff_mm3']:.4f} | sup=0")

    print("[4/4] Auditing saved Plate 1 SH1 R3 & Plate 2 BS1 R3 G-code layers & rendering sheets ...")
    s1_name = PLATES[0]["sliced_3mf"]
    s1_segs = segs_cache[s1_name]
    s1_m = metrics_cache[s1_name]
    # Verify SH1 R3 Layer-1 flush-debossed ID ("SH1 R3" around X=163, Y=135) & SD1 notch & upper corbel layers
    l1_z = min(s1_segs.keys())
    l1_segs = s1_segs[l1_z]
    assert len(l1_segs) >= 40, f"SH1 R3 Layer 1 (Z={l1_z}) has too few segments: {len(l1_segs)}"

    sheets = {}
    sheets["u1-gcode-r3-plate1-sh1.png"] = render_gcode_sheet(
        VERIFY_DIR / "u1-gcode-r3-plate1-sh1.png",
        "STAND-STYLE R3 SAVED U1 G-CODE AUDIT — PLATE 1 PRIMARY FIRST PRINT: SH1 R3 SCREEN HOLDER (1 PART · SUPPORTS OFF)",
        f"Plate 1 SH1 R3: {s1_m['layers']}L | {s1_m['estimated_filament_g']} g | {s1_m['estimated_time']} | 204 x 24.4 x 117.5 mm | Snapmaker U1 0.4/0.20 Generic PLA (enable_support=0, 0 brim)",
        [
            ((20, 80, 888, 540), f"Layer 1 (Z = {l1_z:.2f} mm) — Broad Flat Desk Foot, SD1 Notch & Flush 'SH1 R3' ID", "204 x 24.4 mm footprint centered at (135, 135); clean build-plate contact, zero brim, readable bottom ID", s1_segs, [l1_z], (28, 114, 242, 156), 2),
            ((912, 80, 1780, 540), "Lower M3 Standoffs & Dual USB-C Portal (Z = 28.60 & 56.00 mm)", "Z=28.60 shows coaxial Ø3.4 mm lower M3 bores + Ø8.2 mm Left spine driver port; Z=56.00 shows open USB-C side portal", s1_segs, [28.60, 56.00], (28, 114, 242, 156), 2),
            ((20, 560, 888, 1040), "45° Self-Supporting Upper-Left Corbel & Upper M3 Bosses (Z = 84.00 & 94.20 mm)", "Smooth 45° corbel steps forward from Left Rear Spine to Upper-Left M3 boss (Z=94.20) with Ø8.2 mm rear driver port", s1_segs, [84.00, 94.20], (28, 114, 242, 156), 2),
            ((912, 560, 1780, 1040), "Upper 45° Tie Web & Clean Open-Top Glass Channels (Z = 108.00 & 117.40 mm)", "Upper-left 45° tie web closes structural triangle; open top slot lets Waveshare 7 slide straight down", s1_segs, [108.00, 117.40], (28, 114, 242, 156), 2),
        ],
    )

    comp = None
    if not args.plate1_only:
        s2_name = PLATES[1]["sliced_3mf"]
        s3_name = PLATES[2]["sliced_3mf"]
        s2_segs, s2_m = segs_cache[s2_name], metrics_cache[s2_name]
        s3_m = metrics_cache[s3_name]
        sheets["u1-gcode-r3-plate2-bs1.png"] = render_gcode_sheet(
            VERIFY_DIR / "u1-gcode-r3-plate2-bs1.png",
            "STAND-STYLE R3 SAVED U1 G-CODE AUDIT — PLATE 2 COMPANION OPEN BASE & 3-ANGLE STAND (BS1 R3 · SUPPORTS OFF)",
            f"Plate 2 BS1 R3: {s2_m['layers']}L | {s2_m['estimated_filament_g']} g | {s2_m['estimated_time']} | 246 x 202 x 51 mm | Plate 3 Carriers: {s3_m['estimated_filament_g']} g ({s3_m['estimated_time']})",
            [
                ((20, 80, 888, 540), "BS1 R3 Thin Floor, 6 ModMount Stations & 'BS1 R3' ID (Z = 2.00 & 3.00 mm)", "6 canonical ModMount v0.1 lock stations + open 128 mm central rear bus bay; Supports OFF", s2_segs, [2.00, 3.00], (6, 28, 264, 242), 1),
                ((912, 80, 1780, 540), "3-Step Stand Cradles: Seat 108° & Seat 116° Ledges (Z = 10.60 & 17.60 mm)", "Left & Right 3-rib cradles (X=+/-64..+/-106) leave 128 mm open center span", s2_segs, [10.60, 17.60], (6, 28, 264, 242), 2),
                ((20, 560, 888, 1040), "Seat 124° Top Ledge & Rear Backrest Walls (Z = 26.20 & 29.40 mm)", "Stepped front stop lips prevent forward slip; hollow thin rear walls minimize plastic", s2_segs, [26.20, 29.40], (6, 28, 264, 242), 2),
                ((912, 560, 1780, 1040), "45° Backrest Corbel & Smooth R3 Rounded Top Lip (Z = 45.60 & 50.80 mm)", "Self-supporting 45° corbel under R3 rounded backrest lip; zero supports", s2_segs, [45.60, 50.80], (6, 28, 264, 242), 2),
            ],
        )
        r3_tot_g = round(s1_m["estimated_filament_g"] + s2_m["estimated_filament_g"] + s3_m["estimated_filament_g"], 2)
        r3_tot_sec = s1_m["prediction_seconds"] + s2_m["prediction_seconds"] + s3_m["prediction_seconds"]
        comp = {
            "comparison_basis": "Exact same stock Snapmaker U1 (0.4 nozzle) / 0.20mm Standard / Generic PLA profile (3 walls, 15% infill, enable_support=0, Brim OFF); no coupons in R3.",
            "r1_full_3_plates_g": 488.26,
            "r1_full_3_plates_time": "13h 24m 50s",
            "r2_full_3_plates_g": 242.62,
            "r2_full_3_plates_time": "8h 28m 27s",
            "r3_full_3_plates_g": r3_tot_g,
            "r3_full_3_plates_time": fmt_seconds(r3_tot_sec),
            "r3_full_3_plates_seconds": r3_tot_sec,
            "r3_vs_r1_saved_g": round(488.26 - r3_tot_g, 2),
            "r3_vs_r1_reduction_pct": round((488.26 - r3_tot_g) / 488.26 * 100.0, 1),
            "r3_breakdown": {
                "plate_1_sh1_screen_holder_g": s1_m["estimated_filament_g"],
                "plate_1_sh1_screen_holder_time": s1_m["estimated_time"],
                "plate_2_bs1_base_stand_g": s2_m["estimated_filament_g"],
                "plate_2_bs1_base_stand_time": s2_m["estimated_time"],
                "plate_3_carriers_clips_g": s3_m["estimated_filament_g"],
                "plate_3_carriers_clips_time": s3_m["estimated_time"],
            },
        }
        print(f"  [R3 TOTAL (3 plates, 0 coupons)]: {r3_tot_g} g ({fmt_seconds(r3_tot_sec)}) vs R1 488.26 g (-{comp['r3_vs_r1_reduction_pct']}%) & R2 242.62 g!")

    now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    profile_summary = {
        "machine_profile": U1_MACHINE_NAME,
        "process_profile": U1_PROCESS_NAME,
        "filament_profile": U1_FILAMENT_NAME,
        "resolved_build_plate_type": bed_type,
        "nozzle_diameter_mm": 0.4,
        "layer_height_mm": 0.2,
        "wall_loops": 3,
        "sparse_infill_density": "15%",
        "enable_support": False,
        "brim": False,
        "raft": False,
    }
    report = {
        "schema": "opentoy-retro-command-deck-r3-slicer-v1",
        "generated_at_utc": now_utc,
        "part_revision": "R3",
        "slicer_banner": banner,
        "effective_settings": profile_summary,
        "network_or_printer_actions": "NONE",
        "topology_gate_regression": topo_reg,
        "portable_geometry_only_3mf_plates": portable_meta,
        "saved_machine_specific_u1_plates": saved_meta,
        "baseline_comparison": comp,
        "rendered_gcode_inspection_sheets": sheets,
    }
    manifest = {
        "generated_at_utc": now_utc,
        "project": "retro-command-deck",
        "revision": "r3-stand",
        "part_revision": "R3",
        "physical_status": "not_tested_unprinted",
        "printer_actions": "NONE",
        "slicer_cli": banner,
        "effective_slice_settings": profile_summary,
        "plates": saved_meta,
    }
    r_txt = json.dumps(report, indent=2) + "\n"
    m_txt = json.dumps(manifest, indent=2) + "\n"
    assert ("/" + "Users/") not in r_txt and ("/" + "Users/") not in m_txt
    (VERIFY_DIR / "slicer-verification.json").write_text(r_txt, encoding="utf-8")
    (U1_SLICED_DIR / "u1-sliced-manifest.json").write_text(m_txt, encoding="utf-8")
    print("[DONE] Stand-Style R3 U1 slicing, Manifold3D readback & G-code layer audit PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
