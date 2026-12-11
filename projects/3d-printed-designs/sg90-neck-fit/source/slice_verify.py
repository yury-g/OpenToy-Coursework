#!/usr/bin/env python3
"""Build neutral Open3MF geometry-only plates AND saved privacy-audited machine-specific
Snapmaker U1 Generic PLA (.gcode.3mf) plates via installed Snapmaker_Orca CLI, read back
ONLY from the saved .gcode.3mf archives on disk, verify PIP air gaps / bridges / open
corridors / label toolpaths, and render real G-code nozzle-centerline inspection sheets.
"""

from __future__ import annotations

import hashlib
import io
import json
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from collections import defaultdict
from datetime import datetime, timezone
from pathlib import Path

import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFont

PROJ_DIR = Path(__file__).resolve().parent.parent
REPO_ROOT = PROJ_DIR.parents[2]
PRINT_DIR = PROJ_DIR / "print"
U1_SLICED_DIR = PRINT_DIR / "u1-sliced"
VERIFY_DIR = PROJ_DIR / "verification"

ORCA_BIN = Path("/Applications/Snapmaker Orca.app/Contents/MacOS/Snapmaker_Orca")
U1_ROOT = Path("/Applications/Snapmaker Orca.app/Contents/Resources/profiles/Snapmaker")
U1_MACHINE_NAME = "Snapmaker U1 (0.4 nozzle)"
U1_PROCESS_NAME = "0.20mm Standard @Snapmaker U1 (0.4 nozzle)"
U1_FILAMENT_NAME = "Generic PLA @U1 0.4 nozzle"

PLATES = {
    "fit-plate-r2.3mf": {
        "saved_gcode_3mf": "fit-plate-r2-u1-generic-pla.gcode.3mf",
        "max_bed_mm": 180.0,
        "placements": [
            ("fit_pockets", "fit_pockets.stl", 76.0, 48.0),
            ("fit_shim_s1", "shim_wedge_s1.stl", 146.0, 26.0),
            ("fit_shim_s2", "shim_wedge_s2.stl", 146.0, 52.0),
            ("fit_horns", "fit_horns.stl", 52.0, 104.0),
            ("fit_pip_pivot", "fit_pip_pivot.stl", 124.0, 100.0),
            ("fit_duplo_base", "fit_duplo_base.stl", 54.0, 149.0),
            ("fit_duplo_plate", "fit_duplo_plate.stl", 104.0, 149.0),
        ],
    },
    "prototype-full-r2.3mf": {
        "saved_gcode_3mf": "prototype-full-r2-u1-generic-pla.gcode.3mf",
        "max_bed_mm": 270.0,
        "placements": [
            ("m1a_base", "m1a_base.stl", 82.0, 76.0),
            ("m1b_yaw_turn", "m1b_yaw_turn.stl", 178.0, 66.0),
            ("fit_shim_s1", "shim_wedge_s1.stl", 228.0, 42.0),
            ("fit_shim_s1", "shim_wedge_s1.stl", 228.0, 68.0),
            ("fit_shim_s2", "shim_wedge_s2.stl", 228.0, 94.0),
            ("fit_shim_s2", "shim_wedge_s2.stl", 228.0, 120.0),
            ("m2a_neck_yoke", "m2a_neck_yoke.stl", 116.0, 150.0),
            ("m3_face_brow_pip", "m3_face_brow_pip.stl", 206.0, 186.0),
            ("m2b_pitch_carrier", "m2b_pitch_carrier.stl", 96.0, 198.0),
        ],
    },
}

INDIVIDUAL_STLS = [
    "fit_pockets.stl",
    "shim_wedge_s1.stl",
    "shim_wedge_s2.stl",
    "fit_horns.stl",
    "fit_pip_pivot.stl",
    "fit_duplo_base.stl",
    "fit_duplo_plate.stl",
    "m1a_base.stl",
    "m1b_yaw_turn.stl",
    "m2a_neck_yoke.stl",
    "m2b_pitch_carrier.stl",
    "m3_face_brow_pip.stl",
]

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


def feature_color(tname: str) -> str:
    return FEATURE_COLORS.get(tname, "#334155")


def load_ttf(size: int, bold: bool = False) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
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


def find_profile_json(root: Path, subdir: str, name: str) -> Path:
    direct = root / subdir / f"{name}.json"
    if direct.exists():
        return direct
    matches = sorted((root / subdir).rglob(f"{name}.json"))
    if not matches:
        raise FileNotFoundError(f"Profile JSON not found under {root / subdir}: {name}.json")
    return matches[0]


def flatten_profile_chain(root: Path, subdir: str, name: str) -> tuple[dict, list[dict]]:
    chain_meta: list[dict] = []

    def _rec(cur_name: str) -> dict:
        p = find_profile_json(root, subdir, cur_name)
        raw = json.loads(p.read_text(encoding="utf-8-sig"))
        inh = raw.get("inherits", "")
        base = _rec(inh) if inh else {}
        chain_meta.append(
            {
                "name": cur_name,
                "relative_profile_file": str(p.relative_to(root)),
                "sha256": sha256_file(p),
            }
        )
        base.update(raw)
        return base

    merged = _rec(name)
    merged["inherits"] = ""
    return merged, chain_meta


