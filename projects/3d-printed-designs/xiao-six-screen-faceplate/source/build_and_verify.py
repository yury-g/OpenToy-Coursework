#!/usr/bin/env python3
"""Export XIAO six-screen faceplate STLs via OpenSCAD and verify single-source parameters,
coupled XY+Z envelopes (including 0.91-inch Hosyond V1.6 / vendor MC091GW mouth bays),
discrete shim stacks with positive 2D load-bearing checks, MW1 Mux spacers against
source-offset Qwiic_Mux.brd sockets/corridors, full 38-solid xiao-esp32s3-base-v3.step
substrate + components, per-character molded IDs, reused-part geometric identity,
clamp-released removal paths, and six-screen hardware counts."""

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
SCAD_PATH = PROJ_DIR / "cad" / "xiao_six_screen_faceplate.scad"
PARAMS_PATH = PROJ_DIR / "cad" / "parameters.json"
PRINT_DIR = PROJ_DIR / "print"
VERIFY_DIR = PROJ_DIR / "verification"
FIVE_EYE_PRINT_DIR = REPO_ROOT / "projects" / "3d-printed-designs" / "xiao-five-eye-faceplate" / "print"

MUX_BRD_PATH = REPO_ROOT / "hardware" / "qwiic-oled" / "source" / "Qwiic_Mux.brd"
XIAO_STEP_PATH = REPO_ROOT / "hardware" / "xiao" / "source" / "xiao-esp32s3-base-v3.step"
FREECAD_CMD = Path("/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd")

PRINT_EXPORTS = [
    ("faceplate", "xiao_six_screen_faceplate.stl", "X6F R1", False),
    ("coupon_six_screen", "fit_coupon_six_screen.stl", "C6N R1", False),
    ("clamp_large_oled", "clamp_large_oled.stl", "CLG1", True),
    ("clamp_small_oled", "clamp_small_oled.stl", "CSM1", True),
    ("clamp_mouth_oled", "clamp_mouth_oled.stl", "CMN1", False),
    ("clamp_xiao", "clamp_xiao.stl", "CXO1", True),
    ("spacer_mux_2p6", "spacer_mux_2p6mm.stl", "MW1", True),
    ("shim_0p4", "shim_corner_0p4mm.stl", "S04", True),
    ("shim_0p8", "shim_corner_0p8mm.stl", "S08", True),
]

