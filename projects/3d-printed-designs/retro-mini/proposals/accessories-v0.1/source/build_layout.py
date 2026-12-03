#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Headless FreeCAD reference/candidate layout & clearance builder for Retro Mini internal I2C accessories (v0.1).

CAD-ONLY / UNPRINTED REFERENCE LAYOUT (INTEGRATION GATED):
- Imports unmodified frozen reference STEP files (`07` unibody + `08` historical front cover) and verifies SHA-256s.
- Checks static clearances against canonical manufacturer CAD (`Waveshare RLCD-4.2 V2` unpacked in a
  temporary directory outside Git, including right-edge microSD/TF socket `idx 255`, USB-C `idx 481/502`,
  top buttons `idx 15/480/842`, `18650` holder `idx 843`, and `GPIO` header `idx 850`, plus `Adafruit #5743`
  and `SparkFun COM-15168` with verified `Rz(+90 deg)` tray placement `(56 - y, 20 + x)`).
- Places reference/candidate Zone R accessory envelopes (`Left IMU #4503`, `Center Unknown Pressure Placeholder`,
  `Right Haptic ROB-17590 with owner-confirmed factory-attached G1040003D LRA`).
- Separates support bases/shoulders from through-hole pins to validate `0.0 mm^3` sled-to-own-board interference
  (pins clear cut PCB mounting holes; shoulders clear PTH solder pads and underside jumpers).
- Exports exact unchanged-`07` rear-floor datum and keepouts for the separate reusable pop-in mount-system design task. Fixed-post sleds here are non-production reference geometry only.
- Exports ONLY an editable multi-body `.step` assembly (`outputs/retro-mini-accessories-v0.1-layout.step`)
  and `outputs/layout-clearance-report.json` inside the repository. Never writes speculative production
  `.stl`, `.3mf`, or `.gcode` files into the repository (`--stl-render-dir` writes temporary render
  meshes strictly outside the repo when invoked by `render_layout.py`).

Run from the repository root:
  python3 projects/3d-printed-designs/retro-mini/proposals/accessories-v0.1/source/build_layout.py
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

PROP_DIR = Path(__file__).resolve().parents[1]
REPO_ROOT = PROP_DIR.parents[4]
REF_CAD_DIR = PROP_DIR.parents[1] / "reference" / "cad"
OUT_DIR = PROP_DIR / "outputs"

EXPECTED_HASHES = {
    "07_unibody": (
        REF_CAD_DIR / "Retro-Mini-Original-Unibody-Rounded.step",
        "710243468fe371c17e774491d1e734467db921cebe1966710e5d382b2798022d",
    ),
    "08_cover": (
        REF_CAD_DIR / "Retro-Mini-Rounded-Front-Cover.step",
        "334da04cfbc19790767997a79c44666e2a634912a3cb0a2d77e0e552c1c5f006",
    ),
    "rlcd_v2_zip": (
        REPO_ROOT / "hardware/waveshare-rlcd/source/ESP32-S3-RLCD-4.2-V2.zip",
        "ab85e39730fd467f23ade45df6c56eae9fdfca92faab0e0bbd3249d9280a4ccc",
    ),
    "gamepad_5743_step": (
        REPO_ROOT / "hardware/qwiic-oled/source/5743-mini-gamepad-qt.step",
        "c84550993d7740e57f057b335a8558e85cfa81d69e756fd3b18b01c47fdc7142",
    ),
}


def find_freecadcmd() -> str | None:
    for candidate in (
        os.environ.get("FREECADCMD"),
        shutil.which("freecadcmd"),
        shutil.which("FreeCADCmd"),
        "/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd",
    ):
        if candidate and Path(candidate).is_file():
            return candidate
    return None


def verify_sha256(path: Path, expected: str) -> str:
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if digest != expected:
        raise RuntimeError(f"SHA-256 mismatch for {path}: expected {expected}, got {digest}")
    return digest


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    if argv is None:
        env_args = os.environ.get("OPENTOY_RETRO_MINI_LAYOUT_ARGS")
        argv = json.loads(env_args) if env_args else sys.argv[1:]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--stl-render-dir",
        type=Path,
        default=None,
        help="Optional external temp directory outside repo to write per-layer render STLs for Blender",
    )
    return parser.parse_args(argv)


