#!/usr/bin/env python3
"""Generate A1-mini + U1 compatible Open3MF plates and verify dual-printer slicing & R2 letter toolpaths."""

from __future__ import annotations

import hashlib
import io
import json
import re
import subprocess
import tempfile
import zipfile
from collections import defaultdict
from pathlib import Path

import numpy as np
import trimesh

REV_DIR = Path(__file__).resolve().parent.parent
MOD_DIR = REV_DIR.parent.parent
WORK_ROOT = MOD_DIR.parents[2]
PRINT_V02 = REV_DIR / "print"
VERIFY_V02 = REV_DIR / "verification"
PART_IDS_JSON = REV_DIR / "part-ids.json"
GEOM_V02_JSON = VERIFY_V02 / "geometry-verification.json"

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
    ("coupon_substrate_3x3", "coupon_substrate_3x3.stl"),
    ("coupon_foot_T1", "coupon_foot_T1_tight.stl"),
    ("coupon_foot_T2", "coupon_foot_T2_nominal.stl"),
    ("coupon_foot_T3", "coupon_foot_T3_loose.stl"),
    ("modmount_clip", "modmount_clip.stl"),
    ("duplo_comparator_base_2x2", "duplo_comparator_base_2x2.stl"),
    ("duplo_comparator_plate_2x2", "duplo_comparator_plate_2x2.stl"),
    ("section_retromini_staggered", "section_retromini_staggered.stl"),
    ("section_dithercam_rear_sole", "section_dithercam_rear_sole.stl"),
    ("carrier_imu_4503", "carrier_imu_4503.stl"),
    ("carrier_haptic_rob17590", "carrier_haptic_rob17590.stl"),
    ("carrier_pressure_blank_open", "carrier_pressure_blank_open.stl"),
]

# Pre-arranged non-overlapping coordinates inside [22..150] x [22..148] mm:
# Fits BOTH Bambu Lab A1 mini (180x180 mm) AND Snapmaker U1 (270x270 mm) with --arrange 0!
PLATES_3MF = {
    "first-print-coupons-v02.3mf": [
        ("coupon_substrate_3x3", "coupon_substrate_3x3.stl", 38.0, 38.0),
        ("coupon_foot_T1", "coupon_foot_T1_tight.stl", 74.0, 38.0),
        ("coupon_foot_T2", "coupon_foot_T2_nominal.stl", 106.0, 38.0),
        ("coupon_foot_T3", "coupon_foot_T3_loose.stl", 138.0, 38.0),
        ("modmount_clip", "modmount_clip.stl", 42.0, 82.0),
        ("modmount_clip", "modmount_clip.stl", 88.0, 82.0),
        ("modmount_clip", "modmount_clip.stl", 134.0, 82.0),
        ("duplo_comparator_base_2x2", "duplo_comparator_base_2x2.stl", 64.0, 132.0),
        ("duplo_comparator_plate_2x2", "duplo_comparator_plate_2x2.stl", 114.0, 132.0),
    ],
    "case-section-coupons-v02.3mf": [
        ("section_retromini_staggered", "section_retromini_staggered.stl", 90.0, 66.0),
        ("section_dithercam_rear_sole", "section_dithercam_rear_sole.stl", 90.0, 126.0),
    ],
    "candidate-carriers-v02.3mf": [
        ("carrier_imu_4503", "carrier_imu_4503.stl", 46.0, 66.0),
        ("carrier_haptic_rob17590", "carrier_haptic_rob17590.stl", 90.0, 66.0),
        ("carrier_pressure_blank_open", "carrier_pressure_blank_open.stl", 134.0, 66.0),
        ("modmount_clip", "modmount_clip.stl", 46.0, 118.0),
        ("modmount_clip", "modmount_clip.stl", 90.0, 118.0),
        ("modmount_clip", "modmount_clip.stl", 134.0, 118.0),
    ],
}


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
        tm = trimesh.load_mesh(PRINT_V02 / stl_name)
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

    # Verify zero XY bounding-box overlap among objects on the plate (min >= 4.0 mm clearance)
    for i in range(len(part_boxes_2d)):
        _, ax0, ay0, ax1, ay1 = part_boxes_2d[i]
        for j in range(i + 1, len(part_boxes_2d)):
            _, bx0, by0, bx1, by1 = part_boxes_2d[j]
            sep_x = max(0.0, max(bx0 - ax1, ax0 - bx1))
            sep_y = max(0.0, max(by0 - ay1, ay0 - by1))
            assert max(sep_x, sep_y) >= 4.0, f"Objects {i+1} and {j+1} too close on {out_path.name}"

    lines.append("  </resources>")
    lines.append("  <build>")
    for obj_id, (_, _, tx, ty) in enumerate(placements, start=1):
        lines.append(f'    <item objectid="{obj_id}" transform="1 0 0 0 1 0 0 0 1 {tx:.3f} {ty:.3f} 0.000"/>')
    lines.append("  </build>")
    lines.append("</model>\n")
    model_xml = "\n".join(lines)

    fixed_dt = (2026, 12, 3, 12, 0, 0)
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
    assert pmin[0] >= 18.0 and pmax[0] <= 165.0, f"{out_path.name} X bounds outside A1 mini safe zone: {pmin[0]}..{pmax[0]}"
    assert pmin[1] >= 18.0 and pmax[1] <= 165.0, f"{out_path.name} Y bounds outside A1 mini safe zone: {pmin[1]}..{pmax[1]}"

    return {
        "file": f"revisions/v0.2/print/{out_path.name}",
        "sha256": sha256_file(out_path),
        "bytes": out_path.stat().st_size,
        "object_count": len(placements),
        "fits_bambu_a1_mini_180x180": True,
        "fits_snapmaker_u1_270x270": True,
        "plate_bounds_min_mm": [round(float(x), 2) for x in pmin],
        "plate_bounds_max_mm": [round(float(x), 2) for x in pmax],
        "archive_entries": ["[Content_Types].xml", "_rels/.rels", "3D/3dmodel.model"],
        "contains_gcode_or_machine_credentials": False,
    }


