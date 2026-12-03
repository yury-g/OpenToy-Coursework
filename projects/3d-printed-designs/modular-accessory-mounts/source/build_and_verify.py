#!/usr/bin/env python3
"""Build all ModMount v0.1 STLs via OpenSCAD and run deterministic manifold3d + FreeCAD 1.1.1 checks."""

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

MOD_DIR = Path(__file__).resolve().parent.parent
WORK_ROOT = MOD_DIR.parents[2]
SCAD_PATH = MOD_DIR / "cad" / "modmount.scad"
PARAMS_PATH = MOD_DIR / "cad" / "parameters.json"
PRINT_DIR = MOD_DIR / "print"
VERIFY_DIR = MOD_DIR / "verification"

# Canonical repo-relative reference paths (merged in PR #24 / 86cecfd)
DITHERCAM_DIR = WORK_ROOT / "projects" / "3d-printed-designs" / "ditherCam"
RETRO_REF_ROOT = WORK_ROOT / "projects" / "3d-printed-designs" / "retro-mini"

FROZEN_SHA256 = {
    "07_unibody": "710243468fe371c17e774491d1e734467db921cebe1966710e5d382b2798022d",
    "08_cover": "334da04cfbc19790767997a79c44666e2a634912a3cb0a2d77e0e552c1c5f006",
    "extracted_board_geometry": "84198efbe77b024a2c8408d331df4f22138bd5e8b818d3a6c7ebee298ed923a0",
    "layout_clearance_report": "203b127cd9f2a8ac2274325e74fb109ca920a9b9e668bf48281b3011578934e0",
}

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

NEGATIVE_PARAM_CASES = [
    ("clearance_too_small", ["-D", "c_override=0.01"]),
    ("clearance_too_large", ["-D", "c_override=0.65"]),
    ("slab_too_thin", ["-D", "slab_thick=0.80"]),
    ("invalid_pitch", ["-D", "minor_pitch=10.0"]),
    ("pinch_overtravel", ["-D", "pinch_paddle_mm=2.50"]),
    ("unknown_part", ["-D", 'part="nonexistent_widget"']),
]

CAPTIVE_DETENT_BOX = (-2.90, 2.50, 2.40, 2.90, 4.50, 4.60)


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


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
        str(SCAD_PATH),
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


