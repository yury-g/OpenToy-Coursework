#!/usr/bin/env python3
"""Export XIAO 5-eye faceplate STLs via OpenSCAD and verify single-source parameters,
coupled XY+Z envelopes, discrete shim stacks, MW1 Mux spacers against Qwiic_Mux.brd,
actual xiao-esp32s3-base-v3.step solids, per-character molded IDs, and removal paths."""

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
REPO_ROOT = PROJ_DIR.parents[2]
SCAD_PATH = PROJ_DIR / "cad" / "xiao_five_eye_faceplate.scad"
PARAMS_PATH = PROJ_DIR / "cad" / "parameters.json"
PRINT_DIR = PROJ_DIR / "print"
VERIFY_DIR = PROJ_DIR / "verification"

MUX_BRD_PATH = REPO_ROOT / "hardware" / "qwiic-oled" / "source" / "Qwiic_Mux.brd"
XIAO_STEP_PATH = REPO_ROOT / "hardware" / "xiao" / "source" / "xiao-esp32s3-base-v3.step"
FREECAD_CMD = Path("/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd")

PRINT_EXPORTS = [
    ("faceplate", "xiao_five_eye_faceplate.stl", "X5F R1"),
    ("coupon_dual_eye", "fit_coupon_dual_eye.stl", "CPN R1"),
    ("clamp_large_oled", "clamp_large_oled.stl", "CLG1"),
    ("clamp_small_oled", "clamp_small_oled.stl", "CSM1"),
    ("clamp_xiao", "clamp_xiao.stl", "CXO1"),
    ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", "MW1"),
    ("shim_0p4", "shim_corner_0p4mm.stl", "S04"),
    ("shim_0p8", "shim_corner_0p8mm.stl", "S08"),
]

NEGATIVE_ASSERT_CASES = [
    ("plate_exceeds_a1_mini", ["-D", "plate_w=190.0"]),
    ("bezel_skin_too_thin", ["-D", "bezel_skin_z=0.60"]),
    ("blind_floor_too_thin", ["-D", "boss_blind_z=0.80"]),
    ("gme_pocket_too_shallow", ["-D", "pcb_seat_z=3.60"]),
    ("boss_jaw_z_mismatch", ["-D", "oled_boss_z=6.00"]),
    ("unknown_part_target", ["-D", 'part="nonexistent_part"']),
]

SCALAR_ASSIGN_RE = re.compile(r"^\s*([a-zA-Z_][a-zA-Z0-9_]*)\s*=\s*([-+]?\d+(?:\.\d+)?)\s*;")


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
    rot_z_deg: int = 0,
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
        if rot_z_deg == 0:
            gx0, gx1 = cx + lx0, cx + lx1
            gy0, gy1 = cy + ly0, cy + ly1
        elif rot_z_deg == 90:
            # OpenSCAD rotate([0,0,90]) maps (x, y) -> (-y, +x)
            gx0, gx1 = cx - ly1, cx - ly0
            gy0, gy1 = cy + lx0, cy + lx1
        else:
            raise ValueError(f"Unsupported label rotation: {rot_z_deg}")
        has_diag = ch in ("M", "W", "N", "R", "X")
        boxes.append(
            {
                "char": ch,
                "label_text": txt,
                "rot_z_deg": rot_z_deg,
                "nominal_bar_sw_mm": round(sw, 4),
                "min_stroke_mm": round(sw * (0.92 if has_diag else 1.0), 4),
                "bbox_min_mm": [round(gx0, 4), round(gy0, 4), round(z_surf, 4)],
                "bbox_max_mm": [round(gx1, 4), round(gy1, 4), round(z_top, 4)],
            }
        )
    return boxes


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


def rot_x_180() -> np.ndarray:
    return np.array(
        [[1.0, 0.0, 0.0, 0.0], [0.0, -1.0, 0.0, 0.0], [0.0, 0.0, -1.0, 0.0], [0.0, 0.0, 0.0, 1.0]]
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


def placed_oled_clamp(
    clamp_m: M.Manifold,
    bx: float,
    by_mid: float,
    boss_dx: float,
    stag_y: float,
    z_boss_top: float,
    clamp_tab_t: float,
    side: int,
    slide_dx: float = 0.0,
) -> M.Manifold:
    z_top_inst = z_boss_top + clamp_tab_t
    if side == -1:
        mat = trans(bx - boss_dx + slide_dx, by_mid + stag_y, z_top_inst) @ rot_x_180()
    else:
        mat = trans(bx + boss_dx + slide_dx, by_mid - stag_y, z_top_inst) @ rot_z(180.0) @ rot_x_180()
    return transform_manifold(clamp_m, mat)


def placed_forked_shim(shim_m: M.Manifold, x: float, y: float, z_base: float, out_rot_deg: float) -> M.Manifold:
    # Shim local +X points toward handle tab; Z=0 rests on seat/boss.
    return transform_manifold(shim_m, trans(x, y, z_base) @ rot_z(out_rot_deg))


def placed_mux_spacer(mw1_m: M.Manifold, hx: float, hy: float, z_pcb_top: float, spacer_t: float, rot_deg: float) -> M.Manifold:
    # Printed top-down on Z_print=0; flip 180 deg around X so stepped collar (Z_print=2.60) contacts Mux PCB at z_pcb_top.
    mat = trans(hx, hy, z_pcb_top + spacer_t) @ rot_z(rot_deg) @ rot_x_180()
    return transform_manifold(mw1_m, mat)


def m3x8_screw_manifold(cx: float, cy: float, z_under_head: float, shank_len: float = 8.0) -> M.Manifold:
    # ISO 7380 / pan M3 envelope: head dia 5.7 mm x 2.4 mm + shank dia 3.0 mm x 8.0 mm
    head = cylinder_z_manifold(cx, cy, z_under_head, z_under_head + 2.40, 2.85)
    shank = cylinder_z_manifold(cx, cy, z_under_head - shank_len, z_under_head, 1.50)
    return head + shank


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
    """Measure true 2D load-bearing contact area across z_plane by intersecting thin interior slabs from both bodies."""
    lo_slab = lower_m ^ box_manifold(x0, y0, z_plane - gap_eps - slab_dz, x1, y1, z_plane - gap_eps)
    hi_slab = upper_m ^ box_manifold(x0, y0, z_plane + gap_eps, x1, y1, z_plane + gap_eps + slab_dz)
    shifted_lo = lo_slab.translate([0.0, 0.0, 2.0 * gap_eps + slab_dz])
    return (shifted_lo ^ hi_slab).volume() / slab_dz


def parse_mux_brd_components(brd_path: Path, mux_cx: float, mux_cy: float, z_pcb_top: float) -> tuple[dict, M.Manifold, dict[str, dict]]:
    """Parse SparkFun Qwiic_Mux.brd XML package outlines & element poses, transforming local offsets before board R180."""
    tree = ET.parse(brd_path)
    root = tree.getroot()

    # 1. Derive local R0 package bounds [lx0, ly0, lx1, ly1] directly from EAGLE library package geometry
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

    # Sanity-check source-derived JST-SH right-angle shroud bounds: x in [-3.0, +3.0], y in [-4.60, -0.35] (center y = -2.475)
    for ra_pkg in ("JST04_1MM_RA", "1X04_1MM_RA"):
        assert ra_pkg in pkg_bounds, f"Missing {ra_pkg} in {brd_path.name}"
        bx0, by0, bx1, by1 = pkg_bounds[ra_pkg]
        assert abs(bx0 + 3.0) < 0.05 and abs(bx1 - 3.0) < 0.05
        assert abs(by0 + 4.60) < 0.05 and abs(by1 + 0.35) < 0.05

    # Board center in EAGLE coordinates is (17.78, 27.305); installed R180 maps:
    # x_inst = mux_cx - (x_brd - 17.78), y_inst = mux_cy - (y_brd - 27.305)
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

        # Component heights above PCB are declared study assumptions (EAGLE 2D .brd does not encode Z heights)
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
                "local_pkg_bounds_xy_mm": [round(lx0, 3), round(ly0, 3), round(lx1, 3), round(ly1, 3)],
                "installed_bbox_xy_mm": [round(ix0, 3), round(iy0, 3), round(ix1, 3), round(iy1, 3)],
                "installed_rot_deg": rot_i,
                "assumed_height_z_mm": hz_assumed,
            }
        )

        if name in socket_role_map:
            # Plug insertion + bend corridor starts directly at actual socket mouth (y_local = ly0 = -4.60),
            # covering the mouth-to-PCB-edge interval continuously and extending ~14.0 mm past the board edge!
            cx0, cy0, cx1, cy1 = local_rect_to_inst_bbox(xb, yb, rot_b, -3.20, ly0 - 14.50, 3.20, ly0)
            socket_corridors[socket_role_map[name]] = {
                "element": name,
                "package": pkg,
                "socket_body_bbox_xy_mm": [round(ix0, 3), round(iy0, 3), round(ix1, 3), round(iy1, 3)],
                "corridor_bbox_xy_z_mm": [round(cx0, 3), round(cy0, 3), round(cx1, 3), round(cy1, 3), round(z_pcb_top + 0.05, 2), 13.50],
                "manifold": box_manifold(cx0, cy0, z_pcb_top + 0.05, cx1, cy1, 13.50),
            }

    combined = comp_keepouts[0]
    for m in comp_keepouts[1:]:
        combined = combined + m
    return {"holes": holes, "tracked_top_components": comp_records}, combined, socket_corridors


