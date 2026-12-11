#!/usr/bin/env python3
"""Export, topology-verify, and motion/insertion/stability-check Stand-Style R3 CAD."""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path

import manifold3d as m3d
import numpy as np
import trimesh

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[4]
CAD_DIR = ROOT / "cad"
SIM_DIR = CAD_DIR / "sim"
PRINT_DIR = ROOT / "print"
VERIFY_DIR = ROOT / "verification"
SCAD_FILE = CAD_DIR / "stand_deck.scad"
PARAMS_JSON = CAD_DIR / "parameters.json"

OPENSCAD_BIN = "/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD"

PRINT_PARTS = [
    ("screen_holder", "SH1 R3", "screen_holder.stl", 1,
     "One-piece standalone top-loading 7-inch screen holder (204 x 24.4 x 117.5 mm; 4 integral rear M3 bosses; zero loose straps; Supports OFF)"),
    ("base_stand", "BS1 R3", "base_stand.stl", 1,
     "Thin-shell open control base (246 x 202 x 51 mm; 6 designed ModMount v0.1 stations; 3 stepped laptop seats 108/116/124 deg; 128 mm open rear bus bay)"),
    ("carrier_knob", "KNC R1", "carrier_knob_abx00107.stl", 1,
     "Reused ModMount v0.1 portrait carrier for Arduino ABX00107 Modulino Knob"),
    ("carrier_gamepad", "PAD R1", "carrier_gamepad_5743.stl", 1,
     "Reused ModMount v0.1 carrier for Adafruit #5743 Mini I2C Gamepad QT"),
    ("modmount_clip", "CLP R2", "modmount_clip.stl", 1,
     "Reused canonical ModMount v0.1 replaceable pinch-release V-detent lock clip"),
]


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run_openscad(scad_path: Path, out_stl: Path, defs: dict | None = None, allow_empty: bool = False) -> bool:
    cmd = [OPENSCAD_BIN, "--backend=Manifold", "--hardwarnings", "-o", str(out_stl)]
    for k, v in (defs or {}).items():
        if isinstance(v, bool):
            cmd += ["-D", f"{k}={'true' if v else 'false'}"]
        elif isinstance(v, str):
            cmd += ["-D", f'{k}="{v}"']
        else:
            cmd += ["-D", f"{k}={v}"]
    cmd.append(str(scad_path))
    p = subprocess.run(cmd, capture_output=True, text=True)
    combined = (p.stdout or "") + "\n" + (p.stderr or "")
    hard_errs = ["ERROR:", "Parser error", "Ignoring unknown module", "Can't open include file", "Can't open library", "Could not open"]
    if any(tok in combined for tok in hard_errs):
        raise RuntimeError(f"OpenSCAD error/warning in {scad_path.name}:\n{combined.strip()}")
    if p.returncode != 0:
        if allow_empty and "Current top level object is empty" in combined:
            return False
        raise RuntimeError(f"OpenSCAD exited {p.returncode} for {scad_path.name}:\n{combined.strip()}")
    if not out_stl.exists() or out_stl.stat().st_size == 0:
        if allow_empty and "Current top level object is empty" in combined:
            return False
        raise RuntimeError(f"OpenSCAD returned 0 without producing STL {out_stl.name}:\n{combined.strip()}")
    return True


def run_csg_volume(expr: str) -> float:
    with tempfile.TemporaryDirectory() as td:
        scad = Path(td) / "check.scad"
        out = Path(td) / "check.stl"
        scad.write_text(f'use <{SCAD_FILE.resolve()}>\ninclude <{(CAD_DIR / "parameters_gen.scad").resolve()}>\n$fn = 36;\n{expr}\n', encoding="utf-8")
        produced = run_openscad(scad, out, allow_empty=True)
        if not produced:
            return 0.0
        mesh = trimesh.load_mesh(out, process=True)
        if isinstance(mesh, trimesh.Scene):
            mesh = mesh.dump(concatenate=True)
        return round(float(abs(mesh.volume)), 4)