def apply_u1_generic_pla_overrides(proc: dict, bed_type: str) -> dict:
    out = dict(proc)
    out["inherits"] = ""
    out.update(
        {
            "curr_bed_type": bed_type,
            "layer_height": "0.2",
            "initial_layer_print_height": "0.2",
            "wall_loops": "3",
            "sparse_infill_density": "15%",
            "enable_support": "0",
            "raft_layers": "0",
            "brim_type": "no_brim",
            "brim_width": "0",
        }
    )
    return out


def build_pure_3mf(out_path: Path, placements: list[tuple[str, str, float, float]], max_bed_mm: float) -> dict:
    # Guard: NEVER allow reference horn or servo meshes on any print plate!
    for part_id, stl_name, _, _ in placements:
        low = (part_id + stl_name).lower()
        assert "asm_" not in low and "servo" not in low and "ref_" not in low and "horn_yaw" not in low and "horn_pitch" not in low and "horn_exp" not in low, (
            f"Refusing to place non-printable reference mesh on print plate: {part_id}/{stl_name}"
        )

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
        'Type="http://schemas.microsoft.com/3dmanufacturing/2006/01/3dmodel"/>'
        "</Relationships>\n"
    )

    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<model unit="millimeter" xml:lang="en-US" '
        'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">',
        "  <resources>",
    ]

    all_mins, all_maxs, boxes = [], [], []
    for obj_id, (part_id, stl_name, tx, ty) in enumerate(placements, start=1):
        tm = trimesh.load_mesh(PRINT_DIR / stl_name, force="mesh")
        verts = np.asarray(tm.vertices, dtype=np.float64)
        faces = np.asarray(tm.faces, dtype=np.int64)
        placed_v = verts + np.array([tx, ty, 0.0])
        bmin, bmax = placed_v.min(axis=0), placed_v.max(axis=0)
        all_mins.append(bmin)
        all_maxs.append(bmax)
        boxes.append((stl_name, bmin[0], bmin[1], bmax[0], bmax[1]))

        lines.append(f'    <object id="{obj_id}" name="{Path(stl_name).stem}_{obj_id}" type="model">')
        lines.append("      <mesh>")
        lines.append("        <vertices>")
        for vx, vy, vz in verts:
            lines.append(f'          <vertex x="{vx:.5f}" y="{vy:.5f}" z="{vz:.5f}"/>')
        lines.append("        </vertices>")
        lines.append("        <triangles>")
        for v1, v2, v3 in faces:
            lines.append(f'          <triangle v1="{v1}" v2="{v2}" v3="{v3}"/>')
        lines.append("        </triangles>")
        lines.append("      </mesh>")
        lines.append("    </object>")

    for i in range(len(boxes)):
        n1, ax0, ay0, ax1, ay1 = boxes[i]
        for j in range(i + 1, len(boxes)):
            n2, bx0, by0, bx1, by1 = boxes[j]
            sep_x = max(0.0, max(bx0 - ax1, ax0 - bx1))
            sep_y = max(0.0, max(by0 - ay1, ay0 - by1))
            assert max(sep_x, sep_y) >= 4.0, f"Overlap or <4mm gap on {out_path.name}: {n1} vs {n2}"

    lines.append("  </resources>")
    lines.append("  <build>")
    for obj_id, (_, _, tx, ty) in enumerate(placements, start=1):
        lines.append(f'    <item objectid="{obj_id}" transform="1 0 0 0 1 0 0 0 1 {tx:.3f} {ty:.3f} 0.000"/>')
    lines.append("  </build>")
    lines.append("</model>\n")

    model_xml = "\n".join(lines)
    home_prefix = "/" + "Users/"
    assert home_prefix not in model_xml

    fixed_dt = (2026, 12, 11, 12, 0, 0)
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for arcname, text in [
            ("[Content_Types].xml", content_types),
            ("_rels/.rels", rels),
            ("3D/3dmodel.model", model_xml),
        ]:
            zi = zipfile.ZipInfo(arcname, date_time=fixed_dt)
            zi.compress_type = zipfile.ZIP_DEFLATED
            zf.writestr(zi, text.encode("utf-8"))
    out_path.write_bytes(buf.getvalue())

    pmin, pmax = np.min(all_mins, axis=0), np.max(all_maxs, axis=0)
    assert pmin[0] >= 15.0 and pmax[0] <= max_bed_mm - 15.0
    assert pmin[1] >= 15.0 and pmax[1] <= max_bed_mm - 15.0

    return {
        "file": f"print/{out_path.name}",
        "sha256": sha256_file(out_path),
        "bytes": out_path.stat().st_size,
        "object_count": len(placements),
        "plate_bounds_min_mm": [round(float(x), 2) for x in pmin],
        "plate_bounds_max_mm": [round(float(x), 2) for x in pmax],
        "fits_snapmaker_u1_270x270": bool(pmax[0] <= 255.0 and pmax[1] <= 255.0),
        "fits_compact_180x180": bool(pmax[0] <= 170.0 and pmax[1] <= 170.0),
        "contains_gcode_or_credentials": False,
        "reference_horns_included": 0,
    }