def tessellate_xiao_step_manifolds(step_path: Path, xiao_usb_edge_x: float, xiao_cy: float, xiao_seat_z: float) -> tuple[list[dict], list[M.Manifold], M.Manifold]:
    """Tessellate all solids in xiao-esp32s3-base-v3.step via FreeCAD and map into installed faceplate coords."""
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
        # Solid 36 is the bare FR-4 PCB substrate (X=20.955 x Z=17.780 x Y=1.250 mm in STEP frame)
        pcb_sol = max(meta, key=lambda d: (d["xmax"] - d["xmin"]) * (d["zmax"] - d["zmin"]))
        pcb_idx = pcb_sol["idx"]

        # Right-handed mapping (det = +1.0):
        # X_step (length 20.955, USB PCB end xmax_s) -> -X_inst: X_inst = xiao_usb_edge_x + (xmax_s - X_step)
        # Z_step (width 17.780, center zc_s)         -> +Y_inst: Y_inst = xiao_cy + (Z_step - zc_s)
        # Y_step (height, PCB bottom ymin_s)         -> +Z_inst: Z_inst = xiao_seat_z + (Y_step - ymin_s)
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

    expected_extents = {
        "faceplate": [S["plate_w"], S["plate_h"], S["rim_h"]],
        "coupon_dual_eye": [S["cpn_w"], S["cpn_h"], S["cpn_rim_h"]],
    }

    # Exact character bounding boxes derived directly from SCAD mono_label_3d calls
    lg_half_v = ((S["lg_pad_y_top0"] + S["lg_bay_y_top"]) / 2 - (S["lg_bay_y_bot"] + S["lg_pad_y_bot1"]) / 2) / 2
    lg_vp_bot = -(-lg_half_v - S["lg_boss_stag_y"])
    lg_u_in = (S["lg_boss_dx"] - S["lg_pcb_nom_w"] / 2) - 0.65
    lg_lbl_xy = (lg_u_in - 2.90 / 2, (4.60 + (lg_vp_bot - 2.70)) / 2)

    sm_half_v = ((S["sm_pad_y_top0"] + S["sm_bay_y_top"]) / 2 - (S["sm_bay_y_bot"] + S["sm_pad_y_bot1"]) / 2) / 2
    sm_vp_bot = -(-sm_half_v - S["sm_boss_stag_y"])
    sm_u_in = (S["sm_boss_dx"] - S["sm_pcb_nom_w"] / 2) - 0.65
    sm_lbl_xy = (sm_u_in - 2.90 / 2, (4.60 + (sm_vp_bot - 2.70)) / 2)

    primary_id_specs = {
        "faceplate": ("X5F R1", 50.00, -45.50, S["floor_z"], S["floor_z"] + 0.60, 4.20, 2.65, 0.90, 0.58, 0, "rear_interior_floor"),
        "coupon_dual_eye": ("CPN R1", -24.00, -26.20, S["floor_z"], S["floor_z"] + 0.60, 3.60, 2.35, 0.88, 0.50, 0, "rear_interior_floor"),
        "clamp_large_oled": ("CLG1", lg_lbl_xy[0], lg_lbl_xy[1], S["clamp_tab_t"], S["clamp_tab_t"] + 0.60, 2.60, 1.95, 0.58, 0.40, 90, "non_mating_clamp_spine"),
        "clamp_small_oled": ("CSM1", sm_lbl_xy[0], sm_lbl_xy[1], S["clamp_tab_t"], S["clamp_tab_t"] + 0.60, 2.60, 1.95, 0.58, 0.40, 90, "non_mating_clamp_spine"),
        "clamp_xiao": ("CXO1", 12.00, 0.00, 2.20, 2.80, 3.50, 2.15, 0.82, 0.42, 0, "non_mating_outboard_tail"),
        "spacer_mux_2p6": ("MW1", 4.45, 0.00, 1.00, 1.60, 2.20, 1.75, 0.86, 0.36, 90, "stepped_non_mating_side_flag"),
        "shim_0p4": ("S04", 7.45, 3.05, 1.15, 1.70, 3.10, 1.85, 0.86, 0.36, 0, "outboard_grip_handle"),
        "shim_0p8": ("S08", 7.45, 3.05, 1.15, 1.70, 3.10, 1.85, 0.86, 0.36, 0, "outboard_grip_handle"),
    }
    aux_label_specs = {
        "faceplate": [
            ("CH0", 52.00, 70.00, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
            ("CH7", 0.00, 70.00, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
            ("CH5", -52.00, 70.00, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
            ("CH1", S["sm_offset_x"], -15.40, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
            ("CH6", -S["sm_offset_x"], -15.40, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
            ("MUX", 0.00, -43.80, S["floor_z"], S["floor_z"] + 0.60, 4.20, 2.65, 0.90, 0.58, 0),
            ("XIAO", -68.50, -34.00, S["floor_z"], S["floor_z"] + 0.60, 3.40, 2.20, 0.88, 0.48, 0),
        ],
        "coupon_dual_eye": [
            ("LG SM", 25.00, -26.20, S["floor_z"], S["floor_z"] + 0.60, 3.40, 2.20, 0.88, 0.48, 0),
        ],
    }

    openscad = find_openscad()
    ver_proc = subprocess.run([openscad, "--version"], capture_output=True, text=True, check=True)
    openscad_version = (ver_proc.stderr or ver_proc.stdout).strip()
    print(f"Using OpenSCAD: {openscad} ({openscad_version})")

    mesh_reports: dict[str, dict] = {}
    part_ids_manifest: dict[str, dict] = {}
    manifolds: dict[str, M.Manifold] = {}

    for part_name, stl_name, code_id in PRINT_EXPORTS:
        out_stl = PRINT_DIR / stl_name
        cmd = [openscad, "--export-format", "binstl", "-o", str(out_stl), "-D", f'part="{part_name}"', str(SCAD_PATH)]
        res = subprocess.run(cmd, capture_output=True, text=True)
        if res.returncode != 0 or "WARNING:" in res.stderr or "ERROR:" in res.stderr:
            raise RuntimeError(f"OpenSCAD failed/warned on {part_name}:\n{res.stderr}\n{res.stdout}")

        tm_merged = trimesh.load_mesh(out_stl, process=True)
        bmin = tm_merged.bounds[0].tolist()
        bmax = tm_merged.bounds[1].tolist()
        ext = (tm_merged.bounds[1] - tm_merged.bounds[0]).tolist()
        bodies = int(tm_merged.body_count)
        watertight = bool(tm_merged.is_watertight)
        is_vol = bool(tm_merged.is_volume)
        vol_mm3 = float(tm_merged.volume)

        assert watertight and is_vol, f"{stl_name} is NOT a watertight volume!"
        assert bodies == 1, f"{stl_name} has {bodies} disconnected shells (expected 1)!"
        assert abs(bmin[2]) < 1e-4, f"{stl_name} does not rest flat on Z=0 (z_min={bmin[2]})!"
        if part_name in expected_extents:
            for ax, (got, exp) in enumerate(zip(ext, expected_extents[part_name])):
                assert abs(got - exp) < 0.05, f"{stl_name} axis {ax} extent {got:.3f} != expected {exp:.3f}"

        mf = trimesh_to_manifold(tm_merged)
        manifolds[part_name] = mf

        # Verify every individual character bbox has positive raised mesh volume in the exported STL
        id_spec = primary_id_specs[part_name]
        char_boxes = compute_label_char_bboxes(*id_spec[:10])
        aux_boxes = []
        for aspec in aux_label_specs.get(part_name, []):
            aux_boxes.extend(compute_label_char_bboxes(*aspec))

        for cb in char_boxes + aux_boxes:
            cmin, cmax = cb["bbox_min_mm"], cb["bbox_max_mm"]
            probe = box_manifold(cmin[0], cmin[1], cmin[2] + 0.05, cmax[0], cmax[1], cmax[2] + 0.02)
            c_vol = (mf ^ probe).volume()
            assert c_vol > 0.08, f"Character '{cb['char']}' of {cb['label_text']} on {part_name} missing in STL (vol={c_vol})"
            cb["cad_raised_volume_mm3"] = round(c_vol, 4)

        stl_sha = sha256_file(out_stl)
        mesh_reports[part_name] = {
            "stl_file": f"print/{stl_name}",
            "molded_code": code_id,
            "short_code": code_id,
            "molded_location": id_spec[10],
            "on_mating_surface": False,
            "sha256": stl_sha,
            "bytes": out_stl.stat().st_size,
            "triangles": int(len(tm_merged.faces)),
            "vertices": int(len(tm_merged.vertices)),
            "shells": bodies,
            "is_watertight": watertight,
            "is_volume": is_vol,
            "volume_mm3": round(vol_mm3, 3),
            "bounds_min_mm": [round(v, 4) for v in bmin],
            "bounds_max_mm": [round(v, 4) for v in bmax],
            "extents_mm": [round(v, 4) for v in ext],
            "character_bboxes_mm": char_boxes,
            "auxiliary_label_character_bboxes_mm": aux_boxes,
        }
        part_ids_manifest[part_name] = {
            "stl_file": f"print/{stl_name}",
            "sha256": stl_sha,
            "part_revision": "R1",
            "printed_code": code_id,
            "auxiliary_floor_codes": [a[0] for a in aux_label_specs.get(part_name, [])],
            "surface_role": id_spec[10],
            "on_mating_surface": False,
            "nominal_orthogonal_bar_sw_mm": id_spec[7],
            "min_geometric_stroke_mm": round(min(cb["min_stroke_mm"] for cb in char_boxes), 4),
            "raised_height_mm": round(id_spec[4] - id_spec[3], 2),
            "label_z_range_print_mm": [round(id_spec[3], 2), round(id_spec[4], 2)],
            "revision_mapping_rule": "Uniquely identifies R1 geometry; any future geometry change must bump R1->R2 (and CLG1/CSM1/CXO1/MW1->2 or S04/S08 suffix).",
        }
        print(
            f"  [PASS] {stl_name:30s} | {code_id:6s} | tris={len(tm_merged.faces):6d} | "
            f"ext={[round(v,2) for v in ext]} mm | chars={len(char_boxes)} verified"
        )

    # 2. Verify custom shim target ("shim_custom" @ 0.60 mm) + negative parameter assertions in temp dir
    neg_results: dict[str, dict] = {}
    with tempfile.TemporaryDirectory() as tmpd:
        tmp = Path(tmpd)
        cus_stl = tmp / "shim_custom_0p60mm.stl"
        rc_cus = subprocess.run(
            [openscad, "--export-format", "binstl", "-o", str(cus_stl), "-D", 'part="shim_custom"', "-D", "custom_shim_t=0.60", str(SCAD_PATH)],
            capture_output=True,
            text=True,
        )
        assert rc_cus.returncode == 0, f"shim_custom failed: {rc_cus.stderr}"
        tm_cus = trimesh.load_mesh(cus_stl, process=True)
        assert tm_cus.is_watertight and tm_cus.is_volume and tm_cus.body_count == 1
        custom_shim_check = {
            "part_target": "shim_custom",
            "tested_custom_shim_t_mm": 0.60,
            "molded_code": "CUS",
            "is_watertight": True,
            "shells": int(tm_cus.body_count),
            "extents_mm": [round(float(v), 4) for v in (tm_cus.bounds[1] - tm_cus.bounds[0])],
            "scope_note": "Verifies watertight STL generation at 0.60 mm; custom intermediate thicknesses are not universally pre-qualified and must be dry-fit per measured board.",
        }

        for case_name, extra_args in NEGATIVE_ASSERT_CASES:
            tmp_out = tmp / f"_neg_{case_name}.stl"
            res = subprocess.run([openscad, "-o", str(tmp_out), *extra_args, str(SCAD_PATH)], capture_output=True, text=True)
            assert res.returncode != 0, f"Negative case {case_name} unexpectedly succeeded!"
            neg_results[case_name] = {"rejected": True, "returncode": res.returncode}
    print(f"  [PASS] shim_custom (0.60 mm) watertight + all {len(neg_results)} negative assertions rejected invalid inputs.")

    # 3. Coupled XY + Z Extrema & Per-Corner Bare-PCB Support Verification (Findings #1 & #2)
    fp_m = manifolds["faceplate"]
    cpn_m = manifolds["coupon_dual_eye"]
    clg_m = manifolds["clamp_large_oled"]
    csm_m = manifolds["clamp_small_oled"]
    cxo_m = manifolds["clamp_xiao"]
    mw1_m = manifolds["spacer_mux_2p6"]
    s04_m = manifolds["shim_0p4"]
    s08_m = manifolds["shim_0p8"]

    lg_by_mid_off = ((S["lg_pad_y_top0"] + S["lg_bay_y_top"]) / 2 + (S["lg_bay_y_bot"] + S["lg_pad_y_bot1"]) / 2) / 2
    sm_by_mid_off = ((S["sm_pad_y_top0"] + S["sm_bay_y_top"]) / 2 + (S["sm_bay_y_bot"] + S["sm_pad_y_bot1"]) / 2) / 2
    xy_shifts = [-0.50, 0.00, +0.50]

    def verify_bay_coupled_grid(
        host_m: M.Manifold,
        clamp_m: M.Manifold,
        bx: float,
        by: float,
        by_mid_off: float,
        boss_dx: float,
        stag_y: float,
        act_w: float,
        act_h: float,
        act_off_y: float,
        glass_w: float,
        glass_h: float,
        front_max: float,
        pad_x_in: float,
        pad_y_top0: float,
        pad_y_bot1: float,
        pcb_w_list: list[float],
        pcb_h_list: list[float],
        pcb_nom_w: float,
        hdr_half_x: float,
        hdr_depth_y: float,
        fpc_half_x: float,
        fpc_depth_y: float,
        smd_half_x: float,
        smd_half_y: float,
        min_front_corner_mm2: float,
        min_rear_corner_mm2: float,
    ) -> dict:
        z_seat = S["pcb_seat_z"]
        z_pcb_top = z_seat + 1.20
        z_boss = S["oled_boss_z"]
        tab_t = S["clamp_tab_t"]

        worst = {
            "checked_pose_count": 0,
            "max_pcb_interference_mm3": 0.0,
            "max_front_display_interference_mm3": 0.0,
            "max_optical_cone_obstruction_mm3": 0.0,
            "max_header_interference_mm3": 0.0,
            "max_fpc_interference_mm3": 0.0,
            "max_rear_smd_interference_mm3": 0.0,
            "max_clamp_to_host_interference_mm3": 0.0,
            "min_single_corner_front_seat_area_mm2": 1e9,
            "min_single_corner_rear_clamp_area_mm2": 1e9,
            "nominal_total_front_seat_area_mm2": 0.0,
            "nominal_total_rear_clamp_area_mm2": 0.0,
        }

        for pw in pcb_w_list:
            for ph in pcb_h_list:
                for dx in xy_shifts:
                    for dy in xy_shifts:
                        worst["checked_pose_count"] += 1
                        cx = bx + dx
                        cy_act = by + dy
                        cy_pcb = cy_act - act_off_y

                        sl_l = dx - 0.5 * (pw - pcb_nom_w)
                        sl_r = dx + 0.5 * (pw - pcb_nom_w)
                        assert abs(sl_l) <= S["clamp_slot_trv"] / 2 + 1e-6
                        assert abs(sl_r) <= S["clamp_slot_trv"] / 2 + 1e-6

                        cl_l = placed_oled_clamp(clamp_m, bx, by + by_mid_off, boss_dx, stag_y, z_boss, tab_t, -1, sl_l)
                        cl_r = placed_oled_clamp(clamp_m, bx, by + by_mid_off, boss_dx, stag_y, z_boss, tab_t, +1, sl_r)
                        cl_both = cl_l + cl_r
                        plastic = host_m + cl_both

                        # Add 0.01 mm interface buffer on Z=4.20 / Z=5.40 mating planes so boolean checks true penetration
                        pcb_box = box_manifold(cx - pw / 2, cy_pcb - ph / 2, z_seat + 0.01, cx + pw / 2, cy_pcb + ph / 2, z_pcb_top - 0.01)
                        front_env = box_manifold(cx - glass_w / 2, cy_pcb - glass_h / 2, z_seat - front_max, cx + glass_w / 2, cy_pcb + glass_h / 2, z_seat - 0.01)
                        opt_cone = box_manifold(cx - act_w / 2, cy_act - act_h / 2, -1.0, cx + act_w / 2, cy_act + act_h / 2, z_seat - front_max)
                        hdr_box = box_manifold(cx - hdr_half_x, cy_pcb + ph / 2 - hdr_depth_y, z_seat + 0.01, cx + hdr_half_x, cy_pcb + ph / 2, 15.5)
                        fpc_box = box_manifold(cx - fpc_half_x, cy_pcb - ph / 2, z_seat - front_max, cx + fpc_half_x, cy_pcb - ph / 2 + fpc_depth_y, z_pcb_top + 1.2)
                        smd_box = box_manifold(cx - smd_half_x, cy_pcb - smd_half_y, z_pcb_top + 0.01, cx + smd_half_x, cy_pcb + smd_half_y, z_pcb_top + 2.4)

                        v_pcb = (plastic ^ pcb_box).volume()
                        v_fr = (plastic ^ front_env).volume()
                        v_opt = (plastic ^ opt_cone).volume()
                        v_hdr = (plastic ^ hdr_box).volume()
                        v_fpc = (plastic ^ fpc_box).volume()
                        v_smd = (plastic ^ smd_box).volume()
                        v_ch = (cl_both ^ host_m).volume()

                        worst["max_pcb_interference_mm3"] = max(worst["max_pcb_interference_mm3"], v_pcb)
                        worst["max_front_display_interference_mm3"] = max(worst["max_front_display_interference_mm3"], v_fr)
                        worst["max_optical_cone_obstruction_mm3"] = max(worst["max_optical_cone_obstruction_mm3"], v_opt)
                        worst["max_header_interference_mm3"] = max(worst["max_header_interference_mm3"], v_hdr)
                        worst["max_fpc_interference_mm3"] = max(worst["max_fpc_interference_mm3"], v_fpc)
                        worst["max_rear_smd_interference_mm3"] = max(worst["max_rear_smd_interference_mm3"], v_smd)
                        worst["max_clamp_to_host_interference_mm3"] = max(worst["max_clamp_to_host_interference_mm3"], v_ch)

                        assert max(v_pcb, v_fr, v_opt, v_hdr, v_fpc, v_smd, v_ch) == 0.0, (
                            f"Coupled envelope collision at bay=({bx},{by}) pw={pw} ph={ph} dx={dx} dy={dy}: "
                            f"pcb={v_pcb}, front={v_fr}, opt={v_opt}, hdr={v_hdr}, fpc={v_fpc}, smd={v_smd}, cl_host={v_ch}"
                        )

                        # Check each of the 4 bare-PCB corners individually (outside glass & header/FPC keepouts!)
                        c_zones = [
                            ("TL", cx - pw / 2, min(cx - hdr_half_x, bx + dx - pad_x_in + 1.0), cy_pcb + glass_h / 2, cy_pcb + ph / 2),
                            ("TR", max(cx + hdr_half_x, bx + dx + pad_x_in - 1.0), cx + pw / 2, cy_pcb + glass_h / 2, cy_pcb + ph / 2),
                            ("BL", cx - pw / 2, min(cx - fpc_half_x, bx + dx - pad_x_in + 1.0), cy_pcb - ph / 2, cy_pcb - glass_h / 2),
                            ("BR", max(cx + fpc_half_x, bx + dx + pad_x_in - 1.0), cx + pw / 2, cy_pcb - ph / 2, cy_pcb - glass_h / 2),
                        ]
                        tot_f = 0.0
                        tot_r = 0.0
                        for cname, x0, x1, y0, y1 in c_zones:
                            sf = box_manifold(x0, y0, z_seat - 0.10, x1, y1, z_seat)
                            sr = box_manifold(x0, y0, z_pcb_top, x1, y1, z_pcb_top + 0.10)
                            af = (host_m ^ sf).volume() / 0.10
                            ar = (cl_both ^ sr).volume() / 0.10
                            assert af >= min_front_corner_mm2, f"Corner {cname} front area too small ({af:.2f} mm2) at dx={dx},dy={dy},pw={pw},ph={ph}"
                            assert ar >= min_rear_corner_mm2, f"Corner {cname} rear clamp area too small ({ar:.2f} mm2) at dx={dx},dy={dy},pw={pw},ph={ph}"
                            worst["min_single_corner_front_seat_area_mm2"] = min(worst["min_single_corner_front_seat_area_mm2"], af)
                            worst["min_single_corner_rear_clamp_area_mm2"] = min(worst["min_single_corner_rear_clamp_area_mm2"], ar)
                            tot_f += af
                            tot_r += ar

                        if abs(dx) < 1e-6 and abs(dy) < 1e-6 and abs(pw - pcb_nom_w) < 1e-6 and abs(ph - pcb_h_list[len(pcb_h_list) // 2]) < 1e-6:
                            worst["nominal_total_front_seat_area_mm2"] = round(tot_f, 2)
                            worst["nominal_total_rear_clamp_area_mm2"] = round(tot_r, 2)

        worst["min_single_corner_front_seat_area_mm2"] = round(worst["min_single_corner_front_seat_area_mm2"], 2)
        worst["min_single_corner_rear_clamp_area_mm2"] = round(worst["min_single_corner_rear_clamp_area_mm2"], 2)
        return worst

    lg_bays = [("ch0_LEFT", S["lg_pitch_x"], S["lg_row_y"]), ("ch7_THIRD", 0.0, S["lg_row_y"]), ("ch5_RIGHT", -S["lg_pitch_x"], S["lg_row_y"])]
    sm_bays = [("ch1_FOURTH", S["sm_offset_x"], S["sm_row_y"]), ("ch6_FIFTH", -S["sm_offset_x"], S["sm_row_y"])]

    coupled_bay_checks: dict[str, dict] = {}
    for label, bx, by in lg_bays:
        coupled_bay_checks[label] = verify_bay_coupled_grid(
            fp_m, clg_m, bx, by, lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"],
            scad_scalars["lg_act_w"], scad_scalars["lg_act_h"], scad_scalars["lg_act_off_y"],
            scad_scalars["lg_glass_w"], scad_scalars["lg_glass_h"], scad_scalars["lg_front_env_max"],
            S["lg_pad_x_in"], S["lg_pad_y_top0"], S["lg_pad_y_bot1"],
            [35.40], [33.50], 35.40, 6.00, 4.20, 7.50, 5.20, 10.20, 11.00, 12.0, 4.0,
        )
    for label, bx, by in sm_bays:
        coupled_bay_checks[label] = verify_bay_coupled_grid(
            fp_m, csm_m, bx, by, sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"],
            scad_scalars["sm_act_w"], scad_scalars["sm_act_h"], scad_scalars["sm_act_off_y"],
            scad_scalars["sm_glass_w"], scad_scalars["sm_glass_h"], scad_scalars["sm_front_env_max"],
            S["sm_pad_x_in"], S["sm_pad_y_top0"], S["sm_pad_y_bot1"],
            [27.00, 27.50, 28.00], [27.60, 27.80, 28.00], 27.50, 5.00, 3.80, 6.50, 4.20, 7.50, 8.20, 6.0, 2.5,
        )

    # Also verify BOTH coupon bays with the exact same coupled grid from single-source cpn_* scalars!
    coupled_bay_checks["coupon_large_bay"] = verify_bay_coupled_grid(
        cpn_m, clg_m, S["cpn_lg_x"], S["cpn_bay_y"], lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"],
        scad_scalars["lg_act_w"], scad_scalars["lg_act_h"], scad_scalars["lg_act_off_y"],
        scad_scalars["lg_glass_w"], scad_scalars["lg_glass_h"], scad_scalars["lg_front_env_max"],
        S["lg_pad_x_in"], S["lg_pad_y_top0"], S["lg_pad_y_bot1"],
        [35.40], [33.50], 35.40, 6.00, 4.20, 7.50, 5.20, 10.20, 11.00, 12.0, 4.0,
    )
    coupled_bay_checks["coupon_small_bay"] = verify_bay_coupled_grid(
        cpn_m, csm_m, S["cpn_sm_x"], S["cpn_bay_y"], sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"],
        scad_scalars["sm_act_w"], scad_scalars["sm_act_h"], scad_scalars["sm_act_off_y"],
        scad_scalars["sm_glass_w"], scad_scalars["sm_glass_h"], scad_scalars["sm_front_env_max"],
        S["sm_pad_x_in"], S["sm_pad_y_top0"], S["sm_pad_y_bot1"],
        [27.00, 27.50, 28.00], [27.60, 27.80, 28.00], 27.50, 5.00, 3.80, 6.50, 4.20, 7.50, 8.20, 6.0, 2.5,
    )
    print("  [PASS] Coupled XY (+/-0.50 mm) + GME PCB tolerance + 2.80 mm pocket + per-corner contact checks passed on all 7 bays!")

    # 4. Neighboring clamp-to-clamp & clamp-to-faceplate collision checks across full +/-1.50 mm slot travel
    neighbor_clamp_collisions: dict[str, dict] = {}
    for mode_name, outward_mag in [("min_width_inward", -1.50), ("nominal", 0.00), ("max_width_outward", 1.50)]:
        placed_all = []
        for _, bx, by in lg_bays:
            placed_all.append(placed_oled_clamp(clg_m, bx, by + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -outward_mag))
            placed_all.append(placed_oled_clamp(clg_m, bx, by + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, +outward_mag))
        for _, bx, by in sm_bays:
            placed_all.append(placed_oled_clamp(csm_m, bx, by + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -outward_mag))
            placed_all.append(placed_oled_clamp(csm_m, bx, by + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, +outward_mag))

        max_pair_ov = 0.0
        max_fp_ov = 0.0
        for i in range(len(placed_all)):
            max_fp_ov = max(max_fp_ov, (placed_all[i] ^ fp_m).volume())
            for j in range(i + 1, len(placed_all)):
                max_pair_ov = max(max_pair_ov, (placed_all[i] ^ placed_all[j]).volume())
        assert max_pair_ov == 0.0 and max_fp_ov == 0.0
        neighbor_clamp_collisions[mode_name] = {
            "slide_per_side_mm": outward_mag,
            "max_clamp_to_clamp_overlap_mm3": round(max_pair_ov, 5),
            "max_clamp_to_faceplate_overlap_mm3": round(max_fp_ov, 5),
        }

    # Coupon 4-clamp mutual check
    cpn_clamps = [
        placed_oled_clamp(clg_m, S["cpn_lg_x"], S["cpn_bay_y"] + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, 1.50),
        placed_oled_clamp(clg_m, S["cpn_lg_x"], S["cpn_bay_y"] + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, 1.50),
        placed_oled_clamp(csm_m, S["cpn_sm_x"], S["cpn_bay_y"] + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -1.50),
        placed_oled_clamp(csm_m, S["cpn_sm_x"], S["cpn_bay_y"] + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, -1.50),
    ]
    cpn_clamps_overlap = 0.0
    for i in range(len(cpn_clamps)):
        cpn_clamps_overlap += (cpn_clamps[i] ^ cpn_m).volume()
        for j in range(i + 1, len(cpn_clamps)):
            cpn_clamps_overlap += (cpn_clamps[i] ^ cpn_clamps[j]).volume()
    assert cpn_clamps_overlap == 0.0

    # 5. Discrete Z-Shim Stack Verification WITH Actual Placed S04/S08 Meshes & M3x8 Screws (Findings #2 & #3)
    mux_pcb_m = box_manifold(
        S["mux_cx"] - scad_scalars["mux_pcb_w"] / 2,
        S["mux_cy"] - scad_scalars["mux_pcb_h"] / 2,
        S["mux_boss_z"] + 0.01,
        S["mux_cx"] + scad_scalars["mux_pcb_w"] / 2,
        S["mux_cy"] + scad_scalars["mux_pcb_h"] / 2,
        S["mux_boss_z"] + 1.60,
    )
    discrete_stacks = [
        ("Z1_nom_1p2mm", 1.20, 0.00, None, 0.00, None),
        ("Z1p_deep_1p2mm", 1.20, 0.40, s04_m, 0.40, s04_m),
        ("Z2_std_1p6mm", 1.60, 0.00, None, 0.40, s04_m),
        ("Z2p_deep_1p6mm", 1.60, 0.40, s04_m, 0.80, s08_m),
        ("Z3_thick_2p0mm", 2.00, 0.00, None, 0.80, s08_m),
    ]
    z_stack_reports: dict[str, dict] = {}
    for stack_id, pcb_t, seat_t, seat_m, boss_t, boss_m in discrete_stacks:
        assert abs((boss_t - seat_t) - (pcb_t - S["clamp_jaw_drop"])) < 1e-6
        z_seat_eff = S["pcb_seat_z"] + seat_t
        z_boss_eff = S["oled_boss_z"] + boss_t
        z_under_head = z_boss_eff + S["clamp_tab_t"]
        screw_tip_z = z_under_head - 8.00
        thread_bite = S["oled_boss_z"] - screw_tip_z
        blind_margin = screw_tip_z - S["boss_blind_z"]
        assert thread_bite >= 2.99 and blind_margin >= 1.19

        max_shim_ov = 0.0
        min_blade_to_seat_mm2: float | None = 1e9 if seat_m is not None else None
        min_blade_to_pcb_mm2: float | None = 1e9 if seat_m is not None else None
        min_direct_seat_to_pcb_mm2: float | None = 1e9 if seat_m is None else None
        min_boss_to_shim_mm2: float | None = 1e9 if boss_m is not None else None
        min_shim_to_clamp_mm2: float | None = 1e9 if boss_m is not None else None
        min_direct_boss_to_clamp_mm2: float | None = 1e9 if boss_m is None else None
        min_pcb_to_clamp_foot_mm2: float = 1e9

        # Check assembled S04/S08 shims + clamps + PCB + M3x8 screws + POSITIVE BEARING AREAS
        # at centered nominal pose (dx=0, dy=0, nominal PCB width/height) across all 7 bays!
        for bay_kind, host_mesh, host_only, bx, by in [
            ("ch0_lg_fp", fp_m + mux_pcb_m, fp_m, S["lg_pitch_x"], S["lg_row_y"]),
            ("ch7_lg_fp", fp_m + mux_pcb_m, fp_m, 0.0, S["lg_row_y"]),
            ("ch5_lg_fp", fp_m + mux_pcb_m, fp_m, -S["lg_pitch_x"], S["lg_row_y"]),
            ("ch1_sm_fp", fp_m + mux_pcb_m, fp_m, S["sm_offset_x"], S["sm_row_y"]),
            ("ch6_sm_fp", fp_m + mux_pcb_m, fp_m, -S["sm_offset_x"], S["sm_row_y"]),
            ("lg_cpn", cpn_m, cpn_m, S["cpn_lg_x"], S["cpn_bay_y"]),
            ("sm_cpn", cpn_m, cpn_m, S["cpn_sm_x"], S["cpn_bay_y"]),
        ]:
            is_lg = "lg" in bay_kind
            bdx = S["lg_boss_dx"] if is_lg else S["sm_boss_dx"]
            bstag = S["lg_boss_stag_y"] if is_lg else S["sm_boss_stag_y"]
            bmid = by + (lg_by_mid_off if is_lg else sm_by_mid_off)
            cl_src = clg_m if is_lg else csm_m
            pw = 35.40 if is_lg else 27.50
            ph = 33.50 if is_lg else 27.80
            aoff = 2.05 if is_lg else 2.10
            gw = 34.50 if is_lg else 26.70
            gh = 23.00 if is_lg else 19.26
            fmax = 1.85 if is_lg else 2.45
            px_in = S["lg_pad_x_in"] if is_lg else S["sm_pad_x_in"]
            py_t0 = S["lg_pad_y_top0"] if is_lg else S["sm_pad_y_top0"]
            py_b1 = S["lg_pad_y_bot1"] if is_lg else S["sm_pad_y_bot1"]
            hdr_hx = 6.00 if is_lg else 5.00
            fpc_hx = 7.50 if is_lg else 6.50
            cy_pcb = by - aoff

            cl_l = placed_oled_clamp(cl_src, bx, bmid, bdx, bstag, z_boss_eff + 0.01, S["clamp_tab_t"], -1, 0.0)
            cl_r = placed_oled_clamp(cl_src, bx, bmid, bdx, bstag, z_boss_eff + 0.01, S["clamp_tab_t"], +1, 0.0)
            cl_both = cl_l + cl_r
            pcb_b = box_manifold(bx - pw / 2, cy_pcb - ph / 2, z_seat_eff + 0.01, bx + pw / 2, cy_pcb + ph / 2, z_seat_eff + pcb_t - 0.01)
            fr_b = box_manifold(bx - gw / 2, cy_pcb - gh / 2, z_seat_eff - fmax, bx + gw / 2, cy_pcb + gh / 2, z_seat_eff - 0.01)
            sc_l = cylinder_z_manifold(bx - bdx, bmid + bstag, screw_tip_z, z_under_head + 2.40, 1.40)
            sc_r = cylinder_z_manifold(bx + bdx, bmid - bstag, screw_tip_z, z_under_head + 2.40, 1.40)
            blind_slab = box_manifold(bx - bdx - 5.0, bmid - 15.0, -1.0, bx + bdx + 5.0, bmid + 15.0, S["boss_blind_z"])
            assert ((sc_l + sc_r) ^ blind_slab).volume() == 0.0

            placed_shims: list[M.Manifold] = []
            boss_shims_pair: list[M.Manifold] = []
            seat_shims_quad: list[M.Manifold] = []

            if boss_m is not None:
                bs_l = placed_forked_shim(boss_m, bx - bdx, bmid + bstag, S["oled_boss_z"] + 0.005, 90.0)
                bs_r = placed_forked_shim(boss_m, bx + bdx, bmid - bstag, S["oled_boss_z"] + 0.005, -90.0)
                boss_shims_pair = [bs_l, bs_r]
                placed_shims.extend(boss_shims_pair)
            if seat_m is not None:
                xc_in = 14.55 if is_lg else 11.15
                yc_tr = by + py_t0 + (3.60 if is_lg else 3.55)
                yc_bl = by + py_b1 - (3.60 if is_lg else 3.55)
                yc_br = by + py_b1 - (3.60 if is_lg else 3.55)
                seat_shims_quad = [
                    placed_forked_shim(seat_m, bx - xc_in, by + py_t0 + 3.45, S["pcb_seat_z"] + 0.005, 90.0),
                    placed_forked_shim(seat_m, bx + xc_in, yc_tr, S["pcb_seat_z"] + 0.005, 0.0),
                    placed_forked_shim(seat_m, bx - xc_in, yc_bl, S["pcb_seat_z"] + 0.005, 180.0),
                    placed_forked_shim(seat_m, bx + xc_in, yc_br, S["pcb_seat_z"] + 0.005, 0.0),
                ]
                placed_shims.extend(seat_shims_quad)

            env_solids = host_mesh + cl_both + pcb_b + fr_b + sc_l + sc_r
            for idx_s, sm in enumerate(placed_shims):
                ov = (sm ^ env_solids).volume()
                for j_s in range(idx_s + 1, len(placed_shims)):
                    ov += (sm ^ placed_shims[j_s]).volume()
                max_shim_ov = max(max_shim_ov, ov)
                assert ov == 0.0, f"Assembled shim collision in {stack_id} on {bay_kind} (shim #{idx_s}): {ov} mm3"

            # Positive finite load-bearing area verification across every corner & boss interface
            corner_xy = [
                ("TL", bx - pw / 2, min(bx - hdr_hx, bx - px_in + 1.0), cy_pcb + gh / 2, cy_pcb + ph / 2),
                ("TR", max(bx + hdr_hx, bx + px_in - 1.0), bx + pw / 2, cy_pcb + gh / 2, cy_pcb + ph / 2),
                ("BL", bx - pw / 2, min(bx - fpc_hx, bx - px_in + 1.0), cy_pcb - ph / 2, cy_pcb - gh / 2),
                ("BR", max(bx + fpc_hx, bx + px_in - 1.0), bx + pw / 2, cy_pcb - ph / 2, cy_pcb - gh / 2),
            ]
            for c_idx, (cname, cx0, cx1, cy0, cy1) in enumerate(corner_xy):
                a_foot = contact_overlap_area_mm2(pcb_b, cl_both, cx0, cy0, cx1, cy1, z_seat_eff + pcb_t)
                assert a_foot >= (6.0 if is_lg else 5.0), f"{stack_id}/{bay_kind}/{cname} pcb-to-clamp bearing too small: {a_foot:.2f} mm2"
                min_pcb_to_clamp_foot_mm2 = min(min_pcb_to_clamp_foot_mm2, a_foot)

                if seat_m is not None:
                    sh_c = seat_shims_quad[c_idx]
                    a_bs = contact_overlap_area_mm2(host_only, sh_c, cx0 - 4.0, cy0 - 4.0, cx1 + 4.0, cy1 + 4.0, S["pcb_seat_z"])
                    a_bp = contact_overlap_area_mm2(sh_c, pcb_b, cx0, cy0, cx1, cy1, z_seat_eff)
                    assert a_bs >= 12.0, f"{stack_id}/{bay_kind}/{cname} blade-to-seat bearing too small: {a_bs:.2f} mm2"
                    assert a_bp >= (10.0 if is_lg else 6.0), f"{stack_id}/{bay_kind}/{cname} blade-to-pcb bearing too small: {a_bp:.2f} mm2"
                    min_blade_to_seat_mm2 = min(min_blade_to_seat_mm2, a_bs)  # type: ignore[arg-type]
                    min_blade_to_pcb_mm2 = min(min_blade_to_pcb_mm2, a_bp)  # type: ignore[arg-type]
                else:
                    a_sp = contact_overlap_area_mm2(host_only, pcb_b, cx0, cy0, cx1, cy1, S["pcb_seat_z"])
                    assert a_sp >= (20.0 if is_lg else 12.0), f"{stack_id}/{bay_kind}/{cname} direct seat-to-pcb bearing too small: {a_sp:.2f} mm2"
                    min_direct_seat_to_pcb_mm2 = min(min_direct_seat_to_pcb_mm2, a_sp)  # type: ignore[arg-type]

            boss_specs = [
                ("left_boss", bx - bdx, bmid + bstag, cl_l, boss_shims_pair[0] if boss_m is not None else None),
                ("right_boss", bx + bdx, bmid - bstag, cl_r, boss_shims_pair[1] if boss_m is not None else None),
            ]
            for bname, boss_x, boss_y, cl_one, bshim_one in boss_specs:
                if bshim_one is not None:
                    a_bsh = contact_overlap_area_mm2(host_only, bshim_one, boss_x - 4.5, boss_y - 4.5, boss_x + 4.5, boss_y + 4.5, S["oled_boss_z"])
                    a_shc = contact_overlap_area_mm2(bshim_one, cl_one, boss_x - 4.5, boss_y - 4.5, boss_x + 4.5, boss_y + 4.5, z_boss_eff)
                    assert a_bsh >= 12.0, f"{stack_id}/{bay_kind}/{bname} boss-to-shim bearing too small: {a_bsh:.2f} mm2"
                    assert a_shc >= 14.0, f"{stack_id}/{bay_kind}/{bname} shim-to-clamp bearing too small: {a_shc:.2f} mm2"
                    min_boss_to_shim_mm2 = min(min_boss_to_shim_mm2, a_bsh)  # type: ignore[arg-type]
                    min_shim_to_clamp_mm2 = min(min_shim_to_clamp_mm2, a_shc)  # type: ignore[arg-type]
                else:
                    a_bc = contact_overlap_area_mm2(host_only, cl_one, boss_x - 4.5, boss_y - 4.5, boss_x + 4.5, boss_y + 4.5, S["oled_boss_z"])
                    assert a_bc >= 18.0, f"{stack_id}/{bay_kind}/{bname} direct boss-to-clamp bearing too small: {a_bc:.2f} mm2"
                    min_direct_boss_to_clamp_mm2 = min(min_direct_boss_to_clamp_mm2, a_bc)  # type: ignore[arg-type]

        z_stack_reports[stack_id] = {
            "checked_pose_scope": "nominal_centered_pose_dx0_dy0_nominal_pcb_outline",
            "pcb_thickness_mm": pcb_t,
            "corner_seat_shim_mm": seat_t,
            "clamp_boss_shim_mm": boss_t,
            "effective_front_pocket_depth_mm": round(z_seat_eff - S["bezel_skin_z"], 2),
            "m3x8_thread_bite_mm": round(thread_bite, 2),
            "m3x8_screw_tip_z_mm": round(screw_tip_z, 2),
            "blind_floor_clearance_mm": round(blind_margin, 2),
            "assembled_shim_and_handle_interference_mm3": round(max_shim_ov, 5),
            "min_single_corner_blade_to_seat_area_mm2": round(min_blade_to_seat_mm2, 2) if min_blade_to_seat_mm2 is not None else None,
            "min_single_corner_blade_to_pcb_area_mm2": round(min_blade_to_pcb_mm2, 2) if min_blade_to_pcb_mm2 is not None else None,
            "min_single_corner_direct_seat_to_pcb_area_mm2": round(min_direct_seat_to_pcb_mm2, 2) if min_direct_seat_to_pcb_mm2 is not None else None,
            "min_single_boss_to_shim_area_mm2": round(min_boss_to_shim_mm2, 2) if min_boss_to_shim_mm2 is not None else None,
            "min_single_boss_shim_to_clamp_area_mm2": round(min_shim_to_clamp_mm2, 2) if min_shim_to_clamp_mm2 is not None else None,
            "min_single_boss_direct_to_clamp_area_mm2": round(min_direct_boss_to_clamp_mm2, 2) if min_direct_boss_to_clamp_mm2 is not None else None,
            "min_single_corner_pcb_to_clamp_foot_area_mm2": round(min_pcb_to_clamp_foot_mm2, 2),
        }
    print(f"  [PASS] All {len(z_stack_reports)} nominal discrete Z-shim stacks verified for zero collision AND positive bearing across every interface!")

    # 6. Mux MW1 Spacer + M3x8 Screws + Source-Derived Qwiic_Mux.brd Socket Bodies & Mouth Corridors (Findings #4 & #5)
    z_mux_top = S["mux_boss_z"] + 1.60
    mux_brd_info, mux_comps_m, socket_corridors = parse_mux_brd_components(MUX_BRD_PATH, S["mux_cx"], S["mux_cy"], z_mux_top)
    mux_holes_xy = [
        (S["mux_cx"] - S["mux_hole_dx"], S["mux_cy"] - S["mux_hole_dy"]),
        (S["mux_cx"] + S["mux_hole_dx"], S["mux_cy"] - S["mux_hole_dy"]),
        (S["mux_cx"] - S["mux_hole_dx"], S["mux_cy"] + S["mux_hole_dy"]),
        (S["mux_cx"] + S["mux_hole_dx"], S["mux_cy"] + S["mux_hole_dy"]),
    ]

    # Recommended assembly pose: outward +/-X (180 deg on -X posts, 0 deg on +X posts)
    std_mw = [
        placed_mux_spacer(mw1_m, mux_holes_xy[0][0], mux_holes_xy[0][1], z_mux_top + 0.01, S["mux_spacer_t"], 180.0),
        placed_mux_spacer(mw1_m, mux_holes_xy[1][0], mux_holes_xy[1][1], z_mux_top + 0.01, S["mux_spacer_t"], 0.0),
        placed_mux_spacer(mw1_m, mux_holes_xy[2][0], mux_holes_xy[2][1], z_mux_top + 0.01, S["mux_spacer_t"], 180.0),
        placed_mux_spacer(mw1_m, mux_holes_xy[3][0], mux_holes_xy[3][1], z_mux_top + 0.01, S["mux_spacer_t"], 0.0),
    ]
    mw1_nominal_union = std_mw[0] + std_mw[1] + std_mw[2] + std_mw[3]
    rec_ov_fp = (mw1_nominal_union ^ fp_m).volume()
    rec_ov_pcb = (mw1_nominal_union ^ mux_pcb_m).volume()
    rec_ov_comps = (mw1_nominal_union ^ mux_comps_m).volume()
    assert max(rec_ov_fp, rec_ov_pcb, rec_ov_comps) == 0.0, (
        f"Recommended outward +/-X MW1 pose collided: fp={rec_ov_fp}, pcb={rec_ov_pcb}, comps={rec_ov_comps}"
    )

    mux_washer_rotations: dict[str, dict] = {
        "recommended_outward_plus_minus_x": {
            "left_posts_rot_deg": 180,
            "right_posts_rot_deg": 0,
            "status": "recommended_and_verified",
            "max_faceplate_rim_interference_mm3": round(rec_ov_fp, 5),
            "max_mux_pcb_interference_mm3": round(rec_ov_pcb, 5),
            "max_source_pkg_smd_and_socket_interference_mm3": round(rec_ov_comps, 5),
        }
    }
    for rot_deg in (0.0, 90.0, 180.0, 270.0):
        ov_fp = 0.0
        ov_pcb = 0.0
        ov_comps = 0.0
        ov_pair = 0.0
        placed_mw = [placed_mux_spacer(mw1_m, hx, hy, z_mux_top + 0.01, S["mux_spacer_t"], rot_deg) for hx, hy in mux_holes_xy]
        for i, mwi in enumerate(placed_mw):
            ov_fp = max(ov_fp, (mwi ^ fp_m).volume())
            ov_pcb = max(ov_pcb, (mwi ^ mux_pcb_m).volume())
            ov_comps = max(ov_comps, (mwi ^ mux_comps_m).volume())
            for j in range(i + 1, len(placed_mw)):
                ov_pair = max(ov_pair, (mwi ^ placed_mw[j]).volume())
        assert max(ov_fp, ov_pcb, ov_pair) == 0.0, (
            f"MW1 rim/pcb/pair collision at rot={rot_deg}: fp={ov_fp}, pcb={ov_pcb}, pair={ov_pair}"
        )
        if rot_deg in (0.0, 90.0, 180.0):
            assert ov_comps == 0.0, f"MW1 component collision at rot={rot_deg}: comps={ov_comps}"
        else:
            assert ov_comps > 0.0, "Expected uniform 270 deg MW1 rotation to intersect upper J10/J23 socket bodies"
        mux_washer_rotations[f"uniform_rot_{int(rot_deg)}_deg"] = {
            "max_faceplate_rim_interference_mm3": round(ov_fp, 5),
            "max_mux_pcb_interference_mm3": round(ov_pcb, 5),
            "max_source_pkg_smd_and_socket_interference_mm3": round(ov_comps, 5),
            "max_washer_to_washer_interference_mm3": round(ov_pair, 5),
            "status": (
                "allowed_outward_on_one_side_inward_over_low_smds_on_other"
                if rot_deg in (0.0, 180.0)
                else ("not_recommended_near_lower_j1_j26" if rot_deg == 90.0 else "disallowed_blocked_by_upper_j10_j23_sockets")
            ),
        }

    z_mux_screw_seat = z_mux_top + S["mux_spacer_t"]
    mux_tip_z = z_mux_screw_seat - 8.00
    assert mux_tip_z >= S["boss_blind_z"] + 0.59, f"Mux M3x8 tip too close to blind floor: {mux_tip_z}"
    mux_heads = [cylinder_z_manifold(hx, hy, z_mux_screw_seat + 0.01, z_mux_screw_seat + 2.40, 2.85) for hx, hy in mux_holes_xy]
    mux_screw_heads_union = mux_heads[0] + mux_heads[1] + mux_heads[2] + mux_heads[3]
    assert ((mux_screw_heads_union ^ fp_m).volume() + (mux_screw_heads_union ^ mux_comps_m).volume()) == 0.0

    # Placed CXO1 clamp + all 10 nominal OLED clamps + 4x MW1 + screw heads for full-assembly Qwiic corridor check!
    cxo_mat = trans(S["xiao_boss_x"], S["xiao_boss_y"], S["xiao_seat_z"] + S["xiao_pcb_t"] + 3.80) @ rot_x_180()
    cxo_placed = transform_manifold(cxo_m, cxo_mat)
    all_assembled_printed = fp_m + cxo_placed + mw1_nominal_union + mux_screw_heads_union
    for _, bx, by in lg_bays:
        all_assembled_printed = all_assembled_printed + placed_oled_clamp(clg_m, bx, by + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, 0.0)
        all_assembled_printed = all_assembled_printed + placed_oled_clamp(clg_m, bx, by + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, 0.0)
    for _, bx, by in sm_bays:
        all_assembled_printed = all_assembled_printed + placed_oled_clamp(csm_m, bx, by + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, 0.0)
        all_assembled_printed = all_assembled_printed + placed_oled_clamp(csm_m, bx, by + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, 0.0)

    # Check all 10 mouth-originating Qwiic plug corridors (derived from actual socket mouth y_local=-4.60 across PCB edge)
    qwiic_port_checks: dict[str, dict] = {}
    for pname in (
        "ch0_plus_x", "ch1_plus_x", "ch2_plus_x", "ch3_plus_x",
        "ch4_minus_x", "ch5_minus_x", "ch6_minus_x", "ch7_minus_x",
        "J3_upper_MAIN_plus_y",
    ):
        sc_info = socket_corridors[pname]
        ov = (all_assembled_printed ^ sc_info["manifold"]).volume()
        assert ov == 0.0, f"Usable Qwiic mouth-to-corridor {pname} ({sc_info['element']}) obstructed: {ov} mm3"
        qwiic_port_checks[pname] = {
            "eagle_element": sc_info["element"],
            "usable_in_place": True,
            "socket_body_bbox_xy_mm": sc_info["socket_body_bbox_xy_mm"],
            "mouth_to_corridor_bbox_xy_z_mm": sc_info["corridor_bbox_xy_z_mm"],
            "corridor_interference_mm3": round(ov, 5),
        }

    j2_info = socket_corridors["J2_lower_MAIN_minus_y"]
    j2_ov = (fp_m ^ j2_info["manifold"]).volume()
    assert j2_ov > 0.0, "Expected lower MAIN J2 mouth-to-corridor to intersect bottom rim"
    qwiic_port_checks["J2_lower_MAIN_minus_y"] = {
        "eagle_element": j2_info["element"],
        "usable_in_place": False,
        "status": "blocked_by_bottom_perimeter_rim_use_upper_MAIN_J3",
        "socket_body_bbox_xy_mm": j2_info["socket_body_bbox_xy_mm"],
        "mouth_to_corridor_bbox_xy_z_mm": j2_info["corridor_bbox_xy_z_mm"],
        "rim_intersection_with_mouth_corridor_mm3": round(j2_ov, 3),
    }
    print(f"  [PASS] MW1 Mux spacers + source-offset Qwiic_Mux.brd sockets + 9 mouth-originating Qwiic corridors verified (J2 & 270 deg marked blocked)!")

    # 7. Third-Party Printables XIAO ESP32-S3 STEP Solids + Substrate Penetration + Regression Check (Item #1 & #5)
    xiao_solids_meta, xiao_comp_mfs, xiao_pcb_mf = tessellate_xiao_step_manifolds(
        XIAO_STEP_PATH, S["xiao_usb_edge_x"], S["xiao_cy"], S["xiao_seat_z"]
    )
    fp_plus_cxo = fp_m + cxo_placed + cylinder_z_manifold(S["xiao_boss_x"], S["xiao_boss_y"], S["xiao_seat_z"] + S["xiao_pcb_t"] + 3.80, S["xiao_seat_z"] + S["xiao_pcb_t"] + 6.20, 2.85)
    max_xiao_comp_ov = 0.0
    for cmf in xiao_comp_mfs:
        max_xiao_comp_ov = max(max_xiao_comp_ov, (fp_plus_cxo ^ cmf).volume())
    assert max_xiao_comp_ov == 0.0, f"XIAO STEP component solid collided with faceplate/CXO1: {max_xiao_comp_ov} mm3"

    # Direct boolean check of BOTH the tessellated STEP substrate (Solid 36) AND exact 20.955x17.780x1.250 mm box
    # against faceplate AND installed CXO1 (allowing <= 0.005 mm3 float/tessellation contact at Z=6.20/7.45 & X=-80.85)
    xiao_pcb_step_box = box_manifold(
        S["xiao_usb_edge_x"], S["xiao_cy"] - 8.89, S["xiao_seat_z"],
        S["xiao_usb_edge_x"] + 20.955, S["xiao_cy"] + 8.89, S["xiao_seat_z"] + S["xiao_pcb_t"],
    )
    ov_pcb_mesh_vs_fp = (xiao_pcb_mf ^ fp_m).volume()
    ov_pcb_mesh_vs_cxo = (xiao_pcb_mf ^ cxo_placed).volume()
    ov_pcb_box_vs_fp = (xiao_pcb_step_box ^ fp_m).volume()
    ov_pcb_box_vs_cxo = (xiao_pcb_step_box ^ cxo_placed).volume()
    assert max(ov_pcb_mesh_vs_fp, ov_pcb_mesh_vs_cxo, ov_pcb_box_vs_fp, ov_pcb_box_vs_cxo) < 0.005, (
        f"XIAO PCB substrate penetrated by faceplate/CXO1: mesh_fp={ov_pcb_mesh_vs_fp}, "
        f"mesh_cxo={ov_pcb_mesh_vs_cxo}, box_fp={ov_pcb_box_vs_fp}, box_cxo={ov_pcb_box_vs_cxo}"
    )

    # Regression check: re-inject the old bad lowered foot (Z_print = 3.80..5.05 at dx_edge - 1.15) and ensure check FAILS (>10 mm3)
    dx_edge_xiao = (S["xiao_usb_edge_x"] + S["xiao_pcb_len"]) - S["xiao_boss_x"]
    old_bad_foot_print = box_manifold(dx_edge_xiao - 1.15 - 1.05, -2.90, 3.80, dx_edge_xiao - 1.15 + 1.05, 2.90, 3.80 + S["xiao_pcb_t"])
    old_bad_cxo_placed = cxo_placed + transform_manifold(old_bad_foot_print, cxo_mat)
    reg_old_foot_ov_mm3 = (xiao_pcb_step_box ^ old_bad_cxo_placed).volume()
    assert reg_old_foot_ov_mm3 > 10.0, f"Regression check failed to catch old lowered CXO1 foot (got {reg_old_foot_ov_mm3} mm3)!"

    # Positive finite bearing contact areas at Z=6.20 cradle rails and Z=7.45 CXO1 rear-face clamp arm
    xiao_rail_area = contact_overlap_area_mm2(
        fp_m, xiao_pcb_step_box, S["xiao_usb_edge_x"], S["xiao_cy"] - 8.89, S["xiao_usb_edge_x"] + 20.955, S["xiao_cy"] + 8.89, S["xiao_seat_z"]
    )
    xiao_jaw_area = contact_overlap_area_mm2(
        xiao_pcb_step_box, cxo_placed, S["xiao_usb_edge_x"], S["xiao_cy"] - 8.89, S["xiao_usb_edge_x"] + 20.955, S["xiao_cy"] + 8.89, S["xiao_seat_z"] + S["xiao_pcb_t"]
    )
    assert xiao_rail_area > 55.0 and xiao_jaw_area > 12.0, (
        f"Insufficient XIAO bearing area: rail={xiao_rail_area:.2f} mm2, cxo1={xiao_jaw_area:.2f} mm2"
    )

    usb_plug_overmold = box_manifold(-97.00, S["xiao_cy"] - 6.50, 4.80, -82.05, S["xiao_cy"] + 6.50, 12.20)
    xiao_pins_top = box_manifold(S["xiao_usb_edge_x"] + 2.80, S["xiao_cy"] + 6.30, 2.40, S["xiao_usb_edge_x"] + 18.20, S["xiao_cy"] + 8.89, 15.00)
    xiao_pins_bot = box_manifold(S["xiao_usb_edge_x"] + 2.80, S["xiao_cy"] - 8.89, 2.40, S["xiao_usb_edge_x"] + 18.20, S["xiao_cy"] - 6.30, 15.00)
    xiao_btn_1 = cylinder_z_manifold(S["xiao_usb_edge_x"] + 1.58, S["xiao_cy"] - 5.93, 7.60, 18.00, 1.80)
    xiao_btn_2 = cylinder_z_manifold(S["xiao_usb_edge_x"] + 1.58, S["xiao_cy"] + 5.93, 7.60, 18.00, 1.80)

    xiao_step_checks = {
        "step_file": "hardware/xiao/source/xiao-esp32s3-base-v3.step",
        "step_provenance": "third_party_printables_model_1344060_not_manufacturer_certified_or_owner_measured",
        "step_solids_checked": len(xiao_solids_meta),
        "max_step_component_interference_mm3": round(max_xiao_comp_ov, 5),
        "pcb_step_mesh_vs_faceplate_overlap_mm3": round(ov_pcb_mesh_vs_fp, 6),
        "pcb_step_mesh_vs_cxo1_overlap_mm3": round(ov_pcb_mesh_vs_cxo, 6),
        "pcb_step_box_vs_faceplate_overlap_mm3": round(ov_pcb_box_vs_fp, 6),
        "pcb_step_box_vs_cxo1_overlap_mm3": round(ov_pcb_box_vs_cxo, 6),
        "old_lowered_foot_regression_caught_mm3": round(reg_old_foot_ov_mm3, 3),
        "cradle_rail_support_area_mm2": round(xiao_rail_area, 2),
        "cxo1_rear_face_bearing_area_mm2": round(xiao_jaw_area, 2),
        "usbc_overmold_corridor_interference_mm3": round((fp_plus_cxo ^ usb_plug_overmold).volume(), 5),
        "pin_trench_plus_y_interference_mm3": round((fp_plus_cxo ^ xiao_pins_top).volume(), 5),
        "pin_trench_minus_y_interference_mm3": round((fp_plus_cxo ^ xiao_pins_bot).volume(), 5),
        "boot_reset_stylus_access_interference_mm3": round(((fp_plus_cxo ^ xiao_btn_1).volume() + (fp_plus_cxo ^ xiao_btn_2).volume()), 5),
    }
    for k in ("max_step_component_interference_mm3", "usbc_overmold_corridor_interference_mm3", "pin_trench_plus_y_interference_mm3", "pin_trench_minus_y_interference_mm3", "boot_reset_stylus_access_interference_mm3"):
        assert xiao_step_checks[k] == 0.0
    print(
        f"  [PASS] XIAO STEP ({len(xiao_solids_meta)} solids) + PCB substrate (ov={ov_pcb_box_vs_cxo:.6f} mm3, "
        f"bearing={xiao_jaw_area:.2f} mm2, old-foot regression={reg_old_foot_ov_mm3:.2f} mm3 caught)!"
    )

    # 8. Removal Path Verification (Finding #9)
    # Prove two facts:
    # (a) Sliding clamps outward 1.50 mm leaves ~1.60 mm jaw overlap over nominal PCB corners -> must remove clamps/screws!
    # (b) With both clamps removed, straight +Z vertical lift (Z = 4.20 .. 22.00 mm) has 0.0000 mm3 obstruction!
    lg_cl_out = placed_oled_clamp(clg_m, 0.0, S["lg_row_y"] + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -1.50)
    lg_lift_sweep = box_manifold(-35.40 / 2, S["lg_row_y"] - 2.05 - 33.50 / 2, S["pcb_seat_z"] + 0.01, 35.40 / 2, S["lg_row_y"] - 2.05 + 33.50 / 2, 22.00)
    sm_cl_out = placed_oled_clamp(csm_m, S["sm_offset_x"], S["sm_row_y"] + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -1.50)
    sm_lift_sweep = box_manifold(S["sm_offset_x"] - 14.00, S["sm_row_y"] - 2.10 - 14.00, S["pcb_seat_z"] + 0.01, S["sm_offset_x"] + 14.00, S["sm_row_y"] - 2.10 + 14.00, 22.00)

    ov_lg_cl_installed = (lg_cl_out ^ lg_lift_sweep).volume()
    ov_sm_cl_installed = (sm_cl_out ^ sm_lift_sweep).volume()
    ov_lg_cl_removed = (fp_m ^ lg_lift_sweep).volume()
    ov_sm_cl_removed = (fp_m ^ sm_lift_sweep).volume()
    assert ov_lg_cl_installed > 0.0 and ov_sm_cl_installed > 0.0
    assert ov_lg_cl_removed == 0.0 and ov_sm_cl_removed == 0.0

    removal_path_checks = {
        "nominal_jaw_overlap_per_side_mm": 3.10,
        "max_outward_slot_slide_per_side_mm": 1.50,
        "slide_only_blocks_straight_lift": True,
        "large_sweep_overlap_if_clamps_only_slid_outward_mm3": round(ov_lg_cl_installed, 2),
        "small_sweep_overlap_if_clamps_only_slid_outward_mm3": round(ov_sm_cl_installed, 2),
        "large_sweep_obstruction_with_clamps_removed_mm3": round(ov_lg_cl_removed, 5),
        "small_sweep_obstruction_with_clamps_removed_mm3": round(ov_sm_cl_removed, 5),
        "required_procedure": "Unthread and remove both M3x8 screws and lift off both clamps before lifting an OLED PCB straight up out of its bay.",
    }

    report = {
        "generated_at_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "verification_scope": "digital_cad_step_eagle_and_manifold_boolean_only_unprinted",
        "physical_status": "not_tested_unprinted",
        "openscad_version": openscad_version,
        "scad_source": {"path": "cad/xiao_five_eye_faceplate.scad", "sha256": sha256_file(SCAD_PATH)},
        "parameters_json": {"path": "cad/parameters.json", "sha256": sha256_file(PARAMS_PATH), "scalar_count_verified_1to1": len(P)},
        "bed_compatibility": {
            "bambu_a1_mini_180x180_mm": {
                "fits": mesh_reports["faceplate"]["extents_mm"][0] <= 180.0 and mesh_reports["faceplate"]["extents_mm"][1] <= 180.0,
                "min_xy_margin_per_side_mm": [
                    round((180.0 - mesh_reports["faceplate"]["extents_mm"][0]) / 2.0, 2),
                    round((180.0 - mesh_reports["faceplate"]["extents_mm"][1]) / 2.0, 2),
                ],
            },
            "snapmaker_u1_270x270_mm": {
                "fits": mesh_reports["faceplate"]["extents_mm"][0] <= 270.0 and mesh_reports["faceplate"]["extents_mm"][1] <= 270.0,
                "min_xy_margin_per_side_mm": [
                    round((270.0 - mesh_reports["faceplate"]["extents_mm"][0]) / 2.0, 2),
                    round((270.0 - mesh_reports["faceplate"]["extents_mm"][1]) / 2.0, 2),
                ],
            },
        },
        "exported_meshes": mesh_reports,
        "custom_shim_target_verification": custom_shim_check,
        "coupled_xy_and_tolerance_bay_checks": coupled_bay_checks,
        "clamp_slide_range_collision_checks": neighbor_clamp_collisions,
        "coupon_clamp_clearance_overlap_mm3": round(cpn_clamps_overlap, 5),
        "discrete_z_shim_stack_checks": z_stack_reports,
        "mux_mw1_spacer_and_qwiic_port_checks": {
            "mux_center_print_mm": [S["mux_cx"], S["mux_cy"]],
            "mux_spacer_thickness_mm": S["mux_spacer_t"],
            "m3x8_with_mw1_screw_tip_z_mm": round(mux_tip_z, 2),
            "m3x8_without_mw1_would_reach_z_mm": round(z_mux_top - 8.00, 2),
            "parsed_brd_component_count": len(mux_brd_info["tracked_top_components"]),
            "source_pkg_and_corridor_note": "2D socket/SMD XY bounds and local center offsets (e.g. JST04_1MM_RA / 1X04_1MM_RA y in [-4.60, -0.35] mm) are derived directly from Qwiic_Mux.brd library packages and transformed before board R180; component Z heights (3.00/1.20/0.95 mm) and 14.5 mm mouth-originating plug/bend corridors are declared study assumptions.",
            "washer_cardinal_rotation_checks": mux_washer_rotations,
            "usable_qwiic_ports_in_place_count": 9,
            "per_port_corridor_checks": qwiic_port_checks,
        },
        "xiao_step_and_usb_access_checks": xiao_step_checks,
        "oled_removal_swept_path_checks": removal_path_checks,
        "negative_assert_checks": neg_results,
    }

    geom_out = VERIFY_DIR / "geometry-verification.json"
    geom_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    ids_out = VERIFY_DIR / "part-ids.json"
    ids_out.write_text(
        json.dumps(
            {
                "generated_at_utc": report["generated_at_utc"],
                "part_revision": "R1",
                "stroke_geometry_note": "Orthogonal monoline bars are 0.58 mm on compact CLG1/CSM1 clamp spines (single-wall Arachne strokes preserving open G/S counters) and 0.82-0.90 mm on larger parts; diagonal segments in M/W/N/R/X scale by 0.92 (minimum geometric stroke bound 0.5336 mm on CSM1 'M', 0.7544-0.8280 mm elsewhere; not >=0.88 mm everywhere and not a two-wall print). Per-character G-code toolpaths are verified separately in verification/text-legibility-and-toolpaths.json.",
                "parts": part_ids_manifest,
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    print(f"\nWrote {geom_out.relative_to(REPO_ROOT)} and {ids_out.relative_to(REPO_ROOT)}")


if __name__ == "__main__":
    main()