X_RE = re.compile(r"\bX([-+]?\d*\.?\d+)")
Y_RE = re.compile(r"\bY([-+]?\d*\.?\d+)")
Z_RE = re.compile(r"\bZ([-+]?\d*\.?\d+)")
E_RE = re.compile(r"\bE([-+]?\d*\.?\d+)")


def parse_gcode_and_segments(gcode_path: Path) -> tuple[dict, np.ndarray, list[str]]:
    """Parse summary metrics and return array of extruded segments (x0, y0, x1, y1, z, e, type_idx)."""
    text = gcode_path.read_text(encoding="utf-8", errors="replace")
    total_layers = 0
    max_z = 0.0
    filament_g = 0.0
    est_time = ""

    type_extrusion_e: dict[str, float] = defaultdict(float)
    type_blocks: dict[str, int] = defaultdict(int)
    cur_type = "Unknown"
    in_exec = False
    in_machine_macro = False
    rel_e = True
    last_abs_e = 0.0

    cx, cy, cz = 0.0, 0.0, 0.0
    type_names: list[str] = []
    type_to_idx: dict[str, int] = {}
    segs: list[tuple[float, float, float, float, float, float, int]] = []

    def _tidx(tname: str) -> int:
        if tname not in type_to_idx:
            type_to_idx[tname] = len(type_names)
            type_names.append(tname)
        return type_to_idx[tname]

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
                        segs.append((cx, cy, nx, ny, nz, de, _tidx(cur_type)))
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
        "feature_block_counts": dict(sorted(type_blocks.items())),
    }
    arr = np.asarray(segs, dtype=np.float64) if segs else np.zeros((0, 7), dtype=np.float64)
    return metrics, arr, type_names