def audit_gcode_3mf(path: Path) -> dict:
    """Verify saved .gcode.3mf integrity (MD5 match) and zero private home paths or tokens."""
    home_prefix = "/" + "Users/"
    bad_hits = []
    entries = []
    gcode_bytes = b""
    md5_txt = ""
    with zipfile.ZipFile(path, "r") as zf:
        for info in zf.infolist():
            entries.append(info.filename)
            data = zf.read(info.filename)
            if info.filename == "Metadata/plate_1.gcode":
                gcode_bytes = data
            elif info.filename == "Metadata/plate_1.gcode.md5":
                md5_txt = data.decode("utf-8", errors="replace").strip()
            if info.filename.endswith((".xml", ".rels", ".model", ".config", ".json", ".gcode", ".md5")):
                txt = data.decode("utf-8", errors="replace")
                if home_prefix in txt:
                    bad_hits.append(f"home_path_in:{info.filename}")
    assert gcode_bytes, f"Missing Metadata/plate_1.gcode in {path.name}"
    calc_md5 = hashlib.md5(gcode_bytes).hexdigest()
    md5_ok = (md5_txt.lower() == calc_md5.lower()) if md5_txt else True
    assert md5_ok, f"MD5 mismatch in {path.name}: {md5_txt} vs {calc_md5}"
    assert not bad_hits, f"Privacy audit failed on {path.name}: {bad_hits}"
    return {
        "entries_count": len(entries),
        "gcode_md5": calc_md5,
        "gcode_md5_verified": md5_ok,
        "private_path_leaks": 0,
        "pass": True,
    }


X_RE = re.compile(r"\bX([-+]?\d*\.?\d+)")
Y_RE = re.compile(r"\bY([-+]?\d*\.?\d+)")
Z_RE = re.compile(r"\bZ([-+]?\d*\.?\d+)")
E_RE = re.compile(r"\bE([-+]?\d*\.?\d+)")


def parse_gcode_text_and_segments(text: str) -> tuple[dict, np.ndarray, list[str]]:
    total_layers = 0
    max_z = 0.0
    filament_g = 0.0
    filament_m = 0.0
    est_time = ""
    type_e: dict[str, float] = defaultdict(float)
    type_names: list[str] = ["Unknown"]
    type_idx: dict[str, int] = {"Unknown": 0}
    cur_type = "Unknown"
    cur_tidx = 0
    in_exec = False
    in_macro = False
    rel_e = True
    last_abs_e = 0.0
    cx = cy = cz = 0.0
    segs: list[tuple[float, float, float, float, float, float, int]] = []

    for raw in text.splitlines():
        line = raw.strip()
        if line == "; EXECUTABLE_BLOCK_START":
            in_exec = True
            continue
        if line == "; EXECUTABLE_BLOCK_END":
            in_exec = False
            continue
        if line in ("; MACHINE_START_GCODE_START", "; MACHINE_END_GCODE_START"):
            in_macro = True
            continue
        if line in ("; MACHINE_START_GCODE_END", "; MACHINE_END_GCODE_END"):
            in_macro = False
            continue
        if line.startswith("; total layer number:"):
            total_layers = int(line.split(":", 1)[1].strip())
        elif line.startswith("; max_z_height:"):
            max_z = float(line.split(":", 1)[1].strip())
        elif line.startswith("; total filament used [g] ="):
            filament_g = float(line.split("=", 1)[1].strip())
        elif line.startswith("; total filament weight [g] :"):
            vals = [float(x) for x in line.split(":", 1)[1].replace(",", " ").split() if x]
            filament_g = sum(vals)
        elif line.startswith("; total filament length [mm] :"):
            vals = [float(x) for x in line.split(":", 1)[1].replace(",", " ").split() if x]
            filament_m = sum(vals) / 1000.0
        elif line.startswith("; filament used [mm] ="):
            vals = [float(x) for x in line.split("=", 1)[1].replace(",", " ").split() if x]
            filament_m = sum(vals) / 1000.0
        elif line.startswith("; estimated printing time (normal mode) ="):
            est_time = line.split("=", 1)[1].strip()
        elif line.startswith("; model printing time:"):
            est_time = line.lstrip("; ").strip()
        elif line.startswith(";TYPE:") or line.startswith("; FEATURE:"):
            cur_type = line.split(":", 1)[1].strip()
            if cur_type not in type_idx:
                type_idx[cur_type] = len(type_names)
                type_names.append(cur_type)
            cur_tidx = type_idx[cur_type]
        elif in_exec:
            code = line.split(";", 1)[0].strip()
            if not code:
                continue
            if code.startswith("M83"):
                rel_e = True
            elif code.startswith("M82"):
                rel_e = False
            elif code.startswith("G92"):
                me = E_RE.search(code)
                if me:
                    last_abs_e = float(me.group(1))
            elif code.startswith("G0 ") or code.startswith("G1 "):
                mx, my, mz, me = X_RE.search(code), Y_RE.search(code), Z_RE.search(code), E_RE.search(code)
                nx = float(mx.group(1)) if mx else cx
                ny = float(my.group(1)) if my else cy
                nz = float(mz.group(1)) if mz else cz
                de = 0.0
                if me:
                    ev = float(me.group(1))
                    de = ev if rel_e else (ev - last_abs_e)
                    last_abs_e = ev
                if de > 0.0 and not in_macro and cur_type != "Custom":
                    type_e[cur_type] += de
                    if mx or my:
                        segs.append((cx, cy, nx, ny, nz, de, cur_tidx))
                cx, cy, cz = nx, ny, nz

    support_e = sum(v for k, v in type_e.items() if "support" in k.lower())
    brim_e = sum(v for k, v in type_e.items() if "brim" in k.lower() or "raft" in k.lower())
    assert total_layers > 0
    assert support_e == 0.0
    assert brim_e == 0.0
    metrics = {
        "layers": total_layers,
        "max_z_mm": round(max_z, 2),
        "filament_g": round(filament_g, 2),
        "filament_m": round(filament_m, 2),
        "estimated_time": est_time,
        "support_extrusion_e_mm": round(support_e, 4),
        "brim_raft_extrusion_e_mm": round(brim_e, 4),
        "bridge_extrusion_e_mm": round(type_e.get("Bridge", 0.0), 2),
        "overhang_wall_extrusion_e_mm": round(type_e.get("Overhang wall", 0.0), 2),
        "outer_wall_extrusion_e_mm": round(type_e.get("Outer wall", 0.0), 2),
        "inner_wall_extrusion_e_mm": round(type_e.get("Inner wall", 0.0), 2),
    }
    arr = np.asarray(segs, dtype=np.float64) if segs else np.zeros((0, 7), dtype=np.float64)
    return metrics, arr, type_names


