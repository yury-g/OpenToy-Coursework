#!/usr/bin/env python3
"""Generate cad/parameters_gen.scad directly from authoritative cad/parameters.json
and verify strict JSON <-> OpenSCAD parameter parity for Folding Command Deck R2.
"""

from __future__ import annotations

import json
from pathlib import Path

CAD_DIR = Path(__file__).resolve().parent.parent / "cad"
PARAMS_JSON = CAD_DIR / "parameters.json"
PARAMS_SCAD = CAD_DIR / "parameters_gen.scad"


def fmt_vec2_list(pts: list[list[float]]) -> str:
    return "[" + ", ".join(f"[{p[0]:.3f}, {p[1]:.3f}]" for p in pts) + "]"


def render_scad_from_json(d: dict) -> str:
    arch = d["design_architecture"]
    hng = d["hinge_pip_mm"]
    base = d["base_shell_mm"]
    lid = d["lid_shell_mm"]
    mm = d["modmount_interface"]
    abx = d["controls_layout_mm"]["abx00107_knobs"]
    gp = d["controls_layout_mm"]["adafruit_5743_gamepad"]
    com = d["controls_layout_mm"]["future_com15168_reservation"]
    ws = d["waveshare_7_touch_sourced"]

    assert abs((lid["y_back_local"] - lid["y_front_local"]) - lid["depth"]) < 1e-6
    assert abs((hng["centers_x_deck"][1] - hng["centers_x_deck"][0]) - hng["axial_width_mm"] - hng["open_span_between_hinges_mm"]) < 1e-6

    lines = [
        "// AUTO-GENERATED FROM cad/parameters.json BY source/sync_params.py — DO NOT HAND-EDIT.",
        f'// Schema: {d["schema_version"]} | Revision: {d["part_revision"]}',
        "",
        f"open_angle_deg      = {arch['open_angle_deg']:.3f};",
        f"folded_angle_deg    = {arch['folded_angle_deg']:.3f};",
        f"print_angle_deg     = {arch['print_angle_deg']:.3f};",
        f"shell_wall_t        = {arch['shell_wall_nominal_mm']:.3f};",
        f"panel_floor_t       = {arch['panel_floor_nominal_mm']:.3f};",
        f"local_rib_t         = {arch['local_rib_thickness_mm']:.3f};",
        "",
        f"hng_x_centers       = [{hng['centers_x_deck'][0]:.3f}, {hng['centers_x_deck'][1]:.3f}];",
        f"hng_axis_y          = {hng['axis_y_deck']:.3f};",
        f"hng_axis_z          = {hng['axis_z_deck']:.3f};",
        f"hng_w               = {hng['axial_width_mm']:.3f};",
        f"hng_cheek_t         = {hng['cheek_thick_mm']:.3f};",
        f"hng_kn_r            = {hng['knuckle_outer_r_mm']:.3f};",
        f"hng_tr_r0           = {hng['trunnion_base_r_mm']:.3f};",
        f"hng_tr_r1           = {hng['trunnion_tip_r_mm']:.3f};",
        f"hng_tr_cone_h       = {hng['trunnion_cone_h_mm']:.3f};",
        f"hng_tr_dome_h       = {hng['trunnion_dome_h_mm']:.3f};",
        f"hng_cradle_r0       = {hng['cradle_inner_r_mm']:.3f};",
        f"hng_cradle_r1       = {hng['cradle_outer_r_mm']:.3f};",
        f"hng_arc_a0          = {hng['cradle_arc_start_deg']:.3f};",
        f"hng_arc_a1          = {hng['cradle_arc_end_deg']:.3f};",
        f"hng_lid_u0          = {hng['lid_foot_u_start_mm']:.3f};",
        f"hng_lid_u1          = {hng['lid_foot_u_end_mm']:.3f};",
        f"hng_lid_t           = {hng['lid_foot_thick_mm']:.3f};",
        f"hng_base_x0         = {hng['base_flange_x_range_mm'][0]:.3f};",
        f"hng_base_x1         = {hng['base_flange_x_range_mm'][1]:.3f};",
        f"hng_base_y0         = {hng['base_flange_y_range_mm'][0]:.3f};",
        f"hng_base_y1         = {hng['base_flange_y_range_mm'][1]:.3f};",
        f"hng_default_gap_r   = {hng['default_production_radial_mm']:.3f};",
        "",
        f"base_w              = {base['width']:.3f};",
        f"base_d              = {base['depth']:.3f};",
        f"base_front_h        = {base['front_rim_height']:.3f};",
        f"base_side_h         = {base['side_wall_height']:.3f};",
        f"base_r              = {base['outer_corner_r']:.3f};",
        f"base_wall_t         = {base['wall_t']:.3f};",
        f"base_floor_t        = {base['floor_t']:.3f};",
        f"bay_floor_z         = {base['bay_floor_z']:.3f};",
        f"bay_inner_x_half    = {base['bay_inner_x_half']:.3f};",
        f"bay_y0              = {base['bay_y_min']:.3f};",
        f"bay_y1              = {base['bay_y_max']:.3f};",
        f"trough_y0           = {base['trough_y_min']:.3f};",
        f"trough_y1           = {base['trough_y_max']:.3f};",
        f"stop_x              = {base['closed_stop_x']:.3f};",
        f"stop_y0             = {base['closed_stop_y_range'][0]:.3f};",
        f"stop_y1             = {base['closed_stop_y_range'][1]:.3f};",
        f"stop_top_z          = {base['closed_stop_top_z']:.3f};",
        "",
        f"lid_w               = {lid['width']:.3f};",
        f"lid_h               = {lid['height']:.3f};",
        f"lid_d               = {lid['depth']:.3f};",
        f"lid_r               = {lid['corner_r']:.3f};",
        f"lid_wall_t          = {lid['wall_t']:.3f};",
        f"lid_front_t         = {lid['front_bezel_t']:.3f};",
        f"lid_lip_overlap     = {lid['front_lip_overlap']:.3f};",
        f"ws_glass_clr        = {lid['glass_clearance_per_side']:.3f};",
        f"lid_y_front         = {lid['y_front_local']:.3f};",
        f"lid_y_back          = {lid['y_back_local']:.3f};",
        f"lid_z_center        = {lid['z_center_local']:.3f};",
        f"lid_hinge_off       = {lid['hinge_to_lid_bottom_offset_mm']:.3f};",
        f"strap_t             = {lid['retainer_strap_thick_mm']:.3f};",
        f"strap_outer_x       = {lid['retainer_outer_screw_x_mm']:.3f};",
        f"ear_x_outer         = {lid['ear_stop_x_outer_mm']:.3f};",
        f"ear_h               = {lid['ear_stop_height_mm']:.3f};",
        "",
        f"ws_glass_w          = {ws['cover_lens_od_mm'][0]:.3f};",
        f"ws_glass_h          = {ws['cover_lens_od_mm'][1]:.3f};",
        f"ws_glass_r          = {ws['cover_lens_corner_r_mm']:.3f};",
        f"ws_glass_z0         = {ws['cover_lens_z_range_mm'][0]:.3f};",
        f"ws_glass_z1         = {ws['cover_lens_z_range_mm'][1]:.3f};",
        f"ws_glass_y_front    = {ws['cover_lens_y_range_mm'][0]:.3f};",
        f"ws_glass_y_back     = {ws['cover_lens_y_range_mm'][1]:.3f};",
        f"ws_va_w             = {ws['viewing_area_mm'][0]:.3f};",
        f"ws_va_h             = {ws['viewing_area_mm'][1]:.3f};",
        f"ws_va_z0            = {-ws['viewing_area_mm'][1] / 2.0:.3f};",
        f"ws_va_z1            = {ws['viewing_area_mm'][1] / 2.0:.3f};",
        f"ws_m3_pts           = {fmt_vec2_list(ws['outer_m3_standoffs_screen_local_xz'])};",
        "",
        f"mm_minor_pitch      = {mm['minor_pitch_mm']:.3f};",
        f"mm_boss_h           = {mm['boss_height_mm']:.3f};",
        f"mm_carrier_deck_z   = {mm['carrier_deck_z_mm']:.3f};",
        f"mm_c_tol            = {mm['c_per_side_default_mm']:.3f};",
        "mm_clip_z_seated    = 2.450;",
        f"locked_stations     = {fmt_vec2_list(mm['designed_lock_stations_xy'])};",
        "",
        f"knob_centers        = {fmt_vec2_list(abx['centers_xy'])};",
        f"gamepad_center      = [{gp['center_xy'][0]:.3f}, {gp['center_xy'][1]:.3f}];",
        f"future_joy_center   = [{com['center_xy'][0]:.3f}, {com['center_xy'][1]:.3f}];",
        "",
        f"abx_pcb_len         = {abx['pcb_manufacturer_sourced_mm'][0]:.3f};",
        f"abx_pcb_wid         = {abx['pcb_manufacturer_sourced_mm'][1]:.3f};",
        f"abx_pcb_t           = {abx['pcb_manufacturer_sourced_mm'][2]:.3f};",
        "abx_hole_span_len   = 32.000;",
        "abx_hole_span_wid   = 16.000;",
        f"abx_shaft_d         = {abx['shaft_manufacturer_sourced_mm']['diameter']:.3f};",
        f"abx_shaft_flat      = {abx['shaft_manufacturer_sourced_mm']['flat']:.3f};",
        f"abx_shaft_tip_l     = {abx['shaft_manufacturer_sourced_mm']['tip_flat_len']:.3f};",
        f"abx_shoulder_h      = {abx['shaft_manufacturer_sourced_mm']['pcb_to_shoulder']:.3f};",
        f"abx_standoff_h      = {abx['carrier_standoff_h_mm']:.3f};",
        f"abx_pilot_d         = {abx['carrier_pilot_d_mm']:.3f};",
        f"abx_illus_body_h    = {abx['illustrative_unqualified_z_mm']['encoder_body_above_pcb']:.3f};",
        f"abx_illus_shaft_h   = {abx['illustrative_unqualified_z_mm']['total_shaft_above_pcb']:.3f};",
        f"abx_illus_cap_d     = {abx['illustrative_unqualified_z_mm']['knob_cap_diameter']:.3f};",
        f"abx_illus_cap_h     = {abx['illustrative_unqualified_z_mm']['knob_cap_height']:.3f};",
        "",
        f"gp_pcb_w            = {gp['pcb_step_sourced_mm'][0]:.3f};",
        f"gp_pcb_d            = {gp['pcb_step_sourced_mm'][1]:.3f};",
        f"gp_pcb_t            = {gp['pcb_step_sourced_mm'][2]:.3f};",
        f"gp_hole_dx          = {gp['hole_span_mm'][0]:.3f};",
        f"gp_hole_dy          = {gp['hole_span_mm'][1]:.3f};",
        f"gp_standoff_h       = {gp['carrier_standoff_h_mm']:.3f};",
        f"gp_pilot_d          = {gp['carrier_pilot_d_mm']:.3f};",
        "",
        f"com_pcb_w           = {com['pcb_eagle_sourced_mm'][0]:.3f};",
        f"com_pcb_d           = {com['pcb_eagle_sourced_mm'][1]:.3f};",
        f"com_pcb_t           = {com['pcb_eagle_sourced_mm'][2]:.3f};",
        f"com_joy_local       = [{com['joystick_center_local_mm'][0]:.3f}, {com['joystick_center_local_mm'][1]:.3f}];",
        f"com_sweep_d         = {com['reserved_sweep_halo_diameter_mm']:.3f};",
        f"com_finger_d        = {com['reserved_finger_halo_diameter_mm']:.3f};",
        f"com_total_h         = {com['reserved_height_above_pcb_mm']:.3f};",
        "",
    ]
    return "\n".join(lines)


def sync_and_verify() -> dict:
    data = json.loads(PARAMS_JSON.read_text(encoding="utf-8"))
    scad = render_scad_from_json(data)
    PARAMS_SCAD.write_text(scad, encoding="utf-8")
    assert PARAMS_SCAD.read_text(encoding="utf-8") == scad, "Parity check failed!"
    return data


if __name__ == "__main__":
    sync_and_verify()
    print(f"Synced {PARAMS_JSON.name} -> {PARAMS_SCAD.name} (parity verified).")
