#!/usr/bin/env python3
"""Build A1-mini + Snapmaker-U1 Open3MF plates, run headless CLI slicing (0 supports, 0 brim),
verify per-character G-code extrusion on every molded ID & floor label, and export G-code
centerline preview sheets."""

from __future__ import annotations

import hashlib
import io
import json
import re
import subprocess
import tempfile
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
VERIFY_DIR = PROJ_DIR / "verification"
GEOM_JSON = VERIFY_DIR / "geometry-verification.json"

ORCA_BIN = Path("/Applications/Snapmaker Orca.app/Contents/MacOS/Snapmaker_Orca")
U1_ROOT = Path("/Applications/Snapmaker Orca.app/Contents/Resources/profiles/Snapmaker")
U1_MACHINE_NAME = "Snapmaker U1 (0.4 nozzle)"
U1_PROCESS_NAME = "0.20mm Standard @Snapmaker U1 (0.4 nozzle)"
U1_FILAMENT_NAME = "Snapmaker PLA SnapSpeed @U1 0.4 nozzle"

BAMBU_BIN = Path("/Applications/BambuStudio.app/Contents/MacOS/BambuStudio")
BBL_ROOT = Path("/Applications/BambuStudio.app/Contents/Resources/profiles/BBL")
A1M_MACHINE_NAME = "Bambu Lab A1 mini 0.4 nozzle"
A1M_PROCESS_NAME = "0.20mm Standard @BBL A1M"
A1M_FILAMENT_NAME = "Bambu PLA Basic @BBL A1M"

INDIVIDUAL_STLS = [
    ("faceplate", "xiao_five_eye_faceplate.stl"),
    ("coupon_dual_eye", "fit_coupon_dual_eye.stl"),
    ("clamp_large_oled", "clamp_large_oled.stl"),
    ("clamp_small_oled", "clamp_small_oled.stl"),
    ("clamp_xiao", "clamp_xiao.stl"),
    ("spacer_mux_2p6", "spacer_mux_2p6mm.stl"),
    ("shim_0p4", "shim_corner_0p4mm.stl"),
    ("shim_0p8", "shim_corner_0p8mm.stl"),
]

