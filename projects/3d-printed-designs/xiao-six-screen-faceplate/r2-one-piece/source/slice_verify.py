#!/usr/bin/env python3
"""Build a single-object credential-free Open3MF plate for XIAO Six-Screen One-Piece R2 (X6F R2),
slice with installed Snapmaker_Orca CLI using stock 'Generic PLA @U1 0.4 nozzle' on 'Textured PEI Plate'
(65 C bed, 220 C nozzle, 12 mm3/s max volumetric speed, 0.20 mm layers, 4 walls, 20% infill, 0 supports,
0 brim), save privacy-audited machine-specific .gcode.3mf + manifest under print/u1-sliced/, read back
and verify the saved output (1 object, MD5, open windows/USB-C, unbroken Z=0..1.20 mm front skin beneath
springs, open Z=1.40..2.00 mm under-beam air gap, anchored Z=2.20 mm straight bridge strands, open 0.84 mm
flex slots, retaining lips, paddles, tapered Mux pins, XIAO toe hoods, and moat-isolated floor glyphs),
and render multi-layer + spring/bridge/lip G-code nozzle centerline inspection sheets."""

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
from collections import defaultdict
from datetime import datetime, timezone
from pathlib import Path

import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFont

PROJ_DIR = Path(__file__).resolve().parent.parent
REPO_ROOT = PROJ_DIR.parents[3]
SCAD_PATH = PROJ_DIR / "cad" / "xiao_six_screen_onepiece.scad"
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

PORTABLE_3MF_NAME = "xiao-six-screen-onepiece-plate.3mf"
SAVED_GCODE_3MF_NAME = "xiao-six-screen-onepiece-u1-generic-pla.gcode.3mf"
STL_NAME = "xiao_six_screen_onepiece.stl"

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


def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def sha256_file(p: Path) -> str:
    return sha256_bytes(p.read_bytes())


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


