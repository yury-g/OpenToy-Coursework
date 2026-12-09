#!/usr/bin/env python3
"""Build credential-free geometry-only Open3MF plates for Snapmaker U1 (270x270 mm),
slice with installed Snapmaker_Orca CLI using stock 'Generic PLA @U1 0.4 nozzle' on
'Textured PEI Plate' (65 C bed, 220 C nozzle, 12 mm3/s max volumetric speed, 0.20 mm layers,
4 walls, 20% infill, 0 supports, 0 brim), save privacy-audited machine-specific .gcode.3mf
archives + manifest under print/u1-sliced/, read back and verify the saved outputs (placed
parts, MD5 integrity, open cutouts, thin features, boss wall loops, per-character + moat-isolated
glyphs), and render multi-layer G-code nozzle centerline inspection sheets."""

from __future__ import annotations

import hashlib
import io
import json
import math
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from collections import Counter, defaultdict
from datetime import datetime, timezone
from pathlib import Path

import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFont

PROJ_DIR = Path(__file__).resolve().parent.parent
REPO_ROOT = PROJ_DIR.parents[2]
SCAD_PATH = PROJ_DIR / "cad" / "xiao_six_screen_faceplate.scad"
PARAMS_PATH = PROJ_DIR / "cad" / "parameters.json"
PRINT_DIR = PROJ_DIR / "print"
U1_SLICED_DIR = PRINT_DIR / "u1-sliced"
VERIFY_DIR = PROJ_DIR / "verification"
GEOM_JSON = VERIFY_DIR / "geometry-verification.json"

ORCA_BIN = Path("/Applications/Snapmaker Orca.app/Contents/MacOS/Snapmaker_Orca")
U1_ROOT = Path("/Applications/Snapmaker Orca.app/Contents/Resources/profiles/Snapmaker")
U1_MACHINE_NAME = "Snapmaker U1 (0.4 nozzle)"
U1_PROCESS_NAME = "0.20mm Standard @Snapmaker U1 (0.4 nozzle)"
U1_FILAMENT_NAME = "Generic PLA @U1 0.4 nozzle"

INDIVIDUAL_STLS = [
    ("faceplate", "xiao_six_screen_faceplate.stl"),
    ("coupon_six_screen", "fit_coupon_six_screen.stl"),
    ("clamp_large_oled", "clamp_large_oled.stl"),
    ("clamp_small_oled", "clamp_small_oled.stl"),
    ("clamp_mouth_oled", "clamp_mouth_oled.stl"),
    ("clamp_xiao", "clamp_xiao.stl"),
    ("spacer_mux_2p6", "spacer_mux_2p6mm.stl"),
    ("shim_0p4", "shim_corner_0p4mm.stl"),
    ("shim_0p8", "shim_corner_0p8mm.stl"),
]

# Pre-arranged coordinates centered on Snapmaker U1 (270 x 270 mm) bed with --arrange 0
PLATES_3MF = {
    "xiao-six-screen-faceplate-plate.3mf": [
        ("faceplate", "xiao_six_screen_faceplate.stl", 135.0, 135.0),
    ],
    "six-screen-clamps-and-shims-plate.3mf": [
        # 5x CLG1 (4 required for 2 large bays + 1 spare) + 2x CXO1 (1 required + 1 spare)
        ("clamp_large_oled", "clamp_large_oled.stl", 70.0, 72.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 90.0, 72.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 110.0, 72.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 130.0, 72.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 150.0, 72.0),
        ("clamp_xiao", "clamp_xiao.stl", 184.0, 66.0),
        ("clamp_xiao", "clamp_xiao.stl", 184.0, 82.0),
        # 5x CSM1 (4 required for 2 small bays + 1 spare) + 2x CMN1
        ("clamp_small_oled", "clamp_small_oled.stl", 70.0, 118.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 91.0, 118.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 112.0, 118.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 133.0, 118.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 154.0, 118.0),
        ("clamp_mouth_oled", "clamp_mouth_oled.stl", 178.0, 115.0),
        ("clamp_mouth_oled", "clamp_mouth_oled.stl", 196.0, 115.0),
        # Remaining 3x CMN1 (total 5x CMN1: 4 required for 2 mouth bays + 1 spare) + 5x MW1 (4 required + 1 spare)
        ("clamp_mouth_oled", "clamp_mouth_oled.stl", 70.0, 152.0),
        ("clamp_mouth_oled", "clamp_mouth_oled.stl", 88.0, 152.0),
        ("clamp_mouth_oled", "clamp_mouth_oled.stl", 106.0, 152.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 126.0, 156.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 144.0, 156.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 162.0, 156.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 180.0, 156.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 198.0, 156.0),
        # 12x S04 (0.40 mm) + 6x S08 (0.80 mm)
        ("shim_0p4", "shim_corner_0p4mm.stl", 70.0, 178.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 91.0, 178.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 112.0, 178.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 133.0, 178.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 154.0, 178.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 175.0, 178.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 196.0, 178.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 70.0, 194.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 91.0, 194.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 112.0, 194.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 133.0, 194.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 154.0, 194.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 175.0, 194.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 196.0, 194.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 70.0, 210.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 91.0, 210.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 112.0, 210.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 133.0, 210.0),
    ],
    "mouth-and-eye-fit-coupon-plate.3mf": [
        # Optional tri-bay trial kit (C6N R1 + 2x CLG1 + 2x CSM1 + 2x CMN1 + 1x MW1 + 4x S04 + 3x S08 = 15 pcs)
        ("coupon_six_screen", "fit_coupon_six_screen.stl", 135.0, 96.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 60.0, 162.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 80.0, 162.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 102.0, 162.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 123.0, 162.0),
        ("clamp_mouth_oled", "clamp_mouth_oled.stl", 145.0, 160.0),
        ("clamp_mouth_oled", "clamp_mouth_oled.stl", 163.0, 160.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 183.0, 152.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 183.0, 168.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 183.0, 184.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 205.0, 152.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 205.0, 168.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 205.0, 184.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 183.0, 200.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 205.0, 200.0),
    ],
}

SAVED_U1_OUTPUT_MAP = {
    "xiao-six-screen-faceplate-plate.3mf": "xiao-six-screen-faceplate-u1-generic-pla.gcode.3mf",
    "six-screen-clamps-and-shims-plate.3mf": "six-screen-clamps-and-shims-u1-generic-pla.gcode.3mf",
    "mouth-and-eye-fit-coupon-plate.3mf": "mouth-and-eye-fit-coupon-u1-generic-pla.gcode.3mf",
}

PART_TO_CODE = {
    "clamp_large_oled": "CLG1",
    "clamp_small_oled": "CSM1",
    "clamp_mouth_oled": "CMN1",
    "clamp_xiao": "CXO1",
    "spacer_mux_2p6": "MW1",
    "shim_0p4": "S04",
    "shim_0p8": "S08",
}

TOOLPATH_PANELS: dict[str, list[dict]] = defaultdict(list)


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
    return ImageFont.load_default(size=size)


def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def sha256_file(p: Path) -> str:
    return sha256_bytes(p.read_bytes())


def pack_sublabels_horizontally(aux_chars: list[dict], segs: np.ndarray, tx: float, ty: float) -> np.ndarray:
    """Crop each auxiliary floor word at its own raised Z layers and pack side-by-side so every glyph is zoomed & inspectable."""
    by_lbl: dict[str, list[dict]] = defaultdict(list)
    for c in aux_chars:
        by_lbl[c["label_text"]].append(c)

    mid_x = 0.5 * (segs[:, 0] + segs[:, 2])
    mid_y = 0.5 * (segs[:, 1] + segs[:, 3])
    zz = segs[:, 4]

    packed_chunks: list[np.ndarray] = []
    cur_x = 0.0
    for _, cbs in by_lbl.items():
        x0 = min(c["bbox_min_mm"][0] for c in cbs) + tx - 0.18
        x1 = max(c["bbox_max_mm"][0] for c in cbs) + tx + 0.18
        y0 = min(c["bbox_min_mm"][1] for c in cbs) + ty - 0.18
        y1 = max(c["bbox_max_mm"][1] for c in cbs) + ty + 0.18
        z0 = cbs[0]["bbox_min_mm"][2] + 0.12
        z1 = cbs[0]["bbox_max_mm"][2] + 0.12
        m = (mid_x >= x0) & (mid_x <= x1) & (mid_y >= y0) & (mid_y <= y1) & (zz >= z0) & (zz <= z1)
        sub = segs[m, :6].copy()
        if len(sub) == 0:
            continue
        xmin_l = float(min(sub[:, 0].min(), sub[:, 2].min()))
        ymin_l = float(min(sub[:, 1].min(), sub[:, 3].min()))
        xmax_l = float(max(sub[:, 0].max(), sub[:, 2].max()))
        sub[:, [0, 2]] = sub[:, [0, 2]] - xmin_l + cur_x
        sub[:, [1, 3]] = sub[:, [1, 3]] - ymin_l
        packed_chunks.append(sub)
        cur_x += (xmax_l - xmin_l) + 2.40
    return np.vstack(packed_chunks) if packed_chunks else np.zeros((0, 6))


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


def apply_standard_0p20_4wall_overrides(proc: dict, bed_type: str) -> dict:
    out = dict(proc)
    out["inherits"] = ""
    out.update(
        {
            "curr_bed_type": bed_type,
            "layer_height": "0.2",
            "initial_layer_print_height": "0.2",
            "wall_loops": "4",
            "sparse_infill_density": "20%",
            "enable_support": "0",
            "raft_layers": "0",
            "brim_type": "no_brim",
            "brim_width": "0",
        }
    )
    return out


def build_pure_3mf(out_path: Path, placements: list[tuple[str, str, float, float]]) -> dict:
    """Write a deterministic, credential-free, geometry-only Open3MF archive (`unit='millimeter'`)."""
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

    all_mins = []
    all_maxs = []
    part_boxes_2d = []
    for obj_id, (part_id, stl_name, tx, ty) in enumerate(placements, start=1):
        tm = trimesh.load_mesh(PRINT_DIR / stl_name)
        verts = np.asarray(tm.vertices, dtype=np.float64)
        faces = np.asarray(tm.faces, dtype=np.int64)
        placed_v = verts + np.array([tx, ty, 0.0])
        bmin = placed_v.min(axis=0)
        bmax = placed_v.max(axis=0)
        all_mins.append(bmin)
        all_maxs.append(bmax)
        part_boxes_2d.append((part_id, bmin[0], bmin[1], bmax[0], bmax[1]))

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

    min_pair_sep = 999.0
    for i in range(len(part_boxes_2d)):
        _, ax0, ay0, ax1, ay1 = part_boxes_2d[i]
        for j in range(i + 1, len(part_boxes_2d)):
            _, bx0, by0, bx1, by1 = part_boxes_2d[j]
            sep_x = max(0.0, max(bx0 - ax1, ax0 - bx1))
            sep_y = max(0.0, max(by0 - ay1, ay0 - by1))
            pair_sep = max(sep_x, sep_y)
            min_pair_sep = min(min_pair_sep, pair_sep)
            assert pair_sep >= 4.0, (
                f"Objects {i+1} and {j+1} too close on {out_path.name}: sep=({sep_x:.2f}, {sep_y:.2f})"
            )

    lines.append("  </resources>")
    lines.append("  <build>")
    for obj_id, (_, _, tx, ty) in enumerate(placements, start=1):
        lines.append(f'    <item objectid="{obj_id}" transform="1 0 0 0 1 0 0 0 1 {tx:.3f} {ty:.3f} 0.000"/>')
    lines.append("  </build>")
    lines.append("</model>\n")
    model_xml = "\n".join(lines)
    home_prefix = "/" + "Users/"
    assert home_prefix not in model_xml, "Private home path leaked into 3MF XML!"

    fixed_dt = (2026, 12, 8, 12, 0, 0)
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

    pmin = np.min(all_mins, axis=0)
    pmax = np.max(all_maxs, axis=0)
    span_xy = [float(pmax[0] - pmin[0]), float(pmax[1] - pmin[1])]
    assert pmin[0] >= 10.0 and pmax[0] <= 260.0, f"{out_path.name} X bounds outside U1 bed: {pmin[0]}..{pmax[0]}"
    assert pmin[1] >= 10.0 and pmax[1] <= 260.0, f"{out_path.name} Y bounds outside U1 bed: {pmin[1]}..{pmax[1]}"

    counts_by_part = Counter(p[0] for p in placements)
    return {
        "file": f"print/{out_path.name}",
        "sha256": sha256_file(out_path),
        "bytes": out_path.stat().st_size,
        "object_count": len(placements),
        "part_counts": dict(counts_by_part),
        "min_pairwise_bbox_separation_mm": None if len(placements) < 2 else round(float(min_pair_sep), 2),
        "fits_snapmaker_u1_270x270": True,
        "span_fits_180x180_if_recentered": bool(span_xy[0] <= 174.0 and span_xy[1] <= 174.0),
        "plate_bounds_min_mm": [round(float(x), 2) for x in pmin],
        "plate_bounds_max_mm": [round(float(x), 2) for x in pmax],
        "plate_span_xy_mm": [round(span_xy[0], 2), round(span_xy[1], 2)],
        "contains_gcode_or_machine_credentials": False,
    }


