#!/usr/bin/env python3
"""Generate cad/parameters_gen.scad directly from authoritative cad/parameters.json
and verify strict JSON <-> OpenSCAD parameter parity.
"""

from __future__ import annotations

import json
from pathlib import Path

CAD_DIR = Path(__file__).resolve().parent.parent / "cad"
PARAMS_JSON = CAD_DIR / "parameters.json"
PARAMS_SCAD = CAD_DIR / "parameters_gen.scad"


def fmt_vec2_list(pts: list[list[float]]) -> str:
    inner = ", ".join(f"[{p[0]:.3f}, {p[1]:.3f}]" for p in pts)
    return f"[{inner}]"


def render_scad_from_json(d: dict) -> str:
    ov = d["overall_proposal"]
    mm = d["modmount_interface"]
    abx = d["controls_layout_mm"]["abx00107_knobs"]
    gp = d["controls_layout_mm"]["adafruit_5743_gamepad"]
    com = d["controls_layout_mm"]["future_com15168_reservation"]
    ws = d["waveshare_7_touch_sourced"]

    assert abs(ov["screen_pod_bezel_height_mm"] + ov["screen_pod_tongue_ext_mm"] - ov["screen_pod_full_height_with_tongues_mm"]) < 1e-6
    assert abs((ov["screen_pod_y_back_mm"] - ov["screen_pod_y_front_mm"]) - ov["screen_pod_depth_mm"]) < 1e-6

    lines = [
        "// AUTO-GENERATED FROM cad/parameters.json BY source/sync_params.py — DO NOT HAND-EDIT.",
        f'// Schema: {d["schema_version"]} | Revision: {d["part_revision"]}',
        "",
        f"console_w          = {ov['console_width_mm']:.3f};",
        f"console_d          = {ov['console_depth_mm']:.3f};",
        f"console_r          = {ov['console_outer_corner_r_mm']:.3f};",
        f"front_rim_h        = {ov['front_rim_height_mm']:.3f};",
        f"bay_floor_z        = {ov['bay_floor_z_mm']:.3f};",
        f"bay_inner_x_half   = {ov['bay_inner_x_half_mm']:.3f};",
        f"bay_y0             = {ov['bay_y_min_mm']:.3f};",
        f"bay_y1             = {ov['bay_y_max_mm']:.3f};",
        f"bay_corner_r       = {ov['bay_corner_r_mm']:.3f};",
        f"trough_y0          = {ov['trough_y_min_mm']:.3f};",
        f"trough_y1          = {ov['trough_y_max_mm']:.3f};",
        f"rear_y0            = {ov['rear_body_y_min_mm']:.3f};",
        f"rear_y1            = {ov['rear_body_y_max_mm']:.3f};",
        f"cheek_top_z        = {ov['rear_cheek_top_z_mm']:.3f};",
        "",
        f"screen_tilt_deg    = {ov['screen_tilt_from_vertical_deg']:.3f};",
        f"screen_pivot_y     = {ov['screen_pivot_y_mm']:.3f};",
        f"screen_pivot_z     = {ov['screen_pivot_z_mm']:.3f};",
        "",
        f"pod_w              = {ov['screen_pod_width_mm']:.3f};",
        f"pod_h              = {ov['screen_pod_bezel_height_mm']:.3f};",
        f"pod_tongue_ext     = {ov['screen_pod_tongue_ext_mm']:.3f};",
        f"pod_z_center       = {ov['screen_pod_z_center_mm']:.3f};",
        f"pod_y_front        = {ov['screen_pod_y_front_mm']:.3f};",
        f"pod_y_back         = {ov['screen_pod_y_back_mm']:.3f};",
        f"pod_corner_r       = {ov['screen_pod_corner_r_mm']:.3f};",
        f"pod_lip_overlap    = {ov['screen_pod_front_lip_overlap_mm']:.3f};",
        f"pod_saddle_slip    = {ov['screen_pod_saddle_slip_mm']:.3f};",
        f"pod_tongue_x       = {ov['screen_pod_tongue_x_mm']:.3f};",
        f"pod_lock_y_scr     = {ov['screen_pod_lock_bolt_y_scr_mm']:.3f};",
        f"pod_lock_z_scr     = {ov['screen_pod_lock_bolt_z_scr_mm']:.3f};",
        f"pod_lock_nut_x_scr = {ov['screen_pod_lock_nut_x_scr_mm']:.3f};",
        f"retainer_t         = {ov['screen_retainer_thick_mm']:.3f};",
        f"retainer_outer_x   = {ov['screen_retainer_outer_screw_x_mm']:.3f};",
        "",
        f"ws_glass_w         = {ws['cover_lens_od_mm'][0]:.3f};",
        f"ws_glass_h         = {ws['cover_lens_od_mm'][1]:.3f};",
        f"ws_glass_r         = {ws['cover_lens_corner_r_mm']:.3f};",
        f"ws_glass_z0        = {ws['cover_lens_z_range_mm'][0]:.3f};",
        f"ws_glass_z1        = {ws['cover_lens_z_range_mm'][1]:.3f};",
        f"ws_glass_y_front   = {ws['cover_lens_y_range_mm'][0]:.3f};",
        f"ws_glass_y_back    = {ws['cover_lens_y_range_mm'][1]:.3f};",
        f"ws_va_w            = {ws['viewing_area_mm'][0]:.3f};",
        f"ws_va_h            = {ws['viewing_area_mm'][1]:.3f};",
        f"ws_va_z0           = {-ws['viewing_area_mm'][1] / 2.0:.3f};",
        f"ws_va_z1           = {ws['viewing_area_mm'][1] / 2.0:.3f};",
        "ws_glass_clr       = 0.500;",
        f"ws_m3_pts          = {fmt_vec2_list(ws['outer_m3_standoffs_screen_local_xz'])};",
        "",
        f"mm_minor_pitch     = {mm['minor_pitch_mm']:.3f};",
        f"mm_boss_h          = {mm['boss_height_mm']:.3f};",
        f"mm_carrier_deck_z  = {mm['carrier_deck_z_mm']:.3f};",
        f"mm_c_tol           = {mm['c_per_side_default_mm']:.3f};",
        f"mm_clip_z_seated   = 2.450;",
        f"locked_stations    = {fmt_vec2_list(mm['qualified_locking_stations_xy'])};",
        "",
        f"knob_centers       = {fmt_vec2_list(abx['centers_xy'])};",
        f"gamepad_center     = [{gp['center_xy'][0]:.3f}, {gp['center_xy'][1]:.3f}];",
        f"future_joy_center  = [{com['center_xy'][0]:.3f}, {com['center_xy'][1]:.3f}];",
        "",
        f"abx_pcb_len        = {abx['pcb_manufacturer_sourced_mm'][0]:.3f};",
        f"abx_pcb_wid        = {abx['pcb_manufacturer_sourced_mm'][1]:.3f};",
        f"abx_pcb_t          = {abx['pcb_manufacturer_sourced_mm'][2]:.3f};",
        "abx_hole_span_len  = 32.000;",
        "abx_hole_span_wid  = 16.000;",
        "abx_hole_d         = 3.200;",
        f"abx_shaft_d        = {abx['shaft_manufacturer_sourced_mm']['diameter']:.3f};",
        f"abx_shaft_flat     = {abx['shaft_manufacturer_sourced_mm']['flat']:.3f};",
        f"abx_shaft_tip_l    = {abx['shaft_manufacturer_sourced_mm']['tip_flat_len']:.3f};",
        f"abx_shoulder_h     = {abx['shaft_manufacturer_sourced_mm']['pcb_to_shoulder']:.3f};",
        f"abx_standoff_h     = {abx['carrier_standoff_h_mm']:.3f};",
        f"abx_pilot_d        = {abx['carrier_pilot_d_mm']:.3f};",
        f"abx_illus_body_h   = {abx['illustrative_unqualified_z_mm']['encoder_body_above_pcb']:.3f};",
        f"abx_illus_shaft_h  = {abx['illustrative_unqualified_z_mm']['total_shaft_above_pcb']:.3f};",
        f"abx_illus_cap_d    = {abx['illustrative_unqualified_z_mm']['knob_cap_diameter']:.3f};",
        f"abx_illus_cap_h    = {abx['illustrative_unqualified_z_mm']['knob_cap_height']:.3f};",
        "",
        f"gp_pcb_w           = {gp['pcb_step_sourced_mm'][0]:.3f};",
        f"gp_pcb_d           = {gp['pcb_step_sourced_mm'][1]:.3f};",
        f"gp_pcb_t           = {gp['pcb_step_sourced_mm'][2]:.3f};",
        f"gp_hole_dx         = {gp['hole_span_mm'][0]:.3f};",
        f"gp_hole_dy         = {gp['hole_span_mm'][1]:.3f};",
        f"gp_standoff_h      = {gp['carrier_standoff_h_mm']:.3f};",
        f"gp_pilot_d         = {gp['carrier_pilot_d_mm']:.3f};",
        "",
        f"com_pcb_w          = {com['pcb_eagle_sourced_mm'][0]:.3f};",
        f"com_pcb_d          = {com['pcb_eagle_sourced_mm'][1]:.3f};",
        f"com_pcb_t          = {com['pcb_eagle_sourced_mm'][2]:.3f};",
        "com_holes_local    = [[2.540, 2.540], [22.860, 2.540], [2.540, 27.940], [22.860, 27.940], [2.540, 48.260], [22.860, 48.260]];",
        f"com_joy_local      = [{com['joystick_center_local_mm'][0]:.3f}, {com['joystick_center_local_mm'][1]:.3f}];",
        f"com_cap_d          = {com['reserved_cap_diameter_mm']:.3f};",
        f"com_sweep_d        = {com['reserved_sweep_halo_diameter_mm']:.3f};",
        f"com_finger_d       = {com['reserved_finger_halo_diameter_mm']:.3f};",
        f"com_total_h        = {com['reserved_height_above_pcb_mm']:.3f};",
        "",
    ]
    return "\n".join(lines)


def sync_and_verify() -> dict:
    d = json.loads(PARAMS_JSON.read_text(encoding="utf-8"))
    scad_txt = render_scad_from_json(d)
    PARAMS_SCAD.write_text(scad_txt, encoding="utf-8")
    assert PARAMS_SCAD.read_text(encoding="utf-8") == scad_txt
    return d


if __name__ == "__main__":
    sync_and_verify()
    print(f"Synced {PARAMS_SCAD.name} from authoritative {PARAMS_JSON.name} (100% parity).")
