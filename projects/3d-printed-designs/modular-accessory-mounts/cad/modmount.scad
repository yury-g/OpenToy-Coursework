// ============================================================================
// modmount.scad — OpenToy ModMount v0.1 Parametric Mount System, Coupons,
//                 Case-Derived Sections (Retro Mini & ditherCam), and
//                 Candidate Accessory Carriers (#4503, ROB-17590, Open Blank)
//
// License: MIT (OpenToy original geometry); see ../licenses/ for third-party
//          cfinke/LEGO.scad (MIT) comparator and vendor PCB reference terms.
// Units:   millimeters (mm)
// ============================================================================

use <../source/vendor/LEGO.scad>

/* [Export Target & Pose] */
part = "coupon_substrate_3x3";
// Valid `part` values:
//   Stage 1 coupons & comparator:
//     "coupon_substrate_3x3", "coupon_foot_T1", "coupon_foot_T2", "coupon_foot_T3",
//     "modmount_clip", "duplo_comparator_base_2x2", "duplo_comparator_plate_2x2"
//   Stage 2 case-derived sections:
//     "section_retromini_staggered", "section_dithercam_rear_sole"
//   Stage 3 candidate carriers & blank:
//     "carrier_imu_4503", "carrier_haptic_rob17590", "carrier_pressure_blank_open"
//   Verification reference hardware envelopes (not print parts):
//     "ref_pcb_imu_4503", "ref_pcb_haptic_rob17590"

pose = "print"; // "print", "case" (Retro Mini), "dithercam_print", "dithercam_use"
include_fwd_plug = true; // Set false for single rear (+Y_bay) Qwiic plug check on ditherCam

/* [Grid & Datum Parameters (mm)] */
minor_pitch        = 8.00;
major_pitch        = 16.00;
slab_thick         = 2.20;
boss_h             = 1.80;
boss_half_x        = 2.60;
boss_south_y       = 2.40;
boss_north_tip_y   = 3.50;

foot_outer_w       = 23.60;
foot_corner_r      = 2.00;
carrier_deck_z     = 6.20;

// Clearance parameter: planar/normal offset applied outward per mating socket wall.
// Diametral / across-pair clearance = 2 * c_per_side.
c_per_side_default = 0.20;
c_override         = -1.0; // Set >= 0 only for explicit test/negative-assertion overrides

// Keeper lug & V-groove parameters (|X_bay| in [12.00, 14.20] mm)
rail_inner_x       = 12.00;
rail_outer_x       = 14.20;
rail_h             = 4.65;
rail_top_half_y    = 2.80; // Base spans +/-(2.80 + 4.50) = +/-7.30 mm at 45 deg
v_apex_z           = 3.50;
v_depth_x          = 0.70;

// Replaceable LockClip parameters (printed flat on build plate, Z = 0..2.10 mm)
clip_thick         = 2.10;
clip_z_seated      = 2.45; // Seated in Z_bay in [2.45, 4.55], apex at 3.50 mm
clip_slot_z0       = 2.30;
clip_slot_z1       = 4.75;
clip_beam_t        = 1.30;
paddle_outer_x     = 14.40;
pinch_paddle_mm    = 0.00; // 0.00 = nominal rest; 1.40 = pinched release (retracts hook 0.60 mm)

// Duplo comparator clutch tuning (1.00 = nominal generator geometry)
duplo_stud_rescale = 1.00;

$fn = 56;
eps = 0.02;

// ============================================================================
// PARAMETER VALIDATION ASSERTS (Tested positively and negatively in CI/verify)
// ============================================================================
c_active = (c_override >= 0) ? c_override :
           (part == "coupon_foot_T1") ? 0.12 :
           (part == "coupon_foot_T2") ? 0.20 :
           (part == "coupon_foot_T3") ? 0.28 : c_per_side_default;

assert(minor_pitch == 8.00 && major_pitch == 16.00, "ModMount v0.1 grid pitch is frozen at 8.0 / 16.0 mm");
assert(slab_thick >= 1.60, "Substrate slab_thick must be >= 1.60 mm");
assert(boss_h >= 1.20 && boss_h <= 2.20, "boss_h out of self-supporting 45-deg frustum range");
assert(c_active >= 0.05 && c_active <= 0.45, "c_per_side clearance must lie in [0.05, 0.45] mm");
assert(clip_beam_t >= 1.00 && clip_beam_t <= 1.80, "clip_beam_t out of safe PLA bending range");
assert(pinch_paddle_mm >= 0.00 && pinch_paddle_mm <= 2.05, "pinch_paddle_mm exceeds overtravel check range");
assert(rail_outer_x - (rail_inner_x + v_depth_x) >= 1.20, "Keeper rail wall behind V-groove must stay >= 1.20 mm");

// ============================================================================
// LOW-LEVEL SOLID PRIMITIVES
// ============================================================================
module rrect2d(cx, cy, w, h, r) {
    rr = max(0.05, min(r, min(w, h)/2 - 0.05));
    translate([cx, cy])
        hull()
            for (sx = [-1, 1], sy = [-1, 1])
                translate([sx*(w/2 - rr), sy*(h/2 - rr)])
                    circle(r = rr);
}

module rbox(x0, x1, y0, y1, z0, z1, r=1.0) {
    if (x1 > x0 + 0.02 && y1 > y0 + 0.02 && z1 > z0 + 0.01)
        translate([0, 0, z0])
            linear_extrude(height = z1 - z0, convexity = 6)
                rrect2d((x0+x1)/2, (y0+y1)/2, x1-x0, y1-y0, r);
}

