#!/usr/bin/env python3
"""Build all sg90-neck-fit R2 STLs and run comprehensive geometry, dense motion &
assembly-transition routes, supplied stock-horn + full 3-pin plug insertion/extraction
checks, scoped mate-mask audits, negative blocker controls, multi-neighbor screwdriver
access checks, and sensitivity-bounded mass/CG/geometry-derived-inertia torque budgets.
"""

from __future__ import annotations

import hashlib
import json
import math
import subprocess
from pathlib import Path

import manifold3d
import numpy as np
import trimesh

PROJ_DIR = Path(__file__).resolve().parent.parent
CAD_FILE = PROJ_DIR / "cad" / "sg90_neck_fit.scad"
PRINT_DIR = PROJ_DIR / "print"
ASSETS_DIR = PROJ_DIR / "viewer" / "assets"
VERIFY_DIR = PROJ_DIR / "verification"

FIT_PARTS = [
    ("fit_pockets", "fit_pockets.stl", 1, "PKT R2"),
    ("fit_shim_s1", "shim_wedge_s1.stl", 1, "S1 R2"),
    ("fit_shim_s2", "shim_wedge_s2.stl", 1, "S2 R2"),
    ("fit_horns", "fit_horns.stl", 1, "HRN R2"),
    ("fit_pip_pivot", "fit_pip_pivot.stl", 3, "PIP R2"),
    ("fit_duplo_base", "fit_duplo_base.stl", 1, "DB2 R2"),
    ("fit_duplo_plate", "fit_duplo_plate.stl", 1, "DP2 R2"),
]

FULL_PARTS = [
    ("m1a_base", "m1a_base.stl", 1, "B1 R2"),
    ("m1b_yaw_turn", "m1b_yaw_turn.stl", 1, "Y1 R2"),
    ("m2a_neck_yoke", "m2a_neck_yoke.stl", 1, "N1 R2"),
    ("m2b_pitch_carrier", "m2b_pitch_carrier.stl", 1, "P1 R2"),
    ("m3_face_brow_pip", "m3_face_brow_pip.stl", 3, "F1 R2"),
]

ASM_PARTS = [
    "asm_m1a_base",
    "asm_m1b_yaw_turn",
    "asm_m2a_neck_yoke",
    "asm_m2b_pitch_carrier",
    "asm_m3_face_body",
    "asm_m3_brow_l",
    "asm_m3_brow_r",
    "asm_servo_yaw",
    "asm_servo_pitch",
    "asm_servo_exp",
    "asm_horn_yaw",
    "asm_horn_pitch",
    "asm_horn_exp",
    "asm_wire_yaw",
    "asm_wire_pitch",
    "asm_wire_exp",
]

PITCH_AXIS_Z = 98.0
YAW_DECK_TOP_Z = 36.0
BROW_PIVOT_X = 15.5
BROW_PIVOT_Z = 17.5
FACE_FRONT_Y = 15.5
M2B_DUPLO_Z_OFF = -19.0
M2B_DUPLO_Y_DECK = 2.0
PLA_DENSITY_G_CM3 = 1.24
OVERLAP_TOL_MM3 = 0.05


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def export_stl(part_name: str, out_path: Path) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    cmd = [
        "openscad",
        "-o",
        str(out_path),
        "--export-format",
        "binstl",
        "-D",
        f'part="{part_name}"',
        str(CAD_FILE),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"OpenSCAD failed on {part_name}:\n{res.stderr}\n{res.stdout}")


def mesh_to_manifold(tm: trimesh.Trimesh) -> manifold3d.Manifold:
    verts = np.asarray(tm.vertices, dtype=np.float32)
    faces = np.asarray(tm.faces, dtype=np.uint32)
    return manifold3d.Manifold(manifold3d.Mesh(vert_properties=verts, tri_verts=faces))


def box_manifold(x0: float, x1: float, y0: float, y1: float, z0: float, z1: float) -> manifold3d.Manifold:
    tm = trimesh.creation.box(extents=[x1 - x0, y1 - y0, z1 - z0])
    tm.apply_translation([(x0 + x1) / 2.0, (y0 + y1) / 2.0, (z0 + z1) / 2.0])
    return mesh_to_manifold(tm)


def rot_x(deg: float) -> np.ndarray:
    r = math.radians(deg)
    c, s = math.cos(r), math.sin(r)
    return np.array([[1, 0, 0, 0], [0, c, -s, 0], [0, s, c, 0], [0, 0, 0, 1]], dtype=np.float64)


def rot_y(deg: float) -> np.ndarray:
    r = math.radians(deg)
    c, s = math.cos(r), math.sin(r)
    return np.array([[c, 0, s, 0], [0, 1, 0, 0], [-s, 0, c, 0], [0, 0, 0, 1]], dtype=np.float64)


def rot_z(deg: float) -> np.ndarray:
    r = math.radians(deg)
    c, s = math.cos(r), math.sin(r)
    return np.array([[c, -s, 0, 0], [s, c, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]], dtype=np.float64)


def trans(x: float, y: float, z: float) -> np.ndarray:
    m = np.eye(4, dtype=np.float64)
    m[:3, 3] = [x, y, z]
    return m


def tx_m(m: manifold3d.Manifold, mat4: np.ndarray) -> manifold3d.Manifold:
    return m.transform(mat4[:3, :4].astype(np.float64))


def intersect_vol(a: manifold3d.Manifold, b: manifold3d.Manifold) -> float:
    return float((a ^ b).volume())


def right_brow_deg(left_deg: float) -> float:
    rad = math.radians(left_deg)
    return -math.degrees(math.atan2(math.sin(rad), 2.0 - math.cos(rad)))


def check_mesh_props(stl_path: Path, expected_components: int | None = None, check_bed: bool = False) -> dict:
    tm = trimesh.load_mesh(stl_path, force="mesh")
    parts = tm.split(only_watertight=False)
    n_comp = len(parts)
    pos_comp = sum(1 for p in parts if p.is_watertight and p.volume > 0)
    bmin = tm.bounds[0].tolist()
    bmax = tm.bounds[1].tolist()
    ext = tm.extents.tolist()
    info = {
        "file": str(stl_path.relative_to(PROJ_DIR)),
        "sha256": sha256_file(stl_path),
        "bytes": stl_path.stat().st_size,
        "watertight": bool(tm.is_watertight),
        "is_volume": bool(tm.is_volume),
        "volume_mm3": round(float(tm.volume), 2),
        "mass_g_solid_pla": round(float(tm.volume) * PLA_DENSITY_G_CM3 / 1000.0, 2),
        "components": n_comp,
        "positive_watertight_components": pos_comp,
        "bbox_min_mm": [round(v, 3) for v in bmin],
        "bbox_max_mm": [round(v, 3) for v in bmax],
        "extents_mm": [round(v, 3) for v in ext],
        "center_of_mass_mm": [round(float(v), 3) for v in tm.center_mass],
    }
    assert info["watertight"] and info["volume_mm3"] > 0, f"Non-watertight or zero volume: {stl_path.name}"
    if expected_components is not None:
        assert n_comp == expected_components and pos_comp == expected_components, (
            f"{stl_path.name}: expected {expected_components} components, got {n_comp} (wt={pos_comp})"
        )
    if check_bed:
        assert abs(bmin[2]) < 0.05, f"{stl_path.name} not seated on Z=0 (z_min={bmin[2]})"
    return info


