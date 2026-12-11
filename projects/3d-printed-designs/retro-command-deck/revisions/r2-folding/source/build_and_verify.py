#!/usr/bin/env python3
"""Export and strictly verify Folding Command Deck R2 CAD STLs (coupons-only OR full set).

Runs under Python with numpy, trimesh, and manifold3d (e.g. `uv run --with numpy --with trimesh --with manifold3d python3 ...`).
Zero private paths are ever written into public JSON outputs.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path

import manifold3d
import numpy as np
import trimesh

SCRIPT_DIR = Path(__file__).resolve().parent
R2_DIR = SCRIPT_DIR.parent
DECK_DIR = R2_DIR.parents[1]
REPO_ROOT = R2_DIR.parents[4]
CAD_DIR = R2_DIR / "cad"
SIM_DIR = CAD_DIR / "sim"
PRINT_DIR = R2_DIR / "print"
VERIFY_DIR = R2_DIR / "verification"
SCAD_PATH = CAD_DIR / "folding_deck.scad"

MM_PRINT_DIR = REPO_ROOT / "projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/print"
CANONICAL_MODMOUNT_CLIP = MM_PRINT_DIR / "modmount_clip.stl"
CANONICAL_MODMOUNT_SUB = MM_PRINT_DIR / "coupon_substrate_3x3.stl"
GAMEPAD_STL = REPO_ROOT / "hardware/qwiic-oled/source/5743-mini-gamepad-qt.stl"

sys.path.insert(0, str(SCRIPT_DIR))
import sync_params  # noqa: E402

COUPON_PARTS = [
    ("coupon_hinge_025", "coupon_hinge_025.stl", "H1 R2", 2, "Localized captured-trunnion PIP hinge coupon: 0.25 mm radial (0.50 mm diametral) clearance"),
    ("coupon_hinge_035", "coupon_hinge_035.stl", "H2 R2", 2, "Localized captured-trunnion PIP hinge coupon & nominal production hinge: 0.35 mm radial (0.70 mm diametral)"),
    ("coupon_hinge_045", "coupon_hinge_045.stl", "H3 R2", 2, "Localized captured-trunnion PIP hinge coupon: 0.45 mm radial (0.90 mm diametral) clearance"),
    ("coupon_lip_corner", "coupon_lip_corner.stl", "LC1 R2", 1, "Thin-shell broad retaining-lip corner coupon: R7.89 glass corner, 3 mm lip, stop ear, USB-C edge & SB1L ledge"),
    ("retainer_strap_left", "retainer_strap_left.stl", "SB1L R2", 1, "Reusable slim 3.4 mm left rear M3 standoff clamp strap (qty 2 in full lid)"),
    ("coupon_hinge_socket", "coupon_hinge_socket.stl", "HS1 R2", 1, "Representative broad base hinge tower pocket & M3x8 retention coupon"),
]

FULL_EXTRA_PARTS = [
    ("retainer_strap_right", "retainer_strap_right.stl", "SB1R R2", 1, "Slim 3.4 mm right rear M3 standoff clamp strap (qty 2 in full lid)"),
    ("base_shell", "base_shell.stl", "TB1 R2", 1, "Thin-shell folding control base (246 x 168 x 47 mm w/ stop & hinge towers; 1.6 mm thin walls/floor; 6 designed ModMount stations)"),
    ("lid_shell", "lid_shell.stl", "SL1 R2", 1, "Thin-shell rear-loading 7-inch folding screen lid (206 x 127.5 x 22.5 mm + top corner stop/lift ears; 3 mm broad front lip)"),
    ("carrier_knob", "carrier_knob_abx00107.stl", "KNC R1", 1, "Reused manifold supportless ModMount carrier for Arduino Modulino Knob ABX00107"),
    ("carrier_gamepad", "carrier_gamepad_5743.stl", "PAD R1", 1, "Reused manifold supportless ModMount carrier for Adafruit #5743 Mini Gamepad QT"),
    ("modmount_clip", "modmount_clip.stl", "CLP R2", 1, "Canonical unchanged flat-printed ModMount v0.1 pinch-release clip (0.000 mm3 symdiff vs modmount_v02)"),
]


def find_openscad() -> str:
    found = shutil.which("openscad")
    if found:
        return found
    for fb in ["/opt/homebrew/bin/openscad", "/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD"]:
        if os.path.exists(fb):
            return fb
    raise FileNotFoundError("OpenSCAD binary not found")


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def inspect_stl_trimesh_manifold(path: Path, expected_components: int | None = None) -> dict:
    """Strict independent raw binary STL topology audit using trimesh (process=True, NO degenerate filtering!)
    AND manifold3d.Manifold verification, plus connected-component count."""
    mesh = trimesh.load_mesh(path, file_type="stl", process=True)
    assert isinstance(mesh, trimesh.Trimesh), f"Not a Trimesh: {path}"
    tris = mesh.triangles
    n = len(tris)
    if n == 0:
        return {"empty": True, "facets": 0, "volume_mm3": 0.0, "watertight": False}

    # Raw triangle check (no process=True vertex merging hiding degenerates)
    raw = trimesh.load_mesh(path, file_type="stl", process=False)
    v0, v1, v2 = raw.triangles[:, 0], raw.triangles[:, 1], raw.triangles[:, 2]
    areas = 0.5 * np.linalg.norm(np.cross(v1 - v0, v2 - v0), axis=1)
    zero_area = int(np.sum(areas < 1e-10))

    # Connected bodies check (critical for PIP hinges: must be exact 2 distinct moving bodies!)
    comps = mesh.split(only_watertight=False)
    comp_vols = sorted([round(float(c.volume), 3) for c in comps], reverse=True)
    all_comps_wt = all(bool(c.is_watertight and c.is_volume and c.volume > 0) for c in comps)

    # Independent Manifold3D check
    mf = manifold3d.Manifold(
        manifold3d.Mesh(
            vert_properties=np.asarray(mesh.vertices, dtype=np.float32),
            tri_verts=np.asarray(mesh.faces, dtype=np.uint32),
        )
    )
    mf_ok = (mf.status() == manifold3d.Error.NoError) and (mf.volume() > 0.0)

    mn, mx = mesh.bounds[0], mesh.bounds[1]
    sz = mx - mn
    ok = (
        zero_area == 0
        and bool(mesh.is_watertight)
        and bool(mesh.is_volume)
        and all_comps_wt
        and mf_ok
        and (expected_components is None or len(comps) == expected_components)
    )
    return {
        "empty": False,
        "facets": int(len(raw.faces)),
        "processed_facets": int(len(mesh.faces)),
        "unique_vertices": int(len(mesh.vertices)),
        "zero_area_degenerate_triangles": zero_area,
        "connected_components": len(comps),
        "expected_components": expected_components,
        "component_volumes_mm3": comp_vols,
        "trimesh_is_watertight": bool(mesh.is_watertight),
        "trimesh_is_volume": bool(mesh.is_volume),
        "all_components_watertight": bool(all_comps_wt),
        "manifold3d_status": str(mf.status()),
        "manifold3d_volume_mm3": round(float(mf.volume()), 4),
        "min_mm": [round(float(x), 3) for x in mn],
        "max_mm": [round(float(x), 3) for x in mx],
        "size_mm": [round(float(x), 3) for x in sz],
        "volume_mm3": round(float(mesh.volume), 4),
        "volume_cm3": round(float(mesh.volume) / 1000.0, 4),
        "watertight": bool(ok),
    }


def export_scad_part(openscad: str, part: str, out_stl: Path, extra_defs: dict[str, str | float] | None = None) -> None:
    cmd = [openscad, "--export-format", "binstl", "-D", f'part="{part}"']
    if extra_defs:
        for k, v in extra_defs.items():
            cmd += ["-D", f'{k}="{v}"' if isinstance(v, str) else f"{k}={v}"]
    cmd += ["-o", str(out_stl), str(SCAD_PATH)]
    res = subprocess.run(cmd, capture_output=True, text=True)
    stderr = res.stderr or ""
    if res.returncode != 0 or ("ERROR:" in stderr) or ("WARNING: Ignoring unknown module" in stderr) or ("Can't open include file" in stderr):
        raise RuntimeError(f"OpenSCAD export failed for {part} (rc={res.returncode}):\n{res.stdout}\n{stderr}")
    if not out_stl.exists() or out_stl.stat().st_size < 84:
        raise RuntimeError(f"OpenSCAD emitted missing/empty STL for {part}:\n{stderr}")


def run_csg_expr(openscad: str, body_scad: str, expr: str, tmpdir: Path, tag: str) -> dict:
    """Strictly fail-closed CSG evaluator: rejects syntax errors, unknown modules, missing includes,
    failed assertions, and non-zero crashes even when no STL is written."""
    scad_f = tmpdir / f"csg_{tag}.scad"
    stl_f = tmpdir / f"csg_{tag}.stl"
    scad_f.write_text(f"{body_scad}\n{expr}\n", encoding="utf-8")
    if stl_f.exists():
        stl_f.unlink()
    res = subprocess.run([openscad, "--export-format", "binstl", "-o", str(stl_f), str(scad_f)], capture_output=True, text=True)
    stderr = res.stderr or ""
    fail_markers = [
        "ERROR:",
        "Parser error",
        "Assertion",
        "Ignoring unknown module",
        "Ignoring unknown function",
        "Ignoring unknown variable",
        "Can't find include file",
        "Can't open include file",
        "Can't find library",
        "Can't open library",
    ]
    for m in fail_markers:
        if m in stderr:
            raise RuntimeError(f"OpenSCAD CSG fail-closed error ({m}) in {tag}:\n{stderr}")
    is_intentional_empty = ("Current top level object is empty" in stderr) and (res.returncode in (0, 1))
    if is_intentional_empty and (not stl_f.exists()):
        return {"empty": True, "facets": 0, "volume_mm3": 0.0}
    if res.returncode != 0 or (not stl_f.exists()):
        raise RuntimeError(f"OpenSCAD CSG failed without intentional empty result in {tag} (rc={res.returncode}):\n{stderr}")
    mesh = trimesh.load_mesh(stl_f, file_type="stl", process=True)
    vol = float(abs(mesh.volume)) if len(mesh.faces) > 0 else 0.0
    mn, mx = (mesh.bounds[0].tolist(), mesh.bounds[1].tolist()) if len(mesh.faces) > 0 else ([0, 0, 0], [0, 0, 0])
    return {
        "empty": len(mesh.faces) == 0,
        "facets": int(len(mesh.faces)),
        "volume_mm3": round(vol, 4),
        "min_mm": [round(float(x), 3) for x in mn],
        "max_mm": [round(float(x), 3) for x in mx],
    }


def make_body_scad() -> str:
    lines = SCAD_PATH.read_text(encoding="utf-8").splitlines()
    cut = next(i for i, l in enumerate(lines) if "// EXPORT DISPATCH" in l)
    out = []
    for line in lines[:cut]:
        if line.strip().startswith("include <parameters_gen.scad>"):
            out.append(f"include <{CAD_DIR / 'parameters_gen.scad'}>")
        elif "modmount_v02.scad" in line and line.strip().startswith("use <"):
            mm_abs = (CAD_DIR / "../../../../modular-accessory-mounts/revisions/v0.2/cad/modmount_v02.scad").resolve()
            out.append(f"use <{mm_abs}>")
        else:
            out.append(line)
    return "\n".join(out)


def cross_check_waveshare_step(waveshare_json: Path) -> dict:
    data = json.loads(waveshare_json.read_text(encoding="utf-8"))
    violations = []
    max_rear_y = -1e9
    for leaf in data["leaves"]:
        x0, x1 = leaf["xmin"], leaf["xmax"]
        y0, y1 = -leaf["ymax"], -leaf["ymin"]
        z0, z1 = -leaf["zmax"], -leaf["zmin"]
        if y1 > max_rear_y:
            max_rear_y = y1
        if y0 < -0.84 or y1 > 20.50 or x0 < -96.98 or x1 > 96.98 or z0 < -56.90 or z1 > 54.86:
            violations.append({"leaf": leaf["label"], "x": [x0, x1], "y": [y0, y1], "z": [z0, z1]})
    return {
        "method": "axis_aligned_bounding_box_leaf_check_against_sl1_r2_rear_cavity",
        "leaves_checked": int(data["leaf_count"]),
        "verified_max_rear_y_mm": round(max_rear_y, 3),
        "lid_rear_rim_y_mm": 20.50,
        "rear_clearance_margin_mm": round(20.50 - max_rear_y, 3),
        "rear_loading_cavity_xy_mm": [193.96, 111.76],
        "violations_count": len(violations),
        "violations": violations[:10],
        "pass": len(violations) == 0,
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--coupons-only", action="store_true", help="Export and verify Stage 1 coupons only (Milestone 1)")
    ap.add_argument("--waveshare-json", type=Path, default=None, help="Optional local private waveshare_7_placed.json")
    args = ap.parse_args()

    openscad = find_openscad()
    ver_out = subprocess.run([openscad, "--version"], capture_output=True, text=True)
    openscad_ver = (ver_out.stdout + ver_out.stderr).strip()

    print("[1/6] Syncing & verifying authoritative cad/parameters.json -> cad/parameters_gen.scad ...")
    params = sync_params.sync_and_verify()

    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    SIM_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)

    target_parts = COUPON_PARTS if args.coupons_only else (COUPON_PARTS + FULL_EXTRA_PARTS)
    print(f"[2/6] Exporting & inspecting {len(target_parts)} raw binary STLs via trimesh + manifold3d ...")
    print_report = {}
    part_ids = []
    for part_key, fname, phys_id, exp_comps, desc in target_parts:
        out_stl = PRINT_DIR / fname
        export_scad_part(openscad, part_key, out_stl)
        mi = inspect_stl_trimesh_manifold(out_stl, expected_components=exp_comps)
        assert mi["watertight"], f"FAILED raw mesh check on {fname}: {mi}"
        assert abs(mi["min_mm"][2]) <= 0.05, f"{fname} not flat on Z=0: zmin={mi['min_mm'][2]}"
        sha = sha256_file(out_stl)
        print_report[fname] = {"part_key": part_key, "physical_id": phys_id, "description": desc, "sha256": sha, "bytes": out_stl.stat().st_size, **mi}
        part_ids.append({"physical_id": phys_id, "stl": f"print/{fname}", "part_key": part_key, "connected_bodies": mi["connected_components"], "size_mm": mi["size_mm"], "volume_cm3": mi["volume_cm3"], "sha256": sha, "description": desc})
        sz = mi["size_mm"]
        print(f"  [{phys_id:7s}] {fname:28s} bodies={mi['connected_components']} | {sz[0]:6.2f}x{sz[1]:6.2f}x{sz[2]:5.2f} mm | vol={mi['volume_cm3']:6.2f} cm3 | zero_area=0 | trimesh+manifold=OK")

    body_scad = make_body_scad()
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)

        print("[3/6] Running fail-closed CSG runner regressions (syntax, unknown module, missing include, assert, empty) ...")
        csg_regs = {}
        for rname, bad_expr in [
            ("invalid_syntax_raises", "bad_syntax((( ;"),
            ("unknown_module_raises", "nonexistent_module_xyz();"),
            ("missing_include_raises", "include <definitely_missing_file_xyz.scad>; cube(1);"),
            ("failed_assert_raises", 'assert(false, "reg_fail"); cube(1);'),
        ]:
            raised = False
            try:
                run_csg_expr(openscad, "", bad_expr, tmp, f"reg_{rname}")
            except RuntimeError:
                raised = True
            assert raised, f"FAIL-OPEN REGRESSION: {rname} did NOT raise!"
            csg_regs[rname] = True
        true_empty = run_csg_expr(openscad, "", "intersection() { cube(2); translate([50,0,0]) cube(2); }", tmp, "reg_empty")
        assert true_empty["empty"] and true_empty["volume_mm3"] == 0.0
        csg_regs["true_empty_passes"] = True
        csg_regs["pass"] = True
        print("  [PASS] All 5 fail-closed CSG runner regressions PASSED")

        print("[4/6] Verifying PIP hinge coupons (H25/H35/H45 R2): 0..110 deg sweep, 115 deg hard stop, 6-dir geometric capture & HS1 R2 pocket ...")
        hinge_audit = {}
        for variant in params["hinge_pip_mm"]["gap_study_variants"]:
            vid = variant["id"]
            gr = variant["radial_clearance_mm"]
            tag = vid.replace(" ", "_")

            # 1) Sampled motion sweep 0..110 deg (every 10 deg + 104 deg print pose)
            sweep = []
            for ang in [0.0, 10.0, 20.0, 30.0, 40.0, 50.0, 60.0, 70.0, 80.0, 90.0, 100.0, 104.0, 110.0]:
                r = run_csg_expr(
                    openscad, body_scad,
                    f'intersection() {{ hinge_base_body({gr}, "{vid}"); hinge_lid_body({ang}, {gr}); }}',
                    tmp, f"{tag}_a{int(ang)}",
                )
                assert r["volume_mm3"] < 0.001, f"Hinge {vid} self-collision at {ang} deg: {r}"
                sweep.append({"angle_deg": ang, "overlap_mm3": r["volume_mm3"], "pass": True})

            # 2) Positive open hard-stop blocker at 115 deg (must collide with broad stop shoulder!)
            r_stop = run_csg_expr(
                openscad, body_scad,
                f'intersection() {{ hinge_base_body({gr}, "{vid}"); hinge_lid_body(115.0, {gr}); }}',
                tmp, f"{tag}_stop115",
            )
            assert r_stop["volume_mm3"] > 10.0, f"Hinge {vid} 110 deg hard stop did not engage at 115 deg: {r_stop}"

            # 3) Sampled 6-axis (+/-2.0 mm translation along +/-X, +/-Y, +/-Z) geometric capture check (not continuous or force proof)
            cap_dirs = {}
            for dname, vec in [
                ("+x", [2.0, 0.0, 0.0]), ("-x", [-2.0, 0.0, 0.0]),
                ("+y", [0.0, 2.0, 0.0]), ("-y", [0.0, -2.0, 0.0]),
                ("+z", [0.0, 0.0, 2.0]), ("-z", [0.0, 0.0, -2.0]),
            ]:
                rc = run_csg_expr(
                    openscad, body_scad,
                    f'intersection() {{ hinge_base_body({gr}, "{vid}"); translate([{vec[0]}, {vec[1]}, {vec[2]}]) hinge_lid_body(104.0, {gr}); }}',
                    tmp, f"{tag}_cap_{dname.replace('+','p').replace('-','m')}",
                )
                assert rc["volume_mm3"] > 10.0, f"Hinge {vid} NOT captured in {dname}: {rc}"
                cap_dirs[dname] = rc["volume_mm3"]

            hinge_audit[vid] = {
                "radial_clearance_mm": gr,
                "diametral_clearance_mm": variant["diametral_clearance_mm"],
                "cone_normal_clearance_mm": variant["cone_normal_clearance_mm"],
                "flat_cheek_axial_gap_mm": variant["flat_cheek_axial_gap_mm"],
                "sweep_0_to_110_deg": {"poses_checked": len(sweep), "max_overlap_mm3": max(s["overlap_mm3"] for s in sweep), "pass": True},
                "open_stop_engagement_115deg_mm3": r_stop["volume_mm3"],
                "geometric_capture_2mm_shift_mm3": cap_dirs,
                "pass": True,
            }
            print(f"  [PASS] {vid}: 13 sweep poses 0..110 deg=0.000 mm3 | 115 deg hard stop={r_stop['volume_mm3']:.1f} mm3 | 6-dir capture min={min(cap_dirs.values()):.1f} mm3")

        # Broad hinge socket coupon (HS1 R2) vs full labeled Body A Base Flange (mapped into coupon frame)
        r_hs = run_csg_expr(
            openscad, body_scad,
            'intersection() { coupon_hinge_socket_print(); translate([0, 4.0, 23.0]) rotate([0, 0, -90]) rotate([90, 0, 0]) translate([0, 0, -11.0]) hinge_base_body(0.35, "H2 R2"); }',
            tmp, "hs1_fit",
        )
        assert r_hs["volume_mm3"] < 0.001, f"HS1 R2 pocket collision with Body A Base Flange: {r_hs}"

        # Broad retaining-lip coupon (LC1 R2) vs Waveshare cover glass + rear PCB + SB1L R2 strap
        r_lc = run_csg_expr(
            openscad, body_scad,
            'intersection() { coupon_lip_corner_print(); screen_local_to_print() union() { ref_waveshare_glass_local(); ref_waveshare_rear_local(); asm_straps_local(0.0); } }',
            tmp, "lc1_fit",
        )
        assert r_lc["volume_mm3"] < 0.001, f"LC1 R2 corner coupon collision with display/strap: {r_lc}"

        # Positive negative-control blocker on coupon
        r_blk = run_csg_expr(
            openscad, body_scad,
            'intersection() { coupon_hinge_socket_print(); translate([0, -17.0, 3.0]) cube([4.0, 4.0, 4.0], center=true); }',
            tmp, "neg_blk_coupon",
        )
        assert abs(r_blk["volume_mm3"] - 64.0) < 0.5, f"Coupon negative blocker failed: {r_blk}"
        print(f"  [PASS] HS1 R2 pocket fit=0.000 mm3 | LC1 R2 glass/strap fit=0.000 mm3 | Negative blocker={r_blk['volume_mm3']:.1f} mm3")

        coupon_report = {
            "schema": "opentoy-retro-command-deck-r2-coupon-v1",
            "generated_at_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "part_revision": "R2",
            "openscad_version": openscad_ver,
            "physical_status": "not_tested_unprinted",
            "parameter_parity_verified": True,
            "coupon_stls": {k: v for k, v in print_report.items() if any(k == c[1] for c in COUPON_PARTS)},
            "csg_fail_closed_regressions": csg_regs,
            "pip_hinge_gap_study_audit": hinge_audit,
            "hs1_pocket_clearance_mm3": r_hs["volume_mm3"],
            "lc1_corner_glass_and_strap_clearance_mm3": r_lc["volume_mm3"],
            "negative_blocker_64mm3": r_blk["volume_mm3"],
            "pass": True,
        }
        c_txt = json.dumps(coupon_report, indent=2) + "\n"
        assert ("/" + "Users/") not in c_txt
        (VERIFY_DIR / "coupon-verification.json").write_text(c_txt, encoding="utf-8")

        if args.coupons_only:
            print("[DONE] Stage 1 Coupon-only export & verification PASSED!")
            return 0

        # =====================================================================
        # FULL R2 CONSOLE MOTION, INSERTION, STOPS, PLUGS & MODMOUNT CHECKS
        # =====================================================================
        print("[5/6] Exporting full R2 open & folded sim meshes + verifying motion sweep, closed stops, rear insertion & plugs ...")
        sim_specs = [
            ("asm_base_shell", {}),
            ("asm_hinges_base", {}),
            ("asm_carriers", {}),
            ("asm_clips", {}),
            ("asm_clips_pinched", {}),
            ("asm_knobs_pcb", {}),
            ("asm_knobs_shafts", {}),
            ("asm_knobs_caps", {}),
            ("asm_future_com_pcb", {}),
            ("asm_future_com_env", {}),
            # Open pose (110 deg)
            ("asm_hinges_lid", {"hinge_angle_deg": 110.0}, "asm_hinges_lid_open.stl"),
            ("asm_lid_shell", {"hinge_angle_deg": 110.0}, "asm_lid_shell_open.stl"),
            ("asm_straps", {"hinge_angle_deg": 110.0}, "asm_straps_open.stl"),
            ("asm_screen_glass", {"hinge_angle_deg": 110.0}, "asm_screen_glass_open.stl"),
            ("asm_screen_rear", {"hinge_angle_deg": 110.0}, "asm_screen_rear_open.stl"),
            # Folded travel pose (0 deg)
            ("asm_hinges_lid", {"hinge_angle_deg": 0.0}, "asm_hinges_lid_folded.stl"),
            ("asm_lid_shell", {"hinge_angle_deg": 0.0}, "asm_lid_shell_folded.stl"),
            ("asm_straps", {"hinge_angle_deg": 0.0}, "asm_straps_folded.stl"),
            ("asm_screen_glass", {"hinge_angle_deg": 0.0}, "asm_screen_glass_folded.stl"),
            ("asm_screen_rear", {"hinge_angle_deg": 0.0}, "asm_screen_rear_folded.stl"),
        ]
        sim_bounds = {}
        for item in sim_specs:
            p = item[0]
            defs = item[1]
            fname = item[2] if len(item) == 3 else f"{p}.stl"
            out_stl = SIM_DIR / fname
            export_scad_part(openscad, p, out_stl, extra_defs=defs)
            m = trimesh.load_mesh(out_stl, file_type="stl", process=True)
            sim_bounds[fname] = {
                "min_mm": [round(float(x), 3) for x in m.bounds[0]],
                "max_mm": [round(float(x), 3) for x in m.bounds[1]],
                "size_mm": [round(float(x), 3) for x in (m.bounds[1] - m.bounds[0])],
            }

        # Exact closed-pose clearance measurements directly from exported STLs!
        cap_zmax = sim_bounds["asm_knobs_caps.stl"]["max_mm"][2]
        com_zmax = sim_bounds["asm_future_com_env.stl"]["max_mm"][2]
        gp_mesh = trimesh.load_mesh(GAMEPAD_STL, file_type="stl", process=True)
        gp_zmax = round(11.82 + float(gp_mesh.bounds[1][2] - gp_mesh.bounds[0][2]), 3)
        lid_folded_zmin = sim_bounds["asm_lid_shell_folded.stl"]["min_mm"][2]
        glass_folded_zmin = sim_bounds["asm_screen_glass_folded.stl"]["min_mm"][2]
        closed_clearances = {
            "lid_bezel_folded_z_min_mm": lid_folded_zmin,
            "cover_glass_folded_z_min_mm": glass_folded_zmin,
            "tallest_illustrative_knob_cap_z_max_mm": cap_zmax,
            "bezel_to_illustrative_knob_cap_clearance_mm": round(lid_folded_zmin - cap_zmax, 3),
            "glass_to_illustrative_knob_cap_clearance_mm": round(glass_folded_zmin - cap_zmax, 3),
            "gamepad_5743_z_max_mm": gp_zmax,
            "bezel_to_gamepad_5743_clearance_mm": round(lid_folded_zmin - gp_zmax, 3),
            "future_com15168_32mm_env_z_max_mm": com_zmax,
            "bezel_to_future_com15168_clearance_mm": round(lid_folded_zmin - com_zmax, 3),
            "glass_to_future_com15168_clearance_mm": round(glass_folded_zmin - com_zmax, 3),
            "cap_height_uncertainty_note": "ABX00107 datasheet p.9 omits total shaft height and cap Z; +7.38 mm modeled bezel clearance (+8.58 mm to glass) exceeds the 4.0 mm target to absorb illustrative cap-height uncertainty.",
            "future_com15168_folded_clearance_disclosure": "UNQUALIFIED FOR FOLDED FIT: Future reserved COM-15168 32 mm envelope has only +1.58 mm modeled bezel clearance (+2.78 mm to glass), tighter than both the 4.0 mm initial target and installed knobs. Shell intentionally kept compact for installed controls rather than enlarged for a hypothetical future cap.",
        }
        assert closed_clearances["bezel_to_illustrative_knob_cap_clearance_mm"] >= 4.0, f"Closed cap clearance < 4 mm: {closed_clearances}"

        # Sampled full clamshell sweep (0..110 deg) of Lid assembly vs Base + Controls + Real #5743 STL + Future COM-15168!
        base_obstacles = (
            'union() { base_shell_solid(); asm_hinges_base_solid(); asm_carriers_solid(); '
            'for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) union() { ref_abx00107_pcb_local(); ref_abx00107_shaft_local(); ref_abx00107_cap_local(); } '
            f'translate([6.60, 14.57, pcb_z_gamepad]) import("{GAMEPAD_STL}"); '
            'translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) union() { ref_com15168_pcb_local(); ref_com15168_env_local(); } }'
        )
        clamshell_sweep = []
        for ang in [0.0, 15.0, 35.0, 60.0, 85.0, 100.0, 110.0]:
            rm = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ union() {{ asm_hinges_lid_solid({ang}); lid_to_deck({ang}) union() {{ lid_shell_local(); asm_straps_local(0.0); ref_waveshare_glass_local(); ref_waveshare_rear_local(); }} }} {base_obstacles} }}",
                tmp, f"deck_ang_{int(ang)}",
            )
            assert rm["volume_mm3"] < 0.05, f"Full deck collision at angle={ang} deg: {rm}"
            clamshell_sweep.append({"angle_deg": ang, "overlap_mm3": rm["volume_mm3"], "pass": True})

        # Positive closed-stop check: over-closing to -1.5 deg MUST hit perimeter stop ears on TB1 R2 (NOT glass or knob caps!)
        r_overclose_stops = run_csg_expr(
            openscad, body_scad,
            "intersection() { lid_to_deck(-1.5) lid_shell_local(); base_shell_solid(); }",
            tmp, "overclose_stops",
        )
        r_overclose_controls = run_csg_expr(
            openscad, body_scad,
            "intersection() { lid_to_deck(-1.5) union() { lid_shell_local(); ref_waveshare_glass_local(); } union() { for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) ref_abx00107_cap_local(); } }",
            tmp, "overclose_ctrls",
        )
        assert r_overclose_stops["volume_mm3"] > 10.0 and r_overclose_controls["volume_mm3"] < 0.001, (
            f"Closed perimeter stops check failed: stops={r_overclose_stops}, ctrls={r_overclose_controls}"
        )

        # Rear-loading display & SB1L/SB1R strap insertion routes into SL1 R2
        disp_route = []
        for dy in [0.0, 5.0, 15.0, 35.0, 65.0, 85.0]:
            rd = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ lid_shell_local(); translate([0, {dy}, 0]) union() {{ ref_waveshare_glass_local(); ref_waveshare_rear_local(); }} }}",
                tmp, f"disp_in_{int(dy)}",
            )
            assert rd["volume_mm3"] < 0.001, f"Display rear insertion blocked at dy={dy}: {rd}"
            disp_route.append({"pull_y_scr_mm": dy, "overlap_mm3": rd["volume_mm3"], "pass": True})

        strap_route = []
        for dy in [0.0, 5.0, 15.0, 35.0, 50.0]:
            rs = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ asm_straps_local({dy}); union() {{ lid_shell_local(); ref_waveshare_glass_local(); ref_waveshare_rear_local(); }} }}",
                tmp, f"strap_in_{int(dy)}",
            )
            assert rs["volume_mm3"] < 0.001, f"Strap installation blocked at dy={dy}: {rs}"
            strap_route.append({"pull_y_scr_mm": dy, "overlap_mm3": rs["overlap_mm3"] if "overlap_mm3" in rs else rs["volume_mm3"], "pass": True})

        # Plug & microSD trajectories: Open 110 deg (USB-C, H1, SD1) AND Folded 0 deg (stationary bench USB-C)
        plug_checks = {}
        for pname, pexpr, steps, ang_pose in [
            ("dual_usbc_open_110deg_minus_x", "lid_to_deck(110.0) ref_usbc_plug_pair_local({s})", [0.0, 15.0, 35.0], 110.0),
            ("dual_usbc_folded_0deg_bench_minus_x", "lid_to_deck(0.0) ref_usbc_plug_pair_local({s})", [0.0, 15.0, 35.0], 0.0),
            ("hy20_h1_open_110deg_plus_y", "lid_to_deck(110.0) ref_hy20_h1_plug_local({s})", [0.0, 10.0, 22.0], 110.0),
            ("microsd_sd1_open_110deg_card_and_finger_minus_z", "lid_to_deck(110.0) ref_microsd_card_and_finger_local({s})", [0.0, 8.0, 18.0], 110.0),
        ]:
            sres = []
            for s in steps:
                rp = run_csg_expr(
                    openscad, body_scad,
                    f"intersection() {{ {pexpr.format(s=s)}; union() {{ base_shell_solid(); asm_hinges_base_solid(); asm_hinges_lid_solid({ang_pose}); lid_to_deck({ang_pose}) union() {{ lid_shell_local(); asm_straps_local(0.0); }} }} }}",
                    tmp, f"plug_{pname}_{int(s)}",
                )
                assert rp["volume_mm3"] < 0.001, f"Plug {pname} blocked at s={s}: {rp}"
                sres.append({"pull_mm": s, "overlap_mm3": rp["volume_mm3"], "pass": True})
            plug_checks[pname] = sres

        # Staged Full Hinge-Subassembly Installation/Removal & Explicit Ø7.0 x 80 mm Screwdriver Access Checks!
        # Stage 1: Drop BOTH captive H2 R2 modules vertically (+Z_deck -> 0) into TB1 R2 open-top rear tower pockets (lid NOT attached)
        hng_base_install = []
        for dz in [0.0, 4.0, 12.0, 28.0, 45.0]:
            rh1 = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ translate([0, 0, {dz}]) union() {{ asm_hinges_base_solid(); asm_hinges_lid_solid(110.0); }} base_shell_solid(); }}",
                tmp, f"hng_st1_dz{int(dz)}",
            )
            assert rh1["volume_mm3"] < 0.001, f"Hinge Stage 1 vertical base install blocked at dz={dz}: {rh1}"
            hng_base_install.append({"lift_z_mm": dz, "overlap_mm3": rh1["volume_mm3"], "pass": True})

        # Stage 1 Driver Access: Ø7.0 x 80 mm vertical drivers onto BOTH Base Flange M3x8 screws (with H2 R2 leaves open at 110 deg)
        r_drv_base = run_csg_expr(
            openscad, body_scad,
            "intersection() { ref_hinge_base_drivers_deck(); union() { base_shell_solid(); asm_hinges_base_solid(); asm_hinges_lid_solid(110.0); } }",
            tmp, "drv_base_110",
        )
        assert r_drv_base["volume_mm3"] < 0.001, f"Base hinge screw driver blocked: {r_drv_base}"

        # Stage 2: Paired-Axis Lid Installation/Removal — slide SL1 R2 straight onto BOTH aligned H2 R2 Lid Feet simultaneously
        #          along -Y_scr at upright 75 deg (keeps Lid Foot M3x8 screw bores 100% clear of the 110 deg hard-stop shoulder!)
        lid_hinge_install = []
        for dy in [0.0, 4.0, 10.0, 22.0, 40.0]:
            rh2 = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ lid_to_deck(75.0) translate([0, -{dy}, 0]) lid_shell_local(); union() {{ base_shell_solid(); asm_hinges_base_solid(); asm_hinges_lid_solid(75.0); }} }}",
                tmp, f"hng_st2_dy{int(dy)}",
            )
            assert rh2["volume_mm3"] < 0.001, f"Hinge Stage 2 paired-axis lid install blocked at -Y_scr={dy}: {rh2}"
            lid_hinge_install.append({"slide_minus_y_scr_mm": dy, "overlap_mm3": rh2["volume_mm3"], "pass": True})

        # Stage 2 Driver Access: Ø7.0 x 80 mm drivers onto BOTH Lid Foot M3x8 screws at upright 75 deg (rear) AND folded 0 deg (top)
        # (At full 110 deg open, Body A's broad 110 deg hard-stop shoulder intentionally sits behind the Lid Foot; tilt lid to <=75 deg or 0 deg for tool access.)
        r_drv_lid_75 = run_csg_expr(
            openscad, body_scad,
            "intersection() { lid_to_deck(75.0) ref_hinge_lid_drivers_local(); union() { base_shell_solid(); asm_hinges_base_solid(); asm_hinges_lid_solid(75.0); lid_to_deck(75.0) union() { lid_shell_local(); asm_straps_local(0.0); ref_waveshare_glass_local(); ref_waveshare_rear_local(); } } }",
            tmp, "drv_lid_75",
        )
        r_drv_lid_fold = run_csg_expr(
            openscad, body_scad,
            "intersection() { lid_to_deck(0.0) ref_hinge_lid_drivers_local(); union() { base_shell_solid(); asm_hinges_base_solid(); asm_hinges_lid_solid(0.0); lid_to_deck(0.0) union() { lid_shell_local(); asm_straps_local(0.0); ref_waveshare_glass_local(); ref_waveshare_rear_local(); } } }",
            tmp, "drv_lid_fold",
        )
        assert r_drv_lid_75["volume_mm3"] < 0.001 and r_drv_lid_fold["volume_mm3"] < 0.001, (
            f"Lid hinge screw driver blocked: open75={r_drv_lid_75}, fold={r_drv_lid_fold}"
        )

        # Negative Blocker Control INSIDE Stage 2 hinge installation route (proves hinge route check catches real obstructions!)
        r_hng_blk = run_csg_expr(
            openscad, body_scad,
            "intersection() { lid_to_deck(75.0) translate([0, -10.0, 0]) lid_shell_local(); lid_to_deck(75.0) translate([88.0, -4.0, -61.6]) cube([10.0, 10.0, 10.0], center=true); }",
            tmp, "neg_blk_hng_route",
        )
        assert r_hng_blk["volume_mm3"] > 50.0, f"Hinge installation route negative blocker failed: {r_hng_blk}"

        # Conservative Parameterized Internal Cable / Slack Keepout Corridor Across 0..110 deg Fold/Unfold
        cable_keepout_sweep = []
        for ang in [0.0, 30.0, 60.0, 90.0, 110.0]:
            rck = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ ref_internal_cable_keepout_deck({ang}); union() {{ base_shell_solid(); asm_hinges_base_solid(); asm_hinges_lid_solid({ang}); lid_to_deck({ang}) union() {{ lid_shell_local(); asm_straps_local(0.0); }} asm_carriers_solid(); }} }}",
                tmp, f"cab_ang_{int(ang)}",
            )
            assert rck["volume_mm3"] < 0.001, f"Internal cable keepout blocked at angle={ang} deg: {rck}"
            cable_keepout_sweep.append({"angle_deg": ang, "overlap_mm3": rck["volume_mm3"], "pass": True})

        hinge_service_audit = {
            "sequence_requirement": "Both H2 R2 modules share a paired coaxial axis and constrained pockets: tilt SL1 R2 to 0 deg (folded) or ~75 deg (upright, clear of 110 deg hard-stop shoulder), remove 2x Lid Foot M3x8 screws, slide SL1 R2 off BOTH Lid Feet together along -Y_scr at ~75 deg, then pivot hinge leaves back to 110 deg, remove 2x Base Flange M3x8 screws vertically, and lift either/both hinges straight up (+Z_deck) out of TB1 R2. Never pry or pull a single hinge sideways while SL1 R2 is attached.",
            "stage_1_drop_both_hinges_into_tb1_z": {"method": "modeled_discrete_sampled (5 poses 0..45 mm +Z_deck)", "steps": hng_base_install, "pass": True},
            "stage_1_base_screw_drivers_7x80mm": {"overlap_mm3": r_drv_base["volume_mm3"], "pass": True},
            "stage_2_paired_axis_lid_slide_minus_y_scr": {"method": "modeled_discrete_sampled (5 poses 0..40 mm along -Y_scr at 75 deg upright)", "steps": lid_hinge_install, "pass": True},
            "stage_2_lid_screw_drivers_7x80mm": {"upright_75deg_overlap_mm3": r_drv_lid_75["volume_mm3"], "folded_0deg_overlap_mm3": r_drv_lid_fold["volume_mm3"], "note": "At full 110 deg open, Body A's broad hard-stop shoulder sits behind the Lid Foot screw; tilt to <=75 deg or 0 deg for unobstructed Ø7x80 mm tool access.", "pass": True},
            "hinge_route_negative_blocker_mm3": r_hng_blk["volume_mm3"],
            "pass": True,
        }
        print(f"  [PASS] Staged Hinge Install/Removal + 4x Ø7x80mm Drivers=0.000 mm3 (blocker={r_hng_blk['volume_mm3']:.1f} mm3) | Folded USB-C=0.000 mm3 | Internal Cable Keepout (5 poses)=0.000 mm3")

        # Canonical ModMount Boolean equivalence (CLP R2 + TB1 R2 station K2)
        ab_clip = run_csg_expr(openscad, body_scad, f'difference() {{ import("{PRINT_DIR / "modmount_clip.stl"}"); import("{CANONICAL_MODMOUNT_CLIP}"); }}', tmp, "eq_clip_ab")
        ba_clip = run_csg_expr(openscad, body_scad, f'difference() {{ import("{CANONICAL_MODMOUNT_CLIP}"); import("{PRINT_DIR / "modmount_clip.stl"}"); }}', tmp, "eq_clip_ba")
        assert ab_clip["volume_mm3"] < 0.01 and ba_clip["volume_mm3"] < 0.01

        # Static + Route Negative Blocker Controls
        r_blk_deck = run_csg_expr(
            openscad, body_scad,
            "intersection() { lid_to_deck(110.0) union() { ref_waveshare_glass_local(); ref_waveshare_rear_local(); } lid_to_deck(110.0) cube([10,10,10], center=true); }",
            tmp, "neg_blk_deck",
        )
        assert r_blk_deck["volume_mm3"] > 50.0

        step_check = None
        if args.waveshare_json and args.waveshare_json.exists():
            step_check = cross_check_waveshare_step(args.waveshare_json)
            assert step_check["pass"], f"843-leaf AABB check failed: {step_check}"

        open_min = [round(min(sim_bounds[k]["min_mm"][i] for k in ["asm_base_shell.stl", "asm_lid_shell_open.stl", "asm_hinges_base.stl"]), 3) for i in range(3)]
        open_max = [round(max(sim_bounds[k]["max_mm"][i] for k in ["asm_base_shell.stl", "asm_lid_shell_open.stl", "asm_hinges_base.stl"]), 3) for i in range(3)]
        fold_min = [round(min(sim_bounds[k]["min_mm"][i] for k in ["asm_base_shell.stl", "asm_lid_shell_folded.stl", "asm_hinges_base.stl"]), 3) for i in range(3)]
        fold_max = [round(max(sim_bounds[k]["max_mm"][i] for k in ["asm_base_shell.stl", "asm_lid_shell_folded.stl", "asm_hinges_base.stl"]), 3) for i in range(3)]

        print("[6/6] Writing verification/geometry-verification.json, verification/motion-clearance.json & part-ids.json ...")
        now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        motion_rep = {
            "schema": "opentoy-retro-command-deck-r2-motion-v1",
            "generated_at_utc": now_utc,
            "physical_status": "not_tested_unprinted",
            "open_110deg_envelope_mm": {"min": open_min, "max": open_max, "size": [round(open_max[i] - open_min[i], 3) for i in range(3)]},
            "folded_0deg_envelope_mm": {"min": fold_min, "max": fold_max, "size": [round(fold_max[i] - fold_min[i], 3) for i in range(3)]},
            "closed_pose_clearances": closed_clearances,
            "clamshell_0_to_110_deg_sweep": {"method": "modeled_discrete_sampled (7 poses 0..110 deg w/ lid, straps, display envelope, controls, #5743 STL & future COM-15168)", "steps": clamshell_sweep, "pass": True},
            "closed_perimeter_stop_verification": {
                "overclose_minus_1p5deg_stop_overlap_mm3": r_overclose_stops["volume_mm3"],
                "overclose_minus_1p5deg_knob_cap_overlap_mm3": r_overclose_controls["volume_mm3"],
                "pass": True,
            },
            "rear_display_insertion_route": {"method": "modeled_discrete_sampled (6 poses 0..85 mm, dimension-based display envelope into SL1 R2)", "steps": disp_route, "pass": True},
            "rear_strap_installation_route": {"method": "modeled_discrete_sampled (5 poses 0..50 mm, SB1L/SB1R onto SL1+display)", "steps": strap_route, "pass": True},
            "plug_and_sd1_trajectories": plug_checks,
            "staged_hinge_installation_removal_and_drivers": hinge_service_audit,
            "internal_cable_keepout_corridor_sweep": {
                "method": "modeled_discrete_sampled (5 poses 0..110 deg through 154 mm open central inter-hinge corridor; parameterized geometric keepout ONLY — real wire stiffness, bend radius & pinch fatigue NOT tested)",
                "steps": cable_keepout_sweep,
                "pass": True,
            },
            "pip_hinge_gap_study_audit": hinge_audit,
        }
        geom_rep = {
            "schema": "opentoy-retro-command-deck-r2-geometry-v1",
            "generated_at_utc": now_utc,
            "part_revision": "R2",
            "openscad_version": openscad_ver,
            "physical_status": "not_tested_unprinted",
            "parameter_parity_verified": True,
            "print_parts": print_report,
            "csg_fail_closed_regressions": csg_regs,
            "canonical_modmount_clip_equivalence_mm3": {"ab": ab_clip["volume_mm3"], "ba": ba_clip["volume_mm3"], "pass": True},
            "negative_blocker_controls": {"coupon_static_64mm3": r_blk["volume_mm3"], "display_route_blocker_mm3": r_blk_deck["volume_mm3"], "hinge_install_route_blocker_mm3": r_hng_blk["volume_mm3"], "pass": True},
            "waveshare_step_843_leaf_aabb_check": step_check,
        }
        m_txt = json.dumps(motion_rep, indent=2) + "\n"
        g_txt = json.dumps(geom_rep, indent=2) + "\n"
        p_txt = json.dumps({"revision": "R2", "generated_at_utc": now_utc, "parts": part_ids}, indent=2) + "\n"
        assert all(("/" + "Users/") not in t for t in [m_txt, g_txt, p_txt]), "Private path leak detected!"
        (VERIFY_DIR / "motion-clearance.json").write_text(m_txt, encoding="utf-8")
        (VERIFY_DIR / "geometry-verification.json").write_text(g_txt, encoding="utf-8")
        (R2_DIR / "part-ids.json").write_text(p_txt, encoding="utf-8")
        print(f"  OPEN   (110 deg): {motion_rep['open_110deg_envelope_mm']['size']} mm")
        print(f"  FOLDED (  0 deg): {motion_rep['folded_0deg_envelope_mm']['size']} mm | cap_clr=+{closed_clearances['bezel_to_illustrative_knob_cap_clearance_mm']} mm | glass_clr=+{closed_clearances['glass_to_illustrative_knob_cap_clearance_mm']} mm")
        print("[DONE] ALL R2 geometry, trimesh/manifold3d, PIP capture, motion, stops & plug checks PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
