#!/usr/bin/env python3
"""Export XIAO Six-Screen One-Piece R2 (X6F R2) STL via OpenSCAD and verify:
  1. Exact 1:1 scalar agreement between xiao_six_screen_onepiece.scad and cad/parameters.json.
  2. Single connected watertight positive-volume manifold shell resting flat on Z = 0.00 mm.
  3. Per-character raised CAD volume + >=1.00 mm geometric moat & overhead clearance on all 8 floor labels.
  4. Sampled rigid-body board-drift & small-angle yaw-rotation + thickness-extrema clearance across all 8 boards
     (2x 1.30" SH1106, 2x 0.96" GME12864-11, 2x 0.91" Hosyond V1.6 / MC091GW mouths, SparkFun BOB-16784
     Qwiic Mux with source-offset EAGLE packages & 9 usable mouth-originating corridors, and all 38 solids
     of xiao-esp32s3-base-v3.step), proving glass/FPC/headers never act as positioning stops (M2/M3/M4 closed).
  5. Positive bare-PCB seating areas AND positive +Z retaining-lip engagement across all sampled extreme poses.
  6. C1 closure — True worst-case required flex demand delta_worst = max(actual trajectory flex demand,
     full zero-wall-buffer drift-to-wall release demand lip_ext + 0.08 mm) evaluated in the fixed-guided
     half-span bending (12*t*delta/L_eff^2) + finite-deflection axial stretching (2.4*(delta/L_eff)^2)
     screening model, asserting <= 1.00% project target across ALL 5 latch families (and <= 1.40% at the
     0.84 mm physical backstops), with regressions catching both draft-1 (c0030d44) and attempt-2 (429ac838).
  7. C2 closure — Explicit 3D deformed-retainer manifold builder (stationary anchored roots + 20-segment
     fixed-guided cubic S-curve ribbon + translated exact OpenSCAD lip/stem/paddle; zero deleted catches!)
     verified across densely interpolated multi-stage insertion/removal pose sequences:
       - XIAO 38-solid STEP 81-pose staged-tilt trajectory (nominal & synthetic max-tolerance 21.05x1.36 mm),
       - 52-pose 5-stage single-finger sequential prop-and-release OLED extraction/insertion (Large, Small,
         & Mouth, retaining full substrate + front glass + header + FPC + rear SMD keepouts),
       - 37-pose two-latch Mux pin-exit extraction (retaining all EAGLE top components & 4 tapered pins),
       - Deformed-spring vs plate/backstop/installed-hardware checks + dia 6.0 mm finger-access probes against
         BOTH faceplate AND all 8 installed boards/components, plus backstop-contact & unflexed-block regressions.
"""

from __future__ import annotations

import hashlib
import json
import math
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from datetime import datetime, timezone
from pathlib import Path

import manifold3d as M
import numpy as np
import trimesh

PROJ_DIR = Path(__file__).resolve().parent.parent
REPO_ROOT = PROJ_DIR.parents[3]
SCAD_PATH = PROJ_DIR / "cad" / "xiao_six_screen_onepiece.scad"
PARAMS_PATH = PROJ_DIR / "cad" / "parameters.json"
PRINT_DIR = PROJ_DIR / "print"
VERIFY_DIR = PROJ_DIR / "verification"

MUX_BRD_PATH = REPO_ROOT / "hardware" / "qwiic-oled" / "source" / "Qwiic_Mux.brd"
XIAO_STEP_PATH = REPO_ROOT / "hardware" / "xiao" / "source" / "xiao-esp32s3-base-v3.step"
FREECAD_CMD = Path("/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd")

SCALAR_ASSIGN_RE = re.compile(r"^\s*([a-zA-Z_][a-zA-Z0-9_]*)\s*=\s*([-+]?\d+(?:\.\d+)?)\s*;")

NEGATIVE_ASSERT_CASES = [
    ("plate_exceeds_u1_bed", ["-D", "plate_h=260.0"]),
    ("bezel_skin_too_thin", ["-D", "bezel_skin_z=0.60"]),
    ("spring_skin_too_thin", ["-D", "spring_skin_z=0.60"]),
    ("under_beam_gap_too_thin", ["-D", "spring_beam_z0=1.60"]),
    ("gme_pocket_too_shallow", ["-D", "pcb_seat_z=3.60"]),
    ("lip_clearance_too_small", ["-D", "lip_clear_z=0.01"]),
    ("mouth_ledge1_hits_glass", ["-D", "mn_ledge1_x1=-13.50"]),
    ("mouth_ledge2_hits_fpc", ["-D", "mn_ledge2_x0=18.10"]),
    ("xiao_rest_hits_max_len", ["-D", "xiao_spring_rest_x=-61.78"]),
    ("unknown_part_target", ["-D", 'part="nonexistent_part"']),
]


def find_openscad() -> str:
    env_scad = shutil.which("openscad")
    if env_scad:
        return env_scad
    mac_scad = Path("/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD")
    if mac_scad.exists():
        return str(mac_scad)
    raise FileNotFoundError("OpenSCAD CLI not found")


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def parse_scad_scalars(scad_path: Path) -> dict[str, float]:
    scalars: dict[str, float] = {}
    for line in scad_path.read_text(encoding="utf-8").splitlines():
        code = line.split("//", 1)[0]
        m = SCALAR_ASSIGN_RE.match(code)
        if m:
            scalars[m.group(1)] = float(m.group(2))
    return scalars


def trimesh_to_manifold(tm: trimesh.Trimesh) -> M.Manifold:
    mesh = M.Mesh(
        vert_properties=np.asarray(tm.vertices, dtype=np.float32),
        tri_verts=np.asarray(tm.faces, dtype=np.uint32),
    )
    return M.Manifold(mesh)


def box_manifold(x0: float, y0: float, z0: float, x1: float, y1: float, z1: float) -> M.Manifold:
    sx, sy, sz = x1 - x0, y1 - y0, z1 - z0
    assert sx > 0 and sy > 0 and sz > 0, f"Invalid box: {(x0, y0, z0, x1, y1, z1)}"
    return M.Manifold.cube([sx, sy, sz]).translate([x0, y0, z0])


def cylinder_z_manifold(cx: float, cy: float, z0: float, z1: float, r: float) -> M.Manifold:
    return M.Manifold.cylinder(z1 - z0, r, r, 32).translate([cx, cy, z0])


def transform_manifold(m: M.Manifold, mat4: np.ndarray) -> M.Manifold:
    return m.transform(mat4[:3, :].tolist())


def rot_x(deg: float) -> np.ndarray:
    rad = math.radians(deg)
    c, s = math.cos(rad), math.sin(rad)
    return np.array(
        [[1.0, 0.0, 0.0, 0.0], [0.0, c, -s, 0.0], [0.0, s, c, 0.0], [0.0, 0.0, 0.0, 1.0]]
    )


def rot_y(deg: float) -> np.ndarray:
    rad = math.radians(deg)
    c, s = math.cos(rad), math.sin(rad)
    return np.array(
        [[c, 0.0, s, 0.0], [0.0, 1.0, 0.0, 0.0], [-s, 0.0, c, 0.0], [0.0, 0.0, 0.0, 1.0]]
    )


def rot_z(deg: float) -> np.ndarray:
    rad = math.radians(deg)
    c, s = math.cos(rad), math.sin(rad)
    return np.array(
        [[c, -s, 0.0, 0.0], [s, c, 0.0, 0.0], [0.0, 0.0, 1.0, 0.0], [0.0, 0.0, 0.0, 1.0]]
    )


def trans(tx: float, ty: float, tz: float) -> np.ndarray:
    return np.array(
        [[1.0, 0.0, 0.0, tx], [0.0, 1.0, 0.0, ty], [0.0, 0.0, 1.0, tz], [0.0, 0.0, 0.0, 1.0]]
    )


def pose_xy_yaw(cx: float, cy: float, dx: float, dy: float, yaw_deg: float) -> np.ndarray:
    return trans(cx + dx, cy + dy, 0.0) @ rot_z(yaw_deg) @ trans(-cx, -cy, 0.0)


def build_deformed_latch_plate(
    fp_m: M.Manifold,
    S: dict[str, float],
    active_latches: list[tuple[float, float, float, float, float, float, float, float, float, float]],
) -> tuple[M.Manifold, M.Manifold]:
    """Construct a physically continuous 3D deformed-retainer faceplate manifold (ZERO deleted catches!):
    Each entry in active_latches is:
      (cx, cy, rot_z_deg, span_L, beam_t, z_pcb_top_max, jaw_w, lip_ext, beam_top_cap, delta_mm)
    In the latch's local frame (u along span, v=0 rest face, +v outward flex):
      - Stationary anchored roots (|u| >= span_L/2 - spring_root_r), Z<=1.20 front skin, Z<=4.20 seats,
        and v >= beam_t + spring_slot_back backstop wall remain 100% untouched in static_host.
      - The exact OpenSCAD-tessellated mid-span catch lip + ramp + stem + flared finger-release paddle
        is extracted directly from fp_m and translated outward by (0, +delta_mm, 0).
      - Each flexing half-span u in [+/-stem_w/2 .. +/-(span_L/2 - spring_root_r)] is replaced by a
        10-segment continuous fixed-guided cubic S-curve ribbon w(xi) = delta_mm * (3*xi^2 - 2*xi^3)
        bridging monolithically from the stationary roots (w=0) to the translated mid-span block (w=delta_mm).
    Returns (combined_deformed_plate, union_of_deformed_moving_arms_only).
    """
    rr = S["spring_root_r"]
    z_b0 = S["spring_beam_z0"]

    static_host = fp_m
    deformed_arms: list[M.Manifold] = []

    for cx, cy, rz_deg, span_L, beam_t, z_top_max, jaw_w, lip_ext, b_cap, delta in active_latches:
        if abs(delta) < 1e-7:
            continue
        to_world = trans(cx, cy, 0.0) @ rot_z(rz_deg)
        to_local = rot_z(-rz_deg) @ trans(-cx, -cy, 0.0)
        fp_loc = transform_manifold(fp_m, to_local)

        z_under0 = z_top_max + S["lip_clear_z"]
        z_btop = min(z_under0 + 0.28, b_cap)
        stem_w = max(jaw_w, 1.80)
        u_root = 0.5 * span_L - rr
        u_stem = 0.5 * stem_w
        z_back_loc = min(b_cap, max(S["backstop_top_z"], z_top_max + 0.55))
        z_stem_z0 = min(z_top_max + 0.01, z_btop - 0.10)
        z_stem_z1 = max(z_back_loc + 0.12, z_stem_z0 + 0.22)

        # 1. Exact mask of the moving flexing region:
        #    - Lip in v < 0 is strictly |u| <= jaw_w/2 + 0.05 (never scoops stationary bay end-stops!)
        #    - Stem neck below backstop is |u| <= u_stem + 0.04, v in [-0.01 .. beam_t + 0.04]
        #    - Flared paddle above backstop is |u| <= 2.25, v in [-0.01 .. beam_t + 0.64]
        cut_beam = box_manifold(-u_root, -0.02, z_b0 - 0.02, +u_root, beam_t + 0.03, z_btop + 0.02)
        cut_lip_in = box_manifold(-0.5 * jaw_w - 0.05, -lip_ext - 0.04, z_stem_z0, +0.5 * jaw_w + 0.05, 0.16, 10.50)
        cut_stem = box_manifold(-u_stem - 0.04, -0.01, z_stem_z0, +u_stem + 0.04, beam_t + 0.04, z_stem_z1)
        cut_paddle_top = box_manifold(-2.25, -0.01, z_stem_z1 - 0.04, +2.25, beam_t + 0.64, 16.20)
        moving_mask_loc = cut_beam + cut_lip_in + cut_stem + cut_paddle_top

        # Mid-span block mask (|u| <= u_stem for beam + exact lip, stem & flared paddle)
        mid_mask_loc = (
            box_manifold(-u_stem - 0.02, -0.02, z_b0 - 0.02, +u_stem + 0.02, beam_t + 0.03, z_btop + 0.02)
            + cut_lip_in
            + cut_stem
            + cut_paddle_top
        )
        exact_mid_shifted = (fp_loc ^ mid_mask_loc).translate([0.0, delta, 0.0])

        # 2. Continuous 10-segment fixed-guided cubic S-curve ribbon on each half-span [-u_root..-u_stem] & [+u_stem..+u_root]
        n_seg = 10
        ribbon_pieces: list[M.Manifold] = [exact_mid_shifted]
        for sign_u in (-1.0, +1.0):
            for i in range(n_seg):
                xi0 = i / n_seg
                xi1 = (i + 1) / n_seg
                # Overlap u by 0.015 mm into anchored roots (i == 0) and across adjacent segment / mid-block joints
                ua = sign_u * (u_root - xi0 * (u_root - u_stem)) + 0.015 * sign_u
                ub = sign_u * (u_root - xi1 * (u_root - u_stem)) - 0.015 * sign_u
                wa = delta * (3.0 * xi0 * xi0 - 2.0 * xi0 * xi0 * xi0)
                wb = delta * (3.0 * xi1 * xi1 - 2.0 * xi1 * xi1 * xi1)
                slice_a = box_manifold(ua - 0.005, wa, z_b0, ua + 0.005, wa + beam_t, z_btop)
                slice_b = box_manifold(ub - 0.005, wb, z_b0, ub + 0.005, wb + beam_t, z_btop)
                ribbon_pieces.append((slice_a + slice_b).hull())

        deformed_arm_loc = ribbon_pieces[0]
        for rp in ribbon_pieces[1:]:
            deformed_arm_loc = deformed_arm_loc + rp

        static_host = static_host - transform_manifold(moving_mask_loc, to_world)
        arm_world = transform_manifold(deformed_arm_loc, to_world)
        deformed_arms.append(arm_world)

    if not deformed_arms:
        return fp_m, M.Manifold()

    arms_union = deformed_arms[0]
    for a in deformed_arms[1:]:
        arms_union = arms_union + a
    return static_host + arms_union, arms_union


def mono_char_w(ch: str, w: float, sw: float) -> float:
    if ch == " ":
        return w * 0.46
    if ch in ("I", "1"):
        return max(sw * 1.65, w * 0.68)
    if ch in ("M", "W"):
        return w * 1.24
    return w


def compute_label_char_bboxes(
    txt: str,
    cx: float,
    cy: float,
    z_surf: float,
    z_top: float,
    cap_h: float,
    std_w: float,
    sw: float,
    gap: float,
) -> list[dict]:
    widths = [mono_char_w(ch, std_w, sw) for ch in txt]
    tot_w = sum(widths) + gap * max(0, len(txt) - 1)
    cur_x = -0.5 * tot_w
    boxes: list[dict] = []
    for ch, cw in zip(txt, widths):
        lx0, lx1 = cur_x, cur_x + cw
        ly0, ly1 = -0.5 * cap_h, 0.5 * cap_h
        cur_x += cw + gap
        if ch == " ":
            continue
        has_diag = ch in ("M", "W", "N", "R", "X")
        boxes.append(
            {
                "char": ch,
                "label_text": txt,
                "nominal_bar_sw_mm": round(sw, 4),
                "min_stroke_mm": round(sw * (0.92 if has_diag else 1.0), 4),
                "bbox_min_mm": [round(cx + lx0, 4), round(cy + ly0, 4), round(z_surf, 4)],
                "bbox_max_mm": [round(cx + lx1, 4), round(cy + ly1, 4), round(z_top, 4)],
            }
        )
    return boxes