X_RE = re.compile(r"\bX([-+]?\d*\.?\d+)")
Y_RE = re.compile(r"\bY([-+]?\d*\.?\d+)")
Z_RE = re.compile(r"\bZ([-+]?\d*\.?\d+)")
E_RE = re.compile(r"\bE([-+]?\d*\.?\d+)")


def parse_gcode_text_and_segments(text: str, source_tag: str) -> tuple[dict, np.ndarray, list[str]]:
    total_layers = 0
    max_z = 0.0
    filament_g = 0.0
    filament_m = 0.0
    est_time = ""

    type_extrusion_e: dict[str, float] = defaultdict(float)
    type_names: list[str] = ["Unknown"]
    type_idx_map: dict[str, int] = {"Unknown": 0}
    cur_type = "Unknown"
    cur_type_idx = 0
    in_exec = False
    in_machine_macro = False
    rel_e = True
    last_abs_e = 0.0

    bed_cmds: list[str] = []
    nozzle_cmds: list[str] = []
    footer_kv: dict[str, str] = {}

    cx, cy, cz = 0.0, 0.0, 0.0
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
            in_machine_macro = True
            continue
        if line in ("; MACHINE_START_GCODE_END", "; MACHINE_END_GCODE_END"):
            in_machine_macro = False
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
        elif line.startswith("; filament used [m] ="):
            filament_m = float(line.split("=", 1)[1].strip())
        elif line.startswith("; filament used [mm] ="):
            vals = [float(x) for x in line.split("=", 1)[1].replace(",", " ").split()]
            filament_m = sum(vals) / 1000.0
        elif line.startswith("; total filament length [mm] :"):
            vals = [float(x) for x in line.split(":", 1)[1].replace(",", " ").split() if x]
            filament_m = sum(vals) / 1000.0
        elif line.startswith("; estimated printing time (normal mode) ="):
            est_time = line.split("=", 1)[1].strip()
        elif line.startswith("; model printing time:") and not est_time:
            est_time = line.lstrip("; ").strip()
        elif line.startswith(";TYPE:") or line.startswith("; FEATURE:"):
            cur_type = line.split(":", 1)[1].strip()
            if cur_type not in type_idx_map:
                type_idx_map[cur_type] = len(type_names)
                type_names.append(cur_type)
            cur_type_idx = type_idx_map[cur_type]
        elif not in_exec and line.startswith("; ") and " = " in line:
            k_f, v_f = line[2:].split(" = ", 1)
            if k_f in (
                "curr_bed_type",
                "filament_settings_id",
                "filament_max_volumetric_speed",
                "nozzle_temperature",
                "nozzle_temperature_initial_layer",
                "textured_plate_temp",
                "textured_plate_temp_initial_layer",
                "hot_plate_temp",
                "print_settings_id",
                "printer_settings_id",
            ):
                footer_kv[k_f] = v_f.strip()
        elif in_exec:
            code = line.split(";", 1)[0].strip()
            if not code:
                continue
            if code.startswith(("M140 ", "M190 ")):
                bed_cmds.append(code)
            elif code.startswith(("M104 ", "M109 ")):
                nozzle_cmds.append(code)
            if code.startswith("M83"):
                rel_e = True
            elif code.startswith("M82"):
                rel_e = False
            elif code.startswith("G92"):
                me = E_RE.search(code)
                if me:
                    last_abs_e = float(me.group(1))
            elif code.startswith("G0 ") or code.startswith("G1 "):
                mx = X_RE.search(code)
                my = Y_RE.search(code)
                mz = Z_RE.search(code)
                me = E_RE.search(code)
                nx = float(mx.group(1)) if mx else cx
                ny = float(my.group(1)) if my else cy
                nz = float(mz.group(1)) if mz else cz
                de = 0.0
                if me:
                    ev = float(me.group(1))
                    de = ev if rel_e else (ev - last_abs_e)
                    last_abs_e = ev
                if de > 0.0 and not in_machine_macro and cur_type != "Custom":
                    type_extrusion_e[cur_type] += de
                    if mx or my:
                        segs.append((cx, cy, nx, ny, nz, de, cur_type_idx))
                cx, cy, cz = nx, ny, nz

    support_e = sum(v for k, v in type_extrusion_e.items() if "support" in k.lower())
    brim_e = sum(v for k, v in type_extrusion_e.items() if "brim" in k.lower() or "raft" in k.lower())
    assert total_layers > 0, f"Zero layers sliced in {source_tag}"
    assert filament_m > 0.0 and filament_g > 0.0, f"Missing positive filament usage in {source_tag}"
    assert support_e == 0.0, f"Unexpected support toolpaths ({support_e} mm) in {source_tag}"
    assert brim_e == 0.0, f"Unexpected brim/raft toolpaths ({brim_e} mm) in {source_tag}"
    assert type_extrusion_e.get("Outer wall", 0.0) > 0.0, f"Missing outer walls in {source_tag}"
    assert any("S65" in c for c in bed_cmds), f"Expected 65 C Textured PEI bed command in {source_tag}, got {bed_cmds}"
    assert any("S220" in c for c in nozzle_cmds), f"Expected 220 C Generic PLA nozzle command in {source_tag}, got {nozzle_cmds}"

    metrics = {
        "layers": total_layers,
        "max_z_mm": round(max_z, 2),
        "filament_g": round(filament_g, 2),
        "filament_m": round(filament_m, 3),
        "estimated_time": est_time,
        "support_extrusion_e_mm": round(support_e, 4),
        "brim_raft_extrusion_e_mm": round(brim_e, 4),
        "bridge_extrusion_e_mm": round(type_extrusion_e.get("Bridge", 0.0), 3),
        "overhang_wall_extrusion_e_mm": round(type_extrusion_e.get("Overhang wall", 0.0), 3),
        "outer_wall_extrusion_e_mm": round(type_extrusion_e.get("Outer wall", 0.0), 2),
        "inner_wall_extrusion_e_mm": round(type_extrusion_e.get("Inner wall", 0.0), 2),
        "verified_bed_temp_commands": sorted(set(bed_cmds)),
        "verified_220c_nozzle_commands": sorted({c for c in nozzle_cmds if "220" in c}),
        "gcode_footer_profile_summary": footer_kv,
    }
    arr = np.asarray(segs, dtype=np.float64) if segs else np.zeros((0, 7), dtype=np.float64)
    return metrics, arr, type_names


def audit_and_sanitize_gcode_3mf(saved_path: Path) -> dict:
    """Inspect every member of a saved Snapmaker_Orca .gcode.3mf archive for private filesystem
    paths, usernames, hostnames, printer tokens, or non-empty DesignerUserId. Strip only nonessential
    private metadata/comments if ever present (updating plate_1.gcode.md5 if plate_1.gcode changes)
    without altering motion semantics, and disclose exact audit results."""
    home_tok = "/" + "Users/"
    var_tok = "/" + "var/folders/"
    priv_tok = "/" + "private/var/"
    tmp_tok = "/" + "tmp/"
    user_tok = Path.home().name
    forbidden_substrings = [home_tok, var_tok, priv_tok, tmp_tok, user_tok, "printhost_apikey", "access_code"]

    sanitized_actions: list[str] = []
    member_list: list[dict] = []
    needs_rewrite = False
    updated_entries: dict[str, bytes] = {}
    orig_infos: list[zipfile.ZipInfo] = []

    with zipfile.ZipFile(saved_path, "r") as zf:
        orig_infos = zf.infolist()
        for zi in orig_infos:
            raw_b = zf.read(zi.filename)
            txt = raw_b.decode("utf-8", errors="replace")
            if zi.filename == "3D/3dmodel.model":
                m_uid = re.search(r'<metadata name="DesignerUserId">([^<]+)</metadata>', txt)
                if m_uid and m_uid.group(1).strip():
                    txt = re.sub(
                        r'<metadata name="DesignerUserId">[^<]+</metadata>',
                        '<metadata name="DesignerUserId"></metadata>',
                        txt,
                    )
                    raw_b = txt.encode("utf-8")
                    sanitized_actions.append("Cleared non-empty DesignerUserId in 3D/3dmodel.model")
                    needs_rewrite = True
            for bad in forbidden_substrings:
                if bad and bad in txt:
                    if zi.filename.endswith(".gcode"):
                        cleaned_lines = []
                        for ln in txt.splitlines(keepends=True):
                            if ln.lstrip().startswith(";") and bad in ln:
                                sanitized_actions.append(f"Removed private path token from comment in {zi.filename}")
                                continue
                            assert bad not in ln, f"Forbidden token {bad!r} found in executable line of {zi.filename}!"
                            cleaned_lines.append(ln)
                        txt = "".join(cleaned_lines)
                        raw_b = txt.encode("utf-8")
                        needs_rewrite = True
                    else:
                        raise AssertionError(f"Forbidden private token {bad!r} found in {saved_path.name}:{zi.filename}")
            updated_entries[zi.filename] = raw_b

    if needs_rewrite:
        if "Metadata/plate_1.gcode" in updated_entries and "Metadata/plate_1.gcode.md5" in updated_entries:
            new_md5 = hashlib.md5(updated_entries["Metadata/plate_1.gcode"]).hexdigest().upper().encode("utf-8")
            updated_entries["Metadata/plate_1.gcode.md5"] = new_md5
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zout:
            for zi in orig_infos:
                nzi = zipfile.ZipInfo(zi.filename, date_time=zi.date_time)
                nzi.compress_type = zipfile.ZIP_DEFLATED
                zout.writestr(nzi, updated_entries[zi.filename])
        saved_path.write_bytes(buf.getvalue())

    # Final read-back privacy & MD5 audit directly on the saved file on disk
    with zipfile.ZipFile(saved_path, "r") as zf_check:
        for zi in zf_check.infolist():
            b = zf_check.read(zi.filename)
            t = b.decode("utf-8", errors="replace")
            for bad in forbidden_substrings:
                assert not (bad and bad in t), f"Post-audit privacy failure ({bad!r}) in {saved_path.name}:{zi.filename}"
            member_list.append({"name": zi.filename, "uncompressed_bytes": zi.file_size, "compressed_bytes": zi.compress_size})
        gc_b = zf_check.read("Metadata/plate_1.gcode")
        md5_stored = zf_check.read("Metadata/plate_1.gcode.md5").decode("utf-8").strip()
        md5_actual = hashlib.md5(gc_b).hexdigest().upper()
        assert md5_stored == md5_actual, f"MD5 mismatch in {saved_path.name}: stored={md5_stored} != actual={md5_actual}"

    return {
        "sanitization_modified_archive": needs_rewrite,
        "sanitization_actions": sanitized_actions if sanitized_actions else ["none_required_clean_isolated_datadir_export"],
        "privacy_tokens_checked_zero_matches": [
            "home_user_path",
            "temp_var_folders_path",
            "local_username",
            "printhost_apikey",
            "access_code",
            "non_empty_DesignerUserId",
        ],
        "gcode_md5_verified": md5_actual,
        "embedded_gcode_sha256": sha256_bytes(gc_b),
        "embedded_gcode_bytes": len(gc_b),
        "archive_member_count": len(member_list),
        "archive_members": member_list,
    }


def segment_intersects_rect(segs: np.ndarray, x0: float, y0: float, x1: float, y1: float) -> np.ndarray:
    """Vectorized Liang-Barsky / bbox + sample check for extruded 2D segments intersecting [x0, x1] x [y0, y1]."""
    if len(segs) == 0:
        return np.zeros(0, dtype=bool)
    ax, ay, bx, by = segs[:, 0], segs[:, 1], segs[:, 2], segs[:, 3]
    # Fast bbox reject
    cand = (np.maximum(ax, bx) >= x0) & (np.minimum(ax, bx) <= x1) & (np.maximum(ay, by) >= y0) & (np.minimum(ay, by) <= y1)
    idx = np.where(cand)[0]
    if len(idx) == 0:
        return cand
    # Sample 17 points along candidate segments (exact for axis-aligned/short slicer segments)
    ts = np.linspace(0.0, 1.0, 17)[None, :]
    px = ax[idx, None] + (bx[idx] - ax[idx])[:, None] * ts
    py = ay[idx, None] + (by[idx] - ay[idx])[:, None] * ts
    hit = np.any((px >= x0) & (px <= x1) & (py >= y0) & (py <= y1), axis=1)
    out = np.zeros(len(segs), dtype=bool)
    out[idx] = hit
    return out