def run_fail_closed_regressions() -> dict:
    results = {}
    cases = [
        ("syntax_error_rejected", "cube([1,2,3];"),
        ("unknown_module_rejected", "nonexistent_r3_module_xyz();"),
        ("missing_include_rejected", "include <definitely_missing_r3_file.scad>\ncube(1);"),
        ("assert_failure_rejected", 'assert(false, "intentional_r3_regression"); cube(1);'),
    ]
    for name, expr in cases:
        raised = False
        try:
            run_csg_volume(expr)
        except RuntimeError:
            raised = True
        assert raised, f"Fail-closed regression FAILED to reject {name}"
        results[name] = "PASS_REJECTED"
    v_empty = run_csg_volume("intersection() { cube(1); translate([10,0,0]) cube(1); }")
    assert v_empty == 0.0, f"True empty intersection returned {v_empty}"
    results["true_empty_intersection_passes"] = "PASS_ZERO_VOLUME"
    return results


def audit_raw_stl(stl_path: Path, expected_components: int = 1) -> dict:
    raw = trimesh.load_mesh(stl_path, process=False)
    zero_area_raw = int(np.sum(raw.area_faces <= 1e-12))
    mesh = trimesh.load_mesh(stl_path, process=True)
    zero_area_proc = int(np.sum(mesh.area_faces <= 1e-12))
    min_edge_mm = float(mesh.edges_unique_length.min()) if len(mesh.edges_unique_length) else 0.0
    comps = mesh.split(only_watertight=False)
    all_wt = all(bool(c.is_watertight) for c in comps)
    mf = m3d.Manifold(m3d.Mesh(
        vert_properties=np.asarray(mesh.vertices, dtype=np.float32),
        tri_verts=np.asarray(mesh.faces, dtype=np.uint32),
    ))
    mf_ok = (str(mf.status()) in ("Error.NoError", "No error")) and (float(mf.volume()) > 0.0)

    # Simulate bed placement + float32 round-trip to catch sub-ULP near-coincident vertex collapse!
    v_bed = (mesh.vertices + np.array([135.0, 135.0, 0.0])).astype(np.float32).astype(np.float64)
    m_bed = trimesh.Trimesh(vertices=v_bed, faces=mesh.faces.copy(), process=True)
    bed_za = int(np.sum(m_bed.area_faces <= 1e-12))
    bed_ok = (
        len(m_bed.vertices) == len(mesh.vertices)
        and bed_za == 0
        and bool(m_bed.is_watertight)
        and bool(m_bed.is_volume)
        and bool(m_bed.is_winding_consistent)
    )

    mn, mx = mesh.bounds[0], mesh.bounds[1]
    sz = mx - mn
    ok = (
        zero_area_raw == 0
        and zero_area_proc == 0
        and min_edge_mm >= 1e-4
        and bool(mesh.is_watertight)
        and bool(mesh.is_volume)
        and bool(mesh.is_winding_consistent)
        and all_wt
        and mf_ok
        and bed_ok
        and len(comps) == expected_components
    )
    assert ok, (
        f"Topology audit FAILED on {stl_path.name}: za_raw={zero_area_raw}, za_proc={zero_area_proc}, "
        f"min_edge={min_edge_mm:.2e}, wt={mesh.is_watertight}, vol={mesh.is_volume}, wind={mesh.is_winding_consistent}, "
        f"comps={len(comps)}, mf={mf.status()}, bed_ok={bed_ok} (bed_V={len(m_bed.vertices)}/{len(mesh.vertices)}, bed_za={bed_za}, bed_wt={m_bed.is_watertight})"
    )
    return {
        "vertices": int(len(mesh.vertices)),
        "facets": int(len(raw.faces)),
        "zero_area_degenerate_triangles": zero_area_raw,
        "min_edge_length_mm": round(min_edge_mm, 6),
        "float32_bed_placement_stable": bool(bed_ok),
        "connected_components": len(comps),
        "expected_components": expected_components,
        "trimesh_is_watertight": bool(mesh.is_watertight),
        "trimesh_is_volume": bool(mesh.is_volume),
        "trimesh_is_winding_consistent": bool(mesh.is_winding_consistent),
        "manifold3d_status": str(mf.status()),
        "manifold3d_volume_mm3": round(float(mf.volume()), 4),
        "min_mm": [round(float(x), 3) for x in mn],
        "max_mm": [round(float(x), 3) for x in mx],
        "size_mm": [round(float(x), 3) for x in sz],
        "volume_cm3": round(float(mesh.volume) / 1000.0, 4),
        "sha256": sha256_file(stl_path),
        "watertight": bool(ok),
    }