def run_in_freecad(stl_render_dir: Path | None) -> dict:
    import FreeCAD as App  # type: ignore
    import Import  # type: ignore
    import MeshPart  # type: ignore
    import Part  # type: ignore

    V = App.Vector

    if stl_render_dir is not None:
        resolved_tmp = stl_render_dir.resolve()
        if REPO_ROOT.resolve() in resolved_tmp.parents or resolved_tmp == REPO_ROOT.resolve():
            raise ValueError(f"--stl-render-dir must be outside the git repository: {resolved_tmp}")
        resolved_tmp.mkdir(parents=True, exist_ok=True)

    verified_hashes = {k: verify_sha256(p, h) for k, (p, h) in EXPECTED_HASHES.items()}
    extracted_json = OUT_DIR / "extracted-board-geometry.json"
    if not extracted_json.is_file():
        raise FileNotFoundError(
            f"Run extract_board_geometry.py first; missing {extracted_json}"
        )
    boards_data = {
        b["id"]: b
        for b in json.loads(extracted_json.read_text(encoding="utf-8"))["boards"]
    }

    def bb_dict(bb) -> dict:
        return {
            "min": [round(bb.XMin, 3), round(bb.YMin, 3), round(bb.ZMin, 3)],
            "max": [round(bb.XMax, 3), round(bb.YMax, 3), round(bb.ZMax, 3)],
            "extent": [round(bb.XLength, 3), round(bb.YLength, 3), round(bb.ZLength, 3)],
        }

    def pose_tilt(shape, origin, angle_deg: float):
        s = shape.copy()
        s.rotate(V(0, 0, 0), V(1, 0, 0), angle_deg)
        s.translate(origin)
        return s

    def rounded_rect_plate(w: float, h: float, r: float, thick: float):
        b = Part.makeBox(w, h, thick, V(0, 0, 0))
        if r > 0:
            v_edges = [e for e in b.Edges if abs(e.BoundBox.ZLength - thick) < 1e-4]
            b = b.makeFillet(r, v_edges)
        return b

    def make_octagonal_placeholder(cx: float, cy: float, z0: float, w: float, d: float, h: float, ch: float):
        pts = [
            V(cx - w / 2 + ch, cy - d / 2, z0),
            V(cx + w / 2 - ch, cy - d / 2, z0),
            V(cx + w / 2, cy - d / 2 + ch, z0),
            V(cx + w / 2, cy + d / 2 - ch, z0),
            V(cx + w / 2 - ch, cy + d / 2, z0),
            V(cx - w / 2 + ch, cy + d / 2, z0),
            V(cx - w / 2, cy + d / 2 - ch, z0),
            V(cx - w / 2, cy - d / 2 + ch, z0),
        ]
        pts.append(pts[0])
        wire = Part.makePolygon(pts)
        base = Part.Face(wire).extrude(V(0, 0, h * 0.65))
        top_step = Part.makeBox(w * 0.56, d * 0.56, h * 0.35, V(cx - w * 0.28, cy - d * 0.28, z0 + h * 0.65))
        return base.fuse(top_step).removeSplitter()

    # 1. Load frozen reference case solids
    s07 = Part.read(str(EXPECTED_HASHES["07_unibody"][0]))
    s08 = Part.read(str(EXPECTED_HASHES["08_cover"][0]))

    deck_origin = V(0.0, 3.0, 28.0)
    screen_origin = deck_origin + V(
        0.0, 60.0 * math.cos(math.radians(12.0)), 60.0 * math.sin(math.radians(12.0))
    )

    # 2. Load known reference occupancy hardware
    gp_raw = Part.read(str(EXPECTED_HASHES["gamepad_5743_step"][0]))
    gp_local = gp_raw.copy()
    gp_local.translate(V(-57.0, 20.0, -7.1))
    gp_posed = pose_tilt(gp_local, deck_origin, 12.0)

    # Construct COM-15168 Qwiic Joystick reference occupancy from extracted EAGLE outline + holes
    # Original case mapping (56 - y, 20 + x) requires Rz(+90 deg) followed by translate(56, 20, -15.6).
    joy_info = boards_data["existing_deck_right_sparkfun_15168"]
    joy_pcb = Part.makeBox(25.4, 50.8, 1.6, V(0, 0, 0))
    for mh in joy_info["intended_mounting_holes"]:
        joy_pcb = joy_pcb.cut(Part.makeCylinder(mh["drill_mm"] / 2.0, 4.0, V(mh["x_mm"], mh["y_mm"], -1.0)))
    joy_housing = Part.makeBox(20.0, 20.0, 11.0, V(2.7, 2.7, 1.6))
    joy_stalk = Part.makeCylinder(11.5, 8.5, V(12.7, 12.7, 12.6))
    joy_assy = joy_pcb.fuse(joy_housing).fuse(joy_stalk)
    joy_assy.rotate(V(0, 0, 0), V(0, 0, 1), 90.0)
    joy_assy.translate(V(56.0, 20.0, -15.6))
    # Verify exact right-tray seating bounds in deck-local coords: (0, 50.8) -> (5.2, 20.0), (25.4, 0) -> (56.0, 45.4)
    assert abs(joy_assy.BoundBox.XMin - 5.2) < 1e-4 and abs(joy_assy.BoundBox.XMax - 56.0) < 1e-4, joy_assy.BoundBox
    assert abs(joy_assy.BoundBox.YMin - 20.0) < 1e-4 and abs(joy_assy.BoundBox.YMax - 45.4) < 1e-4, joy_assy.BoundBox
    joy_posed = pose_tilt(joy_assy, deck_origin, 12.0)
    joy_overlap_s07 = round(joy_posed.common(s07).Volume, 6)
    joy_overlap_s08 = round(joy_posed.common(s08).Volume, 6)
    if joy_overlap_s07 > 1e-4 or joy_overlap_s08 > 1e-4:
        raise RuntimeError(f"Joystick tray intersection failure: vs_07={joy_overlap_s07}, vs_08={joy_overlap_s08}")

    # Unpack Waveshare RLCD-4.2 V2 STEP into temp dir outside repo to verify exact solid clearances
    with tempfile.TemporaryDirectory(prefix="opentoy-rlcd-v2-") as tmp_rlcd:
        with zipfile.ZipFile(EXPECTED_HASHES["rlcd_v2_zip"][0], "r") as zf:
            zf.extract("ESP32-S3-RLCD-4.2-20261010.stp", tmp_rlcd)
        rlcd_stp = Part.read(str(Path(tmp_rlcd) / "ESP32-S3-RLCD-4.2-20261010.stp"))

    m_rlcd = App.Matrix()
    m_rlcd.A11, m_rlcd.A12, m_rlcd.A13, m_rlcd.A14 = 0, 0, 1, -1.6
    m_rlcd.A21, m_rlcd.A22, m_rlcd.A23, m_rlcd.A24 = 1, 0, 0, 45.5
    m_rlcd.A31, m_rlcd.A32, m_rlcd.A33, m_rlcd.A34 = 0, 1, 0, -4.25

    # Selected major & edge-connector RLCD solids (19 solids, excluding removable desktop legs 854, 855):
    # 0=LCD glass, 1-4=corner mounts, 5=PCB, 15/480/842=top buttons, 213/214=ESP32-S3 WROOM-1,
    # 255=right-edge microSD/TF socket, 481/502=right-edge USB-C, 843=18650 holder,
    # 850=2.54mm GPIO/I2C header, 851=front acrylic, 852=speaker, 853=rear acrylic
    rlcd_checked_indices = (0, 1, 2, 3, 4, 5, 15, 213, 214, 255, 480, 481, 502, 842, 843, 850, 851, 852, 853)
    rlcd_checked_posed = [
        pose_tilt(rlcd_stp.Solids[i].transformGeometry(m_rlcd), screen_origin, 60.0)
        for i in rlcd_checked_indices
    ]
    rlcd_18650_holder_posed = pose_tilt(rlcd_stp.Solids[843].transformGeometry(m_rlcd), screen_origin, 60.0)
    rlcd_gpio_header_posed = pose_tilt(rlcd_stp.Solids[850].transformGeometry(m_rlcd), screen_origin, 60.0)
    rlcd_wroom_posed = pose_tilt(rlcd_stp.Solids[213].transformGeometry(m_rlcd), screen_origin, 60.0)
    rlcd_usbc_posed = pose_tilt(rlcd_stp.Solids[502].transformGeometry(m_rlcd), screen_origin, 60.0)
    rlcd_microsd_socket_scr = rlcd_stp.Solids[255].transformGeometry(m_rlcd)
    rlcd_microsd_socket_posed = pose_tilt(rlcd_microsd_socket_scr, screen_origin, 60.0)

    # Compact clean RLCD reference occupancy envelope for exported layout STEP & Blender scene
    # (avoids redistributing 24.6 MB vendor STEP while matching exact V2 outer bounds + microSD/USB-C sockets)
    rlcd_env_local = (
        Part.makeBox(92.5, 69.1, 3.6, V(-46.25, 10.95, -7.85))  # LCD + PCB stack
        .fuse(Part.makeBox(92.5, 70.1, 2.75, V(-46.25, 9.95, -17.60)))  # Rear acrylic plate
        .fuse(Part.makeBox(40.0, 30.0, 3.50, V(-20.0, 41.50, -14.85)))  # Speaker box
        .fuse(Part.makeBox(25.5, 18.0, 3.10, V(-45.75, 49.00, -10.95)))  # ESP32-S3 WROOM-1 zone
        .fuse(Part.makeBox(15.0, 16.1, 2.45, V(30.21, 56.60, -9.70)))  # Right-edge microSD/TF socket (idx 255)
        .fuse(Part.makeBox(7.53, 9.58, 4.16, V(38.74, 40.70, -11.10)))  # Right-edge USB-C socket (idx 502)
    )
    rlcd_env_posed = pose_tilt(rlcd_env_local, screen_origin, 60.0)

    # 18650 holder + cylindrical Ø18.6 x 65.2 mm cell keep-out envelope in screen-local -> case coords
    holder_env_local = Part.makeBox(87.0, 21.1, 15.2, V(-43.5, 15.55, -23.05))
    cell_cyl = Part.makeCylinder(9.3, 65.2, V(-32.6, 26.1, -16.0), V(1, 0, 0))
    rlcd_battery_keepout_posed = pose_tilt(holder_env_local.fuse(cell_cyl), screen_origin, 60.0)

    # GPIO / I2C jumper plug, right-side USB-C plug, and right-side microSD card travel + finger-pinch keepouts
    gpio_keepout_posed = pose_tilt(
        Part.makeBox(21.0, 6.6, 22.0, V(-10.6, 41.5, -29.95)), screen_origin, 60.0
    )
    usbc_keepout_posed = pose_tilt(
        Part.makeBox(24.0, 14.0, 8.0, V(38.7, 38.5, -12.5)), screen_origin, 60.0
    )
    # microSD socket (idx 255) is at X_scr=[30.21, 45.22], Y_scr=[56.60, 72.70], Z_scr=[-9.70, -7.25];
    # card inserts/ejects along +X_scr out past X=+45.22 mm (above 07's Z_scr=-12.68 mm rail).
    microsd_keepout_posed = pose_tilt(
        Part.makeBox(37.8, 19.0, 6.2, V(30.2, 55.0, -12.0)), screen_origin, 60.0
    )
    assert round(microsd_keepout_posed.common(s07).Volume, 5) == 0.0, "microSD service corridor intersects 07"

    # 3. Build Reference/Candidate Zone R Envelopes (NON-PRODUCTION — REUSABLE MOUNT SYSTEM OWNED BY SEPARATE CHAT)
    # Floor top is Z = 4.20 mm; use Z = 4.25 mm datum so static boolean overlap with s07 is 0.0000 mm^3.
    z_sled = 4.25
    sled_h = 2.75  # top of sled base = 7.00 mm
    z_pcb = 9.50   # 2.50 mm standoff height above sled base for underside PTH solder / electrical isolation

    # 3a. Left Reference Sled: IMU Island (X in [-44.50, -16.50], Y in [96.00, 127.50])
    sled_left_support = Part.makeBox(28.0, 31.5, sled_h, V(-44.50, 96.00, z_sled))
    clip_left = (
        Part.makeBox(2.25, 8.0, 6.5, V(-44.75, 125.00, 7.00))
        .fuse(Part.makeBox(14.75, 1.75, 6.5, V(-57.25, 131.25, 7.00)))
        .fuse(Part.makeBox(2.00, 7.0, 6.5, V(-57.25, 126.00, 7.00)))
    )
    sled_left_support = sled_left_support.fuse(clip_left)
    imu_info = boards_data["candidate_imu_adafruit_4503"]
    imu_holes_case = []
    sled_left_pins = None
    for mh in imu_info["intended_mounting_holes"]:
        hx = round(-20.22 - mh["y_mm"], 4)
        hy = round(99.00 + mh["x_mm"], 4)
        imu_holes_case.append({"element": mh["element"], "x_mm": hx, "y_mm": hy, "drill_mm": mh["drill_mm"]})
        # Standoff shoulder Ø4.80 mm stopping at z_pcb = 9.50 mm
        sled_left_support = sled_left_support.fuse(Part.makeCylinder(2.40, z_pcb - 7.00, V(hx, hy, 7.00)))
        # Separate Ø2.20 mm through-pin passing through Ø2.50 mm cut mounting hole
        pin_cyl = Part.makeCylinder(1.10, 3.60, V(hx, hy, z_pcb))
        sled_left_pins = pin_cyl if sled_left_pins is None else sled_left_pins.fuse(pin_cyl)
    # Opposite bare-edge insulating support rail (by in [0, 1.1] -> X in [-21.32, -20.22], clearing JP1 PTH pads at X=-21.49)
    sled_left_support = sled_left_support.fuse(Part.makeBox(1.10, 18.40, z_pcb - 7.00, V(-21.32, 102.50, 7.00)))
    # Outer lateral keeper lip (0.07 mm clear of PCB X=-20.22 edge)
    sled_left_support = sled_left_support.fuse(Part.makeBox(1.20, 12.00, 4.10, V(-20.15, 105.70, 7.00)))
    sled_left_support = sled_left_support.removeSplitter()
    assert sled_left_pins is not None
    sled_left = sled_left_support.fuse(sled_left_pins).removeSplitter()

    # Candidate #4503 PCB + simplified IC/JST-SH envelopes + explicit underside PTH/jumper keepouts
    imu_pcb = rounded_rect_plate(25.40, 17.78, 2.54, 1.60)
    for mh in imu_info["intended_mounting_holes"]:
        imu_pcb = imu_pcb.cut(Part.makeCylinder(mh["drill_mm"] / 2.0, 4.0, V(mh["x_mm"], mh["y_mm"], -1.0)))
    imu_ic = Part.makeBox(3.0, 2.5, 0.86, V(12.70 - 1.5, 8.89 - 1.25, 1.60))
    imu_jst_l = Part.makeBox(4.3, 6.0, 2.95, V(0.35, 8.89 - 3.0, 1.60))
    imu_jst_r = Part.makeBox(4.3, 6.0, 2.95, V(25.40 - 4.65, 8.89 - 3.0, 1.60))
    imu_board_local = imu_pcb.fuse(imu_ic).fuse(imu_jst_l).fuse(imu_jst_r).removeSplitter()
    imu_board_posed = imu_board_local.copy()
    imu_board_posed.rotate(V(0, 0, 0), V(0, 0, 1), 90.0)
    imu_board_posed.translate(V(-20.22, 99.00, z_pcb))

    # Underside PTH solder-annular & bottom-jumper keepouts on #4503 (JP1 6 pads at y=1.27, SJ1/SJ2 bottom jumpers)
    imu_under_local = Part.makeBox(3.2, 2.4, 0.8, V(15.24 - 1.6, 6.20 - 1.2, -0.8)).fuse(
        Part.makeBox(3.2, 2.4, 0.8, V(10.033 - 1.6, 6.477 - 1.2, -0.8))
    )
    for pth in imu_info["signal_pth_pads"]:
        # JP1 pads have 1.016 mm drill; keep Ø1.90 mm x 1.60 mm underside solder-cone envelope clear of support rails
        imu_under_local = imu_under_local.fuse(
            Part.makeCylinder(0.95, 1.60, V(pth["x_mm"], pth["y_mm"], -1.60))
        )
    imu_under_posed = imu_under_local.copy()
    imu_under_posed.rotate(V(0, 0, 0), V(0, 0, 1), 90.0)
    imu_under_posed.translate(V(-20.22, 99.00, z_pcb))

    # Assumed JST-SH cable plug + 8 mm bend clearance zones on #4503 (-Y forward and +Y rear)
    imu_plug_fwd = Part.makeBox(6.2, 8.0, 3.2, V(-29.11 - 3.1, 91.00, z_pcb + 1.2))
    imu_plug_rear = Part.makeBox(6.2, 8.0, 3.2, V(-29.11 - 3.1, 124.40, z_pcb + 1.2))
    imu_plugs = imu_plug_fwd.fuse(imu_plug_rear)

    # 3b. Center Bay: Unpinned Ambient-Air Pressure Sensor Frame + NOT-TO-SCALE Placeholder
    sled_center = Part.makeBox(24.0, 29.5, 2.00, V(-12.00, 97.00, z_sled)).cut(
        Part.makeBox(17.6, 21.5, 5.0, V(-8.80, 101.00, z_sled - 1.0))
    )
    pressure_placeholder = make_octagonal_placeholder(
        cx=0.0, cy=111.75, z0=9.50, w=18.5, d=15.5, h=5.5, ch=3.8
    )

    # 3c. Right Reference Sled: Haptic Driver Island (X in [+14.20, +44.50], Y in [95.50, 127.50])
    # Owner confirmed factory-attached motor (standard ROB-17590 integrated G1040003D LRA; no external actuator placeholder).
    sled_right_support = Part.makeBox(30.30, 32.00, sled_h, V(14.20, 95.50, z_sled))
    clip_right = (
        Part.makeBox(2.25, 8.0, 6.5, V(42.50, 125.00, 7.00))
        .fuse(Part.makeBox(14.75, 1.75, 6.5, V(42.50, 131.25, 7.00)))
        .fuse(Part.makeBox(2.00, 7.0, 6.5, V(55.25, 126.00, 7.00)))
    )
    sled_right_support = sled_right_support.fuse(clip_right)

    # Candidate ROB-17590 under R_z(-90 deg): (X, Y) = (14.80 + by, 123.40 - bx)
    hap_info = boards_data["candidate_haptic_sparkfun_rob17590"]
    hap_holes_case = []
    sled_right_pins = None
    for mh in hap_info["intended_mounting_holes"]:
        hx = round(14.80 + mh["y_mm"], 4)
        hy = round(123.40 - mh["x_mm"], 4)
        hap_holes_case.append({"element": mh["element"], "x_mm": hx, "y_mm": hy, "drill_mm": mh["drill_mm"]})
        sled_right_support = sled_right_support.fuse(Part.makeCylinder(2.70, z_pcb - 7.00, V(hx, hy, 7.00)))
        pin_cyl = Part.makeCylinder(1.37, 3.60, V(hx, hy, z_pcb))
        sled_right_pins = pin_cyl if sled_right_pins is None else sled_right_pins.fuse(pin_cyl)
    # 4th corner (bx=22.86, by=2.54 -> X=17.34, Y=100.54) has NO hole (J4 header); add flat corner rest clear of J4 PTH pads (X=16.07)
    sled_right_support = sled_right_support.fuse(Part.makeBox(2.8, 2.8, z_pcb - 7.00, V(17.40, 99.00, 7.00)))
    # Direct floor coupling pad beneath factory-attached M1 LRA drum (X=37.89, Y=110.70), stopping at X=33.2 mm to clear M1 1.3 mm PTH solder joints at X=31.02 mm
    sled_right_support = sled_right_support.fuse(Part.makeBox(9.20, 8.40, z_pcb - 7.00, V(33.20, 106.50, 7.00)))
    sled_right_support = sled_right_support.removeSplitter()
    assert sled_right_pins is not None
    sled_right = sled_right_support.fuse(sled_right_pins).removeSplitter()

    # Candidate ROB-17590 PCB (25.40 x 29.21 mm) with internal milled slot + 3 holes + DA7280 + Qwiic + factory-attached G1040003D LRA
    hap_pcb = Part.makeBox(25.40, 29.21, 1.60, V(0, 0, 0))
    hap_pcb = hap_pcb.cut(Part.makeBox(8.50, 3.6692, 4.0, V(8.50, 12.3308, -1.0)))
    for mh in hap_info["intended_mounting_holes"]:
        hap_pcb = hap_pcb.cut(Part.makeCylinder(mh["drill_mm"] / 2.0, 4.0, V(mh["x_mm"], mh["y_mm"], -1.0)))
    hap_ic = Part.makeBox(3.0, 3.0, 0.85, V(12.70 - 1.5, 7.874 - 1.5, 1.60))
    hap_jst_l = Part.makeBox(4.95, 6.0, 2.96, V(0.50, 12.70 - 3.0, 1.60))
    hap_jst_r = Part.makeBox(4.95, 6.0, 2.96, V(25.40 - 5.45, 12.70 - 3.0, 1.60))
    hap_lra_drum = Part.makeCylinder(5.0, 4.05, V(12.70, 23.09, 1.60))
    hap_lra_tab = Part.makeBox(5.3, 3.4, 1.25, V(12.70 - 2.65, 23.09 - 8.9, 1.60))
    hap_board_local = (
        hap_pcb.fuse(hap_ic).fuse(hap_jst_l).fuse(hap_jst_r).fuse(hap_lra_drum).fuse(hap_lra_tab).removeSplitter()
    )
    hap_board_posed = hap_board_local.copy()
    hap_board_posed.rotate(V(0, 0, 0), V(0, 0, 1), -90.0)
    hap_board_posed.translate(V(14.80, 123.40, z_pcb))

    # Underside PTH solder-tail & bottom-jumper keepouts on ROB-17590 (J4 6 pads at y=1.27, M1 2 pads at y=16.22, JP1/JP2/JP3 bottom jumpers)
    hap_under_local = Part.makeBox(3.2, 5.2, 0.8, V(8.68 - 1.6, 7.2, -0.8))
    for pth in hap_info["signal_pth_pads"]:
        r_keep = 1.20 if pth["element"] == "M1" else 0.95
        hap_under_local = hap_under_local.fuse(
            Part.makeCylinder(r_keep, 1.60, V(pth["x_mm"], pth["y_mm"], -1.60))
        )
    hap_under_posed = hap_under_local.copy()
    hap_under_posed.rotate(V(0, 0, 0), V(0, 0, 1), -90.0)
    hap_under_posed.translate(V(14.80, 123.40, z_pcb))

    hap_plug_fwd = Part.makeBox(6.2, 8.0, 3.2, V(27.50 - 3.1, 90.00, z_pcb + 1.2))
    hap_plug_rear = Part.makeBox(6.2, 8.0, 3.2, V(27.50 - 3.1, 123.40, z_pcb + 1.2))
    hap_plugs = hap_plug_fwd.fuse(hap_plug_rear)

    # Case coordinate triad (+X right, +Y rear, +Z up) placed at rear-left corner (-60, 126, 5.0)
    triad_o = V(-60.0, 126.0, 5.0)
    triad = (
        Part.makeCylinder(0.55, 12.0, triad_o, V(1, 0, 0))
        .fuse(Part.makeCone(1.3, 0.0, 3.0, triad_o + V(12.0, 0, 0), V(1, 0, 0)))
        .fuse(Part.makeCylinder(0.55, 12.0, triad_o, V(0, 1, 0)))
        .fuse(Part.makeCone(1.3, 0.0, 3.0, triad_o + V(0, 12.0, 0), V(0, 1, 0)))
        .fuse(Part.makeCylinder(0.55, 12.0, triad_o, V(0, 0, 1)))
        .fuse(Part.makeCone(1.3, 0.0, 3.0, triad_o + V(0, 0, 12.0), V(0, 0, 1)))
    )

    # 4. Run deterministic B-rep intersection & clearance checks
    # 4a. Sled-to-own-board checks (pins vs cut holes/components AND support shoulders vs PCB/underside PTH keepouts)
    own_board_checks = {
        "sled_left_pins_vs_imu_4503_cut_board_mm3": round(sled_left_pins.common(imu_board_posed).Volume, 6),
        "sled_left_pins_vs_imu_4503_underside_pth_jumpers_mm3": round(sled_left_pins.common(imu_under_posed).Volume, 6),
        "sled_left_support_vs_imu_4503_cut_board_mm3": round(sled_left_support.common(imu_board_posed).Volume, 6),
        "sled_left_support_vs_imu_4503_underside_pth_jumpers_mm3": round(sled_left_support.common(imu_under_posed).Volume, 6),
        "sled_right_pins_vs_haptic_rob17590_cut_board_mm3": round(sled_right_pins.common(hap_board_posed).Volume, 6),
        "sled_right_pins_vs_haptic_rob17590_underside_pth_jumpers_mm3": round(sled_right_pins.common(hap_under_posed).Volume, 6),
        "sled_right_support_vs_haptic_rob17590_cut_board_mm3": round(sled_right_support.common(hap_board_posed).Volume, 6),
        "sled_right_support_vs_haptic_rob17590_underside_pth_jumpers_mm3": round(sled_right_support.common(hap_under_posed).Volume, 6),
    }
    for k, v in own_board_checks.items():
        if v > 1e-4:
            raise RuntimeError(f"Sled-to-own-board interference failure on {k}: {v} mm^3")

    # 4b. Candidate parts vs existing enclosure, deck controls, and RLCD selected solids + keepouts
    metric_candidate_parts = {
        "sled_left_imu": sled_left,
        "sled_center_frame": sled_center,
        "sled_right_haptic": sled_right,
        "candidate_imu_4503": imu_board_posed,
        "candidate_imu_underside_keepouts": imu_under_posed,
        "candidate_imu_plugs": imu_plugs,
        "candidate_haptic_rob17590": hap_board_posed,
        "candidate_haptic_underside_keepouts": hap_under_posed,
        "candidate_haptic_plugs": hap_plugs,
    }
    existing_obstacles = {
        "case_07_unibody": s07,
        "case_08_front_cover": s08,
        "rlcd_18650_holder": rlcd_18650_holder_posed,
        "rlcd_battery_keepout_with_cell": rlcd_battery_keepout_posed,
        "rlcd_gpio_header_keepout": gpio_keepout_posed,
        "rlcd_usbc_keepout": usbc_keepout_posed,
        "rlcd_microsd_service_keepout": microsd_keepout_posed,
        "deck_gamepad_5743": gp_posed,
        "deck_joystick_15168_rz_plus90": joy_posed,
    }

    intersections_mm3 = {}
    for cname, cshape in metric_candidate_parts.items():
        for oname, oshape in existing_obstacles.items():
            if not cshape.BoundBox.intersect(oshape.BoundBox):
                vol = 0.0
            else:
                vol = round(cshape.common(oshape).Volume, 5)
            if vol > 0.0001:
                intersections_mm3[f"{cname}__vs__{oname}"] = vol
        for idx, rsol in zip(rlcd_checked_indices, rlcd_checked_posed):
            if cshape.BoundBox.intersect(rsol.BoundBox):
                vol = round(cshape.common(rsol).Volume, 5)
                if vol > 0.0001:
                    intersections_mm3[f"{cname}__vs__rlcd_solid_{idx}"] = vol

    for a_name, b_name in [
        ("sled_left_imu", "sled_center_frame"),
        ("sled_center_frame", "sled_right_haptic"),
        ("sled_left_imu", "sled_right_haptic"),
        ("candidate_imu_4503", "candidate_haptic_rob17590"),
    ]:
        vol = round(metric_candidate_parts[a_name].common(metric_candidate_parts[b_name]).Volume, 5)
        if vol > 0.0001:
            intersections_mm3[f"{a_name}__vs__{b_name}"] = vol

    if intersections_mm3:
        raise RuntimeError(f"Unintended CAD solid intersections detected: {intersections_mm3}")

    # Compute minimum B-rep distances (clearances in mm) for key engineering constraints
    dist_imu_to_battery = round(imu_board_posed.distToShape(rlcd_18650_holder_posed)[0], 2)
    dist_haptic_to_battery = round(hap_board_posed.distToShape(rlcd_18650_holder_posed)[0], 2)
    dist_imu_to_wroom_heat = round(imu_board_posed.distToShape(rlcd_wroom_posed)[0], 2)
    dist_center_to_wroom_heat = round(sled_center.distToShape(rlcd_wroom_posed)[0], 2)
    dist_haptic_to_usbc = round(hap_board_posed.distToShape(rlcd_usbc_posed)[0], 2)
    dist_haptic_to_microsd_socket = round(hap_board_posed.distToShape(rlcd_microsd_socket_posed)[0], 2)
    dist_haptic_to_microsd_keepout = round(hap_board_posed.distToShape(microsd_keepout_posed)[0], 2)
    dist_imu_to_haptic_board = round(imu_board_posed.distToShape(hap_board_posed)[0], 2)
    dist_left_to_right_sled = round(sled_left.distToShape(sled_right)[0], 2)

    # 5. Export multi-body STEP assembly
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    doc = App.newDocument("RetroMiniAccessoriesV01Layout")
    named_shapes = [
        ("REF_07_Unibody_Unchanged", s07),
        ("REF_08_Front_Cover_Historical_Unchanged", s08),
        ("REF_RLCD_42_V2_Envelope_Unverified", rlcd_env_posed),
        ("REF_RLCD_18650_Battery_Keepout_Unverified", rlcd_battery_keepout_posed),
        ("REF_RLCD_GPIO_I2C_Header_Keepout", gpio_keepout_posed),
        ("REF_RLCD_USBC_Access_Keepout", usbc_keepout_posed),
        ("REF_RLCD_MicroSD_Service_Keepout", microsd_keepout_posed),
        ("REF_Deck_Left_Gamepad_5743", gp_posed),
        ("REF_Deck_Right_Joystick_15168_RzPlus90", joy_posed),
        ("CONCEPT_Sled_Left_IMU_Reference_Only", sled_left),
        ("CONCEPT_Sled_Center_Unpinned_Reference_Only", sled_center),
        ("CONCEPT_Sled_Right_Haptic_Reference_Only", sled_right),
        ("CANDIDATE_IMU_Adafruit_4503_Unverified", imu_board_posed),
        ("CANDIDATE_IMU_JST_SH_Plug_Keepouts", imu_plugs),
        ("CANDIDATE_Haptic_SparkFun_ROB17590_FactoryLRA", hap_board_posed),
        ("CANDIDATE_Haptic_Qwiic_Plug_Keepouts", hap_plugs),
        ("PLACEHOLDER_NOT_TO_SCALE_Pressure_MP_BPM_3090_Unknown", pressure_placeholder),
        ("TRIAD_Case_Axes_XYZ", triad),
    ]
    export_objs = []
    for label, shp in named_shapes:
        feat = doc.addObject("Part::Feature", label)
        feat.Label = label
        feat.Shape = shp
        export_objs.append(feat)
    doc.recompute()

    step_out = OUT_DIR / "retro-mini-accessories-v0.1-layout.step"
    Import.export(export_objs, str(step_out))
    step_lines = step_out.read_bytes().splitlines()
    step_out.write_bytes(b"\n".join(ln.rstrip(b" \t") for ln in step_lines) + b"\n")
    App.closeDocument(doc.Name)

    if stl_render_dir is not None:
        for label, shp in named_shapes:
            mesh = MeshPart.meshFromShape(
                Shape=shp, LinearDeflection=0.06, AngularDeflection=0.15, Relative=False
            )
            mesh.write(str(stl_render_dir.resolve() / f"{label}.stl"))

    report = {
        "schema": "opentoy-retro-mini-layout-clearance-v0.1",
        "status": (
            "CAD-only v0.1 reference/candidate layout; gated on owner hardware verification AND separate reusable "
            "pop-in mount-system design task; NOT a printable production release"
        ),
        "task_source_date": "2026-12-03",
        "units": "mm",
        "verified_input_sha256": verified_hashes,
        "exported_layout_step": {
            "path": step_out.relative_to(REPO_ROOT).as_posix(),
            "bytes": step_out.stat().st_size,
            "sha256": hashlib.sha256(step_out.read_bytes()).hexdigest(),
        },
        "case_coordinate_convention": {
            "+X": "Right (-65.0 to +65.0 mm on 07 unibody)",
            "+Y": "Rear (front at Y = 5.0 mm, open back lip at Y = 133.0 mm)",
            "+Z": "Up / vertical insertion lift (desk bottom at Z = 0.0 mm, interior rear floor top at Z = 4.20 mm)",
        },
        "mount_system_handoff_datum": {
            "ownership_gate": (
                "The separate accessory-mount design task owns the reusable pop-in accessory "
                "grid, carriers, tolerance coupons, and cross-platform interface spec (comparing 16 mm DUPLO-like vs "
                "8 mm compact pitches across Retro Mini and ditherCam). Fixed-post sleds in this STEP are reference/"
                "candidate envelopes only, not a competing production mount."
            ),
            "unchanged_07_rear_floor_surface": {
                "floor_top_z_mm": 4.20,
                "base_slab_thickness_mm": 4.20,
                "existing_floor_holes_count": 0,
                "x_between_uprights_mm": [-45.0, 45.0],
                "x_wall_to_wall_width_mm": 90.0,
                "x_nominal_clear_width_mm": 89.0,
                "y_aft_of_lower_screen_crossbar_mm": [89.1, 131.0],
                "y_conservative_flat_strip_depth_mm": 32.0,
                "y_max_before_rear_base_lip_mm": 133.0,
                "y_forward_under_screen_crossbar_mm": [60.8, 89.1],
                "z_under_screen_crossbar_ceiling_mm": 32.01,
            },
            "carrier_width_budget_warning": (
                "Three 32.0 mm-wide carriers side-by-side require 96.0 mm > 90.0 mm wall-to-wall (89.0 mm nominal clear). "
                "Do NOT promise all three accessories fit side-by-side from bare PCB silhouettes; reserve carrier wall "
                "margins, Qwiic cable bend cells, and finger removal clearance explicitly."
            ),
            "overhead_keepout_ceilings_case_mm": {
                "rlcd_18650_holder_and_cell": bb_dict(rlcd_battery_keepout_posed.BoundBox),
                "rlcd_gpio_i2c_header_and_jumper": bb_dict(gpio_keepout_posed.BoundBox),
                "rlcd_right_edge_usbc_socket_and_plug": bb_dict(usbc_keepout_posed.BoundBox),
                "rlcd_right_edge_microsd_socket_idx255": bb_dict(rlcd_microsd_socket_posed.BoundBox),
                "rlcd_right_edge_microsd_card_and_finger_corridor": bb_dict(microsd_keepout_posed.BoundBox),
            },
        },
        "verified_deck_control_references": {
            "left_gamepad_5743_posed_bounds_mm": bb_dict(gp_posed.BoundBox),
            "right_joystick_15168_transform": "Rz(+90 deg) then translate(56.0, 20.0, -15.6) in 12-deg deck frame; EAGLE (0, 50.8) -> deck (5.2, 20.0)",
            "right_joystick_15168_deck_bounds_mm": bb_dict(joy_assy.BoundBox),
            "right_joystick_15168_posed_bounds_mm": bb_dict(joy_posed.BoundBox),
            "right_joystick_overlap_vs_07_mm3": joy_overlap_s07,
            "right_joystick_overlap_vs_08_mm3": joy_overlap_s08,
        },
        "candidate_imu_placement": {
            "board": "Adafruit LSM6DS3TR-C (#4503) — CANDIDATE ONLY, unverified on hardware",
            "pose": "Zone R Left Island, component side +Z up, rotated +90 deg CCW about +Z",
            "pcb_bounds_mm": bb_dict(imu_board_posed.BoundBox),
            "mounting_holes_case_xy_mm": imu_holes_case,
            "opposite_edge_support": "Flat insulating ledge under bare PCB edge X in [-21.32, -20.22] mm (clears JP1 PTH pads at X=-21.49 mm and bottom SJ1/SJ2 jumpers)",
            "candidate_R_case_from_pcb": [
                [0, -1, 0],
                [1, 0, 0],
                [0, 0, 1],
            ],
            "theoretical_R_pcb_from_silicon_adafruit_4503": [
                [1, 0, 0],
                [0, 1, 0],
                [0, 0, 1],
            ],
            "silicon_to_pcb_citation": (
                "Derived from ST LSM6DS3TR-C datasheet DocID030071 Rev 3 (Fig. 1 p. 18, Fig. 15 p. 45, Fig. 17 p. 111: "
                "LGA-14L Pin 1 top-left, +X_silicon right, +Y_silicon up, +Z_silicon out of top) combined with "
                "4503-lsm6ds3tr-c.brd U1 at (12.70, 8.89) mm rot=R0 (Pin 1 at (-1.1625, +0.75) mm, matching layer-21 silkscreen arrows)."
            ),
            "installed_sensor_axis_calibration_status": (
                "PENDING — candidate_R_case_from_pcb (+X_pcb -> +Y_case rear, +Y_pcb -> -X_case left, +Z_pcb -> +Z_case up) "
                "is NOT an installed sensor calibration; physical IMU SKU, PCB revision, mount pose, and live 1g/gyro sign check remain unverified."
            ),
        },
        "candidate_pressure_placement": {
            "board": "Owner note 'MP BPM 3090' (possibly BMP390, e.g. Adafruit #4816 or other breakout) — UNKNOWN SKU",
            "pose": "Zone R Center Ambient-Air Bay (X in [-12, +12] mm, Y in [97, 126.5] mm)",
            "placeholder_bounds_mm": bb_dict(pressure_placeholder.BoundBox),
            "metric_collision_claim": (
                "OMITTED — placeholder is conspicuously NOT TO SCALE with ZERO mounting pins until physical board SKU, "
                "outline, hole pitch, and barometric port position are measured."
            ),
        },
        "candidate_haptic_placement": {
            "board": "SparkFun Qwiic Haptic Driver DA7280 (ROB-17590) with OWNER-CONFIRMED FACTORY-ATTACHED LRA",
            "pose": "Zone R Right Island, component side +Z up, rotated -90 deg CW about +Z so M1 LRA tongue sits adjacent to rigid +X=45.0 mm upright",
            "pcb_bounds_mm": bb_dict(hap_board_posed.BoundBox),
            "mounting_holes_case_xy_mm": hap_holes_case,
            "missing_fourth_hole_note": "Corner (X=17.34, Y=100.54) has NO hole on ROB-17590 (occupied by J4 GPIO pads at X=16.07 mm); supported by flat corner rest without pin.",
            "actuator_note": (
                "Owner confirmed on 2026-12-03 that the SparkFun motor is factory-attached, not separately wired. "
                "Standard ROB-17590 integrates a soldered Jinlong G1040003D Z-axis coin LRA (Ø10.0 x 4.05 mm, f0=170 Hz, "
                "<=0.5 kgf max press, internal magnet) on the M1 tongue, coupled from below at X=33.2..42.4 mm while clearing "
                "M1 1.3 mm PTH solder joints at X=31.02 mm. Exact physical PCB revision and mount orientation remain unverified."
            ),
        },
        "sled_to_own_board_checks_mm3": own_board_checks,
        "measured_cad_clearances_mm": {
            "unintended_metric_intersections_count": len(intersections_mm3),
            "rlcd_checked_solid_indices": list(rlcd_checked_indices),
            "imu_4503_to_rlcd_18650_holder_min_mm": dist_imu_to_battery,
            "haptic_rob17590_to_rlcd_18650_holder_min_mm": dist_haptic_to_battery,
            "imu_4503_to_rlcd_esp32s3_wroom_heat_min_mm": dist_imu_to_wroom_heat,
            "center_pressure_bay_to_rlcd_esp32s3_wroom_heat_min_mm": dist_center_to_wroom_heat,
            "haptic_rob17590_to_rlcd_usbc_min_mm": dist_haptic_to_usbc,
            "haptic_rob17590_to_rlcd_microsd_socket_min_mm": dist_haptic_to_microsd_socket,
            "haptic_rob17590_to_rlcd_microsd_service_keepout_min_mm": dist_haptic_to_microsd_keepout,
            "imu_4503_to_haptic_rob17590_separation_mm": dist_imu_to_haptic_board,
            "left_imu_sled_to_right_haptic_sled_gap_mm": dist_left_to_right_sled,
        },
        "geometry_fidelity_and_assumptions": {
            "simplified_component_solids": (
                "Candidate #4503, ROB-17590, and COM-15168 3D packages (ICs, JST-SH receptacles, G1040003D LRA drum/tab, "
                "joystick housing/cap, and underside PTH/jumper keepouts) are simplified bounding prisms/cylinders built "
                "from EAGLE and datasheet dimensions, not full manufacturer component B-reps."
            ),
            "assumed_service_and_cable_envelopes": (
                "Mated Qwiic/JST-SH plug + bend blocks (6.2 x 8.0 x 3.2 mm), GPIO jumper header keepout (22 mm depth), "
                "USB-C plug clearance, and microSD card + finger corridor (37.8 x 19.0 x 6.2 mm along +X_scr) are assumed "
                "engineering envelopes rather than measured physical harnesses."
            ),
            "partial_rlcd_solid_check_scope": (
                "Direct boolean intersection checks against ESP32-S3-RLCD-4.2-20261010.stp test 19 structural, battery, "
                "header, WROOM-1, speaker, button, USB-C, and microSD solids (out of 854 total STEP solids, omitting ~835 "
                "small SMD passives on the tilted display board far above Z=40 mm). Do NOT cite as a blanket full-assembly proof."
            ),
            "missing_physical_measurements": [
                "Installed Waveshare RLCD-4.2 mechanical revision (V1 13.50 mm vs V2 14.10 mm) and actual 18650 cell/wiring",
                "Actual 'MP BPM 3090' pressure sensor vendor, SKU, PCB outline, mounting holes, and barometric port location",
                "Exact physical PCB revisions, mount orientations, and Qwiic cable lengths of the IMU and factory-LRA haptic board",
                "Printed seating, clip force, vibration crosstalk to IMU, and thermal/barometric drift on physical hardware",
            ],
        },
    }

    report_path = OUT_DIR / "layout-clearance-report.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {step_out.relative_to(REPO_ROOT)} and {report_path.relative_to(REPO_ROOT)}")
    return report


def main() -> int:
    args = parse_args()
    try:
        import FreeCAD  # type: ignore  # noqa: F401
        in_freecad = True
    except ImportError:
        in_freecad = False

    if not in_freecad:
        cmd = find_freecadcmd()
        if not cmd:
            print("error: freecadcmd not found", file=sys.stderr)
            return 2
        env = os.environ.copy()
        fwd = []
        if args.stl_render_dir is not None:
            fwd.extend(["--stl-render-dir", str(args.stl_render_dir.resolve())])
        env["OPENTOY_RETRO_MINI_LAYOUT_ARGS"] = json.dumps(fwd)
        proc = subprocess.run(
            [
                cmd,
                "-c",
                f"import runpy; runpy.run_path({str(Path(__file__).resolve())!r}, run_name='__main__')",
            ],
            env=env,
            check=False,
        )
        return proc.returncode

    run_in_freecad(args.stl_render_dir)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
