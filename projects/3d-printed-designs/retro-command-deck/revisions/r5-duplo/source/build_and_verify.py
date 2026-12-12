#!/usr/bin/env python3
"""Export, topology-verify, and motion/clutch/relocation/service/port-check R5 DUPLO Saddle."""

from __future__ import annotations

import hashlib
import json
import shutil
import subprocess
import tempfile
from datetime import datetime, timezone
from itertools import combinations
from pathlib import Path

import manifold3d as mf
import numpy as np
import trimesh as tm

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[4]
CAD_DIR = ROOT / "cad"
PRINT_DIR = ROOT / "print"
SCENE_DIR = ROOT / "scene"
VERIFY_DIR = ROOT / "verification"
SCAD_FILE = CAD_DIR / "r5_duplo_saddle.scad"
PARAMS_JSON = CAD_DIR / "parameters.json"

R3_DIR = ROOT.parent / "r3-stand"
ADAFRUIT_5743_STL = REPO / "hardware/qwiic-oled/source/5743-mini-gamepad-qt.stl"
OPENSCAD_BIN = "/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD"

PRINT_PARTS = [
    ("base",  "SB1 R5", "base.stl",              1, "Thin-shell R5 DUPLO Folding Saddle base (238 x 172 x 48.2 mm; 12x7=84 hollow DUPLO studs; hollow arched pedestals & front stops; open underside)"),
    ("left",  "HL1 R5", "left.stl",              2, "Localized R5 captive print-in-place left Saddle hinge (0.45 mm radial / 0.60 mm axial; 22 mm tall; SH1 R3 rotating cup; debossed S5)"),
    ("right", "HR1 R5", "right.stl",             2, "Localized R5 captive print-in-place right Saddle hinge (0.45 mm radial / 0.60 mm axial; 22 mm tall; SH1 R3 rotating cup; debossed S5)"),
    ("dk1",   "DK1 R5", "dk1_knob_carrier.stl",  1, "Removable 2x3 DUPLO carrier (31.8 x 47.8 mm) for Arduino ABX00107 Modulino Knob (LEGO.scad splines+tubes; 4x M3 pilots; 2.8 mm solder gap)"),
    ("dp1",   "DP1 R5", "dp1_gamepad_carrier.stl", 1, "Removable 4x2 DUPLO carrier (63.8 x 31.8 mm) for Adafruit #5743 Mini Gamepad QT (LEGO.scad splines+tubes; 4x M2.5 pilots; 2.8 mm solder gap)"),
]


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run_openscad(scad_path: Path, out_stl: Path, defs: dict | None = None, allow_empty: bool = False) -> bool:
    cmd = [OPENSCAD_BIN, "--backend=Manifold", "--hardwarnings", "--export-format", "binstl", "-o", str(out_stl)]
    for k, v in (defs or {}).items():
        if isinstance(v, bool):
            cmd += ["-D", f"{k}={'true' if v else 'false'}"]
        elif isinstance(v, str):
            cmd += ["-D", f'{k}="{v}"']
        else:
            cmd += ["-D", f"{k}={v}"]
    cmd.append(str(scad_path))
    p = subprocess.run(cmd, cwd=scad_path.parent, capture_output=True, text=True)
    combined = (p.stdout or "") + "\n" + (p.stderr or "")
    hard_errs = ["ERROR:", "Parser error", "Ignoring unknown module", "Can't open include file", "Can't open library"]
    if any(tok in combined for tok in hard_errs):
        raise RuntimeError(f"OpenSCAD error/warning in {scad_path.name}:\n{combined.strip()}")
    if p.returncode != 0:
        if allow_empty and "Current top level object is empty" in combined:
            return False
        raise RuntimeError(f"OpenSCAD exited {p.returncode} for {scad_path.name}:\n{combined.strip()}")
    if not out_stl.exists() or out_stl.stat().st_size == 0:
        if allow_empty and "Current top level object is empty" in combined:
            return False
        raise RuntimeError(f"OpenSCAD produced empty STL {out_stl.name}")
    return True


def run_csg_regressions() -> dict:
    res = {}
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        for name, code in [
            ("syntax_error_rejected", "cube([1,2,3];"),
            ("unknown_module_rejected", "nonexistent_r5_duplo_xyz();"),
            ("missing_include_rejected", "include <missing_r5_duplo_file.scad>\ncube(1);"),
            ("assert_failure_rejected", 'assert(false, "r5_regression"); cube(1);'),
        ]:
            sc = td / f"{name}.scad"
            st = td / f"{name}.stl"
            sc.write_text(code, encoding="utf-8")
            raised = False
            try:
                run_openscad(sc, st, allow_empty=True)
            except RuntimeError:
                raised = True
            assert raised, f"Fail-closed CSG regression failed: {name}"
            res[name] = "PASS_REJECTED"
        sc_e = td / "empty.scad"
        st_e = td / "empty.stl"
        sc_e.write_text("intersection() { cube(1); translate([10,0,0]) cube(1); }\n", encoding="utf-8")
        produced = run_openscad(sc_e, st_e, allow_empty=True)
        assert not produced
        res["true_empty_intersection_passes"] = "PASS_EMPTY"
    return res