function boss_ring_3d(z_eval, c, z_pos) =
    let(
        xh  = (boss_half_x + c) - z_eval,
        ys  = -(boss_south_y + c) + z_eval,
        yt  = (boss_north_tip_y + sqrt(2)*c) - sqrt(2)*z_eval,
        ysh = yt - xh
    )
    [
        [-xh, ys,  z_pos],
        [ xh, ys,  z_pos],
        [ xh, ysh, z_pos],
        [  0, yt,  z_pos],
        [-xh, ysh, z_pos]
    ];

// Exact analytical 10-vertex manifold polyhedron for male boss or simple socket
module north_key_frustum(c=0.0, h=boss_h, z_drop=0.0) {
    pts = concat(
        boss_ring_3d(0.0, c, -z_drop),
        boss_ring_3d(min(h, 2.25), c, h)
    );
    polyhedron(
        points = pts,
        faces = [
            [0, 1, 2, 3, 4],
            [9, 8, 7, 6, 5],
            [0, 5, 6, 1],
            [1, 6, 7, 2],
            [2, 7, 8, 3],
            [3, 8, 9, 4],
            [4, 9, 5, 0]
        ],
        convexity = 4
    );
}

// Single-piece 3-ring analytical polyhedron for female corner socket with 0.35 mm bottom chamfer
module north_key_chamfered_socket(c_tol, sock_h) {
    pts = concat(
        boss_ring_3d(0.0,  c_tol + 0.35, -0.10),
        boss_ring_3d(0.35, c_tol,         0.35),
        boss_ring_3d(sock_h, c_tol,       sock_h)
    );
    polyhedron(
        points = pts,
        faces = [
            [0, 1, 2, 3, 4],
            [14, 13, 12, 11, 10],
            [0, 5, 6, 1], [1, 6, 7, 2], [2, 7, 8, 3], [3, 8, 9, 4], [4, 9, 5, 0],
            [5, 10, 11, 6], [6, 11, 12, 7], [7, 12, 13, 8], [8, 13, 14, 9], [9, 14, 10, 5]
        ],
        convexity = 4
    );
}

// Substrate side keeper lug centered at Y_bay = -1.80 mm with inward-facing 45-deg V-groove
// and 45-deg Y-end ramps. Top flat spans Y_bay in [-3.80, +0.20] (base [-8.45, +4.85];
// at Z_bay = 2.45 mm South ramp ends at Y = -6.00 mm, clearing -Y pinch paddles at Y <= -6.70 mm).
module keeper_lug_right() {
    yc = -1.80;
    half_top = 2.00;
    y_base = half_top + rail_h; // 2.00 + 4.65 = 6.65 mm
    translate([0, yc, 0])
        intersection() {
            translate([0, y_base, 0])
                rotate([90, 0, 0])
                    linear_extrude(height = 2 * y_base, convexity = 6)
                        polygon([
                            [rail_inner_x, -0.05],
                            [rail_outer_x, -0.05],
                            [rail_outer_x, rail_h - 0.55],
                            [rail_outer_x - 0.55, rail_h],
                            [rail_inner_x + 0.35, rail_h],
                            [rail_inner_x, rail_h - 0.35],
                            [rail_inner_x, v_apex_z + v_depth_x],
                            [rail_inner_x + v_depth_x, v_apex_z],
                            [rail_inner_x, v_apex_z - v_depth_x]
                        ]);
            rotate([90, 0, 90])
                translate([0, 0, rail_inner_x - 0.2])
                    linear_extrude(height = (rail_outer_x - rail_inner_x) + 0.4, convexity = 4)
                        polygon([
                            [-y_base, -0.10],
                            [ y_base, -0.10],
                            [ half_top, rail_h + 0.05],
                            [-half_top, rail_h + 0.05]
                        ]);
        }
}

module modmount_bay_features(nx=3, ny=3, include_rails=true) {
    for (ix = [0 : nx - 1], iy = [0 : ny - 1]) {
        bx = (ix - (nx - 1)/2) * minor_pitch;
        by = (iy - (ny - 1)/2) * minor_pitch;
        translate([bx, by, -eps])
            north_key_frustum(c = 0.0, h = boss_h + eps, z_drop = 0.0);
    }
    if (include_rails) {
        keeper_lug_right();
        mirror([1, 0, 0]) keeper_lug_right();
    }
}

// Raised positive label on horizontal top surface (+Z_bay), fused into parent solid (1 shell)
module top_emboss(txt, x, y, z_surf, sz=3.0, h=0.50, rot_deg=0) {
    translate([x, y, z_surf - 0.05])
        rotate([0, 0, rot_deg])
            linear_extrude(height = h + 0.05, convexity = 6)
                text(txt, size = sz, font = "Arial:style=Bold", halign = "center", valign = "center");
}

// ============================================================================
// STAGE 1A: REPLACEABLE IN-LAYER RETENTION CLIP (`modmount_clip`)
// ============================================================================
// Anchored at +Y_bay (Y in [+8.80, +11.20] mm; slides in from +Y_bay when unmounted).
// Twin 18.10 mm Euler-Bernoulli cantilevers extend southward to free-tip pinch paddles
// at Y in [-11.40, -6.80] mm (L_paddle = 18.10 mm from Y_root = +9.00 mm).
// V-detent hooks sit at Y_hook = -1.80 mm (L_hook = 10.80 mm from root; u = 0.5967,
// w_hook / w_paddle = u^2*(3-u)/2 = 0.428 -> 1.40 mm paddle squeeze retracts hook 0.60 mm
// to |X| = 11.90 mm < 12.00 mm rail wall; carrier wall at |X| = 7.40 mm stops paddle at 2.10 mm).
function beam_deflect_x(y_pos, w_pad) =
    let(
        y_root = 9.00,
        l_pad  = 18.10,
        dist   = max(0.0, y_root - y_pos),
        u      = min(1.25, dist / l_pad)
    )
    w_pad * (u <= 1.0 ? (u * u * (3.0 - u) / 2.0) : (1.0 + 1.5 * (u - 1.0)));

