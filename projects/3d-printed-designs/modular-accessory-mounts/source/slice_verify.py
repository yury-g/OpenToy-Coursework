#!/usr/bin/env python3
"""Generate pure-geometry 3MF print plates and verify all parts + plates in Snapmaker Orca U1 CLI."""

from __future__ import annotations

import hashlib
import io
import json
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from collections import defaultdict
from pathlib import Path

import numpy as np
import trimesh

MOD_DIR = Path(__file__).resolve().parent.parent
WORK_ROOT = MOD_DIR.parents[2]
PRINT_DIR = MOD_DIR / "print"
VERIFY_DIR = MOD_DIR / "verification"

ORCA_BIN = Path("/Applications/Snapmaker Orca.app/Contents/MacOS/Snapmaker_Orca")
PROFILES_ROOT = Path("/Applications/Snapmaker Orca.app/Contents/Resources/profiles/Snapmaker")
MACHINE_JSON = PROFILES_ROOT / "machine" / "Snapmaker U1 (0.4 nozzle).json"
FILAMENT_JSON = PROFILES_ROOT / "filament" / "Snapmaker PLA SnapSpeed @U1 0.4 nozzle.json"
PROCESS_DIR = PROFILES_ROOT / "process"
PROCESS_NAME = "0.20mm Standard @Snapmaker U1 (0.4 nozzle)"

INDIVIDUAL_STLS = [
    "coupon_substrate_3x3.stl",
    "coupon_foot_T1_tight.stl",
    "coupon_foot_T2_nominal.stl",
    "coupon_foot_T3_loose.stl",
    "modmount_clip.stl",
    "duplo_comparator_base_2x2.stl",
    "duplo_comparator_plate_2x2.stl",
    "section_retromini_staggered.stl",
    "section_dithercam_rear_sole.stl",
    "carrier_imu_4503.stl",
    "carrier_haptic_rob17590.stl",
    "carrier_pressure_blank_open.stl",
]

# Pre-arranged non-overlapping coordinates (centered around U1 270x270 mm bed center (135, 135))
PLATES_3MF = {
    "first-print-coupons.3mf": [
        ("coupon_substrate_3x3.stl", 85.0, 95.0),
        ("coupon_foot_T1_tight.stl", 125.0, 95.0),
        ("coupon_foot_T2_nominal.stl", 160.0, 95.0),
        ("coupon_foot_T3_loose.stl", 195.0, 95.0),
        ("modmount_clip.stl", 90.0, 135.0),
        ("modmount_clip.stl", 130.0, 135.0),
        ("modmount_clip.stl", 170.0, 135.0),
        ("duplo_comparator_base_2x2.stl", 105.0, 175.0),
        ("duplo_comparator_plate_2x2.stl", 150.0, 175.0),
    ],
    "case-section-coupons.3mf": [
        ("section_retromini_staggered.stl", 115.0, 135.0),
        ("section_dithercam_rear_sole.stl", 190.0, 135.0),
    ],
    "candidate-carriers.3mf": [
        ("carrier_imu_4503.stl", 95.0, 115.0),
        ("carrier_haptic_rob17590.stl", 135.0, 115.0),
        ("carrier_pressure_blank_open.stl", 175.0, 115.0),
        ("modmount_clip.stl", 95.0, 155.0),
        ("modmount_clip.stl", 135.0, 155.0),
        ("modmount_clip.stl", 175.0, 155.0),
    ],
}


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def build_pure_3mf(out_path: Path, placements: list[tuple[str, float, float]]) -> dict:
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
    for obj_id, (stl_name, tx, ty) in enumerate(placements, start=1):
        tm = trimesh.load_mesh(PRINT_DIR / stl_name)
        verts = np.asarray(tm.vertices, dtype=np.float64)
        faces = np.asarray(tm.faces, dtype=np.int64)
        placed_v = verts + np.array([tx, ty, 0.0])
        all_mins.append(placed_v.min(axis=0))
        all_maxs.append(placed_v.max(axis=0))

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

    lines.append("  </resources>")
    lines.append("  <build>")
    for obj_id, (_, tx, ty) in enumerate(placements, start=1):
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
    return {
        "file": f"print/{out_path.name}",
        "sha256": sha256_file(out_path),
        "bytes": out_path.stat().st_size,
        "object_count": len(placements),
        "plate_bounds_min_mm": [round(float(x), 2) for x in pmin],
        "plate_bounds_max_mm": [round(float(x), 2) for x in pmax],
        "archive_entries": ["[Content_Types].xml", "_rels/.rels", "3D/3dmodel.model"],
        "contains_gcode_or_machine_credentials": False,
    }