def build_single_object_3mf(out_path: Path, stl_path: Path, tx: float = 135.0, ty: float = 135.0) -> dict:
    """Write a deterministic, credential-free, single-object Open3MF archive (`unit='millimeter'`)."""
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

    tm = trimesh.load_mesh(stl_path, process=True)
    assert tm.is_watertight and tm.is_volume and int(tm.body_count) == 1
    verts = np.asarray(tm.vertices, dtype=np.float64)
    faces = np.asarray(tm.faces, dtype=np.int64)
    placed_v = verts + np.array([tx, ty, 0.0])
    bmin = placed_v.min(axis=0)
    bmax = placed_v.max(axis=0)

    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<model unit="millimeter" xml:lang="en-US" '
        'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">',
        "  <resources>",
        f'    <object id="1" name="{stl_path.stem}" type="model">',
        "      <mesh>",
        "        <vertices>",
    ]
    for vx, vy, vz in verts:
        lines.append(f'          <vertex x="{vx:.5f}" y="{vy:.5f}" z="{vz:.5f}"/>')
    lines.append("        </vertices>")
    lines.append("        <triangles>")
    for v1, v2, v3 in faces:
        lines.append(f'          <triangle v1="{v1}" v2="{v2}" v3="{v3}"/>')
    lines.extend(
        [
            "        </triangles>",
            "      </mesh>",
            "    </object>",
            "  </resources>",
            "  <build>",
            f'    <item objectid="1" transform="1 0 0 0 1 0 0 0 1 {tx:.3f} {ty:.3f} 0.000"/>',
            "  </build>",
            "</model>\n",
        ]
    )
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

    assert bmin[0] >= 10.0 and bmax[0] <= 260.0
    assert bmin[1] >= 10.0 and bmax[1] <= 260.0
    span_xy = [float(bmax[0] - bmin[0]), float(bmax[1] - bmin[1])]
    return {
        "file": f"print/{out_path.name}",
        "sha256": sha256_file(out_path),
        "bytes": out_path.stat().st_size,
        "object_count": 1,
        "connected_shells": 1,
        "part_counts": {"faceplate_r2": 1},
        "fits_snapmaker_u1_270x270": True,
        "plate_bounds_min_mm": [round(float(x), 2) for x in bmin],
        "plate_bounds_max_mm": [round(float(x), 2) for x in bmax],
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
            # Preserved PR #42 parser fix for Snapmaker Orca footer '; filament used [mm] = ...'
            vals = [float(x) for x in line.split("=", 1)[1].replace(",", " ").split() if x]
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
    assert filament_m > 0.0 and filament_g > 0.0, f"Missing positive filament usage in {source_tag}: g={filament_g}, m={filament_m}"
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
    """Exact vectorized Liang-Barsky 2D line-segment vs AABB [x0, x1] x [y0, y1] intersection."""
    if len(segs) == 0:
        return np.zeros(0, dtype=bool)
    ax, ay, bx, by = segs[:, 0], segs[:, 1], segs[:, 2], segs[:, 3]
    dx = bx - ax
    dy = by - ay
    t0 = np.zeros(len(segs), dtype=np.float64)
    t1 = np.ones(len(segs), dtype=np.float64)
    ok = (np.maximum(ax, bx) >= x0) & (np.minimum(ax, bx) <= x1) & (np.maximum(ay, by) >= y0) & (np.minimum(ay, by) <= y1)

    for p, q in [(-dx, ax - x0), (dx, x1 - ax), (-dy, ay - y0), (dy, y1 - ay)]:
        par = np.abs(p) < 1e-12
        ok &= (~par) | (q >= 0.0)
        safe_p = np.where(par, 1.0, p)
        r = q / safe_p
        neg = (~par) & (p < 0.0)
        pos = (~par) & (p > 0.0)
        t0 = np.where(neg, np.maximum(t0, r), t0)
        t1 = np.where(pos, np.minimum(t1, r), t1)

    return ok & (t0 <= t1)


def verify_floor_glyphs_and_moats(
    char_boxes: list[dict],
    segs: np.ndarray,
    type_names: list[str],
    tx: float = 135.0,
    ty: float = 135.0,
    moat_outer_mm: float = 1.15,
) -> tuple[list[dict], list[dict], list[dict]]:
    outer_idx = type_names.index("Outer wall")
    mid_x = 0.5 * (segs[:, 0] + segs[:, 2])
    mid_y = 0.5 * (segs[:, 1] + segs[:, 3])
    zz = segs[:, 4]
    ee = segs[:, 5]
    tt = segs[:, 6].astype(np.int64)

    char_results: list[dict] = []
    by_word: dict[str, list[dict]] = defaultdict(list)

    for cb in char_boxes:
        by_word[cb["label_text"]].append(cb)
        bmin, bmax = cb["bbox_min_mm"], cb["bbox_max_mm"]
        x0, x1 = bmin[0] + tx - 0.18, bmax[0] + tx + 0.18
        y0, y1 = bmin[1] + ty - 0.18, bmax[1] + ty + 0.18
        z0, z1 = bmin[2] + 0.12, bmax[2] + 0.12
        mask = (mid_x >= x0) & (mid_x <= x1) & (mid_y >= y0) & (mid_y <= y1) & (zz >= z0) & (zz <= z1)

        c_segs = int(np.sum(mask))
        c_outer = int(np.sum(mask & (tt == outer_idx)))
        c_e = float(np.sum(ee[mask]))
        c_layers = sorted({round(float(z), 2) for z in zz[mask]})
        assert c_segs >= 2 and c_outer >= 2 and c_e > 0.015, (
            f"Character '{cb['char']}' of '{cb['label_text']}' dropped out! segs={c_segs}, outer={c_outer}, E={c_e:.4f}"
        )
        if cb["char"] == "X":
            sub_pts = np.vstack([segs[mask, 0:2], segs[mask, 2:4]])
            xc_m = 0.5 * (bmin[0] + bmax[0]) + tx
            yc_m = 0.5 * (bmin[1] + bmax[1]) + ty
            assert (
                np.any((sub_pts[:, 0] < xc_m) & (sub_pts[:, 1] < yc_m))
                and np.any((sub_pts[:, 0] > xc_m) & (sub_pts[:, 1] < yc_m))
                and np.any((sub_pts[:, 0] < xc_m) & (sub_pts[:, 1] > yc_m))
                and np.any((sub_pts[:, 0] > xc_m) & (sub_pts[:, 1] > yc_m))
            ), f"Character 'X' of '{cb['label_text']}' missing a diagonal arm!"
        char_results.append(
            {
                "char": cb["char"],
                "label_text": cb["label_text"],
                "segment_count": c_segs,
                "outer_wall_segments": c_outer,
                "extruded_e_mm": round(c_e, 4),
                "sliced_z_layers_mm": c_layers,
            }
        )

    moat_checks: list[dict] = []
    panels: list[dict] = []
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
        assert moat_intrusions == 0, f"G-code label '{lbl_txt}' merged with adjacent feature ({moat_intrusions} segments)!"
        moat_checks.append(
            {
                "label_text": lbl_txt,
                "gcode_moat_ring_mm": [0.18, round(moat_outer_mm, 2)],
                "intruding_extrusion_segments": 0,
            }
        )
        word_paths = z_segs[in_inner, :6].copy()
        word_paths[:, [0, 2]] -= tx
        word_paths[:, [1, 3]] -= ty
        z_layers = sorted({round(float(z), 2) for z in word_paths[:, 4]})
        panels.append(
            {
                "title": f"{lbl_txt}  |  floor molded label",
                "subtitle": f"Z layers {z_layers} mm  |  {len(w_cbs)} chars  |  {len(word_paths)} segs  |  moat={moat_outer_mm:.2f} mm clean",
                "paths": word_paths,
            }
        )

    return char_results, moat_checks, panels


def verify_onepiece_saved_gcode_features(P: dict, segs: np.ndarray, type_names: list[str], tx: float = 135.0, ty: float = 135.0) -> dict:
    """Programmatically verify on the saved G-code that:
      1. All 6 display windows and the -X USB-C U-channel stay 100% open.
      2. The Z_cad = 0.00..1.20 mm (G-code Layers 1–6, Z_gcode = 0.20..1.20 mm) exterior front skin is unbroken beneath all 15 spring cavities.
      3. The 1.00 mm nominal CAD under-beam air gap (Z_cad = 1.20..2.20 mm) slices as 5 consecutive unextruded 0.20 mm G-code layers (Layers 7–11, Z_gcode = 1.40..2.20 mm) with 0 segments under all 15 flexing half-spans.
      4. All 15 spring bridges extrude their first anchored ;TYPE:Overhang wall bridge pass at Layer 12 (Z_gcode = 2.40 mm, depositing nominal CAD slab Z_cad = 2.20..2.40 mm) and 2-wall ribbons at Z_gcode = 4.00 mm.
      5. All 15 outward 0.84 mm flex relief slots stay 100% open behind the flexing half-spans.
      6. All 15 retaining lips, all 15 Z=10.20 mm release paddles, Mouth 1.10 mm Ledge 1 & Ledge 2,
         4 tapered Mux pins, and 2 XIAO tilt-relieved toe hoods receive positive G-code extrusion.
    """
    zz = segs[:, 4]

    # 1. Open display windows across ALL 80 Z layers
    margin = 0.14
    window_defs = [
        ("ch0_large", tx + P["lg_offset_x"], ty + P["lg_row_y"], P["lg_win_w"], P["lg_win_h"]),
        ("ch5_large", tx - P["lg_offset_x"], ty + P["lg_row_y"], P["lg_win_w"], P["lg_win_h"]),
        ("ch1_small", tx + P["sm_offset_x"], ty + P["sm_row_y"], P["sm_win_w"], P["sm_win_h"]),
        ("ch6_small", tx - P["sm_offset_x"], ty + P["sm_row_y"], P["sm_win_w"], P["sm_win_h"]),
        ("ch4_mouth", tx + P["mn_offset_x"], ty + P["mn_row_y"], P["mn_win_w"], P["mn_win_h"]),
        ("ch2_mouth", tx - P["mn_offset_x"], ty + P["mn_row_y"], P["mn_win_w"], P["mn_win_h"]),
    ]
    window_checks = {}
    for wname, cx, cy, ww, wh in window_defs:
        hits = int(np.sum(segment_intersects_rect(segs, cx - ww / 2 + margin, cy - wh / 2 + margin, cx + ww / 2 - margin, cy + wh / 2 - margin)))
        assert hits == 0, f"Display window {wname} obstructed by {hits} G-code segments!"
        window_checks[wname] = {"obstructing_segments_all_layers": 0}

    # Open -X USB-C U-channel (Z = 6.00 .. 16.00 mm)
    usb_segs = segs[zz >= 6.00]
    usb_hits = int(
        np.sum(
            segment_intersects_rect(
                usb_segs,
                tx - P["plate_w"] / 2 - 0.5,
                ty + P["xiao_cy"] - 5.1,
                tx - P["plate_w"] / 2 + P["rim_w"] + 0.3,
                ty + P["xiao_cy"] + 5.1,
            )
        )
    )
    assert usb_hits == 0, f"USB-C side U-channel obstructed by {usb_hits} G-code segments!"

    # 2–6. Build list of all 15 springs: (name, cx_world, cy_world, orient_deg, span_L, beam_t, lip_ext, z_pcb_top_max)
    # orient_deg: 0 (+v = +Y), 180 (+v = -Y), -90 (+v = +X)
    springs_15: list[tuple[str, float, float, int, float, float, float, float]] = []
    z_oled_max = P["pcb_seat_z"] + P["oled_pcb_t_max"]
    for btag, bx in [("ch0", P["lg_offset_x"]), ("ch5", -P["lg_offset_x"])]:
        pcy = P["lg_row_y"] - P["lg_act_off_y"]
        springs_15.append((f"{btag}_TL", tx + bx - P["lg_spring_cx"], ty + pcy + P["lg_rest_half_y"], 0, P["lg_spring_span"], P["lg_spring_t"], P["lg_lip_ext"], z_oled_max))
        springs_15.append((f"{btag}_BR", tx + bx + P["lg_spring_cx"], ty + pcy - P["lg_rest_half_y"], 180, P["lg_spring_span"], P["lg_spring_t"], P["lg_lip_ext"], z_oled_max))
    for btag, bx in [("ch1", P["sm_offset_x"]), ("ch6", -P["sm_offset_x"])]:
        pcy = P["sm_row_y"] - P["sm_act_off_y"]
        springs_15.append((f"{btag}_TL", tx + bx - P["sm_spring_cx"], ty + pcy + P["sm_rest_half_y"], 0, P["sm_spring_span"], P["sm_spring_t"], P["sm_lip_ext"], z_oled_max))
        springs_15.append((f"{btag}_BR", tx + bx + P["sm_spring_cx"], ty + pcy - P["sm_rest_half_y"], 180, P["sm_spring_span"], P["sm_spring_t"], P["sm_lip_ext"], z_oled_max))
    for btag, bx in [("ch4", P["mn_offset_x"]), ("ch2", -P["mn_offset_x"])]:
        pcy = P["mn_row_y"] - P["mn_act_off_y"]
        springs_15.append((f"{btag}_A", tx + bx + P["mn_spring_a_x"], ty + pcy + P["mn_rest_half_y"], 0, P["mn_spring_span"], P["mn_spring_t"], P["mn_lip_ext"], z_oled_max))
        springs_15.append((f"{btag}_B", tx + bx + P["mn_spring_b_x"], ty + pcy - P["mn_rest_half_y"], 180, P["mn_spring_span"], P["mn_spring_t"], P["mn_lip_ext"], z_oled_max))
    z_mux_max = P["mux_seat_z"] + P["mux_pcb_t_max"]
    springs_15.append(("mux_TL", tx + P["mux_cx"] - P["mux_spring_cx"], ty + P["mux_cy"] + P["mux_rest_half_y"], 0, P["mux_spring_span"], P["mux_spring_t"], P["mux_lip_ext"], z_mux_max))
    springs_15.append(("mux_BR", tx + P["mux_cx"] + P["mux_spring_cx"], ty + P["mux_cy"] - P["mux_rest_half_y"], 180, P["mux_spring_span"], P["mux_spring_t"], P["mux_lip_ext"], z_mux_max))
    z_xiao_max = P["xiao_seat_z"] + P["xiao_pcb_t_max"]
    springs_15.append(("xiao_rear", tx + P["xiao_spring_rest_x"], ty + P["xiao_spring_cy"], -90, P["xiao_spring_span"], P["xiao_spring_t"], P["xiao_lip_ext"], z_xiao_max))

    def local_uv_to_world_rect(cx: float, cy: float, orient: int, u0: float, u1: float, v0: float, v1: float) -> tuple[float, float, float, float]:
        if orient == 0:
            return (cx + u0, cy + v0, cx + u1, cy + v1)
        elif orient == 180:
            return (cx - u1, cy - v1, cx - u0, cy - v0)
        elif orient == -90:
            # rotate -90 deg: x = cx + v, y = cy - u
            return (cx + v0, cy - u1, cx + v1, cy - u0)
        raise ValueError(f"Unsupported spring orientation: {orient}")

    segs_z020 = segs[np.abs(zz - 0.20) < 0.04]
    segs_z120 = segs[np.abs(zz - 1.20) < 0.04]
    segs_gap = segs[(zz >= 1.38) & (zz <= 2.22)]     # All 5 air-gap layers: Layers 7..11 (nozzle Z = 1.40..2.20 mm, slab 1.20..2.20 mm!)
    segs_bridge = segs[np.abs(zz - 2.40) < 0.04]     # Layer 12 (nozzle Z = 2.40 mm, slab 2.20..2.40 mm = first bridge layer!)
    segs_rib = segs[np.abs(zz - 4.00) < 0.04]        # Layer 20 (Z = 4.00 mm mid-beam ribbon & open slot!)
    segs_pad = segs[np.abs(zz - 10.20) < 0.04]       # Layer 51 (Z = 10.20 mm finger-release paddle!)

    spring_gcode_checks: dict[str, dict] = {}
    for sname, scx, scy, sor, span_L, bt, lip_e, z_top_m in springs_15:
        u_half_mid0, u_half_mid1 = 3.20, span_L * 0.5 - 2.40
        # a) Unbroken front skin at Z=0.20 and Z=1.20 beneath both flexing half-spans
        r_skin_l = local_uv_to_world_rect(scx, scy, sor, -u_half_mid1, -u_half_mid0, 0.0, bt + P["spring_slot_back"])
        r_skin_r = local_uv_to_world_rect(scx, scy, sor, +u_half_mid0, +u_half_mid1, 0.0, bt + P["spring_slot_back"])
        sk02 = int(np.sum(segment_intersects_rect(segs_z020, *r_skin_l))) + int(np.sum(segment_intersects_rect(segs_z020, *r_skin_r)))
        sk12 = int(np.sum(segment_intersects_rect(segs_z120, *r_skin_l))) + int(np.sum(segment_intersects_rect(segs_z120, *r_skin_r)))
        assert sk02 >= 4 and sk12 >= 4, f"Spring {sname} missing unbroken front skin at Z=0.20/1.20 ({sk02}/{sk12})!"

        # b) Empty 1.00 mm nominal CAD under-beam air trench across 5 unextruded G-code layers (Layers 7–11, Z_gcode = 1.40..2.20 mm)!
        r_gap_l = local_uv_to_world_rect(scx, scy, sor, -u_half_mid1, -u_half_mid0, 0.05, bt + P["spring_slot_back"] - 0.25)
        r_gap_r = local_uv_to_world_rect(scx, scy, sor, +u_half_mid0, +u_half_mid1, 0.05, bt + P["spring_slot_back"] - 0.25)
        gap_hits = int(np.sum(segment_intersects_rect(segs_gap, *r_gap_l))) + int(np.sum(segment_intersects_rect(segs_gap, *r_gap_r)))
        assert gap_hits == 0, f"Spring {sname} under-beam 5-layer air gap (Z_gcode=1.40..2.20 mm) obstructed by {gap_hits} segments!"

        # c) Continuous anchored Layer 12 (Z_gcode = 2.40 mm, CAD slab Z_cad = 2.20..2.40 mm) first bridge lines in BOTH half-spans AND into both anchor roots!
        r_br_l = local_uv_to_world_rect(scx, scy, sor, -u_half_mid1, -u_half_mid0, 0.05, bt - 0.05)
        r_br_r = local_uv_to_world_rect(scx, scy, sor, +u_half_mid0, +u_half_mid1, 0.05, bt - 0.05)
        r_root_l = local_uv_to_world_rect(scx, scy, sor, -span_L * 0.5 - 0.6, -span_L * 0.5 + 0.6, 0.1, bt + 0.8)
        r_root_r = local_uv_to_world_rect(scx, scy, sor, +span_L * 0.5 - 0.6, +span_L * 0.5 + 0.6, 0.1, bt + 0.8)
        br_l = int(np.sum(segment_intersects_rect(segs_bridge, *r_br_l)))
        br_r = int(np.sum(segment_intersects_rect(segs_bridge, *r_br_r)))
        rt_l = int(np.sum(segment_intersects_rect(segs_bridge, *r_root_l)))
        rt_r = int(np.sum(segment_intersects_rect(segs_bridge, *r_root_r)))
        assert br_l >= 2 and br_r >= 2 and rt_l >= 2 and rt_r >= 2, (
            f"Spring {sname} Z=2.40 mm (slab 2.20..2.40) bridge incomplete: half_L={br_l}, half_R={br_r}, root_L={rt_l}, root_R={rt_r}"
        )

        # d) Solid 2-wall ribbon at Z = 4.00 mm AND 100% open 0.84 mm outward relief slot!
        rib_l = int(np.sum(segment_intersects_rect(segs_rib, *r_br_l)))
        rib_r = int(np.sum(segment_intersects_rect(segs_rib, *r_br_r)))
        v_slot_mid = bt + 0.5 * P["spring_slot_back"]
        r_slot_l = local_uv_to_world_rect(scx, scy, sor, -u_half_mid1, -u_half_mid0, v_slot_mid - 0.12, v_slot_mid + 0.12)
        r_slot_r = local_uv_to_world_rect(scx, scy, sor, +u_half_mid0, +u_half_mid1, v_slot_mid - 0.12, v_slot_mid + 0.12)
        slot_hits = int(np.sum(segment_intersects_rect(segs_rib, *r_slot_l))) + int(np.sum(segment_intersects_rect(segs_rib, *r_slot_r)))
        assert rib_l >= 2 and rib_r >= 2, f"Spring {sname} Z=4.00 mm ribbon missing ({rib_l}, {rib_r})!"
        assert slot_hits == 0, f"Spring {sname} 0.84 mm flex relief slot bridged/closed by {slot_hits} segments!"

        # e) Positive G-code extrusion on retaining lip apex & Z=10.20 mm release paddle
        z_lip_layer = round(math.floor((z_top_m + P["lip_clear_z"] + P["lip_under_dz"] + 0.12) / 0.20) * 0.20, 2)
        segs_lip = segs[np.abs(zz - z_lip_layer) < 0.04]
        r_lip = local_uv_to_world_rect(scx, scy, sor, -0.45, +0.45, -lip_e + 0.05, 0.05)
        lip_hits = int(np.sum(segment_intersects_rect(segs_lip, *r_lip)))
        r_pad = local_uv_to_world_rect(scx, scy, sor, -1.8, +1.8, 0.25, bt + 0.55)
        pad_hits = int(np.sum(segment_intersects_rect(segs_pad, *r_pad)))
        assert lip_hits >= 1, f"Spring {sname} retaining lip at Z={z_lip_layer} mm missing in G-code!"
        assert pad_hits >= 2, f"Spring {sname} finger-release paddle at Z=10.20 mm missing in G-code!"

        spring_gcode_checks[sname] = {
            "front_skin_z020_z120_segments": [sk02, sk12],
            "under_beam_5_layer_air_gap_z140_z220_intrusions": 0,
            "z240_first_bridge_layer_halfspan_and_root_segments": [br_l, br_r, rt_l, rt_r],
            "z400_ribbon_segments": [rib_l, rib_r],
            "z400_flex_slot_intrusions": 0,
            "retaining_lip_layer_z_mm": z_lip_layer,
            "retaining_lip_segments": lip_hits,
            "z1020_release_paddle_segments": pad_hits,
        }

    # 7. Mouth 1.10 mm Ledge 1 & Ledge 2 @ Z = 4.20 mm, 4 tapered Mux pins @ Z = 6.20 mm, & 2 XIAO toe hoods @ Z = 8.60 mm
    segs_z420 = segs[np.abs(zz - 4.20) < 0.04]
    mouth_ledge_checks = {}
    for mtag, mbx in [("ch4", tx + P["mn_offset_x"]), ("ch2", tx - P["mn_offset_x"])]:
        pcy = ty + P["mn_row_y"] - P["mn_act_off_y"]
        l1 = int(np.sum(segment_intersects_rect(segs_z420, mbx + P["mn_ledge1_x0"] + 0.05, pcy - 5.2, mbx + P["mn_ledge1_x1"] - 0.05, pcy + 5.2)))
        l2 = int(np.sum(segment_intersects_rect(segs_z420, mbx + P["mn_ledge2_x0"] + 0.10, pcy - 5.2, mbx + P["mn_ledge2_x0"] + 1.00, pcy + 5.2)))
        assert l1 >= 2 and l2 >= 2, f"Mouth {mtag} bare-FR4 ledges missing at Z=4.20 mm (L1={l1}, L2={l2})!"
        mouth_ledge_checks[mtag] = {"ledge1_z420_segments": l1, "ledge2_z420_segments": l2}

    segs_z620 = segs[np.abs(zz - 6.20) < 0.04]
    mux_pin_hits = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            hx = tx + P["mux_cx"] + sx * P["mux_hole_dx"]
            hy = ty + P["mux_cy"] + sy * P["mux_hole_dy"]
            ph = int(np.sum(segment_intersects_rect(segs_z620, hx - 1.3, hy - 1.3, hx + 1.3, hy + 1.3)))
            assert ph >= 2, f"Mux tapered pin at ({hx},{hy}) missing at Z=6.20 mm!"
            mux_pin_hits.append(ph)

    segs_z860 = segs[np.abs(zz - 8.60) < 0.04]
    xiao_hood_hits = []
    for sy in (-1, 1):
        hy = ty + P["xiao_cy"] + sy * 7.60
        hx0 = tx + P["xiao_usb_edge_x"]
        th = int(np.sum(segment_intersects_rect(segs_z860, hx0 + 0.05, hy - 0.55, hx0 + P["xiao_toe_overlap_x"], hy + 0.55)))
        assert th >= 1, f"XIAO toe hood (sy={sy}) missing at Z=8.60 mm!"
        xiao_hood_hits.append(th)

    return {
        "open_display_windows": window_checks,
        "usb_c_u_channel_intrusions_z6_to_z16": 0,
        "all_15_springs_verified": spring_gcode_checks,
        "mouth_bare_fr4_ledges_z420": mouth_ledge_checks,
        "mux_4_tapered_pins_z620_segments": mux_pin_hits,
        "xiao_2_toe_hoods_z860_segments": xiao_hood_hits,
    }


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

    order_priority = {"Bridge": 4, "Overhang wall": 4, "Outer wall": 3, "Gap infill": 2, "Inner wall": 1}
    if len(vsegs) > 0:
        pri = np.array([order_priority.get(type_names[int(t)], 0) for t in vsegs[:, 6]])
        for p_val in (0, 1, 2, 3, 4):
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
                sdraw.rounded_rectangle((tx_c - 4, ty_c - 2, tx_c + tw + 4, ty_c + th + 2), radius=3, fill="#ffffff", outline=col, width=1)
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
        ("Bridge / Overhang", FEATURE_COLORS["Bridge"]),
        ("Gap infill", FEATURE_COLORS["Gap infill"]),
        ("Solid/Sparse infill", FEATURE_COLORS["Internal solid infill"]),
    ]
    cx = 28
    draw.text((cx, y_top), "G-code ;TYPE: centerline legend:", fill="#0f172a", font=font_leg)
    cx += 210
    for label, col in items:
        draw.line((cx, y_top + 7, cx + 22, y_top + 7), fill=col, width=4)
        draw.text((cx + 28, y_top), label, fill="#1e293b", font=font_leg)
        cx += 28 + len(label) * 7 + 20


