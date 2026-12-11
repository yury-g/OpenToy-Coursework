// ============================================================================
// retro_command_deck.scad — Retro Command Deck Parametric CAD (v0.2.1 / R1)
//
// Authoritative parameters: parameters_gen.scad (generated from parameters.json)
// Canonical ModMount source: ../../modular-accessory-mounts/revisions/v0.2/cad/modmount_v02.scad
//   (100% solid-Boolean-identical opentoy-modmount-v0.1 mating geometry & CLP R2 clip)
//
// KEY ARCHITECTURAL FEATURES (closes P1 & P2 independent review):
//   - 100% SUPPORTS OFF, BRIM OFF across ALL parts and ALL Snapmaker U1 plates!
//   - True rear-loading 5-piece Screen Pod assembly (1x SP1 R1 shell + 2x SP2L R1 +
//     2x SP2R R1 clamp bars): full-size 193.96 x 111.76 mm (R8.39) open rear cavity
//     allows the modeled Waveshare 7" Touch envelope (cover glass + LCD + metal
//     bracket + rear PCB + headers) to slide straight forward (-Y_scr) with
//     0.50 mm/side modeled clearance (actual stress/engagement/fit pending physical test).
//   - Removable flat-printed Rear M3 Structural Retention Bars (2x SP2L R1 left +
//     2x SP2R R1 right) bolt into SP1 R1 perimeter walls (4x M3x12) and clamp the
//     4 exact asymmetric Waveshare metal bracket M3 standoffs (4x M3x8) — designed
//     metal-standoff load path (physical verification pending) while keeping dual
//     USB-C, SD1, K1/K2/SW1, and H1/H2/J3..J8 accessible!
//   - Supportless flat-printed ModMount carriers (KNC R1 & PAD R1) with untouched
//     canonical 3x3 ModMount v0.1 mating feet + Z=0 perimeter landing feet.
//
// Status:  CHECKED FIRST-FIT CAD & U1 SLICE CANDIDATE — PHYSICAL FIT NOT TESTED
// License: MIT (OpenToy original geometry & dimension-based reference envelopes)
// Units:   millimeters (mm)
// ============================================================================

include <parameters_gen.scad>
use <../../modular-accessory-mounts/revisions/v0.2/cad/modmount_v02.scad>

/* [Export Target & Kinematic Verification Parameters] */
part = "assembly";
// Print-oriented parts (all flat on Z=0 build plate, Supports OFF, Brim OFF):
//   Stage 1A Carriers & ModMount First-Fit (~22 g):
//     "coupon_modmount_station"   (MM1 R1 — canonical 3x3 ModMount v0.1 bay station)
//     "modmount_clip"             (CLP R2 — canonical flat-printed ModMount clip)
//     "carrier_knob"              (KNC R1 — reusable supportless ABX00107 knob carrier)
//     "carrier_gamepad"           (PAD R1 — reusable supportless Adafruit #5743 carrier)
//   Stage 1B Screen Rear-Load, M3 Retention & Saddle Lock First-Fit (~78 g):
//     "coupon_screen_corner_m3"   (SC1 R1 — left R7.89 glass corner, 3 mm lip, USB-C portal, SP2L ledges)
//     "retainer_bar_left"         (SP2L R1 — actual production left M3 clamp bar, qty 2)
//     "retainer_bar_right"        (SP2R R1 — actual production right M3 clamp bar, qty 2)
//     "coupon_saddle_cheek"       (SD1 R1 — right rear tray saddle cheek + M3 lock bore)
//     "coupon_saddle_tongue"      (ST1 R1 — lower-right pod tongue + captive M3 hex nut pocket)
//   Stage 2 Full Snapmaker U1 Prototype (Supports OFF, Brim OFF):
//     "control_tray"              (TR1 R1 — 260 x 240 x 54 mm open 6-station ModMount tray)
//     "screen_pod"                (SP1 R1 — 216 x 145.5 x 38.2 mm rear-loading rounded screen pod)
//   Assembled-pose parts (deck world coords, for verification, renders & Three.js viewer):
//     "asm_control_tray", "asm_screen_pod", "asm_screen_retainers",
//     "asm_carriers", "asm_clips",
//     "asm_screen_glass", "asm_screen_active", "asm_screen_rear_module",
//     "asm_knobs_pcb", "asm_knobs_shafts", "asm_knobs_caps",
//     "asm_future_com15168_pcb", "asm_future_com15168_env",
//     "asm_service_corridors", "asm_fasteners", "assembly"

pod_lift_mm      = 0.0;   // Rigid extraction of screen pod along tilted +Z_scr (0..160 mm)
display_pull_mm  = 0.0;   // Rear-loading translation of display along +Y_scr (0 = seated, 80 = outside)
retainer_pull_mm = 0.0;   // Rear-loading translation of SP2L/SP2R bars along +Y_scr (0 = seated, 50 = outside)
clip_pinch_mm    = 0.0;   // Canonical CLP R2 paddle squeeze (0.00 = seated, 1.40 = nominal release)
carrier_lift_mm  = 0.0;   // Vertical carrier lift (+Z) during pinch-release check

$fn = 56;  // Exact match to canonical modmount_v02.scad ($fn = 56) for 0.000 mm3 Boolean equivalence
eps = 0.02;

// Derived carrier deck heights (KNC R1 uses 45 deg X flare from 4.65 -> 7.80 mm -> ZERO overhang!)
knc_deck_z = 7.80;
pad_deck_z = mm_carrier_deck_z; // 6.20 mm

// ============================================================================
// BASIC HELPERS
// ============================================================================
module rcd_rrect2d(cx, cy, w, h, r) {
    rr = max(0.05, min(r, min(w, h) / 2 - 0.05));
    translate([cx, cy])
        offset(r = rr)
            square([w - 2 * rr, h - 2 * rr], center = true);
}