def main() -> None:
    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)

    ver_proc = subprocess.run(["openscad", "--version"], capture_output=True, text=True)
    openscad_ver = (ver_proc.stderr or ver_proc.stdout).strip()

    report: dict = {
        "schema": "opentoy-modmount-geometry-verification-v0.1",
        "date": "2026-12-03",
        "units": "mm",
        "tools": {"openscad": openscad_ver},
        "source_sha256": {
            "modmount.scad": sha256_file(SCAD_PATH),
            "parameters.json": sha256_file(PARAMS_PATH),
            "LEGO.scad": sha256_file(MOD_DIR / "source" / "vendor" / "LEGO.scad"),
        },
        "baseline_unchanged_checks": {},
        "negative_assert_tests": {},
        "meshes": {},
        "mating_and_key_checks": {},
        "carrier_board_checks": {},
        "dithercam_integration_checks": {},
        "retromini_removal_and_freecad_checks": {},
    }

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

    report["baseline_unchanged_checks"] = {
        "dithercam_all_11_files_match": True,
        "retromini_frozen_inputs_match": True,
        "retromini_verified_sha256": FROZEN_SHA256,
        "dithercam_sha256": dc_actual,
    }

    # 2. Negative parameter assertion checks
    with tempfile.TemporaryDirectory() as tmpd:
        tmp_stl = Path(tmpd) / "neg.stl"
        for name, neg_args in NEGATIVE_PARAM_CASES:
            res = subprocess.run(
                ["openscad", "-o", str(tmp_stl), *neg_args, str(SCAD_PATH)],
                capture_output=True,
                text=True,
            )
            passed = res.returncode != 0 and "assertion" in (res.stderr + res.stdout).lower()
            assert passed, f"Negative test {name} did not trigger assertion: {res.stderr}"
            report["negative_assert_tests"][name] = {
                "rejected_as_expected": True,
                "returncode": res.returncode,
            }

    # 3. Export all 12 printable STLs and verify topology/bounds
    manifolds: dict[str, M.Manifold] = {}
    for part_name, filename, extra in PRINT_EXPORTS:
        out_path = PRINT_DIR / filename
        run_openscad(part_name, out_path, extra)
        tm = trimesh.load_mesh(out_path)
        shells = len(tm.split(only_watertight=False))
        extents = (tm.bounds[1] - tm.bounds[0]).tolist()
        info = {
            "file": f"print/{filename}",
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
        }
        assert info["watertight"], f"{filename} is not watertight!"
        assert info["winding_consistent"], f"{filename} winding inconsistent!"
        assert info["positive_volume"], f"{filename} non-positive volume!"
        assert shells == 1, f"{filename} has {shells} disconnected shells (floating islands)!"
        assert abs(info["bounds_min_mm"][2]) < 0.05, f"{filename} does not sit on Z=0 bed!"
        report["meshes"][part_name] = info
        manifolds[part_name] = to_manifold(tm)

    # 4. Mating clearance, LockClip rest vs pinched release, and Orientation Key rejection checks
    sub_at_datum = manifolds["coupon_substrate_3x3"].translate([0.0, 0.0, -2.20])
    for foot_key in ["coupon_foot_T1", "coupon_foot_T2", "coupon_foot_T3"]:
        foot = manifolds[foot_key]
        seated_inter = (sub_at_datum ^ foot).volume()
        assert seated_inter < 1e-3, f"{foot_key} collides with substrate at 0 deg: {seated_inter}"
        wrong_rots = {}
        for ang in [90.0, 180.0, 270.0]:
            rot_foot = foot.transform(rot_z_3x4(ang))
            inter_vol = (sub_at_datum ^ rot_foot).volume()
            assert inter_vol > 1.5, f"{foot_key} failed poka-yoke key at {ang} deg: {inter_vol}"
            wrong_rots[f"rot_{int(ang)}deg_interference_mm3"] = round(float(inter_vol), 3)
        report["mating_and_key_checks"][foot_key] = {
            "seated_0deg_intersection_mm3": round(float(seated_inter), 6),
            "poka_yoke_wrong_orientations_blocked": wrong_rots,
        }

    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        # Export pinched clip (`pinch_paddle_mm = 1.40` -> retracts hook 0.60 mm to |X| = 11.90 mm),
        # near-stop clip (`1.78 mm` just before the 1.84 mm hard stop), and over-stop control (`2.00 mm`)
        run_openscad("modmount_clip", tmp / "clip_pinched.stl", ["-D", "pinch_paddle_mm=1.40"])
        run_openscad("modmount_clip", tmp / "clip_nearstop.stl", ["-D", "pinch_paddle_mm=1.78"])
        run_openscad("modmount_clip", tmp / "clip_overstop.stl", ["-D", "pinch_paddle_mm=2.00"])
        clip_rest = manifolds["modmount_clip"].translate([0.0, 0.0, 2.45])
        clip_pinched = to_manifold(trimesh.load_mesh(tmp / "clip_pinched.stl")).translate(
            [0.0, 0.0, 2.45]
        )
        clip_nearstop = to_manifold(trimesh.load_mesh(tmp / "clip_nearstop.stl")).translate(
            [0.0, 0.0, 2.45]
        )
        clip_overstop = to_manifold(trimesh.load_mesh(tmp / "clip_overstop.stl")).translate(
            [0.0, 0.0, 2.45]
        )
        # Prove the |X|=7.40 mm hard over-travel stop physically engages between 1.78 and 2.00 mm!
        overstop_wall_contact = (clip_overstop ^ manifolds["coupon_foot_T2"]).volume()
        assert overstop_wall_contact > 0.50, f"Over-travel stop failed to engage at 2.00 mm: {overstop_wall_contact}"

        # Verify bounded captive detent and ZERO unintended carrier collision across rest, release, and near-stop
        detent_checks = {
            "rest_vs_T2": check_clip_vs_carrier_detent_only(
                clip_rest, manifolds["coupon_foot_T2"], "rest_vs_T2"
            ),
            "pinched_1p40mm_vs_T2": check_clip_vs_carrier_detent_only(
                clip_pinched, manifolds["coupon_foot_T2"], "pinched_1p40mm_vs_T2"
            ),
            "near_stop_1p78mm_vs_T2": check_clip_vs_carrier_detent_only(
                clip_nearstop, manifolds["coupon_foot_T2"], "near_stop_1p78mm_vs_T2"
            ),
            "over_stop_2p00mm_engages_wall_mm3": round(float(overstop_wall_contact), 4),
        }
        for cname in [
            "carrier_imu_4503",
            "carrier_haptic_rob17590",
            "carrier_pressure_blank_open",
        ]:
            detent_checks[f"pinched_vs_{cname}"] = check_clip_vs_carrier_detent_only(
                clip_pinched, manifolds[cname], f"pinched_vs_{cname}"
            )

        clip_vs_sub_rest = (clip_rest ^ sub_at_datum).volume()
        assert clip_vs_sub_rest < 1e-4, f"Clip not unloaded at rest vs substrate: {clip_vs_sub_rest}"

        # Unpinched pullout engages 45-deg V-detent roof (>0.40 mm3 at dz=+0.80 mm),
        # whereas pinched clip (1.40 mm paddle squeeze -> 0.60 mm hook retraction) has 0.0 mm3 across ALL dz=0..16 mm!
        unpinched_pullout_inter = (clip_rest.translate([0.0, 0.0, 0.80]) ^ sub_at_datum).volume()
        assert unpinched_pullout_inter > 0.40, (
            f"Unpinched clip failed V-detent engagement check: {unpinched_pullout_inter}"
        )
        max_pinched_lift_vs_sub = max(
            (clip_pinched.translate([0.0, 0.0, float(dz)]) ^ sub_at_datum).volume()
            for dz in np.linspace(0.0, 16.0, 33)
        )
        assert max_pinched_lift_vs_sub < 1e-4, (
            f"Pinched clip (1.40 mm) did not clear substrate rails during lift: {max_pinched_lift_vs_sub}"
        )

        report["mating_and_key_checks"]["lock_clip"] = {
            "mechanism": "45-deg V-detent twin cantilever (nominally unloaded at upright rest; pinch-released)",
            "clip_vs_substrate_at_rest_mm3": round(float(clip_vs_sub_rest), 6),
            "unpinched_lift_dz0p80_detent_interference_mm3": round(float(unpinched_pullout_inter), 4),
            "pinched_1p40mm_lift_0_to_16mm_max_vs_substrate_mm3": round(
                float(max_pinched_lift_vs_sub), 6
            ),
            "carrier_slot_detent_and_clearance_checks": detent_checks,
            "duplo_comparator_mated_height_mm": 12.20,
            "modmount_v01_mated_slab_plus_deck_mm": 8.40,
            "modmount_v01_integrated_deck_above_floor_mm": 6.20,
        }

        # 5. Candidate Carrier vs Board + Solder/PTH + Qwiic Plug checks
        run_openscad("ref_pcb_imu_4503", tmp / "ref_imu.stl")
        run_openscad("ref_pcb_haptic_rob17590", tmp / "ref_hap.stl")
        ref_imu = to_manifold(trimesh.load_mesh(tmp / "ref_imu.stl"))
        ref_hap = to_manifold(trimesh.load_mesh(tmp / "ref_hap.stl"))

        imu_inter = (manifolds["carrier_imu_4503"] ^ ref_imu).volume()
        hap_inter = (manifolds["carrier_haptic_rob17590"] ^ ref_hap).volume()
        assert imu_inter < 1e-4, f"IMU carrier intersects #4503 board/PTH/plugs: {imu_inter}"
        assert hap_inter < 1e-4, f"Haptic carrier intersects ROB-17590/LRA/plugs: {hap_inter}"

        for cname in [
            "carrier_imu_4503",
            "carrier_haptic_rob17590",
            "carrier_pressure_blank_open",
        ]:
            c_sub_inter = (manifolds[cname] ^ sub_at_datum).volume()
            assert c_sub_inter < 1e-3, f"{cname} intersects substrate at rest: {c_sub_inter}"

        report["carrier_board_checks"] = {
            "carrier_imu_4503_vs_board_pth_plugs_mm3": round(float(imu_inter), 6),
            "carrier_haptic_rob17590_vs_board_lra_slot_plugs_mm3": round(float(hap_inter), 6),
            "all_carriers_seat_on_substrate_0_mm3": True,
        }

        # 6. ditherCam section, 181-pose hinge sweep, optical/OLED cone & pinched insertion/removal checks
        run_openscad(
            "section_dithercam_rear_sole",
            tmp / "dc_sec_print.stl",
            ["-D", 'pose="dithercam_print"'],
        )
        run_openscad("ref_pcb_imu_4503", tmp / "ref_imu_dc.stl", ["-D", "include_fwd_plug=false"])
        run_openscad(
            "ref_pcb_haptic_rob17590", tmp / "ref_hap_dc.stl", ["-D", "include_fwd_plug=false"]
        )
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
        assert bay_vs_body < 0.01, f"ditherCam bay features collide with body ribs/arms: {bay_vs_body}"
        assert sec_vs_rlcd == 0.0, f"ditherCam section collides with RLCD/18650: {sec_vs_rlcd}"

        imu_pinched_dc = manifolds["carrier_imu_4503"] + ref_imu_dc + clip_pinched
        hap_pinched_dc = manifolds["carrier_haptic_rob17590"] + ref_hap_dc + clip_pinched
        imu_rest_dual = manifolds["carrier_imu_4503"] + ref_imu + clip_rest

        fwd_plug_vs_18650_mm3 = (
            imu_rest_dual.transform(bay_to_dithercam_print_3x4(dz_bay=0.0)) ^ dc_rlcd
        ).volume()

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
        assert max_ins_body < 1e-3, f"ditherCam carrier route hits body.stl: {max_ins_body}"
        assert max_ins_rlcd < 1e-3, f"ditherCam carrier route hits hw_rlcd.stl: {max_ins_rlcd}"
        assert max_ins_own_sec < 1e-3, (
            f"ditherCam pinched carrier route hits own section rails: {max_ins_own_sec}"
        )

        hap_seated_dc = (manifolds["carrier_haptic_rob17590"] + ref_hap_dc + clip_rest).transform(
            bay_to_dithercam_print_3x4(dz_bay=0.0)
        )
        seated_full_dc = dc_sec + hap_seated_dc
        axis_z = 22.0
        max_pod_sweep = 0.0
        for ang in range(0, 181):
            r = math.radians(ang - 90.0)
            c, s = math.cos(r), math.sin(r)
            ptx = np.array(
                [[1.0, 0.0, 0.0, 0.0], [0.0, c, -s, s * axis_z], [0.0, s, c, axis_z * (1.0 - c)]]
            )
            for m_mov in (dc_pod, dc_xpod, dc_oled, dc_cone):
                max_pod_sweep = max(max_pod_sweep, (seated_full_dc ^ m_mov.transform(ptx)).volume())
        assert max_pod_sweep < 1e-3, f"ditherCam pod sweep hits mount: {max_pod_sweep}"

        report["dithercam_integration_checks"] = {
            "path_sampling_method": "36 rigid poses at 1.0 mm steps (dz_use = 0..35 mm) with pinched_clip (1.40 mm paddle squeeze) + 181-pose pod flip sweep (0..180 deg)",
            "bay_features_vs_body_ribs_arms_mm3": round(float(bay_vs_body), 5),
            "section_vs_hw_rlcd_18650_mm3": round(float(sec_vs_rlcd), 5),
            "pinched_route_0_to_35mm_vs_body_mm3": round(float(max_ins_body), 5),
            "pinched_route_0_to_35mm_vs_hw_rlcd_mm3": round(float(max_ins_rlcd), 5),
            "pinched_route_1_to_35mm_vs_own_section_mm3": round(float(max_ins_own_sec), 5),
            "pod_hinge_181_poses_vs_seated_mount_mm3": round(float(max_pod_sweep), 5),
            "fwd_minusY_plug_vs_18650_keepout_warning_mm3": round(float(fwd_plug_vs_18650_mm3), 3),
            "dithercam_cable_port_rule": "Use rear +Y_bay Qwiic port (CONN3 on #4503 / J1 on ROB-17590) when RLCD 18650 cell is installed; straight -Y_bay forward plug encroaches 18650 envelope.",
        }

        # 7. Retro Mini FreeCAD 1.1.1 OCCT STEP + Pinched Two-Leg Removal Route + Negative Controls
        fc_bin = find_freecadcmd()
        run_openscad(
            "section_retromini_staggered", tmp / "rm_sec_case.stl", ["-D", 'pose="case"']
        )
        rm_sec_m = to_manifold(trimesh.load_mesh(tmp / "rm_sec_case.stl"))

        fc_out = tmp / "fc_report.json"
        s07_tess_stl = tmp / "s07_tess.stl"
        fc_script = tmp / "run_fc.py"
        # Build exact conservative swept B-rep solids enclosing ALL 3 two-leg extraction routes
        # (Leg 1: dz = 0..16 mm vertical lift to Z_datum = 22.40 mm; Leg 2: Y -> 150 mm rearward exit)
        fc_script.write_text(
            f"""
import FreeCAD, Part, MeshPart, json
s07 = Part.read({str(s07_path)!r})
s08 = Part.read({str(s08_path)!r})
MeshPart.meshFromShape(Shape=s07, LinearDeflection=0.05, AngularDeflection=0.2).write({str(s07_tess_stl)!r})

tray_brep = Part.makeBox(89.0, 60.0, 2.2, FreeCAD.Vector(-44.5, 68.0, 4.22))
# Slot L (-24, 112): extents X[-38.4, -9.6], Y[92.0, 132.0], Z_seated_top=19.80 -> lifted dz=16 -> Z_top=35.80, then Y->150
legL_vert = Part.makeBox(28.8, 40.0, 29.4, FreeCAD.Vector(-38.4, 92.0, 6.40))
legL_rear = Part.makeBox(28.8, 78.0, 13.4, FreeCAD.Vector(-38.4, 92.0, 22.40))
# Slot R (+24, 112): extents X[+8.3, +39.7], Y[94.5, 129.5], Z_seated_top=20.90 -> lifted dz=16 -> Z_top=36.90, then Y->150
legR_vert = Part.makeBox(31.4, 35.0, 30.5, FreeCAD.Vector(8.3, 94.5, 6.40))
legR_rear = Part.makeBox(31.4, 73.0, 14.5, FreeCAD.Vector(8.3, 94.5, 22.40))
# Slot C (0, 80): extents X[-14.4, +14.4], Y[68.2, 91.8], Z_seated_top=14.20 -> lifted dz=16 -> Z_top=30.20 (<32.01 crossbar!), then Y->150 at Z=22.40..30.20
legC_vert = Part.makeBox(28.8, 23.6, 23.8, FreeCAD.Vector(-14.4, 68.2, 6.40))
legC_rear = Part.makeBox(28.8, 93.6, 7.8, FreeCAD.Vector(-14.4, 68.2, 22.40))

full_route_brep = tray_brep.fuse([legL_vert, legL_rear, legR_vert, legR_rear, legC_vert, legC_rear])
inter_07 = s07.common(full_route_brep)

# Deliberate-penetration negative control in OCCT B-rep (must detect > 50 mm3 overlap!)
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
        assert fc_data["s07_is_valid"] and fc_data["full_route_brep_is_valid"], f"Invalid B-rep: {fc_data}"
        assert fc_data["occt_full_route_brep_vs_07_unibody_mm3"] == 0.0, f"OCCT route hits 07: {fc_data}"
        assert fc_data["occt_deliberate_penetration_negative_control_mm3"] > 200.0, (
            f"OCCT negative control failed: {fc_data}"
        )
        for k, v in fc_data["occt_full_route_vs_overhead_keepouts_mm3"].items():
            assert v == 0.0, f"OCCT route hits keepout {k}: {v}"
        report["tools"]["freecad"] = fc_data["freecad_version"]

        # Exact manifold3d sampled (1.0 mm increments) pinched-release two-leg removal check
        # against tessellated 07_unibody, own insert section, all 5 keepouts, and seated neighbors!
        m07_mani = to_manifold(trimesh.load_mesh(s07_tess_stl))
        keepout_manifolds = {}
        for kname, box in retro_report["mount_system_handoff_datum"][
            "overhead_keepout_ceilings_case_mm"
        ].items():
            lo, hi = box["min"], box["max"]
            keepout_manifolds[kname] = M.Manifold.cube([hi[i] - lo[i] for i in range(3)]).translate(lo)

        seated_assemblies = {
            "imu": (manifolds["carrier_imu_4503"] + ref_imu + clip_rest).translate(
                [-24.0, 112.0, 6.40]
            ),
            "haptic": (manifolds["carrier_haptic_rob17590"] + ref_hap + clip_rest).translate(
                [24.0, 112.0, 6.40]
            ),
            "blank": (manifolds["carrier_pressure_blank_open"] + clip_rest).translate(
                [0.0, 80.0, 6.40]
            ),
        }
        pinched_moving = {
            "imu": manifolds["carrier_imu_4503"] + ref_imu + clip_pinched,
            "haptic": manifolds["carrier_haptic_rob17590"] + ref_hap + clip_pinched,
            "blank": manifolds["carrier_pressure_blank_open"] + clip_pinched,
        }
        slot_centers = {"imu": (-24.0, 112.0), "haptic": (24.0, 112.0), "blank": (0.0, 80.0)}

        # Pairwise seated neighbor clearance check (including dual Qwiic plugs!)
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

        # Section slab vs 07_unibody (shifted +0.02 mm above coplanar Z=4.20 floor)
        sec_vs_07 = (m07_mani ^ rm_sec_m.translate([0.0, 0.0, 0.02])).volume()
        assert sec_vs_07 < 1e-4, f"Retro Mini section slab hits 07_unibody: {sec_vs_07}"

        # Regression / deliberate-penetration negative control in manifold3d:
        # Lifting Slot C blank by dz=18.0 mm MUST detect the ~0.254 mm3 crossbar collision!
        crossbar_neg_ctrl = (
            m07_mani ^ pinched_moving["blank"].translate([0.0, 80.0, 6.40 + 18.0])
        ).volume()
        assert crossbar_neg_ctrl > 0.20, (
            f"Manifold3d crossbar negative control failed to detect dz=18 hit: {crossbar_neg_ctrl}"
        )

        # Conservative OCCT leg boxes above must enclose the actual moving meshes,
        # including the positive-Y half of each carrier beyond final center Y=150.
        route_bounds = {
            "imu": ((-38.4, 92.0, 6.4, -9.6, 132.0, 35.8),
                    (-38.4, 92.0, 22.4, -9.6, 170.0, 35.8)),
            "haptic": ((8.3, 94.5, 6.4, 39.7, 129.5, 36.9),
                       (8.3, 94.5, 22.4, 39.7, 167.5, 36.9)),
            "blank": ((-14.4, 68.2, 6.4, 14.4, 91.8, 30.2),
                      (-14.4, 68.2, 22.4, 14.4, 161.8, 30.2)),
        }

        sampled_routes = {}
        for sname, mov in pinched_moving.items():
            cx, cy = slot_centers[sname]
            # Leg 1: dz = 0..16 mm at 1.0 mm steps; Leg 2: Y = cy+1..150 mm at dz = 16 mm (Z = 22.40 mm)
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
                    # At idx==0 (pz=6.40), bottom face is coplanar with insert_section Z=6.40 (tolerance <1e-3)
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
            "section_slab_vs_07_unibody_mm3": round(float(sec_vs_07), 6),
            "pairwise_seated_neighbors_mm3": pairwise_seated,
            "manifold3d_deliberate_crossbar_dz18_negative_control_mm3": round(
                float(crossbar_neg_ctrl), 5
            ),
            "pinched_two_leg_sampled_routes": sampled_routes,
            "freecad_occt_continuous_swept_box_checks": fc_data,
        }

    out_json = VERIFY_DIR / "geometry-verification.json"
    out_json.write_text(json.dumps(report, indent=2) + "\n")
    print(f"ALL GEOMETRY, PINCHED-RELEASE ROUTE & FREECAD CHECKS PASSED -> {out_json.relative_to(WORK_ROOT)}")


if __name__ == "__main__":
    main()
