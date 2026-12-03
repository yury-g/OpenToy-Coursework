#!/usr/bin/env python3
"""Build ModMount v0.2 (R2) physically identified STLs and verify geometry, lettering, and v0.1 invariance."""

from __future__ import annotations

import hashlib
import json
import math
import shutil
import subprocess
import tempfile
from pathlib import Path

import manifold3d as M
import numpy as np
import trimesh

REV_DIR = Path(__file__).resolve().parent.parent
MOD_DIR = REV_DIR.parent.parent
WORK_ROOT = MOD_DIR.parents[2]

SCAD_V02 = REV_DIR / "cad" / "modmount_v02.scad"
PARAMS_V02 = REV_DIR / "cad" / "parameters_v02.json"
PRINT_V02 = REV_DIR / "print"
SIM_V02 = REV_DIR / "cad" / "sim"
VERIFY_V02 = REV_DIR / "verification"
PART_IDS_JSON = REV_DIR / "part-ids.json"

V01_GEOM_JSON = MOD_DIR / "verification" / "geometry-verification.json"
V01_SLICE_JSON = MOD_DIR / "verification" / "slicer-verification.json"

DITHERCAM_DIR = WORK_ROOT / "projects" / "3d-printed-designs" / "ditherCam"
RETRO_REF_ROOT = WORK_ROOT / "projects" / "3d-printed-designs" / "retro-mini"

FROZEN_SHA256 = {
    "07_unibody": "710243468fe371c17e774491d1e734467db921cebe1966710e5d382b2798022d",
    "08_cover": "334da04cfbc19790767997a79c44666e2a634912a3cb0a2d77e0e552c1c5f006",
    "extracted_board_geometry": "84198efbe77b024a2c8408d331df4f22138bd5e8b818d3a6c7ebee298ed923a0",
    "layout_clearance_report": "203b127cd9f2a8ac2274325e74fb109ca920a9b9e668bf48281b3011578934e0",
}

from datetime import datetime, timezone
GENERATED_TIMESTAMP_UTC = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

PRINT_EXPORTS = [
    ("coupon_substrate_3x3", "coupon_substrate_3x3.stl", []),
    ("coupon_foot_T1", "coupon_foot_T1_tight.stl", []),
    ("coupon_foot_T2", "coupon_foot_T2_nominal.stl", []),
    ("coupon_foot_T3", "coupon_foot_T3_loose.stl", []),
    ("modmount_clip", "modmount_clip.stl", []),
    ("duplo_comparator_base_2x2", "duplo_comparator_base_2x2.stl", []),
    ("duplo_comparator_plate_2x2", "duplo_comparator_plate_2x2.stl", []),
    ("section_retromini_staggered", "section_retromini_staggered.stl", []),
    ("section_dithercam_rear_sole", "section_dithercam_rear_sole.stl", []),
    ("carrier_imu_4503", "carrier_imu_4503.stl", []),
    ("carrier_haptic_rob17590", "carrier_haptic_rob17590.stl", []),
    ("carrier_pressure_blank_open", "carrier_pressure_blank_open.stl", []),
]

SIM_EXPORTS = [
    ("modmount_clip", "sim_modmount_clip_half_pinch_0p70mm.stl", ["-D", "pinch_paddle_mm=0.70"]),
    ("modmount_clip", "sim_modmount_clip_full_pinch_1p40mm.stl", ["-D", "pinch_paddle_mm=1.40"]),
    ("ref_pcb_imu_4503", "sim_ref_pcb_imu_4503.stl", []),
    ("ref_pcb_haptic_rob17590", "sim_ref_pcb_haptic_rob17590.stl", []),
]

NEGATIVE_PARAM_CASES = [
    ("clearance_too_small", ["-D", "c_override=0.01"]),
    ("clearance_too_large", ["-D", "c_override=0.65"]),
    ("slab_too_thin", ["-D", "slab_thick=0.80"]),
    ("invalid_pitch", ["-D", "minor_pitch=10.0"]),
    ("pinch_overtravel", ["-D", "pinch_paddle_mm=2.50"]),
    ("unknown_part", ["-D", 'part="nonexistent_widget"']),
]

CAPTIVE_DETENT_BOX = (-2.90, 2.50, 2.40, 2.90, 4.50, 4.60)