def verify_character_group_and_moat(
    char_boxes: list[dict],
    segs: np.ndarray,
    type_names: list[str],
    tx: float,
    ty: float,
    moat_outer_mm: float,
    context_tag: str,
) -> tuple[list[dict], list[dict], np.ndarray]:
    outer_idx = type_names.index("Outer wall")
    mid_x = 0.5 * (segs[:, 0] + segs[:, 2])
    mid_y = 0.5 * (segs[:, 1] + segs[:, 3])
    zz = segs[:, 4]
    ee = segs[:, 5]
    tt = segs[:, 6].astype(np.int64)

    group_mask = np.zeros(len(segs), dtype=bool)
    results: list[dict] = []

    by_word: dict[str, list[dict]] = defaultdict(list)
    for cb in char_boxes:
        by_word[cb["label_text"]].append(cb)
        bmin = cb["bbox_min_mm"]
        bmax = cb["bbox_max_mm"]
        x0, x1 = bmin[0] + tx - 0.18, bmax[0] + tx + 0.18
        y0, y1 = bmin[1] + ty - 0.18, bmax[1] + ty + 0.18
        z0, z1 = bmin[2] + 0.12, bmax[2] + 0.12
        mask = (mid_x >= x0) & (mid_x <= x1) & (mid_y >= y0) & (mid_y <= y1) & (zz >= z0) & (zz <= z1)

        c_segs = int(np.sum(mask))
        c_outer = int(np.sum(mask & (tt == outer_idx)))
        c_e = float(np.sum(ee[mask]))
        c_layers = sorted({round(float(z), 2) for z in zz[mask]})
        assert c_segs >= 2 and c_outer >= 2 and c_e > 0.015, (
            f"{context_tag}: character '{cb['char']}' of '{cb['label_text']}' dropped out! "
            f"segs={c_segs}, outer={c_outer}, E={c_e:.4f} mm"
        )
        if cb["char"] == "X":
            sub_pts = np.vstack([segs[mask, 0:2], segs[mask, 2:4]])
            xc_m = 0.5 * (bmin[0] + bmax[0]) + tx
            yc_m = 0.5 * (bmin[1] + bmax[1]) + ty
            q_bl = np.any((sub_pts[:, 0] < xc_m) & (sub_pts[:, 1] < yc_m))
            q_br = np.any((sub_pts[:, 0] > xc_m) & (sub_pts[:, 1] < yc_m))
            q_tl = np.any((sub_pts[:, 0] < xc_m) & (sub_pts[:, 1] > yc_m))
            q_tr = np.any((sub_pts[:, 0] > xc_m) & (sub_pts[:, 1] > yc_m))
            assert q_bl and q_br and q_tl and q_tr, (
                f"{context_tag}: character 'X' of '{cb['label_text']}' is missing a diagonal arm! "
                f"quadrants=(BL={q_bl}, BR={q_br}, TL={q_tl}, TR={q_tr})"
            )
        group_mask |= mask
        results.append(
            {
                "char": cb["char"],
                "label_text": cb["label_text"],
                "segment_count": c_segs,
                "outer_wall_segments": c_outer,
                "extruded_e_mm": round(c_e, 4),
                "sliced_z_layers_mm": c_layers,
            }
        )

    # G-code moat isolation check around each word at its raised label Z layers:
    # Any adjacent boss/skirt/wall merging into the label would leave extruded segments inside [inner..outer].
    moat_checks: list[dict] = []
    for lbl_txt, w_cbs in by_word.items():
        wx0 = min(c["bbox_min_mm"][0] for c in w_cbs) + tx
        wy0 = min(c["bbox_min_mm"][1] for c in w_cbs) + ty
        wx1 = max(c["bbox_max_mm"][0] for c in w_cbs) + tx
        wy1 = max(c["bbox_max_mm"][1] for c in w_cbs) + ty
        z0 = w_cbs[0]["bbox_min_mm"][2] + 0.12
        z1 = w_cbs[0]["bbox_max_mm"][2] + 0.12
        z_segs = segs[(zz >= z0) & (zz <= z1)]
        in_outer = segment_intersects_rect(z_segs, wx0 - moat_outer_mm, wy0 - moat_outer_mm, wx1 + moat_outer_mm, wy1 + moat_outer_mm)
        in_inner = segment_intersects_rect(z_segs, wx0 - 0.18, wy0 - 0.18, wx1 + 0.18, wy1 + 0.18)
        moat_intrusions = int(np.sum(in_outer & (~in_inner)))
        assert moat_intrusions == 0, (
            f"{context_tag}: G-code label '{lbl_txt}' merged with adjacent feature! "
            f"{moat_intrusions} extruded segments intruded into [{0.18:.2f}..{moat_outer_mm:.2f}] mm moat ring."
        )
        moat_checks.append(
            {
                "label_text": lbl_txt,
                "gcode_moat_ring_mm": [0.18, round(moat_outer_mm, 2)],
                "intruding_extrusion_segments": moat_intrusions,
            }
        )

    local_paths = segs[group_mask, :6].copy()
    if len(local_paths):
        local_paths[:, [0, 2]] -= tx
        local_paths[:, [1, 3]] -= ty
    return results, moat_checks, local_paths


GCODE_MOAT_OUTER_BY_PART = {
    "faceplate": 1.15,
    "coupon_six_screen": 1.15,
    "clamp_large_oled": 0.85,
    "clamp_small_oled": 0.85,
    "clamp_mouth_oled": 0.85,
    "clamp_xiao": 0.72,
    "spacer_mux_2p6": 0.42,
    "shim_0p4": 0.85,
    "shim_0p8": 0.85,
}


def verify_part_glyphs(
    part_id: str,
    mesh_info: dict,
    segs: np.ndarray,
    type_names: list[str],
    tx: float,
    ty: float,
    slicer_key: str,
    record_preview: bool = False,
) -> dict:
    id_chars = mesh_info["character_bboxes_mm"]
    aux_chars = mesh_info.get("auxiliary_label_character_bboxes_mm", [])
    moat_mm = GCODE_MOAT_OUTER_BY_PART[part_id]

    id_res, id_moat, id_paths = verify_character_group_and_moat(
        id_chars, segs, type_names, tx, ty, moat_mm, f"{slicer_key}/{part_id}/ID"
    )
    aux_res, aux_moat, aux_paths = ([], [], np.zeros((0, 6)))
    if aux_chars:
        aux_res, aux_moat, aux_paths = verify_character_group_and_moat(
            aux_chars, segs, type_names, tx, ty, moat_mm, f"{slicer_key}/{part_id}/AUX"
        )

    if record_preview:
        rot_deg = id_chars[0]["rot_z_deg"]
        z_layers = sorted({z for r in id_res for z in r["sliced_z_layers_mm"]})
        TOOLPATH_PANELS[slicer_key].append(
            {
                "title": f"{mesh_info['molded_code']}  |  {part_id}",
                "subtitle": f"Z layers {z_layers} mm  |  {len(id_res)} chars  |  {len(id_paths)} segs  |  E={sum(r['extruded_e_mm'] for r in id_res):.2f} mm",
                "paths": id_paths,
                "rot_z_deg": rot_deg,
            }
        )
        if len(aux_paths) > 0:
            packed_aux = pack_sublabels_horizontally(aux_chars, segs, tx, ty)
            aux_names = " / ".join(dict.fromkeys(c["label_text"] for c in aux_chars))
            aux_z = sorted({z for r in aux_res for z in r["sliced_z_layers_mm"]})
            TOOLPATH_PANELS[slicer_key].append(
                {
                    "title": f"{aux_names}  ({part_id} floor codes, zoomed)",
                    "subtitle": f"Z layers {aux_z} mm  |  {len(aux_res)} chars  |  {len(aux_paths)} segs  |  moat={moat_mm:.2f} mm clean",
                    "paths": packed_aux,
                    "rot_z_deg": 0,
                }
            )

    return {
        "molded_code": mesh_info["molded_code"],
        "all_id_characters_verified": True,
        "id_character_count": len(id_res),
        "id_total_segments": sum(r["segment_count"] for r in id_res),
        "id_total_extruded_e_mm": round(sum(r["extruded_e_mm"] for r in id_res), 4),
        "id_characters": id_res,
        "auxiliary_floor_character_count": len(aux_res),
        "auxiliary_floor_characters": aux_res,
        "gcode_moat_isolation_checks": id_moat + aux_moat,
    }


def count_radial_ray_crossings(segs_layer: np.ndarray, cx: float, cy: float, r_min: float, r_max: float) -> dict:
    """Count actual concentric extruded nozzle paths crossing 4 cardinal rays [r_min, r_max] around a boss center (cx, cy)."""
    counts = {}
    for dir_name, (dx, dy) in [("+X", (1.0, 0.0)), ("-X", (-1.0, 0.0)), ("+Y", (0.0, 1.0)), ("-Y", (0.0, -1.0))]:
        if dx != 0.0:
            x0, x1 = sorted([cx + dx * r_min, cx + dx * r_max])
            y0, y1 = cy - 0.04, cy + 0.04
        else:
            x0, x1 = cx - 0.04, cx + 0.04
            y0, y1 = sorted([cy + dy * r_min, cy + dy * r_max])
        hits = segment_intersects_rect(segs_layer, x0, y0, x1, y1)
        # Group hit segment midpoints along ray at 0.18 mm tolerance to count distinct concentric nozzle lines
        hit_segs = segs_layer[hits]
        radii = []
        for s in hit_segs:
            mx = 0.5 * (s[0] + s[2]) if dy != 0.0 else (cx + dx * abs(0.5 * (s[0] + s[2]) - cx))
            # Project intersection radius onto ray
            if dx != 0.0:
                t = (cy - s[1]) / (s[3] - s[1]) if abs(s[3] - s[1]) > 1e-6 else 0.5
                t = min(1.0, max(0.0, t))
                rx = abs((s[0] + t * (s[2] - s[0])) - cx)
                if r_min <= rx <= r_max:
                    radii.append(rx)
            else:
                t = (cx - s[0]) / (s[2] - s[0]) if abs(s[2] - s[0]) > 1e-6 else 0.5
                t = min(1.0, max(0.0, t))
                ry = abs((s[1] + t * (s[3] - s[1])) - cy)
                if r_min <= ry <= r_max:
                    radii.append(ry)
        radii.sort()
        distinct = []
        for rv in radii:
            if not distinct or abs(rv - distinct[-1]) > 0.18:
                distinct.append(round(rv, 2))
        counts[dir_name] = {"concentric_paths": len(distinct), "path_radii_mm": distinct}
    return counts