module rcd_rbox(x0, x1, y0, y1, z0, z1, r = 1.0) {
    if (x1 > x0 + 0.02 && y1 > y0 + 0.02 && z1 > z0 + 0.01)
        translate([0, 0, z0])
            linear_extrude(height = z1 - z0, convexity = 6)
                rcd_rrect2d((x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0, r);
}

module teardrop_x(d, len) {
    r = d / 2.0;
    rotate([0, 90, 0])
        linear_extrude(height = len, center = true)
            union() {
                circle(r = r);
                polygon([
                    [-r * 0.7071, -r * 0.7071],
                    [-r * 1.4142,  0.0],
                    [-r * 0.7071,  r * 0.7071]
                ]);
            }
}

// ============================================================================
// SCREEN LOCAL <-> DECK WORLD & PRINT POSE TRANSFORMS
// ============================================================================
module screen_local_to_print() {
    // Pure rigid Rx(+90) mapping: (x, y, z) -> (x, -z, +y), then Z += -pod_y_front -> Z_print >= 0!
    translate([0, 0, -pod_y_front])
        rotate([90, 0, 0])
            children();
}

module screen_to_deck(lift_mm = pod_lift_mm) {
    translate([0, screen_pivot_y, screen_pivot_z])
        rotate([-screen_tilt_deg, 0, 0])
            translate([0, -pod_y_front, -(pod_z_center - pod_h / 2) + lift_mm])
                children();
}

// ============================================================================
// SUPPORTLESS FLAT-PRINTED MODMOUNT CARRIERS (CANONICAL 3x3 FOOT UNTOUCHED!)
// ============================================================================
module carrier_knob_solid() {
    // KNC R1 — Portrait carrier for Arduino Modulino Knob ABX00107 (29.76 W x 45.00 D mm)
    // 1. Central 23.6 x 23.6 mm foot: 100% canonical carrier_base_solid() from modmount_v02.scad!
    // 2. +/-Y extensions (|Y| in [11.8, 22.5], |X| <= 11.8): sit FLAT on Z=0 with boss relief sockets!
    // 3. +/-X flare (|X| 11.8 -> 14.88 mm): exact 45 deg self-supporting chamfer (Z = 4.65 -> 7.80 mm)!
    //    -> 100% SUPPORTS OFF, ZERO >45 deg overhang, wide-open +/-X pinch paddles & +/-Y Qwiic ends!
    cw = abx_pcb_wid + 4.4;   // 29.76 mm
    cd = abx_pcb_len + 4.0;   // 45.00 mm
    union() {
        difference() {
            union() {
                // Canonical ModMount v0.1 3x3 mating foot (untouched Z = 0..4.65 & clip slot; top stops cleanly inside deck at Z=5.80)
                carrier_base_solid(mm_c_tol, 23.60, 23.60, 5.80);
                // -Y flat-printed landing extension (Z = 0..4.80; cleanly inset >=0.16 mm inside hull base -> zero coplanar walls!)
                rcd_rbox(-11.60, 11.60, -cd / 2 + 0.24, -11.40, 0.0, 4.80, 1.8);
                // +Y flat-printed outer pillars at |X| in [11.50, 14.64], Y in [12.10, 22.26] (Z=0..5.60, inset >=0.16 mm inside Z=5.40 bridge)
                // Leaves ENTIRE |X| <= 11.50 clip insertion channel wide open to +Y AND clears +/-X rails (Y <= 4.9) by +7.2 mm!
                for (sx = [-1, 1]) {
                    rcd_rbox(sx > 0 ? 11.50 : (-cw / 2 + 0.24),
                             sx > 0 ? (cw / 2 - 0.24) : -11.50,
                             12.10, cd / 2 - 0.24, 0.0, 5.60, 1.3);
                }
                // Self-supporting 45 deg flare over Y in [-22.46, +11.60], Z = 4.62..7.65 (all walls strictly non-coplanar with bridge & top deck!)
                hull() {
                    rcd_rbox(-11.76, 11.76, -cd / 2 + 0.04, 11.60, 4.62, 4.70, 1.9);
                    rcd_rbox(-cw / 2 + 0.16, cw / 2 - 0.16, -cd / 2 + 0.16, 11.60, 7.55, 7.65, 1.8);
                }
                // Bridging deck over +Y clip entry channel (Z = 5.40..7.65, distinct X/Y wall from both pillars & top deck!)
                rcd_rbox(-cw / 2 + 0.08, cw / 2 - 0.08, 11.20, cd / 2 - 0.08, 5.40, 7.65, 1.9);
                // Single unified full-perimeter top deck plate (Z = 7.50..7.80 -> crisp non-coplanar outer rim!)
                rcd_rbox(-cw / 2, cw / 2, -cd / 2, cd / 2, 7.50, knc_deck_z, 2.0);
                // Side edge guide rails on +/-X only (inner face +/-12.88 mm = +0.20 mm PCB clearance UNCHANGED; outer +/-14.68 inset 0.20 mm from deck rim!)
                for (sx = [-1, 1]) {
                    translate([sx * (abx_pcb_wid / 2 + 1.10), 0, knc_deck_z - 0.10])
                        rcd_rbox(-0.90, 0.90, -abx_pcb_len / 2 + 2.5, abx_pcb_len / 2 - 2.5,
                                 0, abx_standoff_h + abx_pcb_t + 0.50, 0.6);
                }
                // 4x blind M3 thread-forming bosses on exact 16.0 x 32.0 mm manufacturer hole centers
                for (sx = [-1, 1], sy = [-1, 1]) {
                    translate([sx * abx_hole_span_wid / 2, sy * abx_hole_span_len / 2, knc_deck_z - 0.10])
                        cylinder(d = 6.2, h = abx_standoff_h + 0.10);
                }
            }
            // Re-apply canonical carrier_foot_cuts() so the 45 deg gable clip roof (Z=4.75..5.45) stays 100% clear of CLP R2!
            carrier_foot_cuts(mm_c_tol);
            // Underside 0.75 mm relief sockets over ALL neighboring 8 mm grid bosses outside the central 3x3!
            for (gx = [-16 : 8 : 16], gy = [-24 : 8 : 24]) {
                if (abs(gx) > 8 || abs(gy) > 8)
                    translate([gx, gy, -0.10])
                        north_key_frustum(c = 0.75, h = mm_boss_h + 0.65, z_drop = 0.10);
            }
            // Blind Ø2.75 mm thread-forming pilots (5.2 mm deep for M3 x 6 mm pan screws)
            for (sx = [-1, 1], sy = [-1, 1]) {
                translate([sx * abx_hole_span_wid / 2, sy * abx_hole_span_len / 2, knc_deck_z + abx_standoff_h - 5.2])
                    cylinder(d = abx_pilot_d, h = 5.6);
            }
        }
        north_arrow_emboss(0.0, 15.6, knc_deck_z, w = 3.6, h = 2.4, relief = 0.60);
        mono_emboss_top("KNC", 0.0, 4.2, knc_deck_z, cap_h = 3.8, std_w = 2.3, sw = 0.88, gap = 0.50, relief = 0.60);
        mono_emboss_top("R1",  0.0, -3.4, knc_deck_z, cap_h = 3.6, std_w = 2.2, sw = 0.88, gap = 0.50, relief = 0.60);
    }
}

module carrier_gamepad_solid() {
    // PAD R1 — Carrier for Adafruit #5743 Mini I2C Gamepad QT (55.20 W x 27.26 D mm)
    // 1. Central 23.6 x 23.6 mm foot: 100% canonical carrier_base_solid() from modmount_v02.scad!
    // 2. Left & Right flat-printed outer landing pads (|X| in [20.6, 27.6], Y in [-13.63, +13.63], Z=0..6.2):
    //    - Sit FLAT on Z=0 build plate (bridges only 8.8 mm across keeper rail at Z=5.1 mm -> supportless!)
    //    - Clear OUTSIDE +/-X keeper rails (|X|<=14.2) and leave wide pinch finger reach at Y=-9.1!
    //    - Underside 0.75 mm boss relief pockets clear all 8 mm grid bosses at (X=+/-24, Y=-8/0/+8)!
    cw = gp_pcb_w + 4.4;      // 55.20 mm
    cd = gp_pcb_d + 4.4;      // 27.26 mm
    union() {
        difference() {
            union() {
                // Canonical ModMount v0.1 3x3 mating foot (untouched Z = 0..4.65 & clip slot; top stops cleanly inside deck at Z=5.80)
                carrier_base_solid(mm_c_tol, 23.60, 23.60, 5.80);
                // Left & Right Z=0 outer wing pillars under M2.5 corners (inset 0.20 mm from deck rim & embed 0.15 mm into deck; zero coplanar faces!)
                for (sx = [-1, 1]) {
                    rcd_rbox(sx > 0 ? 21.00 : (-cw / 2 + 0.20),
                             sx > 0 ? (cw / 2 - 0.20) : -21.00,
                             -cd / 2 + 0.20, cd / 2 - 0.20,
                             0.0, 5.10, 1.8);
                }
                // Bridging top deck spanning central foot to outer pillars (Z = 4.95..6.20, clears 4.65 rail by +0.30 mm!)
                rcd_rbox(-cw / 2, cw / 2, -cd / 2, cd / 2, 4.95, pad_deck_z, 2.0);
                // Side cheeks on +/-X only (inner face +/-25.60 mm = +0.20 mm PCB clearance UNCHANGED; outer +/-27.40 inset 0.20 mm from deck rim!)
                for (sx = [-1, 1]) {
                    translate([sx * (gp_pcb_w / 2 + 1.10), 0, pad_deck_z - 0.10])
                        rcd_rbox(-0.90, 0.90, -gp_pcb_d / 2 + 2.2, gp_pcb_d / 2 - 2.2,
                                 0, gp_standoff_h + gp_pcb_t + 0.50, 0.6);
                }
                // 4x blind M2.5 thread-forming bosses on exact 45.72 x 17.78 mm hole centers
                for (sx = [-1, 1], sy = [-1, 1]) {
                    translate([sx * gp_hole_dx / 2, sy * gp_hole_dy / 2, pad_deck_z - 0.10])
                        cylinder(d = 5.4, h = gp_standoff_h + 0.10);
                }
            }
            // Re-apply canonical carrier_foot_cuts() so the 45 deg gable clip roof (Z=4.75..5.45) stays 100% clear of CLP R2!
            carrier_foot_cuts(mm_c_tol);
            // Underside 0.75 mm boss relief pockets under outer wing pillars over ALL neighboring 8 mm bosses!
            for (gx = [-32 : 8 : 32], gy = [-16 : 8 : 16]) {
                if (abs(gx) >= 16)
                    translate([gx, gy, -0.10])
                        north_key_frustum(c = 0.75, h = mm_boss_h + 0.65, z_drop = 0.10);
            }
            // Blind Ø2.20 mm thread-forming pilots (4.8 mm deep for M2.5 x 6 mm pan screws)
            for (sx = [-1, 1], sy = [-1, 1]) {
                translate([sx * gp_hole_dx / 2, sy * gp_hole_dy / 2, pad_deck_z + gp_standoff_h - 4.8])
                    cylinder(d = gp_pilot_d, h = 5.2);
            }
        }
        north_arrow_emboss(-12.0, 8.2, pad_deck_z, w = 3.6, h = 2.4, relief = 0.60);
        mono_emboss_top("PAD R1", 2.0, 0.0, pad_deck_z, cap_h = 3.8, std_w = 2.3, sw = 0.88, gap = 0.50, relief = 0.60);
    }
}

// ============================================================================
// PART 1: CONTROL TRAY & REAR ACCESSORY DISTRIBUTION BASE (`TR1 R1`)
// ============================================================================
function near_any_keeper_rail(gx, gy, idx = 0) =
    (idx >= len(locked_stations)) ? false :
    let(
        dx = abs(gx - locked_stations[idx][0]),
        dy = gy - locked_stations[idx][1]
    )
    ((dx >= 9.0 && dx <= 17.5 && dy >= -11.0 && dy <= 8.0) || near_any_keeper_rail(gx, gy, idx + 1));

function is_station_boss(gx, gy, idx = 0) =
    (idx >= len(locked_stations)) ? false :
    ((abs(gx - locked_stations[idx][0]) <= 8.5 && abs(gy - locked_stations[idx][1]) <= 8.5)
     || is_station_boss(gx, gy, idx + 1));

module control_tray_solid() {
    pod_z0 = pod_z_center - pod_h / 2; // -68.0
    difference() {
        union() {
            hull() {
                rcd_rbox(-console_w / 2, console_w / 2, 0.0, trough_y1, 0.0, front_rim_h, console_r);
                rcd_rbox(-console_w / 2, console_w / 2, rear_y0 + 18.0, rear_y1, 0.0, cheek_top_z, console_r);
            }
            rcd_rbox(-console_w / 2, console_w / 2, 0.0, console_d, 0.0, bay_floor_z, console_r);
        }

        // 1. OPEN RECONFIGURABLE CONTROL BAY (NO FIXED PERFORATED FACEPLATE!)
        rcd_rbox(-bay_inner_x_half, bay_inner_x_half, bay_y0, bay_y1, bay_floor_z, cheek_top_z + 20.0, bay_corner_r);

        // Low ergonomic wrist scallop along front lip
        translate([0, 0, front_rim_h - 4.0])
            rcd_rbox(-bay_inner_x_half + 8.0, bay_inner_x_half - 8.0, -2.0, bay_y0 + 4.0, 0.0, 20.0, 4.0);

        // 2. FULL-WIDTH OPEN CABLE TROUGH (Y = 124 .. 146 mm)
        rcd_rbox(-bay_inner_x_half, bay_inner_x_half, trough_y0 - 2.0, trough_y1 + 6.0, bay_floor_z, cheek_top_z + 20.0, 6.0);

        // 3. RESERVED OPEN-TOP REAR ACCESSORY BUS / ISOLATION / 3.3V DISTRIBUTION BAY
        rcd_rbox(-70.0, 70.0, trough_y0, console_d + 4.0, bay_floor_z, cheek_top_z + 20.0, 6.0);

        // 4. REMOVABLE SCREEN POD SADDLE POCKET (+0.50 mm uniform slip clearance!)
        screen_to_deck(0.0) {
            translate([0, pod_y_front - 0.6, 0])
                rotate([-90, 0, 0])
                    linear_extrude(height = (pod_y_back - pod_y_front) + 1.2)
                        rcd_rrect2d(0.0, -pod_z_center, pod_w + 2 * pod_saddle_slip, pod_h + 2 * pod_saddle_slip, pod_corner_r + pod_saddle_slip);
            translate([0, pod_y_front - 0.6, 0])
                rotate([-90, 0, 0])
                    linear_extrude(height = (pod_y_back - pod_y_front) + 1.2)
                        rcd_rrect2d(0.0, -pod_z_center - 45.0, pod_w + 2 * pod_saddle_slip, pod_h + 90.0, pod_corner_r + pod_saddle_slip);

            // Matching bottom locating tongue pockets inside solid |X| > 70 pillars (+0.40 mm slip/side)
            for (sx = [-1, 1]) {
                translate([sx * pod_tongue_x, 0, pod_z0 - pod_tongue_ext - 1.2])
                    rcd_rbox(-12.2, 12.2, pod_y_front - 0.4, 20.2, 0.0, pod_tongue_ext + 4.0, 2.4);
            }

            // 2x ALIGNED HORIZONTAL M3 LOCK BORES (exact match to SP1 R1 captive M3 hex nuts!)
            for (sx = [-1, 1]) {
                translate([sx * 112.0, pod_lock_y_scr, pod_lock_z_scr])
                    teardrop_x(3.40, 14.0);
                translate([sx * 124.0, pod_lock_y_scr, pod_lock_z_scr])
                    teardrop_x(9.20, 19.0);
            }
        }

        // 5. Left cheek pass-through relief for straight-in dual USB-C cables
        rcd_rbox(-console_w / 2 - 2.0, -bay_inner_x_half + 6.0, 128.0, 206.0, 18.0, cheek_top_z + 10.0, 5.0);
    }