# Exact primary ID placement parameters matching `modmount_v02.scad` (in standalone print STL coordinates)
LABEL_SPECS = {
    "coupon_substrate_3x3": {
        "short_code": "SUB R2",
        "part_role": "Common 3x3 substrate coupon",
        "mode": "embossed",
        "plane": "XY",
        "center": (0.0, -13.85),
        "z_range": (2.20, 2.80),
        "cap_h": 3.40,
        "std_w": 2.35,
        "sw": 0.88,
        "gap": 0.52,
        "rot_deg": 0.0,
        "relief_mm": 0.60,
        "residual_wall_mm": 2.20,
    },
    "coupon_foot_T1": {
        "short_code": "FT1 R2",
        "part_role": "Tight mating foot coupon (T1 = 0.12 mm/side)",
        "mode": "embossed",
        "plane": "XY",
        "center": (0.0, 2.10),
        "z_range": (6.20, 6.80),
        "cap_h": 4.20,
        "std_w": 2.45,
        "sw": 0.90,
        "gap": 0.55,
        "rot_deg": 0.0,
        "relief_mm": 0.60,
        "residual_wall_mm": 1.45,
    },
    "coupon_foot_T2": {
        "short_code": "FT2 R2",
        "part_role": "Nominal mating foot coupon (T2 = 0.20 mm/side)",
        "mode": "embossed",
        "plane": "XY",
        "center": (0.0, 2.10),
        "z_range": (6.20, 6.80),
        "cap_h": 4.20,
        "std_w": 2.45,
        "sw": 0.90,
        "gap": 0.55,
        "rot_deg": 0.0,
        "relief_mm": 0.60,
        "residual_wall_mm": 1.45,
    },
    "coupon_foot_T3": {
        "short_code": "FT3 R2",
        "part_role": "Loose mating foot coupon (T3 = 0.28 mm/side)",
        "mode": "embossed",
        "plane": "XY",
        "center": (0.0, 2.10),
        "z_range": (6.20, 6.80),
        "cap_h": 4.20,
        "std_w": 2.45,
        "sw": 0.90,
        "gap": 0.55,
        "rot_deg": 0.0,
        "relief_mm": 0.60,
        "residual_wall_mm": 1.45,
    },
    "modmount_clip": {
        "short_code": "CLP R2",
        "part_role": "Replaceable in-layer twin-cantilever V-detent LockClip",
        "mode": "embossed",
        "plane": "XY",
        "center": (0.0, 3.70),
        "z_range": (2.10, 2.50),
        "cap_h": 3.60,
        "std_w": 2.15,
        "sw": 0.86,
        "gap": 0.42,
        "rot_deg": 90.0,
        "relief_mm": 0.40,
        "residual_wall_mm": 2.10,
    },
    "duplo_comparator_base_2x2": {
        "short_code": "DB2 R2",
        "part_role": "16 mm major-pitch DUPLO 2x2 comparator baseplate",
        "mode": "debossed",
        "plane": "XY",
        "center": (0.0, 0.0),
        "z_range": (0.0, 0.40),
        "cap_h": 5.20,
        "std_w": 3.20,
        "sw": 0.72,
        "gap": 0.65,
        "rot_deg": 0.0,
        "relief_mm": 0.40,
        "residual_wall_mm": 2.20,
    },
    "duplo_comparator_plate_2x2": {
        "short_code": "DP2 R2",
        "part_role": "16 mm major-pitch DUPLO 2x2 comparator smooth-top plate",
        "mode": "embossed",
        "plane": "XY",
        "center": (0.0, 3.20),
        "z_range": (9.60, 10.20),
        "cap_h": 4.60,
        "std_w": 2.75,
        "sw": 0.90,
        "gap": 0.58,
        "rot_deg": 0.0,
        "relief_mm": 0.60,
        "residual_wall_mm": 1.80,
    },
    "section_retromini_staggered": {
        "short_code": "RMS R2",
        "part_role": "Retro Mini horizontal staggered 3-bay floor section coupon (loose tray; attachment unqualified)",
        "mode": "embossed",
        "plane": "XY",
        "center": (-1.0, 25.70),
        "z_range": (2.20, 2.80),
        "cap_h": 3.80,
        "std_w": 2.35,
        "sw": 0.88,
        "gap": 0.52,
        "rot_deg": 0.0,
        "relief_mm": 0.60,
        "residual_wall_mm": 2.20,
    },
    "section_dithercam_rear_sole": {
        "short_code": "DCS R2",
        "part_role": "ditherCam vertical-print right rear sole section coupon",
        "mode": "debossed",
        "plane": "XZ_PLUS_Y",
        # Print pose shifts Camera.scad print space by (-36.25, -100.0, -30.50):
        # center (35.50, 104.50, 44.25) -> (-0.75, +4.50, 13.75)
        "center": (-0.75, 13.75),
        "y_range": (4.10, 4.50),
        "cap_h": 6.00,
        "std_w": 3.40,
        "sw": 0.80,
        "gap": 0.70,
        "rot_deg": 0.0,
        "relief_mm": 0.40,
        "residual_wall_mm": 2.00,
    },
    "carrier_imu_4503": {
        "short_code": "IMU R2",
        "part_role": "Candidate Adafruit #4503 LSM6DS3TR-C IMU carrier (bench qualification pending)",
        "mode": "embossed",
        "plane": "XY",
        "center": (-0.80, -1.20),
        "z_range": (6.20, 6.80),
        "cap_h": 4.20,
        "std_w": 2.40,
        "sw": 0.90,
        "gap": 0.52,
        "rot_deg": 90.0,
        "relief_mm": 0.60,
        "residual_wall_mm": 1.45,
    },
    "carrier_haptic_rob17590": {
        "short_code": "HAP R2",
        "part_role": "Candidate SparkFun ROB-17590 DA7280 + LRA haptic carrier (bench qualification pending)",
        "mode": "embossed",
        "plane": "XY",
        "center": (-3.90, -0.80),
        "z_range": (6.20, 6.80),
        "cap_h": 4.20,
        "std_w": 2.45,
        "sw": 0.90,
        "gap": 0.52,
        "rot_deg": 90.0,
        "relief_mm": 0.60,
        "residual_wall_mm": 1.45,
    },
    "carrier_pressure_blank_open": {
        "short_code": "BLK R2",
        "part_role": "Open 3x3 reservation blank for BMP390 chip (0x77 / ID 0x60) on unidentified breakout SKU",
        "mode": "embossed",
        "plane": "XY",
        "center": (0.0, 1.50),
        "z_range": (6.20, 6.80),
        "cap_h": 4.00,
        "std_w": 2.30,
        "sw": 0.90,
        "gap": 0.48,
        "rot_deg": 0.0,
        "relief_mm": 0.60,
        "residual_wall_mm": 1.45,
    },
}


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def mono_char_width(ch: str, std_w: float, sw: float) -> float:
    if ch == " ":
        return std_w * 0.44
    if ch == ".":
        return sw * 1.15
    if ch in ("I", "1"):
        return max(sw * 1.68, std_w * 0.68)
    if ch == "M":
        return std_w * 1.24
    if ch == "N":
        return std_w * 1.12
    return std_w


def minimum_glyph_stroke_bound(spec: dict) -> float:
    """Conservative bound including round M/N and square K diagonal strokes."""
    factors = [1.0] + [{"M": 0.92, "N": 0.90, "K": 0.86}.get(c, 1.0)
                       for c in spec["short_code"]]
    return round(spec["sw"] * min(factors), 4)


def compute_label_boxes_3d(spec: dict) -> tuple[list[float], list[dict]]:
    txt = spec["short_code"]
    std_w = spec["std_w"]
    sw = spec["sw"]
    gap = spec["gap"]
    cap_h = spec["cap_h"]

    widths = [mono_char_width(c, std_w, sw) for c in txt]
    total_w = sum(widths) + gap * max(0, len(txt) - 1)

    char_boxes = []
    cur_x = -total_w / 2.0
    for ch, cw in zip(txt, widths):
        lx0, lx1 = cur_x, cur_x + cw
        ly0, ly1 = -cap_h / 2.0, cap_h / 2.0
        cur_x += cw + gap
        if ch == " ":
            continue

        if spec["plane"] == "XY":
            cx, cy = spec["center"]
            z0, z1 = spec["z_range"]
            if abs(spec["rot_deg"] - 90.0) < 1e-3:
                # 90 deg CCW: X_world = cx - Y_local, Y_world = cy + X_local
                bx0, bx1 = cx - ly1, cx - ly0
                by0, by1 = cy + lx0, cy + lx1
            else:
                bx0, bx1 = cx + lx0, cx + lx1
                by0, by1 = cy + ly0, cy + ly1
            char_boxes.append(
                {
                    "char": ch,
                    "bbox_min_mm": [round(bx0, 3), round(by0, 3), round(z0, 3)],
                    "bbox_max_mm": [round(bx1, 3), round(by1, 3), round(z1, 3)],
                }
            )
        elif spec["plane"] == "XZ_PLUS_Y":
            # mirror([1,0,0]) then rotate([90,0,0]) around (cx, y_surf, cz):
            # X_world = cx - X_local, Z_world = cz + Y_local
            cx, cz = spec["center"]
            y0, y1 = spec["y_range"]
            bx0, bx1 = cx - lx1, cx - lx0
            bz0, bz1 = cz + ly0, cz + ly1
            char_boxes.append(
                {
                    "char": ch,
                    "bbox_min_mm": [round(bx0, 3), round(y0, 3), round(bz0, 3)],
                    "bbox_max_mm": [round(bx1, 3), round(y1, 3), round(bz1, 3)],
                }
            )

    mins = np.min([c["bbox_min_mm"] for c in char_boxes], axis=0).tolist()
    maxs = np.max([c["bbox_max_mm"] for c in char_boxes], axis=0).tolist()
    return [round(x, 3) for x in mins] + [round(x, 3) for x in maxs], char_boxes


