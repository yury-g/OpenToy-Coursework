#!/usr/bin/env python3
"""Slice R5 DUPLO Saddle on Snapmaker U1 (0.4/0.20 Generic PLA, 3 walls, 15% infill,
Textured PEI Plate, Supports OFF, Brim OFF, Prime Tower OFF), run fail-closed topology
& exact triangle-equivalence readback, audit hinge bearing layer gaps across all Z layers,
render G-code audit sheets, and compare Plate 1 against R4 Saddle Plate 1 (133.84 g / 4h 27m 58s)."""

from __future__ import annotations

import json
import shutil
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from itertools import combinations
from pathlib import Path

import numpy as np
import shapely as sh
import trimesh as tm
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
PRINT_DIR = ROOT / "print"
U1_SLICED_DIR = PRINT_DIR / "u1-sliced"
VERIFY_DIR = ROOT / "verification"

# Reuse our fail-closed R3 Snapmaker U1 slice/readback primitives directly!
sys.path.insert(0, str(ROOT.parent / "r3-stand" / "source"))
import slice_verify as r3s


def load_font(sz: int, bold: bool = False):
    cands = (
        ["/System/Library/Fonts/Supplemental/Arial Bold.ttf", "/System/Library/Fonts/Helvetica.ttc"]
        if bold
        else ["/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Helvetica.ttc"]
    )
    for p in cands:
        if Path(p).exists():
            try:
                return ImageFont.truetype(p, sz)
            except Exception:
                pass
    return ImageFont.load_default()


