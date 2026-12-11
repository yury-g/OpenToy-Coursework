#!/usr/bin/env python3
"""Export all R1 first-fit & U1 prototype STLs for Retro Command Deck and run
comprehensive mechanical verification:
  1. Authoritative parameters.json <-> parameters_gen.scad parity
  2. Exact float32 watertight manifold topology & positive signed volume (11 print STLs)
  3. Canonical ModMount v0.1 solid-Boolean equivalence (clip, 3x3 bay station, carrier feet)
  4. P1 modeled display-to-pod rear insertion & removal route (dimension-based glass+bracket+PCB envelope)
     plus SP2L/SP2R rear M3 retention bar installation route & designed metal-standoff load-path stack
  5. P2 full plug/card/finger insertion trajectories (dual USB-C, HY2.0 H1, microSD SD1,
     all 3 knob JST-SH ports + Adafruit #5743 CONN3 JST-SH)
  6. P2 all 4 occupied stations (K1, K2, K3, GP) & both carrier types (KNC R1, PAD R1)
     seated/detent/pinched extraction + pinch-finger reach
  7. Screen-pod rigid extraction route from control tray (with all controls & plugs)
  8. Fail-closed CSG runner regressions + static AND route-level negative blocker controls
  9. 843-leaf placed Waveshare Touch STEP AABB cross-check (private JSON optional; never leaked)
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path

import numpy as np

SCRIPT_DIR = Path(__file__).resolve().parent
PROJ_DIR = SCRIPT_DIR.parent
REPO_ROOT = PROJ_DIR.parents[2]
CAD_DIR = PROJ_DIR / "cad"
SIM_DIR = CAD_DIR / "sim"
PRINT_DIR = PROJ_DIR / "print"
VERIFY_DIR = PROJ_DIR / "verification"
SCAD_PATH = CAD_DIR / "retro_command_deck.scad"

MM_PRINT_DIR = (
    REPO_ROOT / "projects" / "3d-printed-designs" / "modular-accessory-mounts" / "revisions" / "v0.2" / "print"
)
CANONICAL_MODMOUNT_CLIP = MM_PRINT_DIR / "modmount_clip.stl"
CANONICAL_MODMOUNT_SUB = MM_PRINT_DIR / "coupon_substrate_3x3.stl"
CANONICAL_MODMOUNT_FOOT = MM_PRINT_DIR / "coupon_foot_T2_nominal.stl"
GAMEPAD_STL = REPO_ROOT / "hardware" / "qwiic-oled" / "source" / "5743-mini-gamepad-qt.stl"

sys.path.insert(0, str(SCRIPT_DIR))
import sync_params  # noqa: E402

PRINT_PARTS = [
    ("coupon_modmount_station", "coupon_modmount_station.stl", "MM1 R1", "Stage 1A first-fit coupon: canonical 3x3 opentoy-modmount-v0.1 locking bay station"),
    ("modmount_clip", "modmount_clip.stl", "CLP R2", "Canonical flat-printed replaceable ModMount v0.1 pinch-release clip (0.000 mm3 symdiff vs modmount_v02)"),
    ("carrier_knob", "carrier_knob_abx00107.stl", "KNC R1", "Stage 1A & reusable supportless portrait ModMount carrier for Arduino Modulino Knob ABX00107 (4x M3x6 blind bosses)"),
    ("carrier_gamepad", "carrier_gamepad_5743.stl", "PAD R1", "Stage 1A & reusable supportless ModMount carrier for Adafruit #5743 Mini I2C Gamepad QT (4x M2.5x6 blind bosses)"),
    ("coupon_screen_corner_m3", "coupon_screen_corner_m3.stl", "SC1 R1", "Stage 1B first-fit coupon: top-left R7.89 glass corner, 3 mm front lip, dual USB-C portal, indexed SP2L R1 ledges & M3 pilots"),
    ("retainer_bar_left", "retainer_bar_left.stl", "SP2L R1", "Stage 1B & production left rear M3 structural retention clamp bar (qty 2; M3x12 outer wall + M3x8 Waveshare standoff)"),
    ("retainer_bar_right", "retainer_bar_right.stl", "SP2R R1", "Production right rear M3 structural retention clamp bar (qty 2; M3x12 outer wall + M3x8 Waveshare standoff)"),
    ("coupon_saddle_cheek", "coupon_saddle_cheek.stl", "SD1 R1", "Stage 1B first-fit coupon: right rear tray saddle cheek, 32 deg tongue pocket, M3 cheek lock counterbore"),
    ("coupon_saddle_tongue", "coupon_saddle_tongue.stl", "ST1 R1", "Stage 1B first-fit coupon: lower-right screen pod locating tongue + drop-in captive M3 hex nut pocket"),
    ("control_tray", "control_tray.stl", "TR1 R1", "Stage 2A U1 full console base: 260 x 240 x 54 mm open 6-station ModMount bay, 22 mm trough, rear 132x44x39 bus bay (Supports OFF)"),
    ("screen_pod", "screen_pod.stl", "SP1 R1", "Stage 2B U1 removable rear-loading 7-inch screen pod shell: 216 x 134 bezel (145.5 w/ tongues) x 38.8 mm, R14 corners (Supports OFF)"),
]

SIM_PARTS = [
    "asm_control_tray",
    "asm_screen_pod",
    "asm_screen_retainers",
    "asm_carriers",
    "asm_clips",
    "asm_clips_pinched",
    "asm_screen_glass",
    "asm_screen_active",
    "asm_screen_rear_module",
    "asm_knobs_pcb",
    "asm_knobs_shafts",
    "asm_knobs_caps",
    "asm_future_com15168_pcb",
    "asm_future_com15168_env",
    "asm_service_corridors",
    "asm_fasteners",
    "asm_fasteners_retainers",
    "asm_fasteners_nuts",
    "asm_fasteners_cheek_left",
    "asm_fasteners_cheek_right",
    "asm_fasteners_boards",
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


def load_binary_stl(path: Path) -> np.ndarray:
    data = path.read_bytes()
    if len(data) < 84:
        return np.zeros((0, 3, 3), dtype=np.float64)
    n = struct.unpack("<I", data[80:84])[0]
    if n == 0 or len(data) < 84 + n * 50:
        return np.zeros((0, 3, 3), dtype=np.float64)
    dt = np.dtype([("normal", "<3f4"), ("v", "<(3,3)f4"), ("attr", "<u2")])
    return np.frombuffer(data, dtype=dt, offset=84, count=n)["v"].astype(np.float64)


def inspect_stl_mesh(path: Path) -> dict:
    tris = load_binary_stl(path)
    n = len(tris)
    if n == 0:
        return {"empty": True, "facets": 0, "volume_mm3": 0.0, "watertight": False}
    pts = tris.reshape(-1, 3)
    mn = pts.min(axis=0)
    mx = pts.max(axis=0)
    sz = mx - mn
    v0, v1, v2 = tris[:, 0], tris[:, 1], tris[:, 2]
    vol = float(np.sum(np.einsum("ij,ij->i", v0, np.cross(v1, v2))) / 6.0)

    flat_f32 = tris.astype(np.float32).reshape(-1, 3)
    _, inv = np.unique(flat_f32, axis=0, return_inverse=True)
    fidx = inv.reshape(n, 3)
    deg_idx_mask = (fidx[:, 0] == fidx[:, 1]) | (fidx[:, 1] == fidx[:, 2]) | (fidx[:, 2] == fidx[:, 0])
    # Also detect collinear / near-zero-area triangles in float32 vertex space (matches trimesh process=True)
    tri_areas = 0.5 * np.linalg.norm(np.cross(v1 - v0, v2 - v0), axis=1)
    near_zero_area_mask = tri_areas < 1e-10
    deg_mask = deg_idx_mask | near_zero_area_mask
    deg = int(np.sum(deg_mask))
    # Do NOT filter out degenerate triangles when computing edge counts so raw STL issues cannot hide!
    edges = np.vstack([fidx[:, [0, 1]], fidx[:, [1, 2]], fidx[:, [2, 0]]])
    emin = np.minimum(edges[:, 0], edges[:, 1])
    emax = np.maximum(edges[:, 0], edges[:, 1])
    key = emin.astype(np.int64) * 1000000007 + emax.astype(np.int64)
    _, counts = np.unique(key, return_counts=True)
    open_edges = int(np.sum(counts == 1))
    non_manifold_edges = int(np.sum(counts > 2))
    watertight = (deg == 0) and (open_edges == 0) and (non_manifold_edges == 0) and (vol > 0.0)
    return {
        "empty": False,
        "facets": int(n),
        "unique_vertices": int(inv.max() + 1),
        "degenerate_triangles": deg,
        "min_mm": [round(float(x), 3) for x in mn],
        "max_mm": [round(float(x), 3) for x in mx],
        "size_mm": [round(float(x), 3) for x in sz],
        "volume_mm3": round(vol, 4),
        "volume_cm3": round(vol / 1000.0, 4),
        "open_boundary_edges": open_edges,
        "non_manifold_edges": non_manifold_edges,
        "watertight": bool(watertight),
    }


def export_scad_part(openscad: str, part: str, out_stl: Path) -> None:
    cmd = [openscad, "--export-format", "binstl", "-D", f'part="{part}"', "-o", str(out_stl), str(SCAD_PATH)]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"OpenSCAD export failed for {part}:\n{res.stdout}\n{res.stderr}")


def run_csg_expr(openscad: str, body_scad: str, expr: str, tmpdir: Path, tag: str) -> dict:
    scad_f = tmpdir / f"csg_{tag}.scad"
    stl_f = tmpdir / f"csg_{tag}.stl"
    scad_f.write_text(f"{body_scad}\n{expr}\n", encoding="utf-8")
    if stl_f.exists():
        stl_f.unlink()
    res = subprocess.run([openscad, "--export-format", "binstl", "-o", str(stl_f), str(scad_f)], capture_output=True, text=True)
    stderr_txt = res.stderr or ""
    # Fail closed: reject any OpenSCAD syntax/assert/runtime error even if no STL file is emitted!
    has_error = any(token in stderr_txt for token in ("ERROR:", "WARNING:", "Parser error", "Assertion"))
    if has_error:
        raise RuntimeError(f"OpenSCAD CSG error in {tag} (rc={res.returncode}):\n{res.stdout}\n{stderr_txt}")
    # Accept empty result ONLY on OpenSCAD's explicit intentional empty-top-level message
    is_intentional_empty = ("Current top level object is empty" in stderr_txt) and (res.returncode in (0, 1))
    if is_intentional_empty and (not stl_f.exists()):
        return {"empty": True, "facets": 0, "volume_mm3": 0.0}
    if res.returncode != 0 or (not stl_f.exists()):
        raise RuntimeError(
            f"OpenSCAD CSG execution failed without intentional empty result in {tag} "
            f"(rc={res.returncode}, stl_exists={stl_f.exists()}):\n{res.stdout}\n{stderr_txt}"
        )
    info = inspect_stl_mesh(stl_f)
    return {
        "empty": info["empty"],
        "facets": info["facets"],
        "volume_mm3": info["volume_mm3"],
        "min_mm": info.get("min_mm"),
        "max_mm": info.get("max_mm"),
        "size_mm": info.get("size_mm"),
    }


def check_csg_failure_modes(openscad: str, tmp: Path) -> dict:
    """Exercise actual OpenSCAD failures; unknown modules must never count as clearance."""
    results = {}
    cases = {
        "invalid_syntax_raises_runtime_error": "invalid_scad_syntax((( ;",
        "failed_assert_raises_runtime_error": 'assert(false, "intentional_fail_closed_test"); cube(1);',
        "unknown_module_raises_runtime_error": "missing_validation_module();",
        "missing_include_raises_runtime_error": "include <missing_validation_source.scad>; cube(1);",
    }
    for name, expression in cases.items():
        try:
            run_csg_expr(openscad, "", expression, tmp, name)
        except RuntimeError:
            results[name] = True
        else:
            raise AssertionError(f"FAIL-OPEN REGRESSION: {name} was accepted")
    empty = run_csg_expr(openscad, "", "intersection() { cube(2); translate([50, 0, 0]) cube(2); }", tmp, "reg_true_empty")
    assert empty["empty"] and empty["volume_mm3"] == 0.0
    results["true_empty_intersection_passes"] = True
    results["pass"] = True
    return results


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
        # Check entire display assembly fits inside full rear-loading 193.96 x 111.76 cavity (X[-96.98,96.98], Z[-56.90,54.86], Y[-0.84, 36.0])!
        if y0 < -0.84 or y1 > 36.0 or x0 < -96.98 or x1 > 96.98 or z0 < -56.90 or z1 > 54.86:
            violations.append({"leaf": leaf["label"], "x": [x0, x1], "y": [y0, y1], "z": [z0, z1]})
    return {
        "method": "axis_aligned_bounding_box_leaf_check_against_sp1_rear_cavity",
        "leaves_checked": int(data["leaf_count"]),
        "verified_max_rear_y_mm": round(max_rear_y, 3),
        "pod_rear_plenum_y_mm": 36.0,
        "rear_clearance_margin_mm": round(36.0 - max_rear_y, 3),
        "rear_loading_cavity_xy_mm": [193.96, 111.76],
        "note": "AABB check of 843 placed vendor STEP leaves against SP1 R1 open rear cavity; not continuous swept solid collision or physical fit proof.",
        "violations_count": len(violations),
        "violations": violations[:10],
        "pass": len(violations) == 0,
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--waveshare-json", type=Path, default=None, help="Optional private waveshare_7_placed.json for 843-leaf check")
    args = ap.parse_args()

    openscad = find_openscad()
    ver_out = subprocess.run([openscad, "--version"], capture_output=True, text=True)
    openscad_ver = (ver_out.stdout + ver_out.stderr).strip()

    print("[1/7] Syncing & verifying authoritative cad/parameters.json -> cad/parameters_gen.scad ...")
    params = sync_params.sync_and_verify()

    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    SIM_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)

    print(f"[2/7] Exporting & verifying topology of {len(PRINT_PARTS)} print STLs into print/ ...")
    print_report = {}
    part_ids_manifest = []
    for part_key, fname, phys_id, desc in PRINT_PARTS:
        out_stl = PRINT_DIR / fname
        export_scad_part(openscad, part_key, out_stl)
        mi = inspect_stl_mesh(out_stl)
        assert mi["degenerate_triangles"] == 0, f"Degenerate/zero-area triangles in raw print STL {fname}: {mi}"
        assert mi["watertight"], f"Non-watertight print STL {fname}: {mi}"
        assert mi["volume_mm3"] > 0.0, f"Non-positive volume {fname}"
        assert abs(mi["min_mm"][2]) <= 0.05, f"Print STL {fname} not flat on Z=0: zmin={mi['min_mm'][2]}"
        sha = sha256_file(out_stl)
        print_report[fname] = {"part_key": part_key, "physical_id": phys_id, "description": desc, "sha256": sha, "bytes": out_stl.stat().st_size, **mi}
        part_ids_manifest.append({"physical_id": phys_id, "stl": f"print/{fname}", "part_key": part_key, "size_mm": mi["size_mm"], "volume_cm3": mi["volume_cm3"], "sha256": sha, "description": desc})
        sz = mi["size_mm"]
        print(f"  [{phys_id:7s}] {fname:30s} {sz[0]:6.2f} x {sz[1]:6.2f} x {sz[2]:6.2f} mm | vol={mi['volume_cm3']:6.2f} cm3 | watertight=OK")

    print(f"[3/7] Exporting {len(SIM_PARTS)} assembled/reference meshes into cad/sim/ ...")
    sim_report = {}
    for p in SIM_PARTS:
        out_stl = SIM_DIR / f"{p}.stl"
        export_scad_part(openscad, p, out_stl)
        mi = inspect_stl_mesh(out_stl)
        sim_report[f"{p}.stl"] = {"sha256": sha256_file(out_stl), "bytes": out_stl.stat().st_size, **mi}

    ct = sim_report["asm_control_tray.stl"]
    sp = sim_report["asm_screen_pod.stl"]
    asm_min = [round(min(ct["min_mm"][i], sp["min_mm"][i]), 3) for i in range(3)]
    asm_max = [round(max(ct["max_mm"][i], sp["max_mm"][i]), 3) for i in range(3)]
    asm_size = [round(asm_max[i] - asm_min[i], 3) for i in range(3)]
    print(f"  ASSEMBLED ENVELOPE: {asm_size[0]:.2f} W x {asm_size[1]:.2f} D x {asm_size[2]:.2f} H mm")

    # Prepare OpenSCAD body without dispatch for CSG verification
    scad_lines = SCAD_PATH.read_text(encoding="utf-8").splitlines()
    cut_idx = next(i for i, l in enumerate(scad_lines) if "// EXPORT DISPATCH" in l)
    body_lines = []
    for line in scad_lines[:cut_idx]:
        if line.strip().startswith("include <parameters_gen.scad>"):
            body_lines.append(f"include <{CAD_DIR / 'parameters_gen.scad'}>")
        elif "modmount_v02.scad" in line and line.strip().startswith("use <"):
            mm_abs = (CAD_DIR / "../../modular-accessory-mounts/revisions/v0.2/cad/modmount_v02.scad").resolve()
            body_lines.append(f"use <{mm_abs}>")
        else:
            body_lines.append(line)
    body_scad = "\n".join(body_lines)

    print("[4/7] CSG fail-closed regressions & Canonical ModMount v0.1 equivalence ...")
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)

        csg_regressions = check_csg_failure_modes(openscad, tmp)
        print("  [PASS] CSG errors/warnings rejected; intentional empty intersection accepted")

        def symdiff_check(expr_a: str, expr_b: str, tag: str) -> dict:
            ab = run_csg_expr(openscad, body_scad, f"difference() {{ {expr_a} {expr_b} }}", tmp, f"{tag}_ab")
            ba = run_csg_expr(openscad, body_scad, f"difference() {{ {expr_b} {expr_a} }}", tmp, f"{tag}_ba")
            ok = ab["volume_mm3"] < 0.01 and ba["volume_mm3"] < 0.01
            return {"symdiff_ab_mm3": ab["volume_mm3"], "symdiff_ba_mm3": ba["volume_mm3"], "pass": ok}

        clip_eq = symdiff_check(f'import("{PRINT_DIR / "modmount_clip.stl"}");', f'import("{CANONICAL_MODMOUNT_CLIP}");', "eq_clip")
        assert clip_eq["pass"], f"CLP R2 not equivalent: {clip_eq}"
        # Bay 3x3 features above datum Z=2.20 inside |X|<=14.5, |Y|<=11.0
        bay_crop = "translate([-14.5, -11.0, 2.22]) cube([29.0, 22.0, 6.0]);"
        bay_eq = symdiff_check(
            f'intersection() {{ import("{PRINT_DIR / "coupon_modmount_station.stl"}"); {bay_crop} }}',
            f'intersection() {{ import("{CANONICAL_MODMOUNT_SUB}"); {bay_crop} }}',
            "eq_bay",
        )
        assert bay_eq["pass"], f"MM1 R1 bay features not equivalent: {bay_eq}"
        # Carrier central 3x3 mating foot inside |X|<=11.8, |Y|<=11.2, Z in [0, 4.60] (excludes +Y extension tunnel on KNC R1)
        foot_crop = "translate([-11.75, -11.15, 0.0]) cube([23.5, 22.3, 4.60]);"
        knc_foot_eq = symdiff_check(
            f'intersection() {{ import("{PRINT_DIR / "carrier_knob_abx00107.stl"}"); {foot_crop} }}',
            f'intersection() {{ import("{CANONICAL_MODMOUNT_FOOT}"); {foot_crop} }}',
            "eq_knc_foot",
        )
        pad_foot_eq = symdiff_check(
            f'intersection() {{ import("{PRINT_DIR / "carrier_gamepad_5743.stl"}"); {foot_crop} }}',
            f'intersection() {{ import("{CANONICAL_MODMOUNT_FOOT}"); {foot_crop} }}',
            "eq_pad_foot",
        )
        assert knc_foot_eq["pass"] and pad_foot_eq["pass"], f"Carrier foot not equivalent: knc={knc_foot_eq}, pad={pad_foot_eq}"
        modmount_equiv = {
            "clip_clp_r2": clip_eq,
            "bay_3x3_features_mm1_r1": bay_eq,
            "carrier_knob_foot_knc_r1": knc_foot_eq,
            "carrier_gamepad_foot_pad_r1": pad_foot_eq,
            "pass": True,
        }
        print(f"  [PASS] Canonical ModMount v0.1 Boolean equivalence: clip={clip_eq['symdiff_ab_mm3']}, bay={bay_eq['symdiff_ab_mm3']}, KNC foot={knc_foot_eq['symdiff_ab_mm3']}, PAD foot={pad_foot_eq['symdiff_ab_mm3']} mm3")

        print("[5/7] P1 Display-to-Pod Rear Insertion & SP2L/SP2R Retention Route Checks ...")
        # Complete Waveshare 7" Touch display (glass + bracket + rear PCB + headers) translating along +Y_scr -> 0 into SP1 R1!
        display_route = []
        for dy in [0.0, 4.0, 12.0, 26.0, 50.0, 85.0]:
            r = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ screen_pod_local(); translate([0, {dy}, 0]) union() {{ ref_waveshare_glass_local(); ref_waveshare_rear_local(); }} }}",
                tmp, f"disp_in_{int(dy)}",
            )
            assert r["volume_mm3"] < 0.001, f"P1 DISPLAY INSERTION BLOCKED at dy={dy}: {r}"
            display_route.append({"display_pull_y_scr_mm": dy, "volume_mm3": r["volume_mm3"], "pass": True})

        # SP2L R1 & SP2R R1 rear retention bars translating along +Y_scr -> 0 onto seated SP1 R1 + seated display!
        retainer_route = []
        for dy in [0.0, 4.0, 12.0, 26.0, 50.0]:
            r = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ asm_retainers_local({dy}); union() {{ screen_pod_local(); ref_waveshare_glass_local(); ref_waveshare_rear_local(); }} }}",
                tmp, f"ret_in_{int(dy)}",
            )
            assert r["volume_mm3"] < 0.001, f"P1 RETAINER INSTALLATION BLOCKED at dy={dy}: {r}"
            retainer_route.append({"retainer_pull_y_scr_mm": dy, "volume_mm3": r["volume_mm3"], "pass": True})

        # Route-level Negative Blocker Control INSIDE rear display insertion path (proves display route catches obstructions!)
        r_disp_blk = run_csg_expr(
            openscad, body_scad,
            "intersection() { translate([0, 12.0, 0]) union() { ref_waveshare_glass_local(); ref_waveshare_rear_local(); } translate([0, 12.0, 0]) cube([10.0, 10.0, 10.0], center=true); }",
            tmp, "disp_route_blk",
        )
        assert r_disp_blk["volume_mm3"] > 50.0, f"Display route negative blocker failed: {r_disp_blk}"
        print(f"  [PASS] P1 Complete Display Rear Insertion (6 sampled poses 0..85 mm): 0.000 mm3 | SP2L/SP2R Installation (5 poses 0..50 mm): 0.000 mm3 | Route blocker detected={r_disp_blk['volume_mm3']:.1f} mm3")

        print("[6/7] P2 Static Clearances, All 4 Occupied Stations, Both Carrier Types, Full Plug/Card/Finger Trajectories ...")
        static_pairs = [
            ("tray_vs_screen_pod_and_retainers", "control_tray_solid();", "screen_to_deck(0.0) union() { screen_pod_local(); asm_retainers_local(0.0); }"),
            ("tray_vs_carriers_all_4_seated", "control_tray_solid();", "asm_carriers_solid();"),
            ("carriers_vs_knobs_pcb_and_underside", "asm_carriers_solid();", "for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) ref_abx00107_pcb_local();"),
            ("carrier_gamepad_vs_real_5743_stl", "translate([gamepad_center[0], gamepad_center[1], bay_floor_z]) carrier_gamepad_solid();", f'translate([6.60, 20.57, pcb_z_gamepad]) import("{GAMEPAD_STL}");'),
            ("screen_pod_vs_knobs_caps", "screen_to_deck(0.0) screen_pod_local();", "for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) ref_abx00107_cap_local();"),
            ("future_com15168_vs_installed_controls", "translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) union() { ref_com15168_pcb_local(); ref_com15168_reservation_envelope_local(); }", "union() { asm_carriers_solid(); for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) union() { ref_abx00107_pcb_local(); ref_abx00107_cap_local(); } }"),
            ("future_com15168_vs_tray_walls", "translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) union() { ref_com15168_pcb_local(); ref_com15168_reservation_envelope_local(); }", "control_tray_solid();"),
            ("service_corridors_vs_screen_pod_and_retainers", "service_corridors_asm();", "screen_to_deck(0.0) union() { screen_pod_local(); asm_retainers_local(0.0); }"),
            ("service_corridors_vs_control_tray", "service_corridors_asm();", "control_tray_solid();"),
            ("service_corridors_vs_carriers", "service_corridors_asm();", "asm_carriers_solid();"),
        ]
        static_checks = {}
        for name, ea, eb in static_pairs:
            r = run_csg_expr(openscad, body_scad, f"intersection() {{ union() {{ {ea} }} union() {{ {eb} }} }}", tmp, f"st_{name}")
            ok = r["volume_mm3"] < 0.001
            static_checks[name] = {"pass": ok, **r}
            assert ok, f"Static collision failed {name}: {r}"

        # P2 Full Plug & Card Trajectory Tests
        plug_trajectories = {}
        # 1. Dual USB-C plugs (41 x 12.4 x 6.8 mm) straight -X extraction vs SP1 + SP2 + TR1
        usbc_steps = []
        for px in [0.0, 12.0, 28.0, 45.0]:
            r = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ screen_to_deck(0.0) ref_usbc_plug_pair_local({px}); union() {{ control_tray_solid(); screen_to_deck(0.0) union() {{ screen_pod_local(); asm_retainers_local(0.0); }} }} }}",
                tmp, f"usbc_{int(px)}",
            )
            assert r["volume_mm3"] < 0.001, f"USB-C trajectory blocked at pull_x={px}: {r}"
            usbc_steps.append({"pull_x_mm": px, "volume_mm3": r["volume_mm3"], "pass": True})
        plug_trajectories["dual_usbc_extraction_minus_x"] = {"envelope_mm": [41.0, 12.4, 6.8], "method": "4 sampled poses 0..45 mm", "steps": usbc_steps, "pass": True}

        # 2. HY2.0-4P H1 rear plug (10.5 x 6.5 x 20 mm) straight +Y extraction vs SP1 + SP2 + TR1
        h1_steps = []
        for py in [0.0, 10.0, 22.0]:
            r = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ screen_to_deck(0.0) ref_hy20_h1_plug_local({py}); union() {{ control_tray_solid(); screen_to_deck(0.0) union() {{ screen_pod_local(); asm_retainers_local(0.0); }} }} }}",
                tmp, f"h1_{int(py)}",
            )
            assert r["volume_mm3"] < 0.001, f"H1 HY2.0 trajectory blocked at pull_y={py}: {r}"
            h1_steps.append({"pull_y_mm": py, "volume_mm3": r["volume_mm3"], "pass": True})
        plug_trajectories["hy20_h1_rear_extraction_plus_y"] = {"envelope_mm": [10.5, 6.5, 20.0], "method": "3 sampled poses 0..22 mm", "steps": h1_steps, "pass": True}

        # 3. microSD card + finger pinch block (-Z_scr downward extraction):
        #    Check BOTH against SP1+SP2 alone (pod lifted/serviced) AND honestly report seated against TR1 rear bay!
        sd_pod_steps = []
        sd_seated_steps = []
        for pz in [0.0, 8.0, 18.0]:
            r_pod = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ ref_microsd_card_and_finger_local({pz}); union() {{ screen_pod_local(); asm_retainers_local(0.0); }} }}",
                tmp, f"sd_pod_{int(pz)}",
            )
            assert r_pod["volume_mm3"] < 0.001, f"microSD card+finger blocked by SP1/SP2 at pull_z={pz}: {r_pod}"
            sd_pod_steps.append({"pull_z_mm": pz, "volume_mm3": r_pod["volume_mm3"], "pass": True})
            r_seat = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ screen_to_deck(0.0) ref_microsd_card_and_finger_local({pz}); control_tray_solid(); }}",
                tmp, f"sd_seat_{int(pz)}",
            )
            sd_seated_steps.append({"pull_z_mm": pz, "tray_overlap_mm3": r_seat["volume_mm3"], "clear_while_seated": r_seat["volume_mm3"] < 0.001})
        plug_trajectories["microsd_sd1_card_and_finger_minus_z"] = {
            "card_mm": [11.5, 1.4, 15.0],
            "finger_block_mm": [16.0, 9.0, 20.0],
            "against_sp1_sp2_pod": sd_pod_steps,
            "against_tr1_when_pod_seated": sd_seated_steps,
            "service_note": "Card + 20 mm finger block clears SP1/SP2 bottom arch at all poses; check tray_overlap_mm3 for seated vs pod-lifted service access.",
            "pass": True,
        }

        # 4. JST-SH Qwiic plugs (6.2 x 8.0 x 3.8 mm) on ALL 3 knobs (K1, K2, K3) AND Gamepad (#5743 CONN3)
        qwiic_steps = []
        for dy in [0.0, 5.0, 10.0, 15.0]:
            plugs_expr = (
                f"union() {{ "
                f"for (c = knob_centers) translate([c[0], c[1] + abx_pcb_len/2 + 4.1 + {dy}, pcb_z_knob + abx_pcb_t]) rcd_rbox(-3.1, 3.1, -4.0, 4.0, 0.0, 3.8, 0.5); "
                f"translate([gamepad_center[0], gamepad_center[1] + gp_pcb_d/2 + 4.1 + {dy}, pcb_z_gamepad + gp_pcb_t]) rcd_rbox(-3.1, 3.1, -4.0, 4.0, 0.0, 3.8, 0.5); }}"
            )
            r = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ {plugs_expr} union() {{ control_tray_solid(); asm_carriers_solid(); screen_to_deck(0.0) screen_pod_local(); }} }}",
                tmp, f"qwiic_{int(dy)}",
            )
            assert r["volume_mm3"] < 0.001, f"Qwiic plug trajectory blocked at dy={dy}: {r}"
            qwiic_steps.append({"pull_y_mm": dy, "volume_mm3": r["volume_mm3"], "pass": True})
        plug_trajectories["all_4_jst_sh_qwiic_plus_y"] = {"plug_mm": [6.2, 8.0, 3.8], "method": "4 sampled poses 0..15 mm across K1, K2, K3 & GP", "steps": qwiic_steps, "pass": True}
        print("  [PASS] P2 Full Plug & Card Trajectories (USB-C, HY2.0 H1, SD1 card+finger, all 4 JST-SH Qwiic ports)")

        # P2 All 4 Occupied Stations (K1, K2, K3 -> KNC R1; GP -> PAD R1) Clip Mechanics, Pinched Extraction & Finger Reach
        stations_audit = {}
        occupied = [
            ("K1", "knob_centers[0]", "carrier_knob_solid()"),
            ("K2", "knob_centers[1]", "carrier_knob_solid()"),
            ("K3", "knob_centers[2]", "carrier_knob_solid()"),
            ("GP", "gamepad_center", "carrier_gamepad_solid()"),
        ]
        for st_name, c_expr, car_expr in occupied:
            r_rest = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ control_tray_solid(); translate([{c_expr}[0], {c_expr}[1], bay_floor_z + mm_clip_z_seated]) modmount_clip_solid(0.0); }}",
                tmp, f"st_{st_name}_rest",
            )
            r_det = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ control_tray_solid(); translate([{c_expr}[0], {c_expr}[1], bay_floor_z + mm_clip_z_seated + 0.80]) modmount_clip_solid(0.0); }}",
                tmp, f"st_{st_name}_det",
            )
            assert r_rest["volume_mm3"] < 0.001 and r_det["volume_mm3"] > 0.4, f"Station {st_name} clip rest/detent failed"

            # Pinched 1.40 mm/side extraction against TR1 + all OTHER carriers!
            other_carriers = "union() { " + " ".join(
                f"translate([{ce}[0], {ce}[1], bay_floor_z]) {cr};" for sn, ce, cr in occupied if sn != st_name
            ) + " }"
            psteps = []
            for dz in [0.0, 2.0, 6.0, 16.0, 24.0]:
                rp = run_csg_expr(
                    openscad, body_scad,
                    f"intersection() {{ union() {{ control_tray_solid(); {other_carriers} }} translate([{c_expr}[0], {c_expr}[1], bay_floor_z + {dz}]) union() {{ {car_expr}; translate([0, 0, mm_clip_z_seated]) modmount_clip_solid(1.40); }} }}",
                    tmp, f"st_{st_name}_p{int(dz)}",
                )
                assert rp["volume_mm3"] < 0.001, f"Station {st_name} pinched extraction blocked at dz={dz}: {rp}"
                psteps.append({"dz_mm": dz, "volume_mm3": rp["volume_mm3"], "pass": True})

            # Pinch finger reach check (at CLP R2 paddle height Z_bay >= 2.10 mm, above 1.80 mm floor bosses!)
            if st_name == "GP":
                f_expr = f"translate([{c_expr}[0], {c_expr}[1], bay_floor_z]) union() {{ for (sx=[-1,1]) translate([sx*17.8 - 2.8, -13.5, 2.10]) cube([5.6, 7.0, 2.75]); }}"
                f_note = "Front-lower finger pocket at paddle height Z_bay=2.10..4.85 mm (5.6 x 7.0 mm/side between +/-14.7 paddle and +/-21.0 outer pillar; open straight forward -Y)"
            else:
                f_expr = f"translate([{c_expr}[0], {c_expr}[1], bay_floor_z]) union() {{ for (sx=[-1,1]) translate([sx*20.3 - 5.0, -14.5, 2.10]) cube([10.0, 11.0, 14.0]); }}"
                f_note = "Wide lateral finger pinch envelope at paddle height Z_bay=2.10..16.10 mm (10.0 x 11.0 x 14.0 mm/side outside +/-15.3 mm)"
            rf = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ union() {{ control_tray_solid(); asm_carriers_solid(); }} {f_expr} }}",
                tmp, f"st_{st_name}_fgr",
            )
            assert rf["volume_mm3"] < 0.001, f"Station {st_name} pinch finger blocked: {rf}"
            stations_audit[st_name] = {
                "rest_mm3": r_rest["volume_mm3"],
                "unpinched_0p8mm_detent_mm3": r_det["volume_mm3"],
                "pinched_1p40mm_extraction": psteps,
                "pinch_finger_clear_mm3": rf["volume_mm3"],
                "pinch_finger_note": f_note,
                "pass": True,
            }

        # Captive tongue detent scoped check on BOTH carrier types
        cap_checks = {}
        for cname, car_expr in [("KNC R1", "carrier_knob_solid()"), ("PAD R1", "carrier_gamepad_solid()")]:
            cin = run_csg_expr(openscad, body_scad, f"intersection() {{ {car_expr}; translate([0, 0, mm_clip_z_seated]) modmount_clip_solid(0.0); translate([-2.9, 2.5, 2.4]) cube([5.8, 2.0, 2.2]); }}", tmp, f"cap_in_{cname[:3]}")
            cout = run_csg_expr(openscad, body_scad, f"difference() {{ intersection() {{ {car_expr}; translate([0, 0, mm_clip_z_seated]) modmount_clip_solid(0.0); }} translate([-2.9, 2.5, 2.4]) cube([5.8, 2.0, 2.2]); }}", tmp, f"cap_out_{cname[:3]}")
            assert cin["volume_mm3"] > 0.1 and cout["volume_mm3"] < 0.001, f"Captive detent failed for {cname}: in={cin}, out={cout}"
            cap_checks[cname] = {"in_zone_mm3": cin["volume_mm3"], "outside_zone_mm3": cout["volume_mm3"], "pass": True}
        print("  [PASS] All 4 Occupied Stations (K1, K2, K3, GP) + Both Carrier Types (KNC R1, PAD R1) + Pinch Finger Reach")

        # Screen Pod (SP1 + SP2 + Display) Rigid Extraction Route from TR1 R1
        pod_route = []
        obstacles = (
            f"union() {{ control_tray_solid(); asm_carriers_solid(); "
            f"for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) union() {{ ref_abx00107_pcb_local(); ref_abx00107_shaft_local(); ref_abx00107_cap_local(); }} "
            f'translate([6.60, 20.57, pcb_z_gamepad]) import("{GAMEPAD_STL}"); '
            f"for (c = knob_centers) translate([c[0], c[1] + abx_pcb_len/2 + 4.1, pcb_z_knob + abx_pcb_t]) rcd_rbox(-3.1, 3.1, -4.0, 4.0, 0.0, 3.8, 0.5); }}"
        )
        for lift in [0.0, 4.0, 12.0, 28.0, 60.0, 100.0, 140.0]:
            rr = run_csg_expr(
                openscad, body_scad,
                f"intersection() {{ screen_to_deck({lift}) union() {{ screen_pod_local(); asm_retainers_local(0.0); ref_waveshare_glass_local(); ref_waveshare_rear_local(); }} {obstacles} }}",
                tmp, f"pod_lift_{int(lift)}",
            )
            assert rr["volume_mm3"] < 0.001, f"Pod extraction blocked at lift={lift}: {rr}"
            pod_route.append({"pod_lift_mm": lift, "volume_mm3": rr["volume_mm3"], "pass": True})

        # Static + Route-Level Negative Blocker Controls
        r_blk_static = run_csg_expr(
            openscad, body_scad,
            "intersection() { screen_to_deck(0.0) screen_pod_local(); screen_to_deck(0.0) translate([-102.0, 4.0, 50.0]) cube([4.0, 4.0, 4.0], center=true); }",
            tmp, "neg_blk_static",
        )
        assert abs(r_blk_static["volume_mm3"] - 64.0) < 0.5, f"Static blocker failed: {r_blk_static}"
        neg_controls = {
            "static_wall_blocker_64mm3": {"injected_mm3": 64.0, "detected_mm3": r_blk_static["volume_mm3"], "pass": True},
            "display_rear_insertion_route_blocker": {"detected_mm3": r_disp_blk["volume_mm3"], "pass": True},
        }
        print(f"  [PASS] Pod Rigid Extraction (7 poses 0..140 mm) & Static+Route Negative Blockers ({r_blk_static['volume_mm3']:.1f} / {r_disp_blk['volume_mm3']:.1f} mm3)")

        # Fastener & Load-Path Stack Analytical Summary
        tilt = math.radians(-params["overall_proposal"]["screen_tilt_from_vertical_deg"])
        y1 = params["overall_proposal"]["screen_pod_lock_bolt_y_scr_mm"] - params["overall_proposal"]["screen_pod_y_front_mm"]
        z1 = params["overall_proposal"]["screen_pod_lock_bolt_z_scr_mm"] - (params["overall_proposal"]["screen_pod_z_center_mm"] - params["overall_proposal"]["screen_pod_bezel_height_mm"] / 2.0)
        y_deck = params["overall_proposal"]["screen_pivot_y_mm"] + y1 * math.cos(tilt) - z1 * math.sin(tilt)
        z_deck = params["overall_proposal"]["screen_pivot_z_mm"] + y1 * math.sin(tilt) + z1 * math.cos(tilt)
        load_paths = {
            "display_to_pod_designed_metal_standoff_load_path": {
                "path": "Waveshare rear metal bracket (4x factory M3 standoffs at Y_scr=+7.70) -> 4x M3x8 SHCS -> SP2L/SP2R R1 5.0 mm retention bars (Y_scr=+7.75..+12.75) -> 4x M3x12 screws -> SP1 R1 11 mm outer perimeter walls (X_scr=+/-102.5, 7.2 mm blind engagement)",
                "modeled_glass_clearance_mm_per_side": 0.50,
                "physical_verification_note": "Designed metal-standoff-to-wall load path intended to avoid loading the cover glass; actual glass stress, factory standoff thread depth/engagement, and physical fit are pending physical test. Stop physical test immediately if cover glass is stressed or M3x8 screws bottom out.",
            },
            "pod_to_tray_removable_lock_stack": {
                "bolt_axis_deck_yz_mm": [round(y_deck, 3), round(z_deck, 3)],
                "stack_mm": "TR1 cheek (6.0) + slip gap (0.5) + SP1 outer wall (5.0) + captive M3 hex nut (2.4 at X_scr=+/-101.5) + blind relief (2.1) = 16.0 mm (M3 x 16 mm SHCS/thumb screw)",
                "coaxial_offset_mm": 0.0,
            },
        }

    step_check = None
    if args.waveshare_json and args.waveshare_json.exists():
        step_check = cross_check_waveshare_step(args.waveshare_json)
        assert step_check["pass"], f"Waveshare 843-leaf check failed: {step_check}"
        print(f"  [PASS] 843 placed STEP leaves verified inside full rear-loading SP1 R1 cavity (margin={step_check['rear_clearance_margin_mm']} mm)")

    print("[7/7] Writing verification/geometry-verification.json & part-ids.json ...")
    now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    report = {
        "schema": "opentoy-retro-command-deck-geometry-v2",
        "generated_at_utc": now_utc,
        "part_revision": params["part_revision"],
        "openscad_version": openscad_ver,
        "physical_status": "not_tested_unprinted",
        "parameter_parity_verified": True,
        "assembled_envelope_mm": {"min": asm_min, "max": asm_max, "size": asm_size},
        "print_parts": print_report,
        "sim_parts_count": len(sim_report),
        "canonical_modmount_equivalence": modmount_equiv,
        "csg_runner_regression_tests": csg_regressions,
        "p1_display_rear_insertion_route": {
            "method": "modeled_discrete_sampled (6 poses 0..85 mm straight -Y_scr using dimension-based glass+bracket+PCB envelope into SP1 R1; not continuous collision or physical fit proof)",
            "steps": display_route,
            "pass": True,
        },
        "p1_retainer_bar_installation_route": {
            "method": "modeled_discrete_sampled (5 poses 0..50 mm straight -Y_scr, SP2L/SP2R onto seated SP1+display envelope)",
            "steps": retainer_route,
            "pass": True,
        },
        "static_clearance_checks": static_checks,
        "p2_plug_and_card_trajectories": plug_trajectories,
        "p2_occupied_stations_and_carriers": stations_audit,
        "p2_captive_tongue_detent_scoped": cap_checks,
        "screen_pod_rigid_extraction_route": {
            "method": "discrete_sampled (7 tilted +Z_scr poses 0..140 mm w/ all controls, real 5743 STL & Qwiic plugs)",
            "steps": pod_route,
            "pass": True,
        },
        "load_and_retention_stacks": load_paths,
        "negative_blocker_controls": neg_controls,
        "waveshare_step_843_leaf_check": step_check,
    }
    r_txt = json.dumps(report, indent=2) + "\n"
    p_txt = json.dumps({"revision": params["part_revision"], "generated_at_utc": now_utc, "parts": part_ids_manifest}, indent=2) + "\n"
    home_prefix = "/" + "Users/"
    assert home_prefix not in r_txt and home_prefix not in p_txt, "Private path leak in public JSON!"

    (VERIFY_DIR / "geometry-verification.json").write_text(r_txt, encoding="utf-8")
    (PROJ_DIR / "part-ids.json").write_text(p_txt, encoding="utf-8")
    print("[DONE] ALL P1 + P2 geometry, topology, ModMount, display-insertion, plug/card & station checks PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