module modmount_clip_2d(w_pad=0.0) {
    y_b0 = 8.80;
    y_b1 = 11.20;
    wh   = beam_deflect_x(-1.80, w_pad);
    wp   = beam_deflect_x(-9.10, w_pad);

    union() {
        // 1. +Y anchor bridge + central anti-rotation tongue (Y in [-3.80, +11.20])
        rrect2d(0.0, (y_b0 + y_b1)/2, 16.80, y_b1 - y_b0, 0.8);
        rrect2d(0.0, (-3.80 + 9.40)/2, 4.60, 9.40 - (-3.80), 0.6);
        // Named captive-tongue detent nibs at Y = +3.50 mm (gentle 0.22 mm detent inside [|X|<=2.9, Y in 2.5..4.5])
        for (sx = [-1, 1])
            translate([sx * 2.12, 3.50])
                circle(r = 0.45);

        // 2. Twin curved/deflected cantilever arms + V-hooks + free-tip pinch paddles
        for (sx = [-1, 1]) {
            scale([sx, 1]) {
                // Root fillet from +Y bridge (X in [6.8, 8.4]) out to arm root (X in [9.50, 10.80] at Y=9.00)
                hull() {
                    rrect2d(7.60, (y_b0 + y_b1)/2, 1.60, y_b1 - y_b0, 0.5);
                    rrect2d(10.15, 8.60, clip_beam_t, 1.20, 0.35);
                }
                // Piecewise-hull 12-segment cantilever beam from Y = +9.00 down to Y = -10.80
                for (i = [0 : 11]) {
                    ya = 9.00 - i * (19.80 / 12.0);
                    yb = 9.00 - (i + 1) * (19.80 / 12.0);
                    xa = 9.50 + clip_beam_t/2 - beam_deflect_x(ya, w_pad);
                    xb = 9.50 + clip_beam_t/2 - beam_deflect_x(yb, w_pad);
                    hull() {
                        translate([xa, ya]) circle(d = clip_beam_t);
                        translate([xb, yb]) circle(d = clip_beam_t);
                    }
                }
                // Outward V-detent hook centered at Y = -1.80 mm (|X| = 12.50 - wh)
                polygon([
                    [10.00 - wh, -1.80 - 2.20],
                    [12.50 - wh, -1.80 - 1.35],
                    [12.50 - wh, -1.80 + 1.35],
                    [10.00 - wh, -1.80 + 2.20]
                ]);
                // Free-tip thumb/forefinger pinch paddle at Y in [-11.40, -6.80] mm
                rrect2d(((10.10 - wp) + (paddle_outer_x - wp))/2, -9.10, paddle_outer_x - 10.10, 4.60, 0.65);
                for (ry = [-10.40, -9.10, -7.80])
                    translate([paddle_outer_x - 0.15 - wp, ry])
                        circle(r = 0.36);
            }
        }
    }
}

module modmount_clip_solid(w_pad=pinch_paddle_mm) {
    wh = beam_deflect_x(-1.80, w_pad);
    difference() {
        linear_extrude(height = clip_thick, convexity = 8)
            modmount_clip_2d(w_pad);
        // 45-deg top and bottom bevels on outer V-detent hook tips matching V-groove at Z_bay = 3.50 mm
        for (sx = [-1, 1])
            scale([sx, 1, 1]) {
                translate([0, -1.80 + 2.80, 0])
                    rotate([90, 0, 0])
                        linear_extrude(height = 5.60)
                            polygon([
                                [11.40 - wh, -0.10], [12.90 - wh, -0.10], [12.90 - wh, 1.40]
                            ]);
                translate([0, -1.80 + 2.80, 0])
                    rotate([90, 0, 0])
                        linear_extrude(height = 5.60)
                            polygon([
                                [11.40 - wh, clip_thick + 0.10],
                                [12.90 - wh, clip_thick - 1.40],
                                [12.90 - wh, clip_thick + 0.10]
                            ]);
            }
    }
}

// ============================================================================
// SHARED CARRIER BASE FOOT (`3 x 3` minor cells = 23.60 x 23.60 x 6.20 mm)
// ============================================================================
// Semi-kinematic: 4 outer corners (+/-8, +/-8) engage at `c_tol` per side;
// 5 interior/edge bosses clear by 0.75 mm per side. Internal clip slot has a
// 45-deg gable ceiling so the entire foot prints flat on Z=0 with ZERO supports!
module carrier_foot_cuts(c_tol) {
    sock_h = boss_h + 0.35; // 2.15 mm

    // 1. Four precision corner sockets at (+/-8, +/-8) + 0.35 mm first-layer elephant-foot chamfer
    for (sx = [-1, 1], sy = [-1, 1]) {
        translate([sx * minor_pitch, sy * minor_pitch, 0])
            north_key_chamfered_socket(c_tol, sock_h);
    }

    // 2. Five generous non-contact relief sockets (0.75 mm per-side clearance)
    for (p = [[0,0], [-8,0], [8,0], [0,-8], [0,8]]) {
        translate([p[0], p[1], 0])
            north_key_frustum(c = 0.75, h = sock_h + 0.15, z_drop = 0.10);
    }