def load_flattened_u1_process() -> dict:
    def _rec(name: str) -> dict:
        d = json.loads((PROCESS_DIR / f"{name}.json").read_text(encoding="utf-8-sig"))
        inh = d.get("inherits", "")
        base = _rec(inh) if inh else {}
        base.update(d)
        return base

    flat = _rec(PROCESS_NAME)
    flat["inherits"] = ""
    flat.update(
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
    return flat


def parse_gcode_metrics(gcode_path: Path) -> dict:
    text = gcode_path.read_text(encoding="utf-8", errors="replace")
    total_layers = 0
    max_z = 0.0
    filament_g = 0.0
    est_time = ""

    type_extrusion_e: dict[str, float] = defaultdict(float)
    type_blocks: dict[str, int] = defaultdict(int)
    cur_type = "Unknown"
    in_exec = False

    e_re = re.compile(r"\bE([-+]?\d*\.?\d+)")
    for raw in text.splitlines():
        line = raw.strip()
        if line == "; EXECUTABLE_BLOCK_START":
            in_exec = True
            continue
        if line == "; EXECUTABLE_BLOCK_END":
            in_exec = False
            continue
        if line.startswith("; total layer number:"):
            total_layers = int(line.split(":", 1)[1].strip())
        elif line.startswith("; max_z_height:"):
            max_z = float(line.split(":", 1)[1].strip())
        elif line.startswith("; total filament used [g] ="):
            filament_g = float(line.split("=", 1)[1].strip())
        elif line.startswith("; estimated printing time (normal mode) ="):
            est_time = line.split("=", 1)[1].strip()
        elif line.startswith(";TYPE:"):
            cur_type = line.split(":", 1)[1].strip()
            type_blocks[cur_type] += 1
        elif in_exec and (line.startswith("G1 ") or line.startswith("G0 ")):
            code = line.split(";", 1)[0]
            m = e_re.search(code)
            if m:
                ev = float(m.group(1))
                if ev > 0:
                    type_extrusion_e[cur_type] += ev

    support_e = sum(v for k, v in type_extrusion_e.items() if "support" in k.lower())
    brim_e = sum(v for k, v in type_extrusion_e.items() if "brim" in k.lower() or "raft" in k.lower())
    assert total_layers > 0, f"Zero layers sliced in {gcode_path.name}"
    assert support_e == 0.0, f"Unexpected support toolpaths ({support_e} mm) in {gcode_path.name}"
    assert brim_e == 0.0, f"Unexpected brim/raft toolpaths ({brim_e} mm) in {gcode_path.name}"
    assert type_extrusion_e.get("Outer wall", 0.0) > 0.0, f"Missing outer walls in {gcode_path.name}"

    return {
        "layers": total_layers,
        "max_z_mm": round(max_z, 2),
        "filament_g": round(filament_g, 2),
        "estimated_time_normal": est_time,
        "support_extrusion_e_mm": round(support_e, 4),
        "brim_raft_extrusion_e_mm": round(brim_e, 4),
        "bridge_extrusion_e_mm": round(type_extrusion_e.get("Bridge", 0.0), 3),
        "overhang_wall_extrusion_e_mm": round(type_extrusion_e.get("Overhang wall", 0.0), 3),
        "outer_wall_extrusion_e_mm": round(type_extrusion_e.get("Outer wall", 0.0), 2),
        "inner_wall_extrusion_e_mm": round(type_extrusion_e.get("Inner wall", 0.0), 2),
        "feature_block_counts": dict(sorted(type_blocks.items())),
    }


def main() -> None:
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)
    if not ORCA_BIN.exists():
        raise FileNotFoundError(f"Snapmaker Orca CLI binary not found: {ORCA_BIN}")

    help_out = subprocess.run([str(ORCA_BIN), "--help"], capture_output=True, text=True)
    ver_line = next(
        (l.strip().rstrip(":") for l in (help_out.stdout + help_out.stderr).splitlines() if "Snapmaker_Orca-" in l),
        "Snapmaker_Orca",
    )

    plates_meta = {}
    for plate_name, placements in PLATES_3MF.items():
        plates_meta[plate_name] = build_pure_3mf(PRINT_DIR / plate_name, placements)

    flat_proc = load_flattened_u1_process()
    individual_slices = {}
    plate_slices = {}

    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        proc_file = tmp / "u1_0p20_4wall_nosupport.json"
        proc_file.write_text(json.dumps(flat_proc, indent=2))

        def slice_target(target_path: Path, arrange_flag: str = "0") -> dict:
            sub_out = tmp / f"out_{target_path.stem}"
            sub_out.mkdir(parents=True, exist_ok=True)
            cmd = [
                str(ORCA_BIN),
                "--load-settings",
                f"{MACHINE_JSON};{proc_file}",
                "--load-filaments",
                str(FILAMENT_JSON),
                "--arrange",
                arrange_flag,
                "--slice",
                "0",
                "--outputdir",
                str(sub_out),
                str(target_path),
            ]
            res = subprocess.run(cmd, capture_output=True, text=True)
            gc_file = sub_out / "plate_1.gcode"
            if res.returncode != 0 or not gc_file.exists():
                raise RuntimeError(f"Slicing failed for {target_path.name} (rc={res.returncode}): {res.stderr[-600:]}")
            metrics = parse_gcode_metrics(gc_file)
            metrics["slice_returncode"] = res.returncode
            return metrics

        for stl_name in INDIVIDUAL_STLS:
            individual_slices[stl_name] = slice_target(PRINT_DIR / stl_name, arrange_flag="1")

        for plate_name in PLATES_3MF:
            plate_slices[plate_name] = slice_target(PRINT_DIR / plate_name, arrange_flag="0")

    report = {
        "schema": "opentoy-modmount-slicer-verification-v0.1",
        "date": "2026-12-03",
        "slicer_cli": {
            "binary_bundle": "/Applications/Snapmaker Orca.app/Contents/MacOS/Snapmaker_Orca",
            "cli_version_banner": ver_line,
            "gcode_generator_header": "Snapmaker Orca 2.4.2",
            "network_or_printer_actions": "NONE (strictly local temp-dir CLI slicing; G-code discarded after inspection)",
        },
        "u1_profiles": {
            "machine": "Snapmaker U1 (0.4 nozzle).json",
            "machine_sha256": sha256_file(MACHINE_JSON),
            "base_process": f"{PROCESS_NAME}.json",
            "base_process_sha256": sha256_file(PROCESS_DIR / f"{PROCESS_NAME}.json"),
            "filament": "Snapmaker PLA SnapSpeed @U1 0.4 nozzle.json",
            "filament_sha256": sha256_file(FILAMENT_JSON),
            "applied_overrides": {
                "layer_height_mm": 0.2,
                "initial_layer_print_height_mm": 0.2,
                "wall_loops": 4,
                "sparse_infill_density": "20%",
                "enable_support": 0,
                "raft_layers": 0,
                "brim_type": "no_brim",
            },
        },
        "exported_3mf_plates": plates_meta,
        "plate_slice_results": plate_slices,
        "individual_part_slice_results": individual_slices,
    }

    out_json = VERIFY_DIR / "slicer-verification.json"
    out_json.write_text(json.dumps(report, indent=2) + "\n")
    print(f"ALL 12 PARTS & 3 PLATES SLICED CLEANLY ON SNAPMAKER U1 -> {out_json.relative_to(WORK_ROOT)}")


if __name__ == "__main__":
    main()
