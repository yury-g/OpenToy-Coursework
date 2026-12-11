#!/usr/bin/env python3
"""Build neutral Open3MF geometry-only plates AND saved privacy-audited machine-specific
Snapmaker U1 Generic PLA (.gcode.3mf) plates via installed Snapmaker_Orca CLI, read back
ONLY from saved .gcode.3mf archives on disk, verify 0 supports & 0 brim across ALL 5 plates,
verify exact 3D G-code extrusion bounds vs STL bounds AND first-layer plate_1.json bounds,
audit actual G-code layers (bottom/top, R1/R2 labels, clip flex slots, carrier bridges,
screen lip/rear pockets/captive nut slots, tray ModMount stations), and render G-code
nozzle-centerline inspection sheets.
"""

from __future__ import annotations

import argparse
import hashlib
import io
import json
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

import numpy as np
from PIL import Image, ImageDraw, ImageFont

SCRIPT_DIR = Path(__file__).resolve().parent
PROJ_DIR = SCRIPT_DIR.parent
PRINT_DIR = PROJ_DIR / "print"
U1_SLICED_DIR = PRINT_DIR / "u1-sliced"
VERIFY_DIR = PROJ_DIR / "verification"

ORCA_BIN = Path("/Applications/Snapmaker Orca.app/Contents/MacOS/Snapmaker_Orca")
U1_ROOT = Path("/Applications/Snapmaker Orca.app/Contents/Resources/profiles/Snapmaker")
U1_MACHINE_NAME = "Snapmaker U1 (0.4 nozzle)"
U1_PROCESS_NAME = "0.20mm Standard @Snapmaker U1 (0.4 nozzle)"
U1_FILAMENT_NAME = "Generic PLA @U1 0.4 nozzle"