# Pre-arranged coordinates fitting BOTH Bambu Lab A1 mini (180x180 mm) AND Snapmaker U1 (270x270 mm) with --arrange 0
PLATES_3MF = {
    "first-fit-coupon-plate.3mf": [
        ("coupon_dual_eye", "fit_coupon_dual_eye.stl", 90.0, 50.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 26.0, 118.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 46.0, 118.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 68.0, 118.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 88.0, 118.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 112.0, 106.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 112.0, 122.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 112.0, 137.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 136.0, 106.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 136.0, 122.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 136.0, 137.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 136.0, 152.0),
    ],
    "xiao-five-eye-faceplate-plate.3mf": [
        ("faceplate", "xiao_five_eye_faceplate.stl", 90.0, 90.0),
    ],
    "faceplate-clamps-and-shims-plate.3mf": [
        ("clamp_large_oled", "clamp_large_oled.stl", 24.0, 34.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 45.0, 34.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 66.0, 34.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 87.0, 34.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 108.0, 34.0),
        ("clamp_large_oled", "clamp_large_oled.stl", 129.0, 34.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 24.0, 82.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 46.0, 82.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 68.0, 82.0),
        ("clamp_small_oled", "clamp_small_oled.stl", 90.0, 82.0),
        ("clamp_xiao", "clamp_xiao.stl", 130.0, 76.0),
        ("clamp_xiao", "clamp_xiao.stl", 130.0, 92.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 24.0, 114.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 44.0, 114.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 64.0, 114.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 84.0, 114.0),
        ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", 104.0, 114.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 24.0, 132.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 48.0, 132.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 72.0, 132.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 96.0, 132.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 24.0, 148.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 48.0, 148.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 72.0, 148.0),
        ("shim_0p4", "shim_corner_0p4mm.stl", 96.0, 148.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 124.0, 132.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 148.0, 132.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 124.0, 148.0),
        ("shim_0p8", "shim_corner_0p8mm.stl", 148.0, 148.0),
    ],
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


def pack_sublabels_horizontally(aux_chars: list[dict], segs: np.ndarray, tx: float, ty: float) -> np.ndarray:
    """Crop each auxiliary floor word (CH0, CH7, CH5, CH1, CH6, MUX, XIAO) at its own Z layers and pack side-by-side so every glyph is zoomed & inspectable."""
    by_lbl: dict[str, list[dict]] = defaultdict(list)
    for c in aux_chars:
        by_lbl[c["label_text"]].append(c)

    mid_x = 0.5 * (segs[:, 0] + segs[:, 2])
    mid_y = 0.5 * (segs[:, 1] + segs[:, 3])
    zz = segs[:, 4]

    packed_chunks: list[np.ndarray] = []
    cur_x = 0.0
    for lbl_txt, cbs in by_lbl.items():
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


def apply_standard_0p20_4wall_overrides(proc: dict) -> dict:
    out = dict(proc)
    out["inherits"] = ""
    out.update(
        {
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
    """Write a deterministic, credential-free Open3MF archive (`unit='millimeter'`)."""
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

    for i in range(len(part_boxes_2d)):
        _, ax0, ay0, ax1, ay1 = part_boxes_2d[i]
        for j in range(i + 1, len(part_boxes_2d)):
            _, bx0, by0, bx1, by1 = part_boxes_2d[j]
            sep_x = max(0.0, max(bx0 - ax1, ax0 - bx1))
            sep_y = max(0.0, max(by0 - ay1, ay0 - by1))
            assert max(sep_x, sep_y) >= 4.0, (
                f"Objects {i+1} and {j+1} too close on {out_path.name}: sep=({sep_x:.2f}, {sep_y:.2f})"
            )

    lines.append("  </resources>")
    lines.append("  <build>")
    for obj_id, (_, _, tx, ty) in enumerate(placements, start=1):
        lines.append(f'    <item objectid="{obj_id}" transform="1 0 0 0 1 0 0 0 1 {tx:.3f} {ty:.3f} 0.000"/>')
    lines.append("</build>")
    lines.append("</model>\n")
    model_xml = "\n".join(lines)

    fixed_dt = (2026, 12, 4, 12, 0, 0)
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
    assert pmin[0] >= 5.0 and pmax[0] <= 175.0, f"{out_path.name} X bounds outside A1 mini bed: {pmin[0]}..{pmax[0]}"
    assert pmin[1] >= 5.0 and pmax[1] <= 175.0, f"{out_path.name} Y bounds outside A1 mini bed: {pmin[1]}..{pmax[1]}"

    return {
        "file": f"print/{out_path.name}",
        "sha256": sha256_file(out_path),
        "bytes": out_path.stat().st_size,
        "object_count": len(placements),
        "fits_bambu_a1_mini_180x180": True,
        "fits_snapmaker_u1_270x270": True,
        "plate_bounds_min_mm": [round(float(x), 2) for x in pmin],
        "plate_bounds_max_mm": [round(float(x), 2) for x in pmax],
        "contains_gcode_or_machine_credentials": False,
    }


X_RE = re.compile(r"\bX([-+]?\d*\.?\d+)")
Y_RE = re.compile(r"\bY([-+]?\d*\.?\d+)")
Z_RE = re.compile(r"\bZ([-+]?\d*\.?\d+)")
E_RE = re.compile(r"\bE([-+]?\d*\.?\d+)")


def parse_gcode_and_segments(gcode_path: Path) -> tuple[dict, np.ndarray, list[str]]:
    text = gcode_path.read_text(encoding="utf-8", errors="replace")
    total_layers = 0
    max_z = 0.0
    filament_g = 0.0
    est_time = ""

    type_extrusion_e: dict[str, float] = defaultdict(float)
    type_blocks: dict[str, int] = defaultdict(int)
    type_names: list[str] = ["Unknown"]
    type_idx_map: dict[str, int] = {"Unknown": 0}
    cur_type = "Unknown"
    cur_type_idx = 0
    in_exec = False
    in_machine_macro = False
    rel_e = True
    last_abs_e = 0.0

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
        elif line.startswith("; estimated printing time (normal mode) ="):
            est_time = line.split("=", 1)[1].strip()
        elif line.startswith("; model printing time:"):
            est_time = line.lstrip("; ").strip()
        elif line.startswith(";TYPE:") or line.startswith("; FEATURE:"):
            cur_type = line.split(":", 1)[1].strip()
            type_blocks[cur_type] += 1
            if cur_type not in type_idx_map:
                type_idx_map[cur_type] = len(type_names)
                type_names.append(cur_type)
            cur_type_idx = type_idx_map[cur_type]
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
    assert total_layers > 0, f"Zero layers sliced in {gcode_path.name}"
    assert support_e == 0.0, f"Unexpected support toolpaths ({support_e} mm) in {gcode_path.name}"
    assert brim_e == 0.0, f"Unexpected brim/raft toolpaths ({brim_e} mm) in {gcode_path.name}"
    assert type_extrusion_e.get("Outer wall", 0.0) > 0.0, f"Missing outer walls in {gcode_path.name}"

    metrics = {
        "layers": total_layers,
        "max_z_mm": round(max_z, 2),
        "filament_g": round(filament_g, 2),
        "estimated_time": est_time,
        "support_extrusion_e_mm": round(support_e, 4),
        "brim_raft_extrusion_e_mm": round(brim_e, 4),
        "bridge_extrusion_e_mm": round(type_extrusion_e.get("Bridge", 0.0), 3),
        "overhang_wall_extrusion_e_mm": round(type_extrusion_e.get("Overhang wall", 0.0), 3),
        "outer_wall_extrusion_e_mm": round(type_extrusion_e.get("Outer wall", 0.0), 2),
        "inner_wall_extrusion_e_mm": round(type_extrusion_e.get("Inner wall", 0.0), 2),
    }
    arr = np.asarray(segs, dtype=np.float64) if segs else np.zeros((0, 7), dtype=np.float64)
    return metrics, arr, type_names


def verify_character_group(
    char_boxes: list[dict],
    segs: np.ndarray,
    type_names: list[str],
    tx: float,
    ty: float,
    context_tag: str,
) -> tuple[list[dict], np.ndarray]:
    outer_idx = type_names.index("Outer wall")
    mid_x = 0.5 * (segs[:, 0] + segs[:, 2])
    mid_y = 0.5 * (segs[:, 1] + segs[:, 3])
    zz = segs[:, 4]
    ee = segs[:, 5]
    tt = segs[:, 6].astype(np.int64)

    group_mask = np.zeros(len(segs), dtype=bool)
    results: list[dict] = []

    for cb in char_boxes:
        bmin = cb["bbox_min_mm"]
        bmax = cb["bbox_max_mm"]
        # Inspect ONLY raised label-only Z layers strictly above the base surface (z_surf + 0.12 .. z_top + 0.12)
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
            # Verify all 4 diagonal quadrants (BL, BR, TL, TR) of 'X' have extruded endpoints so a 1-diagonal 'X' fails!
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

    local_paths = segs[group_mask, :6].copy()
    if len(local_paths):
        local_paths[:, [0, 2]] -= tx
        local_paths[:, [1, 3]] -= ty
    return results, local_paths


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

    id_res, id_paths = verify_character_group(id_chars, segs, type_names, tx, ty, f"{slicer_key}/{part_id}/ID")
    aux_res, aux_paths = ([], np.zeros((0, 6)))
    if aux_chars:
        aux_res, aux_paths = verify_character_group(aux_chars, segs, type_names, tx, ty, f"{slicer_key}/{part_id}/AUX")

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
                    "subtitle": f"Z layers {aux_z} mm  |  {len(aux_res)} chars  |  {len(aux_paths)} segs",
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
    }


def render_toolpath_preview_sheets() -> dict[str, dict]:
    """Render actual sliced G-code extrusion centerlines ONLY (no CAD font outlines substituted)."""
    font_h1 = load_ttf(22, bold=True)
    font_title = load_ttf(16, bold=True)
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
            f"{slicer_key} - Sliced G-Code Nozzle Centerlines at Label-Only Raised Z Layers (R1)",
            fill="#f8fafc",
            font=font_h1,
        )
        draw.text(
            (28, 43),
            "Actual G-code extrusion centerlines parsed from headless plate_1.gcode (0.20 mm layers, 0.40 mm nozzle; digital check only, Not physically printed).",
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
            # Rotate rot_z=90 labels by -90 deg ((x, y) -> (y, -x)) so horizontal glyph strings read upright left-to-right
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

            # Colour different Z layers distinctly so multi-layer glyph stacking is directly visible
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
        img.save(out_png)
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
) -> tuple[dict, dict]:
    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        ver_res = subprocess.run([str(bin_path), "--help"], cwd=tmp, capture_output=True, text=True)
        banner = (
            next(
                (
                    ln.strip().rstrip(":")
                    for ln in (ver_res.stdout + ver_res.stderr).splitlines()
                    if "Orca" in ln or "BambuStudio" in ln
                ),
                bin_path.name,
            )
        )
        print(f"\n=== Running Headless Slicer Suite: {slicer_key} ({banner}) ===")

        mach_flat, mach_chain = flatten_profile_chain(profiles_root, "machine", machine_name)
        proc_raw, proc_chain = flatten_profile_chain(profiles_root, "process", process_name)
        proc_flat = apply_standard_0p20_4wall_overrides(proc_raw)
        fil_flat, fil_chain = flatten_profile_chain(profiles_root, "filament", filament_name)

        indiv_results: dict[str, dict] = {}
        plate_results: dict[str, dict] = {}
        glyph_report: dict[str, dict] = {}

        mach_f = tmp / f"{slicer_key}_machine.json"
        proc_f = tmp / f"{slicer_key}_process.json"
        fil_f = tmp / f"{slicer_key}_filament.json"
        mach_f.write_text(json.dumps(mach_flat, indent=2), encoding="utf-8")
        proc_f.write_text(json.dumps(proc_flat, indent=2), encoding="utf-8")
        fil_f.write_text(json.dumps(fil_flat, indent=2), encoding="utf-8")

        def _slice(target: Path, arrange_flag: str = "0") -> tuple[dict, np.ndarray, list[str]]:
            sub_out = tmp / f"{slicer_key}_{target.stem}"
            sub_out.mkdir(parents=True, exist_ok=True)
            cmd = [
                str(bin_path),
                "--load-settings",
                f"{mach_f};{proc_f}",
                "--load-filaments",
                str(fil_f),
                "--arrange",
                arrange_flag,
                "--slice",
                "0",
                "--outputdir",
                str(sub_out),
                str(target),
            ]
            res = subprocess.run(cmd, cwd=sub_out, capture_output=True, text=True)
            gc_file = sub_out / "plate_1.gcode"
            if res.returncode != 0 or not gc_file.exists():
                raise RuntimeError(
                    f"{slicer_key} failed on {target.name} (rc={res.returncode}):\n{res.stderr[-800:]}\n{res.stdout[-800:]}"
                )
            metrics, segs, tnames = parse_gcode_and_segments(gc_file)
            metrics["slice_returncode"] = res.returncode
            return metrics, segs, tnames

        # 1. Slice all 8 individual parts centered at (90, 90) and verify every character of every label
        for part_id, stl_name in INDIVIDUAL_STLS:
            single_3mf = tmp / f"single_{Path(stl_name).stem}.3mf"
            build_pure_3mf(single_3mf, [(part_id, stl_name, 90.0, 90.0)])
            metrics, segs, tnames = _slice(single_3mf, "0")
            g_chk = verify_part_glyphs(part_id, geom_meshes[part_id], segs, tnames, 90.0, 90.0, slicer_key, record_preview=True)
            metrics["molded_code"] = geom_meshes[part_id]["molded_code"]
            metrics["id_character_count_verified"] = g_chk["id_character_count"]
            metrics["id_total_segments"] = g_chk["id_total_segments"]
            metrics["id_total_extruded_e_mm"] = g_chk["id_total_extruded_e_mm"]
            indiv_results[stl_name] = metrics
            glyph_report[part_id] = g_chk
            print(
                f"  [PASS] {stl_name:30s} | layers={metrics['layers']:3d} | "
                f"{metrics['filament_g']:6.2f} g | {metrics['estimated_time']:12s} | "
                f"ID({metrics['molded_code']}) chars={g_chk['id_character_count']} E={g_chk['id_total_extruded_e_mm']:.2f} mm"
            )

        # 2. Slice all 3 Open3MF plates with --arrange 0 and verify every character of every placed instance
        for plate_name, placements in PLATES_3MF.items():
            metrics, segs, tnames = _slice(PRINT_DIR / plate_name, "0")
            verified_instances = 0
            for part_id, _, tx, ty in placements:
                verify_part_glyphs(part_id, geom_meshes[part_id], segs, tnames, tx, ty, f"{slicer_key}:{plate_name}", record_preview=False)
                verified_instances += 1
            metrics["verified_part_instances"] = verified_instances
            plate_results[plate_name] = metrics
            print(
                f"  [PLATE PASS] {plate_name:36s} | layers={metrics['layers']:3d} | "
                f"{metrics['filament_g']:6.2f} g | {metrics['estimated_time']} | instances={verified_instances} | support=0"
            )

    slicer_summary = {
        "cli_binary_bundle": str(bin_path),
        "cli_banner": banner,
        "printer_actions": "NONE (headless local temp G-code generation only; unprinted)",
        "profile_inheritance_chains": {
            "machine": mach_chain,
            "process": proc_chain,
            "filament": fil_chain,
        },
        "effective_slice_settings": {
            "layer_height_mm": 0.2,
            "wall_loops": 4,
            "sparse_infill_density": "20%",
            "supports": False,
            "brim": False,
            "wall_generator": proc_flat.get("wall_generator"),
            "outer_wall_line_width_mm": float(proc_flat.get("outer_wall_line_width", 0.42)),
        },
        "plate_slice_results": plate_results,
        "individual_part_slice_results": indiv_results,
    }
    return slicer_summary, glyph_report


def main() -> None:
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)
    geom_doc = json.loads(GEOM_JSON.read_text(encoding="utf-8"))
    geom_meshes = geom_doc["exported_meshes"]

    plates_meta = {}
    for plate_name, placements in PLATES_3MF.items():
        plates_meta[plate_name] = build_pure_3mf(PRINT_DIR / plate_name, placements)
        print(
            f"Built {plate_name}: {plates_meta[plate_name]['object_count']} objects, "
            f"bounds={plates_meta[plate_name]['plate_bounds_min_mm']}..{plates_meta[plate_name]['plate_bounds_max_mm']} mm"
        )

    a1m_res, a1m_glyphs = run_slicer_suite(
        "bambu_a1_mini", BAMBU_BIN, BBL_ROOT, A1M_MACHINE_NAME, A1M_PROCESS_NAME, A1M_FILAMENT_NAME, geom_meshes
    )
    u1_res, u1_glyphs = run_slicer_suite(
        "snapmaker_u1", ORCA_BIN, U1_ROOT, U1_MACHINE_NAME, U1_PROCESS_NAME, U1_FILAMENT_NAME, geom_meshes
    )

    preview_meta = render_toolpath_preview_sheets()
    ts = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    out_report = {
        "generated_at_utc": ts,
        "verification_scope": "headless_cli_slicer_digital_pass_only_unprinted",
        "physical_status": "not_tested_unprinted",
        "exported_3mf_plates": plates_meta,
        "printers": {
            "bambu_a1_mini": a1m_res,
            "snapmaker_u1": u1_res,
        },
    }
    slicer_path = VERIFY_DIR / "slicer-verification.json"
    slicer_path.write_text(json.dumps(out_report, indent=2) + "\n", encoding="utf-8")

    legibility_report = {
        "generated_at_utc": ts,
        "verification_scope": "per_character_raised_layer_gcode_toolpath_check_unprinted",
        "stroke_width_disclaimer": "Orthogonal CAD bars are 0.58 mm on CLG1/CSM1 spines (single-wall Arachne strokes preserving open G/S counters) and 0.82-0.90 mm on larger parts; diagonal strokes (M/W/N/R/X) scale by 0.92 (minimum geometric stroke bound 0.5336 mm on CSM1 'M', 0.7544-0.8280 mm elsewhere). Not all strokes are >=0.88 mm or guaranteed two perimeter walls; Arachne variable-width extrusion produces single-wall or variable-bead strokes on narrower bars/diagonals, verified below per character in both slicers.",
        "centerline_preview_sheets": preview_meta,
        "per_printer_character_verification": {
            "bambu_a1_mini": a1m_glyphs,
            "snapmaker_u1": u1_glyphs,
        },
    }
    leg_path = VERIFY_DIR / "text-legibility-and-toolpaths.json"
    leg_path.write_text(json.dumps(legibility_report, indent=2) + "\n", encoding="utf-8")
    print(f"\nWrote {slicer_path.relative_to(REPO_ROOT)} and {leg_path.relative_to(REPO_ROOT)}")


if __name__ == "__main__":
    main()