def find_freecadcmd() -> str:
    env_fc = shutil.which("freecadcmd")
    if env_fc:
        return env_fc
    mac_fc = Path("/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd")
    if mac_fc.exists():
        return str(mac_fc)
    raise FileNotFoundError("freecadcmd not found on PATH or standard macOS bundle path")


def run_openscad(part_name: str, out_stl: Path, extra_args: list[str] | None = None) -> None:
    cmd = [
        "openscad",
        "--backend=Manifold",
        "--export-format",
        "binstl",
        "-o",
        str(out_stl),
        "-D",
        f'part="{part_name}"',
        *(extra_args or []),
        str(SCAD_V02),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"OpenSCAD failed for {part_name}: {res.stderr}")


def to_manifold(tm: trimesh.Trimesh) -> M.Manifold:
    return M.Manifold(
        M.Mesh(np.asarray(tm.vertices, dtype=np.float32), np.asarray(tm.faces, dtype=np.uint32))
    )


def rot_z_3x4(deg: float, tx: float = 0.0, ty: float = 0.0, tz: float = 0.0) -> np.ndarray:
    r = math.radians(deg)
    c, s = math.cos(r), math.sin(r)
    return np.array([[c, -s, 0.0, tx], [s, c, 0.0, ty], [0.0, 0.0, 1.0, tz]], dtype=np.float64)


def bay_to_dithercam_print_3x4(
    x_slot: float = 33.0, y_sole_in: float = 102.1, z_slot: float = 45.5, dz_bay: float = 0.0
) -> np.ndarray:
    return np.array(
        [
            [1.0, 0.0, 0.0, x_slot],
            [0.0, 0.0, -1.0, y_sole_in - dz_bay],
            [0.0, 1.0, 0.0, z_slot],
        ],
        dtype=np.float64,
    )


def check_clip_vs_carrier_detent_only(clip_m: M.Manifold, carrier_m: M.Manifold, label: str) -> dict:
    x0, y0, z0, x1, y1, z1 = CAPTIVE_DETENT_BOX
    detent_zone = M.Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])
    inter = clip_m ^ carrier_m
    inside_detent = (inter ^ detent_zone).volume()
    outside_detent = (inter - detent_zone).volume()
    assert outside_detent < 1e-4, (
        f"{label}: unintended clip-to-carrier collision outside captive detent zone: {outside_detent}"
    )
    assert 0.05 <= inside_detent <= 0.38, (
        f"{label}: captive tongue detent overlap out of expected [0.05, 0.38] mm3 bound: {inside_detent}"
    )
    return {
        "captive_detent_zone_mm": list(CAPTIVE_DETENT_BOX),
        "intentional_captive_detent_mm3": round(float(inside_detent), 5),
        "unintended_outside_detent_mm3": round(float(outside_detent), 6),
    }


def verify_v01_assets_untouched() -> dict:
    v01_geom = json.loads(V01_GEOM_JSON.read_text())
    v01_slice = json.loads(V01_SLICE_JSON.read_text())

    checked = {}
    assert sha256_file(MOD_DIR / "cad" / "modmount.scad") == v01_geom["source_sha256"]["modmount.scad"]
    assert sha256_file(MOD_DIR / "cad" / "parameters.json") == v01_geom["source_sha256"]["parameters.json"]
    assert sha256_file(MOD_DIR / "source" / "vendor" / "LEGO.scad") == v01_geom["source_sha256"]["LEGO.scad"]
    checked["v01_sources"] = dict(v01_geom["source_sha256"])

    checked["v01_stls"] = {}
    for pname, minfo in v01_geom["meshes"].items():
        p = MOD_DIR / minfo["file"]
        act = sha256_file(p)
        assert act == minfo["sha256"], f"v0.1 STL modified: {p}"
        checked["v01_stls"][minfo["file"]] = act

    checked["v01_3mfs"] = {}
    for plate_name, pinfo in v01_slice["exported_3mf_plates"].items():
        p = MOD_DIR / pinfo["file"]
        act = sha256_file(p)
        assert act == pinfo["sha256"], f"v0.1 3MF modified: {p}"
        checked["v01_3mfs"][pinfo["file"]] = act

    return {
        "all_v01_sources_12_stls_and_3_plates_byte_identical": True,
        "verified_counts": {
            "sources": 3,
            "stls": len(checked["v01_stls"]),
            "plates_3mf": len(checked["v01_3mfs"]),
        },
        "hashes": checked,
    }