def verify_part_letter_toolpaths(
    part_id: str,
    mesh_info: dict,
    segs: np.ndarray,
    type_names: list[str],
    tx: float,
    ty: float,
    slicer_tag: str,
) -> dict:
    """Verify every character of the part's R2 short code has extruded G-code segments inside its 3D bbox."""
    assert len(segs) > 0, f"{slicer_tag}/{part_id}: empty segment table"
    outer_idx = type_names.index("Outer wall")

    mid_x = 0.5 * (segs[:, 0] + segs[:, 2])
    mid_y = 0.5 * (segs[:, 1] + segs[:, 3])
    zz = segs[:, 4]
    ee = segs[:, 5]
    tt = segs[:, 6].astype(np.int64)

    char_boxes = mesh_info["character_bboxes_mm"]
    short_code = mesh_info["short_code"]
    mode = "debossed" if part_id in ("duplo_comparator_base_2x2", "section_dithercam_rear_sole") else "embossed"

    per_char_results = []
    total_label_e = 0.0
    total_label_segs = 0
    preview_mask = np.zeros(len(segs), dtype=bool)

    for cb in char_boxes:
        bmin = cb["bbox_min_mm"]
        bmax = cb["bbox_max_mm"]

        if part_id == "section_dithercam_rear_sole":
            # Vertical +Y face debossed -0.40 mm (local Y in [4.10, 4.50] -> outer wall nozzle center steps inward to ~3.88..4.15)
            x0, x1 = bmin[0] + tx - 0.15, bmax[0] + tx + 0.15
            y0, y1 = 3.70 + ty, 4.22 + ty
            z0, z1 = bmin[2] + 0.15, bmax[2] - 0.15
            mask = (
                (mid_x >= x0)
                & (mid_x <= x1)
                & (mid_y >= y0)
                & (mid_y <= y1)
                & (zz >= z0)
                & (zz <= z1)
                & (tt == outer_idx)
            )
        elif part_id == "duplo_comparator_base_2x2":
            # Underside grooves: inspect only the first two 0.20 mm layers,
            # before the 0.60 mm bridge closes the lettering recesses.
            x0, x1 = bmin[0] + tx - 0.25, bmax[0] + tx + 0.25
            y0, y1 = bmin[1] + ty - 0.25, bmax[1] + ty + 0.25
            z0, z1 = 0.15, 0.45
            mask = (
                (mid_x >= x0)
                & (mid_x <= x1)
                & (mid_y >= y0)
                & (mid_y <= y1)
                & (zz >= z0)
                & (zz <= z1)
                & (tt == outer_idx)
            )
        else:
            # Horizontal top face embossed +0.40 / +0.60 mm:
            # Above z_surf + 0.12 mm, ONLY the raised character strokes exist!
            x0, x1 = bmin[0] + tx - 0.20, bmax[0] + tx + 0.20
            y0, y1 = bmin[1] + ty - 0.20, bmax[1] + ty + 0.20
            z0, z1 = bmin[2] + 0.12, bmax[2] + 0.12
            mask = (mid_x >= x0) & (mid_x <= x1) & (mid_y >= y0) & (mid_y <= y1) & (zz >= z0) & (zz <= z1)

        c_segs = int(np.sum(mask))
        preview_mask |= mask
        c_outer_segs = int(np.sum(mask & (tt == outer_idx)))
        c_e = float(np.sum(ee[mask]))
        c_layers = sorted({round(float(z), 2) for z in zz[mask]})

        assert c_segs >= 2 and c_outer_segs >= 2 and c_e > 0.02, (
            f"{slicer_tag}: character '{cb['char']}' of {part_id} ({short_code}) missing toolpaths! "
            f"segs={c_segs}, outer_segs={c_outer_segs}, e={c_e:.4f} mm"
        )
        total_label_e += c_e
        total_label_segs += c_segs
        per_char_results.append(
            {
                "char": cb["char"],
                "segment_count": c_segs,
                "outer_wall_segments": c_outer_segs,
                "extruded_e_mm": round(c_e, 4),
                "sliced_z_layers_mm": c_layers,
            }
        )

    if slicer_tag.endswith(':individual'):
        label_paths = segs[preview_mask].copy()
        label_paths[:, [0, 2]] -= tx
        label_paths[:, [1, 3]] -= ty
        TOOLPATH_PREVIEWS.setdefault(slicer_tag.split(':')[0], {})[part_id] = label_paths

    return {
        "short_code": short_code,
        "mode": mode,
        "all_characters_resolved_in_gcode": True,
        "character_count_verified": len(per_char_results),
        "total_label_segments": total_label_segs,
        "total_label_extruded_e_mm": round(total_label_e, 4),
        "characters": per_char_results,
    }