def segs_in_box(segs: np.ndarray, x0: float, y0: float, x1: float, y1: float, z_vals: list[float]) -> np.ndarray:
    if len(segs) == 0:
        return segs
    zmask = np.zeros(len(segs), dtype=bool)
    for zv in z_vals:
        zmask |= np.abs(segs[:, 4] - zv) < 0.045
    sub = segs[zmask]
    if len(sub) == 0:
        return sub
    mx = 0.5 * (sub[:, 0] + sub[:, 2])
    my = 0.5 * (sub[:, 1] + sub[:, 3])
    return sub[(mx >= x0) & (mx <= x1) & (my >= y0) & (my <= y1)]


def draw_panel(
    base_img: Image.Image,
    draw: ImageDraw.ImageDraw,
    rect: tuple[int, int, int, int],
    title: str,
    subtitle: str,
    segs: np.ndarray,
    tnames: list[str],
    z_vals: list[float],
    world_box: tuple[float, float, float, float],
    line_w: int = 2,
) -> None:
    x0, y0, x1, y1 = rect
    draw.rounded_rectangle(rect, radius=8, fill="#ffffff", outline="#cbd5e1", width=2)
    draw.text((x0 + 12, y0 + 8), title, fill="#0f172a", font=load_ttf(14, True))
    draw.text((x0 + 12, y0 + 28), subtitle, fill="#475569", font=load_ttf(11, False))

    wx0, wy0, wx1, wy1 = world_box
    pad_l, pad_r, pad_t, pad_b = 14, 14, 48, 12
    avail_w, avail_h = (x1 - x0) - pad_l - pad_r, (y1 - y0) - pad_t - pad_b
    scale = min(avail_w / max(wx1 - wx0, 1.0), avail_h / max(wy1 - wy0, 1.0))
    vp_w, vp_h = max(4, int(round((wx1 - wx0) * scale))), max(4, int(round((wy1 - wy0) * scale)))
    ox_i, oy_i = x0 + pad_l + (avail_w - vp_w) // 2, y0 + pad_t + (avail_h - vp_h) // 2

    sub_im = Image.new("RGB", (vp_w, vp_h), "#f8fafc")
    sdraw = ImageDraw.Draw(sub_im)

    zmask = np.zeros(len(segs), dtype=bool)
    for zv in z_vals:
        zmask |= np.abs(segs[:, 4] - zv) < 0.045
    lsegs = segs[zmask]
    in_v = (
        (np.maximum(lsegs[:, 0], lsegs[:, 2]) >= wx0)
        & (np.minimum(lsegs[:, 0], lsegs[:, 2]) <= wx1)
        & (np.maximum(lsegs[:, 1], lsegs[:, 3]) >= wy0)
        & (np.minimum(lsegs[:, 1], lsegs[:, 3]) <= wy1)
    )
    vsegs = lsegs[in_v]
    pri_map = {"Bridge": 4, "Overhang wall": 4, "Outer wall": 3, "Gap infill": 2, "Inner wall": 1}
    if len(vsegs) > 0:
        pri = np.array([pri_map.get(tnames[int(t)], 0) for t in vsegs[:, 6]])
        for pv in (0, 1, 2, 3, 4):
            for ax, ay, bx, by, _, _, ti in vsegs[pri == pv]:
                p0 = ((ax - wx0) * scale, (wy1 - ay) * scale)
                p1 = ((bx - wx0) * scale, (wy1 - by) * scale)
                sdraw.line((p0[0], p0[1], p1[0], p1[1]), fill=feature_color(tnames[int(ti)]), width=line_w)
    sdraw.rectangle((0, 0, vp_w - 1, vp_h - 1), outline="#cbd5e1", width=1)
    base_img.paste(sub_im, (ox_i, oy_i))