def to_solid(mesh: tm.Trimesh) -> mf.Manifold:
    m = mf.Manifold(mf.Mesh(np.asarray(mesh.vertices, np.float32), np.asarray(mesh.faces, np.uint32)))
    assert m.status() == mf.Error.NoError and m.volume() > 0.0, f"Invalid Manifold: status={m.status()}, vol={m.volume()}"
    return m


def clash_vol(a: mf.Manifold, b: mf.Manifold) -> float:
    aa, bb = a.bounding_box(), b.bounding_box()
    if any(aa[i + 3] <= bb[i] + 1e-5 or bb[i + 3] <= aa[i] + 1e-5 for i in range(3)):
        return 0.0
    c = a ^ b
    assert c.status() == mf.Error.NoError
    return max(0.0, float(c.volume()))


def audit_raw_stl(stl_path: Path, expected_components: int = 1) -> dict:
    raw = tm.load_mesh(stl_path, process=False)
    za_raw = int(np.sum(raw.area_faces <= 1e-12))
    mesh = tm.load_mesh(stl_path, process=True)
    za_proc = int(np.sum(mesh.area_faces <= 1e-12))
    min_edge = float(mesh.edges_unique_length.min()) if len(mesh.edges_unique_length) else 0.0
    comps = mesh.split(only_watertight=False)
    all_wt = all(bool(c.is_watertight) and bool(c.is_volume) for c in comps)
    all_on_bed = all(abs(float(c.bounds[0, 2])) < 0.002 for c in comps) if expected_components == 2 else True
    m_mf = to_solid(mesh)

    # Simulate bed placement + float32 round-trip to guard against near-coincident vertex collapse!
    v_bed = (mesh.vertices + np.array([135.0, 135.0, 0.0])).astype(np.float32).astype(np.float64)
    m_bed = tm.Trimesh(vertices=v_bed, faces=mesh.faces.copy(), process=True)
    bed_za = int(np.sum(m_bed.area_faces <= 1e-12))
    bed_ok = (
        len(m_bed.vertices) == len(mesh.vertices)
        and bed_za == 0
        and bool(m_bed.is_watertight)
        and bool(m_bed.is_volume)
        and bool(m_bed.is_winding_consistent)
    )
    ok = (
        za_raw == 0
        and za_proc == 0
        and min_edge >= 1e-4
        and bool(mesh.is_watertight)
        and bool(mesh.is_volume)
        and bool(mesh.is_winding_consistent)
        and all_wt
        and all_on_bed
        and bed_ok
        and len(comps) == expected_components
    )
    assert ok, (
        f"Topology audit FAILED on {stl_path.name}: za_raw={za_raw}, za_proc={za_proc}, min_edge={min_edge:.2e}, "
        f"wt={mesh.is_watertight}, vol={mesh.is_volume}, wind={mesh.is_winding_consistent}, comps={len(comps)}/{expected_components}, "
        f"all_on_bed={all_on_bed}, bed_ok={bed_ok} (bed_V={len(m_bed.vertices)}/{len(mesh.vertices)}, bed_za={bed_za})"
    )
    mn, mx = mesh.bounds[0], mesh.bounds[1]
    return {
        "vertices": int(len(mesh.vertices)),
        "facets": int(len(raw.faces)),
        "zero_area_degenerate_triangles": za_raw,
        "min_edge_length_mm": round(min_edge, 6),
        "float32_bed_placement_stable": bool(bed_ok),
        "connected_components": len(comps),
        "expected_components": expected_components,
        "all_components_touch_bed": bool(all_on_bed),
        "component_volumes_cm3": [round(float(c.volume) / 1000.0, 4) for c in comps],
        "trimesh_is_watertight": bool(mesh.is_watertight),
        "trimesh_is_volume": bool(mesh.is_volume),
        "trimesh_is_winding_consistent": bool(mesh.is_winding_consistent),
        "manifold3d_status": str(m_mf.status()),
        "manifold3d_volume_mm3": round(float(m_mf.volume()), 4),
        "min_mm": [round(float(x), 3) for x in mn],
        "max_mm": [round(float(x), 3) for x in mx],
        "size_mm": [round(float(x), 3) for x in (mx - mn)],
        "volume_cm3": round(float(mesh.volume) / 1000.0, 4),
        "sha256": sha256_file(stl_path),
    }