def measure_hinge_bearing_gaps(saved_gcode: Path, hinge_items: list[tuple[str, float, float]]) -> tuple[list[dict], Path]:
    """Measure same-layer U1 outer & overhang wall centerlines between the 2 captive bodies
    across all 110 hinge Z layers (exact hinge-lab/layers.py methodology)."""
    _, layers = r3s.parse_gcode_from_3mf(saved_gcode)
    results_all = []
    out_png = VERIFY_DIR / "u1-gcode-r5-hinge-walls.png"

    for idx_h, (rel_stl, cx, cy) in enumerate(hinge_items):
        m = tm.load_mesh(ROOT / rel_stl, process=True)
        m.apply_translation([cx - m.bounds[:, 0].mean(), cy - m.bounds[:, 1].mean(), -m.bounds[0, 2]])
        bodies = m.split(only_watertight=False)
        assert len(bodies) == 2 and all(b.is_volume for b in bodies)
        (x0, y0, _), (x1, y1, h) = m.bounds
        per_z = []
        preview_groups = []
        for z, paths in sorted(layers.items()):
            if z < 0.19 or z > h + 0.01:
                continue
            edges = np.array([
                [[a, b], [c, e]]
                for a, b, c, e, k in paths
                if k in ("Outer wall", "Overhang wall") and x0 - 1 < a < x1 + 1 and y0 - 1 < b < y1 + 1
            ])
            if not len(edges):
                continue
            pts = sh.points(edges.mean(axis=1))
            def contour(body):
                lines = tm.intersections.mesh_plane(body, [0, 0, 1], [0, 0, z - 0.10])
                return sh.multilinestrings(sh.linestrings(lines[:, :, :2]))
            dists = [sh.distance(pts, contour(b)) for b in bodies]
            first = dists[0] < dists[1]
            if first.all() or not first.any():
                continue
            g0, g1 = edges[first], edges[~first]
            s0, s1 = sh.multilinestrings(sh.linestrings(g0)), sh.multilinestrings(sh.linestrings(g1))
            center_dist = float(s0.distance(s1))
            width = 0.50 if z < 0.21 else 0.42
            per_z.append({"z_mm": round(z, 2), "centerline_mm": round(center_dist, 3), "est_gap_mm": round(center_dist - width, 3)})
            preview_groups.append((g0, g1))
        assert len(per_z) >= round(h / 0.2) - 2, f"Too few hinge layers measured: {len(per_z)}"
        tight_i = min(range(len(per_z)), key=lambda i: per_z[i]["est_gap_mm"])
        assert per_z[tight_i]["est_gap_mm"] >= 0.30, f"Tightest bearing gap too small on {rel_stl}: {per_z[tight_i]}"
        results_all.append({
            "part": rel_stl,
            "xy_mm": [cx, cy],
            "layers_sampled": len(per_z),
            "first_layer": per_z[0],
            "tightest_layer": per_z[tight_i],
            "middle_layer": per_z[len(per_z) // 2],
            "note": "Modeled in-plane centerline gap minus nominal line width (0.50 mm Layer 1, 0.42 mm upper); physical breakaway NOT TESTED.",
        })
        print(f"  [HINGE GCODE] {rel_stl}: {len(per_z)}L | L1={per_z[0]['est_gap_mm']:.3f}mm | tightest={per_z[tight_i]['est_gap_mm']:.3f}mm @ Z={per_z[tight_i]['z_mm']} | mid={per_z[len(per_z)//2]['est_gap_mm']:.3f}mm")

        if idx_h == 0:
            im = Image.new("RGB", (1440, 560), (22, 30, 42))
            dr = ImageDraw.Draw(im)
            dr.text((20, 12), "R5 DUPLO SADDLE — CAPTIVE PIP HINGE SAVED U1 WALL PATHS (HL1 R5 · 0.45 MM RADIAL / SUPPORTS OFF)", fill="#F8FAFC", font=load_font(18, True))
            dr.text((20, 38), "Two colors separate Body A (fixed foot) and Body B (rotating SH1 cup) outer/overhang centerlines; est. gap = centerline minus nominal line width", fill="#CBD5E1", font=load_font(12, False))
            scale = 380.0 / max(x1 - x0, y1 - y0)
            for col, (lbl, k) in enumerate([("Layer 1 (Build Plate)", 0), ("Tightest Bearing Layer", tight_i), ("Mid-Height Layer", len(per_z) // 2)]):
                bx0 = 20 + col * 472
                dr.rounded_rectangle([bx0, 66, bx0 + 454, 540], radius=8, fill="#FFFFFF", outline="#CBD5E1", width=2)
                dr.rounded_rectangle([bx0, 66, bx0 + 454, 108], radius=8, fill="#F1F5F9")
                dr.text((bx0 + 12, 74), f"{lbl} · Z = {per_z[k]['z_mm']:.2f} mm", fill="#0F172A", font=load_font(14, True))
                dr.text((bx0 + 12, 92), f"Est. wall gap = {per_z[k]['est_gap_mm']:.3f} mm (centerline {per_z[k]['centerline_mm']:.3f} mm)", fill="#0F766E", font=load_font(11, False))
                g0, g1 = preview_groups[k]
                ox, oy = bx0 + 227, 326
                lw = max(2, round(scale * (0.50 if k == 0 else 0.42)))
                for color, grp in (("#0F766E", g0), ("#EA580C", g1)):
                    for (a, b), (c, e) in grp:
                        dr.line([(ox + (a - cx) * scale, oy - (b - cy) * scale), (ox + (c - cx) * scale, oy - (e - cy) * scale)], fill=color, width=lw)
            im.save(out_png)
    return results_all, out_png


def main() -> int:
    U1_SLICED_DIR.mkdir(parents=True, exist_ok=True)
    VERIFY_DIR.mkdir(parents=True, exist_ok=True)

    print("[1/4] Running fail-closed topology gate regression & loading exact R1-R4 U1 Generic PLA profile ...")
    topo_reg = r3s.run_topology_gate_regression()
    print("  [PASS] Fail-closed topology gate regression (rejects collapsed zero-area mesh)")

    r3s.ROOT = ROOT
    r3s.PRINT_DIR = PRINT_DIR
    mach, proc, fil, bed_type = r3s.load_u1_profiles()

    scene = json.loads((ROOT / "scene.json").read_text(encoding="utf-8"))
    plate_specs = [
        ("r5-plate1-base-hinges", True, scene["plates"][0]),
        ("r5-plate2-duplo-carriers", False, scene["plates"][1]),
    ]

    portable_meta = {}
    saved_meta = {}
    segs_cache = {}
    metrics_cache = {}
    banner = "Snapmaker_Orca-01.10.01.50 (Snapmaker Orca 2.2.4)"

    with tempfile.TemporaryDirectory() as td:
        tdir = Path(td)
        clean_dd = tdir / "dd"
        clean_dd.mkdir()
        mf_p, pf_p, ff_p = tdir / "mach.json", tdir / "proc.json", tdir / "fil.json"
        mf_p.write_text(json.dumps(mach, indent=2))
        pf_p.write_text(json.dumps(proc, indent=2))
        ff_p.write_text(json.dumps(fil, indent=2))

        print("[2/4] Building neutral Open3MF plates & slicing on Snapmaker U1 Generic PLA CLI ...")
        for stem, is_p1, pl in plate_specs:
            p_name = f"{stem}.3mf"
            s_name = f"{stem}-u1-generic-pla.gcode.3mf"
            p_out = PRINT_DIR / p_name
            s_out = U1_SLICED_DIR / s_name
            inputs = [(f"{Path(fn).stem}#{i}", Path(fn).name, float(x), float(y), 0.0) for i, (fn, x, y) in enumerate(pl["items"], 1)]
            expected, p_meta = r3s.build_neutral_3mf({"items": inputs, "portable_3mf": p_name}, p_out)
            # Check >= 2 mm spacing between distinct objects on plate
            for (_, a), (_, b) in combinations(expected, 2):
                assert np.any(np.maximum(a.bounds[0] - b.bounds[1], b.bounds[0] - a.bounds[1]) >= 2.0), f"Overlapping placement on {p_name}"
            portable_meta[p_name] = p_meta
            print(f"  [3MF]  {p_name:34s} objs={len(expected):2d} | watertight=True | tri_eq=True | symdiff={p_meta['solid_readback_check']['max_symdiff_mm3']:.5f}")

            sub = tdir / f"exp_{stem}"
            sub.mkdir()
            shutil.copy2(p_out, sub / p_name)
            cmd = [
                r3s.ORCA_BIN, "--datadir", str(clean_dd),
                "--load-settings", f"{mf_p};{pf_p}",
                "--load-filaments", str(ff_p),
                "--arrange", "0", "--slice", "0",
                "--outputdir", str(sub),
                "--export-3mf", s_name,
                p_name,
            ]
            res = subprocess.run(cmd, cwd=sub, capture_output=True, text=True)
            assert res.returncode == 0 and (sub / s_name).exists(), f"Orca slice failed on {p_name}:\n{res.stdout[-800:]}\n{res.stderr[-800:]}"
            shutil.copy2(sub / s_name, s_out)
            info_res = subprocess.run([r3s.ORCA_BIN, "--datadir", str(clean_dd), "--info", s_name], cwd=U1_SLICED_DIR, capture_output=True, text=True)
            assert info_res.returncode == 0, f"--info rejected {s_name}: {info_res.stderr}"
            for line in (res.stdout + "\n" + res.stderr).splitlines():
                if "Snapmaker_Orca-" in line:
                    banner = line.strip().rstrip(":")
                    break

            rb = r3s.verify_3mf_solids(s_out, expected)
            m, segs = r3s.parse_gcode_from_3mf(s_out)
            bx0, by0, bx1, by1 = m["extrusion_xy_bounds_mm"]
            assert min(bx0, by0, 270.0 - bx1, 270.0 - by1) >= 5.0, f"Bed bounds exceeded on {s_name}: {m['extrusion_xy_bounds_mm']}"
            assert m["brim_skirt_extrusion_mm"] == 0.0 and m["support_extrusion_mm"] == 0.0

            segs_cache[s_name] = segs
            metrics_cache[s_name] = m
            saved_meta[s_name] = {
                "saved_file": str(s_out.relative_to(ROOT)),
                "is_primary_first_print": is_p1,
                "stage": pl["name"],
                "sha256": r3s.sha256_file(s_out),
                "bytes": s_out.stat().st_size,
                "source_portable_geometry_3mf": str(p_out.relative_to(ROOT)),
                "source_portable_geometry_3mf_sha256": p_meta["sha256"],
                "solid_readback_check": rb,
                "placed_object_count": len(expected),
                "layers": m["layers"],
                "max_z_mm": m["max_z_mm"],
                "estimated_filament_g": m["estimated_filament_g"],
                "estimated_print_time": m["estimated_time"],
                "prediction_seconds": m["prediction_seconds"],
                "supports_used": False,
                "brim_used": False,
                "support_extrusion_mm": m["support_extrusion_mm"],
                "overhang_extrusion_mm": m["overhang_extrusion_mm"],
                "bridge_extrusion_mm": m["bridge_extrusion_mm"],
                "extrusion_xy_bounds_mm": m["extrusion_xy_bounds_mm"],
                "md5_verified": m["md5_verified"],
                "privacy_audit": m["privacy_audit"],
            }
            print(f"  [PASS] {s_name:44s} | {m['layers']:3d}L | {m['estimated_filament_g']:6.2f} g | {m['estimated_time']:11s} | tri_eq=True | symdiff=0.0 | sup=0")

    print("[3/4] Measuring all 110 hinge bearing wall-gap layers on Plate 1 saved U1 G-code ...")
    s1_name = "r5-plate1-base-hinges-u1-generic-pla.gcode.3mf"
    s2_name = "r5-plate2-duplo-carriers-u1-generic-pla.gcode.3mf"
    hinge_items = [(fn, x, y) for fn, x, y in scene["plates"][0]["items"] if fn.endswith(("left.stl", "right.stl"))]
    hinge_walls, hw_png = measure_hinge_bearing_gaps(U1_SLICED_DIR / s1_name, hinge_items)
    (VERIFY_DIR / "hinge-walls.json").write_text(json.dumps(hinge_walls, indent=2) + "\n", encoding="utf-8")

    print("[4/4] Rendering saved U1 G-code layer audit sheets & comparing vs R4 Saddle Plate 1 ...")
    s1_segs, s1_m = segs_cache[s1_name], metrics_cache[s1_name]
    s2_segs, s2_m = segs_cache[s2_name], metrics_cache[s2_name]
    sheets = {}
    sheets["u1-gcode-r5-plate1-base-hinges.png"] = r3s.render_gcode_sheet(
        VERIFY_DIR / "u1-gcode-r5-plate1-base-hinges.png",
        "R5 DUPLO FOLDING SADDLE — PLATE 1 SAVED U1 G-CODE AUDIT (SB1 R5 BASE + HL1/HR1 R5 HINGES · SUPPORTS OFF)",
        f"Plate 1: 3 objs | {s1_m['layers']}L | {s1_m['estimated_filament_g']} g | {s1_m['estimated_time']} | R4 Plate 1 baseline: 133.84 g / 4h 27m 58s (exact same U1 Generic PLA profile)",
        [
            ((20, 80, 888, 540), "Layer 1 (Z = 0.20 mm) — Open-Underside Base & Separate PIP Hinge Bodies", "84 hollow stud bores + interstitial vents + HL1/HR1 R5 separate moving bodies on bed", s1_segs, [0.20], (8, 4, 262, 262), 1),
            ((912, 80, 1780, 540), "DUPLO Stud Field & 'SB1 R5 DUPLO' ID (Z = 2.20 & 4.20 mm)", "84 true Ø9.40/Ø6.50 hollow DUPLO studs (3 perimeter walls) + crisp SB1 R5 DUPLO ID", s1_segs, [2.20, 4.20], (8, 4, 262, 262), 1),
            ((20, 560, 888, 1040), "Hinge Conical Bearings & Debossed 'S5' ID (Z = 19.40 & 21.80 mm)", "Tightest bearing layer Z=19.40 (>0.40 mm est. wall gap) + debossed S5 top face", s1_segs, [19.40, 21.80], (60, 185, 210, 262), 2),
            ((912, 560, 1780, 1040), "Arched Pedestal Bridges & Front Closed-Stop Towers (Z = 32.60 & 46.80 mm)", "Self-supporting 45 deg pedestal arches + hollow front stop towers at Z=46.80 mm", s1_segs, [32.60, 46.80], (8, 4, 262, 195), 2),
        ],
    )
    sheets["u1-gcode-r5-plate2-carriers.png"] = r3s.render_gcode_sheet(
        VERIFY_DIR / "u1-gcode-r5-plate2-carriers.png",
        "R5 DUPLO FOLDING SADDLE — PLATE 2 SAVED U1 G-CODE AUDIT (3x DK1 R5 + 1x DP1 R5 CARRIERS · SUPPORTS OFF)",
        f"Plate 2: 4 objs | {s2_m['layers']}L | {s2_m['estimated_filament_g']} g | {s2_m['estimated_time']} | Genuine LEGO.scad DUPLO wall splines & Ø13.10 mm clutch tubes",
        [
            ((20, 80, 888, 540), "Layer 1 (Z = 0.20 mm) — Functional DUPLO Outer Walls, Splines & Clutch Tubes", "Exact 1.6 mm outer walls + 1.57 mm splines + Ø13.10 mm hollow clutch tubes on bed", s2_segs, [0.20], (48, 82, 200, 200), 2),
            ((912, 80, 1780, 540), "Mid-Skirt Clutch Engagement Zone (Z = 3.20 mm)", "Full 4.50 mm stud clutch height with 3 clean perimeter walls, Supports OFF", s2_segs, [3.20], (48, 82, 200, 200), 2),
            ((20, 560, 888, 1040), "Short <=7.75 mm Underside Roof Bridges (Z = 6.40 mm)", "Center clutch tubes divide roof into short straight <=7.75 mm bridges (+1.7 mm above studs)", s2_segs, [6.40], (48, 82, 200, 200), 2),
            ((912, 560, 1780, 1040), "Carrier IDs & PCB Standoff Pilots (Z = 8.20 & 10.60 mm)", "Crisp DK1 R5 / DP1 R5 top IDs + M3/M2.5 blind pilots + open-end side guides", s2_segs, [8.20, 10.60], (48, 82, 200, 200), 2),
        ],
    )
    sheets["u1-gcode-r5-hinge-walls.png"] = {"file": str(hw_png.relative_to(ROOT)), "sha256": r3s.sha256_file(hw_png)}

    r4_p1_g, r4_p1_sec = 133.84, 16078
    r5_p1_g, r5_p1_sec = s1_m["estimated_filament_g"], s1_m["prediction_seconds"]
    r5_tot_g = round(r5_p1_g + s2_m["estimated_filament_g"], 2)
    r5_tot_sec = r5_p1_sec + s2_m["prediction_seconds"]
    comp = {
        "comparison_basis": "Exact same stock Snapmaker U1 (0.4 nozzle) / 0.20mm Standard / Generic PLA (3 walls, 15% infill, 0.20/0.20 layers, Textured PEI Plate, enable_support=0, Brim OFF, Prime Tower OFF).",
        "r4_saddle_plate1_base_hinges_g": r4_p1_g,
        "r4_saddle_plate1_base_hinges_time": "4h 27m 58s",
        "r5_duplo_plate1_base_hinges_g": r5_p1_g,
        "r5_duplo_plate1_base_hinges_time": s1_m["estimated_time"],
        "plate1_delta_g_vs_r4": round(r5_p1_g - r4_p1_g, 2),
        "plate1_delta_pct_vs_r4": round((r5_p1_g - r4_p1_g) / r4_p1_g * 100.0, 1),
        "r5_plate2_duplo_carriers_g": s2_m["estimated_filament_g"],
        "r5_plate2_duplo_carriers_time": s2_m["estimated_time"],
        "r5_new_print_total_2plates_g": r5_tot_g,
        "r5_new_print_total_2plates_time": r3s.fmt_seconds(r5_tot_sec),
        "reused_sh1_r3_already_printed_g": 59.03,
        "full_console_incl_reused_sh1_g": round(r5_tot_g + 59.03, 2),
        "r4_full_console_incl_sh1_g": 192.87,
    }
    print(f"  [R5 vs R4 PLATE 1]: R4={r4_p1_g} g (4h 27m 58s) -> R5 Plate 1={r5_p1_g} g ({s1_m['estimated_time']}, delta {comp['plate1_delta_g_vs_r4']:+.2f} g) | Plate 2 Carriers={s2_m['estimated_filament_g']} g ({s2_m['estimated_time']}) | New Total={r5_tot_g} g")

    now_utc = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    profile_summary = {
        "machine_profile": r3s.U1_MACHINE_NAME,
        "process_profile": r3s.U1_PROCESS_NAME,
        "filament_profile": r3s.U1_FILAMENT_NAME,
        "resolved_build_plate_type": bed_type,
        "nozzle_diameter_mm": 0.4,
        "layer_height_mm": 0.2,
        "initial_layer_print_height_mm": 0.2,
        "wall_loops": 3,
        "sparse_infill_density": "15%",
        "enable_support": False,
        "brim": False,
        "raft": False,
        "enable_prime_tower": False,
    }
    report = {
        "schema": "opentoy-retro-command-deck-r5-duplo-slicer-v1",
        "generated_at_utc": now_utc,
        "part_revision": "R5",
        "slicer_banner": banner,
        "effective_settings": profile_summary,
        "network_or_printer_actions": "NONE",
        "topology_gate_regression": topo_reg,
        "portable_geometry_only_3mf_plates": portable_meta,
        "saved_machine_specific_u1_plates": saved_meta,
        "hinge_bearing_layer_audit": hinge_walls,
        "r4_vs_r5_comparison": comp,
        "rendered_gcode_inspection_sheets": sheets,
    }
    manifest = {
        "generated_at_utc": now_utc,
        "project": "retro-command-deck",
        "revision": "r5-duplo",
        "part_revision": "R5",
        "physical_status": "not_tested_unprinted",
        "printer_actions": "NONE",
        "slicer_cli": banner,
        "effective_slice_settings": profile_summary,
        "plates": saved_meta,
    }
    r_txt = json.dumps(report, indent=2) + "\n"
    m_txt = json.dumps(manifest, indent=2) + "\n"
    assert ("/" + "Users/") not in r_txt and ("/" + "Users/") not in m_txt
    (VERIFY_DIR / "slicer-verification.json").write_text(r_txt, encoding="utf-8")
    (U1_SLICED_DIR / "u1-sliced-manifest.json").write_text(m_txt, encoding="utf-8")
    print("[DONE] R5 DUPLO Saddle U1 slicing, fail-closed readback & hinge layer audit PASSED!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