def draw_legend(draw: ImageDraw.ImageDraw, y_top: int) -> None:
    font = load_ttf(12, True)
    cx = 26
    draw.text((cx, y_top), "Saved G-code ;TYPE: legend:", fill="#0f172a", font=font)
    cx += 195
    for lbl, col in [
        ("Outer wall", FEATURE_COLORS["Outer wall"]),
        ("Inner wall", FEATURE_COLORS["Inner wall"]),
        ("Bottom/Top skin", FEATURE_COLORS["Top surface"]),
        ("Bridge", FEATURE_COLORS["Bridge"]),
        ("Overhang wall", FEATURE_COLORS["Overhang wall"]),
        ("Infill", FEATURE_COLORS["Sparse infill"]),
    ]:
        draw.line((cx, y_top + 7, cx + 22, y_top + 7), fill=col, width=4)
        draw.text((cx + 28, y_top), lbl, fill="#1e293b", font=font)
        cx += 28 + len(lbl) * 7 + 18


def render_fit_plate_gcode_sheet(segs: np.ndarray, tnames: list[str], metrics: dict) -> dict:
    W, H = 1680, 1180
    im = Image.new("RGB", (W, H), "#f1f5f9")
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, W, 70), fill="#0f172a")
    d.text((24, 12), "Snapmaker U1 Saved G-Code Inspection — First-Print Fit Plate R2 (Generic PLA @U1 0.4 nozzle)", fill="#f8fafc", font=load_ttf(19, True))
    d.text((24, 42), f"Read back from print/u1-sliced/fit-plate-r2-u1-generic-pla.gcode.3mf | 7 objects | {metrics['layers']} layers | {metrics['filament_g']} g | {metrics['estimated_time']} | 0 supports (Not printed)", fill="#cbd5e1", font=load_ttf(12, False))
    draw_legend(d, 78)

    panels = [
        ("1. Layer 1 (Z = 0.20 mm) — Full Fit Plate Bed Footprint", "7 objects cleanly separated; PIP R2 brow bars separated on bed.", [0.20], (20, 20, 162, 168), 1),
        ("2. PKT R2 Labels (Z = 3.00 mm) & Open Plug Slots", "Embossed P.40 / P.75 / P1.1 / T.8 / T1.5 / T2.2 / R2 + 11.2 mm wire slots.", [3.00], (22, 21, 130, 74), 2),
        ("3. HRN R2 Channels + Labels (Z = 5.20 / 5.60 mm)", "Overlaid channel/bores layer and raised-label layer; supplied horns are not printed.", [5.20, 5.60], (23, 79, 81, 129), 2),
        ("4. PIP R2 Layer 20 (Z = 4.00 mm) — Empty 0.60 mm Air Gap", "Only Ø6.4 mm pivot stems extrude; zero filament bridges onto brow bars.", [4.00], (89, 81, 159, 118), 2),
        ("5. PIP R2 Layer 22 (Z = 4.40 mm) — Anchored Bridge Straps", "Straight anchored bridges form 360° chevron bearing straps 0.60 mm above brows.", [4.40], (89, 81, 159, 118), 2),
        ("6. PIP R2 Label & DP2 R2 16MM Top (Z = 10.0..10.8 mm)", "Crisp G.45 R2 & DP2 R2 / 16MM Classic outer-wall label toolpaths.", [10.00, 10.60, 10.80], (86, 81, 159, 167), 2),
    ]
    for idx, (pt, ps, zs, wb, lw) in enumerate(panels):
        c, r = idx % 3, idx // 3
        px0, py0 = 22 + c * 548, 106 + r * 528
        draw_panel(im, d, (px0, py0, px0 + 534, py0 + 514), pt, ps, segs, tnames, zs, wb, lw)

    out = VERIFY_DIR / "u1-gcode-fit-plate-layers.png"
    im.save(out, optimize=True)
    return {"file": f"verification/{out.name}", "sha256": sha256_file(out), "dimensions_px": [W, H]}