    // 3. Captive horizontal T-slot for replaceable `modmount_clip` (slides in from +Y_bay, Z_bay = 2.30..4.75 + 45-deg gable!)
    //    - North entry mouth (Y in [8.40, 12.50], X in [-8.20, +8.20]) joining the open +Y side-arm mouths!
    hull() {
        rbox(-8.20, 8.20, 8.40, 12.50, clip_slot_z0, clip_slot_z1, 0.3);
        rbox(-6.20, 6.20, 8.40, 12.50, clip_slot_z1, clip_slot_z1 + 0.65, 0.3);
    }
    //    - Central anti-rotation tongue channel (X in [-2.62, +2.62], Y in [-4.30, +9.20]) with 45-deg gable
    difference() {
        hull() {
            rbox(-2.62, 2.62, -4.30, 9.20, clip_slot_z0, clip_slot_z1, 0.25);
            rbox(-0.60, 0.60, -4.30, 9.20, clip_slot_z1, clip_slot_z1 + 0.70, 0.2);
        }
        // Intentional captive detent dimples at Y = +3.50 mm (retains clip in carrier when unmounted)
        for (sx = [-1, 1])
            translate([sx * 2.75, 3.50, clip_slot_z0 - 0.1])
                cylinder(r = 0.40, h = 3.5);
    }
    //    - Twin side spring-arm & hook-retraction channels:
    //      Inner wall at |X| = 7.40 mm provides exact 2.10 mm hard over-travel stop for the X=9.50 arm!
    for (sx = [-1, 1]) {
        scale([sx, 1, 1]) {
            hull() {
                rbox(7.40, 11.20, -11.60, 12.50, clip_slot_z0, clip_slot_z1, 0.25);
                rbox(8.65,  9.95, -11.60, 12.50, clip_slot_z1, clip_slot_z1 + 0.75, 0.2);
            }
            // Side window for free-tip pinch paddle (inset 0.15 mm from -11.60 to prevent coplanar sliver!)
            hull() {
                rbox(8.20, 13.00, -11.45, -6.30, clip_slot_z0, clip_slot_z1, 0.2);
                rbox(8.20, 13.00, -10.75, -7.00, clip_slot_z1, clip_slot_z1 + 0.65, 0.2);
            }
            // Side window for V-detent hook centered at Y = -1.80 (Y in [-4.40, +0.80])
            hull() {
                rbox(8.80, 13.00, -4.40, 0.80, clip_slot_z0, clip_slot_z1, 0.2);
                rbox(8.80, 13.00, -3.65, 0.05, clip_slot_z1, clip_slot_z1 + 0.65, 0.2);
            }
        }
    }
}

module carrier_base_solid(c_tol, body_w=foot_outer_w, body_d=foot_outer_w, deck_z=carrier_deck_z) {
    difference() {
        union() {
            // Standard 23.6 x 23.6 mm lower foot (Z = 0..4.60 mm)
            rbox(-foot_outer_w/2, foot_outer_w/2, -foot_outer_w/2, foot_outer_w/2, 0, 4.65, foot_corner_r);
            // Smooth 45-deg corbelled transition from 23.6x23.6 foot at Z=4.60 up to upper deck (body_w x body_d) at deck_z!
            hull() {
                rbox(-foot_outer_w/2, foot_outer_w/2, -foot_outer_w/2, foot_outer_w/2, 4.55, 4.65, foot_corner_r);
                rbox(-body_w/2, body_w/2, -body_d/2, body_d/2, deck_z - 0.10, deck_z, foot_corner_r);
            }
        }
        carrier_foot_cuts(c_tol);
    }
}

// ============================================================================
// STAGE 1B: COUPON SUBSTRATE, T1/T2/T3 MATING FEET & DUPLO COMPARATOR
// ============================================================================
module coupon_substrate_3x3_solid() {
    union() {
        // 32.0 x 32.0 x 2.20 mm rounded base slab with asymmetric NE (+X/+Y) visual orientation corner cut
        difference() {
            rbox(-16.0, 16.0, -16.0, 16.0, 0, slab_thick, 2.2);
            translate([16.0, 16.0, -0.1])
                rotate([0, 0, 45])
                    cube([4.4, 4.4, slab_thick + 0.3], center = true);
        }
        translate([0, 0, slab_thick]) {
            modmount_bay_features(3, 3, true);
            // Raised North pointer & pitch callout on outer border (|Y| >= 12.6, clear of 23.6 mm foot!)
            top_emboss("N", -3.8, 13.9, 0.0, sz = 2.6, h = 0.50);
            translate([1.4, 13.9, -0.05])
                linear_extrude(height = 0.55)
                    polygon([[-1.5, -1.0], [1.5, -1.0], [0, 1.2]]);
            top_emboss("8/16", 0.0, -13.9, 0.0, sz = 2.4, h = 0.50);
        }
    }
}

module coupon_foot_solid(label_txt, c_tol) {
    union() {
        carrier_base_solid(c_tol, foot_outer_w, foot_outer_w, carrier_deck_z);
        // North orientation triangle + tolerance label embossed on top deck
        translate([0, 8.2, carrier_deck_z - 0.05])
            linear_extrude(height = 0.60)
                polygon([[-2.2, -1.4], [2.2, -1.4], [0, 1.8]]);
        top_emboss(label_txt, 0.0, -1.5, carrier_deck_z, sz = 3.3, h = 0.55);
        top_emboss("MM v0.1", 0.0, -7.2, carrier_deck_z, sz = 2.3, h = 0.50);
    }
}