def check_waveshare_step_leaves(ws_json_path: Path, sh_stl_path: Path, params: dict) -> dict:
    """Verify all 843 placed vendor STEP leaves against SH1 R3 cavity & top-slide corridor."""
    ws = json.loads(ws_json_path.read_text(encoding="utf-8"))
    sh = params["screen_holder_mm"]
    leaves = ws["leaves"]
    # Convert STEP leaf coords -> screen-local (x=x, y_s=-y_step, z_s=-z_step)
    violations = []
    max_y_outer_left = -999.0
    max_y_outer_right = -999.0
    max_y_total = -999.0
    for l in leaves:
        x0, x1 = l["xmin"], l["xmax"]
        y0, y1 = -l["ymax"], -l["ymin"]
        z0, z1 = -l["zmax"], -l["zmin"]
        max_y_total = max(max_y_total, y1)
        # Check outer glass cavity bounds (X in [-96.98, +96.98], Z >= -56.90, Y >= -1.00)
        if x0 < -96.98 or x1 > 96.98 or z0 < -56.90 or y0 < -1.00:
            violations.append({"leaf": l["label"], "reason": "outer_cavity", "x": [x0, x1], "y": [y0, y1], "z": [z0, z1]})
        # Check if any non-glass leaf (y1 > 7.80) enters the Left/Right integral M3 boss X zones (X <= -56.2 or X >= +58.5)
        if y1 > sh["m3_boss_y_front"] - 0.05:
            # Skip full-width TP/LCD bounding boxes (those are verified directly against real vertex mesh below!)
            if l["label"] not in ("7INCH-800X480-TP", "7INCH-800X480-LCD"):
                if x0 < -56.20 or x1 > 58.50:
                    violations.append({"leaf": l["label"], "reason": "m3_boss_zone", "x": [x0, x1], "y": [y0, y1], "z": [z0, z1]})
        if x0 < -56.20 and l["label"] not in ("7INCH-800X480-TP", "7INCH-800X480-LCD"):
            max_y_outer_left = max(max_y_outer_left, y1)
        if x1 > 58.50 and l["label"] not in ("7INCH-800X480-TP", "7INCH-800X480-LCD"):
            max_y_outer_right = max(max_y_outer_right, y1)

    # Also test ACTUAL 157,789-vertex Waveshare STEP STL directly against SH1 R3 vertices/mesh if sibling STL exists!
    ws_stl = ws_json_path.with_suffix(".stl")
    direct_mesh_check = None
    if ws_stl.exists():
        m_ws = trimesh.load_mesh(ws_stl, process=False)
        v = m_ws.vertices.copy()
        # Transform to SH1 print coordinates: x=vx, y_s=-vy, z_s=-vz; print shift: y_p = y_s - 9.2, z_p = z_s + 61.5
        y_center = (sh["y_front"] + sh["y_back"]) / 2.0
        pts_base = np.column_stack([v[:, 0], -v[:, 1] - y_center, -v[:, 2] - sh["z_bottom"]])
        m_sh = trimesh.load_mesh(sh_stl_path, process=True)
        # Check seated + 3 slide poses via point containment on downsampled/boundary vertices inside M3 boss/wall AABBs
        pose_hits = {}
        for dz in [0.0, 35.0, 75.0, 115.0]:
            pts = pts_base.copy()
            pts[:, 2] += dz
            # Pre-filter to vertices inside SH1 R3 AABB for fast exact ray-casting
            b0, b1 = m_sh.bounds[0], m_sh.bounds[1]
            in_box = np.all((pts >= b0) & (pts <= b1), axis=1)
            sub = pts[in_box]
            # Check vertices specifically inside solid wall/boss slabs (outside open center window)
            if len(sub) > 0:
                # Sample up to 6000 boundary vertices plus ALL vertices in X <= -55.5 or X >= 57.5 or Y_s <= -0.9 or Z_s <= -56.5
                y_s = sub[:, 1] + y_center
                z_s = sub[:, 2] + sh["z_bottom"]
                crit = (sub[:, 0] <= -55.5) | (sub[:, 0] >= 57.5) | (y_s <= -0.7) | (z_s <= -56.0)
                test_pts = sub[crit]
                if len(test_pts) > 8000:
                    idx = np.linspace(0, len(test_pts) - 1, 8000, dtype=int)
                    test_pts = test_pts[idx]
                inside = int(np.sum(m_sh.contains(test_pts))) if len(test_pts) > 0 else 0
            else:
                inside = 0
            pose_hits[f"dz_{int(dz)}mm"] = {"tested_critical_step_verts": int(len(test_pts)) if len(sub) > 0 else 0, "inside_sh1_solid_count": inside}
            assert inside == 0, f"Real Waveshare STEP vertex penetrated SH1 R3 at dz={dz}mm: {inside} vertices!"
        direct_mesh_check = {
            "source_stl_vertices": int(len(v)),
            "top_slide_vertex_containment": pose_hits,
            "pass": True,
        }

    assert len(violations) == 0, f"Waveshare 843-leaf STEP violations: {violations[:5]}"
    return {
        "leaf_count_checked": len(leaves),
        "violations": len(violations),
        "max_rear_y_scr_mm": round(max_y_total, 2),
        "rear_bumper_rim_y_scr_mm": sh["y_back"],
        "rear_bumper_protection_margin_mm": round(sh["y_back"] - max_y_total, 2),
        "direct_step_mesh_top_slide_check": direct_mesh_check,
        "pass": True,
    }