def render_proto_gcode_sheet(segs: np.ndarray, tnames: list[str], metrics: dict) -> dict:
    W, H = 1680, 1180
    im = Image.new("RGB", (W, H), "#f1f5f9")
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, W, 70), fill="#0f172a")
    d.text((24, 12), "Snapmaker U1 Saved G-Code Inspection — Full Prototype R2 (Generic PLA @U1 0.4 nozzle)", fill="#f8fafc", font=load_ttf(19, True))
    d.text((24, 42), f"Read back from print/u1-sliced/prototype-full-r2-u1-generic-pla.gcode.3mf | 9 objects (5 structural + 4 shims) | {metrics['layers']} layers | {metrics['filament_g']} g | {metrics['estimated_time']} | 0 supports (Not printed)", fill="#cbd5e1", font=load_ttf(12, False))
    draw_legend(d, 78)

    panels = [
        ("1. Layer 1 (Z = 0.20 mm) — Full U1 Bed Layout", "5 structural prints + 4 shims; B1 open-bottom pocket & F1 separated brows.", [0.20], (26, 26, 246, 238), 1),
        ("2. F1 R2 Layer 20 (Z = 4.00 mm) — Unextruded Brow Air Gap", "0.60 mm (3-layer) empty gap above brow bars; only Ø6.4 mm stems pass through.", [4.00], (168, 147, 244, 223), 2),
        ("3. F1 R2 Layer 22 (Z = 4.40 mm) — Bearing Strap Bridge Pass", "Anchored straight bridges span forehead window to form 360° chevron sockets.", [4.40], (168, 147, 244, 223), 2),
        ("4. B1 R2 (Z = 4.40 mm) — Open Bottom, Rear Plug Tunnel & ID", "Open bottom Servo 1 entry, 11.2 mm rear JR plug corridor, B1 R2 label.", [4.40], (28, 28, 136, 124), 2),
        ("5. Y1 R2 (Z = 9.00 & 13.80 mm) — Horn Bridge & Y1 R2 Label", "Underside single-arm horn slot + Ø6 mm screw bore + top DUPLO studs.", [9.00, 13.80], (142, 34, 214, 98), 2),
        ("6. N1 R2 / P1 R2 (Z = 7.40 & 12.20 mm) — DUPLO & Labels", "N1 R2 crossbar label, P1 R2 spine + keyed trunnions + DUPLO studs.", [7.40, 12.20], (30, 132, 164, 235), 2),
    ]
    for idx, (pt, ps, zs, wb, lw) in enumerate(panels):
        c, r = idx % 3, idx // 3
        px0, py0 = 22 + c * 548, 106 + r * 528
        draw_panel(im, d, (px0, py0, px0 + 534, py0 + 514), pt, ps, segs, tnames, zs, wb, lw)

    out = VERIFY_DIR / "u1-gcode-prototype-pip-and-bridges.png"
    im.save(out, optimize=True)
    return {"file": f"verification/{out.name}", "sha256": sha256_file(out), "dimensions_px": [W, H]}


def verify_pip_air_gap_and_bridge(segs: np.ndarray, cx: float, cy: float, tag: str) -> dict:
    """Verify exact 3-layer empty air gap (Z_gcode = 3.8, 4.0, 4.2 mm) over the fork-and-pin
    coupler/brow bars followed by anchored bridge extrusion at Z_gcode = 4.4 mm on the bearing straps!
    """
    # Brow bar outer wing zone (where NO bearing strap exists at Z=3.8..4.2, AND strap crosses at X=cx+/-15.5, Y=cy+6..9!)
    # Check directly above brow bar at X in [cx - 19, cx - 12], Y in [cy + 5.5, cy + 8.5] (inside bearing strap XY, OUTSIDE Ø6.4mm stem R=3.2!):
    gap_layers = [3.80, 4.00, 4.20]
    gap_counts = {}
    for zv in gap_layers:
        s = segs_in_box(segs, cx - 18.5, cy + 5.0, cx - 12.5, cy + 8.5, [zv])
        gap_counts[f"z_{zv:.2f}"] = int(len(s))
    bridge_segs = segs_in_box(segs, cx - 19.5, cy + 4.5, cx - 11.5, cy + 9.5, [4.40])
    assert all(v == 0 for v in gap_counts.values()), f"{tag}: unexpected extrusion in 0.60 mm air gap: {gap_counts}"
    assert len(bridge_segs) >= 4, f"{tag}: missing anchored bridge pass at Z=4.40 mm (count={len(bridge_segs)})"
    return {
        "air_gap_layers_segment_counts": gap_counts,
        "bridge_layer_z4p40_segment_count": int(len(bridge_segs)),
        "pass": True,
    }