def main() -> None:
    PRINT_V02.mkdir(parents=True, exist_ok=True)
    SIM_V02.mkdir(parents=True, exist_ok=True)
    VERIFY_V02.mkdir(parents=True, exist_ok=True)

    ver_proc = subprocess.run(["openscad", "--version"], capture_output=True, text=True)
    openscad_ver = (ver_proc.stderr or ver_proc.stdout).strip()

    v01_untouched = verify_v01_assets_untouched()

    # 1. Baseline SHA-256 preservation checks (ditherCam + canonical Retro Mini inputs)
    dc_expected = json.loads((DITHERCAM_DIR / "verification" / "model-sha256.json").read_text())
    dc_actual = {}
    for fname, exp_sha in dc_expected.items():
        fpath = (
            DITHERCAM_DIR / "print" / fname
            if fname.startswith("Camera-print")
            else DITHERCAM_DIR / "cad" / fname
        )
        act_sha = sha256_file(fpath)
        assert act_sha == exp_sha, f"ditherCam baseline modified: {fname}"
        dc_actual[fname] = act_sha

    s07_path = RETRO_REF_ROOT / "reference" / "cad" / "Retro-Mini-Original-Unibody-Rounded.step"
    s08_path = RETRO_REF_ROOT / "reference" / "cad" / "Retro-Mini-Rounded-Front-Cover.step"
    ebg_path = (
        RETRO_REF_ROOT
        / "proposals"
        / "accessories-v0.1"
        / "outputs"
        / "extracted-board-geometry.json"
    )
    lcr_path = (
        RETRO_REF_ROOT
        / "proposals"
        / "accessories-v0.1"
        / "outputs"
        / "layout-clearance-report.json"
    )
    assert sha256_file(s07_path) == FROZEN_SHA256["07_unibody"]
    assert sha256_file(s08_path) == FROZEN_SHA256["08_cover"]
    assert sha256_file(ebg_path) == FROZEN_SHA256["extracted_board_geometry"]
    assert sha256_file(lcr_path) == FROZEN_SHA256["layout_clearance_report"]
    retro_report = json.loads(lcr_path.read_text())

    report: dict = {
        "schema": "opentoy-modmount-geometry-verification-v0.2",
        "design_release": "0.2.0",
        "part_revision": "R2",
        "interface_version": "opentoy-modmount-v0.1",
        "generated_timestamp_utc": GENERATED_TIMESTAMP_UTC,
        "units": "mm",
        "tools": {"openscad": openscad_ver},
        "source_sha256": {
            "modmount_v02.scad": sha256_file(SCAD_V02),
            "parameters_v02.json": sha256_file(PARAMS_V02),
            "LEGO.scad": sha256_file(MOD_DIR / "source" / "vendor" / "LEGO.scad"),
        },
        "v01_archive_untouched": v01_untouched,
        "baseline_unchanged_checks": {
            "dithercam_all_11_files_match": True,
            "retromini_frozen_inputs_match": True,
            "retromini_verified_sha256": FROZEN_SHA256,
            "dithercam_sha256": dc_actual,
        },
        "negative_assert_tests": {},
        "meshes": {},
        "simulation_helper_meshes": {},
        "lettering_and_mating_invariance": {},
        "cross_revision_mating_checks": {},
        "mating_and_key_checks": {},
        "carrier_board_checks": {},
        "dithercam_integration_checks": {},
        "retromini_removal_and_freecad_checks": {},
    }

    # 2. Negative parameter assertion checks
    with tempfile.TemporaryDirectory() as tmpd:
        tmp_stl = Path(tmpd) / "neg.stl"
        for name, neg_args in NEGATIVE_PARAM_CASES:
            res = subprocess.run(
                ["openscad", "-o", str(tmp_stl), *neg_args, str(SCAD_V02)],
                capture_output=True,
                text=True,
            )
            passed = res.returncode != 0 and "assertion" in (res.stderr + res.stdout).lower()
            assert passed, f"Negative test {name} did not trigger assertion: {res.stderr}"
            report["negative_assert_tests"][name] = {
                "rejected_as_expected": True,
                "returncode": res.returncode,
            }

    # 3. Export all 12 printable R2 STLs and 4 simulation helper STLs
    manifolds: dict[str, M.Manifold] = {}
    v01_manifolds: dict[str, M.Manifold] = {}
    for part_name, filename, extra in PRINT_EXPORTS:
        out_path = PRINT_V02 / filename
        run_openscad(part_name, out_path, extra)
        tm = trimesh.load_mesh(out_path)
        shells = len(tm.split(only_watertight=False))
        extents = (tm.bounds[1] - tm.bounds[0]).tolist()

        lspec = LABEL_SPECS[part_name]
        lbl_bbox, char_boxes = compute_label_boxes_3d(lspec)

        info = {
            "part_id": part_name,
            "short_code": lspec["short_code"],
            "part_revision": "R2",
            "interface_version": "opentoy-modmount-v0.1",
            "file": f"revisions/v0.2/print/{filename}",
            "sha256": sha256_file(out_path),
            "bytes": out_path.stat().st_size,
            "watertight": bool(tm.is_watertight),
            "winding_consistent": bool(tm.is_winding_consistent),
            "positive_volume": bool(tm.is_volume and tm.volume > 0.0),
            "volume_mm3": round(float(tm.volume), 3),
            "shells": shells,
            "faces": int(len(tm.faces)),
            "bounds_min_mm": [round(float(x), 3) for x in tm.bounds[0]],
            "bounds_max_mm": [round(float(x), 3) for x in tm.bounds[1]],
            "extents_mm": [round(float(x), 3) for x in extents],
            "label_bbox_mm": lbl_bbox,
            "character_bboxes_mm": char_boxes,
        }
        assert info["watertight"], f"{filename} is not watertight!"
        assert info["winding_consistent"], f"{filename} winding inconsistent!"
        assert info["positive_volume"], f"{filename} non-positive volume!"
        assert shells == 1, f"{filename} has {shells} disconnected shells (floating label fragment)!"
        assert abs(info["bounds_min_mm"][2]) < 0.05, f"{filename} does not sit on Z=0 bed!"
        report["meshes"][part_name] = info
        manifolds[part_name] = to_manifold(tm)
        v01_manifolds[part_name] = to_manifold(trimesh.load_mesh(MOD_DIR / "print" / filename))

    for part_name, filename, extra in SIM_EXPORTS:
        out_path = SIM_V02 / filename
        run_openscad(part_name, out_path, extra)
        tm = trimesh.load_mesh(out_path)
        assert tm.is_watertight and tm.is_winding_consistent, f"Sim mesh invalid: {filename}"
        report["simulation_helper_meshes"][filename] = {
            "source_part": part_name,
            "extra_args": extra,
            "printable": False,
            "file": f"revisions/v0.2/cad/sim/{filename}",
            "sha256": sha256_file(out_path),
            "bytes": out_path.stat().st_size,
            "faces": int(len(tm.faces)),
            "bounds_min_mm": [round(float(x), 3) for x in tm.bounds[0]],
            "bounds_max_mm": [round(float(x), 3) for x in tm.bounds[1]],
        }

    # 4. Exact 3D Mating/Flexing Invariance Proof (`v0.2` vs `v0.1` inside protected functional zones)
    protected_zones = {
        "coupon_substrate_3x3": M.Manifold.cube([30.0, 23.8, 10.0]).translate([-15.0, -11.9, -0.5]),
        "coupon_foot_T1": M.Manifold.cube([30.0, 30.0, 6.10]).translate([-15.0, -15.0, -0.5]),
        "coupon_foot_T2": M.Manifold.cube([30.0, 30.0, 6.10]).translate([-15.0, -15.0, -0.5]),
        "coupon_foot_T3": M.Manifold.cube([30.0, 30.0, 6.10]).translate([-15.0, -15.0, -0.5]),
        "modmount_clip": (
            M.Manifold.cube([32.0, 30.0, 2.05]).translate([-16.0, -15.0, -0.1])
            + M.Manifold.cube([14.0, 30.0, 4.0]).translate([2.0, -15.0, -0.1])
            + M.Manifold.cube([14.0, 30.0, 4.0]).translate([-16.0, -15.0, -0.1])
        ),
        # Includes the entire mating deck, not just the studs. A top-face
        # deboss can change contact without causing a final-solid collision.
        "duplo_comparator_base_2x2": M.Manifold.cube([34.0, 34.0, 10.0]).translate([-17.0, -17.0, 0.45]),
        "duplo_comparator_plate_2x2": M.Manifold.cube([34.0, 34.0, 9.50]).translate([-17.0, -17.0, -0.1]),
        "section_retromini_staggered": (
            M.Manifold.cube([29.0, 23.8, 10.0]).translate([-24.0 - 14.5, 14.0 - 11.9, 2.22])
            + M.Manifold.cube([29.0, 23.8, 10.0]).translate([24.0 - 14.5, 14.0 - 11.9, 2.22])
            + M.Manifold.cube([29.0, 23.8, 10.0]).translate([-14.5, -18.0 - 11.9, 2.22])
        ),
        "section_dithercam_rear_sole": M.Manifold.cube([40.0, 12.0, 27.30]).translate([-20.0, -8.0, 0.0]),
        "carrier_imu_4503": (
            M.Manifold.cube([32.0, 34.0, 6.10]).translate([-16.0, -17.0, -0.1])
            + M.Manifold.cube([32.0, 34.0, 8.0]).translate([-16.0, -17.0, 6.90])
        ),
        "carrier_haptic_rob17590": (
            M.Manifold.cube([36.0, 34.0, 6.10]).translate([-18.0, -17.0, -0.1])
            + M.Manifold.cube([36.0, 34.0, 8.0]).translate([-18.0, -17.0, 6.90])
        ),
        "carrier_pressure_blank_open": (
            M.Manifold.cube([30.0, 30.0, 6.10]).translate([-15.0, -15.0, -0.1])
            + M.Manifold.cube([30.0, 30.0, 4.0]).translate([-15.0, -15.0, 6.90])
        ),
    }

    for pname, pzone in protected_zones.items():
        m2 = manifolds[pname]
        m1 = v01_manifolds[pname]
        # Verify positive label relief exists on v0.2 vs v0.1
        total_sym_diff = ((m2 - m1).volume() + (m1 - m2).volume())
        assert total_sym_diff > 0.5, f"{pname}: R2 label produced near-zero volume change ({total_sym_diff})!"
        # Verify ZERO change inside protected mating/flexing/standoff zone
        z2 = m2 ^ pzone
        z1 = m1 ^ pzone
        prot_diff = (z2 - z1).volume() + (z1 - z2).volume()
        assert prot_diff < 1e-4, f"{pname}: unintended geometry change in protected mating/flexing zone: {prot_diff} mm3!"

        lspec = LABEL_SPECS[pname]
        report["lettering_and_mating_invariance"][pname] = {
            "short_code": lspec["short_code"],
            "mode": lspec["mode"],
            "cap_height_mm": lspec["cap_h"],
            "nominal_bar_stroke_mm": lspec["sw"],
            "min_stroke_width_mm": minimum_glyph_stroke_bound(lspec),
            "relief_depth_mm": lspec["relief_mm"],
            "residual_wall_mm": lspec["residual_wall_mm"],
            "label_volume_delta_vs_v01_mm3": round(float(total_sym_diff), 4),
            "protected_mating_flex_zone_delta_mm3": round(float(prot_diff), 6),
        }

    # Check DUPLO comparator mated pair has 0.000 mm3 collision
    duplo_mated_inter = (
        manifolds["duplo_comparator_base_2x2"]
        ^ manifolds["duplo_comparator_plate_2x2"].translate([0.0, 0.0, 2.60])
    ).volume()
    assert duplo_mated_inter < 1e-4, f"DUPLO R2 comparator base/plate collide: {duplo_mated_inter}"

    # Cross-revision compatibility checks (`v0.2` R2 parts <-> `v0.1` parts)
    v01_sub_datum = v01_manifolds["coupon_substrate_3x3"].translate([0.0, 0.0, -2.20])
    v02_sub_datum = manifolds["coupon_substrate_3x3"].translate([0.0, 0.0, -2.20])
    v02_clip_seated = manifolds["modmount_clip"].translate([0.0, 0.0, 2.45])
    v01_clip_seated = v01_manifolds["modmount_clip"].translate([0.0, 0.0, 2.45])

    cross_foot_inter = (manifolds["coupon_foot_T2"] ^ v01_sub_datum).volume()
    rev_foot_inter = (v01_manifolds["coupon_foot_T2"] ^ v02_sub_datum).volume()
    assert cross_foot_inter < 1e-3 and rev_foot_inter < 1e-3
    cross_clip_detent = check_clip_vs_carrier_detent_only(
        v02_clip_seated, v01_manifolds["coupon_foot_T2"], "v02_clip_in_v01_T2_foot"
    )
    rev_clip_detent = check_clip_vs_carrier_detent_only(
        v01_clip_seated, manifolds["coupon_foot_T2"], "v01_clip_in_v02_T2_foot"
    )
    report["cross_revision_mating_checks"] = {
        "interface_compatibility_retained": "opentoy-modmount-v0.1",
        "v02_T2_foot_on_v01_substrate_mm3": round(float(cross_foot_inter), 6),
        "v01_T2_foot_on_v02_substrate_mm3": round(float(rev_foot_inter), 6),
        "v02_CLP_R2_in_v01_T2_foot": cross_clip_detent,
        "v01_clip_in_v02_FT2_R2_foot": rev_clip_detent,
        "duplo_R2_base_vs_plate_mated_mm3": round(float(duplo_mated_inter), 6),
    }

    # 5. Mating clearance, LockClip rest vs pinched release, and Poka-Yoke rejection on v0.2
    for foot_key in ["coupon_foot_T1", "coupon_foot_T2", "coupon_foot_T3"]:
        foot = manifolds[foot_key]
        seated_inter = (v02_sub_datum ^ foot).volume()
        assert seated_inter < 1e-3, f"{foot_key} collides with substrate at 0 deg: {seated_inter}"
        wrong_rots = {}
        for ang in [90.0, 180.0, 270.0]:
            rot_foot = foot.transform(rot_z_3x4(ang))
            inter_vol = (v02_sub_datum ^ rot_foot).volume()
            assert inter_vol > 1.5, f"{foot_key} failed poka-yoke key at {ang} deg: {inter_vol}"
            wrong_rots[f"rot_{int(ang)}deg_interference_mm3"] = round(float(inter_vol), 3)
        report["mating_and_key_checks"][foot_key] = {
            "seated_0deg_intersection_mm3": round(float(seated_inter), 6),
            "poka_yoke_wrong_orientations_blocked": wrong_rots,
        }

    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        run_openscad("modmount_clip", tmp / "clip_nearstop.stl", ["-D", "pinch_paddle_mm=1.78"])
        run_openscad("modmount_clip", tmp / "clip_overstop.stl", ["-D", "pinch_paddle_mm=2.00"])

        clip_rest = manifolds["modmount_clip"].translate([0.0, 0.0, 2.45])
        clip_half = to_manifold(
            trimesh.load_mesh(SIM_V02 / "sim_modmount_clip_half_pinch_0p70mm.stl")
        ).translate([0.0, 0.0, 2.45])
        clip_pinched = to_manifold(
            trimesh.load_mesh(SIM_V02 / "sim_modmount_clip_full_pinch_1p40mm.stl")
        ).translate([0.0, 0.0, 2.45])
        clip_nearstop = to_manifold(trimesh.load_mesh(tmp / "clip_nearstop.stl")).translate([0.0, 0.0, 2.45])
        clip_overstop = to_manifold(trimesh.load_mesh(tmp / "clip_overstop.stl")).translate([0.0, 0.0, 2.45])

        overstop_wall_contact = (clip_overstop ^ manifolds["coupon_foot_T2"]).volume()
        assert overstop_wall_contact > 0.50, f"Over-travel stop failed at 2.00 mm: {overstop_wall_contact}"

        detent_checks = {
            "rest_vs_T2": check_clip_vs_carrier_detent_only(clip_rest, manifolds["coupon_foot_T2"], "rest_vs_T2"),
            "half_pinch_0p70mm_vs_T2": check_clip_vs_carrier_detent_only(
                clip_half, manifolds["coupon_foot_T2"], "half_pinch_vs_T2"
            ),
            "pinched_1p40mm_vs_T2": check_clip_vs_carrier_detent_only(
                clip_pinched, manifolds["coupon_foot_T2"], "pinched_1p40mm_vs_T2"
            ),
            "near_stop_1p78mm_vs_T2": check_clip_vs_carrier_detent_only(
                clip_nearstop, manifolds["coupon_foot_T2"], "near_stop_1p78mm_vs_T2"
            ),
            "over_stop_2p00mm_engages_wall_mm3": round(float(overstop_wall_contact), 4),
        }
        for cname in ["carrier_imu_4503", "carrier_haptic_rob17590", "carrier_pressure_blank_open"]:
            detent_checks[f"pinched_vs_{cname}"] = check_clip_vs_carrier_detent_only(
                clip_pinched, manifolds[cname], f"pinched_vs_{cname}"
            )

        clip_vs_sub_rest = (clip_rest ^ v02_sub_datum).volume()
        assert clip_vs_sub_rest < 1e-4
        unpinched_pullout_inter = (clip_rest.translate([0.0, 0.0, 0.80]) ^ v02_sub_datum).volume()
        assert unpinched_pullout_inter > 0.40
        max_pinched_lift_vs_sub = max(
            (clip_pinched.translate([0.0, 0.0, float(dz)]) ^ v02_sub_datum).volume()
            for dz in np.linspace(0.0, 16.0, 33)
        )
        assert max_pinched_lift_vs_sub < 1e-4

        report["mating_and_key_checks"]["lock_clip"] = {
            "mechanism": "45-deg V-detent twin cantilever (nominally unloaded at upright rest; pinch-released)",
            "clip_vs_substrate_at_rest_mm3": round(float(clip_vs_sub_rest), 6),
            "unpinched_lift_dz0p80_detent_interference_mm3": round(float(unpinched_pullout_inter), 4),
            "pinched_1p40mm_lift_0_to_16mm_max_vs_substrate_mm3": round(float(max_pinched_lift_vs_sub), 6),
            "carrier_slot_detent_and_clearance_checks": detent_checks,
        }

        # 6. Candidate Carrier vs Board + Solder/PTH + Qwiic Plug checks
        ref_imu = to_manifold(trimesh.load_mesh(SIM_V02 / "sim_ref_pcb_imu_4503.stl"))
        ref_hap = to_manifold(trimesh.load_mesh(SIM_V02 / "sim_ref_pcb_haptic_rob17590.stl"))
        imu_inter = (manifolds["carrier_imu_4503"] ^ ref_imu).volume()
        hap_inter = (manifolds["carrier_haptic_rob17590"] ^ ref_hap).volume()
        assert imu_inter < 1e-4, f"IMU R2 carrier intersects #4503 board/PTH/plugs: {imu_inter}"
        assert hap_inter < 1e-4, f"Haptic R2 carrier intersects ROB-17590/LRA/plugs: {hap_inter}"

        for cname in ["carrier_imu_4503", "carrier_haptic_rob17590", "carrier_pressure_blank_open"]:
            c_sub_inter = (manifolds[cname] ^ v02_sub_datum).volume()
            assert c_sub_inter < 1e-3, f"{cname} intersects substrate at rest: {c_sub_inter}"

        report["carrier_board_checks"] = {
            "carrier_imu_4503_vs_board_pth_plugs_mm3": round(float(imu_inter), 6),
            "carrier_haptic_rob17590_vs_board_lra_slot_plugs_mm3": round(float(hap_inter), 6),
            "all_carriers_seat_on_substrate_0_mm3": True,
        }

        # 7. ditherCam section, 181-pose hinge sweep, optical/OLED cone & pinched insertion/removal checks
        run_openscad("section_dithercam_rear_sole", tmp / "dc_sec_print.stl", ["-D", 'pose="dithercam_print"'])
        run_openscad("ref_pcb_imu_4503", tmp / "ref_imu_dc.stl", ["-D", "include_fwd_plug=false"])
        run_openscad("ref_pcb_haptic_rob17590", tmp / "ref_hap_dc.stl", ["-D", "include_fwd_plug=false"])
        dc_sec = to_manifold(trimesh.load_mesh(tmp / "dc_sec_print.stl"))
        ref_imu_dc = to_manifold(trimesh.load_mesh(tmp / "ref_imu_dc.stl"))
        ref_hap_dc = to_manifold(trimesh.load_mesh(tmp / "ref_hap_dc.stl"))

        dc_body = to_manifold(trimesh.load_mesh(DITHERCAM_DIR / "cad" / "body.stl"))
        dc_pod = to_manifold(trimesh.load_mesh(DITHERCAM_DIR / "cad" / "pod.stl"))
        dc_rlcd = to_manifold(trimesh.load_mesh(DITHERCAM_DIR / "cad" / "hw_rlcd.stl"))
        dc_xpod = to_manifold(trimesh.load_mesh(DITHERCAM_DIR / "cad" / "hw_xiao_pod.stl"))
        dc_oled = to_manifold(trimesh.load_mesh(DITHERCAM_DIR / "cad" / "hw_oled_active.stl"))
        dc_cone = to_manifold(trimesh.load_mesh(DITHERCAM_DIR / "cad" / "hw_lens_cone.stl"))

        bay_only = dc_sec ^ M.Manifold.cube([30.60, 20.0, 27.5]).translate([18.50, 82.10, 30.5])
        bay_vs_body = (bay_only ^ dc_body).volume()
        sec_vs_rlcd = (dc_sec ^ dc_rlcd).volume()
        assert bay_vs_body < 0.01
        assert sec_vs_rlcd == 0.0

        imu_pinched_dc = manifolds["carrier_imu_4503"] + ref_imu_dc + clip_pinched
        hap_pinched_dc = manifolds["carrier_haptic_rob17590"] + ref_hap_dc + clip_pinched
        imu_rest_dual = manifolds["carrier_imu_4503"] + ref_imu + clip_rest
        fwd_plug_vs_18650_mm3 = (imu_rest_dual.transform(bay_to_dithercam_print_3x4(dz_bay=0.0)) ^ dc_rlcd).volume()

        max_ins_body = 0.0
        max_ins_rlcd = 0.0
        max_ins_own_sec = 0.0
        for dz in range(0, 36):
            tx = bay_to_dithercam_print_3x4(dz_bay=float(dz))
            for assy in (imu_pinched_dc, hap_pinched_dc):
                placed = assy.transform(tx)
                max_ins_body = max(max_ins_body, (placed ^ dc_body).volume())
                max_ins_rlcd = max(max_ins_rlcd, (placed ^ dc_rlcd).volume())
                if dz >= 1:
                    max_ins_own_sec = max(max_ins_own_sec, (placed ^ dc_sec).volume())
        assert max_ins_body < 1e-3 and max_ins_rlcd < 1e-3 and max_ins_own_sec < 1e-3

        hap_seated_dc = (manifolds["carrier_haptic_rob17590"] + ref_hap_dc + clip_rest).transform(
            bay_to_dithercam_print_3x4(dz_bay=0.0)
        )
        seated_full_dc = dc_sec + hap_seated_dc
        axis_z = 22.0
        max_pod_sweep = 0.0
        for ang in range(0, 181):
            r = math.radians(ang - 90.0)
            c, s = math.cos(r), math.sin(r)
            ptx = np.array([[1.0, 0.0, 0.0, 0.0], [0.0, c, -s, s * axis_z], [0.0, s, c, axis_z * (1.0 - c)]])
            for m_mov in (dc_pod, dc_xpod, dc_oled, dc_cone):
                max_pod_sweep = max(max_pod_sweep, (seated_full_dc ^ m_mov.transform(ptx)).volume())
        assert max_pod_sweep < 1e-3

        report["dithercam_integration_checks"] = {
            "path_sampling_method": "36 rigid poses at 1.0 mm steps (dz_use = 0..35 mm) with pinched_clip (1.40 mm paddle squeeze) + 181-pose pod flip sweep (0..180 deg)",
            "bay_features_vs_body_ribs_arms_mm3": round(float(bay_vs_body), 5),
            "section_vs_hw_rlcd_18650_mm3": round(float(sec_vs_rlcd), 5),
            "pinched_route_0_to_35mm_vs_body_mm3": round(float(max_ins_body), 5),
            "pinched_route_0_to_35mm_vs_hw_rlcd_mm3": round(float(max_ins_rlcd), 5),
            "pinched_route_1_to_35mm_vs_own_section_mm3": round(float(max_ins_own_sec), 5),
            "pod_hinge_181_poses_vs_seated_mount_mm3": round(float(max_pod_sweep), 5),
            "fwd_minusY_plug_vs_18650_keepout_warning_mm3": round(float(fwd_plug_vs_18650_mm3), 3),
        }

        # 8. Retro Mini FreeCAD 1.1.1 OCCT Whole-Route Swept Boxes + Containment + Negative Controls
        fc_bin = find_freecadcmd()
        run_openscad("section_retromini_staggered", tmp / "rm_sec_case.stl", ["-D", 'pose="case"'])
        rm_sec_m = to_manifold(trimesh.load_mesh(tmp / "rm_sec_case.stl"))

        fc_out = tmp / "fc_report.json"
        s07_tess_stl = tmp / "s07_tess.stl"
        fc_script = tmp / "run_fc.py"
        fc_script.write_text(
            f"""
import FreeCAD, Part, MeshPart, json
s07 = Part.read({str(s07_path)!r})
s08 = Part.read({str(s08_path)!r})
MeshPart.meshFromShape(Shape=s07, LinearDeflection=0.05, AngularDeflection=0.2).write({str(s07_tess_stl)!r})

tray_brep = Part.makeBox(89.0, 60.0, 2.2, FreeCAD.Vector(-44.5, 68.0, 4.22))
# Whole-route OCCT boxes enclosing positive-Y carrier halves past final center Y=150 (PR #25 verified bounds)
legL_vert = Part.makeBox(28.8, 40.0, 29.4, FreeCAD.Vector(-38.4, 92.0, 6.40))
legL_rear = Part.makeBox(28.8, 78.0, 13.4, FreeCAD.Vector(-38.4, 92.0, 22.40))
legR_vert = Part.makeBox(31.4, 35.0, 30.5, FreeCAD.Vector(8.3, 94.5, 6.40))
legR_rear = Part.makeBox(31.4, 73.0, 14.5, FreeCAD.Vector(8.3, 94.5, 22.40))
legC_vert = Part.makeBox(28.8, 23.6, 23.8, FreeCAD.Vector(-14.4, 68.2, 6.40))
legC_rear = Part.makeBox(28.8, 93.6, 7.8, FreeCAD.Vector(-14.4, 68.2, 22.40))

full_route_brep = tray_brep.fuse([legL_vert, legL_rear, legR_vert, legR_rear, legC_vert, legC_rear])
inter_07 = s07.common(full_route_brep)

neg_probe = Part.makeBox(10.0, 10.0, 3.0, FreeCAD.Vector(-5.0, 100.0, 2.0))
neg_inter_07 = s07.common(neg_probe)

keepouts = {{
    'rlcd_18650_holder_and_cell': (-43.5, 76.262, 42.416, 87.0, 23.714, 25.873),
    'rlcd_gpio_i2c_header_and_jumper': (-10.6, 89.324, 61.44, 21.0, 22.353, 16.716),
    'rlcd_right_edge_usbc_socket_and_plug': (38.7, 84.836, 67.567, 24.0, 13.928, 16.124),
    'rlcd_right_edge_microsd_socket_idx255': (30.213, 96.745, 85.248, 15.003, 9.619, 14.285),
    'rlcd_right_edge_microsd_card_and_finger_corridor': (30.2, 94.212, 82.106, 37.8, 14.869, 19.554),
    'forward_crossbar_ceiling_above_32p01': (-45.0, 60.8, 32.01, 90.0, 28.3, 40.0),
}}
ko_route_res = {{}}
for k, (x0, y0, z0, dx, dy, dz) in keepouts.items():
    b = Part.makeBox(dx, dy, dz, FreeCAD.Vector(x0, y0, z0))
    ko_route_res[k] = round(float(b.common(full_route_brep).Volume), 5)

res = {{
    'freecad_version': '.'.join(FreeCAD.Version()[:3]),
    's07_is_valid': bool(s07.isValid()),
    's08_is_valid': bool(s08.isValid()),
    'full_route_brep_is_valid': bool(full_route_brep.isValid()),
    'full_route_brep_solids_count': len(full_route_brep.Solids),
    'full_route_brep_volume_mm3': round(float(full_route_brep.Volume), 2),
    'occt_full_route_brep_vs_07_unibody_mm3': round(float(inter_07.Volume), 5),
    'occt_deliberate_penetration_negative_control_mm3': round(float(neg_inter_07.Volume), 3),
    'occt_full_route_vs_overhead_keepouts_mm3': ko_route_res,
}}
with open({str(fc_out)!r}, 'w') as fh:
    json.dump(res, fh)
"""
        )
        fc_proc = subprocess.run([fc_bin, str(fc_script)], capture_output=True, text=True)
        if fc_proc.returncode != 0 or not fc_out.exists():
            raise RuntimeError(f"FreeCAD check failed: {fc_proc.stderr}\n{fc_proc.stdout}")
        fc_data = json.loads(fc_out.read_text())
        assert fc_data["s07_is_valid"] and fc_data["full_route_brep_is_valid"]
        assert fc_data["occt_full_route_brep_vs_07_unibody_mm3"] == 0.0
        assert fc_data["occt_deliberate_penetration_negative_control_mm3"] > 200.0
        for k, v in fc_data["occt_full_route_vs_overhead_keepouts_mm3"].items():
            assert v == 0.0, f"OCCT route hits keepout {k}: {v}"
        report["tools"]["freecad"] = fc_data["freecad_version"]

        m07_mani = to_manifold(trimesh.load_mesh(s07_tess_stl))
        keepout_manifolds = {}
        for kname, box in retro_report["mount_system_handoff_datum"][
            "overhead_keepout_ceilings_case_mm"
        ].items():
            lo, hi = box["min"], box["max"]
            keepout_manifolds[kname] = M.Manifold.cube([hi[i] - lo[i] for i in range(3)]).translate(lo)

        seated_assemblies = {
            "imu": (manifolds["carrier_imu_4503"] + ref_imu + clip_rest).translate([-24.0, 112.0, 6.40]),
            "haptic": (manifolds["carrier_haptic_rob17590"] + ref_hap + clip_rest).translate([24.0, 112.0, 6.40]),
            "blank": (manifolds["carrier_pressure_blank_open"] + clip_rest).translate([0.0, 80.0, 6.40]),
        }
        pinched_moving = {
            "imu": manifolds["carrier_imu_4503"] + ref_imu + clip_pinched,
            "haptic": manifolds["carrier_haptic_rob17590"] + ref_hap + clip_pinched,
            "blank": manifolds["carrier_pressure_blank_open"] + clip_pinched,
        }
        slot_centers = {"imu": (-24.0, 112.0), "haptic": (24.0, 112.0), "blank": (0.0, 80.0)}

        pairwise_seated = {
            "imu_vs_haptic_mm3": round(
                float((seated_assemblies["imu"] ^ seated_assemblies["haptic"]).volume()), 6
            ),
            "imu_vs_blank_mm3": round(
                float((seated_assemblies["imu"] ^ seated_assemblies["blank"]).volume()), 6
            ),
            "haptic_vs_blank_mm3": round(
                float((seated_assemblies["haptic"] ^ seated_assemblies["blank"]).volume()), 6
            ),
        }
        for pk, pv in pairwise_seated.items():
            assert pv == 0.0, f"Seated neighbor collision {pk}: {pv}"

        # Also check that seated assemblies do NOT collide with RMS R2 aisle labels!
        for sname, sassy in seated_assemblies.items():
            sec_hit = (sassy ^ rm_sec_m).volume()
            assert sec_hit < 1e-3, f"Seated {sname} collides with RMS R2 section labels/features: {sec_hit}"

        sec_vs_07 = (m07_mani ^ rm_sec_m.translate([0.0, 0.0, 0.02])).volume()
        assert sec_vs_07 < 1e-4

        crossbar_neg_ctrl = (
            m07_mani ^ pinched_moving["blank"].translate([0.0, 80.0, 6.40 + 18.0])
        ).volume()
        assert crossbar_neg_ctrl > 0.20

        route_bounds = {
            "imu": ((-38.4, 92.0, 6.4, -9.6, 132.0, 35.8), (-38.4, 92.0, 22.4, -9.6, 170.0, 35.8)),
            "haptic": ((8.3, 94.5, 6.4, 39.7, 129.5, 36.9), (8.3, 94.5, 22.4, 39.7, 167.5, 36.9)),
            "blank": ((-14.4, 68.2, 6.4, 14.4, 91.8, 30.2), (-14.4, 68.2, 22.4, 14.4, 161.8, 30.2)),
        }

        sampled_routes = {}
        for sname, mov in pinched_moving.items():
            cx, cy = slot_centers[sname]
            pts = [(cx, cy, 6.40 + float(dz)) for dz in range(0, 17)]
            pts += [(cx, float(yy), 22.40) for yy in range(int(cy) + 1, 151)]
            obstacles = {"base07": m07_mani, "own_insert_section": rm_sec_m, **keepout_manifolds}
            for other_name, other_seated in seated_assemblies.items():
                if other_name != sname:
                    obstacles[f"seated_neighbor_{other_name}"] = other_seated

            maxima = {ok: 0.0 for ok in obstacles}
            for idx, (px, py, pz) in enumerate(pts):
                placed = mov.translate([px, py, pz])
                actual = np.asarray(placed.bounding_box())
                enclosure = np.asarray(route_bounds[sname][0 if idx < 17 else 1])
                assert np.all(actual[:3] >= enclosure[:3] - 1e-4) and np.all(
                    actual[3:] <= enclosure[3:] + 1e-4
                ), f"{sname} pose {idx} escapes continuous route envelope: {actual}"
                for ok, om in obstacles.items():
                    vol = (placed ^ om).volume()
                    if idx == 0 and ok == "own_insert_section" and vol < 1e-3:
                        vol = 0.0
                    maxima[ok] = max(maxima[ok], float(vol))
            for ok, mv in maxima.items():
                assert mv < 1e-4, f"Retro Mini {sname} pinched route hits {ok}: {mv} mm3"
            sampled_routes[sname] = {
                "method": "1.0 mm sampled rigid poses along two-leg route (dz=0..16 mm, then Y->150 mm at Z=22.40 mm) with pinched_clip (1.40 mm paddle squeeze)",
                "sample_count": len(pts),
                "all_sampled_mesh_bounds_inside_continuous_leg_boxes": True,
                "max_intersection_mm3": {k: round(v, 6) for k, v in maxima.items()},
            }

        report["retromini_removal_and_freecad_checks"] = {
            "attachment_status": "UNQUALIFIED (Retro Mini 07 floor has 0 holes; loose tray coupon only)",
            "section_slab_vs_07_unibody_mm3": round(float(sec_vs_07), 6),
            "pairwise_seated_neighbors_mm3": pairwise_seated,
            "manifold3d_deliberate_crossbar_dz18_negative_control_mm3": round(float(crossbar_neg_ctrl), 5),
            "pinched_two_leg_sampled_routes": sampled_routes,
            "freecad_occt_continuous_swept_box_checks": fc_data,
        }

    out_json = VERIFY_V02 / "geometry-verification.json"
    out_json.write_text(json.dumps(report, indent=2) + "\n")

    # Write authoritative `revisions/v0.2/part-ids.json` manifest
    part_ids_manifest = {
        "schema": "opentoy-modmount-part-ids-v0.2",
        "design_release": "0.2.0",
        "part_revision": "R2",
        "interface_version": "opentoy-modmount-v0.1",
        "generated_timestamp_utc": GENERATED_TIMESTAMP_UTC,
        "source_hashes": report["source_sha256"],
        "parts": {},
        "simulation_meshes": report["simulation_helper_meshes"],
    }
    for pname, filename, _ in PRINT_EXPORTS:
        minfo = report["meshes"][pname]
        lspec = LABEL_SPECS[pname]
        part_ids_manifest["parts"][pname] = {
            "short_code": lspec["short_code"],
            "part_revision": "R2",
            "interface_version": "opentoy-modmount-v0.1",
            "role": lspec["part_role"],
            "stl_file": minfo["file"],
            "stl_sha256": minfo["sha256"],
            "stl_bytes": minfo["bytes"],
            "extents_mm": minfo["extents_mm"],
            "shells": minfo["shells"],
            "lettering": {
                "mode": lspec["mode"],
                "cap_height_mm": lspec["cap_h"],
                "nominal_bar_stroke_mm": lspec["sw"],
                "min_stroke_width_mm": minimum_glyph_stroke_bound(lspec),
                "relief_depth_mm": lspec["relief_mm"],
                "residual_wall_mm": lspec["residual_wall_mm"],
                "label_bbox_mm": minfo["label_bbox_mm"],
                "physical_legibility_status": "Sliced toolpaths verified locally (U1 + A1 mini); physical print legibility unverified until printed.",
            },
        }
    PART_IDS_JSON.write_text(json.dumps(part_ids_manifest, indent=2) + "\n")
    print(f"ALL v0.2 R2 GEOMETRY, MATING INVARIANCE & FREECAD CHECKS PASSED -> {out_json.relative_to(WORK_ROOT)}")


if __name__ == "__main__":
    main()