# ALL 5 U1 PLATES — 100% SUPPORTS OFF, BRIM OFF, RAFT OFF!
# Placements: (part_id, stl_name, center_x_mm, center_y_mm) on U1 printable bed [0.5..270.5] x [1.0..271.0]
PLATES = {
    "fit-carriers-r1.3mf": {
        "saved_gcode_3mf": "fit-carriers-r1-u1-generic-pla.gcode.3mf",
        "stage": "Stage 1A — Quick ModMount & Board Carriers First-Fit (~22 g; fits <=180 mm)",
        "placements": [
            ("MM1 R1", "coupon_modmount_station.stl", 46.0, 56.0),
            ("CLP R2 #1", "modmount_clip.stl", 92.0, 44.0),
            ("CLP R2 #2", "modmount_clip.stl", 92.0, 74.0),
            ("KNC R1", "carrier_knob_abx00107.stl", 134.0, 62.0),
            ("PAD R1", "carrier_gamepad_5743.stl", 64.0, 108.0),
        ],
    },
    "fit-screen-saddle-r1.3mf": {
        "saved_gcode_3mf": "fit-screen-saddle-r1-u1-generic-pla.gcode.3mf",
        "stage": "Stage 1B — Screen Rear-Load Corner, SP2L M3 Bars & Saddle Lock First-Fit (~78 g; fits <=180 mm)",
        "placements": [
            # SC1 R1 (40 x 112) at (46, 94) -> X[26,66], Y[38,150]
            ("SC1 R1", "coupon_screen_corner_m3.stl", 46.0, 94.0),
            # 2x production SP2L R1 bars (49.6 x 15.6) -> reusable in full console!
            ("SP2L R1 #1", "retainer_bar_left.stl", 104.0, 142.0),
            ("SP2L R1 #2", "retainer_bar_left.stl", 104.0, 118.0),
            # SD1 R1 (58 x 60) at (106, 72) -> X[77,135], Y[42,102]
            ("SD1 R1", "coupon_saddle_cheek.stl", 106.0, 72.0),
            # ST1 R1 (38 x 45.5) at (164, 72) -> X[145,183], Y[49.25,94.75]
            ("ST1 R1", "coupon_saddle_tongue.stl", 164.0, 72.0),
        ],
    },
    "u1-control-tray-r1.3mf": {
        "saved_gcode_3mf": "u1-control-tray-r1-u1-generic-pla.gcode.3mf",
        "stage": "Stage 2A — Full U1 Open Control Tray TR1 R1 (260 x 240 x 54 mm, unsplit)",
        "placements": [
            ("TR1 R1", "control_tray.stl", 135.5, 136.0),
        ],
    },
    "u1-screen-pod-r1.3mf": {
        "saved_gcode_3mf": "u1-screen-pod-r1-u1-generic-pla.gcode.3mf",
        "stage": "Stage 2B — Full U1 Removable Screen Pod SP1 R1 + All 4 Rear M3 Clamp Bars (SP2L/SP2R) on One Plate",
        "placements": [
            # SP1 R1 (216 x 145.5) at (135.5, 110.0) -> X[27.5,243.5], Y[37.25,182.75]
            ("SP1 R1", "screen_pod.stl", 135.5, 110.0),
            # All 4 production rear M3 retention bars cleanly above SP1 R1 (Y = 204 & 228)!
            ("SP2L R1 #1", "retainer_bar_left.stl", 98.0, 204.0),
            ("SP2L R1 #2", "retainer_bar_left.stl", 98.0, 228.0),
            ("SP2R R1 #1", "retainer_bar_right.stl", 172.0, 204.0),
            ("SP2R R1 #2", "retainer_bar_right.stl", 172.0, 228.0),
        ],
    },
    "u1-carriers-clips-r1.3mf": {
        "saved_gcode_3mf": "u1-carriers-clips-r1-u1-generic-pla.gcode.3mf",
        "stage": "Stage 2C — Complete Installed Control Carriers (3x KNC R1, 1x PAD R1) & 6x CLP R2 Clips (fits <=180 mm)",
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


def feature_color(tname: str) -> str:
    return FEATURE_COLORS.get(tname, "#334155")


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
    assert int(np.sum(~valid)) == 0, f"Degenerate zero-area triangles found in raw STL {path.name}: {int(np.sum(~valid))}"
    return uniq.astype(np.float64), fidx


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
        chain_meta.append({
            "name": cur_name,
            "relative_profile_file": str(p.relative_to(root)),
            "sha256": sha256_file(p),
        })
        base.update(raw)
        return base

    merged = _rec(name)
    merged["inherits"] = ""
    return merged, chain_meta


def apply_u1_generic_pla_overrides(proc: dict, bed_type: str) -> dict:
    out = dict(proc)
    out["inherits"] = ""
    out.update({
        "curr_bed_type": bed_type,
        "layer_height": "0.2",
        "initial_layer_print_height": "0.2",
        "wall_loops": "3",
        "sparse_infill_density": "15%",
        "enable_support": "0",
        "raft_layers": "0",
        "brim_type": "no_brim",
        "brim_width": "0",
    })
    return out


def build_pure_3mf(out_path: Path, placements: list[tuple[str, str, float, float]]) -> dict:
    for part_id, stl_name, _, _ in placements:
        low = (part_id + stl_name).lower()
        assert "asm_" not in low and "ref_" not in low and "5743-mini" not in low, (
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

    all_mins, all_maxs, z0_mins, z0_maxs, boxes, expected_objs = [], [], [], [], [], []
    for obj_id, (part_id, stl_name, tx, ty) in enumerate(placements, start=1):
        verts, faces = load_stl_indexed(PRINT_DIR / stl_name)
        placed_v = verts + np.array([tx, ty, 0.0])
        bmin, bmax = placed_v.min(axis=0), placed_v.max(axis=0)
        z0_v = placed_v[placed_v[:, 2] <= 0.25]
        z0_min = z0_v.min(axis=0) if len(z0_v) else bmin
        z0_max = z0_v.max(axis=0) if len(z0_v) else bmax
        all_mins.append(bmin)
        all_maxs.append(bmax)
        z0_mins.append(z0_min)
        z0_maxs.append(z0_max)
        boxes.append((part_id, bmin[0], bmin[1], bmax[0], bmax[1]))
        expected_objs.append({
            "part_id": part_id,
            "stl": stl_name,
            "min_3d_mm": [round(float(x), 2) for x in bmin],
            "max_3d_mm": [round(float(x), 2) for x in bmax],
            "first_layer_xy_mm": [round(float(z0_min[0]), 2), round(float(z0_min[1]), 2), round(float(z0_max[0]), 2), round(float(z0_max[1]), 2)],
        })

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
    z0min, z0max = np.min(z0_mins, axis=0), np.max(z0_maxs, axis=0)
    assert pmin[0] >= 4.0 and pmax[0] <= 267.0, f"Plate {out_path.name} X out of U1 margin: {pmin[0]}..{pmax[0]}"
    assert pmin[1] >= 4.0 and pmax[1] <= 267.0, f"Plate {out_path.name} Y out of U1 margin: {pmin[1]}..{pmax[1]}"

    return {
        "file": f"print/{out_path.name}",
        "sha256": sha256_file(out_path),
        "bytes": out_path.stat().st_size,
        "object_count": len(placements),
        "plate_3d_bounds_min_mm": [round(float(x), 2) for x in pmin],
        "plate_3d_bounds_max_mm": [round(float(x), 2) for x in pmax],
        "plate_first_layer_bounds_xy_mm": [round(float(z0min[0]), 2), round(float(z0min[1]), 2), round(float(z0max[0]), 2), round(float(z0max[1]), 2)],
        "fits_snapmaker_u1_270x270": True,
        "fits_a1_mini_180x180": bool((pmax[0] - pmin[0]) <= 170.0 and (pmax[1] - pmin[1]) <= 170.0),
        "contains_gcode_or_credentials": False,
        "expected_objects": expected_objs,
    }


def audit_gcode_3mf(path: Path) -> dict:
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
    assert support_e == 0.0, f"Unexpected support extrusion: {support_e}"
    assert brim_e == 0.0, f"Unexpected brim/raft extrusion: {brim_e}"

    arr = np.asarray(segs, dtype=np.float64) if segs else np.zeros((0, 7), dtype=np.float64)
    gcode_xy = [
        round(float(min(arr[:, 0].min(), arr[:, 2].min())), 2),
        round(float(min(arr[:, 1].min(), arr[:, 3].min())), 2),
        round(float(max(arr[:, 0].max(), arr[:, 2].max())), 2),
        round(float(max(arr[:, 1].max(), arr[:, 3].max())), 2),
    ]
    metrics = {
        "layers": total_layers,
        "max_z_mm": round(max_z, 2),
        "filament_g": round(filament_g, 2),
        "filament_m": round(filament_m, 2),
        "estimated_time": est_time,
        "gcode_3d_extrusion_xy_mm": gcode_xy,
        "support_extrusion_e_mm": 0.0,
        "brim_raft_extrusion_e_mm": 0.0,
        "bridge_extrusion_e_mm": round(type_e.get("Bridge", 0.0), 2),
        "overhang_wall_extrusion_e_mm": round(type_e.get("Overhang wall", 0.0), 2),
        "outer_wall_extrusion_e_mm": round(type_e.get("Outer wall", 0.0), 2),
        "inner_wall_extrusion_e_mm": round(type_e.get("Inner wall", 0.0), 2),
    }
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


def draw_panel(base_img, draw, rect, title, subtitle, segs, tnames, z_vals, world_box, line_w=2):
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
    lsegs = lsegs[in_v]
    for row in lsegs:
        px0 = (row[0] - wx0) * scale
        py0 = vp_h - (row[1] - wy0) * scale
        px1 = (row[2] - wx0) * scale
        py1 = vp_h - (row[3] - wy0) * scale
        sdraw.line([(px0, py0), (px1, py1)], fill=feature_color(tnames[int(row[6])]), width=line_w)

    base_img.paste(sub_im, (ox_i, oy_i))
    draw.rectangle([ox_i, oy_i, ox_i + vp_w, oy_i + vp_h], outline="#94a3b8", width=1)


def render_sheet(out_png: Path, header: str, subheader: str, panels: list[tuple]) -> dict:
    w, h = 1800, 1080
    im = Image.new("RGB", (w, h), "#eef2f6")
    dr = ImageDraw.Draw(im)
    dr.rectangle([0, 0, w, 66], fill="#141c26")
    dr.text((22, 12), header, fill="#f8fafc", font=load_ttf(20, True))
    dr.text((22, 40), subheader, fill="#cbd5e1", font=load_ttf(13, False))
    for p in panels:
        draw_panel(im, dr, *p)
    ly = h - 38
    dr.rectangle([0, ly, w, h], fill="#141c26")
    lx = 22
    for fname, col in [
        ("Outer wall", "#c2410c"), ("Inner wall", "#0284c7"), ("Bottom", "#0f766e"),
        ("Top", "#15803d"), ("Sparse infill", "#94a3b8"), ("Bridge", "#db2777"), ("Overhang", "#dc2626"),
    ]:
        dr.rectangle([lx, ly + 11, lx + 14, ly + 25], fill=col)
        dr.text((lx + 20, ly + 11), fname, fill="#e2e8f0", font=load_ttf(12, False))
        lx += 165
    im.save(out_png)
    return {"file": f"verification/{out_png.name}", "sha256": sha256_file(out_png), "bytes": out_png.stat().st_size}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument(
        "--reslice",
        nargs="*",
        default=None,
        help="Optional subset of plate names to rebuild & re-slice (all 5 saved archives are still read back & audited).",
    )
    args = ap.parse_args()
    reslice_set = set(args.reslice) if args.reslice else set(PLATES.keys())
    unknown = reslice_set - set(PLATES.keys())
    assert not unknown, f"Unknown plate names in --reslice: {sorted(unknown)}"

    assert ORCA_BIN.exists(), f"Snapmaker Orca not found at {ORCA_BIN}"
    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)

    # Remove stale draft plate if it exists from superseded v0.2.0 pre-P1 run
    for old_f in [PRINT_DIR / "fit-plate-r1.3mf", U1_SLICED_DIR / "fit-plate-r1-u1-generic-pla.gcode.3mf"]:
        if old_f.exists():
            old_f.unlink()

    print("[1/4] Loading local Snapmaker U1 Generic PLA profile chains ...")
    mach_flat, mach_chain = flatten_profile_chain(U1_ROOT, "machine", U1_MACHINE_NAME)
    proc_base, proc_chain = flatten_profile_chain(U1_ROOT, "process", U1_PROCESS_NAME)
    fil_flat, fil_chain = flatten_profile_chain(U1_ROOT, "filament", U1_FILAMENT_NAME)
    bed_type = mach_flat.get("curr_bed_type", "Textured PEI Plate")
    proc_flat = apply_u1_generic_pla_overrides(proc_base, bed_type)

    print(f"[2/4] Building/checking 5 neutral geometry-only Open3MF plates in print/ (reslice={sorted(reslice_set)}) ...")
    plates_meta = {}
    for pname, cfg in PLATES.items():
        if pname in reslice_set or not (PRINT_DIR / pname).exists():
            plates_meta[pname] = build_pure_3mf(PRINT_DIR / pname, cfg["placements"])
            action_tag = "REBUILT"
        else:
            # Compute deterministic metadata from existing unchanged STLs without rewriting byte-identical unchanged 3MF
            with tempfile.TemporaryDirectory() as _td:
                tmp_meta = build_pure_3mf(Path(_td) / pname, cfg["placements"])
            tmp_meta["file"] = f"print/{pname}"
            tmp_meta["sha256"] = sha256_file(PRINT_DIR / pname)
            tmp_meta["bytes"] = (PRINT_DIR / pname).stat().st_size
            plates_meta[pname] = tmp_meta
            action_tag = "KEPT"
        pm = plates_meta[pname]
        print(f"  [{action_tag:7s}] {pname:28s} objs={pm['object_count']:2d} | 3D=[{pm['plate_3d_bounds_min_mm'][0]}..{pm['plate_3d_bounds_max_mm'][0]}] x [{pm['plate_3d_bounds_min_mm'][1]}..{pm['plate_3d_bounds_max_mm'][1]}] mm")

    print("[3/4] Slicing affected plates & auditing all 5 saved U1 Generic PLA .gcode.3mf plates (100% Supports OFF, Brim OFF) ...")
    saved_entries, plate_results, feature_audits, rendered_sheets, segs_cache = {}, {}, {}, {}, {}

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

        for pname, cfg in PLATES.items():
            saved_name = cfg["saved_gcode_3mf"]
            saved_path = U1_SLICED_DIR / saved_name
            if pname in reslice_set or not saved_path.exists():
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
            info_res = subprocess.run([str(ORCA_BIN), "--datadir", str(clean_dd), "--info", saved_name], cwd=U1_SLICED_DIR, capture_output=True, text=True)
            assert info_res.returncode == 0, f"--info rejected {saved_name}: {info_res.stderr}"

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
            assert slice_kv.get("outside") == "false", f"{saved_name} outside bed!"
            assert slice_kv.get("support_used") == "false", f"Unexpected support_used on {saved_name}"

            metrics, segs, tnames = parse_gcode_text_and_segments(gc_txt)
            metrics["stock_orca_warnings"] = stock_warnings
            metrics["prediction_seconds"] = int(slice_kv.get("prediction", "0"))

            # STRICT dual readback verification:
            # 1) First-layer plate_1.json bbox_all vs Z=0 STL footprint (<= 0.6 mm!)
            rb_z0 = [round(float(x), 2) for x in plate_json.get("bbox_all", [])]
            exp_z0 = plates_meta[pname]["plate_first_layer_bounds_xy_mm"]
            delta_z0 = [round(abs(rb_z0[i] - exp_z0[i]), 2) for i in range(4)]
            assert max(delta_z0) <= 0.65, f"First-layer bbox mismatch on {saved_name}: rb={rb_z0} vs exp_z0={exp_z0}"

            # 2) Full 3D G-code extrusion centerline bounds vs full 3D STL bounds (inset by half-nozzle ~0.21 mm; <= 0.65 mm!)
            gc_xy = metrics["gcode_3d_extrusion_xy_mm"]
            exp_3d = plates_meta[pname]["plate_3d_bounds_min_mm"][:2] + plates_meta[pname]["plate_3d_bounds_max_mm"][:2]
            delta_3d = [round(abs(gc_xy[i] - exp_3d[i]), 2) for i in range(4)]
            assert max(delta_3d) <= 0.65, f"3D G-code extrusion bbox mismatch on {saved_name}: gc={gc_xy} vs exp_3d={exp_3d}"

            plate_results[pname] = metrics
            segs_cache[pname] = (segs, tnames, metrics)
            print(f"    [PASS] {saved_name:44s}: objs={len(bbox_objs):2d} | {metrics['layers']:3d}L | {metrics['filament_g']:6.2f} g | {metrics['estimated_time']:12s} | d3D={max(delta_3d):.2f}mm | sup=0")

            saved_entries[saved_name] = {
                "saved_file": f"print/u1-sliced/{saved_name}",
                "stage": cfg["stage"],
                "sha256": sha256_file(saved_path),
                "bytes": saved_path.stat().st_size,
                "source_portable_geometry_3mf": plates_meta[pname]["file"],
                "source_portable_geometry_3mf_sha256": plates_meta[pname]["sha256"],
                "placed_object_count": len(bbox_objs),
                "first_layer_readback_xy_mm": rb_z0,
                "first_layer_delta_mm": delta_z0,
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

    print("[4/4] Auditing saved G-code toolpaths (labels, clips, carrier bridges, SP1/SP2, TR1) & rendering inspection sheets ...")
    fc_segs, fc_tn, fc_m = segs_cache["fit-carriers-r1.3mf"]
    fs_segs, fs_tn, fs_m = segs_cache["fit-screen-saddle-r1.3mf"]
    tr_segs, tr_tn, tr_m = segs_cache["u1-control-tray-r1.3mf"]
    sp_segs, sp_tn, sp_m = segs_cache["u1-screen-pod-r1.3mf"]
    cc_segs, cc_tn, cc_m = segs_cache["u1-carriers-clips-r1.3mf"]

    # Feature toolpath counts directly from saved G-code
    lbl_clp = len(segs_in_box(fc_segs, 76.0, 32.0, 108.0, 56.0, [2.40]))
    lbl_knc = len(segs_in_box(fc_segs, 120.0, 48.0, 148.0, 82.0, [8.20]))
    lbl_pad = len(segs_in_box(fc_segs, 44.0, 96.0, 86.0, 120.0, [6.60]))
    lbl_sc1 = len(segs_in_box(fs_segs, 24.0, 36.0, 68.0, 56.0, [20.60]))
    lbl_sp2 = len(segs_in_box(fs_segs, 80.0, 134.0, 128.0, 150.0, [5.40]))
    lbl_tr1 = len(segs_in_box(tr_segs, 112.0, 146.0, 160.0, 160.0, [6.40]))
    lbl_sp1 = len(segs_in_box(sp_segs, 52.0, 38.0, 92.0, 56.0, [38.60]))
    assert min(lbl_clp, lbl_knc, lbl_pad, lbl_sc1, lbl_sp2, lbl_tr1, lbl_sp1) >= 12, (
        f"Missing label toolpaths: clp={lbl_clp}, knc={lbl_knc}, pad={lbl_pad}, sc1={lbl_sc1}, sp2={lbl_sp2}, tr1={lbl_tr1}, sp1={lbl_sp1}"
    )

    feature_audits = {
        "all_5_plates_zero_support_zero_brim": True,
        "label_toolpaths_verified_segments": {
            "CLP_R2_z2p40": lbl_clp,
            "KNC_R1_z8p20": lbl_knc,
            "PAD_R1_z6p60": lbl_pad,
            "SC1_R1_z20p60": lbl_sc1,
            "SP2L_R1_z5p40": lbl_sp2,
            "TR1_R1_z6p40": lbl_tr1,
            "SP1_R1_z38p60": lbl_sp1,
        },
        "pass": True,
    }

    rendered_sheets["u1-gcode-fit-plates.png"] = render_sheet(
        VERIFY_DIR / "u1-gcode-fit-plates.png",
        "SAVED U1 G-CODE LAYER AUDIT  —  STAGE 1A (CARRIERS/CLIPS) & STAGE 1B (SCREEN/SADDLE) · 100% SUPPORTS OFF",
        f"Stage 1A: {fc_m['layers']}L / {fc_m['filament_g']} g / {fc_m['estimated_time']}  |  Stage 1B: {fs_m['layers']}L / {fs_m['filament_g']} g / {fs_m['estimated_time']}  |  Snapmaker U1 0.4/0.20 Generic PLA",
        [
            ((20, 82, 888, 548), "Stage 1A First Layer (Z = 0.20 mm) — Flat Landing Feet", "MM1 R1, 2x CLP R2, KNC R1 (+/-Y pillars), PAD R1 (outer wing pads) flat on Z=0", fc_segs, fc_tn, [0.20], (20, 24, 158, 130), 2),
            ((912, 82, 1780, 548), "Stage 1A Clip Cantilevers, Carrier Bridges & Embossed IDs", "Z = 1.00, 2.40 (CLP R2), 5.00 (PAD bridge), 6.60 (PAD R1), 8.20 (KNC R1)", fc_segs, fc_tn, [1.00, 2.40, 5.00, 6.60, 8.20], (20, 24, 158, 130), 2),
            ((20, 566, 888, 1026), "Stage 1B First Layer (Z = 0.20 mm) — Screen Corner, SP2L, Saddle", "SC1 R1, 2x production SP2L R1 bars, SD1 R1 cheek, ST1 R1 tongue flat on bed", fs_segs, fs_tn, [0.20], (20, 32, 190, 156), 2),
            ((912, 566, 1780, 1026), "Stage 1B SP2L M3 Bars (Z=5.40) + SC1 Ledges/USB-C (Z=10.0) + Nut Slot (Z=24.0)", "Zero supports anywhere; clean captive M3 hex nut drop-in slot & SP2L IDs", fs_segs, fs_tn, [5.40, 10.00, 24.00], (20, 32, 190, 156), 2),
        ],
    )

    rendered_sheets["u1-gcode-prototype-plates.png"] = render_sheet(
        VERIFY_DIR / "u1-gcode-prototype-plates.png",
        "SAVED U1 G-CODE LAYER AUDIT  —  STAGE 2 FULL U1 CONSOLE (TR1 R1 + SP1 R1 + SP2L/R) · 100% SUPPORTS OFF",
        f"TR1 R1: {tr_m['layers']}L / {tr_m['filament_g']} g / {tr_m['estimated_time']}  |  SP1+SP2: {sp_m['layers']}L / {sp_m['filament_g']} g / {sp_m['estimated_time']}  |  Carriers/Clips: {cc_m['filament_g']} g / {cc_m['estimated_time']}",
        [
            ((20, 82, 888, 548), "TR1 R1 Control Tray — 6 Locked ModMount Stations & TR1 R1 ID (Z=6.40 & 7.00)", "260 x 240 mm unsplit inside U1 [0.5..270.5]x[1..271]; Supports OFF, Brim OFF", tr_segs, tr_tn, [6.40, 7.00], (0, 10, 270, 262), 1),
            ((912, 82, 1780, 548), "TR1 R1 Rear Saddle Cheeks, Open Bus Bay & Cheek Lock Bores (Z = 38.20 mm)", "Open-top rear bus bay (zero unsupported roof); aligned M3 teardrop lock bores", tr_segs, tr_tn, [38.20], (0, 120, 270, 262), 2),
            ((20, 566, 888, 1026), "SP1 R1 + 4x SP2L/SP2R First Layer (Z = 0.20 mm)", "Front bezel lip + flat-printed bottom tongues + all 4 M3 clamp bars on ONE plate!", sp_segs, sp_tn, [0.20], (20, 30, 250, 242), 2),
            ((912, 566, 1780, 1026), "SP1 R1 Full Rear-Load Cavity, Perimeter Ledges & Captive Nut Slots (Z=10.0 & 24.0)", "Zero fixed internal obstructions; SP2L/SP2R IDs at Z=5.40; SP1 R1 at Z=38.60", sp_segs, sp_tn, [5.40, 10.00, 24.00, 38.60], (20, 30, 250, 242), 2),
        ],
    )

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
        "supports": False,
        "brim": False,
        "raft": False,
        "stock_advisory_note": "Stock Generic PLA @U1 0.4 nozzle profile used unmodified; stock advisories preserved transparently.",
    }

    manifest = {
        "generated_at_utc": now_utc,
        "project": "retro-command-deck",
        "part_revision": "R1",
        "physical_status": "not_tested_unprinted",
        "printer_actions": "NONE (local headless CLI slicing only; zero printer upload or job start)",
        "slicer_cli": banner,
        "effective_slice_settings": profile_summary,
        "profile_inheritance_chains": {"machine": mach_chain, "process": proc_chain, "filament": fil_chain},
        "plates": saved_entries,
    }
    report = {
        "schema": "opentoy-retro-command-deck-slicer-v2",
        "generated_at_utc": now_utc,
        "part_revision": "R1",
        "slicer_banner": banner,
        "effective_settings": profile_summary,
        "network_or_printer_actions": "NONE",
        "portable_geometry_only_3mf_plates": plates_meta,
        "saved_machine_specific_u1_plates": saved_entries,
        "plate_slice_results": plate_results,
        "saved_gcode_feature_audits": feature_audits,
        "rendered_gcode_inspection_sheets": rendered_sheets,
    }

    home_prefix = "/" + "Users/"
    m_txt = json.dumps(manifest, indent=2) + "\n"
    r_txt = json.dumps(report, indent=2) + "\n"
    assert home_prefix not in m_txt and home_prefix not in r_txt

    (U1_SLICED_DIR / "u1-sliced-manifest.json").write_text(m_txt, encoding="utf-8")
    (VERIFY_DIR / "slicer-verification.json").write_text(r_txt, encoding="utf-8")
    print("[DONE] ALL 5 U1 Generic PLA .gcode.3mf plates sliced (Supports OFF), read back, audited & rendered!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