// Actual MIT-generator (`cfinke/LEGO.scad` brand="duplo") 2x2 comparator coupons
module duplo_comparator_base_2x2_solid() {
    // 2x2 DUPLO baseplate (31.8 x 31.8 mm, 2.60 mm slab + 4.50 mm Ø9.40 mm studs = 7.10 mm)
    block(
        width = 2,
        length = 2,
        height = 1,
        type = "baseplate",
        brand = "duplo",
        stud_type = "solid",
        stud_rescale = duplo_stud_rescale
    );
}

module duplo_comparator_plate_2x2_solid() {
    // 2x2 DUPLO half-brick smooth-top carrier comparator (height=0.5 -> 9.60 mm body, open spline/tube bottom)
    // Printed upright on Z=0; roof is bridged across internal DUPLO tube + splines per LEGO.scad standard.
    union() {
        block(
            width = 2,
            length = 2,
            height = 0.5,
            type = "tile",
            brand = "duplo",
            block_bottom_type = "open",
            include_wall_splines = true,
            with_posts = true,
            stud_rescale = duplo_stud_rescale
        );
        top_emboss("COMP 16", 0.0, 0.0, 9.60, sz = 3.2, h = 0.50);
    }
}

// ============================================================================
// STAGE 2A: RETRO MINI HORIZONTAL STAGGERED SECTION COUPON
// ============================================================================
// Represents X_case in [-44.5, +44.5] (89.0 mm), Y_case in [68.0, 128.0] (60.0 mm).
// In `pose == "case"`, slab sits on Retro Mini interior floor Z_case = 4.20 mm
// (so datum top Z_bay=0 is at Z_case = 6.40 mm for a removable test tray, or 4.20 mm if integrated).
// Here we check the worst-case (highest Z) removable test slab sitting ON Z_case = 4.20 mm!
module section_retromini_staggered_local() {
    // Local origin at (X_case = 0, Y_case = 98.0, Z_bottom = 0)
    slots = [
        [-24.0,  14.0], // Slot L (Case X=-24, Y=112): Aft Left (IMU #4503)
        [ 24.0,  14.0], // Slot R (Case X=+24, Y=112): Aft Right (Haptic ROB-17590)
        [  0.0, -18.0]  // Slot C (Case X=0,   Y=80):  Forward Center under Z=32.01 crossbar (Blank)
    ];

    union() {
        // Lightweight skeletonized 2.20 mm floor tray with smooth cable channels (saves PLA & prevents curl)
        difference() {
            rbox(-44.5, 44.5, -30.0, 30.0, 0, slab_thick, 3.0);
            // Weight-relief cable-tie / finger windows outside Slot C keeper lugs (|X| in [19.0, 40.0])
            for (sx = [-1, 1])
                rbox(sx * 29.5 - 10.5, sx * 29.5 + 10.5, -24.5, -8.5, -0.1, slab_thick + 0.2, 2.5);
        }
        translate([0, 0, slab_thick]) {
            for (s = slots)
                translate([s[0], s[1], 0])
                    modmount_bay_features(3, 3, true);

            // Embossed slot role & case orientation labels in open non-footprint aisles!
            top_emboss("RETRO ▲", 0.0, 22.0, 0.0, sz = 2.5, h = 0.45);
            top_emboss("L", -40.5, 14.0, 0.0, sz = 2.8, h = 0.45);
            top_emboss("R",  40.5, 14.0, 0.0, sz = 2.8, h = 0.45);
            top_emboss("C",  0.0,  -3.2, 0.0, sz = 2.6, h = 0.45);
        }
    }
}

module section_retromini_staggered_dispatched() {
    if (pose == "case") {
        translate([0.0, 98.0, 4.20])
            section_retromini_staggered_local();
    } else {
        section_retromini_staggered_local();
    }
}

// ============================================================================
// STAGE 2B: ditherCam VERTICAL-PRINT REAR SOLE SECTION COUPON
// ============================================================================
// Exact section of ditherCam Right Rear Foot-Sole Bay (`Camera.scad` coordinates):
//   X_print in [18.50, 54.00] mm (clears +13.8..+18.2 central gusset rib!)
//   Y_print in [102.10, 104.50] mm (2.40 mm sole wall) + right side buttress X in [49.13, 54.00]
//   Z_print in [30.50, 58.00] mm (27.50 mm rear sole behind RLCD 18650 at Z_print <= 29.65 mm!)
//   ModMount bay centered at (X_use = +33.00, Y_use = 44.50, Z_use = 2.40 mm),
//   which in Camera.scad Print Space is (X_p = 33.00, Y_p = 102.10, Z_p = 44.50),
//   with +Z_bay = -Y_print and +Y_bay = +Z_print (VERTICAL WALL, SUPPORTS OFF!).
module section_dithercam_in_camera_print_space() {
    z_p0 = 30.50;
    z_p1 = 58.00;
    y_sole_outer = 104.50;
    y_sole_inner = 102.10;

    union() {
        // 1. Single-piece exact ditherCam sole + right structural buttress L-section (Z_print in [30.50, 58.00])
        translate([0, 0, z_p0])
            linear_extrude(height = z_p1 - z_p0, convexity = 6)
                offset(r = 0.6) offset(r = -0.6)
                    polygon([
                        [18.50, y_sole_inner],
                        [49.13, y_sole_inner],
                        [49.13, 94.50],
                        [54.00, 94.50],
                        [54.00, y_sole_outer],
                        [18.50, y_sole_outer]
                    ]);

        // 2. Integrated ModMount v0.1 3x3 bay on vertical sole interior face (Y_print = 102.10 mm, Z_slot = 45.50 mm)
        translate([33.00, y_sole_inner, 45.50])
            rotate([90, 0, 0])
                modmount_bay_features(3, 3, true);