def verify_faceplate_cutouts_thin_features_and_boss_walls(P: dict, segs: np.ndarray, tx: float = 135.0, ty: float = 135.0) -> dict:
    """Programmatically verify on saved faceplate G-code that all 6 display windows, mouth glass/header pockets,
    M3 bores, and USB-C port remain 100% open while 1.60 mm blind floors, 1.10 mm mouth Ledge 1, 2.19 mm Ledge 2,
    and boss perimeters receive actual verified extrusions."""
    zz = segs[:, 4]

    # 1. Open window throats across ALL Z layers (shrunk by 0.40 mm from throat perimeter to allow outer wall centerline at +0.21 mm inside edge? Wait: outer wall centerline is INSIDE solid plastic, i.e. OUTSIDE the cutout hole! Even 0.05 mm inside the cutout hole must have ZERO segments!)
    margin = 0.12
    window_defs = [
        ("ch0_large", tx + P["lg_offset_x"], ty + P["lg_row_y"], 30.80, 16.10),
        ("ch5_large", tx - P["lg_offset_x"], ty + P["lg_row_y"], 30.80, 16.10),
        ("ch1_small", tx + P["sm_offset_x"], ty + P["sm_row_y"], 23.10, 12.20),
        ("ch6_small", tx - P["sm_offset_x"], ty + P["sm_row_y"], 23.10, 12.20),
        ("ch4_mouth", tx + P["mn_offset_x"], ty + P["mn_row_y"], P["mn_win_w"], P["mn_win_h"]),
        ("ch2_mouth", tx - P["mn_offset_x"], ty + P["mn_row_y"], P["mn_win_w"], P["mn_win_h"]),
    ]
    open_windows = {}
    for wname, wx, wy, ww, wh in window_defs:
        hits = int(np.sum(segment_intersects_rect(segs, wx - ww / 2 + margin, wy - wh / 2 + margin, wx + ww / 2 - margin, wy + wh / 2 - margin)))
        assert hits == 0, f"Saved faceplate G-code obstructed window {wname}: {hits} segments!"
        open_windows[wname] = {"obstructing_segments_all_layers": hits}

    # 2. Mouth pockets open above Z >= 1.60 mm AND Ledge 1 (1.10 mm) / Ledge 2 (2.19 mm) extruded up to Z = 4.20 mm
    segs_above_skin = segs[zz >= 1.55]
    segs_z420 = segs[np.abs(zz - 4.20) < 0.05]
    mouth_checks = {}
    for mtag, mbx in [("ch4_mouth_plus_x", tx + P["mn_offset_x"]), ("ch2_mouth_minus_x", tx - P["mn_offset_x"])]:
        mby = ty + P["mn_row_y"]
        y_lo = mby + P["mn_bay_y_bot"] + 0.55
        y_hi = mby + P["mn_bay_y_top"] - 0.55
        # Header solder trench [-20.10..-15.04] open at Z >= 1.60
        tr_hits = int(np.sum(segment_intersects_rect(segs_above_skin, mbx + P["mn_bay_x_left"] + 0.45, y_lo, mbx + P["mn_ledge1_x0"] - 0.15, y_hi)))
        # Glass + front FPC pocket [-13.94..+18.71] open at Z >= 1.60
        gp_hits = int(np.sum(segment_intersects_rect(segs_above_skin, mbx + P["mn_ledge1_x1"] + 0.15, y_lo, mbx + P["mn_ledge2_x0"] - 0.15, y_hi)))
        assert tr_hits == 0 and gp_hits == 0, f"Mouth {mtag} trench/pocket obstructed: trench={tr_hits}, pocket={gp_hits}"
        # Ledge 1 (1.10 mm wide [-15.04..-13.94]) & Ledge 2 (2.19 mm wide [+18.71..+20.90]) at Z = 4.20 mm
        l1_hits = segment_intersects_rect(segs_z420, mbx + P["mn_ledge1_x0"] - 0.05, mby + P["mn_bay_y_bot"], mbx + P["mn_ledge1_x1"] + 0.05, mby + P["mn_bay_y_top"])
        l2_hits = segment_intersects_rect(segs_z420, mbx + P["mn_ledge2_x0"] - 0.05, mby + P["mn_bay_y_bot"], mbx + P["mn_bay_x_right"] + 0.05, mby + P["mn_bay_y_top"])
        l1_cnt, l1_e = int(np.sum(l1_hits)), float(np.sum(segs_z420[l1_hits, 5]))
        l2_cnt, l2_e = int(np.sum(l2_hits)), float(np.sum(segs_z420[l2_hits, 5]))
        assert l1_cnt >= 2 and l1_e > 0.05, f"Mouth {mtag} 1.10 mm Ledge 1 under-extruded at Z=4.20: segs={l1_cnt}, E={l1_e}"
        assert l2_cnt >= 4 and l2_e > 0.10, f"Mouth {mtag} 2.19 mm Ledge 2 under-extruded at Z=4.20: segs={l2_cnt}, E={l2_e}"
        mouth_checks[mtag] = {
            "header_trench_obstructing_segments_z_ge_1p6": tr_hits,
            "glass_fpc_pocket_obstructing_segments_z_ge_1p6": gp_hits,
            "ledge1_1p10mm_z4p20_segments": l1_cnt,
            "ledge1_1p10mm_z4p20_extruded_e_mm": round(l1_e, 4),
            "ledge2_2p19mm_z4p20_segments": l2_cnt,
            "ledge2_2p19mm_z4p20_extruded_e_mm": round(l2_e, 4),
        }

    # 3. USB-C U-port open above Z >= 5.80 mm (aperture Y in [xiao_cy - 5.4, xiao_cy + 5.4], X at -plate_w/2 .. -plate_w/2 + rim_w)
    segs_usb = segs[zz >= 5.75]
    wx_left = tx - P["plate_w"] / 2
    usb_hits = int(
        np.sum(
            segment_intersects_rect(
                segs_usb,
                wx_left - 0.20,
                ty + P["xiao_cy"] - 5.10,
                wx_left + P["rim_w"] + 0.20,
                ty + P["xiao_cy"] + 5.10,
            )
        )
    )
    assert usb_hits == 0, f"USB-C perimeter U-port obstructed above Z=5.80 mm: {usb_hits} segments!"

    # 4. All 17 functional M3 bosses: sealed blind floor at Z = 0.20..1.60 mm AND open Ø 2.82 mm bore above Z >= 1.80 mm
    lg_mid = (P["lg_bay_y_top"] + P["lg_bay_y_bot"]) / 2
    sm_mid = (P["sm_bay_y_top"] + P["sm_bay_y_bot"]) / 2
    boss_centers: list[tuple[str, float, float, float]] = []
    for tag, bx in [("ch0", P["lg_offset_x"]), ("ch5", -P["lg_offset_x"])]:
        boss_centers.append((f"{tag}_minus_x", tx + bx - P["lg_boss_dx"], ty + P["lg_row_y"] + lg_mid + P["lg_boss_stag_y"], P["oled_boss_z"]))
        boss_centers.append((f"{tag}_plus_x", tx + bx + P["lg_boss_dx"], ty + P["lg_row_y"] + lg_mid - P["lg_boss_stag_y"], P["oled_boss_z"]))
    for tag, bx in [("ch1", P["sm_offset_x"]), ("ch6", -P["sm_offset_x"])]:
        boss_centers.append((f"{tag}_minus_x", tx + bx - P["sm_boss_dx"], ty + P["sm_row_y"] + sm_mid + P["sm_boss_stag_y"], P["oled_boss_z"]))
        boss_centers.append((f"{tag}_plus_x", tx + bx + P["sm_boss_dx"], ty + P["sm_row_y"] + sm_mid - P["sm_boss_stag_y"], P["oled_boss_z"]))
    for tag, bx in [("ch4", P["mn_offset_x"]), ("ch2", -P["mn_offset_x"])]:
        sx, sy = bx + P["mn_sym_x"], P["mn_row_y"] + P["mn_sym_y"]
        boss_centers.append((f"{tag}_bossA", tx + sx - P["mn_clamp_dx"], ty + sy + P["mn_boss_dy"], P["oled_boss_z"]))
        boss_centers.append((f"{tag}_bossB", tx + sx + P["mn_clamp_dx"], ty + sy - P["mn_boss_dy"], P["oled_boss_z"]))
    for sx in (-1, 1):
        for sy in (-1, 1):
            boss_centers.append(
                (f"mux_{sx}_{sy}", tx + P["mux_cx"] + sx * P["mux_hole_dx"], ty + P["mux_cy"] + sy * P["mux_hole_dy"], P["mux_boss_z"])
            )
    boss_centers.append(("xiao_clamp", tx + P["xiao_boss_x"], ty + P["xiao_boss_y"], P["xiao_seat_z"] + P["xiao_pcb_t"]))

    segs_blind = segs[zz <= 1.65]
    segs_bore = segs[zz >= 1.75]
    for bname, bcx, bcy, btop in boss_centers:
        floor_hits = int(np.sum(segment_intersects_rect(segs_blind, bcx - 1.10, bcy - 1.10, bcx + 1.10, bcy + 1.10)))
        bore_hits = int(np.sum(segment_intersects_rect(segs_bore[segs_bore[:, 4] <= btop + 0.05], bcx - 0.85, bcy - 0.85, bcx + 0.85, bcy + 0.85)))
        assert floor_hits >= 6, f"Boss {bname} missing solid 1.60 mm blind floor extrusions ({floor_hits} segs)!"
        assert bore_hits == 0, f"Boss {bname} Ø 2.82 mm bore obstructed ({bore_hits} segs)!"

    # 5. Measure actual concentric wall paths on OLED boss (Z = 5.80 mm below chamfer) vs Mux standoff post (Z = 5.40 mm below chamfer)
    oled_sample_cx = tx + P["mn_offset_x"] + P["mn_sym_x"] - P["mn_clamp_dx"]
    oled_sample_cy = ty + P["mn_row_y"] + P["mn_sym_y"] + P["mn_boss_dy"]
    mux_sample_cx = tx + P["mux_cx"] + P["mux_hole_dx"]
    mux_sample_cy = ty + P["mux_cy"] + P["mux_hole_dy"]

    oled_wall_rays = count_radial_ray_crossings(segs[np.abs(zz - 5.80) < 0.05], oled_sample_cx, oled_sample_cy, 1.35, 3.80)
    mux_wall_rays = count_radial_ray_crossings(segs[np.abs(zz - 5.40) < 0.05], mux_sample_cx, mux_sample_cy, 1.35, 3.10)

    return {
        "all_6_display_window_throats_open": open_windows,
        "mouth_pockets_and_bare_fr4_ledges": mouth_checks,
        "usbc_u_port_obstructing_segments_z_ge_5p80": usb_hits,
        "functional_m3_bosses_blind_floor_and_open_bore_verified": len(boss_centers),
        "actual_boss_wall_extrusion_analysis": {
            "slicer_wall_loops_setting": 4,
            "geometry_limit_note": "4 wall loops is an upper process setting, not a geometry-independent thickness guarantee; narrow annular walls fit fewer concentric loops than 4 inner + 4 outer walls.",
            "oled_clamp_boss_z5p80_below_chamfer": {
                "nominal_outer_diameter_at_z5p80_mm": 7.18,
                "pilot_bore_diameter_mm": 2.82,
                "geometric_radial_wall_mm": 2.18,
                "geometric_radial_wall_at_z6p60_chamfer_top_mm": 1.90,
                "measured_ray_crossings": oled_wall_rays,
            },
            "mux_standoff_post_z5p40_below_chamfer": {
                "nominal_outer_diameter_at_z5p40_mm": 5.61,
                "pilot_bore_diameter_mm": 2.82,
                "geometric_radial_wall_mm": 1.40,
                "geometric_radial_wall_at_z6p00_chamfer_top_mm": 1.10,
                "measured_ray_crossings": mux_wall_rays,
            },
        },
    }