NEGATIVE_ASSERT_CASES = [
    ("plate_exceeds_u1_bed", ["-D", "plate_h=260.0"]),
    ("bezel_skin_too_thin", ["-D", "bezel_skin_z=0.60"]),
    ("blind_floor_too_thin", ["-D", "boss_blind_z=0.80"]),
    ("gme_pocket_too_shallow", ["-D", "pcb_seat_z=3.60"]),
    ("mouth_ledge1_hits_glass", ["-D", "mn_ledge1_x1=-13.20"]),
    ("mouth_ledge2_hits_fpc", ["-D", "mn_ledge2_x0=17.80"]),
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


def verify_label_moat_and_overhead_separation(
    mf: M.Manifold,
    label_txt: str,
    char_boxes: list[dict],
    moat_mm: float,
    inner_eps_mm: float = 0.08,
) -> dict:
    """Verify a continuous solid-free perimeter moat at label Z height AND zero taller solid features
    within [bbox - moat_mm, bbox + moat_mm] above z_top, preventing boss/pad/skirt merges."""
    x0 = min(c["bbox_min_mm"][0] for c in char_boxes)
    y0 = min(c["bbox_min_mm"][1] for c in char_boxes)
    x1 = max(c["bbox_max_mm"][0] for c in char_boxes)
    y1 = max(c["bbox_max_mm"][1] for c in char_boxes)
    z_surf = char_boxes[0]["bbox_min_mm"][2]
    z_top = char_boxes[0]["bbox_max_mm"][2]

    inner = box_manifold(x0 - inner_eps_mm, y0 - inner_eps_mm, z_surf + 0.08, x1 + inner_eps_mm, y1 + inner_eps_mm, z_top + 20.0)
    outer = box_manifold(x0 - moat_mm, y0 - moat_mm, z_surf + 0.08, x1 + moat_mm, y1 + moat_mm, z_top + 0.05)
    moat_ring = outer - inner
    moat_vol = (mf ^ moat_ring).volume()

    overhead_box = box_manifold(x0 - moat_mm, y0 - moat_mm, z_top + 0.06, x1 + moat_mm, y1 + moat_mm, z_top + 20.0)
    overhead_vol = (mf ^ overhead_box).volume()
    return {
        "label_text": label_txt,
        "word_bbox_xy_mm": [round(x0, 3), round(y0, 3), round(x1, 3), round(y1, 3)],
        "checked_moat_width_mm": round(moat_mm, 3),
        "moat_ring_solid_overlap_mm3": round(moat_vol, 5),
        "overhead_solid_overlap_mm3": round(overhead_vol, 5),
    }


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


def placed_mouth_clamp(
    cmn_m: M.Manifold,
    bx: float,
    by: float,
    sym_x: float,
    sym_y: float,
    clamp_dx: float,
    boss_dy: float,
    z_boss_top: float,
    clamp_tab_t: float,
    side: int,
    slide_dy: float = 0.0,
) -> M.Manifold:
    """Place CMN1 on Boss A (+Y, side=-1, rot_z=0) or Boss B (-Y, side=+1, rot_z=180)."""
    z_top_inst = z_boss_top + clamp_tab_t
    sx = bx + sym_x
    sy = by + sym_y
    if side == -1:
        mat = trans(sx - clamp_dx, sy + boss_dy + slide_dy, z_top_inst) @ rot_x_180()
    else:
        mat = trans(sx + clamp_dx, sy - boss_dy + slide_dy, z_top_inst) @ rot_z(180.0) @ rot_x_180()
    return transform_manifold(cmn_m, mat)


def placed_forked_shim(shim_m: M.Manifold, x: float, y: float, z_base: float, out_rot_deg: float) -> M.Manifold:
    return transform_manifold(shim_m, trans(x, y, z_base) @ rot_z(out_rot_deg))


def placed_mux_spacer(mw1_m: M.Manifold, hx: float, hy: float, z_pcb_top: float, spacer_t: float, rot_deg: float) -> M.Manifold:
    mat = trans(hx, hy, z_pcb_top + spacer_t) @ rot_z(rot_deg) @ rot_x_180()
    return transform_manifold(mw1_m, mat)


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
                "local_pkg_bounds_xy_mm": [round(lx0, 3), round(ly0, 3), round(lx1, 3), round(ly1, 3)],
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
        "coupon_six_screen": [S["cpn_w"], S["cpn_h"], S["cpn_rim_h"]],
    }

    lg_half_v = ((S["lg_pad_y_top0"] + S["lg_bay_y_top"]) / 2 - (S["lg_bay_y_bot"] + S["lg_pad_y_bot1"]) / 2) / 2
    lg_vp_bot = -(-lg_half_v - S["lg_boss_stag_y"])
    lg_u_in = (S["lg_boss_dx"] - S["lg_pcb_nom_w"] / 2) - 0.65
    lg_lbl_xy = (lg_u_in - 2.90 / 2, (4.60 + (lg_vp_bot - 2.70)) / 2)

    sm_half_v = ((S["sm_pad_y_top0"] + S["sm_bay_y_top"]) / 2 - (S["sm_bay_y_bot"] + S["sm_pad_y_bot1"]) / 2) / 2
    sm_vp_bot = -(-sm_half_v - S["sm_boss_stag_y"])
    sm_u_in = (S["sm_boss_dx"] - S["sm_pcb_nom_w"] / 2) - 0.65
    sm_lbl_xy = (sm_u_in - 2.90 / 2, (4.60 + (sm_vp_bot - 2.70)) / 2)

    primary_id_specs = {
        "faceplate": ("X6F R1", 54.00, -68.00, S["floor_z"], S["floor_z"] + 0.60, 4.20, 2.65, 0.90, 0.58, 0, "rear_interior_floor"),
        "coupon_six_screen": ("C6N R1", -52.50, -26.80, S["floor_z"], S["floor_z"] + 0.60, 3.80, 2.45, 0.88, 0.52, 0, "rear_interior_floor"),
        "clamp_large_oled": ("CLG1", lg_lbl_xy[0], lg_lbl_xy[1], S["clamp_tab_t"], S["clamp_tab_t"] + 0.60, 2.60, 1.95, 0.58, 0.40, 90, "non_mating_clamp_spine"),
        "clamp_small_oled": ("CSM1", sm_lbl_xy[0], sm_lbl_xy[1], S["clamp_tab_t"], S["clamp_tab_t"] + 0.60, 2.60, 1.95, 0.58, 0.40, 90, "non_mating_clamp_spine"),
        "clamp_mouth_oled": ("CMN1", 3.05, 8.95, S["clamp_tab_t"], S["clamp_tab_t"] + 0.60, 2.60, 1.95, 0.60, 0.40, 90, "non_mating_inboard_clamp_spine"),
        "clamp_xiao": ("CXO1", 12.00, 0.00, 2.20, 2.80, 3.50, 2.15, 0.82, 0.42, 0, "non_mating_outboard_tail"),
        "spacer_mux_2p6": ("MW1", 4.45, 0.00, 1.00, 1.60, 2.20, 1.75, 0.86, 0.36, 90, "stepped_non_mating_side_flag"),
        "shim_0p4": ("S04", 7.45, 3.05, 1.15, 1.70, 3.10, 1.85, 0.86, 0.36, 0, "outboard_grip_handle"),
        "shim_0p8": ("S08", 7.45, 3.05, 1.15, 1.70, 3.10, 1.85, 0.86, 0.36, 0, "outboard_grip_handle"),
    }
    aux_label_specs = {
        "faceplate": [
            ("CH0", S["lg_offset_x"], 94.40, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
            ("CH5", -S["lg_offset_x"], 94.40, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
            ("CH6 CH1", 0.00, 40.00, S["floor_z"], S["floor_z"] + 0.60, 3.20, 2.00, 0.86, 0.42, 0),
            ("CH4", 61.50, -15.80, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
            ("CH2", -61.50, -15.80, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
            ("MUX", 0.00, S["mux_cy"], S["floor_z"], S["floor_z"] + 0.60, 4.20, 2.65, 0.90, 0.58, 0),
            ("XIAO", -70.00, -55.00, S["floor_z"], S["floor_z"] + 0.60, 4.20, 2.65, 0.90, 0.58, 0),
        ],
        "coupon_six_screen": [
            ("LG SM", 1.00, -26.80, S["floor_z"], S["floor_z"] + 0.60, 3.40, 2.20, 0.88, 0.48, 0),
            ("MN", 51.00, -26.80, S["floor_z"], S["floor_z"] + 0.60, 3.50, 2.30, 0.88, 0.50, 0),
        ],
    }
    part_label_moat_req_mm = {
        "faceplate": 1.00,
        "coupon_six_screen": 1.00,
        "clamp_large_oled": 0.85,
        "clamp_small_oled": 0.85,
        "clamp_mouth_oled": 0.85,
        "clamp_xiao": 0.75,
        "spacer_mux_2p6": 0.34,
        "shim_0p4": 0.85,
        "shim_0p8": 0.85,
    }

    openscad = find_openscad()
    ver_proc = subprocess.run([openscad, "--version"], capture_output=True, text=True, check=True)
    openscad_version = (ver_proc.stderr or ver_proc.stdout).strip()
    print(f"Using OpenSCAD: {openscad} ({openscad_version})")

    mesh_reports: dict[str, dict] = {}
    part_ids_manifest: dict[str, dict] = {}
    label_separation_reports: dict[str, list[dict]] = {}
    manifolds: dict[str, M.Manifold] = {}

    for part_name, stl_name, code_id, is_reused_r1 in PRINT_EXPORTS:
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

        assert watertight and is_vol and vol_mm3 > 0.0, f"{stl_name} is NOT a positive watertight volume!"
        assert bodies == 1, f"{stl_name} has {bodies} disconnected shells (expected 1)!"
        assert abs(bmin[2]) < 1e-4, f"{stl_name} does not rest flat on Z=0 (z_min={bmin[2]})!"
        if part_name in expected_extents:
            for ax, (got, exp) in enumerate(zip(ext, expected_extents[part_name])):
                assert abs(got - exp) < 0.05, f"{stl_name} axis {ax} extent {got:.3f} != expected {exp:.3f}"

        mf = trimesh_to_manifold(tm_merged)
        manifolds[part_name] = mf

        id_spec = primary_id_specs[part_name]
        char_boxes = compute_label_char_bboxes(*id_spec[:10])
        moat_req = part_label_moat_req_mm[part_name]
        part_sep_checks = [verify_label_moat_and_overhead_separation(mf, id_spec[0], char_boxes, moat_req)]

        aux_boxes = []
        for aspec in aux_label_specs.get(part_name, []):
            ab = compute_label_char_bboxes(*aspec)
            aux_boxes.extend(ab)
            part_sep_checks.append(verify_label_moat_and_overhead_separation(mf, aspec[0], ab, moat_req))

        for sep_rec in part_sep_checks:
            assert sep_rec["moat_ring_solid_overlap_mm3"] == 0.0 and sep_rec["overhead_solid_overlap_mm3"] == 0.0, (
                f"Label '{sep_rec['label_text']}' on {part_name} violates {moat_req} mm geometric separation! {sep_rec}"
            )
        label_separation_reports[part_name] = part_sep_checks

        for cb in char_boxes + aux_boxes:
            cmin, cmax = cb["bbox_min_mm"], cb["bbox_max_mm"]
            probe = box_manifold(cmin[0], cmin[1], cmin[2] + 0.05, cmax[0], cmax[1], cmax[2] + 0.02)
            c_vol = (mf ^ probe).volume()
            assert c_vol > 0.08, f"Character '{cb['char']}' of {cb['label_text']} on {part_name} missing in STL (vol={c_vol})"
            cb["cad_raised_volume_mm3"] = round(c_vol, 4)

        stl_sha = sha256_file(out_stl)
        reused_provenance: dict[str, object] = {"lineage": "newly_authored_for_six_screen_R1"}
        if is_reused_r1:
            ref_p = FIVE_EYE_PRINT_DIR / stl_name
            assert ref_p.exists(), f"Missing five-eye reference STL {ref_p}"
            ref_sha = sha256_file(ref_p)
            ref_mf = trimesh_to_manifold(trimesh.load_mesh(ref_p, process=True))
            sym_diff_mm3 = (mf - ref_mf).volume() + (ref_mf - mf).volume()
            assert sym_diff_mm3 < 1e-5, f"Reused part {stl_name} drifted geometrically from five-eye R1 by {sym_diff_mm3} mm3!"
            reused_provenance = {
                "lineage": "unchanged_reused_from_xiao_five_eye_faceplate_R1",
                "five_eye_reference_stl": f"projects/3d-printed-designs/xiao-five-eye-faceplate/print/{stl_name}",
                "five_eye_sha256": ref_sha,
                "bitwise_sha256_identical": stl_sha == ref_sha,
                "symmetric_boolean_volume_diff_mm3": round(sym_diff_mm3, 8),
            }

        mesh_reports[part_name] = {
            "stl_file": f"print/{stl_name}",
            "molded_code": code_id,
            "short_code": code_id,
            "molded_location": id_spec[10],
            "on_mating_surface": False,
            "reused_r1_part": is_reused_r1,
            "reused_provenance": reused_provenance,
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
            "reused_r1_part": is_reused_r1,
            "reused_provenance": reused_provenance,
            "nominal_orthogonal_bar_sw_mm": id_spec[7],
            "min_geometric_stroke_mm": round(min(cb["min_stroke_mm"] for cb in char_boxes), 4),
            "raised_height_mm": round(id_spec[4] - id_spec[3], 2),
            "label_z_range_print_mm": [round(id_spec[3], 2), round(id_spec[4], 2)],
            "revision_mapping_rule": "X6F R1, C6N R1, and CMN1 uniquely identify new six-screen R1 parts; CLG1, CSM1, CXO1, MW1, S04, and S08 are geometrically identical to xiao-five-eye-faceplate R1.",
        }
        print(
            f"  [PASS] {stl_name:32s} | {code_id:6s} | reused={str(is_reused_r1):5s} | "
            f"ext={[round(v,2) for v in ext]} mm | chars={len(char_boxes)} verified"
        )

    # Negative regression check: old merged CH6 CH1 coordinate (0.00, 26.00) must fail geometric separation against CH1 boss
    old_ch6_ch1_boxes = compute_label_char_bboxes("CH6 CH1", 0.00, 26.00, S["floor_z"], S["floor_z"] + 0.60, 3.20, 2.00, 0.86, 0.42, 0)
    old_ch6_ch1_reg = verify_label_moat_and_overhead_separation(manifolds["faceplate"], "CH6 CH1 (regression @ 0,26)", old_ch6_ch1_boxes, 1.00)
    assert old_ch6_ch1_reg["moat_ring_solid_overlap_mm3"] > 1.0 and old_ch6_ch1_reg["overhead_solid_overlap_mm3"] > 20.0, (
        f"Negative regression failed to detect old merged (0, 26) CH6 CH1 boss collision! {old_ch6_ch1_reg}"
    )
    print(
        f"  [PASS] Label moat & overhead separation verified across all 9 parts / 18 labels "
        f"(old CH6 CH1 @ (0,26) regression caught: moat={old_ch6_ch1_reg['moat_ring_solid_overlap_mm3']:.2f} mm3, "
        f"overhead={old_ch6_ch1_reg['overhead_solid_overlap_mm3']:.2f} mm3)."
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

    # 3. Coupled XY + PCB Tolerance Extrema & Positive Bare-PCB Support Verification across ALL 9 Bays (6 faceplate + 3 coupon)
    fp_m = manifolds["faceplate"]
    cpn_m = manifolds["coupon_six_screen"]
    clg_m = manifolds["clamp_large_oled"]
    csm_m = manifolds["clamp_small_oled"]
    cmn_m = manifolds["clamp_mouth_oled"]
    cxo_m = manifolds["clamp_xiao"]
    mw1_m = manifolds["spacer_mux_2p6"]
    s04_m = manifolds["shim_0p4"]
    s08_m = manifolds["shim_0p8"]

    lg_by_mid_off = ((S["lg_pad_y_top0"] + S["lg_bay_y_top"]) / 2 + (S["lg_bay_y_bot"] + S["lg_pad_y_bot1"]) / 2) / 2
    sm_by_mid_off = ((S["sm_pad_y_top0"] + S["sm_bay_y_top"]) / 2 + (S["sm_bay_y_bot"] + S["sm_pad_y_bot1"]) / 2) / 2

    def verify_eye_bay_coupled_grid(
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
        xy_shifts = [-0.50, 0.00, +0.50]

        worst = {
            "checked_pose_count": 0,
            "checked_xy_shift_range_mm": [-0.50, 0.50],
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
                            f"Eye bay collision at ({bx},{by}) pw={pw} ph={ph} dx={dx} dy={dy}: "
                            f"pcb={v_pcb}, front={v_fr}, opt={v_opt}, hdr={v_hdr}, fpc={v_fpc}, smd={v_smd}, cl_host={v_ch}"
                        )

                        c_zones = [
                            ("TL", cx - pw / 2, min(cx - hdr_half_x, bx + dx - pad_x_in + 1.0), cy_pcb + glass_h / 2, cy_pcb + ph / 2),
                            ("TR", max(cx + hdr_half_x, bx + dx + pad_x_in - 1.0), cx + pw / 2, cy_pcb + glass_h / 2, cy_pcb + ph / 2),
                            ("BL", cx - pw / 2, min(cx - fpc_half_x, bx + dx - pad_x_in + 1.0), cy_pcb - ph / 2, cy_pcb - glass_h / 2),
                            ("BR", max(cx + fpc_half_x, bx + dx + pad_x_in - 1.0), cx + pw / 2, cy_pcb - ph / 2, cy_pcb - glass_h / 2),
                        ]
                        tot_f = 0.0
                        tot_r = 0.0
                        for cname, x0, x1, y0, y1 in c_zones:
                            af = contact_overlap_area_mm2(host_m, pcb_box, x0, y0, x1, y1, z_seat + 0.01)
                            ar = contact_overlap_area_mm2(pcb_box, cl_both, x0, y0, x1, y1, z_pcb_top - 0.01)
                            assert af >= min_front_corner_mm2, f"Corner {cname} front area too small ({af:.2f} mm2)"
                            assert ar >= min_rear_corner_mm2, f"Corner {cname} rear clamp area too small ({ar:.2f} mm2)"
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

    def verify_mouth_bay_coupled_grid(host_m: M.Manifold, other_clamps_m: M.Manifold | None, bx: float, by: float, check_plug_corridor: bool) -> dict:
        """Verify 0.91-inch Hosyond V1.6 / vendor MC091GW 38x12 mm mouth bay across +/-0.40 mm XY alignment
        and +/-0.20 mm PCB XY study allowance (81 coupled poses), including 30.4x11.7 max glass envelope,
        front header solder tips, rear 2.54 mm header shroud + 12.0 mm -X DuPont plug approach corridor,
        front hot-bar FPC fold, central rear SMDs, and positive 2D load-bearing on BOTH bare-FR4 ledges."""
        z_seat = S["pcb_seat_z"]
        z_pcb_top = z_seat + S["mn_pcb_nom_t"]
        z_boss = S["oled_boss_z"]
        tab_t = S["clamp_tab_t"]
        xy_shifts = [-0.40, 0.00, +0.40]
        pw_list = [37.80, 38.00, 38.20]
        ph_list = [11.80, 12.00, 12.20]

        worst = {
            "checked_pose_count": 0,
            "checked_xy_shift_range_mm": [-0.40, 0.40],
            "checked_pcb_xy_study_allowance_mm": [[37.80, 38.20], [11.80, 12.20]],
            "max_pcb_interference_mm3": 0.0,
            "max_front_glass_interference_mm3": 0.0,
            "max_optical_cone_obstruction_mm3": 0.0,
            "max_front_header_solder_interference_mm3": 0.0,
            "max_rear_header_and_plug_corridor_interference_mm3": 0.0,
            "max_front_fpc_fold_interference_mm3": 0.0,
            "max_rear_smd_interference_mm3": 0.0,
            "max_clamp_to_host_interference_mm3": 0.0,
            "min_ledge1_front_seat_area_mm2": 1e9,
            "min_ledge2_front_seat_area_mm2": 1e9,
            "min_clamp_a_rear_bearing_area_mm2": 1e9,
            "min_clamp_b_rear_bearing_area_mm2": 1e9,
            "nominal_total_front_seat_area_mm2": 0.0,
            "nominal_total_rear_clamp_area_mm2": 0.0,
        }

        cl_a = placed_mouth_clamp(
            cmn_m, bx, by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], z_boss, tab_t, -1, 0.0
        )
        cl_b = placed_mouth_clamp(
            cmn_m, bx, by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], z_boss, tab_t, +1, 0.0
        )
        cl_both = cl_a + cl_b
        plastic = host_m + cl_both if other_clamps_m is None else host_m + cl_both + other_clamps_m
        v_ch = (cl_both ^ host_m).volume()
        worst["max_clamp_to_host_interference_mm3"] = round(v_ch, 6)
        assert v_ch == 0.0, f"CMN1 clamp collided with host at ({bx},{by}): {v_ch} mm3"

        for pw in pw_list:
            for ph in ph_list:
                for dx in xy_shifts:
                    for dy in xy_shifts:
                        worst["checked_pose_count"] += 1
                        act_cx = bx + dx
                        act_cy = by + dy
                        pcx = act_cx - S["mn_act_off_x"]
                        pcy = act_cy - S["mn_act_off_y"]

                        # 1. PCB substrate (with 0.01 mm Z mating tolerance)
                        pcb_box = box_manifold(pcx - pw / 2, pcy - ph / 2, z_seat + 0.01, pcx + pw / 2, pcy + ph / 2, z_pcb_top - 0.01)
                        # 2. Worst-case 30.0+0.4 x 11.5+0.2 x 2.15 mm glass + polarizer + protective film stack (offset +1.00, -0.08 from PCB center)
                        gcx = pcx + 1.00
                        gcy = pcy - 0.08
                        glass_env = box_manifold(gcx - 15.20, gcy - 5.85, z_seat - scad_scalars["mn_front_env_max"], gcx + 15.20, gcy + 5.85, z_seat - 0.01)
                        # 3. 22.384 x 5.584 mm active optical cone through Z=0 front window
                        opt_cone = box_manifold(
                            act_cx - scad_scalars["mn_act_w"] / 2,
                            act_cy - scad_scalars["mn_act_h"] / 2,
                            -1.0,
                            act_cx + scad_scalars["mn_act_w"] / 2,
                            act_cy + scad_scalars["mn_act_h"] / 2,
                            z_seat - scad_scalars["mn_front_env_max"],
                        )
                        # 4. Front 4-pin header solder tips (centered 1.50 mm from -X PCB edge, dia 1.75 mm pads -> +/-0.88 mm)
                        hdr_cx = pcx - 19.00 + 1.50
                        fr_hdr = box_manifold(hdr_cx - 0.90, pcy - 4.70, z_seat - 2.20, hdr_cx + 0.88, pcy + 4.70, z_seat - 0.01)
                        # 5. Rear 2.54 mm header shroud + 12.0 mm -X horizontal DuPont/Qwiic-adapter approach corridor (on full faceplate!)
                        corridor_x0 = (pcx - pw / 2 - 12.00) if check_plug_corridor else (hdr_cx - 1.30)
                        rr_hdr = box_manifold(corridor_x0, pcy - 5.10, z_pcb_top + 0.01, hdr_cx + 1.27, pcy + 5.10, 15.50)
                        # 6. Front hot-bar 9.0+/-0.2 mm FPC fold (x_pcb in [+16.00, +17.45], y_pcb in [-5.30, +4.10])
                        fr_fpc = box_manifold(pcx + 15.95, pcy - 5.30, z_seat - 0.65, pcx + 17.45, pcy + 4.10, z_seat - 0.01)
                        # 7. Central rear SMD cluster (U1, D2, R1..R4, C1..C8 in x_pcb [-6.50, +5.00], height 1.50 mm)
                        rr_smd = box_manifold(pcx - 6.50, pcy - 5.20, z_pcb_top + 0.01, pcx + 5.00, pcy + 5.20, z_pcb_top + 1.50)

                        v_pcb = (plastic ^ pcb_box).volume()
                        v_gl = (plastic ^ glass_env).volume()
                        v_opt = (plastic ^ opt_cone).volume()
                        v_fhdr = (plastic ^ fr_hdr).volume()
                        v_rhdr = (plastic ^ rr_hdr).volume()
                        v_fpc = (plastic ^ fr_fpc).volume()
                        v_smd = (plastic ^ rr_smd).volume()

                        worst["max_pcb_interference_mm3"] = max(worst["max_pcb_interference_mm3"], v_pcb)
                        worst["max_front_glass_interference_mm3"] = max(worst["max_front_glass_interference_mm3"], v_gl)
                        worst["max_optical_cone_obstruction_mm3"] = max(worst["max_optical_cone_obstruction_mm3"], v_opt)
                        worst["max_front_header_solder_interference_mm3"] = max(worst["max_front_header_solder_interference_mm3"], v_fhdr)
                        worst["max_rear_header_and_plug_corridor_interference_mm3"] = max(worst["max_rear_header_and_plug_corridor_interference_mm3"], v_rhdr)
                        worst["max_front_fpc_fold_interference_mm3"] = max(worst["max_front_fpc_fold_interference_mm3"], v_fpc)
                        worst["max_rear_smd_interference_mm3"] = max(worst["max_rear_smd_interference_mm3"], v_smd)

                        assert max(v_pcb, v_gl, v_opt, v_fhdr, v_rhdr, v_fpc, v_smd) == 0.0, (
                            f"Mouth bay collision at ({bx},{by}) pw={pw} ph={ph} dx={dx} dy={dy}: "
                            f"pcb={v_pcb}, glass={v_gl}, opt={v_opt}, fhdr={v_fhdr}, rhdr={v_rhdr}, fpc={v_fpc}, smd={v_smd}"
                        )

                        # Positive 2D load-bearing checks strictly on bare-FR4 zones (outside glass, header pads, & FPC!)
                        pcb_full_z = box_manifold(pcx - pw / 2, pcy - ph / 2, z_seat, pcx + pw / 2, pcy + ph / 2, z_pcb_top)
                        # Bare zone 1 (Header silkscreen strip): between header pads (hdr_cx + 0.90) and glass (gcx - 15.20)
                        bz1_x0, bz1_x1 = hdr_cx + 0.90, gcx - 15.20
                        # Bare zone 2 (FPC outer bare-FR4 tip): between FPC fold (pcx + 17.45) and right PCB edge (pcx + pw/2)
                        bz2_x0, bz2_x1 = pcx + 17.45, pcx + pw / 2

                        a_l1 = contact_overlap_area_mm2(host_m, pcb_full_z, bz1_x0, pcy - ph / 2, bz1_x1, pcy + ph / 2, z_seat)
                        a_l2 = contact_overlap_area_mm2(host_m, pcb_full_z, bz2_x0, pcy - ph / 2, bz2_x1, pcy + ph / 2, z_seat)
                        a_ca = contact_overlap_area_mm2(pcb_full_z, cl_a, bz1_x0, pcy - ph / 2, bz1_x1, pcy + ph / 2, z_pcb_top)
                        a_cb = contact_overlap_area_mm2(pcb_full_z, cl_b, bz2_x0, pcy - ph / 2, bz2_x1, pcy + ph / 2, z_pcb_top)

                        assert a_l1 >= 10.0, f"Mouth Ledge 1 front bearing too small ({a_l1:.2f} mm2) at dx={dx},dy={dy},pw={pw}"
                        assert a_l2 >= 5.0, f"Mouth Ledge 2 front bearing too small ({a_l2:.2f} mm2) at dx={dx},dy={dy},pw={pw}"
                        assert a_ca >= 5.0, f"Mouth CMN1-A rear bearing too small ({a_ca:.2f} mm2) at dx={dx},dy={dy},pw={pw}"
                        assert a_cb >= 3.0, f"Mouth CMN1-B rear bearing too small ({a_cb:.2f} mm2) at dx={dx},dy={dy},pw={pw}"

                        worst["min_ledge1_front_seat_area_mm2"] = min(worst["min_ledge1_front_seat_area_mm2"], a_l1)
                        worst["min_ledge2_front_seat_area_mm2"] = min(worst["min_ledge2_front_seat_area_mm2"], a_l2)
                        worst["min_clamp_a_rear_bearing_area_mm2"] = min(worst["min_clamp_a_rear_bearing_area_mm2"], a_ca)
                        worst["min_clamp_b_rear_bearing_area_mm2"] = min(worst["min_clamp_b_rear_bearing_area_mm2"], a_cb)

                        if abs(dx) < 1e-6 and abs(dy) < 1e-6 and abs(pw - 38.00) < 1e-6 and abs(ph - 12.00) < 1e-6:
                            worst["nominal_total_front_seat_area_mm2"] = round(a_l1 + a_l2, 2)
                            worst["nominal_total_rear_clamp_area_mm2"] = round(a_ca + a_cb, 2)

        for k in (
            "min_ledge1_front_seat_area_mm2",
            "min_ledge2_front_seat_area_mm2",
            "min_clamp_a_rear_bearing_area_mm2",
            "min_clamp_b_rear_bearing_area_mm2",
        ):
            worst[k] = round(worst[k], 2)
        return worst

    lg_bays = [("ch0_LEFT", S["lg_offset_x"], S["lg_row_y"]), ("ch5_RIGHT", -S["lg_offset_x"], S["lg_row_y"])]
    sm_bays = [("ch1_FOURTH", S["sm_offset_x"], S["sm_row_y"]), ("ch6_FIFTH", -S["sm_offset_x"], S["sm_row_y"])]
    mn_bays = [("ch4_MOUTH1", S["mn_offset_x"], S["mn_row_y"]), ("ch2_MOUTH2", -S["mn_offset_x"], S["mn_row_y"])]

    coupled_bay_checks: dict[str, dict] = {}
    for label, bx, by in lg_bays:
        coupled_bay_checks[label] = verify_eye_bay_coupled_grid(
            fp_m, clg_m, bx, by, lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"],
            scad_scalars["lg_act_w"], scad_scalars["lg_act_h"], scad_scalars["lg_act_off_y"],
            scad_scalars["lg_glass_w"], scad_scalars["lg_glass_h"], scad_scalars["lg_front_env_max"],
            S["lg_pad_x_in"], [35.40], [33.50], 35.40, 6.00, 4.20, 7.50, 5.20, 10.20, 11.00, 12.0, 4.0,
        )
    for label, bx, by in sm_bays:
        coupled_bay_checks[label] = verify_eye_bay_coupled_grid(
            fp_m, csm_m, bx, by, sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"],
            scad_scalars["sm_act_w"], scad_scalars["sm_act_h"], scad_scalars["sm_act_off_y"],
            scad_scalars["sm_glass_w"], scad_scalars["sm_glass_h"], scad_scalars["sm_front_env_max"],
            S["sm_pad_x_in"], [27.00, 27.50, 28.00], [27.60, 27.80, 28.00], 27.50, 5.00, 3.80, 6.50, 4.20, 7.50, 8.20, 6.0, 2.5,
        )

    for idx_m, (label, bx, by) in enumerate(mn_bays):
        other_bx, other_by = mn_bays[1 - idx_m][1], mn_bays[1 - idx_m][2]
        other_mn_clamps = (
            placed_mouth_clamp(cmn_m, other_bx, other_by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], S["oled_boss_z"], S["clamp_tab_t"], -1, 0.0)
            + placed_mouth_clamp(cmn_m, other_bx, other_by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], S["oled_boss_z"], S["clamp_tab_t"], +1, 0.0)
        )
        coupled_bay_checks[label] = verify_mouth_bay_coupled_grid(fp_m, other_mn_clamps, bx, by, check_plug_corridor=True)

    # Also verify ALL THREE coupon bays (Large + Small + Mouth)!
    coupled_bay_checks["coupon_large_bay"] = verify_eye_bay_coupled_grid(
        cpn_m, clg_m, S["cpn_lg_x"], S["cpn_bay_y"], lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"],
        scad_scalars["lg_act_w"], scad_scalars["lg_act_h"], scad_scalars["lg_act_off_y"],
        scad_scalars["lg_glass_w"], scad_scalars["lg_glass_h"], scad_scalars["lg_front_env_max"],
        S["lg_pad_x_in"], [35.40], [33.50], 35.40, 6.00, 4.20, 7.50, 5.20, 10.20, 11.00, 12.0, 4.0,
    )
    coupled_bay_checks["coupon_small_bay"] = verify_eye_bay_coupled_grid(
        cpn_m, csm_m, S["cpn_sm_x"], S["cpn_bay_y"], sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"],
        scad_scalars["sm_act_w"], scad_scalars["sm_act_h"], scad_scalars["sm_act_off_y"],
        scad_scalars["sm_glass_w"], scad_scalars["sm_glass_h"], scad_scalars["sm_front_env_max"],
        S["sm_pad_x_in"], [27.00, 27.50, 28.00], [27.60, 27.80, 28.00], 27.50, 5.00, 3.80, 6.50, 4.20, 7.50, 8.20, 6.0, 2.5,
    )
    coupled_bay_checks["coupon_mouth_bay"] = verify_mouth_bay_coupled_grid(cpn_m, None, S["cpn_mn_x"], S["cpn_mn_y"], check_plug_corridor=False)
    print("  [PASS] Coupled XY + tolerance + 2.80 mm pocket + bare-PCB bearing checks passed across all 9 bays (6 faceplate + 3 coupon)!")

    # 4. Neighboring clamp-to-clamp & clamp-to-faceplate collision checks across full slot travel on all 12 faceplate clamps + 6 coupon clamps
    neighbor_clamp_collisions: dict[str, dict] = {}
    for mode_name, frac in [("min_inward", -1.0), ("nominal", 0.0), ("max_outward", 1.0)]:
        eye_mag = frac * (S["clamp_slot_trv"] / 2.0)
        mn_mag = frac * (S["mn_slot_trv"] / 2.0)
        placed_all = []
        for _, bx, by in lg_bays:
            placed_all.append(placed_oled_clamp(clg_m, bx, by + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -eye_mag))
            placed_all.append(placed_oled_clamp(clg_m, bx, by + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, +eye_mag))
        for _, bx, by in sm_bays:
            placed_all.append(placed_oled_clamp(csm_m, bx, by + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -eye_mag))
            placed_all.append(placed_oled_clamp(csm_m, bx, by + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, +eye_mag))
        for _, bx, by in mn_bays:
            placed_all.append(placed_mouth_clamp(cmn_m, bx, by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], S["oled_boss_z"], S["clamp_tab_t"], -1, +mn_mag))
            placed_all.append(placed_mouth_clamp(cmn_m, bx, by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], S["oled_boss_z"], S["clamp_tab_t"], +1, -mn_mag))

        max_pair_ov = 0.0
        max_fp_ov = 0.0
        for i in range(len(placed_all)):
            max_fp_ov = max(max_fp_ov, (placed_all[i] ^ fp_m).volume())
            for j in range(i + 1, len(placed_all)):
                max_pair_ov = max(max_pair_ov, (placed_all[i] ^ placed_all[j]).volume())
        assert max_pair_ov == 0.0 and max_fp_ov == 0.0
        neighbor_clamp_collisions[mode_name] = {
            "eye_slide_mm": eye_mag,
            "mouth_slide_mm": mn_mag,
            "clamps_checked": len(placed_all),
            "max_clamp_to_clamp_overlap_mm3": round(max_pair_ov, 5),
            "max_clamp_to_faceplate_overlap_mm3": round(max_fp_ov, 5),
        }

    cpn_clamps = [
        placed_oled_clamp(clg_m, S["cpn_lg_x"], S["cpn_bay_y"] + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -1.50),
        placed_oled_clamp(clg_m, S["cpn_lg_x"], S["cpn_bay_y"] + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, +1.50),
        placed_oled_clamp(csm_m, S["cpn_sm_x"], S["cpn_bay_y"] + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -1.50),
        placed_oled_clamp(csm_m, S["cpn_sm_x"], S["cpn_bay_y"] + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, +1.50),
        placed_mouth_clamp(cmn_m, S["cpn_mn_x"], S["cpn_mn_y"], S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], S["oled_boss_z"], S["clamp_tab_t"], -1, +1.20),
        placed_mouth_clamp(cmn_m, S["cpn_mn_x"], S["cpn_mn_y"], S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], S["oled_boss_z"], S["clamp_tab_t"], +1, -1.20),
    ]
    cpn_clamps_overlap = 0.0
    for i in range(len(cpn_clamps)):
        cpn_clamps_overlap += (cpn_clamps[i] ^ cpn_m).volume()
        for j in range(i + 1, len(cpn_clamps)):
            cpn_clamps_overlap += (cpn_clamps[i] ^ cpn_clamps[j]).volume()
    assert cpn_clamps_overlap == 0.0

    # 5. Discrete Z-Shim Stack Verification WITH Actual Placed S04/S08 Meshes, M3x8 Screws & Positive Bearing Areas
    mux_pcb_m = box_manifold(
        S["mux_cx"] - scad_scalars["mux_pcb_w"] / 2,
        S["mux_cy"] - scad_scalars["mux_pcb_h"] / 2,
        S["mux_boss_z"] + 0.01,
        S["mux_cx"] + scad_scalars["mux_pcb_w"] / 2,
        S["mux_cy"] + scad_scalars["mux_pcb_h"] / 2,
        S["mux_boss_z"] + 1.60,
    )
    discrete_stacks = [
        ("Z1_nom_1p2mm", 1.20, 0.00, None, 0.00, None, True),
        ("Z1p_deep_1p2mm", 1.20, 0.40, s04_m, 0.40, s04_m, False),
        ("Z2_std_1p6mm", 1.60, 0.00, None, 0.40, s04_m, True),
        ("Z2p_deep_1p6mm", 1.60, 0.40, s04_m, 0.80, s08_m, False),
        ("Z3_thick_2p0mm", 2.00, 0.00, None, 0.80, s08_m, True),
    ]
    z_stack_reports: dict[str, dict] = {}
    for stack_id, pcb_t, seat_t, seat_m, boss_t, boss_m, include_mouths in discrete_stacks:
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

        # 5a. Eye bays (4 faceplate + 2 coupon)
        for bay_kind, host_mesh, host_only, bx, by in [
            ("ch0_lg_fp", fp_m + mux_pcb_m, fp_m, S["lg_offset_x"], S["lg_row_y"]),
            ("ch5_lg_fp", fp_m + mux_pcb_m, fp_m, -S["lg_offset_x"], S["lg_row_y"]),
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
                    assert a_bs >= 12.0 and a_bp >= (10.0 if is_lg else 6.0)
                    min_blade_to_seat_mm2 = min(min_blade_to_seat_mm2, a_bs)  # type: ignore[arg-type]
                    min_blade_to_pcb_mm2 = min(min_blade_to_pcb_mm2, a_bp)  # type: ignore[arg-type]
                else:
                    a_sp = contact_overlap_area_mm2(host_only, pcb_b, cx0, cy0, cx1, cy1, S["pcb_seat_z"])
                    assert a_sp >= (20.0 if is_lg else 12.0)
                    min_direct_seat_to_pcb_mm2 = min(min_direct_seat_to_pcb_mm2, a_sp)  # type: ignore[arg-type]

            boss_specs = [
                ("left_boss", bx - bdx, bmid + bstag, cl_l, boss_shims_pair[0] if boss_m is not None else None),
                ("right_boss", bx + bdx, bmid - bstag, cl_r, boss_shims_pair[1] if boss_m is not None else None),
            ]
            for bname, boss_x, boss_y, cl_one, bshim_one in boss_specs:
                if bshim_one is not None:
                    a_bsh = contact_overlap_area_mm2(host_only, bshim_one, boss_x - 4.5, boss_y - 4.5, boss_x + 4.5, boss_y + 4.5, S["oled_boss_z"])
                    a_shc = contact_overlap_area_mm2(bshim_one, cl_one, boss_x - 4.5, boss_y - 4.5, boss_x + 4.5, boss_y + 4.5, z_boss_eff)
                    assert a_bsh >= 12.0 and a_shc >= 14.0
                    min_boss_to_shim_mm2 = min(min_boss_to_shim_mm2, a_bsh)  # type: ignore[arg-type]
                    min_shim_to_clamp_mm2 = min(min_shim_to_clamp_mm2, a_shc)  # type: ignore[arg-type]
                else:
                    a_bc = contact_overlap_area_mm2(host_only, cl_one, boss_x - 4.5, boss_y - 4.5, boss_x + 4.5, boss_y + 4.5, S["oled_boss_z"])
                    assert a_bc >= 18.0
                    min_direct_boss_to_clamp_mm2 = min(min_direct_boss_to_clamp_mm2, a_bc)  # type: ignore[arg-type]

        # 5b. Mouth bays (2 faceplate + 1 coupon) for Z1, Z2, Z3 stacks (boss shims only, 0 seat shims)
        if include_mouths:
            for bay_kind, host_mesh, host_only, bx, by in [
                ("ch4_mn_fp", fp_m + mux_pcb_m, fp_m, S["mn_offset_x"], S["mn_row_y"]),
                ("ch2_mn_fp", fp_m + mux_pcb_m, fp_m, -S["mn_offset_x"], S["mn_row_y"]),
                ("mn_cpn", cpn_m, cpn_m, S["cpn_mn_x"], S["cpn_mn_y"]),
            ]:
                pcx = bx - S["mn_act_off_x"]
                pcy = by - S["mn_act_off_y"]
                bax = bx + S["mn_sym_x"] - S["mn_clamp_dx"]
                bay_a_y = by + S["mn_sym_y"] + S["mn_boss_dy"]
                bbx = bx + S["mn_sym_x"] + S["mn_clamp_dx"]
                bay_b_y = by + S["mn_sym_y"] - S["mn_boss_dy"]

                cl_a = placed_mouth_clamp(cmn_m, bx, by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], z_boss_eff + 0.01, S["clamp_tab_t"], -1, 0.0)
                cl_b = placed_mouth_clamp(cmn_m, bx, by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], z_boss_eff + 0.01, S["clamp_tab_t"], +1, 0.0)
                cl_both = cl_a + cl_b
                pcb_b = box_manifold(pcx - 19.00, pcy - 6.00, z_seat_eff + 0.01, pcx + 19.00, pcy + 6.00, z_seat_eff + pcb_t - 0.01)
                gl_b = box_manifold(pcx + 1.00 - 15.20, pcy - 0.08 - 5.85, z_seat_eff - 2.15, pcx + 1.00 + 15.20, pcy - 0.08 + 5.85, z_seat_eff - 0.01)
                sc_a = cylinder_z_manifold(bax, bay_a_y, screw_tip_z, z_under_head + 2.40, 1.40)
                sc_b = cylinder_z_manifold(bbx, bay_b_y, screw_tip_z, z_under_head + 2.40, 1.40)
                blind_slab = box_manifold(bax - 6.0, bay_b_y - 6.0, -1.0, bbx + 6.0, bay_a_y + 6.0, S["boss_blind_z"])
                assert ((sc_a + sc_b) ^ blind_slab).volume() == 0.0

                mn_shims: list[M.Manifold] = []
                if boss_m is not None:
                    # Handle points outboard -X (180 deg) on Boss A (-X/+Y) and outboard +X (0 deg) on Boss B (+X/-Y)
                    bs_a = placed_forked_shim(boss_m, bax, bay_a_y, S["oled_boss_z"] + 0.005, 180.0)
                    bs_b = placed_forked_shim(boss_m, bbx, bay_b_y, S["oled_boss_z"] + 0.005, 0.0)
                    mn_shims = [bs_a, bs_b]

                env_solids = host_mesh + cl_both + pcb_b + gl_b + sc_a + sc_b
                for idx_s, sm in enumerate(mn_shims):
                    ov = (sm ^ env_solids).volume()
                    for j_s in range(idx_s + 1, len(mn_shims)):
                        ov += (sm ^ mn_shims[j_s]).volume()
                    max_shim_ov = max(max_shim_ov, ov)
                    assert ov == 0.0, f"Mouth boss shim collision in {stack_id} on {bay_kind}: {ov} mm3"

                a_sp1 = contact_overlap_area_mm2(host_only, pcb_b, pcx - 16.5, pcy - 6.0, pcx - 14.2, pcy + 6.0, S["pcb_seat_z"])
                a_sp2 = contact_overlap_area_mm2(host_only, pcb_b, pcx + 17.5, pcy - 6.0, pcx + 19.0, pcy + 6.0, S["pcb_seat_z"])
                a_fa = contact_overlap_area_mm2(pcb_b, cl_a, pcx - 16.5, pcy - 6.0, pcx - 14.2, pcy + 6.0, z_seat_eff + pcb_t)
                a_fb = contact_overlap_area_mm2(pcb_b, cl_b, pcx + 17.5, pcy - 6.0, pcx + 19.0, pcy + 6.0, z_seat_eff + pcb_t)
                assert a_sp1 >= 12.0 and a_sp2 >= 10.0 and a_fa >= 6.0 and a_fb >= 6.0
                min_direct_seat_to_pcb_mm2 = min(min_direct_seat_to_pcb_mm2, a_sp1, a_sp2)  # type: ignore[arg-type]
                min_pcb_to_clamp_foot_mm2 = min(min_pcb_to_clamp_foot_mm2, a_fa, a_fb)

                for boss_x, boss_y, cl_one, bshim_one in [
                    (bax, bay_a_y, cl_a, mn_shims[0] if mn_shims else None),
                    (bbx, bay_b_y, cl_b, mn_shims[1] if mn_shims else None),
                ]:
                    if bshim_one is not None:
                        a_bsh = contact_overlap_area_mm2(host_only, bshim_one, boss_x - 4.5, boss_y - 4.5, boss_x + 4.5, boss_y + 4.5, S["oled_boss_z"])
                        a_shc = contact_overlap_area_mm2(bshim_one, cl_one, boss_x - 4.5, boss_y - 4.5, boss_x + 4.5, boss_y + 4.5, z_boss_eff)
                        assert a_bsh >= 12.0 and a_shc >= 14.0
                        min_boss_to_shim_mm2 = min(min_boss_to_shim_mm2, a_bsh)  # type: ignore[arg-type]
                        min_shim_to_clamp_mm2 = min(min_shim_to_clamp_mm2, a_shc)  # type: ignore[arg-type]
                    else:
                        a_bc = contact_overlap_area_mm2(host_only, cl_one, boss_x - 4.5, boss_y - 4.5, boss_x + 4.5, boss_y + 4.5, S["oled_boss_z"])
                        assert a_bc >= 18.0
                        min_direct_boss_to_clamp_mm2 = min(min_direct_boss_to_clamp_mm2, a_bc)  # type: ignore[arg-type]

        z_stack_reports[stack_id] = {
            "checked_pose_scope": "nominal_centered_pose_dx0_dy0_nominal_pcb_outline",
            "applies_to_mouth_bays": include_mouths,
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
            "min_single_support_direct_seat_to_pcb_area_mm2": round(min_direct_seat_to_pcb_mm2, 2) if min_direct_seat_to_pcb_mm2 is not None else None,
            "min_single_boss_to_shim_area_mm2": round(min_boss_to_shim_mm2, 2) if min_boss_to_shim_mm2 is not None else None,
            "min_single_boss_shim_to_clamp_area_mm2": round(min_shim_to_clamp_mm2, 2) if min_shim_to_clamp_mm2 is not None else None,
            "min_single_boss_direct_to_clamp_area_mm2": round(min_direct_boss_to_clamp_mm2, 2) if min_direct_boss_to_clamp_mm2 is not None else None,
            "min_single_support_pcb_to_clamp_foot_area_mm2": round(min_pcb_to_clamp_foot_mm2, 2),
        }
    print(f"  [PASS] All {len(z_stack_reports)} discrete Z-shim stacks verified for zero collision AND positive bearing across eye & mouth bays!")

    # 6. Mux MW1 Spacer + M3x8 Screws + Source-Derived Qwiic_Mux.brd Socket Bodies & 9 Mouth-Originating Corridors
    z_mux_top = S["mux_boss_z"] + 1.60
    mux_brd_info, mux_comps_m, socket_corridors = parse_mux_brd_components(MUX_BRD_PATH, S["mux_cx"], S["mux_cy"], z_mux_top)
    mux_holes_xy = [
        (S["mux_cx"] - S["mux_hole_dx"], S["mux_cy"] - S["mux_hole_dy"]),
        (S["mux_cx"] + S["mux_hole_dx"], S["mux_cy"] - S["mux_hole_dy"]),
        (S["mux_cx"] - S["mux_hole_dx"], S["mux_cy"] + S["mux_hole_dy"]),
        (S["mux_cx"] + S["mux_hole_dx"], S["mux_cy"] + S["mux_hole_dy"]),
    ]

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
    assert max(rec_ov_fp, rec_ov_pcb, rec_ov_comps) == 0.0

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
        assert max(ov_fp, ov_pcb, ov_pair) == 0.0
        if rot_deg in (0.0, 90.0, 180.0):
            assert ov_comps == 0.0
        else:
            assert ov_comps > 0.0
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
    assert mux_tip_z >= S["boss_blind_z"] + 0.59
    mux_heads = [cylinder_z_manifold(hx, hy, z_mux_screw_seat + 0.01, z_mux_screw_seat + 2.40, 2.85) for hx, hy in mux_holes_xy]
    mux_screw_heads_union = mux_heads[0] + mux_heads[1] + mux_heads[2] + mux_heads[3]
    assert ((mux_screw_heads_union ^ fp_m).volume() + (mux_screw_heads_union ^ mux_comps_m).volume()) == 0.0

    # Assemble faceplate + CXO1 + ALL 12 nominal OLED clamps (4x CLG1 + 4x CSM1 + 4x CMN1) + 4x MW1 + screw heads
    cxo_mat = trans(S["xiao_boss_x"], S["xiao_boss_y"], S["xiao_seat_z"] + S["xiao_pcb_t"] + 3.80) @ rot_x_180()
    cxo_placed = transform_manifold(cxo_m, cxo_mat)
    all_assembled_printed = fp_m + cxo_placed + mw1_nominal_union + mux_screw_heads_union
    for _, bx, by in lg_bays:
        all_assembled_printed = all_assembled_printed + placed_oled_clamp(clg_m, bx, by + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, 0.0)
        all_assembled_printed = all_assembled_printed + placed_oled_clamp(clg_m, bx, by + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, 0.0)
    for _, bx, by in sm_bays:
        all_assembled_printed = all_assembled_printed + placed_oled_clamp(csm_m, bx, by + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, 0.0)
        all_assembled_printed = all_assembled_printed + placed_oled_clamp(csm_m, bx, by + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], +1, 0.0)
    for _, bx, by in mn_bays:
        all_assembled_printed = all_assembled_printed + placed_mouth_clamp(cmn_m, bx, by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], S["oled_boss_z"], S["clamp_tab_t"], -1, 0.0)
        all_assembled_printed = all_assembled_printed + placed_mouth_clamp(cmn_m, bx, by, S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], S["oled_boss_z"], S["clamp_tab_t"], +1, 0.0)

    qwiic_port_checks: dict[str, dict] = {}
    selected_ports = {"ch0_plus_x", "ch1_plus_x", "ch2_plus_x", "ch4_minus_x", "ch5_minus_x", "ch6_minus_x", "J3_upper_MAIN_plus_y"}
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
            "role_in_six_screen_study": "active_six_screen_or_main_lead" if pname in selected_ports else "spare_accessible_port",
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
    print("  [PASS] MW1 Mux spacers + source-offset Qwiic_Mux.brd sockets + 9 mouth-originating Qwiic corridors verified!")

    # 7. Genuine Source-Shaped XIAO ESP32-S3 STEP Solids (38 solids: PCB substrate + 37 components) + Regression Check
    xiao_solids_meta, xiao_comp_mfs, xiao_pcb_mf = tessellate_xiao_step_manifolds(
        XIAO_STEP_PATH, S["xiao_usb_edge_x"], S["xiao_cy"], S["xiao_seat_z"]
    )
    fp_plus_cxo = fp_m + cxo_placed + cylinder_z_manifold(S["xiao_boss_x"], S["xiao_boss_y"], S["xiao_seat_z"] + S["xiao_pcb_t"] + 3.80, S["xiao_seat_z"] + S["xiao_pcb_t"] + 6.20, 2.85)
    max_xiao_comp_ov = 0.0
    for cmf in xiao_comp_mfs:
        max_xiao_comp_ov = max(max_xiao_comp_ov, (fp_plus_cxo ^ cmf).volume())
    assert max_xiao_comp_ov == 0.0, f"XIAO STEP component solid collided with faceplate/CXO1: {max_xiao_comp_ov} mm3"

    xiao_pcb_step_box = box_manifold(
        S["xiao_usb_edge_x"], S["xiao_cy"] - 8.89, S["xiao_seat_z"],
        S["xiao_usb_edge_x"] + 20.955, S["xiao_cy"] + 8.89, S["xiao_seat_z"] + S["xiao_pcb_t"],
    )
    ov_pcb_mesh_vs_fp = (xiao_pcb_mf ^ fp_m).volume()
    ov_pcb_mesh_vs_cxo = (xiao_pcb_mf ^ cxo_placed).volume()
    ov_pcb_box_vs_fp = (xiao_pcb_step_box ^ fp_m).volume()
    ov_pcb_box_vs_cxo = (xiao_pcb_step_box ^ cxo_placed).volume()
    assert max(ov_pcb_mesh_vs_fp, ov_pcb_mesh_vs_cxo, ov_pcb_box_vs_fp, ov_pcb_box_vs_cxo) < 0.005

    dx_edge_xiao = (S["xiao_usb_edge_x"] + S["xiao_pcb_len"]) - S["xiao_boss_x"]
    old_bad_foot_print = box_manifold(dx_edge_xiao - 1.15 - 1.05, -2.90, 3.80, dx_edge_xiao - 1.15 + 1.05, 2.90, 3.80 + S["xiao_pcb_t"])
    old_bad_cxo_placed = cxo_placed + transform_manifold(old_bad_foot_print, cxo_mat)
    reg_old_foot_ov_mm3 = (xiao_pcb_step_box ^ old_bad_cxo_placed).volume()
    assert reg_old_foot_ov_mm3 > 10.0

    xiao_rail_area = contact_overlap_area_mm2(
        fp_m, xiao_pcb_step_box, S["xiao_usb_edge_x"], S["xiao_cy"] - 8.89, S["xiao_usb_edge_x"] + 20.955, S["xiao_cy"] + 8.89, S["xiao_seat_z"]
    )
    xiao_jaw_area = contact_overlap_area_mm2(
        xiao_pcb_step_box, cxo_placed, S["xiao_usb_edge_x"], S["xiao_cy"] - 8.89, S["xiao_usb_edge_x"] + 20.955, S["xiao_cy"] + 8.89, S["xiao_seat_z"] + S["xiao_pcb_t"]
    )
    assert xiao_rail_area > 55.0 and xiao_jaw_area > 12.0

    usb_plug_overmold = box_manifold(-99.00, S["xiao_cy"] - 6.50, 4.80, S["xiao_usb_edge_x"] - 1.20, S["xiao_cy"] + 6.50, 12.20)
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
    print(f"  [PASS] XIAO STEP ({len(xiao_solids_meta)} solids) + PCB substrate + CXO1 bearing ({xiao_jaw_area:.2f} mm2) verified!")

    # 8. Clamp-Released +Z Vertical Removal Swept Path Verification across ALL THREE Bay Types (Large, Small, Mouth)
    lg_cl_out = placed_oled_clamp(clg_m, S["lg_offset_x"], S["lg_row_y"] + lg_by_mid_off, S["lg_boss_dx"], S["lg_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -1.50)
    lg_lift_sweep = box_manifold(S["lg_offset_x"] - 35.40 / 2, S["lg_row_y"] - 2.05 - 33.50 / 2, S["pcb_seat_z"] + 0.01, S["lg_offset_x"] + 35.40 / 2, S["lg_row_y"] - 2.05 + 33.50 / 2, 22.00)

    sm_cl_out = placed_oled_clamp(csm_m, S["sm_offset_x"], S["sm_row_y"] + sm_by_mid_off, S["sm_boss_dx"], S["sm_boss_stag_y"], S["oled_boss_z"], S["clamp_tab_t"], -1, -1.50)
    sm_lift_sweep = box_manifold(S["sm_offset_x"] - 14.00, S["sm_row_y"] - 2.10 - 14.00, S["pcb_seat_z"] + 0.01, S["sm_offset_x"] + 14.00, S["sm_row_y"] - 2.10 + 14.00, 22.00)

    mn_cl_out = placed_mouth_clamp(cmn_m, S["mn_offset_x"], S["mn_row_y"], S["mn_sym_x"], S["mn_sym_y"], S["mn_clamp_dx"], S["mn_boss_dy"], S["oled_boss_z"], S["clamp_tab_t"], -1, +1.20)
    mn_pcx = S["mn_offset_x"] - S["mn_act_off_x"]
    mn_pcy = S["mn_row_y"] - S["mn_act_off_y"]
    mn_lift_sweep = box_manifold(mn_pcx - 19.10, mn_pcy - 6.10, S["pcb_seat_z"] + 0.01, mn_pcx + 19.10, mn_pcy + 6.10, 22.00)

    ov_lg_cl_installed = (lg_cl_out ^ lg_lift_sweep).volume()
    ov_sm_cl_installed = (sm_cl_out ^ sm_lift_sweep).volume()
    ov_mn_cl_installed = (mn_cl_out ^ mn_lift_sweep).volume()
    ov_lg_cl_removed = (fp_m ^ lg_lift_sweep).volume()
    ov_sm_cl_removed = (fp_m ^ sm_lift_sweep).volume()
    ov_mn_cl_removed = (fp_m ^ mn_lift_sweep).volume()
    assert ov_lg_cl_installed > 0.0 and ov_sm_cl_installed > 0.0 and ov_mn_cl_installed > 0.0
    assert ov_lg_cl_removed == 0.0 and ov_sm_cl_removed == 0.0 and ov_mn_cl_removed == 0.0

    removal_path_checks = {
        "slide_only_blocks_straight_lift": True,
        "large_sweep_overlap_if_clamps_only_slid_outward_mm3": round(ov_lg_cl_installed, 2),
        "small_sweep_overlap_if_clamps_only_slid_outward_mm3": round(ov_sm_cl_installed, 2),
        "mouth_sweep_overlap_if_clamps_only_slid_outward_mm3": round(ov_mn_cl_installed, 2),
        "large_sweep_obstruction_with_clamps_removed_mm3": round(ov_lg_cl_removed, 5),
        "small_sweep_obstruction_with_clamps_removed_mm3": round(ov_sm_cl_removed, 5),
        "mouth_sweep_obstruction_with_clamps_removed_mm3": round(ov_mn_cl_removed, 5),
        "required_procedure": "Unthread and remove both M3x8 screws and lift off both clamps (CLG1 / CSM1 / CMN1) before lifting an OLED PCB straight up (+Z) out of its bay.",
    }

    # 9. Six-screen BOM & hardware plate count audit
    bom_doc = params_doc["fasteners_and_bom"]
    req_clamps = bom_doc["required_clamps_full_faceplate"]
    plate_counts = bom_doc["hardware_plate_3mf_counts"]
    assert len(lg_bays) == 2 and len(sm_bays) == 2 and len(mn_bays) == 2
    assert req_clamps == {"CLG1": 4, "CSM1": 4, "CMN1": 4, "CXO1": 1}
    assert bom_doc["required_mw1_mux_spacers"] == 4
    assert bom_doc["required_screws_full_six_screen_faceplate"] == 17
    for k_part, req_qty in {**req_clamps, "MW1": 4}.items():
        assert plate_counts[k_part] >= req_qty, f"Hardware plate short on {k_part}: {plate_counts[k_part]} < {req_qty}"

    report = {
        "generated_at_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "verification_scope": "digital_cad_step_eagle_and_manifold_boolean_only_unprinted",
        "physical_status": "not_tested_unprinted",
        "openscad_version": openscad_version,
        "scad_source": {"path": "cad/xiao_six_screen_faceplate.scad", "sha256": sha256_file(SCAD_PATH)},
        "parameters_json": {"path": "cad/parameters.json", "sha256": sha256_file(PARAMS_PATH), "scalar_count_verified_1to1": len(P)},
        "six_screen_bom_and_hardware_audit": {
            "display_bays_by_type": {"large_1p30_sh1106": 2, "small_0p96_gme12864_11": 2, "mouth_0p91_hosyond_v1p6": 2, "total_displays": 6},
            "omitted_live_rig_channel": "ch7 (intentionally absent from 6-screen faceplate CAD only; firmware unmodified)",
            "required_printed_hardware_full_plate": {**req_clamps, "MW1": 4},
            "supplied_on_six_screen_clamps_and_shims_3mf": plate_counts,
            "required_m3x8_screws_full_plate": 17,
        },
        "bed_compatibility": {
            "snapmaker_u1_270x270_mm": {
                "target": True,
                "fits_all_parts_and_plates": mesh_reports["faceplate"]["extents_mm"][0] <= 270.0 and mesh_reports["faceplate"]["extents_mm"][1] <= 270.0,
                "faceplate_min_xy_margin_per_side_mm": [
                    round((270.0 - mesh_reports["faceplate"]["extents_mm"][0]) / 2.0, 2),
                    round((270.0 - mesh_reports["faceplate"]["extents_mm"][1]) / 2.0, 2),
                ],
            },
            "bambu_a1_mini_180x180_mm": {
                "target": False,
                "fits_full_faceplate": mesh_reports["faceplate"]["extents_mm"][0] <= 180.0 and mesh_reports["faceplate"]["extents_mm"][1] <= 180.0,
                "fits_coupon_and_hardware_plates": mesh_reports["coupon_six_screen"]["extents_mm"][0] <= 180.0 and mesh_reports["coupon_six_screen"]["extents_mm"][1] <= 180.0,
                "note": "Full 172x204 mm 3-row faceplate intentionally exceeds 180 mm Y to preserve collision-free S04/S08 handles and 14.5 mm Mux corridors on Snapmaker U1.",
            },
        },
        "exported_meshes": mesh_reports,
        "label_moat_and_overhead_separation_checks": {
            "per_part_labels": label_separation_reports,
            "old_merged_ch6_ch1_at_0_26_negative_regression": old_ch6_ch1_reg,
        },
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
                "stroke_geometry_note": "Orthogonal monoline bars are 0.58-0.60 mm on compact CLG1/CSM1/CMN1 clamp spines (preserving open G/S counters) and 0.82-0.90 mm on larger parts; diagonal segments in M/W/N/R/X scale by 0.92. Per-character G-code toolpaths are verified separately in verification/text-legibility-and-toolpaths.json.",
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