    // 6. SIX (6) DESIGNED CANONICAL OPENTOY MODMOUNT v0.1 LOCKING BAY STATIONS (physical PLA fit pending)
    translate([0, 0, bay_floor_z]) {
        for (st = locked_stations) {
            translate([st[0], st[1], 0])
                modmount_bay_features(3, 3, true);
        }
        for (gx = [-104 : 8 : 104]) {
            for (gy = [24 : 8 : 112]) {
                if (!is_station_boss(gx, gy) && !near_any_keeper_rail(gx, gy)) {
                    translate([gx, gy, -eps])
                        north_key_frustum(c = 0.0, h = mm_boss_h + eps, z_drop = 0.0);
                }
            }
        }
        mono_emboss_top("TR1 R1", 0.0, 135.0, 0.0, cap_h = 4.6, std_w = 2.8, sw = 0.90, gap = 0.60, relief = 0.60);
    }
}

// ============================================================================
// PART 2A: TRUE REAR-LOADING 7-INCH SCREEN POD SHELL (`SP1 R1`, SUPPORTS OFF!)
// ============================================================================
module screen_pod_local() {
    pod_z0 = pod_z_center - pod_h / 2; // -68.0
    pod_z1 = pod_z_center + pod_h / 2; // +66.0

    difference() {
        union() {
            // Outer rounded-corner screen shell (216 x 134 x 38.2 mm body, R14 XZ corners)
            hull() {
                translate([0, pod_y_front, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = 0.1)
                            rcd_rrect2d(0.0, -pod_z_center, pod_w - 2.4, pod_h - 2.4, pod_corner_r - 1.2);
                translate([0, pod_y_front + 1.4, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = (pod_y_back - pod_y_front) - 3.6)
                            rcd_rrect2d(0.0, -pod_z_center, pod_w, pod_h, pod_corner_r);
                translate([0, pod_y_back - 0.1, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = 0.1)
                            rcd_rrect2d(0.0, -pod_z_center, pod_w - 3.6, pod_h - 3.6, pod_corner_r - 1.8);
            }

            // 2x FLAT-PRINTED BOTTOM LOCATING TONGUES (Y_scr in [-2.2, +19.8] -> Z_print = 0..22.0, ZERO OVERHANG!)
            for (sx = [-1, 1]) {
                translate([sx * pod_tongue_x, 0, 0])
                    hull() {
                        rcd_rbox(-11.8, 11.8, pod_y_front, 19.8, pod_z0 - pod_tongue_ext + 1.0, pod_z0 + 4.0, 2.2);
                        rcd_rbox(-10.8, 10.8, pod_y_front + 0.6, 19.2, pod_z0 - pod_tongue_ext, pod_z0 - pod_tongue_ext + 0.2, 1.8);
                    }
            }
        }

        // 1. FRONT PROTECTIVE BEZEL APERTURE (3.0 mm lip over non-viewing black glass border)
        translate([0, pod_y_front - 0.5, 0])
            rotate([-90, 0, 0])
                linear_extrude(height = 3.0)
                    rcd_rrect2d(0.0, -(ws_glass_z0 + ws_glass_z1) / 2,
                                ws_glass_w - 2 * pod_lip_overlap, ws_glass_h - 2 * pod_lip_overlap,
                                max(2.0, ws_glass_r - pod_lip_overlap));

        // 2. FULL-SIZE REAR-LOADING CAVITY ALL THE WAY TO OPEN BACK (Y_scr = -0.82 .. +37.0!)
        // Exact 193.96 x 111.76 mm (R8.39) -> complete Waveshare 7" Touch display slides straight in!
        translate([0, ws_glass_y_front - 0.04, 0])
            rotate([-90, 0, 0])
                linear_extrude(height = pod_y_back - ws_glass_y_front + 2.0)
                    rcd_rrect2d(0.0, -(ws_glass_z0 + ws_glass_z1) / 2,
                                ws_glass_w + 2 * ws_glass_clr, ws_glass_h + 2 * ws_glass_clr,
                                ws_glass_r + ws_glass_clr);

        // 3. 4x INDEXED PERIMETER WALL POCKETS & BLIND M3 BOSSES FOR REMOVABLE SP2L/SP2R BARS
        // Pockets sit strictly OUTSIDE the 193.96 glass cavity (|X_scr| in [96.5, 106.4], Y_scr >= +7.70)
        // Open straight rearward (+Y_scr -> +Z_print UP on bed = ZERO OVERHANG, SUPPORTS OFF!)
        for (pt = ws_m3_pts) {
            sx = (pt[0] < 0) ? -1 : 1;
            // Self-indexing 16.4 mm tall rear shelf at Y_scr = +7.70 mm
            rcd_rbox(
                sx > 0 ? 96.0 : -106.4,
                sx > 0 ? 106.4 : -96.0,
                7.70, pod_y_back + 2.0,
                pt[1] - 8.20, pt[1] + 8.20,
                0.6
            );
            // Blind Ø2.75 mm M3 thread-forming pilot (Y_scr = +0.50 .. +8.20 -> 7.2 mm engagement for M3x12!)
            translate([sx * retainer_outer_x, 0.50, pt[1]])
                rotate([-90, 0, 0])
                    cylinder(d = 2.75, h = 7.70);
        }

        // 4. LEFT-SIDE (-X) DUAL USB-C SERVICE PORTAL (Type_C1 UART1 + Type_C2 USB)
        // Clears Z in [-21, +22] (43 mm tall), Y in [4.5, 38] -> unobstructed straight-in USB-C plugs!
        rcd_rbox(-pod_w / 2 - 2.0, -95.0, 4.5, pod_y_back + 2.0, -21.0, 22.0, 2.0);

        // 5. TOP-REAR (+Z) ACCESS SLOT FOR K1 RESET, K2 BOOT, SW1 (UART1/UART2)
        rcd_rbox(-20.0, 28.0, 5.5, pod_y_back + 2.0, 53.0, pod_z1 + 2.0, 3.0);

        // 6. BOTTOM-REAR (-Z) OPEN SERVICE ARCH FOR SD1 microSD EJECT & H1 HARNESS ROUTING
        rcd_rbox(-58.0, 58.0, 6.5, pod_y_back + 2.0, pod_z0 - 2.0, -54.0, 4.0);

        // 7. RIGHT-SIDE (+X) VENTILATION & H1/J6/J7/J8 FINGER RELIEF NOTCH
        rcd_rbox(95.0, pod_w / 2 + 2.0, 12.0, pod_y_back + 2.0, -21.0, 22.0, 2.0);

        // 8. 2x CAPTIVE M3 HEX NUT DROP-IN POCKETS + TEARDROP BOLT BORES (Z_scr=-48, Y_scr=+22, X_scr=+/-101.5)
        // Leaves 3.02 mm solid inner wall before +/-96.98 glass cavity and 5.00 mm outer wall to +/-108.0!
        for (sx = [-1, 1]) {
            translate([sx * 103.5, pod_lock_y_scr, pod_lock_z_scr])
                teardrop_x(3.40, 11.5); // spans X = +/-97.75 .. +/-109.25 (leaves 0.77 mm sealed inner wall!)
            rcd_rbox(
                sx > 0 ? (pod_lock_nut_x_scr - 1.50) : (-pod_lock_nut_x_scr - 1.50),
                sx > 0 ? (pod_lock_nut_x_scr + 1.50) : (-pod_lock_nut_x_scr + 1.50),
                pod_lock_y_scr - 3.30, pod_y_back + 1.0,
                pod_lock_z_scr - 2.90, pod_lock_z_scr + 2.90,
                0.25
            );
        }
    }

    // Embossed physical ID `SP1 R1` on upper-left rear rim (Y_scr = +36.0 -> Z_print = 38.2 mm)
    translate([-64.0, pod_y_back, 60.5])
        rotate([-90, 0, 0])
            mono_emboss_top("SP1 R1", 0.0, 0.0, 0.0, cap_h = 4.2, std_w = 2.6, sw = 0.88, gap = 0.52, relief = 0.60);
}

// ============================================================================
// PART 2B: REMOVABLE REAR M3 STRUCTURAL RETENTION BRIDGES (`SP2L R1` & `SP2R R1`)
// ============================================================================
// Prints 100% flat on Z=0 (5.0 mm thick, Supports OFF, Brim OFF)!
// Drops straight into SP1 R1's indexed rear pockets AFTER Waveshare 7" display is seated:
//   - Outer end: M3 x 12 mm screw into SP1 R1 perimeter wall boss (X = +/-102.5 mm)
//   - Inner end: M3 x 8 mm screw into Waveshare metal bracket factory M3 standoff (X = -61.61 / +64.59)
//   -> Designed rigid metal-standoff-to-perimeter load path (actual stress, engagement & fit pending physical test)!
module retainer_bar_print(side = "left") {
    // Print coordinates: X along bar length (centered at 0), Y along bar width (15.6 mm), Z in [0, 5.0]
    // Left bar spans X_scr in [-106.0, -56.4] -> length = 49.6 mm; holes at -102.5 and -61.61 (span = 40.89 mm)
    // Right bar spans X_scr in [+59.4, +106.0] -> length = 46.6 mm; holes at +64.59 and +102.5 (span = 37.91 mm)
    is_left = (side == "left");
    x_lo = is_left ? -106.0 : 59.4;
    x_hi = is_left ? -56.4  : 106.0;
    xc   = (x_lo + x_hi) / 2.0;
    h_outer = is_left ? -retainer_outer_x : retainer_outer_x;
    h_inner = is_left ? -61.61 : 64.59;
    id_txt  = is_left ? "SP2L R1" : "SP2R R1";

    union() {
        difference() {
            rcd_rbox(x_lo - xc, x_hi - xc, -7.80, 7.80, 0.0, retainer_t, 2.2);
            // Outer M3x12 clearance bore (Ø3.40) + subtle washer seat
            translate([h_outer - xc, 0.0, -0.2]) cylinder(d = 3.40, h = retainer_t + 0.5);
            // Inner M3x8 clearance bore (Ø3.40) + rear SHCS counterbore (Ø6.20, 1.4 mm deep -> 3.6 mm seat -> 4.4 mm into M3 standoff!)
            translate([h_inner - xc, 0.0, -0.2]) cylinder(d = 3.40, h = retainer_t + 0.5);
            translate([h_inner - xc, 0.0, retainer_t - 1.40]) cylinder(d = 6.20, h = 1.80);
        }
        // Molded physical ID on top face between the two M3 holes (clear of both screw heads!)
        mono_emboss_top(id_txt, 0.0, 0.0, retainer_t, cap_h = 3.8, std_w = 2.2, sw = 0.88, gap = 0.45, relief = 0.60);
    }
}

module asm_retainers_local(pull_mm = retainer_pull_mm) {
    // Place all 4 production rear M3 clamp bars (2x SP2L R1 + 2x SP2R R1) at exact Y_scr = +7.75 + pull_mm!
    for (pt = ws_m3_pts) {
        is_left = (pt[0] < 0);
        x_lo = is_left ? -106.0 : 59.4;
        x_hi = is_left ? -56.4  : 106.0;
        xc   = (x_lo + x_hi) / 2.0;
        translate([xc, 7.75 + pull_mm, pt[1]])
            rotate([-90, 0, 0])
                retainer_bar_print(is_left ? "left" : "right");
    }
}

// ============================================================================
// STAGE 1 FIRST-FIT LABELED COUPONS (`SC1 R1`, `SD1 R1`, `ST1 R1`, `MM1 R1`)
// ============================================================================
module coupon_screen_corner_m3_print() {
    // SC1 R1 — Left corner of SP1 R1 in print pose (Z_print = 0..20.2 mm, 100% SUPPORTS OFF!)
    // Captures: top-left R7.89 glass corner seat + 3 mm front lip + left USB-C portal + BOTH left SP2L ledges & M3 pilots!
    // Dry-fit with actual 2x SP2L R1 clamp bars printed right beside it on Stage 1B!
    union() {
        intersection() {
            screen_local_to_print() screen_pod_local();
            translate([-88.0, -10.0, 10.1])
                cube([40.0, 112.0, 20.2], center = true);
        }
        mono_emboss_top("SC1 R1", -88.0, -60.5, 20.2, cap_h = 3.8, std_w = 2.2, sw = 0.88, gap = 0.46, relief = 0.60);
    }
}

module coupon_saddle_cheek_print() {
    union() {
        translate([-101.0, -176.0, 0.0])
            intersection() {
                control_tray_solid();
                translate([101.0, 176.0, 27.0])
                    cube([58.0, 60.0, 54.0], center = true);
            }
        mono_emboss_top("SD1 R1", 16.0, 20.0, cheek_top_z, cap_h = 3.8, std_w = 2.3, sw = 0.88, gap = 0.48, relief = 0.60);
    }
}

module coupon_saddle_tongue_print() {
    union() {
        translate([-89.0, -57.0, 0.0])
            intersection() {
                screen_local_to_print() screen_pod_local();
                translate([89.0, 57.0, 20.0])
                    cube([38.0, 46.0, 40.0], center = true);
            }
        mono_emboss_top("ST1 R1", 0.0, 16.5, 22.0, cap_h = 3.8, std_w = 2.3, sw = 0.88, gap = 0.48, relief = 0.60);
    }
}

module coupon_modmount_station_print() {
    slab = 2.20;
    union() {
        rcd_rbox(-18.0, 18.0, -18.0, 18.0, 0.0, slab, 2.6);
        translate([0, 0, slab]) {
            modmount_bay_features(3, 3, true);
            mono_emboss_top("N", -3.0, 14.5, 0.0, cap_h = 3.2, std_w = 2.2, sw = 0.88, gap = 0.48, relief = 0.60);
            north_arrow_emboss(2.6, 14.5, 0.0, w = 3.4, h = 2.4, relief = 0.60);
            mono_emboss_top("MM1 R1", 0.0, -14.8, 0.0, cap_h = 3.4, std_w = 2.2, sw = 0.88, gap = 0.48, relief = 0.60);
        }
    }
}

// ============================================================================
// NON-PRINT REFERENCE ENVELOPES (MANUFACTURER-SOURCED / DIMENSION-BASED)
// ============================================================================
module ref_waveshare_glass_local() {
    translate([0, ws_glass_y_front, 0])
        rotate([-90, 0, 0])
            linear_extrude(height = ws_glass_y_back - ws_glass_y_front)
                rcd_rrect2d(0.0, -(ws_glass_z0 + ws_glass_z1) / 2, ws_glass_w, ws_glass_h, ws_glass_r);
}

module ref_waveshare_active_local() {
    translate([0, ws_glass_y_front - 0.06, 0])
        rotate([-90, 0, 0])
            linear_extrude(height = 0.08)
                square([ws_va_w, ws_va_h], center = true);
}

module ref_waveshare_rear_local() {
    union() {
        rcd_rbox(-81.05, 84.35, 1.50, 5.20, -51.18, 46.42, 1.0);
        for (pt = ws_m3_pts)
            translate([pt[0], 5.20, pt[1]])
                rotate([-90, 0, 0])
                    cylinder(d = 5.0, h = 2.50);
        rcd_rbox(-55.09, 50.93, 7.70, 9.30, -26.74, 46.27, 1.0);
        rcd_rbox(-51.60, -35.80, 9.30, 12.40, 21.88, 39.48, 0.4);
        rcd_rbox(-55.05, -47.52, 8.39, 12.55, -9.36, 0.22, 0.5);
        rcd_rbox(-55.05, -47.52, 8.39, 12.55,  5.74, 15.32, 0.5);
        rcd_rbox(-44.32, -28.22, 8.70, 11.15, -26.65, -11.65, 0.4);
        rcd_rbox(-10.03, -3.93, 6.35, 12.90, 41.92, 46.92, 0.3);
        rcd_rbox(  1.07,  7.17, 6.35, 12.90, 41.92, 46.92, 0.3);
        rcd_rbox( 10.26, 19.26, 6.40, 12.80, 41.16, 46.77, 0.3);
        rcd_rbox( 45.44,  50.44, 7.95, 17.60, -3.44,  6.56, 0.4);
        rcd_rbox( 45.44,  50.44, 7.95, 17.60, -9.62, -3.62, 0.4);
        rcd_rbox( 45.42,  50.42, 7.95, 17.60,  6.68, 12.68, 0.4);
        rcd_rbox( 45.40,  50.40, 7.95, 17.60, -17.78, -9.78, 0.4);
        rcd_rbox(-54.48, -49.48, 7.95, 17.60, -22.64, -12.64, 0.4);
        rcd_rbox( 40.62,  48.62, 9.30, 15.00, 13.71, 23.21, 0.4);
    }
}

module ref_abx00107_pcb_local() {
    union() {
        difference() {
            rcd_rbox(-abx_pcb_wid / 2, abx_pcb_wid / 2, -abx_pcb_len / 2, abx_pcb_len / 2, 0.0, abx_pcb_t, 3.5);
            for (sx = [-1, 1], sy = [-1, 1])
                translate([sx * abx_hole_span_wid / 2, sy * abx_hole_span_len / 2, -0.2])
                    cylinder(d = abx_hole_d, h = abx_pcb_t + 0.5);
        }
        // Conservative underside PTH/solder envelope (1.6 mm below PCB)
        rcd_rbox(-6.5, 6.5, -7.0, 7.0, -1.60, 0.0, 0.5);
        for (sy = [-1, 1])
            translate([0, sy * (abx_pcb_len / 2 - 2.3), abx_pcb_t])
                rcd_rbox(-3.0, 3.0, -2.2, 2.2, 0.0, abx_shoulder_h - abx_pcb_t, 0.3);
    }
}

module ref_abx00107_shaft_local() {
    translate([0, 0, abx_pcb_t]) {
        rcd_rbox(-6.2, 6.2, -6.5, 6.5, 0.0, abx_illus_body_h, 0.8);
        cylinder(d = 7.0, h = abx_illus_body_h + 4.5);
        difference() {
            cylinder(d = abx_shaft_d, h = abx_illus_shaft_h);
            translate([abx_shaft_flat - abx_shaft_d / 2, -4.0, abx_illus_shaft_h - abx_shaft_tip_l])
                cube([5.0, 8.0, abx_shaft_tip_l + 0.5]);
        }
    }
}

module ref_abx00107_cap_local() {
    z0 = abx_pcb_t + abx_illus_body_h + 2.5;
    translate([0, 0, z0])
        difference() {
            union() {
                cylinder(d1 = abx_illus_cap_d, d2 = abx_illus_cap_d - 1.2, h = abx_illus_cap_h - 1.2);
                translate([0, 0, abx_illus_cap_h - 1.2])
                    cylinder(d1 = abx_illus_cap_d - 1.2, d2 = abx_illus_cap_d - 3.0, h = 1.2);
            }
            translate([-0.8, 3.0, abx_illus_cap_h - 0.8])
                cube([1.6, abx_illus_cap_d / 2, 1.2]);
        }
}

module ref_com15168_pcb_local() {
    union() {
        difference() {
            rcd_rbox(-com_pcb_w / 2, com_pcb_w / 2, -com_pcb_d / 2, com_pcb_d / 2, 0.0, com_pcb_t, 1.2);
            for (h = com_holes_local)
                translate([h[0] - com_pcb_w / 2, h[1] - com_pcb_d / 2, -0.2])
                    cylinder(d = 3.302, h = com_pcb_t + 0.5);
        }
        translate([5.08 - com_pcb_w / 2, 38.10 - com_pcb_d / 2, com_pcb_t])
            rcd_rbox(-2.3, 2.3, -3.0, 3.0, 0.0, 3.0, 0.3);
        translate([20.32 - com_pcb_w / 2, 38.10 - com_pcb_d / 2, com_pcb_t])
            rcd_rbox(-2.3, 2.3, -3.0, 3.0, 0.0, 3.0, 0.3);
        translate([com_joy_local[0] - com_pcb_w / 2, com_joy_local[1] - com_pcb_d / 2, com_pcb_t])
            rcd_rbox(-10.5, 10.5, -11.0, 13.0, 0.0, 12.5, 1.0);
    }
}

module ref_com15168_reservation_envelope_local() {
    jx = com_joy_local[0] - com_pcb_w / 2;
    jy = com_joy_local[1] - com_pcb_d / 2;
    union() {
        translate([jx, jy, com_pcb_t + 10.0])
            cylinder(d1 = 22.0, d2 = com_sweep_d, h = com_total_h - 10.0);
        translate([jx, jy, 0.0])
            difference() {
                cylinder(d = com_finger_d, h = 2.0);
                translate([0, 0, -0.2]) cylinder(d = com_finger_d - 3.0, h = 2.5);
            }
        for (sx = [-1, 1])
            translate([sx * (com_pcb_w / 2 + 7.0), 38.10 - com_pcb_d / 2, 0.0])
                rcd_rbox(-7.0, 7.0, -5.5, 5.5, 0.0, 8.0, 1.0);
    }
}

// Conservative assumed full plug / card / finger geometries (explicitly parameterized for trajectory checks!)
module ref_usbc_plug_pair_local(pull_x = 0.0) {
    // 2x USB-C plugs (12.4 W x 6.8 H x 26.0 L overmold + 15 mm strain relief = 41 mm) exiting -X from Type_C1/C2
    for (zc = [-4.57, 10.53])
        rcd_rbox(-55.2 - 41.0 - pull_x, -55.2 - pull_x, 10.47 - 3.4, 10.47 + 3.4, zc - 6.2, zc + 6.2, 1.5);
}

module ref_hy20_h1_plug_local(pull_y = 0.0) {
    // HY2.0-4P rear vertical plug (10.5 x 6.5 x 12.0 mm + 8 mm loop = 20 mm) exiting +Y from H1
    rcd_rbox(44.8, 51.3, 17.7 + pull_y, 37.7 + pull_y, -3.7, 6.8, 1.0);
}

module ref_microsd_card_and_finger_local(pull_z = 0.0) {
    // microSD card (11.5 x 1.4 x 15.0) + finger pinch block (16 x 9 x 20) exiting -Z from SD1
    union() {
        rcd_rbox(-42.0, -30.5, 9.2, 10.6, -41.7 - pull_z, -26.7 - pull_z, 0.2);
        rcd_rbox(-44.3, -28.3, 6.5, 15.5, -61.7 - pull_z, -41.7 - pull_z, 2.0);
    }
}

module service_corridors_asm() {
    union() {
        screen_to_deck(0.0) {
            ref_usbc_plug_pair_local(0.0);
            rcd_rbox(-14.0, 22.0, 6.0, 18.0, 44.0, 74.0, 2.0); // Top-rear RESET/BOOT/SW1 access
            rcd_rbox(-45.5, -27.0, 8.0, 12.5, -54.0, -26.7, 1.0); // SD1 eject slot inside pod
            ref_hy20_h1_plug_local(0.0);
        }
        // Reserved rear accessory bus / isolation / 3.3 V distribution bay (clear behind tilted pod)
        rcd_rbox(-66.0, 66.0, 194.0, 238.0, bay_floor_z + 1.0, 46.0, 4.0);
        // Under-pod cable routing plenum
        rcd_rbox(-66.0, 66.0, 146.0, 196.0, bay_floor_z + 1.0, 14.0, 3.0);
        // Full JST-SH Qwiic plugs (6.2 x 8.0 x 3.8 mm) behind 3x ABX00107 knobs (+Y) & #5743 Gamepad (+Y)
        for (c = knob_centers)
            translate([c[0], c[1] + abx_pcb_len / 2 + 4.1, pcb_z_knob + abx_pcb_t])
                rcd_rbox(-3.1, 3.1, -4.0, 4.0, 0.0, 3.8, 0.5);
        translate([gamepad_center[0], gamepad_center[1] + gp_pcb_d / 2 + 4.1, pcb_z_gamepad + gp_pcb_t])
            rcd_rbox(-3.1, 3.1, -4.0, 4.0, 0.0, 3.8, 0.5);
    }
}

module asm_fasteners_retainers_solid() {
    screen_to_deck(pod_lift_mm) {
        // 4x M3 x 8 mm rear Waveshare standoff bolts (through SP2L/SP2R into bracket)
        for (pt = ws_m3_pts)
            translate([pt[0], 7.75 + retainer_pull_mm, pt[1]])
                rotate([-90, 0, 0]) {
                    translate([0, 0, -3.0]) cylinder(d = 3.0, h = 8.0);
                    translate([0, 0, 3.6]) cylinder(d = 5.5, h = 2.8);
                }
        // 4x M3 x 12 mm SP2 -> SP1 perimeter wall bolts
        for (pt = ws_m3_pts) {
            sx = (pt[0] < 0) ? -1 : 1;
            translate([sx * retainer_outer_x, 7.75 + retainer_pull_mm, pt[1]])
                rotate([-90, 0, 0]) {
                    translate([0, 0, -7.0]) cylinder(d = 3.0, h = 12.0);
                    translate([0, 0, 5.0]) cylinder(d = 5.5, h = 2.4);
                }
        }
    }
}

module asm_fasteners_nuts_solid() {
    screen_to_deck(pod_lift_mm) {
        // 2x captive M3 hex nuts inside SP1 R1 side walls (X = +/-101.5)
        for (sx = [-1, 1])
            translate([sx * pod_lock_nut_x_scr, pod_lock_y_scr, pod_lock_z_scr])
                rotate([0, 90, 0])
                    cylinder(d = 6.35, h = 2.4, center = true, $fn = 6);
    }
}

module asm_fasteners_cheek_side_solid(sx) {
    // M3 x 16 mm horizontal side cheek lock bolt (sx = -1 left, +1 right)
    screen_to_deck(0.0) {
        translate([sx * 106.5, pod_lock_y_scr, pod_lock_z_scr])
            rotate([0, sx * 90, 0]) {
                translate([0, 0, -8.0]) cylinder(d = 3.0, h = 16.0);
                translate([0, 0, 8.0]) cylinder(d = 5.5, h = 3.0);
            }
    }
}

module asm_fasteners_boards_solid() {
    // 12x M3 x 6 mm pan-head screws (4 per ABX00107 knob PCB into KNC R1 bosses)
    for (c = knob_centers)
        for (sx = [-1, 1], sy = [-1, 1])
            translate([c[0] + sx * abx_hole_span_wid / 2, c[1] + sy * abx_hole_span_len / 2, pcb_z_knob + carrier_lift_mm]) {
                translate([0, 0, -4.4]) cylinder(d = 3.0, h = 6.0);
                translate([0, 0, abx_pcb_t]) cylinder(d = 5.6, h = 2.0);
            }
    // 4x M2.5 x 6 mm pan-head screws (Adafruit #5743 PCB into PAD R1 bosses)
    for (sx = [-1, 1], sy = [-1, 1])
        translate([gamepad_center[0] + sx * gp_hole_dx / 2, gamepad_center[1] + sy * gp_hole_dy / 2, pcb_z_gamepad + carrier_lift_mm]) {
            translate([0, 0, -4.4]) cylinder(d = 2.5, h = 6.0);
            translate([0, 0, gp_pcb_t]) cylinder(d = 4.8, h = 1.8);
        }
}

module asm_fasteners_solid() {
    asm_fasteners_retainers_solid();
    asm_fasteners_nuts_solid();
    if (pod_lift_mm < 0.5) {
        asm_fasteners_cheek_side_solid(-1);
        asm_fasteners_cheek_side_solid(1);
    }
    asm_fasteners_boards_solid();
}

// ============================================================================
// ASSEMBLED POSES
// ============================================================================
pcb_z_knob    = bay_floor_z + knc_deck_z + abx_standoff_h + 0.02;  // 6.0 + 7.8 + 4.2 + 0.02 = 18.02 mm
pcb_z_gamepad = bay_floor_z + pad_deck_z + gp_standoff_h + 0.02;   // 6.0 + 6.2 + 3.6 + 0.02 = 15.82 mm
pcb_z_com     = bay_floor_z + pad_deck_z + 3.62;

module asm_carriers_solid() {
    for (c = knob_centers)
        translate([c[0], c[1], bay_floor_z + carrier_lift_mm]) carrier_knob_solid();
    translate([gamepad_center[0], gamepad_center[1], bay_floor_z + carrier_lift_mm]) carrier_gamepad_solid();
}

module asm_clips_solid(pinch_mm = clip_pinch_mm) {
    for (c = knob_centers)
        translate([c[0], c[1], bay_floor_z + mm_clip_z_seated + carrier_lift_mm])
            modmount_clip_solid(w_pad = pinch_mm);
    translate([gamepad_center[0], gamepad_center[1], bay_floor_z + mm_clip_z_seated + carrier_lift_mm])
        modmount_clip_solid(w_pad = pinch_mm);
}

// ============================================================================
// EXPORT DISPATCH
// ============================================================================
if (part == "control_tray") {
    translate([0.0, -console_d / 2.0, 0.0]) control_tray_solid();
} else if (part == "asm_control_tray") {
    control_tray_solid();
} else if (part == "screen_pod") {
    translate([0.0, -6.75, 0.0])
        screen_local_to_print() screen_pod_local();
} else if (part == "retainer_bar_left") {
    retainer_bar_print("left");
} else if (part == "retainer_bar_right") {
    retainer_bar_print("right");
} else if (part == "asm_screen_pod") {
    screen_to_deck(pod_lift_mm) screen_pod_local();
} else if (part == "asm_screen_retainers") {
    screen_to_deck(pod_lift_mm) asm_retainers_local(retainer_pull_mm);
} else if (part == "carrier_knob") {
    carrier_knob_solid();
} else if (part == "carrier_gamepad") {
    carrier_gamepad_solid();
} else if (part == "modmount_clip") {
    modmount_clip_solid(w_pad = clip_pinch_mm);
} else if (part == "coupon_screen_corner_m3") {
    translate([88.0, 10.0, 0.0]) coupon_screen_corner_m3_print();
} else if (part == "coupon_saddle_cheek") {
    coupon_saddle_cheek_print();
} else if (part == "coupon_saddle_tongue") {
    coupon_saddle_tongue_print();
} else if (part == "coupon_modmount_station") {
    coupon_modmount_station_print();
} else if (part == "asm_carriers") {
    asm_carriers_solid();
} else if (part == "asm_clips") {
    asm_clips_solid(0.0);
} else if (part == "asm_clips_pinched") {
    asm_clips_solid(1.40);
} else if (part == "asm_screen_glass") {
    screen_to_deck(pod_lift_mm) translate([0, display_pull_mm, 0]) ref_waveshare_glass_local();
} else if (part == "asm_screen_active") {
    screen_to_deck(pod_lift_mm) translate([0, display_pull_mm, 0]) ref_waveshare_active_local();
} else if (part == "asm_screen_rear_module") {
    screen_to_deck(pod_lift_mm) translate([0, display_pull_mm, 0]) ref_waveshare_rear_local();
} else if (part == "asm_knobs_pcb") {
    for (c = knob_centers)
        translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_pcb_local();
} else if (part == "asm_knobs_shafts") {
    for (c = knob_centers)
        translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_shaft_local();
} else if (part == "asm_knobs_caps") {
    for (c = knob_centers)
        translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_cap_local();
} else if (part == "asm_future_com15168_pcb") {
    translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) ref_com15168_pcb_local();
} else if (part == "asm_future_com15168_env") {
    translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) ref_com15168_reservation_envelope_local();
} else if (part == "asm_service_corridors") {
    service_corridors_asm();
} else if (part == "asm_fasteners") {
    asm_fasteners_solid();
} else if (part == "asm_fasteners_retainers") {
    asm_fasteners_retainers_solid();
} else if (part == "asm_fasteners_nuts") {
    asm_fasteners_nuts_solid();
} else if (part == "asm_fasteners_cheek_left") {
    asm_fasteners_cheek_side_solid(-1);
} else if (part == "asm_fasteners_cheek_right") {
    asm_fasteners_cheek_side_solid(1);
} else if (part == "asm_fasteners_boards") {
    asm_fasteners_boards_solid();
} else if (part == "assembly") {
    color("#343a44") control_tray_solid();
    color("#e87d2e") screen_to_deck(pod_lift_mm) screen_pod_local();
    color("#4b5563") screen_to_deck(pod_lift_mm) asm_retainers_local(retainer_pull_mm);
    color("#52606e") asm_carriers_solid();
    color("#d94e4e") asm_clips_solid();
    color("#101418") screen_to_deck(pod_lift_mm) translate([0, display_pull_mm, 0]) ref_waveshare_glass_local();
    color("#1f2e3a") screen_to_deck(pod_lift_mm) translate([0, display_pull_mm, 0]) ref_waveshare_active_local();
    color("#1d6b3a") screen_to_deck(pod_lift_mm) translate([0, display_pull_mm, 0]) ref_waveshare_rear_local();
    color("#0e7a78") for (c = knob_centers) translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_pcb_local();
    color("#aeb7c2") for (c = knob_centers) translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_shaft_local();
    color("#2c323b") for (c = knob_centers) translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_cap_local();
    color("#c0c6ce") asm_fasteners_solid();
    color([0.95, 0.55, 0.15, 0.35]) translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) {
        ref_com15168_pcb_local();
        ref_com15168_reservation_envelope_local();
    }
} else {
    assert(false, str("Unknown part: ", part));
}