def render_onepiece_gcode_sheets(P: dict, segs: np.ndarray, tnames: list[str], metrics: dict, glyph_panels: list[dict]) -> dict[str, dict]:
    font_h1 = load_ttf(20, bold=True)
    font_sub = load_ttf(13, bold=False)
    rendered: dict[str, dict] = {}
    tx, ty = 135.0, 135.0
    fp_box = (tx - 90.0, ty - 106.0, tx + 90.0, ty + 106.0)

    # Sheet 1: verification/u1-layer-preview-onepiece.png (6 key Z layers of the single-piece print)
    W1, H1 = 1680, 1560
    im1 = Image.new("RGB", (W1, H1), "#f1f5f9")
    d1 = ImageDraw.Draw(im1)
    d1.rectangle((0, 0, W1, 72), fill="#0f172a")
    d1.text(
        (26, 12),
        "Snapmaker U1 Saved G-Code Layer Preview — One-Piece X6F R2 (Generic PLA @U1 0.4 nozzle, Textured PEI 65 C)",
        fill="#f8fafc",
        font=font_h1,
    )
    d1.text(
        (26, 43),
        f"Parsed from saved print/u1-sliced/{SAVED_GCODE_3MF_NAME} (1 object, {metrics['layers']} layers, {metrics['filament_g']} g / {metrics['filament_m']} m PLA, {metrics['estimated_time']}, 0 supports, 0 brim; Not printed).",
        fill="#cbd5e1",
        font=font_sub,
    )
    draw_legend_bar(d1, W1, 80)

    panels_1 = [
        (
            "Layer 1 (Z = 0.20 mm) — Unbroken Exterior Front Skin",
            "Continuous Z=0 face (zero front slots or holes); only the 6 beveled windows open.",
            [0.20],
            [],
        ),
        (
            "Layer 10 (Z_gcode = 2.00 mm) — 5 Unextruded Air-Gap Layers",
            "1.00 mm CAD gap (Z_cad=1.20..2.20) = 5 empty layers (Layers 7–11, Z_gcode=1.40..2.20).",
            [2.00],
            [],
        ),
        (
            "Layer 12 (Z_gcode = 2.40 mm) — First Extruded Bridge Pass",
            "First ;TYPE:Overhang wall pass depositing CAD slab Z_cad=2.20..2.40 mm on all 15 springs.",
            [2.40],
            [],
        ),
        (
            "Layer 14 (Z = 2.80 mm) — Floor Labels (X6F R2 & Channel Map)",
            "Raised floor labels extrude cleanly with >=1.15 mm G-code moat isolation.",
            [2.80],
            [
                {"kind": "rect", "rect": (tx + 44.0, ty - 69.0, tx + 68.0, ty - 63.0), "color": "#15803d", "width": 2},
                {"kind": "text", "x": tx + 38.0, "y": ty - 57.0, "text": "X6F R2 ID", "color": "#15803d"},
            ],
        ),
        (
            "Layer 21 (Z = 4.20 mm) — Bare-FR4 Seats & 2-Wall Spring Ribbons",
            "Corner pads, 1.10/2.19 mm mouth ledges & t=0.86 mm spring ribbons + 0.84 mm slots.",
            [4.20],
            [],
        ),
        (
            "Layers 31 & 51 (Z = 6.20 & 10.20 mm) — Lips, Pins & Release Tabs",
            "Retaining lips, 4 tapered Mux pins, open USB-C U-port & 15 finger-release paddles.",
            [6.20, 10.20],
            [{"kind": "text", "x": tx - 84.0, "y": ty - 56.0, "text": "Open USB-C U-port", "color": "#c2410c"}],
        ),
    ]
    for idx, (pt, ps, zs, ovs) in enumerate(panels_1):
        c, r = idx % 3, idx // 3
        px0 = 22 + c * 548
        py0 = 108 + r * 716
        draw_gcode_layer_panel(im1, d1, (px0, py0, px0 + 534, py0 + 700), pt, ps, segs, tnames, zs, fp_box, ovs, line_w=1)

    out1 = VERIFY_DIR / "u1-layer-preview-onepiece.png"
    im1.save(out1, optimize=True)
    rendered[out1.name] = {"file": f"verification/{out1.name}", "sha256": sha256_file(out1), "dimensions_px": [W1, H1]}
    print(f"  [RENDER PASS] Wrote {out1.relative_to(REPO_ROOT)}")

    # Sheet 2: verification/u1-layer-preview-springs-and-lips.png (4 zoomed spring/bridge/lip/pin/hood G-code panels)
    W2, H2 = 1680, 1220
    im2 = Image.new("RGB", (W2, H2), "#f1f5f9")
    d2 = ImageDraw.Draw(im2)
    d2.rectangle((0, 0, W2, 72), fill="#0f172a")
    d2.text(
        (26, 12),
        "Snapmaker U1 Saved G-Code Closeups — Spring Air Trenches, Anchored Bridges, Lips, Mux Pins & XIAO Hoods",
        fill="#f8fafc",
        font=font_h1,
    )
    d2.text(
        (26, 43),
        "Actual nozzle centerlines from saved 1-object .gcode.3mf: 5 unextruded air-gap layers (Z_gcode=1.40..2.20), Layer 12 (Z_gcode=2.40) first bridge pass, open 0.84 mm slots & lips (Not printed).",
        fill="#cbd5e1",
        font=font_sub,
    )
    draw_legend_bar(d2, W2, 80)

    sm_bx, sm_pcy = tx + P["sm_offset_x"], ty + P["sm_row_y"] - P["sm_act_off_y"]
    mn_bx, mn_pcx, mn_pcy = tx + P["mn_offset_x"], tx + P["mn_offset_x"] - P["mn_act_off_x"], ty + P["mn_row_y"] - P["mn_act_off_y"]

    # Panel A: CH1 Bottom-Right Spring @ Layer 10 (Z_gcode = 2.00 mm Empty Air Trench) vs Layer 12 (Z_gcode = 2.40 mm First Bridge Pass!)
    spr_cx = sm_bx + P["sm_spring_cx"]
    spr_cy = sm_pcy - P["sm_rest_half_y"]
    d2.rounded_rectangle((22, 108, 828, 650), radius=8, fill="#ffffff", outline="#cbd5e1", width=2)
    d2.text((36, 116), f"A. CH1 {P['sm_spring_span']:.1f} mm Spring: 5-Layer Air Gap (Z_gcode=2.00) vs First Bridge Pass (Layer 12, Z_gcode=2.40)", fill="#0f172a", font=load_ttf(14, bold=True))
    d2.text((36, 136), "1.00 mm CAD gap (Z_cad=1.20..2.20) = 5 empty G-code layers (Layers 7–11, Z_gcode=1.40..2.20); Layer 12 (Z_gcode=2.40) bridges slab 2.20–2.40 mm.", fill="#475569", font=load_ttf(11, bold=False))
    spr_bbox = (spr_cx - 21.2, spr_cy - 4.5, spr_cx + 21.2, spr_cy + 2.5)
    draw_gcode_layer_panel(
        im2, d2, (36, 162, 814, 396),
        "Layer 10 (Z_gcode = 2.00 mm) — Empty 5-Layer Air Trench (Layers 7–11, Z_gcode=1.40..2.20 mm)",
        f"Zero segments inside cavity [u in -{0.5*P['sm_spring_span']:.1f}..+{0.5*P['sm_spring_span']:.1f} mm] across all 5 unextruded 0.20 mm layers.",
        segs, tnames, [2.00], spr_bbox,
        [{"kind": "text", "x": spr_cx - 9.0, "y": spr_cy - 1.0, "text": "0 extrusions across 5 layers (Z_gcode 1.40..2.20)", "color": "#15803d"}],
        line_w=2,
    )
    draw_gcode_layer_panel(
        im2, d2, (36, 406, 814, 638),
        "Layer 12 (Z_gcode = 2.40 mm, CAD slab 2.20–2.40 mm) — First Extruded ;TYPE:Overhang wall Bridge Pass",
        "Continuous straight nozzle lines span anchor-to-anchor with outward R=1.20 mm root fillets & open 0.84 mm slot.",
        segs, tnames, [2.40], spr_bbox,
        [{"kind": "text", "x": spr_cx - 8.5, "y": spr_cy - 2.3, "text": "Open 0.84 mm outward relief slot", "color": "#0284c7"}],
        line_w=2,
    )

    # Panel B: CH4 0.91" Mouth Bay @ Z = 4.20 mm (Seats & Ribbons) + Z = 6.20 mm (Lips Over Bare-FR4 Ledges!)
    mouth_ovs = [
        {"kind": "rect", "rect": (mn_pcx - 19.0, mn_pcy - 6.0, mn_pcx + 19.0, mn_pcy + 6.0), "color": "#1d4ed8", "width": 2},
        {"kind": "rect", "rect": (mn_pcx + 1.0 - 15.20, mn_pcy - 0.08 - 5.85, mn_pcx + 1.0 + 15.20, mn_pcy - 0.08 + 5.85), "color": "#be185d", "width": 2},
        {"kind": "rect", "rect": (mn_pcx + 15.95, mn_pcy - 5.3, mn_pcx + 17.45, mn_pcy + 4.1), "color": "#b45309", "width": 2},
        {"kind": "text", "x": mn_bx - 18.5, "y": mn_pcy + 9.2, "text": "Spring A Lip over Ledge 1 (1.10 mm)", "color": "#15803d"},
        {"kind": "text", "x": mn_bx - 6.0, "y": mn_pcy - 9.2, "text": "Widened 13.6 mm Y Glass Pocket (pink=30.4x11.7 glass)", "color": "#be185d"},
        {"kind": "text", "x": mn_bx + 8.5, "y": mn_pcy + 9.2, "text": "Spring B Lip over Ledge 2 (clears FPC)", "color": "#b45309"},
    ]
    draw_gcode_layer_panel(
        im2, d2, (852, 108, 1658, 650),
        "B. CH4 0.91\" Mouth Bay @ Z = 4.20 & 6.20 mm (Bare-FR4 Ledges, Ribbons & Retaining Lips)",
        f"1.10 mm Ledge 1 & 2.19 mm Ledge 2 + {P['mn_lip_ext']:.2f} mm retaining lips clear 30.4x11.7 max glass (pink) & +17.45 FPC (amber).",
        segs, tnames, [4.20, 6.20],
        (mn_bx - 22.0, mn_pcy - 12.0, mn_bx + 40.0, mn_pcy + 12.0),
        mouth_ovs,
        line_w=2,
    )

    # Panel C: SparkFun Mux Top-Left Spring & Tapered Pins @ Z = 6.20 & 7.80 mm (Showing J3 Corridor Unobstructed!)
    mux_x, mux_y = tx + P["mux_cx"], ty + P["mux_cy"]
    mux_ovs = [
        {"kind": "rect", "rect": (mux_x - 3.20, mux_y + 22.575, mux_x + 3.20, mux_y + 22.575 + 14.50), "color": "#15803d", "width": 2},
        {"kind": "circle", "cx": mux_x - P["mux_hole_dx"], "cy": mux_y + P["mux_hole_dy"], "r": 1.651, "color": "#1d4ed8", "width": 2},
        {"kind": "circle", "cx": mux_x + P["mux_hole_dx"], "cy": mux_y + P["mux_hole_dy"], "r": 1.651, "color": "#1d4ed8", "width": 2},
        {"kind": "text", "x": mux_x - 3.0, "y": mux_y + 34.5, "text": "Upper MAIN J3 Corridor (Z>=7.05 clear!)", "color": "#15803d"},
        {"kind": "text", "x": mux_x - 29.0, "y": mux_y + 34.5, "text": f"Mux {P['mux_spring_span']:.1f} mm Spring + Lip @ X=-14.2", "color": "#c2410c"},
    ]
    draw_gcode_layer_panel(
        im2, d2, (22, 666, 828, 1204),
        f"C. Mux Upper Pins & {P['mux_spring_span']:.1f} mm Spring @ Z = 6.20 & 7.80 mm (J3 Corridor Clear)",
        "Tapered locating pins (Z=6.20) inside Ø3.30 holes; +X anchor ends at Z=6.75 mm below J3's Z>=7.05 mm corridor!",
        segs, tnames, [6.20, 7.80],
        (mux_x - 35.0, mux_y + 18.0, mux_x + 21.0, mux_y + 38.5),
        mux_ovs,
        line_w=2,
    )

    # Panel D: XIAO Tilt-Relieved Bare-Corner Toe Hoods + Rear +X Spring @ Z = 6.20 & 8.60 mm
    xx0, xcy = tx + P["xiao_usb_edge_x"], ty + P["xiao_cy"]
    xiao_ovs = [
        {"kind": "rect", "rect": (xx0, xcy - 8.89, xx0 + 20.955, xcy + 8.89), "color": "#1d4ed8", "width": 2},
        {"kind": "text", "x": xx0 - 2.5, "y": xcy + 13.0, "text": "2x Bare-Corner Tilt-Relieved Toe Hoods (Z=8.60)", "color": "#c2410c"},
        {"kind": "text", "x": xx0 + 13.0, "y": xcy - 13.5, "text": f"Rear +X {P['xiao_spring_span']:.1f} mm Spring & Lip", "color": "#15803d"},
    ]
    draw_gcode_layer_panel(
        im2, d2, (852, 666, 1658, 1204),
        "D. XIAO Cradle Rails, USB-C U-Channel, Tilt-Relieved Toe Hoods & Rear Spring",
        "Layers Z=6.20 (rails) & Z=8.60 (0.76 mm bare-corner toe hoods + rear +X retaining lip; USB-C U-port open at left).",
        segs, tnames, [6.20, 8.60],
        (xx0 - 4.5, xcy - 18.5, xx0 + 27.5, xcy + 19.5),
        xiao_ovs,
        line_w=2,
    )

    out2 = VERIFY_DIR / "u1-layer-preview-springs-and-lips.png"
    im2.save(out2, optimize=True)
    rendered[out2.name] = {"file": f"verification/{out2.name}", "sha256": sha256_file(out2), "dimensions_px": [W2, H2]}
    print(f"  [RENDER PASS] Wrote {out2.relative_to(REPO_ROOT)}")

    # Sheet 3: verification/glyph-toolpaths-snapmaker_u1.png (All 8 floor labels at raised Z=2.60..3.00 mm layers)
    cols = 2
    rows = (len(glyph_panels) + cols - 1) // cols
    W3, H3 = 1600, 96 + rows * 204
    im3 = Image.new("RGB", (W3, H3), "#f8fafc")
    d3 = ImageDraw.Draw(im3)
    d3.rectangle((0, 0, W3, 68), fill="#0f172a")
    d3.text(
        (28, 13),
        "Snapmaker U1 — Sliced G-Code Nozzle Centerlines at Label-Only Raised Z Layers (X6F R2)",
        fill="#f8fafc",
        font=font_h1,
    )
    d3.text(
        (28, 43),
        "Actual G-code extrusion centerlines parsed from saved Generic PLA @U1 .gcode.3mf (Z=2.60–3.00 mm, >=1.15 mm G-code moat; Not printed).",
        fill="#cbd5e1",
        font=font_sub,
    )
    font_pt = load_ttf(15, bold=True)
    for idx, p in enumerate(glyph_panels):
        col, row = idx % cols, idx // cols
        x0 = 26 + col * 782
        y0 = 84 + row * 198
        x1, y1 = x0 + 762, y0 + 184
        d3.rounded_rectangle((x0, y0, x1, y1), radius=8, fill="#ffffff", outline="#cbd5e1", width=2)
        d3.text((x0 + 14, y0 + 10), p["title"], fill="#0f172a", font=font_pt)
        d3.text((x0 + 14, y0 + 31), p["subtitle"], fill="#475569", font=font_sub)

        paths = p["paths"]
        pts = paths[:, :4].reshape(-1, 2)
        xmin, ymin = pts.min(axis=0)
        xmax, ymax = pts.max(axis=0)
        span_x, span_y = max(xmax - xmin, 0.5), max(ymax - ymin, 0.5)
        box_w, box_h = 724.0, 112.0
        scale = min(box_w / span_x, box_h / span_y)
        ox = x0 + 19.0 + 0.5 * (box_w - span_x * scale)
        oy = y0 + 56.0 + 0.5 * (box_h - span_y * scale)
        z_unique = sorted({round(float(z), 2) for z in paths[:, 4]})
        palette = ["#0369a1", "#0284c7", "#0f766e", "#1d4ed8"]
        for (ax, ay, bx, by_pt), zv in zip(paths[:, :4], paths[:, 4]):
            z_idx = z_unique.index(round(float(zv), 2))
            col_hex = palette[min(z_idx, len(palette) - 1)]
            d3.line(
                (ox + (ax - xmin) * scale, oy + (ymax - ay) * scale, ox + (bx - xmin) * scale, oy + (ymax - by_pt) * scale),
                fill=col_hex,
                width=2,
            )

    out3 = VERIFY_DIR / "glyph-toolpaths-snapmaker_u1.png"
    im3.save(out3, optimize=True)
    rendered[out3.name] = {"file": f"verification/{out3.name}", "sha256": sha256_file(out3), "dimensions_px": [W3, H3]}
    print(f"  [RENDER PASS] Wrote {out3.relative_to(REPO_ROOT)}")

    return rendered