        // 3. Fused top label on Z_print = 58.00 mm (strictly inside sole wall Y in [102.3, 104.3])
        translate([34.00, 103.30, z_p1 - 0.08])
            linear_extrude(height = 0.58, convexity = 4)
                text("DC SOLE", size = 1.55, font = "Arial:style=Bold", halign = "center", valign = "center");
    }
}

module section_dithercam_rear_sole_dispatched() {
    if (pose == "dithercam_print") {
        section_dithercam_in_camera_print_space();
    } else if (pose == "dithercam_use") {
        translate([0, 0, 104.50])
            rotate([-90, 0, 0])
                section_dithercam_in_camera_print_space();
    } else {
        // Standalone coupon print pose: identical vertical orientation as ditherCam print pose,
        // shifted so Z_coupon = Z_print - 30.50 = 0.00 sits directly on the PEI bed!
        translate([-36.25, -100.0, -30.50])
            section_dithercam_in_camera_print_space();
    }
}

// ============================================================================
// STAGE 3A: CANDIDATE IMU CARRIER — ADAFRUIT LSM6DS3TR-C (#4503)
// ============================================================================
// Authoritative EAGLE `4503-lsm6ds3tr-c.brd` (25.40 x 17.78 x 1.60 mm):
//   +90 deg CCW pose: X_bay = 8.89 - y_pcb, Y_bay = x_pcb - 12.70
//   - PCB spans X_bay in [-8.89, +8.89] (17.78 mm), Y_bay in [-12.70, +12.70] (25.40 mm)
//   - 2x Ø2.50 mm holes at (-6.35, -10.16) and (-6.35, +10.16) -> 2x M2 standoffs (Ø1.85 mm pilot)
//   - Opposite bare-FR4 edge at X_bay in [+7.95, +8.89] (clears JP1 PTH rings at X_bay <= +7.24!)
//     supported by continuous ledge + 45-deg corbeled tuck-under keeper lip!
//   - 2.60 mm open underside recess (Z_bay = 6.20..8.80) clearing JP1, JP2, and SJ1.
//   - Qwiic CONN3 (+Y_bay) & CONN4 (-Y_bay) completely open along +/-Y_bay!
module carrier_imu_4503_solid() {
    tray_w = 23.60;
    tray_d = 29.20;
    z_pcb_bot = carrier_deck_z + 2.60; // 8.80 mm

    difference() {
        union() {
            carrier_base_solid(c_active, tray_w, tray_d, carrier_deck_z);

            // Side guide walls along +/-X_bay (leaving +/-Y_bay wide open for Qwiic plugs & cables!)
            // -X_bay wall + 2x Ø4.80 mm M2 standoff bosses at (-6.35, +/-10.16)
            rbox(-11.80, -9.20, -13.60, 13.60, carrier_deck_z - 0.1, z_pcb_bot + 1.80, 1.0);
            for (hy = [-10.16, 10.16]) {
                hull() {
                    translate([-6.35, hy, carrier_deck_z - 0.1])
                        cylinder(d = 5.40, h = 0.20);
                    translate([-6.35, hy, carrier_deck_z - 0.1])
                        cylinder(d = 4.60, h = 2.70);
                }
                // Bridge boss cleanly to -X side wall (stops inside Ø4.60 boss, zero tangent at -6.35!)
                rbox(-10.20, -7.80, hy - 1.60, hy + 1.60, carrier_deck_z - 0.1, z_pcb_bot, 0.4);
            }

            // +X_bay bare-FR4 support ledge (X_bay in [+7.95, +11.60], clearing JP1 at <= +7.24!)
            // plus 45-deg self-supporting tuck-under keeper lip above Z = z_pcb_bot + 1.75 (10.55 mm)!
            rbox(7.95, 11.50, -12.20, 12.20, carrier_deck_z - 0.1, z_pcb_bot, 0.5);
            rbox(9.20, 11.75, -13.50, 13.50, carrier_deck_z - 0.1, z_pcb_bot + 2.75, 0.9);
            // 45-deg corbeled tuck lip overhanging X_bay = 8.10..9.40 at Z = 10.55..11.55
            translate([0, 9.50, 0])
                rotate([90, 0, 0])
                    linear_extrude(height = 19.00, convexity = 4)
                        polygon([
                            [9.50, z_pcb_bot + 1.65],
                            [8.10, z_pcb_bot + 1.75],
                            [8.10, z_pcb_bot + 2.05],
                            [9.50, z_pcb_bot + 2.70]
                        ]);

            // Low +/-Y end stops at corners only (|Y| >= 12.90 mm -> 0.20 mm clearance to 25.40 mm PCB!)
            for (sy = [-1, 1])
                rbox(-11.50, -6.80, sy * 13.60 - 0.70, sy * 13.60 + 0.70, carrier_deck_z - 0.1, z_pcb_bot + 1.40, 0.35);

            // Embossed board ID & IMU silicon +X/+Y axis arrows inside recessed floor
            top_emboss("4503 IMU", 0.6, 0.0, carrier_deck_z, sz = 2.6, h = 0.45, rot_deg = 90);
            top_emboss("+X▲", 0.6, 8.8, carrier_deck_z, sz = 2.3, h = 0.45);
        }

        // Two M2 self-threading blind pilot holes (Ø1.85 mm, 3.05 mm deep for M2x4mm screw, solid above clip slot!)
        for (hy = [-10.16, 10.16]) {
            translate([-6.35, hy, z_pcb_bot - 3.05])
                cylinder(d = 1.85, h = 3.55);
            translate([-6.35, hy, z_pcb_bot - 0.35])
                cylinder(d1 = 1.85, d2 = 2.40, h = 0.45);
        }
    }
}