def verify_hardware_plate_thin_features(placements: list[tuple[str, str, float, float]], segs: np.ndarray) -> dict:
    """Verify on saved hardware-plate G-code that every CMN1 0.92x7.70 mm foot (Z=5.40), CLG1/CSM1 jaws (Z=5.40),
    S04 0.40 mm shim blade (Z=0.40), and S08 0.80 mm shim blade (Z=0.80) receives extrusion and shim slots stay open."""
    zz = segs[:, 4]
    segs_z040 = segs[np.abs(zz - 0.40) < 0.05]
    segs_z080 = segs[np.abs(zz - 0.80) < 0.05]
    segs_z540 = segs[np.abs(zz - 5.40) < 0.05]

    cmn_foot_segs = []
    s04_blade_segs = []
    s08_blade_segs = []

    for pid, _, tx, ty in placements:
        if pid == "clamp_mouth_oled":
            # CMN1 contact foot is centered at local (0.00, +9.00), size 0.92 x 7.70 mm, top at Z = 5.40 mm
            hits = segment_intersects_rect(segs_z540, tx - 0.55, ty + 9.00 - 3.95, tx + 0.55, ty + 9.00 + 3.95)
            cnt = int(np.sum(hits))
            assert cnt >= 2, f"CMN1 at ({tx},{ty}) missing Z=5.40 mm contact foot extrusion ({cnt} segs)!"
            cmn_foot_segs.append(cnt)
        elif pid == "shim_0p4":
            # S04 blade at Z=0.40 mm (prong y = +2.6, x in [-2.5..+3.5]) and open M3 fork slot (y in [-0.9..+0.9], x in [-4.2..-0.2])
            hits = segment_intersects_rect(segs_z040, tx - 2.5, ty + 1.9, tx + 3.5, ty + 3.4)
            slot_hits = segment_intersects_rect(segs_z040, tx - 4.2, ty - 0.9, tx - 0.4, ty + 0.9)
            cnt, scnt = int(np.sum(hits)), int(np.sum(slot_hits))
            assert cnt >= 4 and scnt == 0, f"S04 at ({tx},{ty}) blade={cnt}, slot_obstruction={scnt}"
            s04_blade_segs.append(cnt)
        elif pid == "shim_0p8":
            hits = segment_intersects_rect(segs_z080, tx - 2.5, ty + 1.9, tx + 3.5, ty + 3.4)
            slot_hits = segment_intersects_rect(segs_z080, tx - 4.2, ty - 0.9, tx - 0.4, ty + 0.9)
            cnt, scnt = int(np.sum(hits)), int(np.sum(slot_hits))
            assert cnt >= 4 and scnt == 0, f"S08 at ({tx},{ty}) blade={cnt}, slot_obstruction={scnt}"
            s08_blade_segs.append(cnt)

    return {
        "cmn1_0p92x7p70_foot_z5p40_instances_checked": len(cmn_foot_segs),
        "cmn1_foot_min_segments_at_z5p40": min(cmn_foot_segs),
        "s04_0p40mm_blade_z0p40_instances_checked": len(s04_blade_segs),
        "s04_blade_min_segments_at_z0p40": min(s04_blade_segs),
        "s08_0p80mm_blade_z0p80_instances_checked": len(s08_blade_segs),
        "s08_blade_min_segments_at_z0p80": min(s08_blade_segs),
        "all_forked_shim_m3_slots_open": True,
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


def draw_gcode_layer_panel(
    base_img: Image.Image,
    draw: ImageDraw.ImageDraw,
    panel_rect: tuple[int, int, int, int],
    title: str,
    subtitle: str,
    segs: np.ndarray,
    type_names: list[str],
    z_values: list[float],
    world_bbox: tuple[float, float, float, float],
    cad_overlays: list[dict] | None = None,
    line_w: int = 1,
) -> None:
    x0, y0, x1, y1 = panel_rect
    font_t = load_ttf(14, bold=True)
    font_s = load_ttf(11, bold=False)
    font_lbl = load_ttf(11, bold=True)

    draw.rounded_rectangle(panel_rect, radius=8, fill="#ffffff", outline="#cbd5e1", width=2)
    draw.text((x0 + 12, y0 + 8), title, fill="#0f172a", font=font_t)
    draw.text((x0 + 12, y0 + 28), subtitle, fill="#475569", font=font_s)

    wx0, wy0, wx1, wy1 = world_bbox
    span_x = max(wx1 - wx0, 1.0)
    span_y = max(wy1 - wy0, 1.0)
    pad_l, pad_r, pad_t, pad_b = 14, 14, 48, 12
    avail_w = (x1 - x0) - pad_l - pad_r
    avail_h = (y1 - y0) - pad_t - pad_b
    scale = min(avail_w / span_x, avail_h / span_y)

    vp_w = max(4, int(round(span_x * scale)))
    vp_h = max(4, int(round(span_y * scale)))
    ox_i = x0 + pad_l + (avail_w - vp_w) // 2
    oy_i = y0 + pad_t + (avail_h - vp_h) // 2

    # Render onto a dedicated sub-canvas so zoomed segments & overlays clip cleanly to the viewport!
    sub_im = Image.new("RGB", (vp_w, vp_h), "#f8fafc")
    sdraw = ImageDraw.Draw(sub_im)

    def to_sub_px(wx: float, wy: float) -> tuple[float, float]:
        return (wx - wx0) * scale, (wy1 - wy) * scale

    zz = segs[:, 4]
    z_mask = np.zeros(len(segs), dtype=bool)
    for zv in z_values:
        z_mask |= np.abs(zz - zv) < 0.045
    lsegs = segs[z_mask]
    in_view = segment_intersects_rect(lsegs, wx0, wy0, wx1, wy1)
    vsegs = lsegs[in_view]

    order_priority = {"Outer wall": 3, "Gap infill": 2, "Inner wall": 1}
    if len(vsegs) > 0:
        pri = np.array([order_priority.get(type_names[int(t)], 0) for t in vsegs[:, 6]])
        for p_val in (0, 1, 2, 3):
            sub = vsegs[pri == p_val]
            for ax, ay, bx, by_pt, _, _, tidx in sub:
                col = feature_color(type_names[int(tidx)])
                p0 = to_sub_px(float(ax), float(ay))
                p1 = to_sub_px(float(bx), float(by_pt))
                sdraw.line((p0[0], p0[1], p1[0], p1[1]), fill=col, width=line_w)

    if cad_overlays:
        for ov in cad_overlays:
            kind = ov["kind"]
            col = ov.get("color", "#0f172a")
            if kind == "rect":
                rx0, ry0, rx1, ry1 = ov["rect"]
                p_tl = to_sub_px(rx0, ry1)
                p_br = to_sub_px(rx1, ry0)
                sdraw.rectangle((p_tl[0], p_tl[1], p_br[0], p_br[1]), outline=col, width=ov.get("width", 2))
            elif kind == "circle":
                ccx, ccy, cr = ov["cx"], ov["cy"], ov["r"]
                p_tl = to_sub_px(ccx - cr, ccy + cr)
                p_br = to_sub_px(ccx + cr, ccy - cr)
                sdraw.ellipse((p_tl[0], p_tl[1], p_br[0], p_br[1]), outline=col, width=ov.get("width", 2))
            elif kind == "text":
                pt = to_sub_px(ov["x"], ov["y"])
                tb = sdraw.textbbox((0, 0), ov["text"], font=font_lbl)
                tw, th = tb[2] - tb[0], tb[3] - tb[1]
                tx_c = min(max(4.0, pt[0]), max(4.0, vp_w - tw - 8.0))
                ty_c = min(max(4.0, pt[1]), max(4.0, vp_h - th - 6.0))
                sdraw.rounded_rectangle(
                    (tx_c - 4, ty_c - 2, tx_c + tw + 4, ty_c + th + 2),
                    radius=3,
                    fill="#ffffff",
                    outline=col,
                    width=1,
                )
                sdraw.text((tx_c, ty_c), ov["text"], fill=col, font=font_lbl)

    sdraw.rectangle((0, 0, vp_w - 1, vp_h - 1), outline="#e2e8f0", width=1)
    base_img.paste(sub_im, (ox_i, oy_i))


def draw_legend_bar(draw: ImageDraw.ImageDraw, W: int, y_top: int) -> None:
    font_leg = load_ttf(12, bold=True)
    items = [
        ("Outer wall", FEATURE_COLORS["Outer wall"]),
        ("Inner wall", FEATURE_COLORS["Inner wall"]),
        ("Bottom skin", FEATURE_COLORS["Bottom surface"]),
        ("Top skin", FEATURE_COLORS["Top surface"]),
        ("Gap infill", FEATURE_COLORS["Gap infill"]),
        ("Solid/Sparse infill", FEATURE_COLORS["Internal solid infill"]),
        ("Bridge", FEATURE_COLORS["Bridge"]),
    ]
    cx = 28
    draw.text((cx, y_top), "G-code ;TYPE: centerline legend:", fill="#0f172a", font=font_leg)
    cx += 210
    for label, col in items:
        draw.line((cx, y_top + 7, cx + 22, y_top + 7), fill=col, width=4)
        draw.text((cx + 28, y_top), label, fill="#1e293b", font=font_leg)
        cx += 28 + len(label) * 7 + 22


def render_multilayer_gcode_sheets(
    P: dict,
    fp_segs: np.ndarray,
    fp_tnames: list[str],
    fp_metrics: dict,
    hw_segs: np.ndarray,
    hw_tnames: list[str],
    hw_metrics: dict,
    hw_placements: list[tuple[str, str, float, float]],
) -> dict[str, dict]:
    """Render 3 multi-layer & closeup G-code nozzle centerline preview sheets directly from saved .gcode.3mf files."""
    font_h1 = load_ttf(21, bold=True)
    font_sub = load_ttf(13, bold=False)
    rendered: dict[str, dict] = {}

    tx, ty = 135.0, 135.0
    fp_box = (tx - 90.0, ty - 106.0, tx + 90.0, ty + 106.0)

    # 1. verification/u1-layer-preview-faceplate.png (6 key Z layers of X6F R1)
    W1, H1 = 1680, 1560
    im1 = Image.new("RGB", (W1, H1), "#f1f5f9")
    d1 = ImageDraw.Draw(im1)
    d1.rectangle((0, 0, W1, 72), fill="#0f172a")
    d1.text(
        (26, 12),
        "Snapmaker U1 Saved G-Code Layer Preview — Faceplate X6F R1 (Generic PLA @U1 0.4 nozzle, Textured PEI 65 C)",
        fill="#f8fafc",
        font=font_h1,
    )
    d1.text(
        (26, 43),
        f"Parsed from saved print/u1-sliced/xiao-six-screen-faceplate-u1-generic-pla.gcode.3mf ({fp_metrics['layers']} layers, {fp_metrics['filament_g']} g PLA, {fp_metrics['estimated_time']}, 0 supports, 0 brim; Not printed).",
        fill="#cbd5e1",
        font=font_sub,
    )
    draw_legend_bar(d1, W1, 80)

    fp_panels = [
        (
            "Layer 1 (Z = 0.20 mm) — Exterior Bed Skin & 6 Beveled Windows",
            "Unbroken Z=0 front skin (zero front text), 6 open window bevels & solid blind floor.",
            [0.20],
            [],
        ),
        (
            "Layer 8 (Z = 1.60 mm) — Pocket Entry & Sealed 1.60 mm Blind Floors",
            "All 17+4 M3 boss blind floors stay sealed solid while 2.80 mm display pockets open.",
            [1.60],
            [],
        ),
        (
            "Layer 12 (Z = 2.40 mm) — Open Ø 2.82 Bores & Raised Floor Labels",
            "M3 pilot bores open above Z=1.60 mm; CH6 CH1 at (0,+40) isolated from bosses.",
            [2.40],
            [
                {"kind": "rect", "rect": (tx - 9.0, ty + 37.5, tx + 9.0, ty + 42.5), "color": "#15803d", "width": 2},
                {"kind": "text", "x": tx + 11.0, "y": ty + 41.0, "text": "CH6 CH1 @ (0,+40)", "color": "#15803d"},
            ],
        ),
        (
            "Layer 21 (Z = 4.20 mm) — Eye Corner Pads & Mouth Bare-FR4 Ledges",
            "Eye corner seats + 1.10 / 2.19 mm mouth ledges extrude; glass/header pockets open.",
            [4.20],
            [],
        ),
        (
            "Layers 30 & 33 (Z = 6.00 / 6.60 mm) — Boss Tops & USB-C U-Port",
            "Flat boss tops (Mux Z=6.00, XIAO Z=6.20, OLED Z=6.60) & open -X USB-C U-channel.",
            [6.00, 6.60],
            [{"kind": "text", "x": tx - 84.0, "y": ty - 56.0, "text": "Open USB-C U-port", "color": "#c2410c"}],
        ),
        (
            "Layer 80 (Z = 16.00 mm) — Top Open-Back Rim & Qwiic Exit Notches",
            "2.80 mm perimeter rim top skin plus open -X USB-C channel & 2 rear Qwiic notches.",
            [16.00],
            [],
        ),
    ]
    for idx, (pt, ps, zs, ovs) in enumerate(fp_panels):
        c, r = idx % 3, idx // 3
        px0 = 22 + c * 548
        py0 = 108 + r * 716
        draw_gcode_layer_panel(im1, d1, (px0, py0, px0 + 534, py0 + 700), pt, ps, fp_segs, fp_tnames, zs, fp_box, ovs, line_w=1)

    out1 = VERIFY_DIR / "u1-layer-preview-faceplate.png"
    im1.save(out1, optimize=True)
    rendered[out1.name] = {"file": f"verification/{out1.name}", "sha256": sha256_file(out1), "dimensions_px": [W1, H1]}
    print(f"  [RENDER PASS] Wrote {out1.relative_to(REPO_ROOT)}")

    # 2. verification/u1-layer-preview-closeup-mouth-and-labels.png (4 high-zoom analytical panels)
    W2, H2 = 1680, 1220
    im2 = Image.new("RGB", (W2, H2), "#f1f5f9")
    d2 = ImageDraw.Draw(im2)
    d2.rectangle((0, 0, W2, 72), fill="#0f172a")
    d2.text(
        (26, 12),
        "Snapmaker U1 Saved G-Code Closeups — 0.91\" Mouth Ledges, CMN1 Foot, CH6 CH1 & Boss Wall Loops",
        fill="#f8fafc",
        font=font_h1,
    )
    d2.text(
        (26, 43),
        "Actual nozzle centerlines from saved U1 .gcode.3mf files with CAD keepout reference boxes (proves open pockets, thin-ledge extrusion & unmerged labels; Not printed).",
        fill="#cbd5e1",
        font=font_sub,
    )
    draw_legend_bar(d2, W2, 80)

    # Panel A: CH4 Mouth Bay @ Z = 4.20 mm (with nominal CAD PCB, glass, header, FPC & CMN1 foot overlays)
    mbx = tx + P["mn_offset_x"]
    mby = ty + P["mn_row_y"]
    pcx = mbx - P["mn_act_off_x"]
    pcy = mby - P["mn_act_off_y"]
    mouth_ovs = [
        # Nominal 38x12 PCB outline (blue)
        {"kind": "rect", "rect": (pcx - 19.0, pcy - 6.0, pcx + 19.0, pcy + 6.0), "color": "#1d4ed8", "width": 2},
        # Vendor max glass keepout 30.40 x 11.70 (magenta)
        {"kind": "rect", "rect": (pcx + 1.0 - 15.20, pcy - 0.08 - 5.85, pcx + 1.0 + 15.20, pcy - 0.08 + 5.85), "color": "#be185d", "width": 2},
        # Photo-estimated front FPC fold right edge (+17.45 from pcx)
        {"kind": "rect", "rect": (pcx + 16.0, pcy - 4.6, pcx + 17.45, pcy + 4.6), "color": "#b45309", "width": 2},
        # 4-pin header shroud keepout
        {"kind": "rect", "rect": (pcx - 19.0 + 1.5 - 1.27, pcy - 5.10, pcx - 19.0 + 1.5 + 1.27, pcy + 5.10), "color": "#0f172a", "width": 2},
        {"kind": "text", "x": mbx - 19.8, "y": mby + 9.8, "text": "Open Header Trench", "color": "#0f172a"},
        {"kind": "text", "x": mbx - 15.8, "y": mby - 9.0, "text": "Ledge 1 (1.10 mm)", "color": "#c2410c"},
        {"kind": "text", "x": mbx - 4.5, "y": mby + 9.8, "text": "Open 30x11.5 Glass + FPC Pocket (pink/amber = CAD keepouts)", "color": "#be185d"},
        {"kind": "text", "x": mbx + 13.5, "y": mby - 9.0, "text": "Ledge 2 (2.19 mm)", "color": "#c2410c"},
    ]
    draw_gcode_layer_panel(
        im2,
        d2,
        (22, 108, 828, 650),
        "A. CH4 0.91\" Mouth Bay @ Z = 4.20 mm (Layer 21 — Ledges & Keepouts)",
        "1.10 mm Ledge 1 & 2.19 mm Ledge 2 extrude cleanly outside header (black), glass (pink) & FPC (amber).",
        fp_segs,
        fp_tnames,
        [4.20],
        (mbx - 23.5, mby - 14.5, mbx + 24.5, mby + 13.5),
        mouth_ovs,
        line_w=2,
    )

    # Panel B: CMN1 Mouth Clamp on Hardware Plate @ Z = 4.00, 4.60, 5.40 mm (instance at 178.0, 115.0)
    cmx, cmy = 178.0, 115.0
    cmn_ovs = [
        {"kind": "rect", "rect": (cmx - 0.46, cmy + 9.0 - 3.85, cmx + 0.46, cmy + 9.0 + 3.85), "color": "#1d4ed8", "width": 2},
        {"kind": "text", "x": cmx - 6.8, "y": cmy + 13.5, "text": "0.92x7.70 mm Foot @ Z=5.40", "color": "#1d4ed8"},
        {"kind": "text", "x": cmx + 1.2, "y": cmy - 4.2, "text": "M3 Y-Slot (+/-1.2 mm)", "color": "#0f172a"},
    ]
    draw_gcode_layer_panel(
        im2,
        d2,
        (852, 108, 1658, 650),
        "B. CMN1 Mouth Clamp @ Z = 4.00 / 4.60 / 5.40 mm (Saved Hardware Plate)",
        "Shows slotted ear (Z=4.0), raised CMN1 spine code (Z=4.6), and narrow 0.92x7.70 mm stepped foot (Z=5.4).",
        hw_segs,
        hw_tnames,
        [4.00, 4.60, 5.40],
        (cmx - 8.0, cmy - 6.0, cmx + 10.0, cmy + 15.5),
        cmn_ovs,
        line_w=2,
    )

    # Panel C: Relocated CH6 CH1 @ (0, +40) vs Small-Bay Bosses & Central Tie Arch @ Z = 2.40 mm
    ch_ovs = [
        {"kind": "rect", "rect": (tx - 7.73 - 1.0, ty + 40.0 - 1.6 - 1.0, tx + 7.73 + 1.0, ty + 40.0 + 1.6 + 1.0), "color": "#15803d", "width": 2},
        {"kind": "text", "x": tx - 9.5, "y": ty + 35.8, "text": ">=1.0 mm clear moat around CH6 CH1", "color": "#15803d"},
        {"kind": "text", "x": tx + 4.5, "y": ty + 23.2, "text": "CH1 -X Boss (9.3, 28.4) — previously merged at Y=26!", "color": "#c2410c"},
    ]
    draw_gcode_layer_panel(
        im2,
        d2,
        (22, 666, 828, 1204),
        "C. Relocated CH6 CH1 Floor Label @ (0, +40 mm) — Layer 12 (Z = 2.40 mm)",
        "Moved +14 mm into open floor clearing; >5.9 mm clear of CH1 boss flare (9.3, 28.4) & >3.5 mm below tie arch.",
        fp_segs,
        fp_tnames,
        [2.40],
        (tx - 22.0, ty + 15.0, tx + 22.0, ty + 53.0),
        ch_ovs,
        line_w=2,
    )

    # Panel D: Actual Boss Concentric Wall Loops — OLED Boss (Ø7.0 top, Z=5.80) vs Mux Post (Ø5.4 top, Z=5.40)
    # Show side-by-side inset boxes: left half OLED boss, right half Mux post? Even simpler: Mux upper-right post + CH4 Boss B!
    # Wait: CH4 Boss B is at (28.5 + 2.37 + 16.86, -15.0 - 0.78 - 11.20) = (+47.73, -26.98), and Mux +X/+Y post is at (+15.24, -67.20 + 24.765) = (+15.24, -42.435)!
    # Both sit inside X in [+10..+54], Y in [-48..-21], or let's zoom tight onto Mux post (+15.24, -42.435) at Z=5.40 AND show CH4 Boss A (+14.01, -4.58) if close, or zoom Mux post (+15.24, -42.435) + tie arch?
    # Even better: draw TWO side-by-side high-zoom sub-panels inside Panel D so BOTH bosses are magnified to ~25 px/mm!
    d2.rounded_rectangle((852, 666, 1658, 1204), radius=8, fill="#ffffff", outline="#cbd5e1", width=2)
    d2.text((866, 674), "D. Actual Boss Nozzle Wall Loops Around Ø 2.82 mm Pilot Bores", fill="#0f172a", font=load_ttf(15, bold=True))
    d2.text(
        (866, 694),
        "4-wall setting is capped by actual radial geometry: OLED boss (2.18 mm wall) fits 5 rings; Mux post (1.40 mm wall) fits 3 rings.",
        fill="#475569",
        font=load_ttf(12, bold=False),
    )
    obx = tx + P["mn_offset_x"] + P["mn_sym_x"] - P["mn_clamp_dx"]
    oby = ty + P["mn_row_y"] + P["mn_sym_y"] + P["mn_boss_dy"]
    draw_gcode_layer_panel(
        im2,
        d2,
        (866, 722, 1248, 1188),
        "OLED Boss @ Z = 5.80 mm",
        "OD 7.18 / ID 2.82 (2.18 mm wall -> 5 rings)",
        fp_segs,
        fp_tnames,
        [5.80],
        (obx - 4.8, oby - 4.8, obx + 4.8, oby + 4.8),
        [{"kind": "circle", "cx": obx, "cy": oby, "r": 1.41, "color": "#0f172a", "width": 2}],
        line_w=3,
    )
    mbx_p = tx + P["mux_cx"] + P["mux_hole_dx"]
    mby_p = ty + P["mux_cy"] + P["mux_hole_dy"]
    draw_gcode_layer_panel(
        im2,
        d2,
        (1262, 722, 1644, 1188),
        "Mux Post @ Z = 5.40 mm",
        "OD 5.61 / ID 2.82 (1.40 mm wall -> 3 rings)",
        fp_segs,
        fp_tnames,
        [5.40],
        (mbx_p - 4.8, mby_p - 4.8, mbx_p + 4.8, mby_p + 4.8),
        [{"kind": "circle", "cx": mbx_p, "cy": mby_p, "r": 1.41, "color": "#0f172a", "width": 2}],
        line_w=3,
    )

    out2 = VERIFY_DIR / "u1-layer-preview-closeup-mouth-and-labels.png"
    im2.save(out2, optimize=True)
    rendered[out2.name] = {"file": f"verification/{out2.name}", "sha256": sha256_file(out2), "dimensions_px": [W2, H2]}
    print(f"  [RENDER PASS] Wrote {out2.relative_to(REPO_ROOT)}")

    # 3. verification/u1-layer-preview-hardware.png (Saved 40-piece hardware plate layout & thin features)
    W3, H3 = 1680, 1220
    im3 = Image.new("RGB", (W3, H3), "#f1f5f9")
    d3 = ImageDraw.Draw(im3)
    d3.rectangle((0, 0, W3, 72), fill="#0f172a")
    d3.text(
        (26, 12),
        "Snapmaker U1 Saved G-Code Layer Preview — 40-Piece Hardware Plate (Generic PLA @U1 0.4 nozzle)",
        fill="#f8fafc",
        font=font_h1,
    )
    d3.text(
        (26, 43),
        f"Parsed from saved print/u1-sliced/six-screen-clamps-and-shims-u1-generic-pla.gcode.3mf ({hw_metrics['layers']} layers, {hw_metrics['filament_g']} g PLA, {hw_metrics['estimated_time']}, 40 pcs, 0 supports, 0 brim).",
        fill="#cbd5e1",
        font=font_sub,
    )
    draw_legend_bar(d3, W3, 80)

    draw_gcode_layer_panel(
        im3,
        d3,
        (22, 108, 828, 650),
        "A. Layer 1 (Z = 0.20 mm) — All 40 Hardware Parts on U1 Bed (>=4.8 mm gap)",
        "5x CLG1, 5x CSM1, 5x CMN1, 2x CXO1, 5x MW1, 12x S04, 6x S08 — flat on Z=0, open M3 slots, 0 brim.",
        hw_segs,
        hw_tnames,
        [0.20],
        (58.0, 54.0, 214.0, 220.0),
        [
            {"kind": "text", "x": 64.0, "y": 95.0, "text": "5x CLG1", "color": "#0f172a"},
            {"kind": "text", "x": 176.0, "y": 91.0, "text": "2x CXO1", "color": "#0f172a"},
            {"kind": "text", "x": 64.0, "y": 137.5, "text": "5x CSM1", "color": "#0f172a"},
            {"kind": "text", "x": 173.0, "y": 131.5, "text": "5x CMN1", "color": "#be185d"},
            {"kind": "text", "x": 124.0, "y": 164.5, "text": "5x MW1 (2.6 mm)", "color": "#0f766e"},
            {"kind": "text", "x": 64.0, "y": 217.5, "text": "12x S04 (0.4 mm) & 6x S08 (0.8 mm)", "color": "#b45309"},
        ],
        line_w=1,
    )

    draw_gcode_layer_panel(
        im3,
        d3,
        (852, 108, 1658, 650),
        "B. Thin Shim Blades & MW1 Flag — Layers 2, 4 & 7 (Z = 0.40 / 0.80 / 1.40 mm)",
        "Zoomed S04 (0.40 mm 2-layer blade), S08 (0.80 mm 4-layer blade), and MW1 (1.0 mm flag + 2.6 mm collar); slots open.",
        hw_segs,
        hw_tnames,
        [0.40, 0.80, 1.40],
        (164.0, 148.0, 208.0, 186.0),
        [
            {"kind": "text", "x": 166.0, "y": 163.5, "text": "MW1 collar + raised ID", "color": "#0f766e"},
            {"kind": "text", "x": 166.0, "y": 184.5, "text": "S04 (0.4 mm) & S08 (0.8 mm) forked blades", "color": "#b45309"},
        ],
        line_w=2,
    )

    draw_gcode_layer_panel(
        im3,
        d3,
        (22, 666, 828, 1204),
        "C. CXO1 Flat Bearing Clamp — Layers 13 & 19 (Z = 2.60 & 3.80 mm)",
        "Zoomed CXO1 showing raised non-mating CXO1 tail (Z=2.60) and flat Z=3.80 mm XIAO rear-FR4 bearing plateau.",
        hw_segs,
        hw_tnames,
        [2.60, 3.80],
        (168.0, 59.0, 206.0, 89.0),
        [{"kind": "text", "x": 170.0, "y": 87.5, "text": "Flat Z=3.80 boss+PCB face (left) · CXO1 stepped tail (right)", "color": "#15803d"}],
        line_w=2,
    )

    draw_gcode_layer_panel(
        im3,
        d3,
        (852, 666, 1658, 1204),
        "D. CLG1, CSM1 & CMN1 Stepped Jaws & Spine IDs — Z = 4.60 & 5.40 mm",
        "Zoomed top layers proving crisp CLG1/CSM1/CMN1 raised spine codes (Z=4.60) and solid PCB contact feet (Z=5.40).",
        hw_segs,
        hw_tnames,
        [4.60, 5.40],
        (140.0, 96.0, 204.0, 138.0),
        [
            {"kind": "text", "x": 143.0, "y": 136.5, "text": "CSM1 twin corner jaws + ID", "color": "#0284c7"},
            {"kind": "text", "x": 174.0, "y": 136.5, "text": "2x CMN1 narrow bare-FR4 feet + ID", "color": "#be185d"},
        ],
        line_w=2,
    )

    out3 = VERIFY_DIR / "u1-layer-preview-hardware.png"
    im3.save(out3, optimize=True)
    rendered[out3.name] = {"file": f"verification/{out3.name}", "sha256": sha256_file(out3), "dimensions_px": [W3, H3]}
    print(f"  [RENDER PASS] Wrote {out3.relative_to(REPO_ROOT)}")

    return rendered


def render_toolpath_preview_sheets() -> dict[str, dict]:
    """Render actual sliced G-code extrusion centerlines at raised label-only Z layers."""
    font_h1 = load_ttf(22, bold=True)
    font_title = load_ttf(15, bold=True)
    font_sub = load_ttf(13, bold=False)

    rendered_files: dict[str, dict] = {}
    for slicer_key, panels in TOOLPATH_PANELS.items():
        cols = 2
        rows = (len(panels) + cols - 1) // cols
        W, H = 1600, 96 + rows * 212
        img = Image.new("RGB", (W, H), "#f8fafc")
        draw = ImageDraw.Draw(img)

        draw.rectangle((0, 0, W, 68), fill="#0f172a")
        draw.text(
            (28, 13),
            f"{slicer_key} - Sliced G-Code Nozzle Centerlines at Label-Only Raised Z Layers (Generic PLA @U1)",
            fill="#f8fafc",
            font=font_h1,
        )
        draw.text(
            (28, 43),
            "Actual G-code extrusion centerlines parsed from Generic PLA @U1 0.4 nozzle (0.20 mm layers, 4 walls, moat-isolated; Not printed).",
            fill="#cbd5e1",
            font=font_sub,
        )

        for idx, p in enumerate(panels):
            col = idx % cols
            row = idx // cols
            x0 = 26 + col * 782
            y0 = 84 + row * 206
            x1 = x0 + 762
            y1 = y0 + 192
            draw.rounded_rectangle((x0, y0, x1, y1), radius=8, fill="#ffffff", outline="#cbd5e1", width=2)
            draw.text((x0 + 14, y0 + 10), p["title"], fill="#0f172a", font=font_title)
            draw.text((x0 + 14, y0 + 31), p["subtitle"], fill="#475569", font=font_sub)

            paths = p["paths"]
            if p["rot_z_deg"] == 90:
                lines = np.column_stack([paths[:, 1], -paths[:, 0], paths[:, 3], -paths[:, 2]])
            else:
                lines = paths[:, :4].copy()

            pts = lines.reshape(-1, 2)
            xmin, ymin = pts.min(axis=0)
            xmax, ymax = pts.max(axis=0)
            span_x = max(xmax - xmin, 0.5)
            span_y = max(ymax - ymin, 0.5)
            box_w, box_h = 724.0, 118.0
            scale = min(box_w / span_x, box_h / span_y)
            ox = x0 + 19.0 + 0.5 * (box_w - span_x * scale)
            oy = y0 + 58.0 + 0.5 * (box_h - span_y * scale)

            z_unique = sorted({round(float(z), 2) for z in paths[:, 4]})
            palette = ["#0369a1", "#0284c7", "#0f766e", "#1d4ed8"]
            for (ax, ay, bx, by_pt), zv in zip(lines, paths[:, 4]):
                z_idx = z_unique.index(round(float(zv), 2))
                col_hex = palette[min(z_idx, len(palette) - 1)]
                px0 = ox + (ax - xmin) * scale
                py0 = oy + (ymax - ay) * scale
                px1 = ox + (bx - xmin) * scale
                py1 = oy + (ymax - by_pt) * scale
                draw.line((px0, py0, px1, py1), fill=col_hex, width=2)

        out_png = VERIFY_DIR / f"glyph-toolpaths-{slicer_key}.png"
        img.save(out_png, optimize=True)
        rendered_files[slicer_key] = {
            "file": f"verification/{out_png.name}",
            "sha256": sha256_file(out_png),
            "dimensions_px": [W, H],
            "panels_rendered": len(panels),
        }
        print(f"  [RENDER PASS] Wrote {out_png.relative_to(REPO_ROOT)} ({W}x{H} px, {len(panels)} panels)")
    return rendered_files


def run_slicer_suite(
    slicer_key: str,
    bin_path: Path,
    profiles_root: Path,
    machine_name: str,
    process_name: str,
    filament_name: str,
    geom_meshes: dict,
    params_P: dict,
    plates_meta: dict,
) -> tuple[dict, dict, dict, dict]:
    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        clean_datadir = tmp / "isolated_orca_datadir"
        clean_datadir.mkdir(parents=True, exist_ok=True)

        ver_res = subprocess.run([str(bin_path), "--datadir", str(clean_datadir), "--help"], cwd=tmp, capture_output=True, text=True)
        banner = next(
            (
                ln.strip().rstrip(":")
                for ln in (ver_res.stdout + ver_res.stderr).splitlines()
                if "Orca" in ln or "BambuStudio" in ln
            ),
            bin_path.name,
        )
        print(f"\n=== Running Headless Slicer Suite: {slicer_key} ({banner}) | Filament: {filament_name} ===")

        mach_flat, mach_chain = flatten_profile_chain(profiles_root, "machine", machine_name)
        bed_type = str(mach_flat.get("default_bed_type", "Textured PEI Plate"))
        mach_flat["curr_bed_type"] = bed_type

        proc_raw, proc_chain = flatten_profile_chain(profiles_root, "process", process_name)
        proc_flat = apply_standard_0p20_4wall_overrides(proc_raw, bed_type)
        fil_flat, fil_chain = flatten_profile_chain(profiles_root, "filament", filament_name)

        indiv_results: dict[str, dict] = {}
        plate_results: dict[str, dict] = {}
        saved_u1_manifest_entries: dict[str, dict] = {}
        glyph_report: dict[str, dict] = {}

        mach_f = tmp / f"{slicer_key}_machine.json"
        proc_f = tmp / f"{slicer_key}_process.json"
        fil_f = tmp / f"{slicer_key}_filament.json"
        mach_f.write_text(json.dumps(mach_flat, indent=2), encoding="utf-8")
        proc_f.write_text(json.dumps(proc_flat, indent=2), encoding="utf-8")
        fil_f.write_text(json.dumps(fil_flat, indent=2), encoding="utf-8")

        # 1. Slice all 9 individual parts centered at (135, 135) on U1 bed and verify every character + moat
        for part_id, stl_name in INDIVIDUAL_STLS:
            single_3mf = tmp / f"single_{Path(stl_name).stem}.3mf"
            build_pure_3mf(single_3mf, [(part_id, stl_name, 135.0, 135.0)])
            sub_out = tmp / f"indiv_{Path(stl_name).stem}"
            sub_out.mkdir(parents=True, exist_ok=True)
            cmd = [
                str(bin_path),
                "--datadir",
                str(clean_datadir),
                "--load-settings",
                f"{mach_f};{proc_f}",
                "--load-filaments",
                str(fil_f),
                "--arrange",
                "0",
                "--slice",
                "0",
                "--outputdir",
                str(sub_out),
                single_3mf.name,
            ]
            shutil.copy2(single_3mf, sub_out / single_3mf.name)
            res = subprocess.run(cmd, cwd=sub_out, capture_output=True, text=True)
            gc_file = sub_out / "plate_1.gcode"
            if res.returncode != 0 or not gc_file.exists():
                raise RuntimeError(f"Failed slicing {stl_name}:\n{res.stderr[-800:]}\n{res.stdout[-800:]}")
            metrics, segs, tnames = parse_gcode_text_and_segments(gc_file.read_text(encoding="utf-8", errors="replace"), stl_name)
            metrics["slice_returncode"] = res.returncode
            g_chk = verify_part_glyphs(part_id, geom_meshes[part_id], segs, tnames, 135.0, 135.0, slicer_key, record_preview=True)
            metrics["molded_code"] = geom_meshes[part_id]["molded_code"]
            metrics["id_character_count_verified"] = g_chk["id_character_count"]
            metrics["id_total_segments"] = g_chk["id_total_segments"]
            metrics["id_total_extruded_e_mm"] = g_chk["id_total_extruded_e_mm"]
            indiv_results[stl_name] = metrics
            glyph_report[part_id] = g_chk
            print(
                f"  [PASS] {stl_name:32s} | layers={metrics['layers']:3d} | "
                f"{metrics['filament_g']:6.2f} g | {metrics['estimated_time']:12s} | "
                f"ID({metrics['molded_code']}) chars={g_chk['id_character_count']} E={g_chk['id_total_extruded_e_mm']:.2f} mm"
            )

        # 2. Slice all 3 Open3MF plates with --export-3mf, save to print/u1-sliced/*.gcode.3mf, privacy-audit, AND READ BACK FROM SAVED FILE!
        saved_plate_parsed: dict[str, tuple[dict, np.ndarray, list[str]]] = {}
        for plate_name, placements in PLATES_3MF.items():
            out_u1_name = SAVED_U1_OUTPUT_MAP[plate_name]
            saved_u1_path = U1_SLICED_DIR / out_u1_name

            sub_out = tmp / f"plate_{Path(plate_name).stem}"
            sub_out.mkdir(parents=True, exist_ok=True)
            local_in = sub_out / plate_name
            shutil.copy2(PRINT_DIR / plate_name, local_in)

            cmd = [
                str(bin_path),
                "--datadir",
                str(clean_datadir),
                "--load-settings",
                f"{mach_f};{proc_f}",
                "--load-filaments",
                str(fil_f),
                "--arrange",
                "0",
                "--slice",
                "0",
                "--outputdir",
                str(sub_out),
                "--export-3mf",
                out_u1_name,
                plate_name,
            ]
            res = subprocess.run(cmd, cwd=sub_out, capture_output=True, text=True)
            exported_3mf = sub_out / out_u1_name
            if res.returncode != 0 or not exported_3mf.exists():
                raise RuntimeError(
                    f"{slicer_key} --export-3mf failed on {plate_name} (rc={res.returncode}):\n{res.stderr[-800:]}\n{res.stdout[-800:]}"
                )
            shutil.copy2(exported_3mf, saved_u1_path)

            # Audit & sanitize (if needed) directly on the saved print/u1-sliced/*.gcode.3mf file
            privacy_audit = audit_and_sanitize_gcode_3mf(saved_u1_path)

            # Verify Snapmaker_Orca --info parses the saved .gcode.3mf container cleanly
            info_res = subprocess.run(
                [str(bin_path), "--datadir", str(clean_datadir), "--info", saved_u1_path.name],
                cwd=U1_SLICED_DIR,
                capture_output=True,
                text=True,
            )
            assert info_res.returncode == 0, f"Snapmaker_Orca --info rejected saved {out_u1_name}: {info_res.stderr}"

            # READ BACK AND PARSE SOLELY FROM THE SAVED print/u1-sliced/*.gcode.3mf ARCHIVE ON DISK
            with zipfile.ZipFile(saved_u1_path, "r") as zf_saved:
                saved_gcode_txt = zf_saved.read("Metadata/plate_1.gcode").decode("utf-8", errors="replace")
                plate_json = json.loads(zf_saved.read("Metadata/plate_1.json").decode("utf-8"))
                proj_cfg = json.loads(zf_saved.read("Metadata/project_settings.config").decode("utf-8"))
                slice_xml = ET.fromstring(zf_saved.read("Metadata/slice_info.config").decode("utf-8"))

            bbox_objs = plate_json.get("bbox_objects", [])
            bbox_all = [round(float(x), 2) for x in plate_json.get("bbox_all", [])]
            assert len(bbox_objs) == len(placements), (
                f"Saved {out_u1_name} object count {len(bbox_objs)} != expected {len(placements)}"
            )
            assert bbox_all[0] >= 10.0 and bbox_all[1] >= 10.0 and bbox_all[2] <= 260.0 and bbox_all[3] <= 260.0, (
                f"Saved {out_u1_name} bbox_all {bbox_all} outside U1 270x270 safe zone!"
            )
            assert proj_cfg.get("curr_bed_type") == bed_type
            assert proj_cfg.get("filament_settings_id") == [filament_name]
            assert proj_cfg.get("printer_settings_id") == machine_name
            assert proj_cfg.get("print_settings_id") == process_name

            plate_el = slice_xml.find("plate")
            slice_meta_kv = {m.attrib["key"]: m.attrib["value"] for m in (plate_el.findall("metadata") if plate_el is not None else [])}
            slice_warnings = [w.attrib.get("msg", "") for w in (plate_el.findall("warning") if plate_el is not None else [])]
            assert slice_meta_kv.get("support_used") == "false"
            assert slice_meta_kv.get("outside") == "false"

            metrics, segs, tnames = parse_gcode_text_and_segments(saved_gcode_txt, out_u1_name)
            metrics["slice_returncode"] = res.returncode
            metrics["orca_info_readback_returncode"] = info_res.returncode

            verified_instances = 0
            for part_id, _, tx, ty in placements:
                verify_part_glyphs(
                    part_id, geom_meshes[part_id], segs, tnames, tx, ty, f"{slicer_key}:{out_u1_name}", record_preview=False
                )
                verified_instances += 1

            metrics["verified_part_instances"] = verified_instances
            metrics["saved_u1_sliced_file"] = f"print/u1-sliced/{out_u1_name}"
            metrics["saved_u1_sliced_sha256"] = sha256_file(saved_u1_path)
            metrics["saved_u1_sliced_bytes"] = saved_u1_path.stat().st_size
            metrics["readback_bbox_all_xy_mm"] = bbox_all
            metrics["readback_object_count"] = len(bbox_objs)
            metrics["privacy_and_md5_audit"] = {
                k: v for k, v in privacy_audit.items() if k != "archive_members"
            }

            plate_results[plate_name] = metrics
            saved_plate_parsed[plate_name] = (metrics, segs, tnames)
            saved_u1_manifest_entries[out_u1_name] = {
                "saved_file": f"print/u1-sliced/{out_u1_name}",
                "sha256": metrics["saved_u1_sliced_sha256"],
                "bytes": metrics["saved_u1_sliced_bytes"],
                "container_format": "Snapmaker_Orca native sliced .gcode.3mf (Open3MF + Metadata/plate_1.gcode + MD5 + project_settings.config + slice_info.config)",
                "source_portable_geometry_3mf": plates_meta[plate_name]["file"],
                "source_portable_geometry_3mf_sha256": plates_meta[plate_name]["sha256"],
                "placed_object_count": len(bbox_objs),
                "part_counts": plates_meta[plate_name]["part_counts"],
                "placed_bbox_xy_mm": bbox_all,
                "layers": metrics["layers"],
                "max_z_mm": metrics["max_z_mm"],
                "estimated_filament_g": metrics["filament_g"],
                "estimated_filament_m": metrics["filament_m"],
                "estimated_print_time": metrics["estimated_time"],
                "prediction_seconds": int(slice_meta_kv.get("prediction", "0")),
                "supports_used": False,
                "brim_used": False,
                "stock_orca_warnings": slice_warnings,
                "privacy_and_sanitization_audit": privacy_audit,
            }
            print(
                f"  [SAVED U1 PASS] {out_u1_name:54s} | layers={metrics['layers']:3d} | "
                f"{metrics['filament_g']:6.2f} g | {metrics['estimated_time']} | "
                f"objs={len(bbox_objs)} | {round(metrics['saved_u1_sliced_bytes']/1024, 1)} KiB"
            )

    # 3. Run programmatic cutout, thin-feature, and boss-wall verification directly on the SAVED G-code segments
    fp_m, fp_segs, fp_tnames = saved_plate_parsed["xiao-six-screen-faceplate-plate.3mf"]
    hw_m, hw_segs, hw_tnames = saved_plate_parsed["six-screen-clamps-and-shims-plate.3mf"]

    cutout_and_wall_checks = verify_faceplate_cutouts_thin_features_and_boss_walls(params_P, fp_segs, 135.0, 135.0)
    hw_thin_checks = verify_hardware_plate_thin_features(PLATES_3MF["six-screen-clamps-and-shims-plate.3mf"], hw_segs)
    print("  [PASS] Verified saved G-code open cutouts (6 windows, mouth trenches/pockets, 17 M3 bores, USB-C), 1.60 mm blind floors, thin ledges/feet/shims, and boss wall loop counts!")

    layer_preview_sheets = render_multilayer_gcode_sheets(
        params_P,
        fp_segs,
        fp_tnames,
        fp_m,
        hw_segs,
        hw_tnames,
        hw_m,
        PLATES_3MF["six-screen-clamps-and-shims-plate.3mf"],
    )

    profile_summary = {
        "machine_profile": machine_name,
        "process_profile": process_name,
        "filament_profile": filament_name,
        "filament_setting_id": fil_flat.get("setting_id"),
        "filament_spool_qualification_note": "Uses installed stock 'Generic PLA @U1 0.4 nozzle' profile (conservative 12 mm3/s max volumetric speed, 220 C nozzle, 65 C Textured PEI Plate); owner's physical PLA spool brand has NOT been observed or calibrated.",
        "resolved_build_plate_type": bed_type,
        "build_plate_inheritance_note": "Stock Snapmaker U1 (0.4 nozzle).json sets default_bed_type='Textured PEI Plate'; curr_bed_type is explicitly set to 'Textured PEI Plate' during headless CLI export so bed temperature resolves to stock 65 C (M140/M190 S65) instead of Orca CLI's unconfigured enum-0 Cool Plate (35 C). Stock Orca records informational warning 1000C001 (65 C > 45 C PLA vitrification threshold).",
        "nozzle_diameter_mm": 0.4,
        "layer_height_mm": 0.2,
        "initial_layer_height_mm": 0.2,
        "wall_loops": 4,
        "wall_generator": proc_flat.get("wall_generator"),
        "outer_wall_line_width_mm": float(proc_flat.get("outer_wall_line_width", 0.42)),
        "inner_wall_line_width_mm": float(proc_flat.get("inner_wall_line_width", 0.45)),
        "sparse_infill_density": "20%",
        "nozzle_temperature_initial_c": int(fil_flat["nozzle_temperature_initial_layer"][0]),
        "nozzle_temperature_other_layers_c": int(fil_flat["nozzle_temperature"][0]),
        "nozzle_temperature_range_c": [
            int(fil_flat["nozzle_temperature_range_low"][0]),
            int(fil_flat["nozzle_temperature_range_high"][0]),
        ],
        "textured_pei_plate_temp_initial_c": int(fil_flat["textured_plate_temp_initial_layer"][0]),
        "textured_pei_plate_temp_other_layers_c": int(fil_flat["textured_plate_temp"][0]),
        "hot_plate_temp_c": int(fil_flat["hot_plate_temp"][0]),
        "cool_plate_temp_if_selected_c": int(fil_flat["cool_plate_temp"][0]),
        "filament_max_volumetric_speed_mm3_s": float(fil_flat["filament_max_volumetric_speed"][0]),
        "filament_density_g_cm3": float(fil_flat["filament_density"][0]),
        "filament_flow_ratio": float(fil_flat["filament_flow_ratio"][0]),
        "orientation": "all_parts_flat_on_z0_exterior_down",
        "supports": False,
        "brim": False,
    }

    slicer_summary = {
        "cli_binary_bundle": str(bin_path),
        "cli_banner": banner,
        "printer_actions": "NONE (headless local slicing and saved .gcode.3mf export only; zero network/upload/printer connection; unprinted)",
        "profile_inheritance_chains": {
            "machine": mach_chain,
            "process": proc_chain,
            "filament": fil_chain,
        },
        "effective_slice_settings": profile_summary,
        "plate_slice_results": plate_results,
        "individual_part_slice_results": indiv_results,
        "saved_gcode_cutout_thin_feature_and_wall_checks": {
            "faceplate": cutout_and_wall_checks,
            "hardware_plate": hw_thin_checks,
        },
        "multilayer_gcode_preview_sheets": layer_preview_sheets,
    }

    u1_manifest_doc = {
        "generated_at_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "project": "xiao-six-screen-faceplate",
        "part_revision": "R1",
        "physical_status": "not_tested_unprinted",
        "printer_actions": "NONE (zero printer/network upload or job start)",
        "source_hashes": {
            "cad/xiao_six_screen_faceplate.scad": sha256_file(SCAD_PATH),
            "cad/parameters.json": sha256_file(PARAMS_PATH),
            "verification/geometry-verification.json": sha256_file(GEOM_JSON),
            "input_stls": {stl_fn: geom_meshes[pid]["sha256"] for pid, stl_fn in INDIVIDUAL_STLS},
        },
        "slicer_cli": banner,
        "profile_inheritance_chains": {
            "machine": mach_chain,
            "process": proc_chain,
            "filament": fil_chain,
        },
        "effective_slice_settings": profile_summary,
        "plates": saved_u1_manifest_entries,
    }
    return slicer_summary, glyph_report, u1_manifest_doc, layer_preview_sheets


def main() -> None:
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)
    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)
    geom_doc = json.loads(GEOM_JSON.read_text(encoding="utf-8"))
    geom_meshes = geom_doc["exported_meshes"]
    params_doc = json.loads(PARAMS_PATH.read_text(encoding="utf-8"))
    params_P = params_doc["scad_authoritative_scalars_mm"]
    expected_hw_counts = params_doc["fasteners_and_bom"]["hardware_plate_3mf_counts"]

    plates_meta = {}
    for plate_name, placements in PLATES_3MF.items():
        plates_meta[plate_name] = build_pure_3mf(PRINT_DIR / plate_name, placements)
        print(
            f"Built portable {plate_name}: {plates_meta[plate_name]['object_count']} objects, "
            f"bounds={plates_meta[plate_name]['plate_bounds_min_mm']}..{plates_meta[plate_name]['plate_bounds_max_mm']} mm"
        )

    hw_part_counts = plates_meta["six-screen-clamps-and-shims-plate.3mf"]["part_counts"]
    actual_code_counts = {PART_TO_CODE[k]: v for k, v in hw_part_counts.items()}
    assert actual_code_counts == expected_hw_counts, (
        f"Hardware 3MF count mismatch: got {actual_code_counts} != expected {expected_hw_counts}"
    )
    print(f"[PASS] Verified six-screen-clamps-and-shims-plate.3mf exact hardware counts: {actual_code_counts}")

    if not ORCA_BIN.exists():
        raise FileNotFoundError(f"Required Snapmaker Orca CLI binary missing: {ORCA_BIN}")

    u1_summary, u1_glyphs, u1_manifest_doc, layer_sheets = run_slicer_suite(
        "snapmaker_u1",
        ORCA_BIN,
        U1_ROOT,
        U1_MACHINE_NAME,
        U1_PROCESS_NAME,
        U1_FILAMENT_NAME,
        geom_meshes,
        params_P,
        plates_meta,
    )
    glyph_sheets = render_toolpath_preview_sheets()

    u1_manifest_path = U1_SLICED_DIR / "u1-sliced-manifest.json"
    u1_manifest_txt = json.dumps(u1_manifest_doc, indent=2) + "\n"
    home_prefix = "/" + "Users/"
    assert home_prefix not in u1_manifest_txt, "Private home path leaked into u1-sliced-manifest.json!"
    u1_manifest_path.write_text(u1_manifest_txt, encoding="utf-8")

    now_utc = u1_manifest_doc["generated_at_utc"]
    slicer_report = {
        "generated_at_utc": now_utc,
        "verification_scope": "headless_snapmaker_u1_cli_generic_pla_slicing_and_saved_gcode_3mf_readback_unprinted",
        "physical_status": "not_tested_unprinted",
        "portable_geometry_only_3mf_plates": plates_meta,
        "saved_machine_specific_u1_manifest": "print/u1-sliced/u1-sliced-manifest.json",
        "slicers": {
            "snapmaker_u1": u1_summary,
        },
    }
    text_report = {
        "generated_at_utc": now_utc,
        "verification_scope": "per_character_and_moat_isolated_gcode_extrusion_at_raised_label_z_layers_only_unprinted",
        "physical_status": "not_tested_unprinted",
        "stroke_design_summary": {
            "compact_clamp_spines_CLG1_CSM1_CMN1_mm": "0.58-0.60 mm orthogonal bars (0.53-0.55 mm on M/N diagonals), preserving open counters on 'G', 'S', and 'C' and clearing M3 slots across full slide travel.",
            "larger_parts_X6F_R1_C6N_R1_CXO1_MW1_S04_S08_mm": "0.82-0.90 mm orthogonal bars (~2 nozzle widths); 'X' verified across all 4 diagonal quadrants and open counters verified on '6', '8', '0', '2', '4'.",
            "relocated_ch6_ch1_floor_label_note": "CH6 CH1 relocated from (0, +26.0 mm) to open floor clearing (0, +40.0 mm), verified with >=1.00 mm 3D CAD moat and >=1.15 mm G-code moat free of boss/arch toolpaths.",
            "raised_height_mm": 0.60,
            "sliced_raised_layers_at_0p20mm": 3,
        },
        "rendered_toolpath_preview_sheets": {
            **glyph_sheets,
            **layer_sheets,
        },
        "per_slicer_character_verification": {
            "snapmaker_u1": u1_glyphs,
        },
    }

    slicer_out = VERIFY_DIR / "slicer-verification.json"
    text_out = VERIFY_DIR / "text-legibility-and-toolpaths.json"
    slicer_txt = json.dumps(slicer_report, indent=2) + "\n"
    text_txt = json.dumps(text_report, indent=2) + "\n"
    assert home_prefix not in slicer_txt, "Private home path leaked into slicer-verification.json!"
    assert home_prefix not in text_txt, "Private home path leaked into text-legibility-and-toolpaths.json!"
    slicer_out.write_text(slicer_txt, encoding="utf-8")
    text_out.write_text(text_txt, encoding="utf-8")
    print(
        f"\nWrote {u1_manifest_path.relative_to(REPO_ROOT)}, "
        f"{slicer_out.relative_to(REPO_ROOT)}, and {text_out.relative_to(REPO_ROOT)}"
    )


if __name__ == "__main__":
    main()