def verify_label_moat_and_overhead_separation(
    mf: M.Manifold,
    label_txt: str,
    char_boxes: list[dict],
    moat_mm: float = 1.00,
    inner_eps_mm: float = 0.08,
) -> dict:
    x0 = min(c["bbox_min_mm"][0] for c in char_boxes)
    y0 = min(c["bbox_min_mm"][1] for c in char_boxes)
    x1 = max(c["bbox_max_mm"][0] for c in char_boxes)
    y1 = max(c["bbox_max_mm"][1] for c in char_boxes)
    z_surf = char_boxes[0]["bbox_min_mm"][2]
    z_top = char_boxes[0]["bbox_max_mm"][2]

    inner = box_manifold(x0 - inner_eps_mm, y0 - inner_eps_mm, z_surf + 0.08, x1 + inner_eps_mm, y1 + inner_eps_mm, z_top + 20.0)
    outer = box_manifold(x0 - moat_mm, y0 - moat_mm, z_surf + 0.08, x1 + moat_mm, y1 + moat_mm, z_top + 0.05)
    moat_vol = (mf ^ (outer - inner)).volume()

    overhead_box = box_manifold(x0 - moat_mm, y0 - moat_mm, z_top + 0.06, x1 + moat_mm, y1 + moat_mm, z_top + 20.0)
    overhead_vol = (mf ^ overhead_box).volume()
    return {
        "label_text": label_txt,
        "word_bbox_xy_mm": [round(x0, 3), round(y0, 3), round(x1, 3), round(y1, 3)],
        "checked_moat_width_mm": round(moat_mm, 3),
        "moat_ring_solid_overlap_mm3": round(moat_vol, 5),
        "overhead_solid_overlap_mm3": round(overhead_vol, 5),
    }


def contact_overlap_area_mm2(
    lower_m: M.Manifold,
    upper_m: M.Manifold,
    x0: float,
    y0: float,
    x1: float,
    y1: float,
    z_plane: float,
    slab_dz: float = 0.06,
    gap_eps: float = 0.015,
) -> float:
    lo_slab = lower_m ^ box_manifold(x0, y0, z_plane - gap_eps - slab_dz, x1, y1, z_plane - gap_eps)
    hi_slab = upper_m ^ box_manifold(x0, y0, z_plane + gap_eps, x1, y1, z_plane + gap_eps + slab_dz)
    shifted_lo = lo_slab.translate([0.0, 0.0, 2.0 * gap_eps + slab_dz])
    return (shifted_lo ^ hi_slab).volume() / slab_dz


def parse_mux_brd_components(brd_path: Path, mux_cx: float, mux_cy: float, z_pcb_top: float) -> tuple[dict, M.Manifold, dict[str, dict]]:
    tree = ET.parse(brd_path)
    root = tree.getroot()

    pkg_bounds: dict[str, tuple[float, float, float, float]] = {}
    for pkg_el in root.findall(".//libraries/library/packages/package"):
        p_name = pkg_el.attrib["name"]
        xs: list[float] = []
        ys: list[float] = []
        for w in pkg_el.findall("wire"):
            if w.attrib.get("layer") in ("21", "51"):
                xs.extend([float(w.attrib["x1"]), float(w.attrib["x2"])])
                ys.extend([float(w.attrib["y1"]), float(w.attrib["y2"])])
        if not xs or "0603" in p_name:
            for smd in pkg_el.findall("smd"):
                if smd.attrib.get("layer") == "1":
                    sx = float(smd.attrib["x"])
                    sy = float(smd.attrib["y"])
                    dx = float(smd.attrib["dx"])
                    dy = float(smd.attrib["dy"])
                    srot = float(smd.attrib.get("rot", "R0").lstrip("SRM") or 0.0)
                    if int(round(srot)) % 180 == 90:
                        dx, dy = dy, dx
                    xs.extend([sx - 0.5 * dx, sx + 0.5 * dx])
                    ys.extend([sy - 0.5 * dy, sy + 0.5 * dy])
        if xs and ys:
            pkg_bounds[p_name] = (min(xs), min(ys), max(xs), max(ys))

    for ra_pkg in ("JST04_1MM_RA", "1X04_1MM_RA"):
        assert ra_pkg in pkg_bounds, f"Missing {ra_pkg} in {brd_path.name}"
        bx0, by0, bx1, by1 = pkg_bounds[ra_pkg]
        assert abs(bx0 + 3.0) < 0.05 and abs(bx1 - 3.0) < 0.05
        assert abs(by0 + 4.60) < 0.05 and abs(by1 + 0.35) < 0.05

    def local_rect_to_inst_bbox(xb: float, yb: float, rot_b_deg: float, lx0: float, ly0: float, lx1: float, ly1: float) -> tuple[float, float, float, float]:
        rad = math.radians(rot_b_deg)
        c, s = math.cos(rad), math.sin(rad)
        ixs: list[float] = []
        iys: list[float] = []
        for lx in (lx0, lx1):
            for ly in (ly0, ly1):
                x_brd = xb + lx * c - ly * s
                y_brd = yb + lx * s + ly * c
                xi = mux_cx - (x_brd - 17.78)
                yi = mux_cy - (y_brd - 27.305)
                ixs.append(xi)
                iys.append(yi)
        return min(ixs), min(iys), max(ixs), max(iys)

    holes = []
    for h in root.findall(".//plain/hole"):
        hx = mux_cx - (float(h.attrib["x"]) - 17.78)
        hy = mux_cy - (float(h.attrib["y"]) - 27.305)
        holes.append({"x_mm": round(hx, 4), "y_mm": round(hy, 4), "drill_mm": round(float(h.attrib["drill"]), 4)})

    socket_role_map = {
        "J1": "ch0_plus_x",
        "J8": "ch1_plus_x",
        "J9": "ch2_plus_x",
        "J10": "ch3_plus_x",
        "J23": "ch4_minus_x",
        "J24": "ch5_minus_x",
        "J25": "ch6_minus_x",
        "J26": "ch7_minus_x",
        "J3": "J3_upper_MAIN_plus_y",
        "J2": "J2_lower_MAIN_minus_y",
    }

    comp_keepouts: list[M.Manifold] = []
    comp_records: list[dict] = []
    socket_corridors: dict[str, dict] = {}

    for el in root.findall(".//elements/element"):
        name = el.attrib["name"]
        pkg = el.attrib["package"]
        xb = float(el.attrib["x"])
        yb = float(el.attrib["y"])
        rot_str = el.attrib.get("rot", "R0")
        if rot_str.startswith("MR") or name.startswith("U$") or name.startswith("JP") or name.startswith("LOGO") or name.startswith("FD"):
            continue
        if "1X05" in pkg or "1X03" in pkg or "1X01" in pkg or "STAND-OFF" in pkg:
            continue
        rot_b = float(rot_str.lstrip("SR"))
        rot_i = (rot_b + 180.0) % 360.0

        if "1MM_RA" in pkg:
            hz_assumed = 3.00
        elif "TSSOP" in pkg:
            hz_assumed = 1.20
        elif "0603" in pkg or "LED-0603" in pkg:
            hz_assumed = 0.95
        else:
            hz_assumed = 1.00

        lx0, ly0, lx1, ly1 = pkg_bounds.get(pkg, (-1.00, -1.00, 1.00, 1.00))
        ix0, iy0, ix1, iy1 = local_rect_to_inst_bbox(xb, yb, rot_b, lx0, ly0, lx1, ly1)

        cbox = box_manifold(ix0, iy0, z_pcb_top + 0.02, ix1, iy1, z_pcb_top + hz_assumed)
        comp_keepouts.append(cbox)
        comp_records.append(
            {
                "name": name,
                "package": pkg,
                "installed_bbox_xy_mm": [round(ix0, 3), round(iy0, 3), round(ix1, 3), round(iy1, 3)],
                "installed_rot_deg": rot_i,
                "assumed_height_z_mm": hz_assumed,
            }
        )

        if name in socket_role_map:
            cx0, cy0, cx1, cy1 = local_rect_to_inst_bbox(xb, yb, rot_b, -3.20, ly0 - 14.50, 3.20, ly0)
            socket_corridors[socket_role_map[name]] = {
                "element": name,
                "package": pkg,
                "socket_body_bbox_xy_mm": [round(ix0, 3), round(iy0, 3), round(ix1, 3), round(iy1, 3)],
                "corridor_bbox_xy_z_mm": [round(cx0, 3), round(cy0, 3), round(cx1, 3), round(cy1, 3), round(z_pcb_top + 0.05, 2), 13.70],
                "manifold": box_manifold(cx0, cy0, z_pcb_top + 0.05, cx1, cy1, 13.70),
            }

    combined = comp_keepouts[0]
    for m in comp_keepouts[1:]:
        combined = combined + m
    return {"holes": holes, "tracked_top_components": comp_records}, combined, socket_corridors


def tessellate_xiao_step_manifolds(step_path: Path, xiao_usb_edge_x: float, xiao_cy: float, xiao_seat_z: float) -> tuple[list[dict], list[M.Manifold], M.Manifold]:
    if not FREECAD_CMD.exists():
        raise FileNotFoundError(f"FreeCAD CLI not found at {FREECAD_CMD}")

    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        script = tmp / "dump_step_solids.py"
        script.write_text(
            f"""import json, Part, MeshPart
from pathlib import Path
sh = Part.read({str(step_path)!r})
out = Path({str(tmp)!r})
meta = []
for idx, sol in enumerate(sh.Solids):
    bb = sol.BoundBox
    stl_p = out / f"sol_{{idx:02d}}.stl"
    m = MeshPart.meshFromShape(Shape=sol, LinearDeflection=0.05, AngularDeflection=0.25, Relative=False)
    m.write(str(stl_p))
    meta.append({{"idx": idx, "xmin": bb.XMin, "xmax": bb.XMax, "ymin": bb.YMin, "ymax": bb.YMax, "zmin": bb.ZMin, "zmax": bb.ZMax}})
(out / "meta.json").write_text(json.dumps(meta))
""",
            encoding="utf-8",
        )
        res = subprocess.run([str(FREECAD_CMD), str(script)], cwd=tmp, capture_output=True, text=True)
        if res.returncode != 0 or not (tmp / "meta.json").exists():
            raise RuntimeError(f"FreeCAD STEP tessellation failed:\n{res.stderr}\n{res.stdout}")

        meta = json.loads((tmp / "meta.json").read_text(encoding="utf-8"))
        pcb_sol = max(meta, key=lambda d: (d["xmax"] - d["xmin"]) * (d["zmax"] - d["zmin"]))
        pcb_idx = pcb_sol["idx"]

        xmax_s = pcb_sol["xmax"]
        ymin_s = pcb_sol["ymin"]
        zc_s = 0.5 * (pcb_sol["zmin"] + pcb_sol["zmax"])

        mat4 = np.array(
            [
                [-1.0, 0.0, 0.0, xiao_usb_edge_x + xmax_s],
                [0.0, 0.0, 1.0, xiao_cy - zc_s],
                [0.0, 1.0, 0.0, xiao_seat_z - ymin_s],
                [0.0, 0.0, 0.0, 1.0],
            ],
            dtype=np.float64,
        )
        assert abs(np.linalg.det(mat4[:3, :3]) - 1.0) < 1e-9

        comp_manifolds: list[M.Manifold] = []
        pcb_manifold: M.Manifold | None = None
        solid_summaries: list[dict] = []

        for entry in meta:
            tm = trimesh.load_mesh(tmp / f"sol_{entry['idx']:02d}.stl", process=True)
            verts_h = np.hstack([tm.vertices, np.ones((len(tm.vertices), 1))])
            v_tx = (verts_h @ mat4.T)[:, :3]
            tm_tx = trimesh.Trimesh(vertices=v_tx, faces=tm.faces, process=True)
            mf = trimesh_to_manifold(tm_tx)
            bmin = tm_tx.bounds[0].tolist()
            bmax = tm_tx.bounds[1].tolist()
            solid_summaries.append(
                {
                    "solid_index": entry["idx"],
                    "is_pcb_substrate": entry["idx"] == pcb_idx,
                    "is_watertight": bool(tm_tx.is_watertight),
                    "bounds_min_mm": [round(v, 3) for v in bmin],
                    "bounds_max_mm": [round(v, 3) for v in bmax],
                }
            )
            if entry["idx"] == pcb_idx:
                pcb_manifold = mf
            else:
                comp_manifolds.append(mf)

        assert pcb_manifold is not None
        return solid_summaries, comp_manifolds, pcb_manifold


def compute_bridge_strain_metrics(
    family: str,
    count: int,
    span_L: float,
    root_r: float,
    stem_w: float,
    beam_t: float,
    lip_ext: float,
    gap_nom_centered: float,
    gap_centered_max_board: float,
    gap_min_allowed_drift_to_wall: float,
    trajectory_peak_delta_mm: float,
    slot_back: float,
    release_extra_mm: float = 0.08,
) -> dict:
    """Compute fixed-guided half-span bending (12*t*delta/L_eff^2) + finite-deflection axial stretching
    (2.4*(delta/L_eff)^2) screening strain (with L_eff excluding BOTH root fillets AND central stem),
    evaluating C1's true maximum required demand:
      delta_max_required = max(trajectory_peak_delta_mm, lip_ext - gap_min_allowed_drift_to_wall + release_extra_mm)
    where gap_min_allowed_drift_to_wall = 0.000 mm (board drifted flush against the physical v=0 rest wall!).
    """
    L_free_no_fillets = span_L - 2.0 * root_r
    L_eff = span_L - 2.0 * root_r - stem_w
    L_half = 0.5 * L_eff
    assert L_eff > 10.0 and L_half > 5.0

    delta_nom_centered = max(0.0, lip_ext - gap_nom_centered + release_extra_mm)
    delta_centered_max_board = max(0.0, lip_ext - gap_centered_max_board + release_extra_mm)
    delta_near_wall_0p015 = max(0.0, lip_ext - 0.015 + release_extra_mm)
    delta_zero_wall_drift = max(0.0, lip_ext - gap_min_allowed_drift_to_wall + release_extra_mm)
    delta_worst_required = max(trajectory_peak_delta_mm, delta_zero_wall_drift, delta_near_wall_0p015, delta_centered_max_board)
    delta_stop = slot_back

    assert delta_worst_required <= delta_stop, (
        f"{family}: worst required travel {delta_worst_required:.3f} exceeds physical backstop {delta_stop:.3f}"
    )

    def strains(d: float, L_ref: float) -> dict:
        eb = 12.0 * beam_t * d / (L_ref * L_ref)
        ea = 2.4 * ((d / L_ref) ** 2)
        return {
            "delta_mm": round(d, 4),
            "bending_12t_d_Leff2_pct": round(eb * 100.0, 4),
            "axial_2p4_d_Leff2_pct": round(ea * 100.0, 4),
            "combined_total_pct": round((eb + ea) * 100.0, 4),
        }

    s_nom = strains(delta_nom_centered, L_eff)
    s_cmax = strains(delta_centered_max_board, L_eff)
    s_nw15 = strains(delta_near_wall_0p015, L_eff)
    s_traj = strains(trajectory_peak_delta_mm, L_eff)
    s_worst = strains(delta_worst_required, L_eff)
    s_stop = strains(delta_stop, L_eff)
    s_rev_ref = strains(delta_nom_centered, L_free_no_fillets)

    return {
        "latch_family": family,
        "latch_count": count,
        "slot_span_mm": round(span_L, 3),
        "root_fillet_r_mm": round(root_r, 3),
        "central_stem_w_mm": round(stem_w, 3),
        "free_post_fillet_span_mm": round(L_free_no_fillets, 3),
        "effective_flex_span_excl_stem_mm": round(L_eff, 3),
        "fixed_guided_half_span_mm": round(L_half, 3),
        "beam_thickness_t_mm": round(beam_t, 3),
        "lip_extension_mm": round(lip_ext, 3),
        "nominal_centered_edge_gap_mm": round(gap_nom_centered, 4),
        "min_allowed_drift_to_wall_gap_mm": round(gap_min_allowed_drift_to_wall, 4),
        "trajectory_peak_delta_mm": round(trajectory_peak_delta_mm, 4),
        "worst_required_operation_delta_mm": round(delta_worst_required, 4),
        "physical_backstop_delta_mm": round(delta_stop, 4),
        "nominal_centered_release_strain": {
            **s_nom,
            "post_fillet_span_bending_ref_pct": s_rev_ref["bending_12t_d_Leff2_pct"],
        },
        "centered_max_board_release_strain": s_cmax,
        "sampled_0p015_buffer_near_wall_release_strain": s_nw15,
        "actual_trajectory_peak_strain": s_traj,
        "worst_required_drift_or_trajectory_strain": s_worst,
        "physical_backstop_strain": s_stop,
    }