// ============================================================================
// STAGE 3B: CANDIDATE HAPTIC CARRIER — SPARKFUN DA7280 (ROB-17590 + LRA)
// ============================================================================
// Authoritative EAGLE `Qwiic_Haptic_Driver_DA7280.brd` (25.40 x 29.21 x 1.60 mm):
//   -90 deg CW pose: X_bay = y_pcb - 14.605, Y_bay = 12.70 - x_pcb
//   - PCB spans X_bay in [-14.605, +14.605] (29.21 mm), Y_bay in [-12.70, +12.70] (25.40 mm)
//   - 3x Ø3.048 mm holes -> M2.5 standoffs (Ø2.30 mm pilot):
//       H4: (-12.065, +10.16), H2: (+8.255, +10.16), H1: (+8.255, -10.16)
//   - 4th corner (-11.4..-9.6, -12.7..-11.0): flat bare-FR4 support pad (clears J4 PTH at X_bay = -13.335!)
//   - Internal isolation slot (X_bay in [-2.27, +1.40], Y_bay in [-4.30, +4.20]) & M1 PTH solder joints
//     hover over 2.60 mm open air; ZERO contact with G1040003D LRA can (+8.485, 0.00)!
module carrier_haptic_rob17590_solid() {
    tray_w = 31.40; // |X_bay| <= 15.70 mm (< 32.00 mm 4-cell budget & clears ditherCam +49.13 buttress!)
    tray_d = 28.80;
    z_pcb_bot = carrier_deck_z + 2.60; // 8.80 mm
    holes = [
        [-12.065,  10.16], // H4
        [  8.255,  10.16], // H2 (flanks M1 LRA tongue)
        [  8.255, -10.16]  // H1 (flanks M1 LRA tongue)
    ];

    difference() {
        union() {
            // 1. Hollowed upper tray tub on top of standard ModMount foot (zero coplanar wall unions!)
            difference() {
                union() {
                    carrier_base_solid(c_active, 26.80, tray_d, carrier_deck_z);
                    hull() {
                        rbox(-13.30, 13.30, -tray_d/2, tray_d/2, carrier_deck_z - 0.20, carrier_deck_z, foot_corner_r);
                        rbox(-tray_w/2, tray_w/2, -tray_d/2, tray_d/2, z_pcb_bot - 0.10, z_pcb_bot + 1.70, foot_corner_r);
                    }
                }
                // Central 2.60 mm deep underside recess + PCB pocket
                rbox(-14.92, 14.92, -13.02, 13.02, carrier_deck_z + 0.02, z_pcb_bot + 2.20, 0.8);
                // Wide-open +/-Y Qwiic connector & plug channels
                rbox(-7.50, 7.50, -16.00, 16.00, carrier_deck_z + 0.02, z_pcb_bot + 2.20, 0.5);
            }

            // 2. Three rigid Ø5.10 mm M2.5 standoffs at H4, H2, H1 (clears JP1/JP3 at X_bay <= +4.95!)
            for (h = holes) {
                hull() {
                    translate([h[0], h[1], carrier_deck_z - 0.15])
                        cylinder(d = 5.40, h = 0.20);
                    translate([h[0], h[1], z_pcb_bot - 0.10])
                        cylinder(d = 5.00, h = 0.10);
                }
            }

            // 3. Flat 4th-corner bare-FR4 rest pad (clears J4 PTH pads at X_bay = -13.335!)
            rbox(-11.20, -8.80, -12.60, -10.80, carrier_deck_z - 0.15, z_pcb_bot, 0.4);

            // 4. Embossed ID & orientation mark on recessed deck
            top_emboss("DA7280 LRA", -2.5, 0.0, carrier_deck_z, sz = 2.4, h = 0.45, rot_deg = 90);
            top_emboss("▲", 0.0, 9.5, carrier_deck_z, sz = 2.6, h = 0.45);
        }

        // Three M2.5 self-threading blind pilot holes (Ø2.30 mm, 3.05 mm deep for M2.5x4mm screw, solid above clip slot!)
        for (h = holes) {
            translate([h[0], h[1], z_pcb_bot - 3.05])
                cylinder(d = 2.30, h = 3.55);
            translate([h[0], h[1], z_pcb_bot - 0.35])
                cylinder(d1 = 2.30, d2 = 2.85, h = 0.50);
        }
    }
}

// ============================================================================
// STAGE 3C: UNIDENTIFIED PRESSURE SENSOR — OPEN BLANK RESERVATION (`ID?`)
// ============================================================================
// Zero fictitious mounting pins or #4816 standoffs. Reserves a 3x3 bay visibly.
module carrier_pressure_blank_open_solid() {
    union() {
        carrier_base_solid(c_active, foot_outer_w, foot_outer_w, carrier_deck_z);
        // Low open-top perimeter frame (Z = 6.20..7.80 mm) marking reserved cell boundary
        difference() {
            rbox(-foot_outer_w/2, foot_outer_w/2, -foot_outer_w/2, foot_outer_w/2, carrier_deck_z - 0.1, carrier_deck_z + 1.60, foot_corner_r);
            rbox(-9.40, 9.40, -9.40, 9.40, carrier_deck_z - 0.2, carrier_deck_z + 2.00, 1.2);
            // Open +/-Y cable pass-through notches in rim
            rbox(-4.00, 4.00, -13.00, 13.00, carrier_deck_z + 0.05, carrier_deck_z + 2.00, 0.5);
        }
        top_emboss("PRESS ID?", 0.0, 2.2, carrier_deck_z, sz = 2.5, h = 0.55);
        top_emboss("BLANK ▲", 0.0, -3.2, carrier_deck_z, sz = 2.5, h = 0.55);
    }
}