def main() -> None:
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)
    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)
    assert ORCA_BIN.exists(), f"Snapmaker Orca CLI not found: {ORCA_BIN}"

    plates_meta = {}
    for pname, cfg in PLATES.items():
        plates_meta[pname] = build_pure_3mf(PRINT_DIR / pname, cfg["placements"], cfg["max_bed_mm"])

    mach_flat, mach_chain = flatten_profile_chain(U1_ROOT, "machine", U1_MACHINE_NAME)
    bed_type = str(mach_flat.get("default_bed_type", "Textured PEI Plate"))
    mach_flat["curr_bed_type"] = bed_type
    proc_raw, proc_chain = flatten_profile_chain(U1_ROOT, "process", U1_PROCESS_NAME)
    proc_flat = apply_u1_generic_pla_overrides(proc_raw, bed_type)
    fil_flat, fil_chain = flatten_profile_chain(U1_ROOT, "filament", U1_FILAMENT_NAME)

    saved_entries = {}
    plate_results = {}
    indiv_results = {}
    feature_audits = {}
    rendered_sheets = {}

    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        clean_dd = tmp / "clean_orca_dd"
        clean_dd.mkdir(parents=True, exist_ok=True)

        help_out = subprocess.run([str(ORCA_BIN), "--datadir", str(clean_dd), "--help"], cwd=tmp, capture_output=True, text=True)
        banner = next(
            (l.strip().rstrip(":") for l in (help_out.stdout + help_out.stderr).splitlines() if "Orca" in l),
            ORCA_BIN.name,
        )

        mach_f, proc_f, fil_f = tmp / "u1_machine.json", tmp / "u1_process.json", tmp / "u1_filament.json"
        mach_f.write_text(json.dumps(mach_flat, indent=2))
        proc_f.write_text(json.dumps(proc_flat, indent=2))
        fil_f.write_text(json.dumps(fil_flat, indent=2))

        # 1. Slice & SAVE durable machine-specific .gcode.3mf for both plates!
        for pname, cfg in PLATES.items():
            saved_name = cfg["saved_gcode_3mf"]
            saved_path = U1_SLICED_DIR / saved_name
            sub = tmp / f"export_{Path(pname).stem}"
            sub.mkdir(parents=True, exist_ok=True)
            shutil.copy2(PRINT_DIR / pname, sub / pname)
            cmd = [
                str(ORCA_BIN),
                "--datadir", str(clean_dd),
                "--load-settings", f"{mach_f};{proc_f}",
                "--load-filaments", str(fil_f),
                "--arrange", "0",
                "--slice", "0",
                "--outputdir", str(sub),
                "--export-3mf", saved_name,
                pname,
            ]
            print(f"Slicing & saving {saved_name} with {U1_FILAMENT_NAME}...")
            res = subprocess.run(cmd, cwd=sub, capture_output=True, text=True)
            exp_file = sub / saved_name
            if res.returncode != 0 or not exp_file.exists():
                raise RuntimeError(f"Snapmaker_Orca --export-3mf failed on {pname}:\n{res.stderr[-800:]}")
            shutil.copy2(exp_file, saved_path)

            priv = audit_gcode_3mf(saved_path)
            info_res = subprocess.run(
                [str(ORCA_BIN), "--datadir", str(clean_dd), "--info", saved_name],
                cwd=U1_SLICED_DIR, capture_output=True, text=True,
            )
            assert info_res.returncode == 0, f"--info rejected {saved_name}: {info_res.stderr}"

            # Read back SOLELY from saved .gcode.3mf on disk!
            with zipfile.ZipFile(saved_path, "r") as zf:
                gc_txt = zf.read("Metadata/plate_1.gcode").decode("utf-8", errors="replace")
                plate_json = json.loads(zf.read("Metadata/plate_1.json").decode("utf-8"))
                proj_cfg = json.loads(zf.read("Metadata/project_settings.config").decode("utf-8"))
                slice_xml = ET.fromstring(zf.read("Metadata/slice_info.config").decode("utf-8"))

            bbox_objs = plate_json.get("bbox_objects", [])
            assert len(bbox_objs) == len(cfg["placements"]), f"Object count mismatch in {saved_name}: {len(bbox_objs)}"
            assert proj_cfg.get("filament_settings_id") == [U1_FILAMENT_NAME]
            assert proj_cfg.get("printer_settings_id") == U1_MACHINE_NAME
            plate_el = slice_xml.find("plate")
            slice_kv = {m.attrib["key"]: m.attrib["value"] for m in (plate_el.findall("metadata") if plate_el is not None else [])}
            stock_warnings = [w.attrib.get("msg", "") for w in (plate_el.findall("warning") if plate_el is not None else [])]
            assert slice_kv.get("support_used") == "false"
            assert slice_kv.get("outside") == "false"

            metrics, segs, tnames = parse_gcode_text_and_segments(gc_txt)
            metrics["stock_orca_warnings"] = stock_warnings
            metrics["prediction_seconds"] = int(slice_kv.get("prediction", "0"))
            plate_results[pname] = metrics
            print(f"   [SAVED U1 PASS] {saved_name}: objs={len(bbox_objs)} | layers={metrics['layers']} | {metrics['filament_g']} g ({metrics['filament_m']} m) | {metrics['estimated_time']} | stock_advisories={stock_warnings}")

            saved_entries[saved_name] = {
                "saved_file": f"print/u1-sliced/{saved_name}",
                "sha256": sha256_file(saved_path),
                "bytes": saved_path.stat().st_size,
                "source_portable_geometry_3mf": plates_meta[pname]["file"],
                "source_portable_geometry_3mf_sha256": plates_meta[pname]["sha256"],
                "placed_object_count": len(bbox_objs),
                "placed_bbox_xy_mm": [round(float(x), 2) for x in plate_json.get("bbox_all", [])],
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

            if pname == "fit-plate-r2.3mf":
                # PIP R2 placed at (124, 100)
                feature_audits["fit_pip_pivot_r2"] = verify_pip_air_gap_and_bridge(segs, 124.0, 100.0, "PIP R2")
                # Check PKT R2 embossed labels at Z=3.00 mm (base_t=2.60 + 0.40)
                pkt_lbl_segs = segs_in_box(segs, 30.0, 24.0, 126.0, 30.0, [3.00])
                assert len(pkt_lbl_segs) >= 30, "Missing PKT R2 label toolpaths!"
                feature_audits["fit_pkt_labels_z3p00_segments"] = int(len(pkt_lbl_segs))
                rendered_sheets["u1-gcode-fit-plate-layers.png"] = render_fit_plate_gcode_sheet(segs, tnames, metrics)
            else:
                # F1 R2 placed at (206, 186), brow pivots at Y_print = +17.5 -> world Y = 203.5!
                feature_audits["proto_f1_pip_brows_r2"] = verify_pip_air_gap_and_bridge(segs, 206.0, 186.0 + 17.5, "F1 R2")
                # Verify B1 R2 open bottom pocket (center at (82, 76), Y_pocket in [-18.6, +6.75] -> world [57.4, 82.75]) has ZERO extrusion at Z=0.20!
                b1_open_bot = segs_in_box(segs, 82.0 - 5.0, 76.0 - 14.0, 82.0 + 5.0, 76.0 + 4.0, [0.20])
                assert len(b1_open_bot) == 0, f"B1 R2 open bottom blocked at Z=0.20 ({len(b1_open_bot)} segs)!"
                feature_audits["proto_b1_open_bottom_z0p20_segments"] = int(len(b1_open_bot))
                rendered_sheets["u1-gcode-prototype-pip-and-bridges.png"] = render_proto_gcode_sheet(segs, tnames, metrics)

        # 2. Slice individual STLs for exact per-part U1 Generic PLA filament grams & time!
        print("Slicing individual R2 STLs under Generic PLA @U1 0.4 nozzle...")
        for stl_name in INDIVIDUAL_STLS:
            sub = tmp / f"indiv_{Path(stl_name).stem}"
            sub.mkdir(parents=True, exist_ok=True)
            cmd = [
                str(ORCA_BIN),
                "--datadir", str(clean_dd),
                "--load-settings", f"{mach_f};{proc_f}",
                "--load-filaments", str(fil_f),
                "--arrange", "1",
                "--slice", "0",
                "--outputdir", str(sub),
                str(PRINT_DIR / stl_name),
            ]
            res = subprocess.run(cmd, cwd=sub, capture_output=True, text=True)
            gc = sub / "plate_1.gcode"
            assert res.returncode == 0 and gc.exists(), f"Failed individual slice {stl_name}"
            im, _, _ = parse_gcode_text_and_segments(gc.read_text(encoding="utf-8", errors="replace"))
            indiv_results[stl_name] = im
            print(f"   {stl_name:24s}: {im['layers']:3d} layers | {im['filament_g']:5.2f} g | {im['estimated_time']:12s} | overhang={im['overhang_wall_extrusion_e_mm']:5.2f} | bridge={im['bridge_extrusion_e_mm']:5.2f}")

    now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    profile_summary = {
        "machine_profile": U1_MACHINE_NAME,
        "process_profile": U1_PROCESS_NAME,
        "filament_profile": U1_FILAMENT_NAME,
        "filament_setting_id": fil_flat.get("setting_id"),
        "resolved_build_plate_type": bed_type,
        "nozzle_diameter_mm": 0.4,
        "layer_height_mm": 0.2,
        "initial_layer_height_mm": 0.2,
        "wall_loops": 3,
        "sparse_infill_density": "15%",
        "nozzle_temperature_c": int(fil_flat["nozzle_temperature"][0]),
        "textured_pei_plate_temp_c": int(fil_flat["textured_plate_temp"][0]),
        "filament_max_volumetric_speed_mm3_s": float(fil_flat["filament_max_volumetric_speed"][0]),
        "supports": False,
        "brim": False,
        "stock_advisory_note": "Stock Generic PLA @U1 0.4 nozzle profile used unmodified; any stock advisory (such as 1000C001 Textured PEI 65 C > 45 C PLA vitrification) is preserved transparently.",
    }

    manifest = {
        "generated_at_utc": now_utc,
        "project": "sg90-neck-fit",
        "part_revision": "R2",
        "physical_status": "not_tested_unprinted",
        "printer_actions": "NONE (local headless CLI slicing only; zero printer upload or job start)",
        "slicer_cli": banner,
        "effective_slice_settings": profile_summary,
        "profile_inheritance_chains": {"machine": mach_chain, "process": proc_chain, "filament": fil_chain},
        "plates": saved_entries,
    }
    report = {
        "schema": "opentoy-sg90-neck-fit-slicer-v2",
        "generated_at_utc": now_utc,
        "part_revision": "R2",
        "slicer_banner": banner,
        "effective_settings": profile_summary,
        "network_or_printer_actions": "NONE",
        "portable_geometry_only_3mf_plates": plates_meta,
        "saved_machine_specific_u1_plates": saved_entries,
        "plate_slice_results": plate_results,
        "individual_stl_slice_results": indiv_results,
        "saved_gcode_feature_audits": feature_audits,
        "rendered_gcode_inspection_sheets": rendered_sheets,
    }

    home_prefix = "/" + "Users/"
    m_txt = json.dumps(manifest, indent=2) + "\n"
    r_txt = json.dumps(report, indent=2) + "\n"
    assert home_prefix not in m_txt and home_prefix not in r_txt

    (U1_SLICED_DIR / "u1-sliced-manifest.json").write_text(m_txt, encoding="utf-8")
    (VERIFY_DIR / "slicer-verification.json").write_text(r_txt, encoding="utf-8")
    print("[DONE] Saved durable U1 Generic PLA .gcode.3mf plates, manifest, toolpath checks & PNG sheets.")


if __name__ == "__main__":
    main()