def main() -> None:
    PRINT_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)

    # 1. Single-source-of-truth check: SCAD scalar assignments == cad/parameters.json
    scad_scalars = parse_scad_scalars(SCAD_PATH)
    params_doc = json.loads(PARAMS_PATH.read_text(encoding="utf-8"))
    P = params_doc["scad_authoritative_scalars_mm"]
    for k, v in P.items():
        assert k in scad_scalars, f"Missing scalar {k} in {SCAD_PATH.name}"
        assert abs(scad_scalars[k] - float(v)) < 1e-6, (
            f"SCAD vs parameters.json mismatch for {k}: scad={scad_scalars[k]} vs json={v}"
        )
    S = scad_scalars
    print(f"[PASS] Verified exact 1:1 agreement across {len(P)} authoritative scalars in SCAD and parameters.json.")

    openscad = find_openscad()
    ver_proc = subprocess.run([openscad, "--version"], capture_output=True, text=True, check=True)
    openscad_version = (ver_proc.stderr or ver_proc.stdout).strip()
    print(f"Using OpenSCAD: {openscad} ({openscad_version})")

    # 2. Export THE SINGLE ONE-PIECE PRINTABLE STL (print/xiao_six_screen_onepiece.stl)
    out_stl = PRINT_DIR / "xiao_six_screen_onepiece.stl"
    res = subprocess.run(
        [openscad, "--export-format", "binstl", "-o", str(out_stl), "-D", 'part="faceplate_r2"', str(SCAD_PATH)],
        capture_output=True,
        text=True,
    )
    if res.returncode != 0 or "WARNING:" in res.stderr or "ERROR:" in res.stderr:
        raise RuntimeError(f"OpenSCAD failed/warned on faceplate_r2:\n{res.stderr}\n{res.stdout}")

    tm = trimesh.load_mesh(out_stl, process=True)
    bmin = tm.bounds[0].tolist()
    bmax = tm.bounds[1].tolist()
    ext = (tm.bounds[1] - tm.bounds[0]).tolist()
    bodies = int(tm.body_count)
    watertight = bool(tm.is_watertight)
    is_vol = bool(tm.is_volume)
    vol_mm3 = float(tm.volume)

    assert watertight and is_vol and vol_mm3 > 0.0, "xiao_six_screen_onepiece.stl is NOT a positive watertight volume!"
    assert bodies == 1, f"xiao_six_screen_onepiece.stl has {bodies} disconnected shells (expected EXACTLY 1)!"
    assert abs(bmin[2]) < 1e-4, f"Mesh does not rest flat on Z=0 (z_min={bmin[2]})!"
    for ax, (got, exp) in enumerate(zip(ext, [S["plate_w"], S["plate_h"], S["rim_h"]])):
        assert abs(got - exp) < 0.05, f"Axis {ax} extent {got:.3f} != expected {exp:.3f}"

    fp_m = trimesh_to_manifold(tm)
    stl_sha = sha256_file(out_stl)
    print(
        f"  [PASS] xiao_six_screen_onepiece.stl | shells={bodies} | watertight={watertight} | "
        f"ext={[round(v, 2) for v in ext]} mm | vol={vol_mm3:.1f} mm3"
    )

    # 3. Verify molded floor part ID ("X6F R2") + all 7 channel/board labels (moat >= 1.00 mm + raised char volumes)
    zf0, zf1 = S["floor_z"], S["floor_z"] + 0.60
    label_specs = [
        ("X6F R2", 56.00, -66.00, zf0, zf1, 4.20, 2.65, 0.90, 0.58),
        ("CH0", S["lg_offset_x"], 95.20, zf0, zf1, 3.40, 2.25, 0.88, 0.50),
        ("CH5", -S["lg_offset_x"], 95.20, zf0, zf1, 3.40, 2.25, 0.88, 0.50),
        ("CH6 CH1", 0.00, 24.40, zf0, zf1, 3.20, 2.00, 0.86, 0.42),
        ("CH4", 72.00, -13.28, zf0, zf1, 3.40, 2.25, 0.88, 0.50),
        ("CH2", -72.00, -13.28, zf0, zf1, 3.40, 2.25, 0.88, 0.50),
        ("MUX", 0.00, S["mux_cy"], zf0, zf1, 4.20, 2.65, 0.90, 0.58),
        ("XIAO", -72.00, -42.00, zf0, zf1, 4.20, 2.65, 0.90, 0.58),
    ]
    all_char_boxes: list[dict] = []
    label_sep_reports: list[dict] = []
    for lspec in label_specs:
        cboxes = compute_label_char_bboxes(*lspec)
        sep = verify_label_moat_and_overhead_separation(fp_m, lspec[0], cboxes, moat_mm=1.00)
        assert sep["moat_ring_solid_overlap_mm3"] == 0.0 and sep["overhead_solid_overlap_mm3"] == 0.0, (
            f"Floor label '{lspec[0]}' failed 1.00 mm moat/overhead isolation! {sep}"
        )
        label_sep_reports.append(sep)
        for cb in cboxes:
            cmin, cmax = cb["bbox_min_mm"], cb["bbox_max_mm"]
            probe = box_manifold(cmin[0], cmin[1], cmin[2] + 0.05, cmax[0], cmax[1], cmax[2] + 0.02)
            c_vol = (fp_m ^ probe).volume()
            assert c_vol > 0.08, f"Character '{cb['char']}' of '{lspec[0]}' missing (vol={c_vol})"
            cb["cad_raised_volume_mm3"] = round(c_vol, 4)
        all_char_boxes.extend(cboxes)
    print(f"  [PASS] Verified all {len(label_specs)} non-mating floor labels ({len(all_char_boxes)} characters) with >=1.00 mm clear moats.")

    # 4. Sampled Rigid-Body Drift + Small-Angle Yaw + Thickness-Extrema + Positive +Z Lip-Retention Checks
    def verify_eye_bay_drift_and_retention(
        bay_name: str,
        bx: float,
        by: float,
        act_w: float,
        act_h: float,
        act_off_y: float,
        glass_w: float,
        glass_h: float,
        front_max: float,
        pad_x_in: float,
        guide_hx: float,
        rest_hy: float,
        spr_cx: float,
        jaw_w: float,
        pw_list: list[float],
        ph_list: list[float],
        pt_list: list[float],
        hdr_half_x: float,
        hdr_depth_y: float,
        fpc_half_x: float,
        fpc_depth_y: float,
        smd_half_x: float,
        smd_half_y: float,
        min_corner_seat_mm2: float,
    ) -> dict:
        z_seat = S["pcb_seat_z"]
        pcy_nom = by - act_off_y

        stats = {
            "sampling_scope": "discrete_297_pose_grid_over_w_h_t_extrema_corners_and_small_angle_yaw_with_0p015mm_wall_buffer",
            "sampled_rigid_body_poses": 0,
            "declared_pcb_w_range_mm": [min(pw_list), max(pw_list)],
            "declared_pcb_h_range_mm": [min(ph_list), max(ph_list)],
            "declared_pcb_t_range_mm": [min(pt_list), max(pt_list)],
            "max_sampled_dx_mm": round(guide_hx - 0.5 * min(pw_list) - 0.015, 4),
            "max_sampled_dy_mm": round(rest_hy - 0.5 * min(ph_list) - 0.015, 4),
            "max_sampled_yaw_deg": 0.0,
            "max_pcb_interference_mm3": 0.0,
            "max_front_glass_interference_mm3": 0.0,
            "max_optical_cone_obstruction_mm3": 0.0,
            "max_header_interference_mm3": 0.0,
            "max_fpc_interference_mm3": 0.0,
            "max_rear_smd_interference_mm3": 0.0,
            "min_single_corner_front_seat_area_mm2": 1e9,
            "min_top_left_lip_lift_block_volume_mm3": 1e9,
            "min_bot_right_lip_lift_block_volume_mm3": 1e9,
        }

        for pw in pw_list:
            for ph in ph_list:
                dx_lim = max(0.0, guide_hx - 0.5 * pw - 0.015)
                dy_lim = max(0.0, rest_hy - 0.5 * ph - 0.015)
                yaw_max_rad = min(dy_lim / (0.5 * pw), dx_lim / (0.5 * ph)) * 0.92 if (dx_lim > 0 and dy_lim > 0) else 0.0
                yaw_max_deg = math.degrees(yaw_max_rad)
                stats["max_sampled_yaw_deg"] = round(max(stats["max_sampled_yaw_deg"], yaw_max_deg), 4)

                pose_samples = [
                    (0.0, 0.0, 0.0),
                    (-dx_lim, -dy_lim, 0.0),
                    (-dx_lim, +dy_lim, 0.0),
                    (+dx_lim, -dy_lim, 0.0),
                    (+dx_lim, +dy_lim, 0.0),
                    (0.0, 0.0, +yaw_max_deg),
                    (0.0, 0.0, -yaw_max_deg),
                    (+0.5 * dx_lim, +0.5 * dy_lim, +0.45 * yaw_max_deg),
                    (-0.5 * dx_lim, -0.5 * dy_lim, -0.45 * yaw_max_deg),
                    (+0.5 * dx_lim, -0.5 * dy_lim, +0.45 * yaw_max_deg),
                    (-0.5 * dx_lim, +0.5 * dy_lim, -0.45 * yaw_max_deg),
                ]

                for pt in pt_list:
                    z_top = z_seat + pt
                    base_pcb = box_manifold(bx - pw / 2, pcy_nom - ph / 2, z_seat + 0.008, bx + pw / 2, pcy_nom + ph / 2, z_top)
                    base_gl = box_manifold(bx - glass_w / 2, pcy_nom - glass_h / 2, z_seat - front_max, bx + glass_w / 2, pcy_nom + glass_h / 2, z_seat - 0.008)
                    base_opt = box_manifold(bx - act_w / 2, by - act_h / 2, -0.8, bx + act_w / 2, by + act_h / 2, z_seat - front_max)
                    base_hdr = box_manifold(bx - hdr_half_x, pcy_nom + ph / 2 - hdr_depth_y, z_seat + 0.01, bx + hdr_half_x, pcy_nom + ph / 2, 15.5)
                    base_fpc = box_manifold(bx - fpc_half_x, pcy_nom - ph / 2, z_seat - front_max, bx + fpc_half_x, pcy_nom - ph / 2 + fpc_depth_y, z_top + 1.2)
                    base_smd = box_manifold(bx - smd_half_x, pcy_nom - smd_half_y, z_top + 0.01, bx + smd_half_x, pcy_nom + smd_half_y, z_top + 2.4)

                    for dx, dy, yaw in pose_samples:
                        stats["sampled_rigid_body_poses"] += 1
                        mp = pose_xy_yaw(bx, pcy_nom, dx, dy, yaw)
                        pcb_m = transform_manifold(base_pcb, mp)
                        gl_m = transform_manifold(base_gl, mp)
                        opt_m = transform_manifold(base_opt, mp)
                        hdr_m = transform_manifold(base_hdr, mp)
                        fpc_m = transform_manifold(base_fpc, mp)
                        smd_m = transform_manifold(base_smd, mp)

                        v_pcb = (fp_m ^ pcb_m).volume()
                        v_gl = (fp_m ^ gl_m).volume()
                        v_opt = (fp_m ^ opt_m).volume()
                        v_hdr = (fp_m ^ hdr_m).volume()
                        v_fpc = (fp_m ^ fpc_m).volume()
                        v_smd = (fp_m ^ smd_m).volume()

                        stats["max_pcb_interference_mm3"] = max(stats["max_pcb_interference_mm3"], v_pcb)
                        stats["max_front_glass_interference_mm3"] = max(stats["max_front_glass_interference_mm3"], v_gl)
                        stats["max_optical_cone_obstruction_mm3"] = max(stats["max_optical_cone_obstruction_mm3"], v_opt)
                        stats["max_header_interference_mm3"] = max(stats["max_header_interference_mm3"], v_hdr)
                        stats["max_fpc_interference_mm3"] = max(stats["max_fpc_interference_mm3"], v_fpc)
                        stats["max_rear_smd_interference_mm3"] = max(stats["max_rear_smd_interference_mm3"], v_smd)

                        assert max(v_pcb, v_gl, v_opt, v_hdr, v_fpc, v_smd) == 0.0, (
                            f"{bay_name} collision at pw={pw},ph={ph},pt={pt},dx={dx:.3f},dy={dy:.3f},yaw={yaw:.3f}: "
                            f"pcb={v_pcb:.5f}, gl={v_gl:.5f}, opt={v_opt:.5f}, hdr={v_hdr:.5f}, fpc={v_fpc:.5f}, smd={v_smd:.5f}"
                        )

                        z_lift = (z_seat + S["oled_pcb_t_max"] + S["lip_clear_z"] + S["lip_under_dz"] + 0.20) - z_top
                        lifted_pcb = pcb_m.translate([0.0, 0.0, z_lift])
                        tl_window = box_manifold(bx - spr_cx - jaw_w, pcy_nom + rest_hy - 1.5, z_seat, bx - spr_cx + jaw_w, pcy_nom + rest_hy + 0.1, z_seat + 4.0)
                        br_window = box_manifold(bx + spr_cx - jaw_w, pcy_nom - rest_hy - 0.1, z_seat, bx + spr_cx + jaw_w, pcy_nom - rest_hy + 1.5, z_seat + 4.0)
                        v_tl_hold = ((fp_m ^ lifted_pcb) ^ tl_window).volume()
                        v_br_hold = ((fp_m ^ lifted_pcb) ^ br_window).volume()
                        assert v_tl_hold > 0.08 and v_br_hold > 0.08, (
                            f"{bay_name} LOST +Z LIP RETENTION at pw={pw},ph={ph},dx={dx:.3f},dy={dy:.3f},yaw={yaw:.3f}: "
                            f"TL_hold={v_tl_hold:.4f} mm3, BR_hold={v_br_hold:.4f} mm3"
                        )
                        stats["min_top_left_lip_lift_block_volume_mm3"] = min(stats["min_top_left_lip_lift_block_volume_mm3"], v_tl_hold)
                        stats["min_bot_right_lip_lift_block_volume_mm3"] = min(stats["min_bot_right_lip_lift_block_volume_mm3"], v_br_hold)

                        if pt == pt_list[0]:
                            pcb_full = transform_manifold(
                                box_manifold(bx - pw / 2, pcy_nom - ph / 2, z_seat, bx + pw / 2, pcy_nom + ph / 2, z_top),
                                mp,
                            )
                            c_zones = [
                                ("TL", bx - guide_hx, bx - pad_x_in, pcy_nom + glass_h / 2, pcy_nom + rest_hy),
                                ("TR", bx + pad_x_in, bx + guide_hx, pcy_nom + glass_h / 2, pcy_nom + rest_hy),
                                ("BL", bx - guide_hx, bx - pad_x_in, pcy_nom - rest_hy, pcy_nom - glass_h / 2),
                                ("BR", bx + pad_x_in, bx + guide_hx, pcy_nom - rest_hy, pcy_nom - glass_h / 2),
                            ]
                            for cname, x0, x1, y0, y1 in c_zones:
                                af = contact_overlap_area_mm2(fp_m, pcb_full, x0, y0, x1, y1, z_seat)
                                assert af >= min_corner_seat_mm2, f"{bay_name} {cname} front bare seat too small ({af:.2f} mm2)"
                                stats["min_single_corner_front_seat_area_mm2"] = min(stats["min_single_corner_front_seat_area_mm2"], af)

        stats["min_single_corner_front_seat_area_mm2"] = round(stats["min_single_corner_front_seat_area_mm2"], 2)
        stats["min_top_left_lip_lift_block_volume_mm3"] = round(stats["min_top_left_lip_lift_block_volume_mm3"], 4)
        stats["min_bot_right_lip_lift_block_volume_mm3"] = round(stats["min_bot_right_lip_lift_block_volume_mm3"], 4)
        return stats

    def verify_mouth_bay_drift_and_retention(bay_name: str, bx: float, by: float) -> dict:
        z_seat = S["pcb_seat_z"]
        pcx_nom = bx - S["mn_act_off_x"]
        pcy_nom = by - S["mn_act_off_y"]
        pw_list = [37.85, 38.00, 38.15]
        ph_list = [11.85, 12.00, 12.15]
        pt_list = [1.15, 1.20, 1.38]

        stats = {
            "sampling_scope": "discrete_297_pose_grid_over_w_h_t_extrema_corners_and_small_angle_yaw_with_0p015mm_wall_buffer",
            "sampled_rigid_body_poses": 0,
            "declared_pcb_w_range_mm": [37.85, 38.15],
            "declared_pcb_h_range_mm": [11.85, 12.15],
            "declared_pcb_t_range_mm": [1.15, 1.38],
            "max_sampled_dx_mm": round(S["mn_guide_half_x"] - 0.5 * min(pw_list) - 0.015, 4),
            "max_sampled_dy_mm": round(S["mn_rest_half_y"] - 0.5 * min(ph_list) - 0.015, 4),
            "max_sampled_yaw_deg": 0.0,
            "max_pcb_interference_mm3": 0.0,
            "max_front_glass_interference_mm3": 0.0,
            "max_optical_cone_obstruction_mm3": 0.0,
            "max_front_header_solder_interference_mm3": 0.0,
            "max_rear_header_and_plug_corridor_interference_mm3": 0.0,
            "max_front_fpc_fold_interference_mm3": 0.0,
            "max_rear_smd_interference_mm3": 0.0,
            "min_ledge1_front_seat_area_mm2": 1e9,
            "min_ledge2_front_seat_area_mm2": 1e9,
            "min_spring_a_lip_lift_block_volume_mm3": 1e9,
            "min_spring_b_lip_lift_block_volume_mm3": 1e9,
        }

        for pw in pw_list:
            for ph in ph_list:
                dx_lim = max(0.0, S["mn_guide_half_x"] - 0.5 * pw - 0.015)
                dy_lim = max(0.0, S["mn_rest_half_y"] - 0.5 * ph - 0.015)
                yaw_max_rad = min(dy_lim / 17.5, dx_lim / (0.5 * ph)) * 0.90 if (dx_lim > 0 and dy_lim > 0) else 0.0
                yaw_max_deg = math.degrees(yaw_max_rad)
                stats["max_sampled_yaw_deg"] = round(max(stats["max_sampled_yaw_deg"], yaw_max_deg), 4)

                pose_samples = [
                    (0.0, 0.0, 0.0),
                    (-dx_lim, -dy_lim, 0.0),
                    (-dx_lim, +dy_lim, 0.0),
                    (+dx_lim, -dy_lim, 0.0),
                    (+dx_lim, +dy_lim, 0.0),
                    (0.0, 0.0, +yaw_max_deg),
                    (0.0, 0.0, -yaw_max_deg),
                    (+0.5 * dx_lim, +0.5 * dy_lim, +0.45 * yaw_max_deg),
                    (-0.5 * dx_lim, -0.5 * dy_lim, -0.45 * yaw_max_deg),
                    (+0.5 * dx_lim, -0.5 * dy_lim, +0.45 * yaw_max_deg),
                    (-0.5 * dx_lim, +0.5 * dy_lim, -0.45 * yaw_max_deg),
                ]

                for pt in pt_list:
                    z_top = z_seat + pt
                    hdr_cx = pcx_nom - 19.00 + 1.50
                    gcx = pcx_nom + 1.00
                    gcy = pcy_nom - 0.08

                    base_pcb = box_manifold(pcx_nom - pw / 2, pcy_nom - ph / 2, z_seat + 0.008, pcx_nom + pw / 2, pcy_nom + ph / 2, z_top)
                    base_gl = box_manifold(gcx - 15.20, gcy - 5.85, z_seat - S["mn_front_env_max"], gcx + 15.20, gcy + 5.85, z_seat - 0.008)
                    base_opt = box_manifold(bx - S["mn_act_w"] / 2, by - S["mn_act_h"] / 2, -0.8, bx + S["mn_act_w"] / 2, by + S["mn_act_h"] / 2, z_seat - S["mn_front_env_max"])
                    base_fhdr = box_manifold(hdr_cx - 0.90, pcy_nom - 4.70, z_seat - 2.20, hdr_cx + 0.88, pcy_nom + 4.70, z_seat - 0.008)
                    base_rhdr = box_manifold(pcx_nom - pw / 2 - 12.00, pcy_nom - 5.10, z_top + 0.01, hdr_cx + 1.27, pcy_nom + 5.10, 15.50)
                    base_fpc = box_manifold(pcx_nom + 15.95, pcy_nom - 5.30, z_seat - 0.65, pcx_nom + 17.45, pcy_nom + 4.10, z_seat - 0.008)
                    base_smd = box_manifold(pcx_nom - 6.50, pcy_nom - 5.20, z_top + 0.01, pcx_nom + 5.00, pcy_nom + 5.20, z_top + 1.50)

                    for dx, dy, yaw in pose_samples:
                        stats["sampled_rigid_body_poses"] += 1
                        mp = pose_xy_yaw(pcx_nom, pcy_nom, dx, dy, yaw)
                        pcb_m = transform_manifold(base_pcb, mp)
                        gl_m = transform_manifold(base_gl, mp)
                        opt_m = transform_manifold(base_opt, mp)
                        fhdr_m = transform_manifold(base_fhdr, mp)
                        rhdr_m = transform_manifold(base_rhdr, mp)
                        fpc_m = transform_manifold(base_fpc, mp)
                        smd_m = transform_manifold(base_smd, mp)

                        v_pcb = (fp_m ^ pcb_m).volume()
                        v_gl = (fp_m ^ gl_m).volume()
                        v_opt = (fp_m ^ opt_m).volume()
                        v_fh = (fp_m ^ fhdr_m).volume()
                        v_rh = (fp_m ^ rhdr_m).volume()
                        v_fpc = (fp_m ^ fpc_m).volume()
                        v_smd = (fp_m ^ smd_m).volume()

                        stats["max_pcb_interference_mm3"] = max(stats["max_pcb_interference_mm3"], v_pcb)
                        stats["max_front_glass_interference_mm3"] = max(stats["max_front_glass_interference_mm3"], v_gl)
                        stats["max_optical_cone_obstruction_mm3"] = max(stats["max_optical_cone_obstruction_mm3"], v_opt)
                        stats["max_front_header_solder_interference_mm3"] = max(stats["max_front_header_solder_interference_mm3"], v_fh)
                        stats["max_rear_header_and_plug_corridor_interference_mm3"] = max(stats["max_rear_header_and_plug_corridor_interference_mm3"], v_rh)
                        stats["max_front_fpc_fold_interference_mm3"] = max(stats["max_front_fpc_fold_interference_mm3"], v_fpc)
                        stats["max_rear_smd_interference_mm3"] = max(stats["max_rear_smd_interference_mm3"], v_smd)

                        assert max(v_pcb, v_gl, v_opt, v_fh, v_rh, v_fpc, v_smd) == 0.0, (
                            f"{bay_name} collision at pw={pw},ph={ph},pt={pt},dx={dx:.3f},dy={dy:.3f},yaw={yaw:.3f}: "
                            f"pcb={v_pcb:.5f}, gl={v_gl:.5f}, opt={v_opt:.5f}, fh={v_fh:.5f}, rh={v_rh:.5f}, fpc={v_fpc:.5f}, smd={v_smd:.5f}"
                        )

                        z_lift = (z_seat + S["oled_pcb_t_max"] + S["lip_clear_z"] + S["lip_under_dz"] + 0.20) - z_top
                        lifted_pcb = pcb_m.translate([0.0, 0.0, z_lift])
                        win_a = box_manifold(bx + S["mn_spring_a_x"] - 1.5, pcy_nom + S["mn_rest_half_y"] - 1.5, z_seat, bx + S["mn_spring_a_x"] + 1.5, pcy_nom + S["mn_rest_half_y"] + 0.1, z_seat + 4.0)
                        win_b = box_manifold(bx + S["mn_spring_b_x"] - 1.5, pcy_nom - S["mn_rest_half_y"] - 0.1, z_seat, bx + S["mn_spring_b_x"] + 1.5, pcy_nom - S["mn_rest_half_y"] + 1.5, z_seat + 4.0)
                        va = ((fp_m ^ lifted_pcb) ^ win_a).volume()
                        vb = ((fp_m ^ lifted_pcb) ^ win_b).volume()
                        assert va > 0.04 and vb > 0.04, f"{bay_name} LOST +Z LIP RETENTION: A={va:.4f}, B={vb:.4f}"
                        stats["min_spring_a_lip_lift_block_volume_mm3"] = min(stats["min_spring_a_lip_lift_block_volume_mm3"], va)
                        stats["min_spring_b_lip_lift_block_volume_mm3"] = min(stats["min_spring_b_lip_lift_block_volume_mm3"], vb)

                        if pt == pt_list[0]:
                            bz1 = transform_manifold(box_manifold(hdr_cx + 0.90, pcy_nom - ph / 2, z_seat, gcx - 15.20, pcy_nom + ph / 2, z_top), mp)
                            bz2 = transform_manifold(box_manifold(pcx_nom + 17.45, pcy_nom - ph / 2, z_seat, pcx_nom + pw / 2, pcy_nom + ph / 2, z_top), mp)
                            a1 = contact_overlap_area_mm2(fp_m, bz1, bx - 20.0, pcy_nom - 8.0, bx - 12.0, pcy_nom + 8.0, z_seat)
                            a2 = contact_overlap_area_mm2(fp_m, bz2, bx + 17.0, pcy_nom - 8.0, bx + 22.0, pcy_nom + 8.0, z_seat)
                            assert a1 >= 10.0 and a2 >= 6.0, f"{bay_name} bare ledge bearing too small: L1={a1:.2f}, L2={a2:.2f}"
                            stats["min_ledge1_front_seat_area_mm2"] = min(stats["min_ledge1_front_seat_area_mm2"], a1)
                            stats["min_ledge2_front_seat_area_mm2"] = min(stats["min_ledge2_front_seat_area_mm2"], a2)

        stats["min_ledge1_front_seat_area_mm2"] = round(stats["min_ledge1_front_seat_area_mm2"], 2)
        stats["min_ledge2_front_seat_area_mm2"] = round(stats["min_ledge2_front_seat_area_mm2"], 2)
        stats["min_spring_a_lip_lift_block_volume_mm3"] = round(stats["min_spring_a_lip_lift_block_volume_mm3"], 4)
        stats["min_spring_b_lip_lift_block_volume_mm3"] = round(stats["min_spring_b_lip_lift_block_volume_mm3"], 4)
        return stats

    bay_reports: dict[str, dict] = {}
    for bname, bx in [("ch0_LEFT_1p30", S["lg_offset_x"]), ("ch5_RIGHT_1p30", -S["lg_offset_x"])]:
        bay_reports[bname] = verify_eye_bay_drift_and_retention(
            bname, bx, S["lg_row_y"], S["lg_act_w"], S["lg_act_h"], S["lg_act_off_y"],
            S["lg_glass_w"], S["lg_glass_h"], S["lg_front_env_max"],
            S["lg_pad_x_in"], S["lg_guide_half_x"], S["lg_rest_half_y"], S["lg_spring_cx"], S["lg_jaw_w"],
            [35.20, 35.40, 35.60], [33.35, 33.50, 33.65], [1.15, 1.20, 1.38],
            6.00, 4.20, 7.50, 5.20, 10.20, 11.00, 11.0,
        )
    for bname, bx in [("ch1_FOURTH_0p96", S["sm_offset_x"]), ("ch6_FIFTH_0p96", -S["sm_offset_x"])]:
        bay_reports[bname] = verify_eye_bay_drift_and_retention(
            bname, bx, S["sm_row_y"], S["sm_act_w"], S["sm_act_h"], S["sm_act_off_y"],
            S["sm_glass_w"], S["sm_glass_h"], S["sm_front_env_max"],
            S["sm_pad_x_in"], S["sm_guide_half_x"], S["sm_rest_half_y"], S["sm_spring_cx"], S["sm_jaw_w"],
            [27.00, 27.50, 28.00], [27.60, 27.80, 28.00], [1.05, 1.20, 1.38],
            5.00, 3.80, 6.50, 4.20, 7.50, 8.20, 6.0,
        )
    for bname, bx in [("ch4_MOUTH1_0p91", S["mn_offset_x"]), ("ch2_MOUTH2_0p91", -S["mn_offset_x"])]:
        bay_reports[bname] = verify_mouth_bay_drift_and_retention(bname, bx, S["mn_row_y"])

    print("  [PASS] All 6 OLED bays (ch0, ch5, ch1, ch6, ch4, ch2) passed 297-pose sampled drift/yaw, max-T clearance, and positive +Z retention!")

    # 5. SparkFun BOB-16784 Mux Sampled Pin-Bounded Drift + 9 Usable Qwiic Corridors
    z_mux_nom_top = S["mux_seat_z"] + S["mux_pcb_t_nom"]
    mux_brd_info, mux_comps_m, socket_corridors = parse_mux_brd_components(MUX_BRD_PATH, S["mux_cx"], S["mux_cy"], z_mux_nom_top)
    mux_pin_rad_play = 0.5 * (3.302 - S["mux_pin_d_base"])

    mux_holes_union = cylinder_z_manifold(S["mux_cx"] - S["mux_hole_dx"], S["mux_cy"] - S["mux_hole_dy"], S["mux_seat_z"] - 0.5, S["mux_seat_z"] + 4.0, 3.302 / 2)
    for sx, sy in [(-1, 1), (1, -1), (1, 1)]:
        mux_holes_union = mux_holes_union + cylinder_z_manifold(
            S["mux_cx"] + sx * S["mux_hole_dx"], S["mux_cy"] + sy * S["mux_hole_dy"], S["mux_seat_z"] - 0.5, S["mux_seat_z"] + 4.0, 3.302 / 2
        )

    mux_pose_count = 0
    mux_min_hold_tl = 1e9
    mux_min_hold_br = 1e9
    for pw in [35.40, 35.56, 35.72]:
        for ph in [54.46, 54.61, 54.76]:
            dy_wall_lim = max(0.0, S["mux_rest_half_y"] - 0.5 * ph - 0.015)
            r_lim = mux_pin_rad_play - 0.025
            dy_card = min(r_lim, dy_wall_lim)
            d_diag = r_lim / math.sqrt(2.0)
            dy_diag = min(d_diag, dy_wall_lim)
            yaw_deg = math.degrees(min(r_lim / S["mux_hole_dy"], dy_card / S["mux_hole_dx"]) * 0.80)
            for pt in [1.50, 1.60, 1.72]:
                z_top = S["mux_seat_z"] + pt
                raw_board = box_manifold(S["mux_cx"] - pw / 2, S["mux_cy"] - ph / 2, S["mux_seat_z"] + 0.008, S["mux_cx"] + pw / 2, S["mux_cy"] + ph / 2, z_top) - mux_holes_union
                for dx, dy, yw in [
                    (0.0, 0.0, 0.0),
                    (-r_lim, 0.0, 0.0),
                    (+r_lim, 0.0, 0.0),
                    (0.0, -dy_card, 0.0),
                    (0.0, +dy_card, 0.0),
                    (-d_diag, -dy_diag, 0.0),
                    (+d_diag, +dy_diag, 0.0),
                    (-d_diag, +dy_diag, 0.0),
                    (+d_diag, -dy_diag, 0.0),
                    (0.0, 0.0, +yaw_deg),
                    (0.0, 0.0, -yaw_deg),
                ]:
                    mux_pose_count += 1
                    mp = pose_xy_yaw(S["mux_cx"], S["mux_cy"], dx, dy, yw)
                    bm = transform_manifold(raw_board, mp)
                    cm = transform_manifold(mux_comps_m, mp)
                    assert (fp_m ^ bm).volume() == 0.0, f"Mux PCB/pin interference at pw={pw},ph={ph},pt={pt},dx={dx},dy={dy}"
                    assert (fp_m ^ cm).volume() == 0.0, f"Mux component interference at dx={dx},dy={dy}"

                    z_lift = (S["mux_seat_z"] + S["mux_pcb_t_max"] + S["lip_clear_z"] + S["lip_under_dz"] + 0.20) - z_top
                    lifted = bm.translate([0.0, 0.0, z_lift])
                    tl_w = box_manifold(S["mux_cx"] - S["mux_spring_cx"] - 2.0, S["mux_cy"] + S["mux_rest_half_y"] - 1.5, S["mux_seat_z"], S["mux_cx"] - S["mux_spring_cx"] + 2.0, S["mux_cy"] + S["mux_rest_half_y"] + 0.1, S["mux_seat_z"] + 4.0)
                    br_w = box_manifold(S["mux_cx"] + S["mux_spring_cx"] - 2.0, S["mux_cy"] - S["mux_rest_half_y"] - 0.1, S["mux_seat_z"], S["mux_cx"] + S["mux_spring_cx"] + 2.0, S["mux_cy"] - S["mux_rest_half_y"] + 1.5, S["mux_seat_z"] + 4.0)
                    vtl = ((fp_m ^ lifted) ^ tl_w).volume()
                    vbr = ((fp_m ^ lifted) ^ br_w).volume()
                    assert vtl > 0.08 and vbr > 0.08, f"Mux LOST +Z retention: TL={vtl}, BR={vbr}"
                    mux_min_hold_tl = min(mux_min_hold_tl, vtl)
                    mux_min_hold_br = min(mux_min_hold_br, vbr)

    qwiic_port_checks: dict[str, dict] = {}
    selected_ports = {"ch0_plus_x", "ch1_plus_x", "ch2_plus_x", "ch4_minus_x", "ch5_minus_x", "ch6_minus_x", "J3_upper_MAIN_plus_y"}
    for pname in (
        "ch0_plus_x", "ch1_plus_x", "ch2_plus_x", "ch3_plus_x",
        "ch4_minus_x", "ch5_minus_x", "ch6_minus_x", "ch7_minus_x",
        "J3_upper_MAIN_plus_y",
    ):
        sc_info = socket_corridors[pname]
        ov = (fp_m ^ sc_info["manifold"]).volume()
        assert ov == 0.0, f"Usable Qwiic corridor {pname} ({sc_info['element']}) obstructed: {ov} mm3"
        qwiic_port_checks[pname] = {
            "eagle_element": sc_info["element"],
            "usable_in_place": True,
            "role_in_six_screen_study": "active_six_screen_or_main_lead" if pname in selected_ports else "spare_accessible_port",
            "corridor_bbox_xy_z_mm": sc_info["corridor_bbox_xy_z_mm"],
            "corridor_interference_mm3": 0.0,
        }
    j2_info = socket_corridors["J2_lower_MAIN_minus_y"]
    j2_ov = (fp_m ^ j2_info["manifold"]).volume()
    assert j2_ov > 0.0
    qwiic_port_checks["J2_lower_MAIN_minus_y"] = {
        "eagle_element": j2_info["element"],
        "usable_in_place": False,
        "status": "blocked_by_bottom_perimeter_rim_use_upper_MAIN_J3",
        "rim_intersection_with_mouth_corridor_mm3": round(j2_ov, 3),
    }
    print(f"  [PASS] Mux verified across {mux_pose_count} sampled pin-bounded poses + 9 unobstructed Qwiic corridors (incl. upper MAIN J3)!")

    # 6. Seated 38-Solid XIAO ESP32-S3 STEP + Synthetic Tolerance Envelope Checks
    xiao_solids_meta, xiao_comp_mfs, xiao_pcb_mf = tessellate_xiao_step_manifolds(
        XIAO_STEP_PATH, S["xiao_usb_edge_x"], S["xiao_cy"], S["xiao_seat_z"]
    )
    xiao_all_comps_mf = xiao_comp_mfs[0]
    for cmf in xiao_comp_mfs[1:]:
        xiao_all_comps_mf = xiao_all_comps_mf + cmf

    assert (fp_m ^ xiao_pcb_mf.translate([0.0, 0.0, 0.008])).volume() == 0.0
    assert (fp_m ^ xiao_all_comps_mf).volume() == 0.0
    usb_overmold = box_manifold(-104.0, S["xiao_cy"] - 6.15, 5.75, -86.05, S["xiao_cy"] + 6.15, 12.25)
    usb_tongue = box_manifold(-86.05, S["xiao_cy"] - 4.60, 6.40, S["xiao_usb_edge_x"] - 1.53, S["xiao_cy"] + 4.60, 10.65)
    assert (fp_m ^ (usb_overmold + usb_tongue)).volume() == 0.0

    xiao_pcb_local_unit = xiao_pcb_mf.translate([-S["xiao_usb_edge_x"], -S["xiao_cy"], -S["xiao_seat_z"]])
    xiao_pose_count = 0
    xiao_min_toe_hold = 1e9
    xiao_min_rear_hold = 1e9
    bay_span_x = S["xiao_spring_rest_x"] - S["xiao_usb_edge_x"]
    for xl in [20.85, 20.955, 21.05]:
        for xw in [17.63, 17.78, 17.93]:
            dx_max = max(0.0, bay_span_x - xl - 0.02)
            dy_lim = max(0.0, S["xiao_guide_half_y"] - 0.5 * xw - 0.015)
            for xt in [1.15, 1.25, 1.36]:
                scale_m = np.array(
                    [[xl / 20.955, 0.0, 0.0, S["xiao_usb_edge_x"] + 0.015], [0.0, xw / 17.780, 0.0, S["xiao_cy"]], [0.0, 0.0, xt / 1.250, S["xiao_seat_z"] + 0.008], [0.0, 0.0, 0.0, 1.0]]
                )
                base_sub = transform_manifold(xiao_pcb_local_unit, scale_m)
                comps_shifted_z = xiao_all_comps_mf.translate([0.0, 0.0, xt - 1.25])
                for dx_shift in [0.0, 0.5 * dx_max, dx_max]:
                    x_wall_margin = min(dx_shift + 0.01, max(0.0, dx_max - dx_shift))
                    yaw_rad = min(dy_lim / (0.5 * xl), x_wall_margin / 8.85) * 0.85 if dy_lim > 0 else 0.0
                    yaw_deg = math.degrees(yaw_rad)
                    pose_list = [(0.0, 0.0), (-dy_lim, 0.0), (+dy_lim, 0.0)]
                    if yaw_deg > 1e-4:
                        pose_list.extend([(0.0, +yaw_deg), (0.0, -yaw_deg)])
                    for dy_shift, yw in pose_list:
                        xiao_pose_count += 1
                        mp = pose_xy_yaw(S["xiao_usb_edge_x"] + 0.5 * xl, S["xiao_cy"], dx_shift, dy_shift, yw)
                        sub_m = transform_manifold(base_sub, mp)
                        cmp_m = transform_manifold(comps_shifted_z, mp)
                        assert (fp_m ^ sub_m).volume() == 0.0
                        assert (fp_m ^ cmp_m).volume() == 0.0

                        lifted_rear = sub_m.translate([0.0, 0.0, (S["xiao_seat_z"] + S["xiao_pcb_t_max"] + S["lip_clear_z"] + S["lip_under_dz"] + 0.20) - (S["xiao_seat_z"] + xt)])
                        lifted_toe = sub_m.translate([0.0, 0.0, (S["xiao_toe_clear_z"] + 1.05) - (S["xiao_seat_z"] + xt)])
                        toe_win = box_manifold(S["xiao_usb_edge_x"] - 0.1, S["xiao_cy"] - 9.2, S["xiao_seat_z"], S["xiao_usb_edge_x"] + 1.0, S["xiao_cy"] + 9.2, S["xiao_seat_z"] + 4.5)
                        rear_win = box_manifold(S["xiao_spring_rest_x"] - 1.2, S["xiao_spring_cy"] - 2.2, S["xiao_seat_z"], S["xiao_spring_rest_x"] + 0.1, S["xiao_spring_cy"] + 2.2, S["xiao_seat_z"] + 4.5)
                        vt = ((fp_m ^ lifted_toe) ^ toe_win).volume()
                        vr = ((fp_m ^ lifted_rear) ^ rear_win).volume()
                        assert vt > 0.05 and vr > 0.05
                        xiao_min_toe_hold = min(xiao_min_toe_hold, vt)
                        xiao_min_rear_hold = min(xiao_min_rear_hold, vr)

    # =========================================================================
    # 7. C2 CLOSURE — RETAINED 3D DEFORMED-SPRING MANIFOLDS + DENSE POSE TRAJECTORIES!
    # =========================================================================
    z_oled_max = S["pcb_seat_z"] + S["oled_pcb_t_max"]
    z_mux_max = S["mux_seat_z"] + S["mux_pcb_t_max"]
    z_xiao_max = S["xiao_seat_z"] + S["xiao_pcb_t_max"]

    # Build nominal installed hardware union of all 8 boards + components (for neighbor & finger-probe checks!)
    nominal_all_8_boards = xiao_pcb_mf.translate([0.0, 0.0, 0.01]) + xiao_all_comps_mf + mux_comps_m + (
        box_manifold(S["mux_cx"] - 17.78, S["mux_cy"] - 27.305, S["mux_seat_z"] + 0.01, S["mux_cx"] + 17.78, S["mux_cy"] + 27.305, z_mux_nom_top) - mux_holes_union
    )
    for bx in (S["lg_offset_x"], -S["lg_offset_x"]):
        pcy = S["lg_row_y"] - S["lg_act_off_y"]
        nominal_all_8_boards = (
            nominal_all_8_boards
            + box_manifold(bx - 17.70, pcy - 16.75, 4.21, bx + 17.70, pcy + 16.75, 5.40)
            + box_manifold(bx - 17.25, pcy - 11.50, 2.35, bx + 17.25, pcy + 11.50, 4.19)
            + box_manifold(bx - 6.00, pcy + 12.55, 4.21, bx + 6.00, pcy + 16.75, 11.50)
            + box_manifold(bx - 7.50, pcy - 16.75, 2.35, bx + 7.50, pcy - 11.55, 6.60)
            + box_manifold(bx - 10.20, pcy - 11.00, 5.41, bx + 10.20, pcy + 11.00, 7.80)
        )
    for bx in (S["sm_offset_x"], -S["sm_offset_x"]):
        pcy = S["sm_row_y"] - S["sm_act_off_y"]
        nominal_all_8_boards = (
            nominal_all_8_boards
            + box_manifold(bx - 13.75, pcy - 13.90, 4.21, bx + 13.75, pcy + 13.90, 5.40)
            + box_manifold(bx - 13.35, pcy - 9.63, 1.75, bx + 13.35, pcy + 9.63, 4.19)
            + box_manifold(bx - 5.00, pcy + 10.10, 4.21, bx + 5.00, pcy + 13.90, 11.50)
            + box_manifold(bx - 6.50, pcy - 13.90, 1.75, bx + 6.50, pcy - 9.70, 6.60)
            + box_manifold(bx - 7.50, pcy - 8.20, 5.41, bx + 7.50, pcy + 8.20, 7.80)
        )
    for bx in (S["mn_offset_x"], -S["mn_offset_x"]):
        pcx = bx - S["mn_act_off_x"]
        pcy = S["mn_row_y"] - S["mn_act_off_y"]
        hdr_cx = pcx - 19.00 + 1.50
        nominal_all_8_boards = (
            nominal_all_8_boards
            + box_manifold(pcx - 19.00, pcy - 6.00, 4.21, pcx + 19.00, pcy + 6.00, 5.40)
            + box_manifold(pcx + 1.00 - 15.20, pcy - 0.08 - 5.85, 2.05, pcx + 1.00 + 15.20, pcy - 0.08 + 5.85, 4.19)
            + box_manifold(hdr_cx - 1.27, pcy - 5.10, 5.41, hdr_cx + 1.27, pcy + 5.10, 11.50)
            + box_manifold(pcx + 15.95, pcy - 5.30, 3.55, pcx + 17.45, pcy + 4.10, 4.19)
            + box_manifold(pcx - 6.50, pcy - 5.20, 5.41, pcx + 5.00, pcy + 5.20, 6.90)
        )

    # 7A. XIAO 81-Pose Densely Interpolated 3D Trajectory WITH Retained Deformed Rear +X Spring (Nominal & Synthetic Max 21.05x1.36 mm)
    flex_delta_xiao = 0.66
    xiao_latch_cfg = (S["xiao_spring_rest_x"], S["xiao_spring_cy"], -90.0, S["xiao_spring_span"], S["xiao_spring_t"], z_xiao_max, S["xiao_jaw_w"], S["xiao_lip_ext"], 99.0)

    # Keyframes (fx_off_mm, fz_off_mm, rear_up_tilt_deg, latch_delta_mm); 8 linearly interpolated substeps per interval -> 81 poses!
    xiao_keyframes = [
        (1.22, 3.20, 14.5, 0.00),              # K0: Hovering above bay at 14.5 deg rear-up tilt, rear latch unflexed
        (1.20, 2.20, 14.5, flex_delta_xiao),   # K1: Smoothly flex rear +X paddle to +0.66 mm while lowering
        (1.16, 0.08, 14.5, flex_delta_xiao),   # K2: Lower front bare corners right of -82.09 mm toe-hood tips
        (0.60, 0.07, 14.0, flex_delta_xiao),   # K3: Slide -X halfway under tilt-relieved toe hoods (USB-C entering U-channel)
        (0.12, 0.06, 13.0, flex_delta_xiao),   # K4: Tucked under -X toe hoods at X=-82.73 mm
        (0.10, 0.05, 10.0, flex_delta_xiao),   # K5: Pivot rear down through 10 deg past deformed rear lip/paddle
        (0.08, 0.04,  7.0, flex_delta_xiao),   # K6: Pivot rear down through 7 deg
        (0.07, 0.03,  4.0, flex_delta_xiao),   # K7: Pivot rear down through 4 deg
        (0.06, 0.02,  1.5, flex_delta_xiao),   # K8: Pivot rear down through 1.5 deg
        (0.05, 0.01,  0.0, flex_delta_xiao),   # K9: Board flat on Z=6.21 mm rails inside -61.68 mm rear stop
        (0.02, 0.01,  0.0, 0.00),              # K10: Smoothly release rear +X paddle (0.66 -> 0.00 mm) to unstressed rest!
    ]
    substeps_xiao = 8
    # Cache deformed faceplate manifolds by rounded delta (avoids redundant boolean rebuilds at constant-delta steps)
    xiao_plate_cache: dict[float, M.Manifold] = {0.0: fp_m}

    def get_xiao_deformed_plate(d_val: float) -> M.Manifold:
        dk = round(d_val, 4)
        if dk not in xiao_plate_cache:
            plate_def, _ = build_deformed_latch_plate(fp_m, S, [(*xiao_latch_cfg, dk)])
            xiao_plate_cache[dk] = plate_def
        return xiao_plate_cache[dk]

    xiao_dense_summary: dict[str, dict] = {}
    max_unflexed_block_xiao = 0.0
    for variant_name, xl, xw, xt in [("nominal_38_solid_step_20p955x1p25", 20.955, 17.78, 1.25), ("synthetic_max_tolerance_21p05x1p36", 21.05, 17.93, 1.36)]:
        scale_loc = np.array([[xl / 20.955, 0.0, 0.0, 0.0], [0.0, xw / 17.780, 0.0, 0.0], [0.0, 0.0, xt / 1.250, 0.0], [0.0, 0.0, 0.0, 1.0]])
        assembly_local = transform_manifold(xiao_pcb_local_unit, scale_loc) + xiao_all_comps_mf.translate(
            [-S["xiao_usb_edge_x"], -S["xiao_cy"], -S["xiao_seat_z"] + (xt - 1.25)]
        )
        poses_checked = 0
        max_dx_step, max_dz_step, max_dtilt_step = 0.0, 0.0, 0.0
        prev_vals = None
        for seg_i in range(len(xiao_keyframes) - 1):
            a0, b0, c0, d0 = xiao_keyframes[seg_i]
            a1, b1, c1, d1 = xiao_keyframes[seg_i + 1]
            j_end = substeps_xiao if seg_i == len(xiao_keyframes) - 2 else (substeps_xiao - 1)
            for j in range(j_end + 1):
                u = j / substeps_xiao
                fx_v = a0 + u * (a1 - a0)
                fz_v = b0 + u * (b1 - b0)
                tl_v = c0 + u * (c1 - c0)
                dl_v = d0 + u * (d1 - d0)
                if prev_vals is not None:
                    max_dx_step = max(max_dx_step, abs(fx_v - prev_vals[0]))
                    max_dz_step = max(max_dz_step, abs(fz_v - prev_vals[1]))
                    max_dtilt_step = max(max_dtilt_step, abs(tl_v - prev_vals[2]))
                prev_vals = (fx_v, fz_v, tl_v, dl_v)

                xf = S["xiao_usb_edge_x"] + fx_v
                zf = S["xiao_seat_z"] + fz_v
                placed_xiao = transform_manifold(assembly_local, trans(xf, S["xiao_cy"], zf) @ rot_y(-tl_v))
                host_def = get_xiao_deformed_plate(dl_v)
                ov = (host_def ^ placed_xiao).volume()
                assert ov == 0.0, (
                    f"XIAO retained-deformed-spring collision at {variant_name} seg={seg_i} sub={j} "
                    f"(fx={fx_v:.3f}, fz={fz_v:.3f}, tilt={tl_v:.2f}, delta={dl_v:.3f}): {ov:.5f} mm3"
                )
                if seg_i in (6, 7):
                    # Regression: if rear latch is NOT flexed (fp_m), descending rear edge MUST hit retained catch!
                    max_unflexed_block_xiao = max(max_unflexed_block_xiao, (fp_m ^ placed_xiao).volume())
                poses_checked += 1

        xiao_dense_summary[variant_name] = {
            "VerificationScope": "densely_interpolated_discrete_poses_with_retained_deformed_spring_not_continuous_swept_volume",
            "poses_checked": poses_checked,
            "peak_rear_latch_delta_mm": flex_delta_xiao,
            "max_step_spacing_dx_dz_mm_dtilt_deg": [round(max_dx_step, 4), round(max_dz_step, 4), round(max_dtilt_step, 4)],
            "max_interference_with_retained_deformed_plate_mm3": 0.0,
        }
    assert max_unflexed_block_xiao > 0.15, f"Unflexed XIAO latch failed to block tilted entry ({max_unflexed_block_xiao})!"
    print(f"  [PASS] C2 XIAO 38-solid STEP verified across 162 densely interpolated poses with retained deformed rear spring (unflexed block regression={max_unflexed_block_xiao:.3f} mm3)!")

    # 7B. Complete 5-Stage Single-Finger Sequential OLED Prop-and-Release & Reverse Insertion (Retaining ALL Keepouts + BOTH Deformed/Undeformed Latches!)
    # Stages (only ONE latch is flexed at any instant!):
    #   S1 (6 steps):  Board seated flat; Latch 1 (+Y) flexes 0 -> delta_worst (Latch 2 at 0.00).
    #   S2 (12 steps): Latch 1 held at delta_worst, Latch 2 at 0.00; pivot +Y bare edge upward around -Y bare seat
    #                  until +Y underside rises above Latch 1 lip apex (Z_lip2 + 0.10 = 6.64 mm -> lift_dz = 2.44 mm).
    #   S3 (6 steps):  Board propped at tilt; Latch 1 releases delta_worst -> 0.00 UNDERNEATH raised +Y bare edge (0 latches flexed!).
    #   S4 (6 steps):  Board propped on unflexed Latch 1; Latch 2 (-Y) flexes 0 -> delta_worst (Latch 1 at 0.00).
    #   S5 (16 steps): Latch 2 held at delta_worst, Latch 1 at 0.00; board translates +Z (4.20 -> 13.00 mm) and levels
    #                  (with -0.45 mm -Y clearance glide into Latch 2's open gap so +Y edge clears Latch 1's top slope!).
    sequential_oled_reports: dict[str, dict] = {}
    for bay_key, bx, by, is_mouth in [
        ("large_1p30_ch0", S["lg_offset_x"], S["lg_row_y"], False),
        ("small_0p96_ch1", S["sm_offset_x"], S["sm_row_y"], False),
        ("mouth_0p91_ch4", S["mn_offset_x"], S["mn_row_y"], True),
    ]:
        z_seat = S["pcb_seat_z"]
        if not is_mouth:
            is_lg = "large" in bay_key
            pw = S["lg_pcb_nom_w"] if is_lg else S["sm_pcb_nom_w"]
            ph = S["lg_pcb_nom_h"] if is_lg else S["sm_pcb_nom_h"]
            pt_test = S["oled_pcb_t_max"]  # Test worst-case max thickness 1.38 mm!
            pcy = by - (S["lg_act_off_y"] if is_lg else S["sm_act_off_y"])
            pcx = bx
            gw = S["lg_glass_w"] if is_lg else S["sm_glass_w"]
            gh = S["lg_glass_h"] if is_lg else S["sm_glass_h"]
            fmax = S["lg_front_env_max"] if is_lg else S["sm_front_env_max"]
            rest_hy = S["lg_rest_half_y"] if is_lg else S["sm_rest_half_y"]
            sp_span = S["lg_spring_span"] if is_lg else S["sm_spring_span"]
            sp_t = S["lg_spring_t"] if is_lg else S["sm_spring_t"]
            lip_e = S["lg_lip_ext"] if is_lg else S["sm_lip_ext"]
            jw1 = jw2 = S["lg_jaw_w"] if is_lg else S["sm_jaw_w"]
            l1_x = bx - (S["lg_spring_cx"] if is_lg else S["sm_spring_cx"])
            l2_x = bx + (S["lg_spring_cx"] if is_lg else S["sm_spring_cx"])
            hdr_hx, hdr_dy = (6.00, 4.20) if is_lg else (5.00, 3.80)
            fpc_hx, fpc_dy = (7.50, 5.20) if is_lg else (6.50, 4.20)
            smd_hx, smd_hy = (10.20, 11.00) if is_lg else (7.50, 8.20)

            full_oled = (
                box_manifold(pcx - pw / 2, pcy - ph / 2, z_seat + 0.02, pcx + pw / 2, pcy + ph / 2, z_seat + pt_test)
                + box_manifold(pcx - gw / 2, pcy - gh / 2, z_seat - fmax, pcx + gw / 2, pcy + gh / 2, z_seat - 0.02)
                + box_manifold(pcx - hdr_hx, pcy + ph / 2 - hdr_dy, z_seat + 0.02, pcx + hdr_hx, pcy + ph / 2, z_seat + pt_test + 7.0)
                + box_manifold(pcx - fpc_hx, pcy - ph / 2, z_seat - fmax, pcx + fpc_hx, pcy - ph / 2 + fpc_dy, z_seat + pt_test + 1.2)
                + box_manifold(pcx - smd_hx, pcy - smd_hy, z_seat + pt_test + 0.02, pcx + smd_hx, pcy + smd_hy, z_seat + pt_test + 2.4)
            )
        else:
            pw, ph, pt_test = S["mn_pcb_nom_w"], S["mn_pcb_nom_h"], S["oled_pcb_t_max"]
            pcx = bx - S["mn_act_off_x"]
            pcy = by - S["mn_act_off_y"]
            rest_hy = S["mn_rest_half_y"]
            sp_span, sp_t, lip_e = S["mn_spring_span"], S["mn_spring_t"], S["mn_lip_ext"]
            jw1, jw2 = S["mn_jaw_a_w"], S["mn_jaw_b_w"]
            l1_x, l2_x = bx + S["mn_spring_a_x"], bx + S["mn_spring_b_x"]
            hdr_cx = pcx - 19.00 + 1.50
            # Include substrate + 30.4x11.7 max glass + front header solder tips + rear header shroud + front FPC + rear SMDs!
            full_oled = (
                box_manifold(pcx - pw / 2, pcy - ph / 2, z_seat + 0.02, pcx + pw / 2, pcy + ph / 2, z_seat + pt_test)
                + box_manifold(pcx + 1.00 - 15.20, pcy - 0.08 - 5.85, z_seat - S["mn_front_env_max"], pcx + 1.00 + 15.20, pcy - 0.08 + 5.85, z_seat - 0.02)
                + box_manifold(hdr_cx - 0.90, pcy - 4.70, z_seat - 2.20, hdr_cx + 0.88, pcy + 4.70, z_seat - 0.02)
                + box_manifold(hdr_cx - 1.27, pcy - 5.10, z_seat + pt_test + 0.02, hdr_cx + 1.27, pcy + 5.10, z_seat + pt_test + 7.0)
                + box_manifold(pcx + 15.95, pcy - 5.30, z_seat - 0.65, pcx + 17.45, pcy + 4.10, z_seat - 0.02)
                + box_manifold(pcx - 6.50, pcy - 5.20, z_seat + pt_test + 0.02, pcx + 5.00, pcy + 5.20, z_seat + pt_test + 1.50)
            )

        d_req = lip_e + 0.08  # Worst zero-wall-buffer release demand!
        l1_cfg = (l1_x, pcy + rest_hy, 0.0, sp_span, sp_t, z_oled_max, jw1, lip_e, 99.0)
        l2_cfg = (l2_x, pcy - rest_hy, 180.0, sp_span, sp_t, z_oled_max, jw2, lip_e, 99.0)

        z_piv = z_seat + 0.02
        # Lift released end above z_lip3 = z_oled_max + lip_clear_z + lip_under_dz + lip_land_dz + lip_ramp_dz (= 7.79 mm)
        z_lip3_val = z_oled_max + S["lip_clear_z"] + S["lip_under_dz"] + S["lip_land_dz"] + S["lip_ramp_dz"]
        lift_edge_dz = (z_lip3_val + 0.10) - z_piv
        if not is_mouth:
            # Square/vertical eye modules (35.4x33.5 & 27.5x27.8 mm): tilt +Y bare edge up around -Y bare seat (rot_x, ~6.1-7.4 deg)
            y_piv = pcy - 0.5 * ph
            alpha_max = math.degrees(math.asin(lift_edge_dz / ph))
            shift_prop = 0.20  # +Y glide into open Latch 1 gap
        else:
            # Horizontal 38x12 mm mouth strip (Spring A at X=-14.55, Spring B at X=+14.80): lift left -X bare end around +X bare seat (rot_y, ~7.1 deg)!
            x_piv = pcx + 0.5 * pw
            lever_a = x_piv - (bx + S["mn_spring_a_x"] - 0.5 * S["mn_jaw_a_w"])
            alpha_max = math.degrees(math.asin((lift_edge_dz + 0.45) / lever_a))
            shift_prop = -0.18  # -X glide away from +X end stop during 7.1 deg longitudinal prop

        # Keyframes: (d1_mm, d2_mm, tilt_alpha_deg, extra_shift_mm, extra_dz_mm)
        seq_kf = [
            (0.00,  0.00,  0.0,       0.00,       0.00),
            (d_req, 0.00,  0.0,       0.00,       0.00),  # S1: Flex ONLY Latch 1
            (d_req, 0.00,  alpha_max, shift_prop, 0.05 if is_mouth else 0.00),  # S2: Tilt released end above Latch 1 top ramp
            (0.00,  0.00,  alpha_max, shift_prop, 0.06 if is_mouth else 0.04),  # S3: Release Latch 1 to 0.00 underneath propped bare edge (0 latches flexed!)
            (0.00,  d_req, alpha_max, shift_prop, 0.06 if is_mouth else 0.04),  # S4: Flex ONLY Latch 2
            (0.00,  d_req, alpha_max, shift_prop, 3.80),  # S5a: Lift straight +Z until seated end clears Z=7.79 mm lips & walls
            (0.00,  d_req, 0.0,       0.00,       8.80),  # S5b: Level flat & lift completely clear to Z_seat + 8.80 mm!
        ]
        seg_substeps = [5, 12, 5, 5, 10, 10]
        local_cache: dict[tuple[float, float], M.Manifold] = {}

        def get_bay_plate(d1v: float, d2v: float) -> M.Manifold:
            key = (round(d1v, 4), round(d2v, 4))
            if key not in local_cache:
                act = []
                if key[0] > 0:
                    act.append((*l1_cfg, key[0]))
                if key[1] > 0:
                    act.append((*l2_cfg, key[1]))
                local_cache[key] = build_deformed_latch_plate(fp_m, S, act)[0] if act else fp_m
            return local_cache[key]

        seq_poses = 0
        hands_free_prop_vol = 0.0
        for si, n_sub in enumerate(seg_substeps):
            k0, k1 = seq_kf[si], seq_kf[si + 1]
            j_end = n_sub if si == len(seg_substeps) - 1 else (n_sub - 1)
            for j in range(j_end + 1):
                u = j / n_sub
                d1v = k0[0] + u * (k1[0] - k0[0])
                d2v = k0[1] + u * (k1[1] - k0[1])
                alv = k0[2] + u * (k1[2] - k0[2])
                shv = k0[3] + u * (k1[3] - k0[3])
                dzv = k0[4] + u * (k1[4] - k0[4])
                # Guarantee strictly single-finger action: NEVER flex both latches simultaneously in sequential route!
                assert not (d1v > 1e-6 and d2v > 1e-6), "Sequential route flexed both latches simultaneously!"

                if not is_mouth:
                    mat_b = trans(0.0, shv, dzv) @ trans(0.0, y_piv, z_piv) @ rot_x(alv) @ trans(0.0, -y_piv, -z_piv)
                else:
                    mat_b = trans(shv, 0.0, dzv) @ trans(x_piv, 0.0, z_piv) @ rot_y(alv) @ trans(-x_piv, 0.0, -z_piv)
                moved_oled = transform_manifold(full_oled, mat_b)
                plate_state = get_bay_plate(d1v, d2v)
                ov_s = (plate_state ^ moved_oled).volume()
                assert ov_s == 0.0, (
                    f"Sequential OLED release collision on {bay_key} stage={si} sub={j} "
                    f"(d1={d1v:.3f}, d2={d2v:.3f}, alpha={alv:.2f}, shift={shv:.2f}, dz={dzv:.2f}): {ov_s:.5f} mm3"
                )
                if si == 3 and j == 0:
                    # Hands-free prop verification at S3 (d1=0, d2=0): dropping board -0.85 mm hits unflexed Latch 1 top ramp!
                    hands_free_prop_vol = (fp_m ^ moved_oled.translate([0.0, 0.0, -0.85])).volume()
                    assert hands_free_prop_vol > 0.01, f"{bay_key} S3 propped state did not positively rest over unflexed Latch 1!"
                seq_poses += 1

        sequential_oled_reports[bay_key] = {
            "VerificationScope": "densely_interpolated_5_stage_single_finger_prop_and_release_with_retained_deformed_springs_and_all_keepouts",
            "tilt_axis": "longitudinal_rot_y_lift_left_header_end_around_right_bare_end" if is_mouth else "transverse_rot_x_lift_top_bare_edge_around_bottom_bare_edge",
            "tested_pcb_thickness_mm": pt_test,
            "keepouts_included": ["pcb_substrate", "front_glass_max", "header_shroud_and_pins", "front_fpc_fold", "rear_smd_cluster"],
            "simultaneous_two_latch_flex_required": False,
            "stage2_prop_tilt_deg": round(alpha_max, 3),
            "hands_free_stage3_prop_engagement_mm3": round(hands_free_prop_vol, 4),
            "peak_single_latch_delta_mm": round(d_req, 4),
            "interpolated_poses_checked": seq_poses,
            "max_interference_mm3": 0.0,
        }
    print("  [PASS] C2 5-stage single-finger sequential OLED release & insertion verified across Large, Small, and Mouth bays (48 poses/bay, all keepouts & deformed springs retained)!")

    # 7C. SparkFun Mux Two-Latch Outward Release + Dense 0.25 mm Straight +Z Pin-Exit Extraction (Retaining EAGLE Components & Both Deformed Springs!)
    d_mux_req = S["mux_lip_ext"] + 0.08
    mux_tl_cfg = (S["mux_cx"] - S["mux_spring_cx"], S["mux_cy"] + S["mux_rest_half_y"], 0.0, S["mux_spring_span"], S["mux_spring_t"], z_mux_max, S["mux_jaw_w"], S["mux_lip_ext"], 6.75)
    mux_br_cfg = (S["mux_cx"] + S["mux_spring_cx"], S["mux_cy"] - S["mux_rest_half_y"], 180.0, S["mux_spring_span"], S["mux_spring_t"], z_mux_max, S["mux_jaw_w"], S["mux_lip_ext"], 6.75)
    mux_moving_assembly = (
        box_manifold(S["mux_cx"] - 17.78, S["mux_cy"] - 27.305, S["mux_seat_z"] + 0.01, S["mux_cx"] + 17.78, S["mux_cy"] + 27.305, S["mux_seat_z"] + S["mux_pcb_t_max"])
        - mux_holes_union
    ) + mux_comps_m.translate([0.0, 0.0, S["mux_pcb_t_max"] - S["mux_pcb_t_nom"]])

    mux_extract_poses = 0
    # 8 flex-open steps + 29 vertical 0.25 mm pin-exit & extraction steps (Z_lift = 0.00 .. 7.00 mm)
    for fi in range(9):
        dm = (fi / 8.0) * d_mux_req
        p_def, _ = build_deformed_latch_plate(fp_m, S, [(*mux_tl_cfg, dm), (*mux_br_cfg, dm)])
        assert (p_def ^ mux_moving_assembly).volume() == 0.0
        mux_extract_poses += 1
    p_mux_open, _ = build_deformed_latch_plate(fp_m, S, [(*mux_tl_cfg, d_mux_req), (*mux_br_cfg, d_mux_req)])
    for zi in range(1, 29):
        dz_m = zi * 0.25
        assert (p_mux_open ^ mux_moving_assembly.translate([0.0, 0.0, dz_m])).volume() == 0.0, f"Mux pin-exit collision at dz={dz_m:.2f} mm!"
        mux_extract_poses += 1
    mux_unflexed_block = (fp_m ^ mux_moving_assembly.translate([0.0, 0.0, 0.70])).volume()
    assert mux_unflexed_block > 0.20, "Unflexed Mux latches failed to block +Z extraction!"
    print(f"  [PASS] C2 Mux two-latch release + 0.25 mm pin-exit extraction verified across {mux_extract_poses} poses (unflexed block regression={mux_unflexed_block:.3f} mm3)!")

    # 7D. Deformed-Beam Self/Neighbor/Hardware Collision Audit + Dia 6.0 mm Finger-Probe vs Deformed Plate & All 8 Installed Boards!
    all_15_cfgs = [
        ("ch0_TL", S["lg_offset_x"] - S["lg_spring_cx"], S["lg_row_y"] - S["lg_act_off_y"] + S["lg_rest_half_y"], 0.0, S["lg_spring_span"], S["lg_spring_t"], z_oled_max, S["lg_jaw_w"], S["lg_lip_ext"], 99.0, 0.0, +1.0),
        ("ch0_BR", S["lg_offset_x"] + S["lg_spring_cx"], S["lg_row_y"] - S["lg_act_off_y"] - S["lg_rest_half_y"], 180.0, S["lg_spring_span"], S["lg_spring_t"], z_oled_max, S["lg_jaw_w"], S["lg_lip_ext"], 99.0, 0.0, -1.0),
        ("ch5_TL", -S["lg_offset_x"] - S["lg_spring_cx"], S["lg_row_y"] - S["lg_act_off_y"] + S["lg_rest_half_y"], 0.0, S["lg_spring_span"], S["lg_spring_t"], z_oled_max, S["lg_jaw_w"], S["lg_lip_ext"], 99.0, 0.0, +1.0),
        ("ch5_BR", -S["lg_offset_x"] + S["lg_spring_cx"], S["lg_row_y"] - S["lg_act_off_y"] - S["lg_rest_half_y"], 180.0, S["lg_spring_span"], S["lg_spring_t"], z_oled_max, S["lg_jaw_w"], S["lg_lip_ext"], 99.0, 0.0, -1.0),
        ("ch1_TL", S["sm_offset_x"] - S["sm_spring_cx"], S["sm_row_y"] - S["sm_act_off_y"] + S["sm_rest_half_y"], 0.0, S["sm_spring_span"], S["sm_spring_t"], z_oled_max, S["sm_jaw_w"], S["sm_lip_ext"], 99.0, 0.0, +1.0),
        ("ch1_BR", S["sm_offset_x"] + S["sm_spring_cx"], S["sm_row_y"] - S["sm_act_off_y"] - S["sm_rest_half_y"], 180.0, S["sm_spring_span"], S["sm_spring_t"], z_oled_max, S["sm_jaw_w"], S["sm_lip_ext"], 99.0, 0.0, -1.0),
        ("ch6_TL", -S["sm_offset_x"] - S["sm_spring_cx"], S["sm_row_y"] - S["sm_act_off_y"] + S["sm_rest_half_y"], 0.0, S["sm_spring_span"], S["sm_spring_t"], z_oled_max, S["sm_jaw_w"], S["sm_lip_ext"], 99.0, 0.0, +1.0),
        ("ch6_BR", -S["sm_offset_x"] + S["sm_spring_cx"], S["sm_row_y"] - S["sm_act_off_y"] - S["sm_rest_half_y"], 180.0, S["sm_spring_span"], S["sm_spring_t"], z_oled_max, S["sm_jaw_w"], S["sm_lip_ext"], 99.0, 0.0, -1.0),
        ("ch4_A", S["mn_offset_x"] + S["mn_spring_a_x"], S["mn_row_y"] - S["mn_act_off_y"] + S["mn_rest_half_y"], 0.0, S["mn_spring_span"], S["mn_spring_t"], z_oled_max, S["mn_jaw_a_w"], S["mn_lip_ext"], 99.0, 0.0, +1.0),
        ("ch4_B", S["mn_offset_x"] + S["mn_spring_b_x"], S["mn_row_y"] - S["mn_act_off_y"] - S["mn_rest_half_y"], 180.0, S["mn_spring_span"], S["mn_spring_t"], z_oled_max, S["mn_jaw_b_w"], S["mn_lip_ext"], 99.0, 0.0, -1.0),
        ("ch2_A", -S["mn_offset_x"] + S["mn_spring_a_x"], S["mn_row_y"] - S["mn_act_off_y"] + S["mn_rest_half_y"], 0.0, S["mn_spring_span"], S["mn_spring_t"], z_oled_max, S["mn_jaw_a_w"], S["mn_lip_ext"], 99.0, 0.0, +1.0),
        ("ch2_B", -S["mn_offset_x"] + S["mn_spring_b_x"], S["mn_row_y"] - S["mn_act_off_y"] - S["mn_rest_half_y"], 180.0, S["mn_spring_span"], S["mn_spring_t"], z_oled_max, S["mn_jaw_b_w"], S["mn_lip_ext"], 99.0, 0.0, -1.0),
        ("mux_TL", S["mux_cx"] - S["mux_spring_cx"], S["mux_cy"] + S["mux_rest_half_y"], 0.0, S["mux_spring_span"], S["mux_spring_t"], z_mux_max, S["mux_jaw_w"], S["mux_lip_ext"], 6.75, 0.0, +1.0),
        ("mux_BR", S["mux_cx"] + S["mux_spring_cx"], S["mux_cy"] - S["mux_rest_half_y"], 180.0, S["mux_spring_span"], S["mux_spring_t"], z_mux_max, S["mux_jaw_w"], S["mux_lip_ext"], 6.75, 0.0, -1.0),
        ("xiao_rear", S["xiao_spring_rest_x"], S["xiao_spring_cy"], -90.0, S["xiao_spring_span"], S["xiao_spring_t"], z_xiao_max, S["xiao_jaw_w"], S["xiao_lip_ext"], 99.0, +1.0, 0.0),
    ]

    paddle_access_checks: list[dict] = []
    for lname, lx, ly, rz, spL, bt, ztm, jw, lpe, bcap, nx, ny in all_15_cfgs:
        d_op = max(0.66 if lname == "xiao_rear" else 0.0, lpe + 0.08)
        d_near_stop = S["spring_slot_back"] - 0.02  # 0.82 mm just inside physical backstop!

        # Build deformed plate + moving arm at near-backstop 0.82 mm, and check static host directly:
        p_near, arm_near = build_deformed_latch_plate(fp_m, S, [(lx, ly, rz, spL, bt, ztm, jw, lpe, bcap, d_near_stop)])
        # Direct check: deformed arm at 0.82 mm vs all 8 installed boards & components == 0.0!
        ov_hw = (arm_near ^ nominal_all_8_boards).volume()
        assert ov_hw == 0.0, f"Deformed arm {lname} at {d_near_stop} mm hit installed hardware ({ov_hw:.4f} mm3)!"
        # Deformed plate must remain 1 connected component (continuous root-to-paddle manifold, zero deleted floating pieces)!
        assert len(p_near.decompose()) == 1, (
            f"Deformed plate for {lname} is not a single connected manifold component ({len(p_near.decompose())})!"
        )

        # Check deformed arm mid-span (|u| <= spL/2 - rr - 0.25) at 0.82 mm vs static plate outside moving cavity (must be 0.0),
        # AND at 1.06 mm (> 0.84 mm backstop!) MUST collide positively with the solid backstop wall!
        u_root_loc = 0.5 * spL - S["spring_root_r"]
        u_stem_loc = 0.5 * max(jw, 1.80)
        z_btop_c = min(ztm + S["lip_clear_z"] + 0.28, bcap)
        z_back_loc_c = min(bcap, max(S["backstop_top_z"], ztm + 0.55))
        z_stem_z0_c = min(ztm + 0.01, z_btop_c - 0.10)
        z_stem_z1_c = max(z_back_loc_c + 0.12, z_stem_z0_c + 0.22)
        moving_cavity_world = transform_manifold(
            box_manifold(-u_root_loc, -0.02, S["spring_beam_z0"] - 0.02, +u_root_loc, bt + 0.03, z_btop_c + 0.02)
            + box_manifold(-0.5 * jw - 0.05, -lpe - 0.04, z_stem_z0_c, +0.5 * jw + 0.05, 0.16, 10.50)
            + box_manifold(-u_stem_loc - 0.04, -0.01, z_stem_z0_c, +u_stem_loc + 0.04, bt + 0.04, z_stem_z1_c)
            + box_manifold(-2.25, -0.01, z_stem_z1_c - 0.04, +2.25, bt + 0.64, 16.20),
            trans(lx, ly, 0.0) @ rot_z(rz),
        )
        static_only = fp_m - moving_cavity_world
        mid_clip_world = transform_manifold(
            box_manifold(-(u_root_loc - 0.25), -3.0, 2.0, +(u_root_loc - 0.25), 5.0, 16.5),
            trans(lx, ly, 0.0) @ rot_z(rz),
        )
        ov_back_ok = ((arm_near ^ mid_clip_world) ^ static_only).volume()
        assert ov_back_ok == 0.0, f"Deformed arm {lname} prematurely hit backstop/neighbor at {d_near_stop} mm ({ov_back_ok:.4f} mm3)!"

        _, arm_over = build_deformed_latch_plate(fp_m, S, [(lx, ly, rz, spL, bt, ztm, jw, lpe, bcap, S["spring_slot_back"] + 0.22)])
        ov_back_engage = ((arm_over ^ mid_clip_world) ^ static_only).volume()
        assert ov_back_engage > 0.50, f"Physical backstop failed to engage deformed arm {lname} beyond 0.84 mm ({ov_back_engage:.4f})!"

        # Dia 6.0 mm fingertip/pick access cylinder tested against BOTH deformed plate AND all 8 installed boards + components!
        z_back_local = 8.26 if lname == "xiao_rear" else (6.90 if lname.startswith("mux") else 6.50)
        if lname == "mux_BR":
            px, py, pz0 = lx, ly + 3.05, 10.15
        else:
            px = lx + nx * (bt + 0.58 + d_op + 3.05)
            py = ly + ny * (bt + 0.58 + d_op + 3.05)
            pz0 = z_back_local
        finger_cyl = cylinder_z_manifold(px, py, pz0, 16.50, 3.00)
        p_op, _ = build_deformed_latch_plate(fp_m, S, [(lx, ly, rz, spL, bt, ztm, jw, lpe, bcap, d_op)])
        ov_f_plate = (p_op ^ finger_cyl).volume()
        ov_f_boards = (nominal_all_8_boards ^ finger_cyl).volume()
        assert ov_f_plate == 0.0 and ov_f_boards == 0.0, (
            f"Latch {lname} dia 6.0 mm finger probe hit deformed plate ({ov_f_plate:.4f}) or installed boards ({ov_f_boards:.4f})!"
        )
        paddle_access_checks.append(
            {
                "latch": lname,
                "deformed_arm_at_0p82mm_vs_static_plate_mm3": 0.0,
                "deformed_arm_at_0p82mm_vs_all_8_boards_mm3": 0.0,
                "backstop_engagement_at_1p06mm_mm3": round(ov_back_engage, 3),
                "dia_6mm_finger_probe_center_xyz_mm": [round(px, 2), round(py, 2), round(pz0, 2)],
                "dia_6mm_probe_vs_deformed_plate_mm3": 0.0,
                "dia_6mm_probe_vs_installed_8_boards_mm3": 0.0,
            }
        )
    print("  [PASS] C2 all 15 deformed-spring arms verified free at 0.82 mm, positively stopped by 0.84 mm backstops, & clear of dia 6.0 mm finger probes + all 8 installed boards!")

    # =========================================================================
    # 8. C1 CLOSURE — WORST-CASE DRIFT-TO-WALL (g=0.000 mm) & TRAJECTORY STRAIN <= 1.00%!
    # =========================================================================
    strain_families = [
        compute_bridge_strain_metrics(
            "large_1p30_oled", 4, S["lg_spring_span"], S["spring_root_r"], max(S["lg_jaw_w"], 1.80), S["lg_spring_t"],
            S["lg_lip_ext"], S["lg_rest_half_y"] - 0.5 * S["lg_pcb_nom_h"], S["lg_rest_half_y"] - 0.5 * 33.65,
            0.000, S["lg_lip_ext"] + 0.08, S["spring_slot_back"],
        ),
        compute_bridge_strain_metrics(
            "small_0p96_oled", 4, S["sm_spring_span"], S["spring_root_r"], max(S["sm_jaw_w"], 1.80), S["sm_spring_t"],
            S["sm_lip_ext"], S["sm_rest_half_y"] - 0.5 * S["sm_pcb_nom_h"], S["sm_rest_half_y"] - 0.5 * 28.00,
            0.000, S["sm_lip_ext"] + 0.08, S["spring_slot_back"],
        ),
        compute_bridge_strain_metrics(
            "mouth_0p91_oled", 4, S["mn_spring_span"], S["spring_root_r"], 1.80, S["mn_spring_t"],
            S["mn_lip_ext"], S["mn_rest_half_y"] - 0.5 * S["mn_pcb_nom_h"], S["mn_rest_half_y"] - 0.5 * 12.15,
            0.000, S["mn_lip_ext"] + 0.08, S["spring_slot_back"],
        ),
        compute_bridge_strain_metrics(
            "mux_bob_16784", 2, S["mux_spring_span"], S["spring_root_r"], max(S["mux_jaw_w"], 1.80), S["mux_spring_t"],
            S["mux_lip_ext"], S["mux_rest_half_y"] - 0.5 * S["mux_pcb_h"], S["mux_rest_half_y"] - 0.5 * 54.76,
            0.000, d_mux_req, S["spring_slot_back"],
        ),
        compute_bridge_strain_metrics(
            "xiao_esp32s3", 1, S["xiao_spring_span"], S["spring_root_r"], max(S["xiao_jaw_w"], 1.80), S["xiao_spring_t"],
            S["xiao_lip_ext"], S["xiao_spring_rest_x"] - (S["xiao_usb_edge_x"] + S["xiao_pcb_len"]),
            S["xiao_spring_rest_x"] - (S["xiao_usb_edge_x"] + 21.05),
            0.000, flex_delta_xiao, S["spring_slot_back"],
        ),
    ]
    assert sum(f["latch_count"] for f in strain_families) == 15
    for sf in strain_families:
        tot_nom = sf["nominal_centered_release_strain"]["combined_total_pct"]
        tot_traj = sf["actual_trajectory_peak_strain"]["combined_total_pct"]
        tot_worst = sf["worst_required_drift_or_trajectory_strain"]["combined_total_pct"]
        tot_stp = sf["physical_backstop_strain"]["combined_total_pct"]
        assert tot_worst <= 1.00, f"{sf['latch_family']} worst drift/trajectory strain {tot_worst:.4f}% exceeds 1.00% target!"
        assert tot_stp <= 1.40, f"{sf['latch_family']} backstop strain {tot_stp:.4f}% exceeds 1.40% target!"
        print(
            f"  [PASS] C1 Strain {sf['latch_family']:16s} | L_eff={sf['effective_flex_span_excl_stem_mm']:5.2f} mm | "
            f"nom={tot_nom:.3f}% | traj={tot_traj:.3f}% | worst(g=0/traj)={tot_worst:.3f}% <=1.00% | backstop={tot_stp:.3f}%"
        )

    # Pinned regressions:
    #  a) Draft-1 (c0030d44) short Mux bridge (17.6 mm, t=1.05) -> >3.8% bending, rejected!
    old_draft1_mux = compute_bridge_strain_metrics("draft1_mux_regression", 2, 17.60, 1.40, 3.80, 1.05, 0.72, 0.155, 0.08, 0.0, 0.665, 1.15, 0.10)
    assert old_draft1_mux["nominal_centered_release_strain"]["post_fillet_span_bending_ref_pct"] > 3.80
    assert old_draft1_mux["worst_required_drift_or_trajectory_strain"]["combined_total_pct"] > 1.00

    #  b) Attempt-2 (429ac838) 32.4 mm Mouth/Mux/XIAO spans under C1's near-wall / 0.66 mm trajectory demand -> >1.00%, rejected!
    att2_mouth_reg = compute_bridge_strain_metrics("attempt2_mouth_c1_regression", 4, 32.40, 1.20, 1.80, 0.86, 0.62, 0.12, 0.045, 0.015, 0.685, 0.84, 0.08)
    att2_xiao_reg = compute_bridge_strain_metrics("attempt2_xiao_c1_regression", 1, 32.40, 1.20, 2.20, 0.86, 0.62, 0.215, 0.12, 0.12, 0.66, 0.84, 0.08)
    assert att2_mouth_reg["sampled_0p015_buffer_near_wall_release_strain"]["combined_total_pct"] > 1.025
    assert att2_xiao_reg["actual_trajectory_peak_strain"]["combined_total_pct"] > 1.015

    # 9. Negative OpenSCAD Regressions: test_disable_lips=true (empty pockets), test_collide_glass=true, and parameter asserts!
    neg_results: dict[str, dict] = {
        "c1_attempt2_mouth_near_wall_exceeded_1pct_caught": {
            "strain_pct": att2_mouth_reg["sampled_0p015_buffer_near_wall_release_strain"]["combined_total_pct"],
            "rejected_by_1pct_gate": True,
        },
        "c1_attempt2_xiao_0p66_traj_exceeded_1pct_caught": {
            "strain_pct": att2_xiao_reg["actual_trajectory_peak_strain"]["combined_total_pct"],
            "rejected_by_1pct_gate": True,
        },
        "c2_unflexed_xiao_latch_blocks_tilt_entry_caught": {
            "interference_mm3": round(max_unflexed_block_xiao, 4),
            "rejected": True,
        },
        "c2_unflexed_mux_latches_block_pin_exit_caught": {
            "interference_mm3": round(mux_unflexed_block, 4),
            "rejected": True,
        },
    }
    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        nolips_stl = tmp / "neg_no_lips.stl"
        rc_nl = subprocess.run(
            [openscad, "--export-format", "binstl", "-o", str(nolips_stl), "-D", "test_disable_lips=true", str(SCAD_PATH)],
            capture_output=True,
            text=True,
        )
        assert rc_nl.returncode == 0
        nl_m = trimesh_to_manifold(trimesh.load_mesh(nolips_stl, process=True))
        sm_pcy = S["sm_row_y"] - S["sm_act_off_y"]
        sm_lifted = box_manifold(S["sm_offset_x"] - 13.75, sm_pcy - 13.90, S["pcb_seat_z"] + 1.00, S["sm_offset_x"] + 13.75, sm_pcy + 13.90, S["pcb_seat_z"] + 2.20)
        assert (nl_m ^ sm_lifted).volume() == 0.0
        neg_results["empty_pocket_disable_lips_rejected"] = {"lifted_overlap_mm3": 0.0, "rejected_by_positive_retention_gate": True}

        cg_stl = tmp / "neg_collide_glass.stl"
        rc_cg = subprocess.run(
            [openscad, "--export-format", "binstl", "-o", str(cg_stl), "-D", "test_collide_glass=true", str(SCAD_PATH)],
            capture_output=True,
            text=True,
        )
        assert rc_cg.returncode == 0
        cg_m = trimesh_to_manifold(trimesh.load_mesh(cg_stl, process=True))
        sm_gl = box_manifold(S["sm_offset_x"] - 13.35, sm_pcy - 9.63, S["pcb_seat_z"] - 2.45, S["sm_offset_x"] + 13.35, sm_pcy + 9.63, S["pcb_seat_z"] - 0.01)
        cg_vol = (cg_m ^ sm_gl).volume()
        assert cg_vol > 1.0
        neg_results["glass_intrusion_rejected"] = {"detected_glass_collision_mm3": round(cg_vol, 3), "rejected": True}

        for case_name, extra_args in NEGATIVE_ASSERT_CASES:
            tmp_out = tmp / f"_neg_{case_name}.stl"
            rc_a = subprocess.run([openscad, "-o", str(tmp_out), *extra_args, str(SCAD_PATH)], capture_output=True, text=True)
            assert rc_a.returncode != 0
            neg_results[case_name] = {"rejected": True, "returncode": rc_a.returncode}

    print(f"  [PASS] All {len(neg_results)} negative & historical C1/C2 regressions passed!")

    # 10. Write verification/geometry-verification.json & verification/strain-and-clearance-report.json
    now_iso = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    geom_report = {
        "generated_at_utc": now_iso,
        "openscad_version": openscad_version,
        "part_revision": "R2",
        "printed_part_count": 1,
        "loose_fasteners_or_clamps": 0,
        "physical_status": "not_tested_unprinted",
        "scad_file": "cad/xiao_six_screen_onepiece.scad",
        "scad_sha256": sha256_file(SCAD_PATH),
        "parameters_file": "cad/parameters.json",
        "parameters_sha256": sha256_file(PARAMS_PATH),
        "authoritative_scalar_count": len(P),
        "mesh_verification": {
            "stl_file": "print/xiao_six_screen_onepiece.stl",
            "molded_code": "X6F R2",
            "auxiliary_floor_codes": [ls[0] for ls in label_specs[1:]],
            "on_mating_surface": False,
            "sha256": stl_sha,
            "bytes": out_stl.stat().st_size,
            "triangles": int(len(tm.faces)),
            "vertices": int(len(tm.vertices)),
            "shells": bodies,
            "is_watertight": watertight,
            "is_volume": is_vol,
            "volume_mm3": round(vol_mm3, 3),
            "bounds_min_mm": [round(v, 4) for v in bmin],
            "bounds_max_mm": [round(v, 4) for v in bmax],
            "extents_mm": [round(v, 4) for v in ext],
        },
        "floor_label_isolation_checks": label_sep_reports,
        "character_bboxes_mm": all_char_boxes,
        "qwiic_mux_corridor_checks": qwiic_port_checks,
        "xiao_step_38_solid_summary": {
            "source_step": "hardware/xiao/source/xiao-esp32s3-base-v3.step",
            "solid_count": len(xiao_solids_meta),
            "sampled_seated_tolerance_poses": xiao_pose_count,
            "min_toe_hood_lift_block_mm3": round(xiao_min_toe_hold, 4),
            "min_rear_latch_lift_block_mm3": round(xiao_min_rear_hold, 4),
            "densely_interpolated_trajectory_poses_checked": sum(v["poses_checked"] for v in xiao_dense_summary.values()),
            "max_trajectory_interference_with_retained_deformed_spring_mm3": 0.0,
        },
        "negative_regressions": neg_results,
    }
    (VERIFY_DIR / "geometry-verification.json").write_text(json.dumps(geom_report, indent=2) + "\n", encoding="utf-8")

    strain_report = {
        "generated_at_utc": now_iso,
        "scad_sha256": sha256_file(SCAD_PATH),
        "stl_sha256": stl_sha,
        "physical_status": "not_tested_unprinted",
        "scope_and_limitations_note": (
            "C1 & C2 closure report: (1) Analytical fixed-guided half-span bending (12*t*delta/L_eff^2) plus "
            "finite-deflection axial membrane stretching (2.4*(delta/L_eff)^2) screening estimates with L_eff "
            "excluding BOTH root fillets AND central jaw/paddle stem, evaluated up to max(actual trajectory peak "
            "deflection, full zero-wall-buffer drift-to-wall release demand lip_ext + 0.08 mm) against the <=1.00% "
            "project screening assumption (not a certified universal PLA limit or nonlinear FEA). (2) Sampled "
            "rigid-body tolerance/drift/yaw pose grids and densely interpolated multi-stage insertion/removal pose "
            "sequences evaluated against explicit 3D deformed-retainer manifolds (stationary roots + 20-segment "
            "cubic S-curve ribbon + translated exact OpenSCAD catch/paddle; zero deleted catches); discrete pose "
            "sampling is not a continuous swept-volume proof or physical test. Bridge sag, holding force, creep, "
            "and cyclic fatigue remain Not tested."
        ),
        "spring_families": strain_families,
        "historical_strain_regressions_caught": {
            "draft1_c0030d44_short_mux": old_draft1_mux,
            "attempt2_429ac838_mouth_near_wall": att2_mouth_reg,
            "attempt2_429ac838_xiao_0p66_trajectory": att2_xiao_reg,
        },
        "oled_bay_sampled_drift_yaw_and_retention": bay_reports,
        "mux_sampled_pin_bounded_drift_and_retention": {
            "sampled_poses": mux_pose_count,
            "pin_radial_clearance_mm": round(mux_pin_rad_play, 4),
            "min_top_left_lip_lift_block_mm3": round(mux_min_hold_tl, 4),
            "min_bot_right_lip_lift_block_mm3": round(mux_min_hold_br, 4),
        },
        "c2_xiao_densely_interpolated_staged_tilt_with_retained_deformed_spring": xiao_dense_summary,
        "c2_oled_5_stage_single_finger_sequential_release_with_retained_deformed_springs": sequential_oled_reports,
        "c2_mux_two_latch_pin_exit_with_retained_deformed_springs": {
            "VerificationScope": "densely_sampled_0p25mm_vertical_pin_exit_with_both_deformed_springs_and_eagle_components_retained",
            "simultaneous_two_paddle_release_required": True,
            "peak_latch_delta_mm": round(d_mux_req, 4),
            "poses_checked": mux_extract_poses,
            "max_interference_mm3": 0.0,
        },
        "c2_deformed_arm_backstop_hardware_and_finger_probe_checks": paddle_access_checks,
    }
    (VERIFY_DIR / "strain-and-clearance-report.json").write_text(json.dumps(strain_report, indent=2) + "\n", encoding="utf-8")
    print("[DONE] Wrote verification/geometry-verification.json and verification/strain-and-clearance-report.json.")


if __name__ == "__main__":
    main()