// ============================================================================
// VERIFICATION REFERENCE HARDWARE ENVELOPES (Seated in Carrier Frame)
// ============================================================================
module ref_pcb_imu_4503_solid() {
    z0 = carrier_deck_z + 2.60; // 8.80 mm
    union() {
        // Bare FR4 PCB (17.78 x 25.40 x 1.60 mm) minus 2x Ø2.50 mm mounting holes
        difference() {
            rbox(-8.89, 8.89, -12.70, 12.70, z0, z0 + 1.60, 2.54);
            for (hy = [-10.16, 10.16])
                translate([-6.35, hy, z0 - 0.2])
                    cylinder(d = 2.50, h = 2.00);
        }
        // Underside PTH solder keepouts: JP1 (X_bay = +6.35, Y in [-10.16, +10.16]) & JP2 (X_bay = -6.35, Y in [-5.08, +5.08]) & SJ1
        rbox(5.45, 7.25, -10.90, 10.90, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(-7.25, -5.45, -5.80, 5.80, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(1.80, 3.60, -7.20, -5.10, z0 - 0.50, z0 + 0.05, 0.2);
        // Top LSM6DS3 IC + CONN3/CONN4 JST-SH + 6.2 x 8.0 x 3.2 mm mated plug/bend envelopes!
        rbox(-1.50, 1.50, -1.50, 1.50, z0 + 1.55, z0 + 2.50, 0.2);
        for (sy = [-1, 1]) {
            rbox(-3.00, 3.00, sy * 10.16 - 2.15, sy * 10.16 + 2.15, z0 + 1.55, z0 + 4.55, 0.2);
            if (sy > 0 || include_fwd_plug)
                rbox(-3.10, 3.10, (sy > 0) ? 12.00 : -20.00, (sy > 0) ? 20.00 : -12.00, z0 + 1.40, z0 + 4.60, 0.3);
        }
    }
}

module ref_pcb_haptic_rob17590_solid() {
    z0 = carrier_deck_z + 2.60; // 8.80 mm
    holes = [[-12.065, 10.16], [8.255, 10.16], [8.255, -10.16]];
    union() {
        // FR4 PCB (29.21 x 25.40 x 1.60 mm) minus 3x Ø3.048 mm holes and 8.50 x 3.67 mm isolation slot
        difference() {
            rbox(-14.605, 14.605, -12.70, 12.70, z0, z0 + 1.60, 0.4);
            for (h = holes)
                translate([h[0], h[1], z0 - 0.2])
                    cylinder(d = 3.048, h = 2.00);
            rbox(-2.274, 1.395, -4.30, 4.20, z0 - 0.2, z0 + 2.00, 1.2);
        }
        // Underside PTH solder joints: J3, J4 (at X_bay = -13.335), J5, M1 motor leads (+1.615, +/-1.30), bottom jumpers JP1..4
        rbox(-14.25, -12.40, -12.00, 7.00, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(-8.50, -6.90, 10.50, 12.10, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(0.75, 2.50, -2.20, 2.20, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(-5.50, 4.95, -11.50, 11.50, z0 - 0.45, z0 + 0.05, 0.3);
        // Top G1040003D LRA coin motor (Ø10.0 x 4.05 mm at (+8.485, 0)) + solder tab + DA7280 + Qwiic plugs
        translate([8.485, 0.0, z0 + 1.55])
            cylinder(d = 10.10, h = 4.15);
        rbox(1.50, 8.50, -2.20, 2.20, z0 + 1.55, z0 + 3.20, 0.3);
        for (sy = [-1, 1]) {
            rbox(-4.90, 1.10, sy * 7.62 - 2.15, sy * 7.62 + 2.15, z0 + 1.55, z0 + 4.55, 0.2);
            if (sy > 0 || include_fwd_plug)
                rbox(-5.00, 1.20, (sy > 0) ? 9.50 : -17.50, (sy > 0) ? 17.50 : -9.50, z0 + 1.40, z0 + 4.60, 0.3);
        }
    }
}

// ============================================================================
// TOP-LEVEL DISPATCHER
// ============================================================================
if (part == "coupon_substrate_3x3") {
    coupon_substrate_3x3_solid();
} else if (part == "coupon_foot_T1") {
    coupon_foot_solid("T1 0.12", c_active);
} else if (part == "coupon_foot_T2") {
    coupon_foot_solid("T2 0.20", c_active);
} else if (part == "coupon_foot_T3") {
    coupon_foot_solid("T3 0.28", c_active);
} else if (part == "modmount_clip") {
    modmount_clip_solid();
} else if (part == "duplo_comparator_base_2x2") {
    duplo_comparator_base_2x2_solid();
} else if (part == "duplo_comparator_plate_2x2") {
    duplo_comparator_plate_2x2_solid();
} else if (part == "section_retromini_staggered") {
    section_retromini_staggered_dispatched();
} else if (part == "section_dithercam_rear_sole") {
    section_dithercam_rear_sole_dispatched();
} else if (part == "carrier_imu_4503") {
    carrier_imu_4503_solid();
} else if (part == "carrier_haptic_rob17590") {
    carrier_haptic_rob17590_solid();
} else if (part == "carrier_pressure_blank_open") {
    carrier_pressure_blank_open_solid();
} else if (part == "ref_pcb_imu_4503") {
    ref_pcb_imu_4503_solid();
} else if (part == "ref_pcb_haptic_rob17590") {
    ref_pcb_haptic_rob17590_solid();
} else {
    assert(false, str("Unknown part: ", part));
}
