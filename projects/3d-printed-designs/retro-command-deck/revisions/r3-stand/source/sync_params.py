#!/usr/bin/env python3
"""Synchronize Stand-Style R3 parameters.json -> parameters_gen.scad with strict parity check."""

from __future__ import annotations

import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PARAMS_JSON = ROOT / "cad" / "parameters.json"
PARAMS_SCAD = ROOT / "cad" / "parameters_gen.scad"


def fmt(val) -> str:
    if isinstance(val, bool):
        return "true" if val else "false"
    if isinstance(val, (int, float)):
        return f"{val:.4f}".rstrip("0").rstrip(".") if isinstance(val, float) else str(val)
    if isinstance(val, list):
        return "[" + ", ".join(fmt(v) for v in val) + "]"
    return json.dumps(val)


def build_scad_text(p: dict) -> str:
    sh = p["screen_holder_mm"]
    bs = p["base_stand_mm"]
    mm = p["modmount_interface"]
    ctl = p["controls_layout_mm"]
    ws = p["waveshare_7_touch_sourced"]
    da = p["design_architecture"]
    abx = ctl["abx00107_knobs"]
    gp = ctl["adafruit_5743_gamepad"]
    com = ctl["future_com15168_reservation"]

    lines = [
        "// AUTO-GENERATED FROM cad/parameters.json BY source/sync_params.py — DO NOT EDIT BY HAND.",
        f"// Schema: {p['schema_version']} | Revision: {p['part_revision']}",
        "",
        f"rest_angles_deg        = {fmt(da['rest_angles_deg'])};",
        f"default_rest_angle_deg = {fmt(da['default_rest_angle_deg'])};",
        "",
        "// Screen Holder (SH1 R3 — ONE-PIECE standalone top-loading frame)",
        f"sh_w                 = {fmt(sh['width'])};",
        f"sh_y_front           = {fmt(sh['y_front'])};",
        f"sh_y_back            = {fmt(sh['y_back'])};",
        f"sh_depth             = {fmt(sh['depth'])};",
        f"sh_z_bot             = {fmt(sh['z_bottom'])};",
        f"sh_z_top             = {fmt(sh['z_top'])};",
        f"sh_h                 = {fmt(sh['height'])};",
        f"sh_bezel_t           = {fmt(sh['front_bezel_t'])};",
        f"sh_front_glass_gap   = {fmt(sh['front_glass_gap'])};",
        f"sh_front_lip         = {fmt(sh['front_lip_overlap'])};",
        f"sh_glass_clr         = {fmt(sh['glass_clearance_per_side'])};",
        f"sh_outer_r           = {fmt(sh['outer_xy_corner_r'])};",
        f"sh_bot_chamfer       = {fmt(sh['bottom_xz_chamfer'])};",
        f"sh_m3_y_front        = {fmt(sh['m3_boss_y_front'])};",
        f"sh_m3_y_back         = {fmt(sh['m3_boss_y_back'])};",
        f"sh_m3_thick          = {fmt(sh['m3_boss_thick'])};",
        f"sh_m3_bore_d         = {fmt(sh['m3_bore_d'])};",
        f"sh_driver_port_d     = {fmt(sh['driver_port_d'])};",
        f"sh_left_spine_y0     = {fmt(sh['left_spine_y_front'])};",
        f"sh_left_spine_y1     = {fmt(sh['left_spine_y_back'])};",
        f"sh_usbc_z0           = {fmt(sh['usbc_portal_z_range'][0])};",
        f"sh_usbc_z1           = {fmt(sh['usbc_portal_z_range'][1])};",
        f"sh_sd1_x0            = {fmt(sh['sd1_notch_x_range'][0])};",
        f"sh_sd1_x1            = {fmt(sh['sd1_notch_x_range'][1])};",
        f"sh_sd1_y0            = {fmt(sh['sd1_notch_y_front'])};",
        "",
        "// Open Control Base & 3-Angle Stand (BS1 R3)",
        f"base_w               = {fmt(bs['width'])};",
        f"base_d               = {fmt(bs['depth'])};",
        f"base_front_h         = {fmt(bs['front_rim_height'])};",
        f"base_side_h          = {fmt(bs['side_wall_height'])};",
        f"base_backrest_h      = {fmt(bs['backrest_height'])};",
        f"base_backrest_cy     = {fmt(bs['backrest_cyl_y'])};",
        f"base_backrest_cz     = {fmt(bs['backrest_cyl_z'])};",
        f"base_backrest_r      = {fmt(bs['backrest_cyl_r'])};",
        f"base_backrest_clr    = {fmt(bs['backrest_clearance_mm'])};",
        f"base_r               = {fmt(bs['outer_corner_r'])};",
        f"base_wall_t          = {fmt(bs['wall_t'])};",
        f"base_floor_t         = {fmt(bs['floor_t'])};",
        f"bay_floor_z          = {fmt(bs['bay_floor_z'])};",
        f"bay_x_half           = {fmt(bs['bay_inner_x_half'])};",
        f"bay_y_min            = {fmt(bs['bay_y_min'])};",
        f"bay_y_max            = {fmt(bs['bay_y_max'])};",
        f"cradle_x0            = {fmt(bs['stand_cradle_x_inner'])};",
        f"cradle_x1            = {fmt(bs['stand_cradle_x_outer'])};",
        f"stand_toe_seats_yz   = {fmt(bs['stand_toe_seats_yz'])};",
        f"stand_lip_h          = {fmt(bs['stand_lip_height_mm'])};",
        "",
        "// ModMount v0.1 & Controls",
        f"mm_pitch             = {fmt(mm['minor_pitch_mm'])};",
        f"mm_boss_h            = {fmt(mm['boss_height_mm'])};",
        f"mm_c_default         = {fmt(mm['c_per_side_default_mm'])};",
        f"designed_stations_xy = {fmt(mm['designed_lock_stations_xy'])};",
        f"knob_centers         = {fmt(abx['centers_xy'])};",
        f"abx_pcb_w            = {fmt(abx['pcb_manufacturer_sourced_mm'][0])};",
        f"abx_pcb_d            = {fmt(abx['pcb_manufacturer_sourced_mm'][1])};",
        f"abx_pcb_t            = {fmt(abx['pcb_manufacturer_sourced_mm'][2])};",
        f"abx_standoff_h       = {fmt(abx['carrier_standoff_h_mm'])};",
        f"abx_pilot_d          = {fmt(abx['carrier_pilot_d_mm'])};",
        f"abx_shaft_d          = {fmt(abx['shaft_manufacturer_sourced_mm']['diameter'])};",
        f"abx_cap_d            = {fmt(abx['illustrative_unqualified_z_mm']['knob_cap_diameter'])};",
        f"abx_cap_h            = {fmt(abx['illustrative_unqualified_z_mm']['knob_cap_height'])};",
        f"abx_shaft_tot_h      = {fmt(abx['illustrative_unqualified_z_mm']['total_shaft_above_pcb'])};",
        f"abx_body_h           = {fmt(abx['illustrative_unqualified_z_mm']['encoder_body_above_pcb'])};",
        f"gamepad_center       = {fmt(gp['center_xy'])};",
        f"gp_pcb_w             = {fmt(gp['pcb_step_sourced_mm'][0])};",
        f"gp_pcb_d             = {fmt(gp['pcb_step_sourced_mm'][1])};",
        f"gp_pcb_t             = {fmt(gp['pcb_step_sourced_mm'][2])};",
        f"gp_standoff_h        = {fmt(gp['carrier_standoff_h_mm'])};",
        f"gp_pilot_d           = {fmt(gp['carrier_pilot_d_mm'])};",
        f"com_center           = {fmt(com['center_xy'])};",
        f"com_pcb_w            = {fmt(com['pcb_eagle_sourced_mm'][0])};",
        f"com_pcb_d            = {fmt(com['pcb_eagle_sourced_mm'][1])};",
        f"com_pcb_t            = {fmt(com['pcb_eagle_sourced_mm'][2])};",
        f"com_joy_local        = {fmt(com['joystick_center_local_mm'])};",
        f"com_sweep_d          = {fmt(com['reserved_sweep_halo_diameter_mm'])};",
        f"com_finger_d         = {fmt(com['reserved_finger_halo_diameter_mm'])};",
        f"com_total_h          = {fmt(com['reserved_height_above_pcb_mm'])};",
        "",
        "// Waveshare 7-inch VER1.2 SKU 27078 manufacturer-sourced bounds",
        f"ws_glass_w           = {fmt(ws['cover_lens_od_mm'][0])};",
        f"ws_glass_h           = {fmt(ws['cover_lens_od_mm'][1])};",
        f"ws_glass_r           = {fmt(ws['cover_lens_corner_r_mm'])};",
        f"ws_glass_z0          = {fmt(ws['cover_lens_z_range_mm'][0])};",
        f"ws_glass_z1          = {fmt(ws['cover_lens_z_range_mm'][1])};",
        f"ws_glass_y0          = {fmt(ws['cover_lens_y_range_mm'][0])};",
        f"ws_glass_y1          = {fmt(ws['cover_lens_y_range_mm'][1])};",
        f"ws_view_w            = {fmt(ws['viewing_area_mm'][0])};",
        f"ws_view_h            = {fmt(ws['viewing_area_mm'][1])};",
        f"ws_m3_pts            = {fmt(ws['outer_m3_standoffs_screen_local_xz'])};",
        f"ws_standoff_y        = {fmt(ws['standoff_rear_face_y_scr_mm'])};",
        "",
    ]
    return "\n".join(lines)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    data = json.loads(PARAMS_JSON.read_text(encoding="utf-8"))
    want = build_scad_text(data)
    if args.check:
        if not PARAMS_SCAD.exists() or PARAMS_SCAD.read_text(encoding="utf-8") != want:
            raise SystemExit("parameters_gen.scad is out of sync with parameters.json")
        print("Synced parameters.json -> parameters_gen.scad (parity verified).")
        return 0
    PARAMS_SCAD.write_text(want, encoding="utf-8")
    print(f"Wrote {PARAMS_SCAD.relative_to(ROOT)} from {PARAMS_JSON.relative_to(ROOT)}.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