def body_inertia_about_axis(
    tm: trimesh.Trimesh,
    mass_g: float,
    shift_mm: np.ndarray,
    axis_idx: int,
    axis_origin_mm: np.ndarray,
) -> float:
    """Compute mass moment of inertia (g*mm^2) about a coordinate axis through axis_origin_mm
    using trimesh's exact mesh inertia tensor + parallel-axis theorem.
    """
    tm_copy = tm.copy()
    tm_copy.density = mass_g / float(tm_copy.volume)  # g / mm^3
    # trimesh moment_inertia is about center_mass in mesh frame
    I_cm = float(tm_copy.moment_inertia[axis_idx, axis_idx])
    com = np.asarray(tm_copy.center_mass, dtype=np.float64) + shift_mm
    d = com - axis_origin_mm
    # Perpendicular distance squared to coordinate axis axis_idx
    perp2 = sum(float(d[k]) ** 2 for k in range(3) if k != axis_idx)
    return I_cm + mass_g * perp2


def main() -> None:
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)
    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    ASSETS_DIR.mkdir(parents=True, exist_ok=True)

    print("1. Exporting R2 fit-plate, full-prototype, and assembled-pose STLs...")
    mesh_report: dict[str, dict] = {}
    for pname, fname, ncomp, code in FIT_PARTS:
        out = PRINT_DIR / fname
        export_stl(pname, out)
        info = check_mesh_props(out, expected_components=ncomp, check_bed=True)
        info["part_code"] = code
        info["category"] = "fit_plate_printable"
        mesh_report[pname] = info

    for pname, fname, ncomp, code in FULL_PARTS:
        out = PRINT_DIR / fname
        export_stl(pname, out)
        info = check_mesh_props(out, expected_components=ncomp, check_bed=True)
        info["part_code"] = code
        info["category"] = "full_prototype_printable"
        mesh_report[pname] = info

    asm_meshes: dict[str, trimesh.Trimesh] = {}
    asm_manifolds: dict[str, manifold3d.Manifold] = {}
    for pname in ASM_PARTS:
        out = ASSETS_DIR / f"{pname}.stl"
        export_stl(pname, out)
        info = check_mesh_props(out, expected_components=1, check_bed=False)
        info["category"] = "assembled_reference_or_kinematic_body"
        mesh_report[pname] = info
        tm = trimesh.load_mesh(out, force="mesh")
        asm_meshes[pname] = tm
        asm_manifolds[pname] = mesh_to_manifold(tm)

    # Export non-printed 3-pin JR/Dupont plug reference mesh strictly for route testing (never on print plates!)
    plug_tmp = VERIFY_DIR / "_ref_plug_box_tmp.stl"
    export_stl("ref_plug_box", plug_tmp)
    plug_m = mesh_to_manifold(trimesh.load_mesh(plug_tmp, force="mesh"))
    plug_tmp.unlink()

    print(f"   All {len(FIT_PARTS) + len(FULL_PARTS) + len(ASM_PARTS)} STLs exported & verified watertight with exact component counts.")

    # 2. Scoped Mate-Mask Verification (NO blanket DUPLO/spline pair exclusions!)
    print("2. Auditing scoped mate masks (DUPLO clutch boxes & spline hubs)...")
    # Bounded 16 mm DUPLO 2x2 stud-engagement zone for M1B <-> M2A:
    #   X,Y in [-16.1, +16.1] mm, Z in [35.8, 41.2] mm (stud height 36.0..40.5 mm + 0.7 mm margin)
    duplo_yaw_mask = box_manifold(-16.1, 16.1, -16.1, 16.1, 35.8, 41.2)
    inter_m1b_m2a = asm_manifolds["asm_m1b_yaw_turn"] ^ asm_manifolds["asm_m2a_neck_yoke"]
    m1b_m2a_total = float(inter_m1b_m2a.volume())
    m1b_m2a_outside = float((inter_m1b_m2a - duplo_yaw_mask).volume())

    # Bounded 16 mm DUPLO 2x2 stud-engagement zone for M2B <-> M3_FACE (in Pitch local frame):
    #   X in [-16.1, +16.1], Y in [1.8, 7.2], Z in [-35.1, -2.9] mm
    duplo_face_mask = box_manifold(-16.1, 16.1, 1.8, 7.2, -35.1, -2.9)
    inter_m2b_m3 = asm_manifolds["asm_m2b_pitch_carrier"] ^ asm_manifolds["asm_m3_face_body"]
    m2b_m3_total = float(inter_m2b_m3.volume())
    m2b_m3_outside = float((inter_m2b_m3 - duplo_face_mask).volume())

    # Bounded spline-hub masks for servo <-> stock horn pairs
    spline_yaw_mask = box_manifold(-4.2, 4.2, -4.2, 4.2, 28.0, 33.2)
    sy_hy_out = float(((asm_manifolds["asm_servo_yaw"] ^ asm_manifolds["asm_horn_yaw"]) - spline_yaw_mask).volume())

    spline_pitch_mask = box_manifold(-53.5, -48.5, -4.2, 4.2, PITCH_AXIS_Z - 4.2, PITCH_AXIS_Z + 4.2)
    horn_pitch_desk = tx_m(asm_manifolds["asm_horn_pitch"], trans(0, 0, PITCH_AXIS_Z))
    sp_hp_out = float(((asm_manifolds["asm_servo_pitch"] ^ horn_pitch_desk) - spline_pitch_mask).volume())

    spline_exp_mask = box_manifold(-BROW_PIVOT_X - 4.2, -BROW_PIVOT_X + 4.2, -4.5, 4.5, BROW_PIVOT_Z - 4.2, BROW_PIVOT_Z + 4.2)
    horn_exp_local = tx_m(asm_manifolds["asm_horn_exp"], trans(-BROW_PIVOT_X, 0.0, BROW_PIVOT_Z))
    se_he_out = float(((asm_manifolds["asm_servo_exp"] ^ horn_exp_local) - spline_exp_mask).volume())

    scoped_mate_report = {
        "m1b_m2a_duplo_clutch_total_mm3": round(m1b_m2a_total, 4),
        "m1b_m2a_outside_clutch_box_mm3": round(m1b_m2a_outside, 4),
        "m2b_m3_duplo_clutch_total_mm3": round(m2b_m3_total, 4),
        "m2b_m3_outside_clutch_box_mm3": round(m2b_m3_outside, 4),
        "servo_yaw_vs_horn_outside_spline_mm3": round(sy_hy_out, 4),
        "servo_pitch_vs_horn_outside_spline_mm3": round(sp_hp_out, 4),
        "servo_exp_vs_horn_outside_spline_mm3": round(se_he_out, 4),
        "all_outside_masks_zero": all(
            v < OVERLAP_TOL_MM3 for v in (m1b_m2a_outside, m2b_m3_outside, sy_hy_out, sp_hp_out, se_he_out)
        ),
    }
    print("   Scoped mate masks outside-zone overlaps:", scoped_mate_report)

    # 3. Sampled Multi-Axis Operating Sweep (explicitly sampled — NOT continuous proof!)
    print("3. Running sampled multi-axis operating sweep...")
    yaw_vals = [-45.0, -30.0, -15.0, 0.0, 15.0, 30.0, 45.0]
    pitch_vals = [-25.0, -12.5, 0.0, 12.5, 25.0]
    brow_vals = [-25.0, -12.5, 0.0, 12.5, 25.0]

    collisions = []
    pair_checks = 0
    base_m = asm_manifolds["asm_m1a_base"]
    syaw_m = asm_manifolds["asm_servo_yaw"]
    wyaw_m = asm_manifolds["asm_wire_yaw"]

    yaw_pairs = [
        ("asm_m1a_base", "asm_m1b_yaw_turn"),
        ("asm_m1a_base", "asm_m2a_neck_yoke"),
        ("asm_m1a_base", "asm_servo_yaw"),
        ("asm_m1a_base", "asm_wire_yaw"),
        ("asm_m1a_base", "asm_horn_yaw"),
        ("asm_m1b_yaw_turn", "asm_servo_yaw"),
        ("asm_m1b_yaw_turn", "asm_wire_yaw"),
        ("asm_m1b_yaw_turn", "asm_horn_yaw"),
        ("asm_m2a_neck_yoke", "asm_servo_yaw"),
        ("asm_m2a_neck_yoke", "asm_servo_pitch"),
        ("asm_m2a_neck_yoke", "asm_wire_pitch"),
    ]
    for ydeg in yaw_vals:
        Ty = rot_z(ydeg)
        state = {
            "asm_m1a_base": base_m,
            "asm_servo_yaw": syaw_m,
            "asm_wire_yaw": wyaw_m,
            "asm_m1b_yaw_turn": tx_m(asm_manifolds["asm_m1b_yaw_turn"], Ty),
            "asm_horn_yaw": tx_m(asm_manifolds["asm_horn_yaw"], Ty),
            "asm_m2a_neck_yoke": tx_m(asm_manifolds["asm_m2a_neck_yoke"], Ty),
            "asm_servo_pitch": tx_m(asm_manifolds["asm_servo_pitch"], Ty),
            "asm_wire_pitch": tx_m(asm_manifolds["asm_wire_pitch"], Ty),
        }
        for a, b in yaw_pairs:
            vol = intersect_vol(state[a], state[b])
            pair_checks += 1
            if vol > OVERLAP_TOL_MM3:
                collisions.append({"pose": {"yaw": ydeg}, "pair": [a, b], "overlap_mm3": round(vol, 4)})

    pitch_pairs = [
        ("asm_m2a_neck_yoke", "asm_m2b_pitch_carrier"),
        ("asm_m2a_neck_yoke", "asm_m3_face_body"),
        ("asm_m2a_neck_yoke", "asm_horn_pitch"),
        ("asm_m2a_neck_yoke", "asm_servo_exp"),
        ("asm_m2a_neck_yoke", "asm_wire_exp"),
        ("asm_m2b_pitch_carrier", "asm_servo_pitch"),
        ("asm_m2b_pitch_carrier", "asm_horn_pitch"),
        ("asm_m2b_pitch_carrier", "asm_servo_exp"),
        ("asm_m2b_pitch_carrier", "asm_wire_exp"),
        ("asm_m3_face_body", "asm_servo_pitch"),
        ("asm_m3_face_body", "asm_servo_exp"),
        ("asm_m3_face_body", "asm_wire_exp"),
        ("asm_m1a_base", "asm_m3_face_body"),
        ("asm_m1b_yaw_turn", "asm_m3_face_body"),
    ]
    for ydeg in [-45.0, 0.0, 45.0]:
        Ty = rot_z(ydeg)
        yoke_m = tx_m(asm_manifolds["asm_m2a_neck_yoke"], Ty)
        turn_m = tx_m(asm_manifolds["asm_m1b_yaw_turn"], Ty)
        spitch_m = tx_m(asm_manifolds["asm_servo_pitch"], Ty)
        for pdeg in pitch_vals:
            Tp = Ty @ trans(0.0, 0.0, PITCH_AXIS_Z) @ rot_x(pdeg)
            state = {
                "asm_m1a_base": base_m,
                "asm_m1b_yaw_turn": turn_m,
                "asm_m2a_neck_yoke": yoke_m,
                "asm_servo_pitch": spitch_m,
                "asm_m2b_pitch_carrier": tx_m(asm_manifolds["asm_m2b_pitch_carrier"], Tp),
                "asm_horn_pitch": tx_m(asm_manifolds["asm_horn_pitch"], Tp),
                "asm_m3_face_body": tx_m(asm_manifolds["asm_m3_face_body"], Tp),
                "asm_servo_exp": tx_m(asm_manifolds["asm_servo_exp"], Tp),
                "asm_wire_exp": tx_m(asm_manifolds["asm_wire_exp"], Tp),
            }
            for a, b in pitch_pairs:
                vol = intersect_vol(state[a], state[b])
                pair_checks += 1
                if vol > OVERLAP_TOL_MM3:
                    collisions.append({"pose": {"yaw": ydeg, "pitch": pdeg}, "pair": [a, b], "overlap_mm3": round(vol, 4)})

    brow_pairs = [
        ("asm_m3_face_body", "asm_m3_brow_l"),
        ("asm_m3_face_body", "asm_m3_brow_r"),
        ("asm_m3_face_body", "asm_horn_exp"),
        ("asm_m3_brow_l", "asm_m3_brow_r"),
        ("asm_m3_brow_l", "asm_horn_exp"),
        ("asm_m3_brow_l", "asm_servo_exp"),
        ("asm_m3_brow_r", "asm_servo_exp"),
    ]
    face_local = asm_manifolds["asm_m3_face_body"]
    sexp_local = asm_manifolds["asm_servo_exp"]
    for bdeg in brow_vals:
        rdeg = right_brow_deg(bdeg)
        Tbl = trans(-BROW_PIVOT_X, 0.0, BROW_PIVOT_Z) @ rot_y(-bdeg)
        Tbr = trans(BROW_PIVOT_X, 0.0, BROW_PIVOT_Z) @ rot_y(-rdeg)
        state = {
            "asm_m3_face_body": face_local,
            "asm_servo_exp": sexp_local,
            "asm_m3_brow_l": tx_m(asm_manifolds["asm_m3_brow_l"], Tbl),
            "asm_m3_brow_r": tx_m(asm_manifolds["asm_m3_brow_r"], Tbr),
            "asm_horn_exp": tx_m(asm_manifolds["asm_horn_exp"], Tbl),
        }
        for a, b in brow_pairs:
            vol = intersect_vol(state[a], state[b])
            pair_checks += 1
            if vol > OVERLAP_TOL_MM3:
                collisions.append({"pose": {"brow": bdeg, "brow_r": round(rdeg, 2)}, "pair": [a, b], "overlap_mm3": round(vol, 4)})

    # Combined 3-axis corners
    for ydeg in [-45.0, 45.0]:
        Ty = rot_z(ydeg)
        yoke_m = tx_m(asm_manifolds["asm_m2a_neck_yoke"], Ty)
        for pdeg in [-25.0, 25.0]:
            Tp = Ty @ trans(0.0, 0.0, PITCH_AXIS_Z) @ rot_x(pdeg)
            for bdeg in [-25.0, 25.0]:
                rdeg = right_brow_deg(bdeg)
                bl_m = tx_m(asm_manifolds["asm_m3_brow_l"], Tp @ trans(-BROW_PIVOT_X, 0.0, BROW_PIVOT_Z) @ rot_y(-bdeg))
                br_m = tx_m(asm_manifolds["asm_m3_brow_r"], Tp @ trans(BROW_PIVOT_X, 0.0, BROW_PIVOT_Z) @ rot_y(-rdeg))
                for bname, bm in [("asm_m3_brow_l", bl_m), ("asm_m3_brow_r", br_m)]:
                    vol = intersect_vol(yoke_m, bm)
                    pair_checks += 1
                    if vol > OVERLAP_TOL_MM3:
                        collisions.append({"pose": {"yaw": ydeg, "pitch": pdeg, "brow": bdeg}, "pair": ["asm_m2a_neck_yoke", bname], "overlap_mm3": round(vol, 4)})

    print(f"   Sampled operating sweep: {pair_checks} pair checks -> {len(collisions)} unintended collisions.")
    if collisions:
        for c in collisions[:10]:
            print("   COLLISION:", c)

    # 4. Dense Assembly, Transition, Horn + Servo, Full-Plug & Multi-Neighbor Servicing Routes
    print("4. Running dense sampled assembly, transition, horn, full-plug, and multi-neighbor screw checks...")
    routes: dict[str, dict] = {}
    yoke0 = asm_manifolds["asm_m2a_neck_yoke"]
    pcar0_desk = tx_m(asm_manifolds["asm_m2b_pitch_carrier"], trans(0, 0, PITCH_AXIS_Z))
    face0_desk = tx_m(face_local, trans(0, 0, PITCH_AXIS_Z))
    browl0_desk = tx_m(asm_manifolds["asm_m3_brow_l"], trans(-BROW_PIVOT_X, 0, PITCH_AXIS_Z + BROW_PIVOT_Z))
    browr0_desk = tx_m(asm_manifolds["asm_m3_brow_r"], trans(BROW_PIVOT_X, 0, PITCH_AXIS_Z + BROW_PIVOT_Z))
    turn0 = asm_manifolds["asm_m1b_yaw_turn"]

    # 4a. Yaw twist-lock dense drop (+90 deg, 1 mm steps) + dense twist transition (+90 -> -48 deg, 3 deg steps)
    yaw_drop_dz = [float(z) for z in range(28, -1, -1)]
    yaw_drop_hits = []
    for dz in yaw_drop_dz:
        v = intersect_vol(base_m, tx_m(turn0, trans(0, 0, dz) @ rot_z(90.0)))
        if v > OVERLAP_TOL_MM3:
            yaw_drop_hits.append({"dz_mm": dz, "vol_mm3": round(v, 4)})
    yaw_twist_angs = [float(a) for a in range(90, -51, -3)]
    yaw_twist_hits = []
    for a in yaw_twist_angs:
        v = intersect_vol(base_m, tx_m(turn0, rot_z(a)))
        if v > OVERLAP_TOL_MM3:
            yaw_twist_hits.append({"yaw_deg": a, "vol_mm3": round(v, 4)})
    # Measure exact captive angle envelope (lift +5.5 mm engages bayonet ledges)
    yaw_captive_map = {}
    for a in range(-60, 65, 5):
        v = intersect_vol(base_m, tx_m(turn0, trans(0, 0, 5.5) @ rot_z(float(a))))
        yaw_captive_map[str(a)] = round(v, 2)
    routes["yaw_twist_lock_dense"] = {
        "drop_90deg_steps": len(yaw_drop_dz),
        "drop_90deg_step_mm": 1.0,
        "drop_90deg_hits": yaw_drop_hits,
        "twist_90_to_neg48_steps": len(yaw_twist_angs),
        "twist_step_deg": 3.0,
        "twist_hits": yaw_twist_hits,
        "captive_lift_5p5mm_by_deg": yaw_captive_map,
        "captive_across_operating_pm45": all(yaw_captive_map[str(a)] > 5.0 for a in range(-45, 50, 5)),
        "pass": len(yaw_drop_hits) == 0 and len(yaw_twist_hits) == 0 and all(yaw_captive_map[str(a)] > 5.0 for a in range(-45, 50, 5)),
        "note": "Intentional no fixed mechanical hard stop at +/-45 deg so +90 deg tool-free assembly stays open; bayonet ledges retain Y1 R2 axially through +/-55 deg.",
    }

    # 4b. Pitch keyed C-cup dense drop (+90 deg, 1 mm steps) + dense rotation transition (+90 -> -30 deg, 3 deg steps)
    pitch_drop_dz = [float(z) for z in range(26, -1, -1)]
    pitch_drop_hits = []
    for dz in pitch_drop_dz:
        v = intersect_vol(yoke0, tx_m(asm_manifolds["asm_m2b_pitch_carrier"], trans(0, 0, PITCH_AXIS_Z + dz) @ rot_x(90.0)))
        if v > OVERLAP_TOL_MM3:
            pitch_drop_hits.append({"dz_mm": dz, "vol_mm3": round(v, 4)})
    pitch_rot_angs = [float(a) for a in range(90, -33, -3)]
    pitch_rot_hits = []
    for a in pitch_rot_angs:
        v = intersect_vol(yoke0, tx_m(asm_manifolds["asm_m2b_pitch_carrier"], trans(0, 0, PITCH_AXIS_Z) @ rot_x(a)))
        if v > OVERLAP_TOL_MM3:
            pitch_rot_hits.append({"pitch_deg": a, "vol_mm3": round(v, 4)})
    pitch_captive_map = {}
    for a in range(-40, 45, 5):
        v = intersect_vol(yoke0, tx_m(asm_manifolds["asm_m2b_pitch_carrier"], trans(0, 0, PITCH_AXIS_Z + 3.0) @ rot_x(float(a))))
        pitch_captive_map[str(a)] = round(v, 2)
    routes["pitch_keyed_ccup_dense"] = {
        "drop_90deg_steps": len(pitch_drop_dz),
        "drop_90deg_step_mm": 1.0,
        "drop_90deg_hits": pitch_drop_hits,
        "rotate_90_to_neg30_steps": len(pitch_rot_angs),
        "rotate_step_deg": 3.0,
        "rotate_hits": pitch_rot_hits,
        "captive_lift_3p0mm_by_deg": pitch_captive_map,
        "captive_across_operating_pm25": all(pitch_captive_map[str(a)] > 5.0 for a in range(-25, 30, 5)),
        "pass": len(pitch_drop_hits) == 0 and len(pitch_rot_hits) == 0 and all(pitch_captive_map[str(a)] > 5.0 for a in range(-25, 30, 5)),
        "note": "Intentional no fixed mechanical hard stop at +/-25 deg so +90 deg drop-in assembly stays open; double-D C-cups retain P1 R2 axially through +/-40 deg.",
    }

    # 4c. Pre-mounted Servo + Stock Single-Arm Horn insertion & reverse servicing (dense 1.5 mm steps WITH neighboring parts!)
    # Servo 1 + H1: slides straight UP from underneath B1 (dz = -36 -> 0 mm) into seated B1 + Y1 (yaw=0) without twisting spline!
    s1_h1_env = base_m + turn0  # B1 + seated Y1!
    s1_h1_steps = [round(-36.0 + i * 1.5, 2) for i in range(25)]
    s1_h1_hits = []
    hyaw0 = asm_manifolds["asm_horn_yaw"]
    for dz in s1_h1_steps:
        vs = intersect_vol(s1_h1_env, tx_m(syaw_m, trans(0, 0, dz)))
        vh = intersect_vol(s1_h1_env, tx_m(hyaw0, trans(0, 0, dz)))
        if vs > OVERLAP_TOL_MM3 or vh > OVERLAP_TOL_MM3:
            s1_h1_hits.append({"dz_mm": dz, "servo_vol": round(vs, 4), "horn_vol": round(vh, 4)})

    # Servo 2 + H2: slides straight DOWN (dz = +36 -> 0 mm) into seated N1 + P1 + F1 (pitch=0) without removing P1/F1!
    s2_h2_env = yoke0 + pcar0_desk + face0_desk
    s2_h2_steps = [round(36.0 - i * 1.5, 2) for i in range(25)]
    s2_h2_hits = []
    spitch0 = asm_manifolds["asm_servo_pitch"]
    for dz in s2_h2_steps:
        vs = intersect_vol(s2_h2_env, tx_m(spitch0, trans(0, 0, dz)))
        vh = intersect_vol(s2_h2_env, tx_m(horn_pitch_desk, trans(0, 0, dz)))
        if vs > OVERLAP_TOL_MM3 or vh > OVERLAP_TOL_MM3:
            s2_h2_hits.append({"dz_mm": dz, "servo_vol": round(vs, 4), "horn_vol": round(vh, 4)})

    # Servo 3 + H3: slides straight FORWARD (dy = -36 -> 0 mm) from open back into seated F1 + BROW_L + BROW_R + P1 + N1!
    s3_h3_env = face0_desk + browl0_desk + browr0_desk + pcar0_desk + yoke0
    sexp0_desk = tx_m(sexp_local, trans(0, 0, PITCH_AXIS_Z))
    hexp0_desk = tx_m(horn_exp_local, trans(0, 0, PITCH_AXIS_Z))
    s3_h3_steps = [round(-36.0 + i * 1.5, 2) for i in range(25)]
    s3_h3_hits = []
    for dy in s3_h3_steps:
        vs = intersect_vol(s3_h3_env, tx_m(sexp0_desk, trans(0, dy, 0)))
        vh = intersect_vol(s3_h3_env, tx_m(hexp0_desk, trans(0, dy, 0)))
        if vs > OVERLAP_TOL_MM3 or vh > OVERLAP_TOL_MM3:
            s3_h3_hits.append({"dy_mm": dy, "servo_vol": round(vs, 4), "horn_vol": round(vh, 4)})

    routes["servo_plus_stock_horn_insertion_and_servicing"] = {
        "yaw_s1_h1_bottom_up_steps": len(s1_h1_steps),
        "yaw_s1_h1_hits_vs_B1_Y1": s1_h1_hits,
        "pitch_s2_h2_top_down_steps": len(s2_h2_steps),
        "pitch_s2_h2_hits_vs_N1_P1_F1": s2_h2_hits,
        "exp_s3_h3_rear_forward_steps": len(s3_h3_steps),
        "exp_s3_h3_hits_vs_F1_Brows_P1_N1": s3_h3_hits,
        "all_pass": len(s1_h1_hits) == 0 and len(s2_h2_hits) == 0 and len(s3_h3_hits) == 0,
    }

    # 4d. Full 8.2 x 3.0 x 14.5 mm 3-pin JR/Dupont plug threading routes (2.0 mm steps through all 3 exits!)
    # Yaw plug: enters bottom of B1 at (0, -18, 5.0), oriented with length along Y (rot_z(90)), exits rearward Y = -18..-56 mm!
    plug_yaw_hits = []
    for y in range(-18, -58, -2):
        pm = tx_m(plug_m, trans(0.0, float(y), 5.0) @ rot_z(90.0))
        v = intersect_vol(base_m, pm)
        if v > OVERLAP_TOL_MM3:
            plug_yaw_hits.append({"y_mm": y, "vol_mm3": round(v, 4)})
    # Pitch plug: threads straight down through N1 open bottom chute at X = -75.5, Y = 0, Z = 105..50 mm (length along Z -> rot_y(90))
    plug_pitch_hits = []
    for z in range(106, 50, -2):
        pm = tx_m(plug_m, trans(-75.5, 0.0, float(z)) @ rot_y(90.0))
        v = intersect_vol(yoke0, pm)
        if v > OVERLAP_TOL_MM3:
            plug_pitch_hits.append({"z_mm": z, "vol_mm3": round(v, 4)})
    # Expression plug: threads straight out +X rear slot of F1 (in pitch local frame: X = -10..+24 mm, Y = -16.5 mm, Z = BROW_PIVOT_Z)
    plug_exp_hits = []
    for x in range(-10, 26, 2):
        pm = tx_m(plug_m, trans(float(x), -16.5, PITCH_AXIS_Z + BROW_PIVOT_Z) @ rot_x(90.0))
        v = intersect_vol(face0_desk + pcar0_desk, pm)
        if v > OVERLAP_TOL_MM3:
            plug_exp_hits.append({"x_mm": x, "vol_mm3": round(v, 4)})

    routes["full_3pin_plug_8p2x3p0x14p5_routes"] = {
        "yaw_rear_tunnel_hits": plug_yaw_hits,
        "pitch_bottom_chute_hits": plug_pitch_hits,
        "exp_rear_plus_x_slot_hits": plug_exp_hits,
        "all_pass": len(plug_yaw_hits) == 0 and len(plug_pitch_hits) == 0 and len(plug_exp_hits) == 0,
    }

    # 4e. Screwdriver shaft probes (Ø4.8 mm Phillips shaft) checked WITH NEIGHBORING INSTALLED PARTS!
    # Yaw screw probe: checked against B1 + Y1 (requires N1 unsnapped at DUPLO joint — documented!)
    probe_yaw = tx_m(mesh_to_manifold(trimesh.creation.cylinder(radius=2.4, height=40.0, sections=32)), trans(0, 0, 51.0))
    # Pitch screw probe: checked against N1 + P1 + F1 + Brows ALL ASSEMBLED (straight through right trunnion!)
    probe_pitch = tx_m(
        mesh_to_manifold(trimesh.creation.cylinder(radius=2.4, height=110.0, sections=32)),
        trans(5.0, 0.0, PITCH_AXIS_Z) @ rot_y(90.0),
    )
    # Exp screw probe: checked against F1 + BROW_L + BROW_R + P1 + N1 ALL ASSEMBLED (straight from front!)
    probe_exp = tx_m(
        mesh_to_manifold(trimesh.creation.cylinder(radius=2.2, height=45.0, sections=32)),
        trans(-BROW_PIVOT_X, 28.0, PITCH_AXIS_Z + BROW_PIVOT_Z) @ rot_x(90.0),
    )
    routes["screwdriver_access_with_neighbors"] = {
        "yaw_probe_vs_B1_Y1_mm3": round(intersect_vol(base_m + turn0, probe_yaw), 4),
        "yaw_service_note": "Unsnap N1 R2 at 2x2 DUPLO joint for straight-down vertical access to Yaw horn screw (or pre-screw H1 on bench before bottom-up insertion).",
        "pitch_probe_vs_N1_P1_F1_Brows_mm3": round(intersect_vol(yoke0 + pcar0_desk + face0_desk + browl0_desk + browr0_desk, probe_pitch), 4),
        "exp_probe_vs_F1_Brows_P1_N1_mm3": round(intersect_vol(face0_desk + browl0_desk + browr0_desk + pcar0_desk + yoke0, probe_exp), 4),
    }

    # 4f. Negative Blocker Controls (MUST detect injected blockers > 1.0 mm^3!)
    print("5. Running negative blocker controls (confirming collision checker detects defects)...")
    neg_controls = {}
    # Control 1: 4 mm cube blocking Yaw turntable rim
    blk_yaw = box_manifold(27.0, 31.0, -2.0, 2.0, 23.0, 27.0)
    neg_controls["blocker_in_yaw_turntable_mm3"] = round(intersect_vol(turn0, blk_yaw), 3)
    # Control 2: 4 mm cube blocking Pitch carrier solid spine (below the Ø6.4 mm screwdriver bore!)
    blk_pitch = box_manifold(-2.0, 2.0, -3.5, 0.5, PITCH_AXIS_Z - 6.0, PITCH_AXIS_Z - 3.5)
    neg_controls["blocker_in_pitch_carrier_mm3"] = round(intersect_vol(pcar0_desk, blk_pitch), 3)
    # Control 3: 4 mm cube blocking DUPLO pair OUTSIDE the scoped DUPLO clutch mask
    blk_duplo_outside = box_manifold(18.0, 22.0, -2.0, 2.0, 36.5, 40.5)
    inter_neg_duplo = (asm_manifolds["asm_m1b_yaw_turn"] + blk_duplo_outside) ^ asm_manifolds["asm_m2a_neck_yoke"]
    neg_controls["blocker_outside_duplo_mask_mm3"] = round(float((inter_neg_duplo - duplo_yaw_mask).volume()), 3)
    # Control 4: 4 mm cube blocking Servo 3 + H3 rear insertion route (inside Servo 3 body at dy = -12 mm!)
    blk_s3 = box_manifold(-16.0, -12.0, -34.0, -26.0, PITCH_AXIS_Z + BROW_PIVOT_Z - 2.0, PITCH_AXIS_Z + BROW_PIVOT_Z + 2.0)
    neg_controls["blocker_in_servo3_insertion_mm3"] = round(intersect_vol(tx_m(sexp0_desk, trans(0, -12.0, 0)), blk_s3), 3)
    neg_controls["all_negative_controls_detected"] = all(v > 1.0 for v in neg_controls.values())
    print("   Negative controls:", neg_controls)

    # 4g. Optional fit-plate ear tab strain
    beam_L, beam_t, beam_delta = 12.5, 1.25, 0.85
    eps_strain = 3.0 * beam_t * beam_delta / (2.0 * beam_L ** 2)
    routes["optional_fit_plate_ear_tab_strain"] = {
        "beam_length_mm": beam_L,
        "beam_thickness_mm": beam_t,
        "bead_deflection_mm": beam_delta,
        "analytical_outer_fiber_strain_pct": round(eps_strain * 100.0, 2),
        "passes_1p5pct_screen": eps_strain * 100.0 < 1.50,
    }

    # 5. Sensitivity-Bounded Mass, CG & Exact Geometry-Derived Inertia Torque Budget
    print("6. Computing sensitivity-bounded mass, CG & exact geometry-derived inertia torque budgets...")
    # Load actual saved U1 Generic PLA sliced masses if already generated (two-pass or nominal fallback)
    sliced_json_path = VERIFY_DIR / "slicer-verification.json"
    sliced_masses = None
    if sliced_json_path.exists():
        try:
            sd = json.loads(sliced_json_path.read_text())
            indiv = sd.get("individual_stl_slice_results", {})
            if all(k in indiv for k in ("m1a_base.stl", "m1b_yaw_turn.stl", "m2a_neck_yoke.stl", "m2b_pitch_carrier.stl", "m3_face_brow_pip.stl")):
                # Split m3_face_brow_pip proportionally by volume among FACE/BROW_L/BROW_R
                m3_tot_g = float(indiv["m3_face_brow_pip.stl"]["filament_g"])
                v_f = mesh_report["asm_m3_face_body"]["volume_mm3"]
                v_l = mesh_report["asm_m3_brow_l"]["volume_mm3"]
                v_r = mesh_report["asm_m3_brow_r"]["volume_mm3"]
                v_sum = v_f + v_l + v_r
                sliced_masses = {
                    "m1a_base": float(indiv["m1a_base.stl"]["filament_g"]),
                    "m1b_yaw_turn": float(indiv["m1b_yaw_turn.stl"]["filament_g"]),
                    "m2a_neck_yoke": float(indiv["m2a_neck_yoke.stl"]["filament_g"]),
                    "m2b_pitch_carrier": float(indiv["m2b_pitch_carrier.stl"]["filament_g"]),
                    "m3_face_body": round(m3_tot_g * v_f / v_sum, 2),
                    "m3_brow_l": round(m3_tot_g * v_l / v_sum, 2),
                    "m3_brow_r": round(m3_tot_g * v_r / v_sum, 2),
                }
        except Exception:
            sliced_masses = None

    solid_masses = {
        "m1a_base": mesh_report["asm_m1a_base"]["mass_g_solid_pla"],
        "m1b_yaw_turn": mesh_report["asm_m1b_yaw_turn"]["mass_g_solid_pla"],
        "m2a_neck_yoke": mesh_report["asm_m2a_neck_yoke"]["mass_g_solid_pla"],
        "m2b_pitch_carrier": mesh_report["asm_m2b_pitch_carrier"]["mass_g_solid_pla"],
        "m3_face_body": mesh_report["asm_m3_face_body"]["mass_g_solid_pla"],
        "m3_brow_l": mesh_report["asm_m3_brow_l"]["mass_g_solid_pla"],
        "m3_brow_r": mesh_report["asm_m3_brow_r"]["mass_g_solid_pla"],
    }

    def run_budget_case(label: str, pm: dict[str, float], m_servo: float, m_horn: float, m_wire: float, wire_y_bias_mm: float) -> dict:
        m_brow_stage = pm["m3_brow_l"] + pm["m3_brow_r"] + m_horn
        m_pitch_stage = pm["m2b_pitch_carrier"] + pm["m3_face_body"] + pm["m3_brow_l"] + pm["m3_brow_r"] + m_servo + 2 * m_horn + m_wire
        m_yaw_stage = pm["m1b_yaw_turn"] + pm["m2a_neck_yoke"] + m_servo + m_pitch_stage + m_wire

        # Include ALL pitch-stage items in CG (printed bodies + Servo 3 + Horn 2 + Horn 3 + bounded Wire 3 offset!)
        pitch_items = [
            (pm["m2b_pitch_carrier"], np.asarray(asm_meshes["asm_m2b_pitch_carrier"].center_mass)),
            (pm["m3_face_body"], np.asarray(asm_meshes["asm_m3_face_body"].center_mass)),
            (pm["m3_brow_l"], np.asarray(asm_meshes["asm_m3_brow_l"].center_mass) + np.array([-BROW_PIVOT_X, 0.0, BROW_PIVOT_Z])),
            (pm["m3_brow_r"], np.asarray(asm_meshes["asm_m3_brow_r"].center_mass) + np.array([BROW_PIVOT_X, 0.0, BROW_PIVOT_Z])),
            (m_servo, np.asarray(asm_meshes["asm_servo_exp"].center_mass)),
            (m_horn, np.asarray(asm_meshes["asm_horn_pitch"].center_mass)),
            (m_horn, np.asarray(asm_meshes["asm_horn_exp"].center_mass) + np.array([-BROW_PIVOT_X, 0.0, BROW_PIVOT_Z])),
            (m_wire, np.array([10.0, wire_y_bias_mm, 12.0])),
        ]
        tot_p_m = sum(m for m, _ in pitch_items)
        pitch_cg = sum(m * c for m, c in pitch_items) / tot_p_m
        pitch_r_yz = float(math.hypot(pitch_cg[1], pitch_cg[2]))

        pitch_grav_max = 0.0
        for pdeg in np.linspace(-25.0, 25.0, 51):
            rad = math.radians(pdeg)
            y_rot_cm = abs(pitch_cg[1] * math.cos(rad) - pitch_cg[2] * math.sin(rad)) / 10.0
            pitch_grav_max = max(pitch_grav_max, (tot_p_m / 1000.0) * y_rot_cm)

        # Eyebrow gravity torque (actual COM lever of BROW_L + H3 + BROW_R around pivot)
        bl_cm = np.asarray(asm_meshes["asm_m3_brow_l"].center_mass)
        br_cm = np.asarray(asm_meshes["asm_m3_brow_r"].center_mass)
        h3_cm = np.asarray(asm_meshes["asm_horn_exp"].center_mass)
        brow_grav_max = (
            pm["m3_brow_l"] * math.hypot(bl_cm[0], bl_cm[2])
            + pm["m3_brow_r"] * math.hypot(br_cm[0], br_cm[2])
            + m_horn * math.hypot(h3_cm[0], h3_cm[2])
        ) / 10000.0  # g*mm -> kg*cm

        # Exact geometry-derived moments of inertia (g*mm^2 -> kg*cm*s^2 via / (1e5 * 980.665))
        # g*mm^2 = 1e-3 kg * 1e-2 cm^2 = 1e-5 kg*cm^2; divide by g = 980.665 cm/s^2 -> kgf*cm / (rad/s^2)
        origin_0 = np.array([0.0, 0.0, 0.0])
        p_shift = np.array([0.0, 0.0, PITCH_AXIS_Z])

        I_pitch_gmm2 = (
            body_inertia_about_axis(asm_meshes["asm_m2b_pitch_carrier"], pm["m2b_pitch_carrier"], origin_0, 0, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_m3_face_body"], pm["m3_face_body"], origin_0, 0, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_m3_brow_l"], pm["m3_brow_l"], np.array([-BROW_PIVOT_X, 0, BROW_PIVOT_Z]), 0, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_m3_brow_r"], pm["m3_brow_r"], np.array([BROW_PIVOT_X, 0, BROW_PIVOT_Z]), 0, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_servo_exp"], m_servo, origin_0, 0, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_horn_pitch"], m_horn, origin_0, 0, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_horn_exp"], m_horn, np.array([-BROW_PIVOT_X, 0, BROW_PIVOT_Z]), 0, origin_0)
            + m_wire * (wire_y_bias_mm ** 2 + 12.0 ** 2)
        )
        I_yaw_gmm2 = (
            body_inertia_about_axis(asm_meshes["asm_m1b_yaw_turn"], pm["m1b_yaw_turn"], origin_0, 2, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_m2a_neck_yoke"], pm["m2a_neck_yoke"], origin_0, 2, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_servo_pitch"], m_servo, origin_0, 2, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_m2b_pitch_carrier"], pm["m2b_pitch_carrier"], p_shift, 2, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_m3_face_body"], pm["m3_face_body"], p_shift, 2, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_m3_brow_l"], pm["m3_brow_l"], p_shift + np.array([-BROW_PIVOT_X, 0, BROW_PIVOT_Z]), 2, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_m3_brow_r"], pm["m3_brow_r"], p_shift + np.array([BROW_PIVOT_X, 0, BROW_PIVOT_Z]), 2, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_servo_exp"], m_servo, p_shift, 2, origin_0)
            + 2 * m_wire * (30.0 ** 2)
        )
        I_brow_gmm2 = (
            body_inertia_about_axis(asm_meshes["asm_m3_brow_l"], pm["m3_brow_l"], origin_0, 1, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_m3_brow_r"], pm["m3_brow_r"], origin_0, 1, origin_0)
            + body_inertia_about_axis(asm_meshes["asm_horn_exp"], m_horn, origin_0, 1, origin_0)
        )

        alpha = 3.0  # rad/s^2 gentle bench ramp
        conv = 1e-5 / 980.665
        t_inert = [I_yaw_gmm2 * conv * alpha, I_pitch_gmm2 * conv * alpha, I_brow_gmm2 * conv * alpha]

        r_fric_cm = [2.90, 0.60, 0.38]
        masses_kg = [m_yaw_stage / 1000.0, m_pitch_stage / 1000.0, m_brow_stage / 1000.0]
        fric_by_mu = {str(mu): [round(mu * m * r, 4) for m, r in zip(masses_kg, r_fric_cm)] for mu in [0.20, 0.35, 0.50]}
        startup = 0.08
        grav = [0.0, round(float(pitch_grav_max), 4), round(float(brow_grav_max), 4)]
        tot_mu05 = [round(float(grav[i] + t_inert[i] + fric_by_mu["0.5"][i] + startup), 4) for i in range(3)]
        return {
            "case": label,
            "servo_mass_g": m_servo,
            "horn_mass_g": m_horn,
            "wire_mass_per_stage_g": m_wire,
            "wire_y_offset_mm": wire_y_bias_mm,
            "stage_moving_masses_g": {
                "yaw_stage": round(m_yaw_stage, 2),
                "pitch_stage": round(m_pitch_stage, 2),
                "brow_stage": round(m_brow_stage, 2),
            },
            "pitch_cg_rel_axis_mm": [round(float(v), 2) for v in pitch_cg],
            "pitch_cg_radius_yz_mm": round(pitch_r_yz, 2),
            "geometry_derived_inertia_g_mm2": {
                "yaw_Izz": round(I_yaw_gmm2, 1),
                "pitch_Ixx": round(I_pitch_gmm2, 1),
                "brow_Iyy": round(I_brow_gmm2, 1),
            },
            "peak_gravity_torque_kgcm": grav,
            "inertia_torque_at_3_rad_s2_kgcm": [round(v, 5) for v in t_inert],
            "friction_sensitivity_kgcm_by_assumed_mu": fric_by_mu,
            "unmeasured_startup_reserve_kgcm": startup,
            "total_planning_budget_mu_0_5_kgcm": tot_mu05,
        }

    cases = {
        "conservative_solid_pla_12g_servo_wire_fwd": run_budget_case("100%-solid PLA + 12g servo (B07MLR1498 table) + wire at +15mm fwd", solid_masses, 12.0, 1.5, 4.0, +15.0),
        "conservative_solid_pla_12g_servo_wire_rear": run_budget_case("100%-solid PLA + 12g servo (B07MLR1498 table) + wire at -15mm rear", solid_masses, 12.0, 1.5, 4.0, -15.0),
    }
    if sliced_masses:
        cases["u1_generic_pla_sliced_12g_servo_wire_fwd"] = run_budget_case("Saved U1 Generic PLA sliced mass + 12g servo + wire at +15mm fwd", sliced_masses, 12.0, 1.5, 4.0, +15.0)
        cases["u1_generic_pla_sliced_9g_servo_nominal"] = run_budget_case("Saved U1 Generic PLA sliced mass + 9g TowerPro ref + wire at -8mm", sliced_masses, 9.0, 1.0, 3.0, -8.0)

    eng_report = {
        "date": "2026-12-11",
        "part_revision": "R2",
        "disclaimer": (
            "Geometry-derived moments of inertia (trimesh.moment_inertia + parallel-axis theorem) and "
            "assumed plain-bearing friction sensitivity (mu = 0.20..0.50). CAD CANNOT certify actual PLA "
            "friction, creep, surface seams, wire drag, or Beffkkip clone continuous operating torque. "
            "Stall-torque fractions (e.g. 25%) are planning heuristics, NOT continuous-duty ratings."
        ),
        "solid_pla_body_masses_g": solid_masses,
        "u1_generic_pla_sliced_body_masses_g": sliced_masses,
        "sensitivity_cases": cases,
        "torque_reference_context": {
            "manuals_plus_b07mlr1498_table_stall_kgcm": [1.2, 1.4],
            "manuals_plus_b07mlr1498_table_weight_g": 12.0,
            "towerpro_sg90_comparator_stall_4p8v_kgcm": 1.8,
            "towerpro_sg90_comparator_weight_g": 9.0,
            "note": "Stall torque is NOT a continuous safe operating rating. Verify freed joints by hand before powering.",
        },
    }

    sources_report = {
        "date_checked": "2026-12-11",
        "part_revision": "R2",
        "owner_steering": (
            "Final owner correction & clarifications (2026-12-11): no calipers available; use roomy pockets "
            "with separate printable wedge shims (S1 R2/S2 R2) and optional lower external hot-glue tack zones; "
            "use original supplied white SG90 horns ONLY (never manufacture replacement horns or printed splines; "
            "never place reference horn meshes on print plates). R2 uses supplied SINGLE-ARM stock horns on all 3 axes "
            "for zero-spline-twist straight-line insertion & reverse servicing."
        ),
        "sources": [
            {
                "id": "Source A",
                "role": "Candidate brand listing (third-party, internally inconsistent, NOT authoritative owner geometry)",
                "url": "https://manuals.plus/asin/B07MLR1498",
                "candidate_diagram_url": "https://m.media-amazon.com/images/I/61q%2ByZWxs7L._AC_SL1500_.jpg",
                "recorded_table_values": {
                    "item_weight_g": 12.0,
                    "stall_torque_kgcm": "1.2-1.4",
                    "dimensions_mm": [20.3, 12.7, 30.5],
                    "dimensions_in": [0.8, 0.5, 1.2],
                },
                "checked_date": "2026-12-11",
            },
            {
                "id": "Source B",
                "role": "Generic SG90 comparator (NOT proof of Beffkkip clone dimensions)",
                "url": "https://towerpro.com.tw/product/sg90-7/",
                "recorded_values": {
                    "dimensions_mm": [23.0, 12.2, 29.0],
                    "weight_g": 9.0,
                    "stall_torque_4p8v_kgcm": 1.8,
                    "separate_uninterpreted_table_mm": {"A": 30.3, "B": 22.7, "C": 27.0, "D": 12.2, "E": 32.3, "F": 17.0},
                },
                "checked_date": "2026-12-11",
            },
            {
                "id": "Source C",
                "role": "Established 16 mm DUPLO connector library",
                "local_path": "projects/3d-printed-designs/modular-accessory-mounts/source/vendor/LEGO.scad",
                "license": "MIT (Christopher Finke, derived from Thingiverse 5699)",
                "note": "Owner reported larger DUPLO connectors worked best in prior experience; numerical clutch force on Snapmaker U1 Generic PLA remains physically unverified.",
            },
        ],
        "parameter_provenance": [
            {"param": "sg90_body_l", "value_mm": 23.0, "basis": "Source B comparator (23.0 mm; B=22.7 mm); Source A 20.3 mm inconsistent"},
            {"param": "sg90_body_w", "value_mm": 12.5, "basis": "Design envelope spanning Source B (12.2 mm) & Source A (12.7 mm); +0.75/side pocket gives 14.0 mm"},
            {"param": "sg90_body_h", "value_mm": 22.8, "basis": "Design assumption (near Source B table B=22.7 mm)"},
            {"param": "sg90_ear_span", "value_mm": 32.5, "basis": "Design assumption (near Source B table E=32.3 mm; pocket allows 34.3 mm)"},
            {"param": "sg90_ear_thick", "value_mm": 2.5, "basis": "Design assumption (micro-servo flange; unverified on owner batch)"},
            {"param": "sg90_ear_z_bot", "value_mm": 16.0, "basis": "Design assumption (near Source B table F=17 mm; open roomy cradles tolerate +/-1.5 mm)"},
            {"param": "sg90_shaft_offset", "value_mm": 6.0, "basis": "Design assumption (centered on ~12 mm turret; unverified)"},
            {"param": "sg90_turret_d / h", "value_mm": [12.0, 4.2], "basis": "Design assumption (reaches 27.0 mm, near Source B C=27 mm)"},
            {"param": "sg90_spline_d / h", "value_mm": [4.9, 4.0], "basis": "Design assumption (overall 31.0 mm, near Source B A=30.3 / Source A 30.5 mm; stock horn used)"},
            {"param": "horn_sgl_l / w_root / w_tip / t", "value_mm": [17.5, 5.5, 3.8, 1.8], "basis": "Design assumption for supplied white single-arm horn (verified physically via HRN R2 gauge)"},
            {"param": "sg90_plug_w / t / l", "value_mm": [8.2, 3.0, 14.5], "basis": "Design assumption for standard 3-pin 2.54 mm JR/Dupont female housing"},
            {"param": "pocket_c_default", "value_mm": 0.75, "basis": "Design choice (+1.50 mm total) per Final Owner Correction for shims/hot-glue; fit plate tests 0.40/0.75/1.10"},
        ],
    }

    geom_report = {
        "schema": "opentoy-sg90-neck-fit-geometry-v2",
        "part_revision": "R2",
        "date": "2026-12-11",
        "functional_modules_vs_printed_pieces": {
            "functional_modules": 3,
            "structural_printed_pieces": 5,
            "separate_removable_shims": 4,
            "total_objects_on_full_plate": 9,
            "print_in_place_captive_bodies_in_F1_R2": 3,
            "reference_horns_on_print_plates": 0,
        },
        "meshes": mesh_report,
        "scoped_mate_masks": scoped_mate_report,
        "sampled_kinematic_collision_sweep": {
            "scope_note": "Sampled discrete pose grid (NOT continuous swept-volume proof).",
            "yaw_angles_deg": yaw_vals,
            "pitch_angles_deg": pitch_vals,
            "brow_angles_deg": brow_vals,
            "total_sampled_pair_checks": pair_checks,
            "overlap_threshold_mm3": OVERLAP_TOL_MM3,
            "unintended_collisions": collisions,
            "pass": len(collisions) == 0,
        },
        "dense_routes_and_servicing": routes,
        "negative_blocker_controls": neg_controls,
    }

    (VERIFY_DIR / "geometry-verification.json").write_text(json.dumps(geom_report, indent=2) + "\n")
    (VERIFY_DIR / "engineering-results.json").write_text(json.dumps(eng_report, indent=2) + "\n")
    (VERIFY_DIR / "dimensions-and-sources.json").write_text(json.dumps(sources_report, indent=2) + "\n")

    print("\n=== R2 VERIFICATION SUMMARY ===")
    print(f"  Scoped mate masks outside-zone zero: {scoped_mate_report['all_outside_masks_zero']}")
    print(f"  Sampled operating sweep: {len(collisions)} / {pair_checks} unintended collisions")
    print(f"  Yaw dense drop+twist+captive PASS: {routes['yaw_twist_lock_dense']['pass']}")
    print(f"  Pitch dense drop+rot+captive PASS: {routes['pitch_keyed_ccup_dense']['pass']}")
    print(f"  Servo+Stock-Horn straight-line insertion/servicing PASS: {routes['servo_plus_stock_horn_insertion_and_servicing']['all_pass']}")
    print(f"  Full 8.2x3.0x14.5 plug threading routes PASS: {routes['full_3pin_plug_8p2x3p0x14p5_routes']['all_pass']}")
    print(f"  Screwdriver probes w/ neighbors (mm^3): {routes['screwdriver_access_with_neighbors']}")
    print(f"  Negative blocker controls detected: {neg_controls['all_negative_controls_detected']}")
    for ck, cv in cases.items():
        print(f"  Budget [{ck}]: CG={cv['pitch_cg_rel_axis_mm']} (r={cv['pitch_cg_radius_yz_mm']} mm), mu=0.5={cv['total_planning_budget_mu_0_5_kgcm']} kg-cm")

    assert scoped_mate_report["all_outside_masks_zero"], "Outside-mask mate collision!"
    assert len(collisions) == 0, "Operating sweep collisions detected!"
    assert routes["yaw_twist_lock_dense"]["pass"], f"Yaw dense route failed: {routes['yaw_twist_lock_dense']}"
    assert routes["pitch_keyed_ccup_dense"]["pass"], f"Pitch dense route failed: {routes['pitch_keyed_ccup_dense']}"
    assert routes["servo_plus_stock_horn_insertion_and_servicing"]["all_pass"], f"Servo+horn route failed: {routes['servo_plus_stock_horn_insertion_and_servicing']}"
    assert routes["full_3pin_plug_8p2x3p0x14p5_routes"]["all_pass"], f"Plug route failed: {routes['full_3pin_plug_8p2x3p0x14p5_routes']}"
    assert neg_controls["all_negative_controls_detected"], f"Negative control failed: {neg_controls}"
    for k in ("yaw_probe_vs_B1_Y1_mm3", "pitch_probe_vs_N1_P1_F1_Brows_mm3", "exp_probe_vs_F1_Brows_P1_N1_mm3"):
        assert routes["screwdriver_access_with_neighbors"][k] < OVERLAP_TOL_MM3, f"Screwdriver blocked: {k}"


if __name__ == "__main__":
    main()