def main() -> int:
    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    SCENE_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)
    params = json.loads(PARAMS_JSON.read_text(encoding="utf-8"))

    print("[1/6] Running fail-closed CSG runner regressions ...")
    fc_res = run_csg_regressions()
    print(f"  [PASS] Fail-closed CSG regressions ({len(fc_res)}/5)")

    print("[2/6] Exporting & auditing 5 raw R5 print STLs (trimesh + manifold3d + float32 bed stability) ...")
    stl_audits = {}
    part_ids = []
    for key, pid, fname, exp_c, desc in PRINT_PARTS:
        out_stl = PRINT_DIR / fname
        run_openscad(SCAD_FILE, out_stl, {"part": key})
        info = audit_raw_stl(out_stl, expected_components=exp_c)
        stl_audits[fname] = {"physical_id": pid, "part_key": key, **info}
        part_ids.append({
            "physical_id": pid,
            "stl": f"print/{fname}",
            "part_key": key,
            "connected_bodies": info["connected_components"],
            "size_mm": info["size_mm"],
            "volume_cm3": info["volume_cm3"],
            "sha256": info["sha256"],
            "description": desc,
        })
        print(f"  [STL OK] {pid:7s} {fname:26s} | {info['size_mm']} mm | {info['volume_cm3']:6.2f} cm3 | V={info['vertices']} | min_e={info['min_edge_length_mm']:.4f} | bed_f32=OK")

    # Copy exact printed SH1 R3 reference (no reprint!) for scene assembly
    sh1_src = R3_DIR / "print/screen_holder.stl"
    assert sh1_src.exists(), f"Missing R3 SH1 reference: {sh1_src}"

    print("[3/6] Exporting placed assembly scene/ meshes & scene.json (folded 0 deg travel pose) ...")
    aux_dir = Path(tempfile.mkdtemp(prefix="r5_aux_"))
    try:
        for n in ("fixed", "leafL", "leafR", "board", "shaft", "knob", "reserve"):
            run_openscad(SCAD_FILE, aux_dir / f"{n}.stl", {"part": n})

        axis = np.array(params["saddle_r5_mm"]["hinge_axis_xyz"], dtype=float)  # [0, 158, 59]
        deck_z = params["design_architecture"]["duplo_field"]["deck_floor_z_mm"]  # 1.60
        pcb_z = params["duplo_carriers_mm"]["pcb_bottom_z_deck_mm"]  # 12.20
        knob_xy = params["duplo_carriers_mm"]["knob_carrier"]["default_centers_xy"]
        gp_xy = params["duplo_carriers_mm"]["gamepad_carrier"]["default_center_xy"]
        com_xy = params["duplo_carriers_mm"]["future_com15168_reservation"]["default_center_xy"]

        parts_meta = []
        def place(name: str, src: Path, role: str, t, group: str = "fixed", lid: bool = False, rot=None, lift=None):
            mesh = tm.load_mesh(src, process=True)
            R = np.eye(3) if rot is None else np.asarray(rot, dtype=float)
            T = np.eye(4)
            T[:3, :3] = R
            T[:3, 3] = np.asarray(t, dtype=float)
            mesh.apply_transform(T)
            rel = f"scene/{name}.stl"
            mesh.export(ROOT / rel)
            parts_meta.append({
                "file": rel,
                "role": role,
                "lid": lid,
                "group": group,
                "out": lift if lift is not None else ([0, 0, 0] if group == "fixed" else [0, 0, 54]),
            })

        place("tray", PRINT_DIR / "base.stl", "base", [0, 0, 0])
        h_rot = [[0, 0, -1], [-1, 0, 0], [0, 1, 0]]
        for side, hx in [("L", -93.8), ("R", 93.8)]:
            place(f"{side}0", aux_dir / "fixed.stl", "pivot", [hx + 11.0, axis[1], axis[2]], "fixed", False, h_rot)
            place(f"{side}1", aux_dir / (f"leaf{side}.stl"), "pivot", [hx + 11.0, axis[1], axis[2]], "fixed", True, h_rot)

        sh_rot = [[1, 0, 0], [0, 0, -1], [0, 1, 0]]
        place("frame", sh1_src, "lid", [0, 133.0, axis[2]], "fixed", True, sh_rot, [0, 0, 0])
        for sub in ("rear", "glass", "active"):
            place(sub, R3_DIR / f"cad/sim/asm_sh1_local_{sub}.stl", "screen", [0, 133.0, axis[2]], "screen", True, sh_rot, [0, -127, 0])

        for i, (kx, ky) in enumerate(knob_xy, 1):
            place(f"dk1_{i}", PRINT_DIR / "dk1_knob_carrier.stl", "carrier", [kx, ky, deck_z], f"knob{i}", False, None, [0, 0, 54])
            for sub in ("board", "shaft", "knob"):
                place(f"{sub}{i}", aux_dir / f"{sub}.stl", "knob", [kx, ky, pcb_z], f"knob{i}", False, None, [0, 0, 54])

        place("dp1", PRINT_DIR / "dp1_gamepad_carrier.stl", "carrier", [gp_xy[0], gp_xy[1], deck_z], "pad", False, None, [0, 0, 54])
        # Official Adafruit #5743 STL placed directly on DP1 R5 standoffs (centered on gp_xy, bottom at pcb_z)
        gp_raw = tm.load_mesh(ADAFRUIT_5743_STL, process=False)
        gp_cx = 0.5 * (gp_raw.bounds[0, 0] + gp_raw.bounds[1, 0])
        gp_cy = 0.5 * (gp_raw.bounds[0, 1] + gp_raw.bounds[1, 1])
        gp_z0 = gp_raw.bounds[0, 2]
        place("gamepad", ADAFRUIT_5743_STL, "pad", [gp_xy[0] - gp_cx, gp_xy[1] - gp_cy, pcb_z - gp_z0], "pad", False, None, [0, 0, 54])

        place("future", aux_dir / "reserve.stl", "reserve", [com_xy[0], com_xy[1], deck_z], "reserve", False, None, [0, 0, 54])
    finally:
        shutil.rmtree(aux_dir, ignore_errors=True)

    plates = [
        {
            "name": "Plate 1 · Complete R5 DUPLO Base + Both Hinges (print first; reuse SH1 R3)",
            "items": [
                ["print/base.stl",  135.0,  97.0],
                ["print/left.stl",   93.0, 225.0],
                ["print/right.stl", 177.0, 225.0],
            ],
        },
        {
            "name": "Plate 2 · Removable Functional DUPLO Carriers (3x DK1 R5 + 1x DP1 R5)",
            "items": [
                ["print/dk1_knob_carrier.stl",     74.0, 115.0],
                ["print/dk1_knob_carrier.stl",    122.0, 115.0],
                ["print/dk1_knob_carrier.stl",    170.0, 115.0],
                ["print/dp1_gamepad_carrier.stl", 122.0, 174.0],
            ],
        },
    ]
    scene_doc = {
        "title": "Saddle R5 · DUPLO",
        "revision": "R5",
        "axis": axis.tolist(),
        "open": 110.0,
        "reused_screen_holder": "SH1 R3 (printed 2026-12-12 00:23, 59.03 g)",
        "parts": parts_meta,
        "plates": plates,
        "gaps": {"radial": 0.45, "axial": 0.60, "glass": 0.50, "duplo_stud_play": 0.03},
    }
    (ROOT / "scene.json").write_text(json.dumps(scene_doc, indent=2) + "\n", encoding="utf-8")

    # Load Manifold solids for all scene parts (using per-component boxes for non-solid #5743 STL, exact verify.py method!)
    def load_scene_solid(p: dict) -> mf.Manifold:
        m = tm.load_mesh(ROOT / p["file"], process=True)
        if p["role"] == "pad" and not m.is_volume:
            boxes = []
            for b in m.split(only_watertight=False, repair=False):
                if np.min(b.extents) > 1e-5:
                    boxes.append(to_solid(tm.creation.box(bounds=b.bounds)))
            sol = mf.Manifold.batch_boolean(boxes, mf.OpType.Add)
            assert sol.status() == mf.Error.NoError
            p["box_proxy"] = True
            return sol
        return to_solid(m)

    for p in parts_meta:
        p["solid"] = load_scene_solid(p)

    def rot_lid(s: mf.Manifold, angle_deg: float) -> mf.Manifold:
        return s.translate((-axis).tolist()).rotate((-float(angle_deg), 0.0, 0.0)).translate(axis.tolist())

    def pose_of(p: dict, angle_deg: float, group: str | None = None, frac: float = 0.0) -> mf.Manifold:
        s = p["solid"]
        if group and p["group"] == group and frac != 0.0:
            s = s.translate((np.asarray(p["out"], float) * frac).tolist())
        return rot_lid(s, angle_deg) if p["lid"] else s

    print("[4/6] Verifying functional DUPLO clutch engagement, negative lateral blockers & 16 mm relocation ...")
    tray_sol = next(p["solid"] for p in parts_meta if p["file"] == "scene/tray.stl")
    frame_0 = next(p["solid"] for p in parts_meta if p["file"] == "scene/frame.stl")
    dk1_sol = to_solid(tm.load_mesh(PRINT_DIR / "dk1_knob_carrier.stl", process=True))
    dp1_sol = to_solid(tm.load_mesh(PRINT_DIR / "dp1_gamepad_carrier.stl", process=True))

    # 4a) Nominal seated clutch clash (must be 0.000 mm3) + lateral ±0.25 mm lateral blocking (> 2 mm3 in all 4 directions)
    clutch_checks = {}
    for label, sol, cx, cy in [("DK1_R5_at_K1", dk1_sol, -32.0, 84.0), ("DP1_R5_at_GP", dp1_sol, 32.0, 28.0)]:
        seated = sol.translate([cx, cy, deck_z])
        v0 = clash_vol(tray_sol, seated)
        assert v0 <= 0.001, f"Seated DUPLO clutch collision on {label}: {v0} mm3"
        lat = {}
        for dname, dx, dy in [("+X_0.25mm", 0.25, 0), ("-X_0.25mm", -0.25, 0), ("+Y_0.25mm", 0, 0.25), ("-Y_0.25mm", 0, -0.25)]:
            vl = clash_vol(tray_sol, seated.translate([dx, dy, 0]))
            assert vl > 2.0, f"Functional DUPLO clutch failed to engage laterally on {label} {dname}: {vl} mm3"
            lat[dname] = round(vl, 2)
        # Also verify vertical stud engagement depth (lift +4.50 mm clears studs cleanly; drop -0.5 mm hits deck!)
        v_clear = clash_vol(tray_sol, seated.translate([0, 0, 4.60]))
        v_seat_stop = clash_vol(tray_sol, seated.translate([0, 0, -0.50]))
        assert v_clear == 0.0 and v_seat_stop > 50.0
        clutch_checks[label] = {
            "seated_nominal_clash_mm3": round(v0, 5),
            "lateral_0p25mm_clutch_engagement_mm3": lat,
            "vertical_lift_4p6mm_clear_mm3": round(v_clear, 5),
            "vertical_drop_minus0p5mm_seat_stop_mm3": round(v_seat_stop, 2),
        }
        print(f"  [DUPLO CLUTCH] {label}: seated=0.0 | ±0.25mm engagement={lat}")

    # 4b) Station relocation on 16 mm DUPLO grid (checks base walls, stops, pedestals AND folded 0 deg SH1 R3!)
    reloc_tests = [
        ("DK1_front_left_col0_1",      dk1_sol, -80.0, 52.0),
        ("DK1_extreme_right_col10_11", dk1_sol,  80.0, 84.0),
        ("DK1_front_center_col3_4",    dk1_sol, -32.0, 52.0),
        ("DP1_left_shifted_col1_4",    dp1_sol, -48.0, 28.0),
        ("DP1_rear_center_col5_8",     dp1_sol,  16.0, 92.0),
    ]
    relocation_results = {}
    for rname, sol, rx, ry in reloc_tests:
        placed = sol.translate([rx, ry, deck_z])
        vb = clash_vol(tray_sol, placed)
        vf = clash_vol(frame_0, placed)
        assert vb <= 0.001 and vf <= 0.001, f"Relocation clash on {rname}: base={vb}, folded_sh1={vf}"
        relocation_results[rname] = {"xy_mm": [rx, ry], "vs_base_mm3": round(vb, 5), "vs_folded_sh1_mm3": round(vf, 5)}
    print(f"  [PASS] 5/5 alternate 16 mm DUPLO station relocations clear base, stops & folded SH1 R3 (0.000 mm3)")

    print("[5/6] Running 56-pose fold sweep (0..110 deg), overtravel/overclose stops, insertion, hinge & port checks ...")
    def test_pose(angle_deg: float, group: str | None = None, frac: float = 0.0) -> list:
        shapes = [pose_of(p, angle_deg, group, frac) for p in parts_meta]
        hits = []
        for (i, p), (j, q) in combinations(enumerate(parts_meta), 2):
            if group:
                if (p["group"] == group) == (q["group"] == group):
                    continue
            else:
                if p["lid"] == q["lid"]:
                    continue
            v = clash_vol(shapes[i], shapes[j])
            if v > 0.001:
                hits.append([p["file"], q["file"], round(v, 5)])
        return hits

    angles = list(range(0, 111, 2))
    swing_hits = {}
    for a in angles:
        for f1, f2, v in test_pose(float(a)):
            swing_hits.setdefault(f"{f1} vs {f2}", []).append([a, v])
    assert not swing_hits, f"Fold sweep collision detected: {swing_hits}"

    # Negative stop controls: 113 deg overtravel & -0.8 deg over-close!
    over_open = test_pose(113.0)
    over_close = test_pose(-0.8)
    assert len(over_open) > 0, "113 deg overtravel stop control failed to engage!"
    assert any(h[0] == "scene/tray.stl" and h[1] == "scene/frame.stl" for h in over_close), f"-0.8 deg closed stop control did not hit tray/frame: {over_close}"
    assert not any("knob" in h[0] or "knob" in h[1] or "gamepad" in h[0] or "gamepad" in h[1] or "glass" in h[0] or "glass" in h[1] for h in over_close), f"-0.8 deg overclose touched controls/glass: {over_close}"

    # Folded (0 deg) vertical clearances
    z_bezel = float(tm.load_mesh(ROOT / "scene/frame.stl").bounds[0, 2])
    z_glass = float(tm.load_mesh(ROOT / "scene/glass.stl").bounds[0, 2])
    z_knob_max = max(float(tm.load_mesh(ROOT / f"scene/knob{i}.stl").bounds[1, 2]) for i in (1, 2, 3))
    z_pad_max = float(tm.load_mesh(ROOT / "scene/gamepad.stl").bounds[1, 2])
    z_com_max = float(tm.load_mesh(ROOT / "scene/future.stl").bounds[1, 2])
    folded_clr = {
        "folded_sh1_bezel_z_min_mm": round(z_bezel, 2),
        "folded_cover_glass_z_min_mm": round(z_glass, 2),
        "illustrative_knob_cap_z_max_mm": round(z_knob_max, 2),
        "bezel_to_knob_cap_clearance_mm": round(z_bezel - z_knob_max, 2),
        "glass_to_knob_cap_clearance_mm": round(z_glass - z_knob_max, 2),
        "gamepad_5743_z_max_mm": round(z_pad_max, 2),
        "bezel_to_gamepad_clearance_mm": round(z_bezel - z_pad_max, 2),
        "future_com15168_32mm_env_z_max_mm": round(z_com_max, 2),
        "bezel_to_future_com15168_clearance_mm": round(z_bezel - z_com_max, 2),
        "glass_to_future_com15168_clearance_mm": round(z_glass - z_com_max, 2),
    }
    print(f"  [FOLDED 0 DEG] bezel={z_bezel:.2f} | knob_clr=+{folded_clr['bezel_to_knob_cap_clearance_mm']}mm | pad_clr=+{folded_clr['bezel_to_gamepad_clearance_mm']}mm | COM15168_clr=+{folded_clr['bezel_to_future_com15168_clearance_mm']}mm")

    # Insertion sweeps (screen + 3 knob carriers + gamepad carrier)
    insertion = {}
    samples = np.unique(np.r_[np.linspace(0, 1, 26), np.arange(1, 41) * 0.005])
    for grp in ("screen", "knob1", "knob2", "knob3", "pad"):
        hits = []
        for f in samples:
            for c in test_pose(110.0, grp, float(f)):
                hits.append([round(float(f), 4), c])
        assert not hits, f"Insertion collision for {grp}: {hits[:3]}"
        insertion[grp] = {"samples": int(len(samples)), "overlaps": 0}

    # Hinge 6-axis captive check + 51-step vertical drop-in + Ø7 mm vertical driver shaft + 46-step SH1 lift-out
    hinge_capture = {}
    for fn in ("left.stl", "right.stl"):
        bodies = tm.load_mesh(PRINT_DIR / fn, process=True).split(only_watertight=False)
        assert len(bodies) == 2
        a_s, b_s = to_solid(bodies[0]), to_solid(bodies[1])
        assert clash_vol(a_s, b_s) < 0.001
        stops = []
        for dvec in np.concatenate([np.eye(3), -np.eye(3)]):
            st = next((round(k / 20.0, 2) for k in range(1, 121) if clash_vol(a_s, b_s.translate((dvec * (k / 20.0)).tolist())) > 0.001), None)
            assert st is not None, f"Hinge {fn} escaped along {dvec}"
            stops.append(st)
        hinge_capture[fn] = {"first_blocked_mm_posXYZ_negXYZ": stops}

    driver_clashes = []
    for prefix, hx in [("L", -93.8), ("R", 93.8)]:
        a_s = next(p["solid"] for p in parts_meta if p["file"] == f"scene/{prefix}0.stl")
        b_s = rot_lid(next(p["solid"] for p in parts_meta if p["file"] == f"scene/{prefix}1.stl"), 110.0)
        for dz in range(51):
            assert clash_vol(tray_sol, a_s.translate([0, 0, float(dz)])) < 0.001
            assert clash_vol(tray_sol, b_s.translate([0, 0, float(dz)])) < 0.001
        drv = mf.Manifold.cylinder(80.0, 3.5, 3.5, 48).translate([hx, 144.2, 48.61])
        driver_clashes.append([round(clash_vol(drv, m), 5) for m in (a_s, b_s, tray_sol)])
    assert max(max(row) for row in driver_clashes) < 0.001, f"Hinge driver clash: {driver_clashes}"

    # 46-step SH1 R3 + screen lift-out from rotating cups at 110 deg
    for dist in range(46):
        for p in parts_meta:
            if p["role"] not in ("lid", "screen"):
                continue
            moved = rot_lid(p["solid"].translate([0.0, -float(dist), 0.0]), 110.0)
            for q in parts_meta:
                if q["role"] in ("lid", "screen"):
                    continue
                assert clash_vol(moved, pose_of(q, 110.0)) < 0.001, f"SH1 lift-out clash at {dist}mm: {p['file']} vs {q['file']}"

    # Open-pose (110 deg) port & Qwiic plug checks (consistent with hinge-lab/CABLES.md & ports.py!)
    # Screen-local (x, h=z_s, d=y_s) -> R5 folded frame: x'=x, y'=133-(z_s+61.5)=71.5-h, z'=59+(y_s-9.2)=49.8+d
    def scr_box_at_110(x0, x1, h0, h1, d0, d1) -> mf.Manifold:
        b = to_solid(tm.creation.box(bounds=[[x0, 71.5 - h1, 49.8 + d0], [x1, 71.5 - h0, 49.8 + d1]]))
        return rot_lid(b, 110.0)

    open_non_screen = [pose_of(p, 110.0) for p in parts_meta if p["role"] not in ("screen",)]
    port_checks = {}
    for pname, boxes in [
        ("usbc_native_54mm_pull", [scr_box_at_110(-55.2 - 19 - k, -55.2 - k, 10.53 - 6.2, 10.53 + 6.2, 10.47 - 3.4, 10.47 + 3.4) for k in (0, 25, 54)]),
        ("usbc_uart1_54mm_pull",  [scr_box_at_110(-55.2 - 19 - k, -55.2 - k, -4.57 - 6.2, -4.57 + 6.2, 10.47 - 3.4, 10.47 + 3.4) for k in (0, 25, 54)]),
        ("h1_i2c_25mm_pull",      [scr_box_at_110(44.8, 51.3, -3.7, 6.8, 17.7 + k, 25.7 + k) for k in (0, 12, 25)]),
        ("sd1_card_20mm_pull",    [scr_box_at_110(-42.0, -30.5, -41.7 - k, -26.7 - k, 9.2, 10.6) for k in (0, 10, 20)]),
    ]:
        mv = max(clash_vol(bx, env) for bx in boxes for env in open_non_screen)
        assert mv < 0.001, f"Open 110 deg port clash on {pname}: {mv} mm3"
        port_checks[pname] = {"max_clash_mm3": round(mv, 5)}

    # Qwiic JST-SH (+Y) plugs behind all 3 knobs (Y = 104.5..118.5) & behind #5743 CONN3 (Y = 39.5..53.5)
    qwiic_boxes = []
    for kx, ky in knob_xy:
        qwiic_boxes.append(to_solid(tm.creation.box(bounds=[[kx - 3.1, ky + 20.6, pcb_z + 1.6], [kx + 3.1, ky + 34.6, pcb_z + 5.6]])))
    qwiic_boxes.append(to_solid(tm.creation.box(bounds=[[gp_xy[0] - 3.1, gp_xy[1] + 11.5, pcb_z + 1.6], [gp_xy[0] + 3.1, gp_xy[1] + 25.5, pcb_z + 5.6]])))
    deck_only_110 = [pose_of(p, 110.0) for p in parts_meta if p["role"] in ("base", "pivot", "lid", "carrier")]
    qwiic_max = max(clash_vol(qb, env) for qb in qwiic_boxes for env in deck_only_110)
    assert qwiic_max < 0.001, f"Qwiic JST-SH plug clash: {qwiic_max} mm3"
    port_checks["qwiic_jst_sh_3knobs_and_5743"] = {"max_clash_mm3": round(qwiic_max, 5)}

    # Deliberate oversized USB-C negative control (18 x 15.6 mm cross section fails SH1 spine, matching CABLES.md!)
    bad_usb = scr_box_at_110(-74.0, -56.0, 10.53 - 7.8, 10.53 + 7.8, 10.47 - 9.0, 10.47 + 9.0)
    bad_usb_v = max(clash_vol(bad_usb, env) for env in open_non_screen)
    assert bad_usb_v > 50.0, f"Oversized USB negative control failed to trigger: {bad_usb_v}"
    port_checks["negative_control_oversized_usbc_mm3"] = round(bad_usb_v, 2)
    print(f"  [PASS] 56-pose sweep=0, overtravel={len(over_open)} hits, overclose=stop-only, 46-step SH1 lift=0, drivers=0, ports=0 (neg_ctrl={bad_usb_v:.1f} mm3)")

    print("[6/6] Writing part-ids.json & verification JSON reports ...")
    # Compute envelopes at 0 deg folded and 110 deg open
    m_all_0 = tm.util.concatenate([tm.load_mesh(ROOT / p["file"], process=True) for p in parts_meta if p["role"] in ("base", "pivot", "lid")])
    env_0 = [round(float(x), 3) for x in m_all_0.extents]
    b_open_min = np.array([1e9, 1e9, 1e9])
    b_open_max = np.array([-1e9, -1e9, -1e9])
    for p in parts_meta:
        if p["role"] in ("base", "pivot", "lid"):
            bb = pose_of(p, 110.0).bounding_box()
            b_open_min = np.minimum(b_open_min, bb[:3])
            b_open_max = np.maximum(b_open_max, bb[3:])
    env_110 = [round(float(x), 3) for x in (b_open_max - b_open_min)]

    now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    (ROOT / "part-ids.json").write_text(
        json.dumps({"revision": "R5", "generated_at_utc": now_utc, "reused_screen_holder": "SH1 R3", "parts": part_ids}, indent=2) + "\n",
        encoding="utf-8",
    )
    geom_rep = {
        "schema": "opentoy-retro-command-deck-r5-duplo-geometry-v1",
        "generated_at_utc": now_utc,
        "part_revision": "R5",
        "physical_status": "NOT_TESTED_UNPRINTED",
        "fail_closed_csg_regressions": fc_res,
        "raw_print_stls": stl_audits,
        "envelopes_mm": {"folded_0deg": env_0, "open_110deg": env_110},
    }
    motion_rep = {
        "schema": "opentoy-retro-command-deck-r5-duplo-motion-v1",
        "generated_at_utc": now_utc,
        "physical_status": "NOT_TESTED_UNPRINTED",
        "envelopes_mm": {"folded_0deg": env_0, "open_110deg": env_110},
        "folded_0deg_clearances_mm": folded_clr,
        "duplo_clutch_checks": clutch_checks,
        "duplo_station_relocation_checks": relocation_results,
        "fold_sweep_56_poses_0_to_110deg_overlaps": 0,
        "overtravel_113deg_stop_control": over_open[:4],
        "overclose_minus0p8deg_stop_control": over_close[:4],
        "insertion_routes_110deg": insertion,
        "hinge_6axis_capture": hinge_capture,
        "hinge_51step_drop_and_7mm_driver_mm3": driver_clashes,
        "sh1_46step_lift_out_overlaps": 0,
        "open_110deg_port_and_qwiic_checks": port_checks,
        "inherited_sh1_port_caveat": "Reused printed SH1 R3 passes slim plug straight-stroke clearance, but per hinge-lab/CABLES.md its rear spine crowds simultaneous 6-10 mm finger grips on both USB-C leads and H3 UART2; unplug external cables before folding and check real cable boots on the bench.",
        "honest_limits": [
            "All checks are discrete-sampled rigid CAD checks; stock-LEGO/DUPLO physical clutch force, print shrinkage, PLA breakaway torque, hinge wear, screw retention, and cable flex are NOT TESTED.",
            "Owner's positive report on printed SH1 R3 does NOT qualify the new R5 DUPLO stud/spline/tube clutch or R5 hinges.",
            "ABX00107 cap Z height and future COM-15168 32 mm envelope remain illustrative/unmeasured.",
        ],
    }
    (VERIFY_DIR / "geometry-verification.json").write_text(json.dumps(geom_rep, indent=2) + "\n", encoding="utf-8")
    (VERIFY_DIR / "motion-clearance.json").write_text(json.dumps(motion_rep, indent=2) + "\n", encoding="utf-8")
    print(f"[DONE] R5 DUPLO Saddle CAD & verification PASSED! Folded={env_0} mm | Open 110={env_110} mm")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