TOOLPATH_PREVIEWS = {}


def render_toolpath_sheets(geometry):
    """Actual extrusion centerlines only; no CAD glyphs substituted for paths."""
    from PIL import Image, ImageDraw, ImageFont
    font = ImageFont.load_default(size=18)
    small = ImageFont.load_default(size=14)
    for printer, parts in TOOLPATH_PREVIEWS.items():
        canvas = Image.new('RGB', (1440, 1080), 'white')
        draw = ImageDraw.Draw(canvas)
        draw.text((24, 15), f'{printer} - sliced ID extrusion centerlines (not physical print evidence)', fill='#18283b', font=font)
        for i, (part_id, paths) in enumerate(parts.items()):
            x, y = 24 + (i % 2)*710, 58 + (i//2)*165
            info = geometry['meshes'][part_id]
            draw.text((x,y), info['short_code']+' · '+part_id, fill='#18283b', font=small)
            vertical = part_id == 'section_dithercam_rear_sole'
            if vertical:
                lines = np.column_stack([-paths[:,0],paths[:,4],-paths[:,2],paths[:,4]])
            else:
                lines = paths[:, :4].copy()
                if part_id == 'duplo_comparator_base_2x2':
                    lines[:,[1,3]] *= -1  # underside viewed after an X-axis flip
                if part_id in ('modmount_clip','carrier_imu_4503','carrier_haptic_rob17590'):
                    lines = np.column_stack([lines[:,1],-lines[:,0],lines[:,3],-lines[:,2]])
            xmin,ymin = lines.reshape(-1,2).min(axis=0)
            xmax,ymax = lines.reshape(-1,2).max(axis=0)
            scale = min(640/max(xmax-xmin,.1),100/max(ymax-ymin,.1))
            for a,b,c,d in lines:
                draw.line((x+12+(a-xmin)*scale,y+30+(ymax-b)*scale,
                           x+12+(c-xmin)*scale,y+30+(ymax-d)*scale), fill='#07597d',width=1)
            draw.text((x,y+137),'Selected glyph layers / recessed walls; centerlines do not represent bead width.',fill='#526173',font=small)
        out=VERIFY_V02 / ('glyph-toolpaths-'+printer+'.png')
        canvas.save(out)


def run_slicer_suite(
    slicer_key: str,
    bin_path: Path,
    profiles_root: Path,
    machine_name: str,
    process_name: str,
    filament_name: str,
    geom_meshes: dict,
) -> tuple[dict, dict]:
    if not bin_path.exists():
        raise FileNotFoundError(f"Slicer binary not found: {bin_path}")

    help_out = subprocess.run([str(bin_path), "--help"], capture_output=True, text=True)
    banner = next(
        (
            l.strip().rstrip(":")
            for l in (help_out.stdout + help_out.stderr).splitlines()
            if "Orca" in l or "BambuStudio" in l
        ),
        bin_path.name,
    )

    mach_flat, mach_chain = flatten_profile_chain(profiles_root, "machine", machine_name)
    proc_raw, proc_chain = flatten_profile_chain(profiles_root, "process", process_name)
    proc_flat = apply_standard_0p20_4wall_overrides(proc_raw)
    fil_flat, fil_chain = flatten_profile_chain(profiles_root, "filament", filament_name)

    indiv_results = {}
    plate_results = {}
    text_results = {}

    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        mach_f = tmp / f"{slicer_key}_machine.json"
        proc_f = tmp / f"{slicer_key}_process.json"
        fil_f = tmp / f"{slicer_key}_filament.json"
        mach_f.write_text(json.dumps(mach_flat, indent=2))
        proc_f.write_text(json.dumps(proc_flat, indent=2))
        fil_f.write_text(json.dumps(fil_flat, indent=2))

        def _slice(target: Path, arrange_flag: str) -> tuple[dict, np.ndarray, list[str]]:
            sub_out = tmp / f"{slicer_key}_{target.stem}_{arrange_flag}"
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

        # 1. Slice all 12 individual parts at exact unrotated bed center (90.0, 90.0) with --arrange 0
        #    (avoids arbitrary --arrange 1 Z-rotation so every character's exact 3D bbox is checked!),
        #    plus direct raw-STL --arrange 1 CLI sanity checks.
        for raw_chk in ("modmount_clip.stl", "section_dithercam_rear_sole.stl"):
            raw_m, _, _ = _slice(PRINT_V02 / raw_chk, "1")
            assert raw_m["slice_returncode"] == 0

        for part_id, stl_name in INDIVIDUAL_STLS:
            single_3mf = tmp / f"single_{Path(stl_name).stem}.3mf"
            build_pure_3mf(single_3mf, [(part_id, stl_name, 90.0, 90.0)])
            metrics, segs, tnames = _slice(single_3mf, "0")
            indiv_results[stl_name] = metrics

            minfo = geom_meshes[part_id]
            text_results[part_id] = verify_part_letter_toolpaths(
                part_id, minfo, segs, tnames, 90.0, 90.0, f"{slicer_key}:individual"
            )

        # 2. Slice all 3 Open3MF multi-part plates with --arrange 0 and ALSO verify placed letter toolpaths!
        for plate_name, placements in PLATES_3MF.items():
            metrics, segs, tnames = _slice(PRINT_V02 / plate_name, "0")
            plate_char_checks = []
            for part_id, _, tx, ty in placements:
                res_tp = verify_part_letter_toolpaths(
                    part_id, geom_meshes[part_id], segs, tnames, tx, ty, f"{slicer_key}:{plate_name}"
                )
                plate_char_checks.append(
                    {
                        "part_id": part_id,
                        "short_code": res_tp["short_code"],
                        "placed_xy_mm": [tx, ty],
                        "label_segments": res_tp["total_label_segments"],
                        "label_extruded_e_mm": res_tp["total_label_extruded_e_mm"],
                    }
                )
            metrics["verified_plate_labels_count"] = len(plate_char_checks)
            plate_results[plate_name] = metrics

    suite_summary = {
        "cli_binary_bundle": str(bin_path),
        "cli_version_banner": banner,
        "network_or_printer_actions": "NONE (local temp-dir CLI slicing only; G-code discarded after toolpath parse)",
        "profile_inheritance_chains": {
            "machine": mach_chain,
            "process": proc_chain,
            "filament": fil_chain,
        },
        "effective_wall_settings": {
            "wall_generator": proc_flat.get("wall_generator"),
            "detect_thin_wall": proc_flat.get("detect_thin_wall"),
            "outer_wall_line_width_mm": float(proc_flat.get("outer_wall_line_width", 0.42)),
            "inner_wall_line_width_mm": float(proc_flat.get("inner_wall_line_width", 0.45)),
            "layer_height_mm": 0.2,
            "wall_loops": 4,
            "sparse_infill_density": "20%",
            "supports": False,
            "brim": False,
        },
        "plate_slice_results": plate_results,
        "individual_part_slice_results": indiv_results,
    }
    return suite_summary, text_results


def main() -> None:
    VERIFY_V02.mkdir(parents=True, exist_ok=True)
    geom_data = json.loads(GEOM_V02_JSON.read_text())
    geom_meshes = geom_data["meshes"]

    plates_meta = {}
    for plate_name, placements in PLATES_3MF.items():
        plates_meta[plate_name] = build_pure_3mf(PRINT_V02 / plate_name, placements)

    u1_summary, u1_text = run_slicer_suite(
        "snapmaker_u1",
        ORCA_BIN,
        U1_ROOT,
        U1_MACHINE_NAME,
        U1_PROCESS_NAME,
        U1_FILAMENT_NAME,
        geom_meshes,
    )
    a1m_summary, a1m_text = run_slicer_suite(
        "bambu_a1_mini",
        BAMBU_BIN,
        BBL_ROOT,
        A1M_MACHINE_NAME,
        A1M_PROCESS_NAME,
        A1M_FILAMENT_NAME,
        geom_meshes,
    )

    render_toolpath_sheets(geom_data)
    slicer_report = {
        "schema": "opentoy-modmount-slicer-verification-v0.2",
        "design_release": "0.2.0",
        "part_revision": "R2",
        "interface_version": "opentoy-modmount-v0.1",
        "date": "2026-12-03",
        "exported_3mf_plates": plates_meta,
        "printers": {
            "snapmaker_u1": u1_summary,
            "bambu_a1_mini": a1m_summary,
        },
    }
    slicer_out = VERIFY_V02 / "slicer-verification.json"
    slicer_out.write_text(json.dumps(slicer_report, indent=2) + "\n")

    text_report = {
        "schema": "opentoy-modmount-text-toolpath-verification-v0.2",
        "design_release": "0.2.0",
        "part_revision": "R2",
        "date": "2026-12-03",
        "physical_legibility_disclaimer": (
            "G-code outer-wall and top-layer toolpaths are verified across every character bounding box in both "
            "Snapmaker Orca (U1 0.4 nozzle / 0.20 mm PLA) and BambuStudio (A1 mini 0.4 nozzle / 0.20 mm PLA) "
            "under stock Classic wall generation (detect_thin_wall=0). Physical visual contrast, stringing, "
            "and surface legibility remain unverified until printed."
        ),
        "parts": {},
    }

    part_ids_data = json.loads(PART_IDS_JSON.read_text())
    part_ids_data["plates_3mf"] = plates_meta

    for part_id, _ in INDIVIDUAL_STLS:
        g_inv = geom_data["lettering_and_mating_invariance"][part_id]
        text_report["parts"][part_id] = {
            "short_code": g_inv["short_code"],
            "mode": g_inv["mode"],
            "cap_height_mm": g_inv["cap_height_mm"],
            "min_stroke_width_mm": g_inv["min_stroke_width_mm"],
            "relief_depth_mm": g_inv["relief_depth_mm"],
            "residual_wall_mm": g_inv["residual_wall_mm"],
            "snapmaker_u1_toolpaths": u1_text[part_id],
            "bambu_a1_mini_toolpaths": a1m_text[part_id],
        }
        part_ids_data["parts"][part_id]["lettering"]["toolpath_verified_printers"] = {
            "snapmaker_u1": {
                "all_characters_resolved": True,
                "label_segments": u1_text[part_id]["total_label_segments"],
                "label_extruded_e_mm": u1_text[part_id]["total_label_extruded_e_mm"],
            },
            "bambu_a1_mini": {
                "all_characters_resolved": True,
                "label_segments": a1m_text[part_id]["total_label_segments"],
                "label_extruded_e_mm": a1m_text[part_id]["total_label_extruded_e_mm"],
            },
        }

    text_out = VERIFY_V02 / "text-legibility-and-toolpaths.json"
    text_out.write_text(json.dumps(text_report, indent=2) + "\n")
    PART_IDS_JSON.write_text(json.dumps(part_ids_data, indent=2) + "\n")
    print(
        "ALL 12 R2 PARTS & 3 PLATES SLICED + EVERY CHARACTER TOOLPATH VERIFIED ON BOTH U1 AND A1 MINI ->",
        slicer_out.relative_to(WORK_ROOT),
        text_out.relative_to(WORK_ROOT),
    )


if __name__ == "__main__":
    main()