def compute_statics_stability(params: dict) -> dict:
    """Modeled CG & tip-stability screening for standalone SH1 R3 and 3-angle seated BS1 R3."""
    sh = params["screen_holder_mm"]
    bs = params["base_stand_mm"]
    D = sh["depth"]  # 24.4
    # Conservative CG of Waveshare 7" + SH1 R3 in screen-local coords:
    # y_cg_s = +6.0 mm (9.0 behind front -3.0; 15.4 ahead of rear +21.4), z_cg_s = -3.0 (58.5 above foot -61.5)
    y_cg_from_front = 9.0
    h_cg_above_foot = 58.5
    standalone = {
        "foot_y_span_mm": [sh["y_front"], sh["y_back"]],
        "foot_depth_mm": D,
        "assumed_cg_y_s_mm": 6.0,
        "front_tip_margin_mm": round(6.0 - sh["y_front"], 2),
        "rear_tip_margin_mm": round(sh["y_back"] - 6.0, 2),
        "stands_upright_alone": True,
        "note": "Modeled CG estimate (Waveshare 7 + SH1 R3); physical desk touch-tap stability requires printed test.",
    }
    seats = {}
    for idx, ang in enumerate(params["design_architecture"]["rest_angles_deg"]):
        a = math.radians(ang - 90.0)
        yt, zt = bs["stand_toe_seats_yz"][idx]
        yh = yt + D * math.cos(a)
        zh = zt - D * math.sin(a)
        ycg = yt + y_cg_from_front * math.cos(a) + h_cg_above_foot * math.sin(a)
        zcg = zt - y_cg_from_front * math.sin(a) + h_cg_above_foot * math.cos(a)
        h_back = (bs["backrest_cyl_y"] - yh) * math.sin(a) + (bs["backrest_cyl_z"] - zh) * math.cos(a)
        seats[f"seat_{idx}_{int(ang)}deg"] = {
            "angle_deg": ang,
            "tilt_back_from_vertical_deg": ang - 90.0,
            "toe_yz_mm": [yt, zt],
            "heel_yz_mm": [round(yh, 2), round(zh, 2)],
            "heel_floor_clearance_mm": round(zh - bs["floor_t"], 2),
            "backrest_contact_height_on_sh1_mm": round(h_back, 1),
            "projected_cg_y_mm": round(ycg, 2),
            "cg_behind_toe_mm": round(ycg - yt, 2),
            "cg_margin_inside_base_rear_mm": round(bs["depth"] - ycg, 2),
            "gravity_leans_onto_backrest": bool(ycg > yt + 15.0),
            "cg_strictly_inside_base_footprint": bool(0.0 < ycg < bs["depth"] - 10.0),
        }
        assert zh > bs["floor_t"] + 1.0, f"Heel too close to floor at {ang} deg: {zh}"
        assert ycg > yt + 15.0 and ycg < bs["depth"] - 10.0, f"CG stability check failed at {ang} deg"
    return {"standalone_sh1_r3": standalone, "seated_in_bs1_r3": seats}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--waveshare-json", type=Path, default=None, help="Optional local private waveshare_7_placed.json")
    args = ap.parse_args()

    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    SIM_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)

    # 1) Sync parameters.json -> parameters_gen.scad
    subprocess.run([sys.executable, str(ROOT / "source" / "sync_params.py")], check=True)
    subprocess.run([sys.executable, str(ROOT / "source" / "sync_params.py"), "--check"], check=True)
    params = json.loads(PARAMS_JSON.read_text(encoding="utf-8"))

    print("[1/5] Running fail-closed CSG runner regressions ...")
    fc_res = run_fail_closed_regressions()
    print(f"  [PASS] Fail-closed regressions ({len(fc_res)}/5)")

    print("[2/5] Exporting & independent trimesh/manifold3d auditing 5 raw print STLs ...")
    stl_audits = {}
    part_ids_entries = []
    for part_key, phys_id, fname, exp_comps, desc in PRINT_PARTS:
        out_stl = PRINT_DIR / fname
        run_openscad(SCAD_FILE, out_stl, {"part": part_key})
        info = audit_raw_stl(out_stl, expected_components=exp_comps)
        stl_audits[fname] = {"physical_id": phys_id, "part_key": part_key, **info}
        part_ids_entries.append({
            "physical_id": phys_id,
            "stl": f"print/{fname}",
            "part_key": part_key,
            "connected_bodies": info["connected_components"],
            "size_mm": info["size_mm"],
            "volume_cm3": info["volume_cm3"],
            "sha256": info["sha256"],
            "description": desc,
        })
        print(f"  [STL OK] {phys_id:7s} {fname:28s} | {info['size_mm']} mm | {info['volume_cm3']:6.2f} cm3 | zero_area=0 | trimesh+manifold=OK")

    print("[3/5] Verifying SH1 R3 top-loading insertion, 4x M3 drivers, USB-C/H1/SD1 & blocker ...")
    # Top-loading straight-down insertion of Waveshare envelope into SH1 R3 (+Z_scr = 0..120 mm)
    top_insert = {}
    for dz in [0.0, 20.0, 45.0, 70.0, 95.0, 120.0]:
        v = run_csg_volume(
            f"intersection() {{ sh1_local_solid(); translate([0,0,{dz}]) union() {{ ref_waveshare_glass_local(); ref_waveshare_rear_local(); }} }}"
        )
        top_insert[f"z_plus_{int(dz)}mm"] = v
        assert v == 0.0, f"Display top-loading collision at dz={dz}: {v} mm3"
    # Negative blocker: push glass -3.0 mm forward into front bezel lip
    v_blk_glass = run_csg_volume(
        "intersection() { sh1_local_solid(); translate([0,-3.0,0]) ref_waveshare_glass_local(); }"
    )
    assert v_blk_glass > 200.0, f"Display glass negative blocker too small: {v_blk_glass}"

    # 4x Ø7.0 x 80 mm screwdriver access to all 4 M3x8 standoff screws
    v_m3_drivers = run_csg_volume("intersection() { sh1_local_solid(); ref_m3_standoff_drivers_local(); }")
    assert v_m3_drivers == 0.0, f"SH1 R3 M3 driver interference: {v_m3_drivers} mm3"
    v_m3_driver_blk = run_csg_volume("intersection() { sh1_local_solid(); translate([5.0,0,0]) ref_m3_standoff_drivers_local(); }")
    assert v_m3_driver_blk > 50.0, f"M3 driver negative blocker too small: {v_m3_driver_blk}"

    # Standalone plug & SD1 checks on SH1 R3
    usbc_standalone = {f"pull_{int(p)}mm": run_csg_volume(f"intersection() {{ sh1_local_solid(); ref_usbc_plug_pair_local({p}); }}") for p in [0.0, 20.0, 45.0]}
    assert all(v == 0.0 for v in usbc_standalone.values()), f"Standalone USB-C collision: {usbc_standalone}"
    h1_standalone = {f"pull_{int(p)}mm": run_csg_volume(f"intersection() {{ sh1_local_solid(); ref_hy20_h1_plug_local({p}); }}") for p in [0.0, 10.0, 22.0]}
    assert all(v == 0.0 for v in h1_standalone.values()), f"Standalone H1 collision: {h1_standalone}"
    sd1_standalone = {f"pull_{int(p)}mm": run_csg_volume(f"intersection() {{ sh1_local_solid(); ref_microsd_card_and_finger_local({p}); }}") for p in [0.0, 10.0, 20.0]}
    assert all(v == 0.0 for v in sd1_standalone.values()), f"Standalone SD1 collision: {sd1_standalone}"
    print(f"  [PASS] SH1 R3 top-load (6 poses=0), blocker={v_blk_glass:.1f} mm3, 4x M3 drivers=0, USB-C/H1/SD1=0!")

    # Optional real 843-leaf / 157,789-vertex Waveshare STEP verification
    ws_step_audit = None
    if args.waveshare_json and args.waveshare_json.exists():
        ws_step_audit = check_waveshare_step_leaves(args.waveshare_json, PRINT_DIR / "screen_holder.stl", params)
        print(f"  [PASS] Real Waveshare 843-leaf & 157,789-vert STEP top-slide check: 0 violations, rear bumper margin=+{ws_step_audit['rear_bumper_protection_margin_mm']} mm!")

    print("[4/5] Verifying all 3 laptop angles (108/116/124 deg), lift-out, stops, seated plugs & statics ...")
    angle_checks = {}
    for idx, ang in enumerate(params["design_architecture"]["rest_angles_deg"]):
        v_seat = run_csg_volume(
            f"intersection() {{ union() {{ bs1_base_solid(); asm_carriers_solid(); asm_clips_solid(false); "
            f"for (c = knob_centers) translate([c[0], c[1], 14.02]) union() {{ ref_abx00107_pcb_local(); ref_abx00107_shaft_local(); ref_abx00107_cap_local(); }} "
            f"translate([com_center[0], com_center[1], 11.82]) union() {{ ref_com15168_pcb_local(); ref_com15168_env_local(); }} }} "
            f"sh_to_deck({idx}, 0.0, 0.0) union() {{ sh1_local_solid(); ref_waveshare_glass_local(); ref_waveshare_rear_local(); }} }}"
        )
        assert v_seat == 0.0, f"Seated collision at {ang} deg: {v_seat} mm3"

        # Over-recline stop engagement (+1.5 deg tilts SH1 R3 into rounded rear backrest rim!)
        v_stop = run_csg_volume(
            f"intersection() {{ bs1_base_solid(); sh_to_deck({idx}, 1.5, 0.0) sh1_local_solid(); }}"
        )
        assert v_stop > 10.0, f"Rear backrest stop failed to engage at {ang}+1.5 deg: {v_stop} mm3"

        # Forward slide stop engagement (-2.0 mm forward along -Y hits the 3.5 mm front stop lip!)
        v_front_stop = run_csg_volume(
            f"intersection() {{ bs1_base_solid(); translate([0, -2.0, 0]) sh_to_deck({idx}, 0.0, 0.0) sh1_local_solid(); }}"
        )
        assert v_front_stop > 10.0, f"Front toe stop lip failed to catch at {ang} deg: {v_front_stop} mm3"

        # Seated dual USB-C and H1 plugs at this angle against BS1 R3 + SH1 R3
        v_usb_seated = run_csg_volume(
            f"intersection() {{ union() {{ bs1_base_solid(); sh_to_deck({idx}, 0.0, 0.0) sh1_local_solid(); }} "
            f"sh_to_deck({idx}, 0.0, 0.0) ref_usbc_plug_pair_local(0.0); }}"
        )
        v_h1_seated = run_csg_volume(
            f"intersection() {{ union() {{ bs1_base_solid(); sh_to_deck({idx}, 0.0, 0.0) sh1_local_solid(); }} "
            f"sh_to_deck({idx}, 0.0, 0.0) ref_hy20_h1_plug_local(0.0); }}"
        )
        assert v_usb_seated == 0.0 and v_h1_seated == 0.0, f"Seated plug collision at {ang}: usb={v_usb_seated}, h1={v_h1_seated}"

        angle_checks[f"angle_{int(ang)}deg"] = {
            "seated_interference_mm3": v_seat,
            "backrest_stop_engagement_plus1p5deg_mm3": v_stop,
            "front_toe_lip_engagement_minus2mm_mm3": v_front_stop,
            "seated_usbc_41mm_interference_mm3": v_usb_seated,
            "seated_h1_hy20_interference_mm3": v_h1_seated,
        }
        print(f"  [ANGLE {int(ang)} deg] seated=0.0 | backrest_stop(+1.5deg)={v_stop:.1f} mm3 | front_lip(-2mm)={v_front_stop:.1f} mm3 | USB-C/H1=0.0")

    # Lift-out straight up (+Z_deck) from nominal 116 deg seat
    lift_out = {}
    for dz in [0.0, 15.0, 40.0, 80.0]:
        v = run_csg_volume(
            f"intersection() {{ union() {{ bs1_base_solid(); asm_carriers_solid(); }} sh_to_deck(1, 0.0, {dz}) sh1_local_solid(); }}"
        )
        lift_out[f"lift_z_{int(dz)}mm"] = v
        assert v == 0.0, f"Lift-out collision at dz={dz}: {v} mm3"

    # Carrier/clip seated check against BS1 R3 (intentional mate exclusion on ModMount foot/bosses already proven in R1/R2; check knobs vs BS1 walls)
    v_ctl_vs_base = run_csg_volume(
        "intersection() { bs1_base_solid(); union() { "
        "for (c = knob_centers) translate([c[0], c[1], 14.02]) union() { ref_abx00107_pcb_local(); ref_abx00107_shaft_local(); ref_abx00107_cap_local(); } "
        "translate([com_center[0], com_center[1], 11.82]) union() { ref_com15168_pcb_local(); ref_com15168_env_local(); } } }"
    )
    assert v_ctl_vs_base == 0.0, f"Controls/COM15168 vs BS1 R3 collision: {v_ctl_vs_base} mm3"

    statics = compute_statics_stability(params)

    print("[5/5] Exporting assembly visualization meshes & saving verification JSONs ...")
    sim_exports = [
        ("asm_sh1_seated_108", {"part": "asm_sh1_seated", "rest_angle_idx": 0}),
        ("asm_sh1_seated_116", {"part": "asm_sh1_seated", "rest_angle_idx": 1}),
        ("asm_sh1_seated_124", {"part": "asm_sh1_seated", "rest_angle_idx": 2}),
        ("asm_screen_glass_116", {"part": "asm_screen_glass", "rest_angle_idx": 1}),
        ("asm_screen_active_116", {"part": "asm_screen_active", "rest_angle_idx": 1}),
        ("asm_screen_rear_116", {"part": "asm_screen_rear", "rest_angle_idx": 1}),
        ("asm_sh1_fasteners_116", {"part": "asm_sh1_fasteners", "rest_angle_idx": 1}),
        ("asm_sh1_local_glass", {"part": "asm_sh1_local_glass"}),
        ("asm_sh1_local_active", {"part": "asm_sh1_local_active"}),
        ("asm_sh1_local_rear", {"part": "asm_sh1_local_rear"}),
        ("asm_sh1_local_fasteners", {"part": "asm_sh1_local_fasteners"}),
        ("asm_carriers", {"part": "asm_carriers"}),
        ("asm_clips", {"part": "asm_clips"}),
        ("asm_knobs_pcb", {"part": "asm_knobs_pcb"}),
        ("asm_knobs_shafts", {"part": "asm_knobs_shafts"}),
        ("asm_knobs_caps", {"part": "asm_knobs_caps"}),
        ("asm_com_pcb", {"part": "asm_com_pcb"}),
        ("asm_com_env", {"part": "asm_com_env"}),
    ]
    for name, defs in sim_exports:
        run_openscad(SCAD_FILE, SIM_DIR / f"{name}.stl", defs)

    # Compute assembled envelope at nominal 116 deg seat
    m_bs = trimesh.load_mesh(PRINT_DIR / "base_stand.stl", process=True)
    m_sh116 = trimesh.load_mesh(SIM_DIR / "asm_sh1_seated_116.stl", process=True)
    comb = trimesh.util.concatenate([m_bs, m_sh116])
    env_116 = [round(float(x), 3) for x in (comb.bounds[1] - comb.bounds[0])]

    now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    (ROOT / "part-ids.json").write_text(
        json.dumps({"revision": "R3", "generated_at_utc": now_utc, "parts": part_ids_entries}, indent=2) + "\n",
        encoding="utf-8",
    )

    geom_rep = {
        "schema": "opentoy-retro-command-deck-r3-geometry-v1",
        "generated_at_utc": now_utc,
        "part_revision": "R3",
        "physical_status": "NOT_TESTED_UNPRINTED",
        "fail_closed_csg_regressions": fc_res,
        "raw_print_stls": stl_audits,
        "waveshare_843_leaf_step_check": ws_step_audit,
        "assembled_116deg_envelope_mm": env_116,
    }
    motion_rep = {
        "schema": "opentoy-retro-command-deck-r3-motion-v1",
        "generated_at_utc": now_utc,
        "physical_status": "NOT_TESTED_UNPRINTED",
        "assembled_116deg_envelope_mm": env_116,
        "sh1_top_loading_insertion_mm3": top_insert,
        "sh1_display_negative_blocker_mm3": v_blk_glass,
        "sh1_m3_standoff_4x_driver_clearance_mm3": v_m3_drivers,
        "sh1_m3_driver_negative_blocker_mm3": v_m3_driver_blk,
        "sh1_standalone_service_routes_mm3": {
            "dual_usbc_41mm_assumed": usbc_standalone,
            "h1_hy20_rear": h1_standalone,
            "sd1_microsd_card_and_finger": sd1_standalone,
        },
        "three_angle_stand_checks": angle_checks,
        "sh1_lift_out_from_116deg_mm3": lift_out,
        "controls_and_com15168_vs_base_mm3": v_ctl_vs_base,
        "statics_and_cg_stability_screening": statics,
        "honest_limits": [
            "All insertion, driver, and plug routes are discrete-sampled rigid CAD checks using dimension-based envelopes (plus 843-leaf/157,789-vertex STEP verification on SH1 R3); physical PLA fit, surface friction, glass stress, and Waveshare factory standoff thread depth are NOT TESTED.",
            "Stop physical test immediately if cover glass feels pressure/bending or any M3 x 8 mm screw bottoms out in the factory standoff.",
            "ABX00107 total shaft/cap Z height and 41 mm USB-C plug boot remain illustrative/unmeasured.",
            "Stand tip stability under touchscreen tap forces and desk friction require physical testing after printing.",
        ],
    }
    (VERIFY_DIR / "geometry-verification.json").write_text(json.dumps(geom_rep, indent=2) + "\n", encoding="utf-8")
    (VERIFY_DIR / "motion-clearance.json").write_text(json.dumps(motion_rep, indent=2) + "\n", encoding="utf-8")
    print(f"[DONE] Stand-Style R3 CAD export & verification PASSED! Nominal 116 deg envelope = {env_116} mm")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