def main() -> None:
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)
    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)
    if not ORCA_BIN.exists():
        raise FileNotFoundError(f"Required Snapmaker Orca CLI binary missing: {ORCA_BIN}")

    geom_doc = json.loads(GEOM_JSON.read_text(encoding="utf-8"))
    params_doc = json.loads(PARAMS_PATH.read_text(encoding="utf-8"))
    P = params_doc["scad_authoritative_scalars_mm"]

    # 1. Build 1-object portable Open3MF plate
    portable_3mf_path = PRINT_DIR / PORTABLE_3MF_NAME
    portable_meta = build_single_object_3mf(portable_3mf_path, PRINT_DIR / STL_NAME, 135.0, 135.0)
    assert portable_meta["object_count"] == 1
    print(
        f"[PASS] Built single-object portable {PORTABLE_3MF_NAME}: objects={portable_meta['object_count']}, "
        f"bounds={portable_meta['plate_bounds_min_mm']}..{portable_meta['plate_bounds_max_mm']} mm"
    )

    # 2. Slice with installed Snapmaker_Orca CLI (Generic PLA @U1 0.4 nozzle, Textured PEI 65 C) & save native .gcode.3mf
    saved_u1_path = U1_SLICED_DIR / SAVED_GCODE_3MF_NAME
    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        clean_datadir = tmp / "isolated_orca_datadir"
        clean_datadir.mkdir(parents=True, exist_ok=True)

        ver_res = subprocess.run([str(ORCA_BIN), "--datadir", str(clean_datadir), "--help"], cwd=tmp, capture_output=True, text=True)
        banner = next(
            (ln.strip().rstrip(":") for ln in (ver_res.stdout + ver_res.stderr).splitlines() if "Orca" in ln),
            ORCA_BIN.name,
        )
        print(f"Running Snapmaker_Orca ({banner}) with {U1_FILAMENT_NAME}...")

        mach_flat, mach_chain = flatten_profile_chain(U1_ROOT, "machine", U1_MACHINE_NAME)
        bed_type = str(mach_flat.get("default_bed_type", "Textured PEI Plate"))
        mach_flat["curr_bed_type"] = bed_type

        proc_raw, proc_chain = flatten_profile_chain(U1_ROOT, "process", U1_PROCESS_NAME)
        proc_flat = apply_standard_0p20_4wall_overrides(proc_raw, bed_type)
        fil_flat, fil_chain = flatten_profile_chain(U1_ROOT, "filament", U1_FILAMENT_NAME)

        mach_f = tmp / "u1_machine.json"
        proc_f = tmp / "u1_process.json"
        fil_f = tmp / "u1_filament.json"
        mach_f.write_text(json.dumps(mach_flat, indent=2), encoding="utf-8")
        proc_f.write_text(json.dumps(proc_flat, indent=2), encoding="utf-8")
        fil_f.write_text(json.dumps(fil_flat, indent=2), encoding="utf-8")

        sub_out = tmp / "slice_onepiece"
        sub_out.mkdir(parents=True, exist_ok=True)
        shutil.copy2(portable_3mf_path, sub_out / PORTABLE_3MF_NAME)

        cmd = [
            str(ORCA_BIN),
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
            SAVED_GCODE_3MF_NAME,
            PORTABLE_3MF_NAME,
        ]
        res = subprocess.run(cmd, cwd=sub_out, capture_output=True, text=True)
        exported_3mf = sub_out / SAVED_GCODE_3MF_NAME
        if res.returncode != 0 or not exported_3mf.exists():
            raise RuntimeError(f"Snapmaker_Orca --export-3mf failed:\n{res.stderr[-800:]}\n{res.stdout[-800:]}")
        shutil.copy2(exported_3mf, saved_u1_path)

        privacy_audit = audit_and_sanitize_gcode_3mf(saved_u1_path)

        info_res = subprocess.run(
            [str(ORCA_BIN), "--datadir", str(clean_datadir), "--info", saved_u1_path.name],
            cwd=U1_SLICED_DIR,
            capture_output=True,
            text=True,
        )
        assert info_res.returncode == 0, f"Snapmaker_Orca --info rejected saved {SAVED_GCODE_3MF_NAME}: {info_res.stderr}"

    # 3. Read back & parse SOLELY from the saved print/u1-sliced/xiao-six-screen-onepiece-u1-generic-pla.gcode.3mf on disk!
    with zipfile.ZipFile(saved_u1_path, "r") as zf_saved:
        saved_gcode_txt = zf_saved.read("Metadata/plate_1.gcode").decode("utf-8", errors="replace")
        plate_json = json.loads(zf_saved.read("Metadata/plate_1.json").decode("utf-8"))
        proj_cfg = json.loads(zf_saved.read("Metadata/project_settings.config").decode("utf-8"))
        slice_xml = ET.fromstring(zf_saved.read("Metadata/slice_info.config").decode("utf-8"))

    bbox_objs = plate_json.get("bbox_objects", [])
    bbox_all = [round(float(x), 2) for x in plate_json.get("bbox_all", [])]
    assert len(bbox_objs) == 1, f"Expected EXACTLY 1 sliced object in saved .gcode.3mf, got {len(bbox_objs)}!"
    assert bbox_all[0] >= 10.0 and bbox_all[1] >= 10.0 and bbox_all[2] <= 260.0 and bbox_all[3] <= 260.0
    assert proj_cfg.get("curr_bed_type") == bed_type
    assert proj_cfg.get("filament_settings_id") == [U1_FILAMENT_NAME]
    assert proj_cfg.get("printer_settings_id") == U1_MACHINE_NAME
    assert proj_cfg.get("print_settings_id") == U1_PROCESS_NAME

    plate_el = slice_xml.find("plate")
    slice_meta_kv = {m.attrib["key"]: m.attrib["value"] for m in (plate_el.findall("metadata") if plate_el is not None else [])}
    slice_warnings = [w.attrib.get("msg", "") for w in (plate_el.findall("warning") if plate_el is not None else [])]
    assert slice_meta_kv.get("support_used") == "false"
    assert slice_meta_kv.get("outside") == "false"

    metrics, segs, tnames = parse_gcode_text_and_segments(saved_gcode_txt, SAVED_GCODE_3MF_NAME)
    print(
        f"[SAVED U1 PASS] {SAVED_GCODE_3MF_NAME} | objs={len(bbox_objs)} | layers={metrics['layers']} | "
        f"{metrics['filament_g']} g ({metrics['filament_m']} m) PLA | {metrics['estimated_time']} | warnings={slice_warnings}"
    )

    # 4. Verify all 15 springs (skin, 5-layer air trench Z_gcode=1.40..2.20, Layer 12 Z_gcode=2.40 bridge, Z=4.00 ribbon/slot, lip, paddle), windows, ledges, pins, hoods & labels!
    feature_checks = verify_onepiece_saved_gcode_features(P, segs, tnames, 135.0, 135.0)
    char_res, moat_res, glyph_panels = verify_floor_glyphs_and_moats(geom_doc["character_bboxes_mm"], segs, tnames, 135.0, 135.0, 1.15)
    print(
        f"[PASS] Saved G-code structural audit passed: 6 open windows, unbroken front skin (Z_gcode=0.20..1.20 mm), "
        f"15 empty 5-layer under-beam air gaps (Layers 7–11, Z_gcode=1.40..2.20 mm for 1.00 mm CAD gap Z_cad=1.20..2.20 mm), "
        f"15 anchored Layer 12 (Z_gcode=2.40 mm, CAD slab 2.20..2.40 mm) bridges, 15 open 0.84 mm flex slots, "
        f"15 lips/paddles, 4 Mux pins, 2 XIAO hoods, & {len(char_res)} moat-isolated characters!"
    )

    # 5. Render actual G-code nozzle centerline inspection sheets
    rendered_sheets = render_onepiece_gcode_sheets(P, segs, tnames, metrics, glyph_panels)

    # 6. Write print/u1-sliced/u1-sliced-manifest.json and verification/slicer-verification.json
    now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    profile_summary = {
        "machine_profile": U1_MACHINE_NAME,
        "process_profile": U1_PROCESS_NAME,
        "filament_profile": U1_FILAMENT_NAME,
        "filament_setting_id": fil_flat.get("setting_id"),
        "filament_spool_qualification_note": "Uses installed stock 'Generic PLA @U1 0.4 nozzle' profile (conservative 12 mm3/s max volumetric speed, 220 C nozzle, 65 C Textured PEI Plate); owner's physical PLA spool brand has NOT been observed or calibrated.",
        "resolved_build_plate_type": bed_type,
        "stock_advisory_note": "Stock Snapmaker_Orca records informational warning 1000C001 ('bed_temperature_too_high_than_filament': 65 C Textured PEI bed > 45 C PLA vitrification threshold); preserved unmodified from stock Generic PLA @U1 profile.",
        "nozzle_diameter_mm": 0.4,
        "layer_height_mm": 0.2,
        "initial_layer_height_mm": 0.2,
        "wall_loops": 4,
        "sparse_infill_density": "20%",
        "nozzle_temperature_c": int(fil_flat["nozzle_temperature"][0]),
        "textured_pei_plate_temp_c": int(fil_flat["textured_plate_temp"][0]),
        "filament_max_volumetric_speed_mm3_s": float(fil_flat["filament_max_volumetric_speed"][0]),
        "orientation": "single_piece_flat_on_z0_exterior_face_down_open_back_up",
        "supports": False,
        "brim": False,
    }

    saved_entry = {
        "saved_file": f"print/u1-sliced/{SAVED_GCODE_3MF_NAME}",
        "sha256": sha256_file(saved_u1_path),
        "bytes": saved_u1_path.stat().st_size,
        "container_format": "Snapmaker_Orca native sliced .gcode.3mf (Open3MF + Metadata/plate_1.gcode + MD5 + project_settings.config + slice_info.config)",
        "source_portable_geometry_3mf": portable_meta["file"],
        "source_portable_geometry_3mf_sha256": portable_meta["sha256"],
        "placed_object_count": len(bbox_objs),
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

    u1_manifest = {
        "generated_at_utc": now_utc,
        "project": "xiao-six-screen-faceplate-r2-one-piece",
        "part_revision": "R2",
        "printed_part_count": 1,
        "loose_fasteners_or_clamps": 0,
        "physical_status": "not_tested_unprinted",
        "printer_actions": "NONE (zero printer/network upload or job start)",
        "source_hashes": {
            "cad/xiao_six_screen_onepiece.scad": sha256_file(SCAD_PATH),
            "cad/parameters.json": sha256_file(PARAMS_PATH),
            "print/xiao_six_screen_onepiece.stl": geom_doc["mesh_verification"]["sha256"],
            "verification/geometry-verification.json": sha256_file(GEOM_JSON),
        },
        "slicer_cli": banner,
        "profile_inheritance_chains": {
            "machine": mach_chain,
            "process": proc_chain,
            "filament": fil_chain,
        },
        "effective_slice_settings": profile_summary,
        "plates": {SAVED_GCODE_3MF_NAME: saved_entry},
    }

    slicer_report = {
        "generated_at_utc": now_utc,
        "verification_scope": "headless_snapmaker_u1_single_object_generic_pla_slicing_and_saved_gcode_3mf_readback_unprinted",
        "part_revision": "R2",
        "printed_part_count": 1,
        "physical_status": "not_tested_unprinted",
        "nominal_cad_under_beam_air_gap_mm": {"z_cad_range_mm": [1.20, 2.20], "nominal_height_mm": 1.00, "beam_underside_z_cad_mm": 2.20},
        "saved_gcode_under_beam_bridge_layers": {
            "front_skin_top_layer": {"layer_index": 6, "z_gcode_mm": 1.20},
            "unextruded_air_gap_layers": {"layer_indices": [7, 8, 9, 10, 11], "count": 5, "z_gcode_list_mm": [1.40, 1.60, 1.80, 2.00, 2.20]},
            "first_extruded_bridge_layer": {"layer_index": 12, "z_gcode_mm": 2.40, "gcode_feature_type": "Overhang wall", "deposited_cad_slab_z_mm": [2.20, 2.40]},
        },
        "bridge_freedom_qualification_note": (
            "Saved G-code confirms zero extruded toolpaths across all 5 unextruded 0.20 mm G-code layers (Layers 7–11, "
            "Z_gcode=1.40..2.20 mm, corresponding to the 1.00 mm nominal CAD air gap Z_cad=1.20..2.20 mm beneath the "
            "Z_cad=2.20 mm beam underside), followed by the first anchored ;TYPE:Overhang wall bridge pass at Layer 12 "
            "(Z_gcode=2.40 mm, depositing nominal CAD slab Z_cad=2.20..2.40 mm) across all 15 straight 31.8–33.2 mm free "
            "bridge spans (34.2–35.6 mm center-to-center spans); physical bridge sag, stringing, and free spring flexure "
            "remain a first-print inspection gate (Not tested)."
        ),
        "portable_geometry_only_3mf_plate": portable_meta,
        "saved_machine_specific_u1_plate": saved_entry,
        "effective_slice_settings": profile_summary,
        "gcode_metrics": metrics,
        "saved_gcode_structural_and_spring_checks": feature_checks,
        "floor_label_character_checks": {
            "verified_character_count": len(char_res),
            "characters": char_res,
            "moat_isolation_checks": moat_res,
        },
        "rendered_gcode_preview_sheets": rendered_sheets,
    }

    home_prefix = "/" + "Users/"
    m_txt = json.dumps(u1_manifest, indent=2) + "\n"
    s_txt = json.dumps(slicer_report, indent=2) + "\n"
    assert home_prefix not in m_txt and home_prefix not in s_txt, "Private home path leaked into JSON report!"

    (U1_SLICED_DIR / "u1-sliced-manifest.json").write_text(m_txt, encoding="utf-8")
    (VERIFY_DIR / "slicer-verification.json").write_text(s_txt, encoding="utf-8")
    print("[DONE] Wrote print/u1-sliced/u1-sliced-manifest.json and verification/slicer-verification.json.")


if __name__ == "__main__":
    main()
