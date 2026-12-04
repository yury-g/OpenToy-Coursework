// ============================================================================
// modmount_v02.scad — OpenToy ModMount v0.2 Physically Identified Parts (R2)
//
// Interface compatibility: opentoy-modmount-v0.1 (UNCHANGED mating geometry)
// Part revision:           R2 (deterministic monoline block-stroke part IDs)
// License:                 MIT (OpenToy original geometry); see ../../../licenses/
//                          for cfinke/LEGO.scad (MIT) and vendor PCB terms.
// Units:                   millimeters (mm)
// ============================================================================

use <../../../source/vendor/LEGO.scad>

/* [Export Target & Pose] */
part = "coupon_substrate_3x3";
// Valid `part` values:
//   Stage 1 coupons & comparator (R2):
//     "coupon_substrate_3x3", "coupon_foot_T1", "coupon_foot_T2", "coupon_foot_T3",
//     "modmount_clip", "duplo_comparator_base_2x2", "duplo_comparator_plate_2x2"
//   Stage 2 case-derived sections (R2):
//     "section_retromini_staggered", "section_dithercam_rear_sole"
//   Stage 3 candidate carriers & blank (R2):
//     "carrier_imu_4503", "carrier_haptic_rob17590", "carrier_pressure_blank_open"
//   Verification reference hardware envelopes (not print parts):
//     "ref_pcb_imu_4503", "ref_pcb_haptic_rob17590"

pose = "print"; // "print", "case" (Retro Mini), "dithercam_print", "dithercam_use"
include_fwd_plug = true;

/* [Grid & Datum Parameters (mm) — Frozen opentoy-modmount-v0.1 Interface] */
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

c_per_side_default = 0.20;
c_override         = -1.0;

rail_inner_x       = 12.00;
rail_outer_x       = 14.20;
rail_h             = 4.65;
rail_top_half_y    = 2.80;
v_apex_z           = 3.50;
v_depth_x          = 0.70;

clip_thick         = 2.10;
clip_z_seated      = 2.45;
clip_slot_z0       = 2.30;
clip_slot_z1       = 4.75;
clip_beam_t        = 1.30;
paddle_outer_x     = 14.40;
pinch_paddle_mm    = 0.00; // 0.00 = rest; 0.70 = half pinch; 1.40 = nominal release

duplo_stud_rescale = 1.00;

$fn = 56;
eps = 0.02;

// ============================================================================
// PARAMETER VALIDATION ASSERTS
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
// DETERMINISTIC OS-INDEPENDENT MONOLINE BLOCK-STROKE LETTERING (`R2`)
// ============================================================================
// Designed specifically for 0.40 mm nozzle / 0.42 mm Classic outer-wall slicing:
//   - Embossed strokes use sw >= 0.86 mm (> 2 * 0.42 mm) with square-ended bars
//     so stock Classic wall generators (`detect_thin_wall = 0`) emit closed
//     2-wall perimeter loops on every character stroke without dropouts.
//   - Debossed grooves use sw >= 0.72 mm with inner islands >= 1.52 mm so both
//     grooves and internal counters retain full perimeter loops and 1 shell.

module bar2d(x0, y0, x1, y1) {
    if (x1 > x0 && y1 > y0)
        translate([x0, y0])
            square([x1 - x0, y1 - y0]);
}

module dseg2d(x0, y0, x1, y1, d) {
    hull() {
        translate([x0, y0]) circle(d = d, $fn = 24);
        translate([x1, y1]) circle(d = d, $fn = 24);
    }
}

module xseg2d(x0, y0, x1, y1, s) {
    hull() {
        translate([x0, y0]) square([s, s], center = true);
        translate([x1, y1]) square([s, s], center = true);
    }
}

function mono_char_width(ch, std_w, sw) =
    (ch == " ") ? std_w * 0.44 :
    (ch == ".") ? sw * 1.15 :
    (ch == "I" || ch == "1") ? max(sw * 1.68, std_w * 0.68) :
    (ch == "M") ? std_w * 1.24 :
    (ch == "N") ? std_w * 1.12 :
    std_w;

function mono_string_width(txt, idx, std_w, sw, gap) =
    (idx >= len(txt)) ? 0.0 :
    mono_char_width(txt[idx], std_w, sw) +
    ((idx + 1 < len(txt)) ? (gap + mono_string_width(txt, idx + 1, std_w, sw, gap)) : 0.0);

function mono_char_offset_x(txt, target_idx, std_w, sw, gap, cur=0) =
    (cur >= target_idx) ? 0.0 :
    mono_char_width(txt[cur], std_w, sw) + gap + mono_char_offset_x(txt, target_idx, std_w, sw, gap, cur + 1);

module mono_glyph_2d(ch, w, h, sw) {
    ym = (h - sw) / 2.0;
    yt = h - sw;
    xr = w - sw;

    if (ch == " ") {
        // Intentional blank space
    } else if (ch == "A") {
        yma = ym * 0.85;
        bar2d(0,  0,   sw, h);
        bar2d(xr, 0,   w,  h);
        bar2d(0,  yt,  w,  h);
        bar2d(0,  yma, w,  yma + sw);
    } else if (ch == "B") {
        bar2d(0,  0,  sw,            h);
        bar2d(0,  yt, w - sw * 0.22, h);
        bar2d(0,  ym, w - sw * 0.22, ym + sw);
        bar2d(0,  0,  w - sw * 0.22, sw);
        bar2d(xr, ym + sw * 0.35, w, h - sw * 0.22);
        bar2d(xr, sw * 0.22,      w, ym + sw * 0.65);
    } else if (ch == "C") {
        bar2d(0, 0,  sw, h);
        bar2d(0, yt, w,  h);
        bar2d(0, 0,  w,  sw);
    } else if (ch == "D") {
        bar2d(0,  0,  sw,            h);
        bar2d(0,  yt, w - sw * 0.42, h);
        bar2d(0,  0,  w - sw * 0.42, sw);
        bar2d(xr, sw * 0.42, w,      h - sw * 0.42);
        dseg2d(w - sw * 0.72, h - sw * 0.50, w - sw * 0.50, h - sw * 0.72, sw);
        dseg2d(w - sw * 0.72, sw * 0.50,     w - sw * 0.50, sw * 0.72,     sw);
    } else if (ch == "F") {
        bar2d(0, 0,  sw,            h);
        bar2d(0, yt, w,             h);
        bar2d(0, ym, w - sw * 0.28, ym + sw);
    } else if (ch == "H") {
        bar2d(0,  0,  sw, h);
        bar2d(xr, 0,  w,  h);
        bar2d(0,  ym, w,  ym + sw);
    } else if (ch == "I") {
        bar2d((w - sw) / 2, 0,  (w + sw) / 2, h);
        bar2d(0,            yt, w,            h);
        bar2d(0,            0,  w,            sw);
    } else if (ch == "K") {
        bar2d(0, 0, sw, h);
        xseg2d(sw * 0.62, ym + sw * 0.50, w - sw * 0.44, h - sw * 0.44, sw * 0.86);
        xseg2d(sw * 0.62, ym + sw * 0.50, w - sw * 0.44, sw * 0.44,     sw * 0.86);
    } else if (ch == "L") {
        bar2d(0, 0, sw, h);
        bar2d(0, 0, w,  sw);
    } else if (ch == "M") {
        bar2d(0,  0, sw, h);
        bar2d(xr, 0, w,  h);
        dseg2d(sw * 0.55,     h - sw * 0.50, w / 2, ym + sw * 0.35, sw * 0.92);
        dseg2d(w - sw * 0.55, h - sw * 0.50, w / 2, ym + sw * 0.35, sw * 0.92);
    } else if (ch == "N") {
        bar2d(0,  0, sw, h);
        bar2d(xr, 0, w,  h);
        dseg2d(sw * 0.55, h - sw * 0.50, w - sw * 0.55, sw * 0.50, sw * 0.92);
    } else if (ch == "P") {
        ymp = ym * 0.86;
        bar2d(0,  0,   sw, h);
        bar2d(0,  yt,  w,  h);
        bar2d(0,  ymp, w,  ymp + sw);
        bar2d(xr, ymp, w,  h);
    } else if (ch == "R") {
        ymr = ym * 0.90;
        bar2d(0,  0,   sw, h);
        bar2d(0,  yt,  w,  h);
        bar2d(0,  ymr, w,  ymr + sw);
        bar2d(xr, ymr, w,  h);
        xseg2d(w * 0.50, ymr + sw * 0.42, w - sw * 0.44, sw * 0.44, sw * 0.86);
    } else if (ch == "S") {
        bar2d(0,  yt, w,  h);
        bar2d(0,  ym, sw, h);
        bar2d(0,  ym, w,  ym + sw);
        bar2d(xr, 0,  w,  ym + sw);
        bar2d(0,  0,  w,  sw);
    } else if (ch == "T") {
        bar2d(0,            yt, w,            h);
        bar2d((w - sw) / 2, 0,  (w + sw) / 2, h);
    } else if (ch == "U") {
        bar2d(0,  0, sw, h);
        bar2d(xr, 0, w,  h);
        bar2d(0,  0, w,  sw);
    } else if (ch == "X") {
        xseg2d(sw * 0.44, sw * 0.44,     w - sw * 0.44, h - sw * 0.44, sw * 0.82);
        xseg2d(sw * 0.44, h - sw * 0.44, w - sw * 0.44, sw * 0.44,     sw * 0.82);
    } else if (ch == "0") {
        bar2d(0,  0,  sw, h);
        bar2d(xr, 0,  w,  h);
        bar2d(0,  yt, w,  h);
        bar2d(0,  0,  w,  sw);
    } else if (ch == "1") {
        bar2d((w - sw) / 2, 0,              (w + sw) / 2, h);
        bar2d(0,            0,              w,            sw);
        bar2d(0,            yt - sw * 0.15, (w + sw) / 2, h);
    } else if (ch == "2") {
        bar2d(0,  yt, w,  h);
        bar2d(xr, ym, w,  h);
        bar2d(0,  ym, w,  ym + sw);
        bar2d(0,  0,  sw, ym + sw);
        bar2d(0,  0,  w,  sw);
    } else if (ch == "3") {
        bar2d(0,         yt, w, h);
        bar2d(sw * 0.30, ym, w, ym + sw);
        bar2d(0,         0,  w, sw);
        bar2d(xr,        0,  w, h);
    } else if (ch == "6") {
        bar2d(0,  yt, w,  h);
        bar2d(0,  0,  sw, h);
        bar2d(0,  ym, w,  ym + sw);
        bar2d(xr, 0,  w,  ym + sw);
        bar2d(0,  0,  w,  sw);
    } else if (ch == "8") {
        bar2d(0,  0,  sw, h);
        bar2d(xr, 0,  w,  h);
        bar2d(0,  yt, w,  h);
        bar2d(0,  ym, w,  ym + sw);
        bar2d(0,  0,  w,  sw);
    } else if (ch == ".") {
        bar2d(0, 0, w, sw * 1.15);
    } else if (ch == "+") {
        bar2d(0,            ym,       w,            ym + sw);
        bar2d((w - sw) / 2, h * 0.16, (w + sw) / 2, h * 0.84);
    } else if (ch == "?") {
        bar2d(0,            yt,              w,            h);
        bar2d(xr,           ym + sw * 0.12,  w,            h);
        bar2d((w - sw) / 2, ym - sw * 0.08,  w,            ym + sw * 0.92);
        bar2d((w - sw) / 2, 0,               (w + sw) / 2, sw * 1.06);
    } else {
        assert(false, str("Unsupported monoline glyph character: ", ch));
    }
}

module mono_text_2d(txt, cap_h=4.0, std_w=2.40, sw=0.88, gap=0.52) {
    total_w = mono_string_width(txt, 0, std_w, sw, gap);
    translate([-total_w / 2.0, -cap_h / 2.0])
        for (i = [0 : len(txt) - 1]) {
            cw = mono_char_width(txt[i], std_w, sw);
            ox = mono_char_offset_x(txt, i, std_w, sw, gap);
            translate([ox, 0])
                mono_glyph_2d(txt[i], cw, cap_h, sw);
        }
}

module mono_emboss_top(txt, x, y, z_surf, cap_h=4.0, std_w=2.40, sw=0.88, gap=0.52, relief=0.60, rot_deg=0) {
    translate([x, y, z_surf - 0.05])
        rotate([0, 0, rot_deg])
            linear_extrude(height = relief + 0.05, convexity = 8)
                mono_text_2d(txt, cap_h = cap_h, std_w = std_w, sw = sw, gap = gap);
}

module mono_deboss_top(txt, x, y, z_surf, cap_h=5.2, std_w=3.20, sw=0.72, gap=0.65, depth=0.40, rot_deg=0) {
    translate([x, y, z_surf - depth])
        rotate([0, 0, rot_deg])
            linear_extrude(height = depth + 0.08, convexity = 8)
                mono_text_2d(txt, cap_h = cap_h, std_w = std_w, sw = sw, gap = gap);
}

// ============================================================================
// LOW-LEVEL SOLID PRIMITIVES (Identical to v0.1 Mating Geometry)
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

module keeper_lug_right() {
    yc = -1.80;
    half_top = 2.00;
    y_base = half_top + rail_h;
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

module north_arrow_emboss(x, y, z_surf, w=3.6, h=2.4, relief=0.60) {
    translate([x, y, z_surf - 0.05])
        linear_extrude(height = relief + 0.05)
            polygon([[-w/2, -h/2], [w/2, -h/2], [0, h/2]]);
}

// ============================================================================
// STAGE 1A: REPLACEABLE IN-LAYER RETENTION CLIP (`modmount_clip` -> `CLP R2`)
// ============================================================================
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
        rrect2d(0.0, (y_b0 + y_b1)/2, 16.80, y_b1 - y_b0, 0.8);
        rrect2d(0.0, (-3.80 + 9.40)/2, 4.60, 9.40 - (-3.80), 0.6);
        for (sx = [-1, 1])
            translate([sx * 2.12, 3.50])
                circle(r = 0.45);

        for (sx = [-1, 1]) {
            scale([sx, 1]) {
                hull() {
                    rrect2d(7.60, (y_b0 + y_b1)/2, 1.60, y_b1 - y_b0, 0.5);
                    rrect2d(10.15, 8.60, clip_beam_t, 1.20, 0.35);
                }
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
                polygon([
                    [10.00 - wh, -1.80 - 2.20],
                    [12.50 - wh, -1.80 - 1.35],
                    [12.50 - wh, -1.80 + 1.35],
                    [10.00 - wh, -1.80 + 2.20]
                ]);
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
    union() {
        difference() {
            linear_extrude(height = clip_thick, convexity = 8)
                modmount_clip_2d(w_pad);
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
        // Additive +0.40 mm embossed ID `CLP R2` strictly on rigid central anti-rotation spine:
        // |X| <= 1.80 mm (>= 7.70 mm clear of flexing cantilevers; Z_bay = 4.95 mm < 5.03 mm slot gable!)
        mono_emboss_top(
            "CLP R2",
            x = 0.0,
            y = 3.70,
            z_surf = clip_thick,
            cap_h = 3.60,
            std_w = 2.15,
            sw = 0.86,
            gap = 0.42,
            relief = 0.40,
            rot_deg = 90
        );
    }
}

// ============================================================================
// SHARED CARRIER BASE FOOT (`3 x 3` minor cells = 23.60 x 23.60 x 6.20 mm)
// ============================================================================
module carrier_foot_cuts(c_tol) {
    sock_h = boss_h + 0.35;

    for (sx = [-1, 1], sy = [-1, 1]) {
        translate([sx * minor_pitch, sy * minor_pitch, 0])
            north_key_chamfered_socket(c_tol, sock_h);
    }

    for (p = [[0,0], [-8,0], [8,0], [0,-8], [0,8]]) {
        translate([p[0], p[1], 0])
            north_key_frustum(c = 0.75, h = sock_h + 0.15, z_drop = 0.10);
    }

    hull() {
        rbox(-8.20, 8.20, 8.40, 12.50, clip_slot_z0, clip_slot_z1, 0.3);
        rbox(-6.20, 6.20, 8.40, 12.50, clip_slot_z1, clip_slot_z1 + 0.65, 0.3);
    }
    difference() {
        hull() {
            rbox(-2.62, 2.62, -4.30, 9.20, clip_slot_z0, clip_slot_z1, 0.25);
            rbox(-0.60, 0.60, -4.30, 9.20, clip_slot_z1, clip_slot_z1 + 0.70, 0.2);
        }
        for (sx = [-1, 1])
            translate([sx * 2.75, 3.50, clip_slot_z0 - 0.1])
                cylinder(r = 0.40, h = 3.5);
    }
    for (sx = [-1, 1]) {
        scale([sx, 1, 1]) {
            hull() {
                rbox(7.40, 11.20, -11.60, 12.50, clip_slot_z0, clip_slot_z1, 0.25);
                rbox(8.65,  9.95, -11.60, 12.50, clip_slot_z1, clip_slot_z1 + 0.75, 0.2);
            }
            hull() {
                rbox(8.20, 13.00, -11.45, -6.30, clip_slot_z0, clip_slot_z1, 0.2);
                rbox(8.20, 13.00, -10.75, -7.00, clip_slot_z1, clip_slot_z1 + 0.65, 0.2);
            }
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
            rbox(-foot_outer_w/2, foot_outer_w/2, -foot_outer_w/2, foot_outer_w/2, 0, 4.65, foot_corner_r);
            hull() {
                rbox(-foot_outer_w/2, foot_outer_w/2, -foot_outer_w/2, foot_outer_w/2, 4.55, 4.65, foot_corner_r);
                rbox(-body_w/2, body_w/2, -body_d/2, body_d/2, deck_z - 0.10, deck_z, foot_corner_r);
            }
        }
        carrier_foot_cuts(c_tol);
    }
}

// ============================================================================
// STAGE 1B: COUPON SUBSTRATE, T1/T2/T3 MATING FEET & DUPLO COMPARATOR (`R2`)
// ============================================================================
module coupon_substrate_3x3_solid() {
    union() {
        difference() {
            rbox(-16.0, 16.0, -16.0, 16.0, 0, slab_thick, 2.2);
            translate([16.0, 16.0, -0.1])
                rotate([0, 0, 45])
                    cube([4.4, 4.4, slab_thick + 0.3], center = true);
        }
        translate([0, 0, slab_thick]) {
            modmount_bay_features(3, 3, true);
            // North orientation mark on outer North apron (|Y| >= 12.2, outside 23.6 mm foot)
            mono_emboss_top("N", -2.8, 13.85, 0.0, cap_h = 3.20, std_w = 2.20, sw = 0.88, gap = 0.50, relief = 0.60);
            north_arrow_emboss(2.4, 13.85, 0.0, w = 3.4, h = 2.5, relief = 0.60);
            // Primary physical ID + revision `SUB R2` on outer South apron (Y in [-15.55, -12.15])
            mono_emboss_top("SUB R2", 0.0, -13.85, 0.0, cap_h = 3.40, std_w = 2.35, sw = 0.88, gap = 0.52, relief = 0.60);
        }
    }
}

module coupon_foot_solid(id_code, tol_txt, c_tol) {
    union() {
        carrier_base_solid(c_tol, foot_outer_w, foot_outer_w, carrier_deck_z);
        north_arrow_emboss(0.0, 8.40, carrier_deck_z, w = 4.4, h = 3.0, relief = 0.60);
        mono_emboss_top(id_code, 0.0, 2.10, carrier_deck_z, cap_h = 4.20, std_w = 2.45, sw = 0.90, gap = 0.55, relief = 0.60);
        mono_emboss_top(tol_txt, 0.0, -4.80, carrier_deck_z, cap_h = 3.60, std_w = 2.30, sw = 0.88, gap = 0.52, relief = 0.60);
    }
}

module duplo_comparator_base_2x2_solid() {
    // Underside ID: flip about X to read it from below. Keep the whole upper
    // deck untouched: the mating plate contacts parts of the central valley.
    difference() {
        block(
            width = 2,
            length = 2,
            height = 1,
            type = "baseplate",
            brand = "duplo",
            stud_type = "solid",
            stud_rescale = duplo_stud_rescale
        );
        rotate([180, 0, 0]) mono_deboss_top(
            "DB2 R2",
            x = 0.0,
            y = 0.0,
            z_surf = 0.0,
            cap_h = 5.20,
            std_w = 3.20,
            sw = 0.72,
            gap = 0.65,
            depth = 0.40
        );
    }
}

module duplo_comparator_plate_2x2_solid() {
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
        mono_emboss_top("DP2 R2", 0.0, 3.20, 9.60, cap_h = 4.60, std_w = 2.75, sw = 0.90, gap = 0.58, relief = 0.60);
        mono_emboss_top("16MM",   0.0, -3.40, 9.60, cap_h = 3.60, std_w = 2.40, sw = 0.88, gap = 0.55, relief = 0.60);
    }
}

// ============================================================================
// STAGE 2A: RETRO MINI HORIZONTAL STAGGERED SECTION COUPON (`RMS R2`)
// ============================================================================
module section_retromini_staggered_local() {
    slots = [
        [-24.0,  14.0], // Slot L (Case X=-24, Y=112)
        [ 24.0,  14.0], // Slot R (Case X=+24, Y=112)
        [  0.0, -18.0]  // Slot C (Case X=0,   Y=80)
    ];

    union() {
        difference() {
            rbox(-44.5, 44.5, -30.0, 30.0, 0, slab_thick, 3.0);
            for (sx = [-1, 1])
                rbox(sx * 29.5 - 10.5, sx * 29.5 + 10.5, -24.5, -8.5, -0.1, slab_thick + 0.2, 2.5);
        }
        translate([0, 0, slab_thick]) {
            for (s = slots)
                translate([s[0], s[1], 0])
                    modmount_bay_features(3, 3, true);

            // Primary physical ID `RMS R2` in aft-center open floor aisle (X in [-9.2, +7.2], Y in [+23.8, +27.6]):
            // > 1.5 mm clear of Slot L (-24,14) and Slot R (+24,14) carriers, clips, and Qwiic plugs!
            mono_emboss_top("RMS R2", -1.0, 25.7, 0.0, cap_h = 3.80, std_w = 2.35, sw = 0.88, gap = 0.52, relief = 0.60);
            north_arrow_emboss(-1.0, 20.6, 0.0, w = 4.0, h = 2.6, relief = 0.60);
            mono_emboss_top("L", -40.8, 14.0, 0.0, cap_h = 3.60, std_w = 2.30, sw = 0.88, gap = 0.50, relief = 0.60);
            mono_emboss_top("R",  40.8, 14.0, 0.0, cap_h = 3.60, std_w = 2.30, sw = 0.88, gap = 0.50, relief = 0.60);
            mono_emboss_top("C",   0.0, -2.8, 0.0, cap_h = 3.40, std_w = 2.25, sw = 0.88, gap = 0.50, relief = 0.60);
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
// STAGE 2B: ditherCam VERTICAL-PRINT REAR SOLE SECTION COUPON (`DCS R2`)
// ============================================================================
module section_dithercam_in_camera_print_space() {
    z_p0 = 30.50;
    z_p1 = 58.00;
    y_sole_outer = 104.50;
    y_sole_inner = 102.10;

    union() {
        difference() {
            // 1. Exact ditherCam sole + right structural buttress L-section (Z_print in [30.50, 58.00])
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

            // 2. Debossed -0.40 mm physical ID `DCS R2` on non-mating exterior vertical face (Y_print = 104.50 mm):
            //    Viewed from +Y_print with +Z_print UP, left-to-right runs toward -X_print -> mirror([1,0,0]).
            //    6.00 mm cap height (30 layers tall!), 0.80 mm groove width, 2.00 mm residual wall, 0.00 mm envelope growth!
            translate([35.50, y_sole_outer + 0.08, 44.25])
                rotate([90, 0, 0])
                    mirror([1, 0, 0])
                        linear_extrude(height = 0.48, convexity = 8)
                            mono_text_2d("DCS R2", cap_h = 6.00, std_w = 3.40, sw = 0.80, gap = 0.70);
        }

        // 3. Integrated ModMount v0.1 3x3 bay on vertical sole interior face (Y_print = 102.10 mm, Z_slot = 45.50 mm)
        translate([33.00, y_sole_inner, 45.50])
            rotate([90, 0, 0])
                modmount_bay_features(3, 3, true);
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
        translate([-36.25, -100.0, -30.50])
            section_dithercam_in_camera_print_space();
    }
}

// ============================================================================
// STAGE 3A: CANDIDATE IMU CARRIER — ADAFRUIT LSM6DS3TR-C (#4503 -> `IMU R2`)
// ============================================================================
module carrier_imu_4503_solid() {
    tray_w = 23.60;
    tray_d = 29.20;
    z_pcb_bot = carrier_deck_z + 2.60;

    difference() {
        union() {
            carrier_base_solid(c_active, tray_w, tray_d, carrier_deck_z);

            rbox(-11.80, -9.20, -13.60, 13.60, carrier_deck_z - 0.1, z_pcb_bot + 1.80, 1.0);
            for (hy = [-10.16, 10.16]) {
                hull() {
                    translate([-6.35, hy, carrier_deck_z - 0.1])
                        cylinder(d = 5.40, h = 0.20);
                    translate([-6.35, hy, carrier_deck_z - 0.1])
                        cylinder(d = 4.60, h = 2.70);
                }
                rbox(-10.20, -7.80, hy - 1.60, hy + 1.60, carrier_deck_z - 0.1, z_pcb_bot, 0.4);
            }

            rbox(7.95, 11.50, -12.20, 12.20, carrier_deck_z - 0.1, z_pcb_bot, 0.5);
            rbox(9.20, 11.75, -13.50, 13.50, carrier_deck_z - 0.1, z_pcb_bot + 2.75, 0.9);
            translate([0, 9.50, 0])
                rotate([90, 0, 0])
                    linear_extrude(height = 19.00, convexity = 4)
                        polygon([
                            [9.50, z_pcb_bot + 1.65],
                            [8.10, z_pcb_bot + 1.75],
                            [8.10, z_pcb_bot + 2.05],
                            [9.50, z_pcb_bot + 2.70]
                        ]);

            for (sy = [-1, 1])
                rbox(-11.50, -6.80, sy * 13.60 - 0.70, sy * 13.60 + 0.70, carrier_deck_z - 0.1, z_pcb_bot + 1.40, 0.35);

            // Physical ID `IMU R2` + orientation arrow on recessed deck (Z = 6.20..6.80 mm, 2.00 mm below PCB & clear of JP1/JP2/SJ1!)
            mono_emboss_top("IMU R2", -0.80, -1.20, carrier_deck_z, cap_h = 4.20, std_w = 2.40, sw = 0.90, gap = 0.52, relief = 0.60, rot_deg = 90);
            mono_emboss_top("+X",     3.60,  8.60, carrier_deck_z, cap_h = 3.10, std_w = 2.05, sw = 0.86, gap = 0.45, relief = 0.60);
            north_arrow_emboss(-0.80, 10.10, carrier_deck_z, w = 3.8, h = 2.5, relief = 0.60);
        }

        for (hy = [-10.16, 10.16]) {
            translate([-6.35, hy, z_pcb_bot - 3.05])
                cylinder(d = 1.85, h = 3.55);
            translate([-6.35, hy, z_pcb_bot - 0.35])
                cylinder(d1 = 1.85, d2 = 2.40, h = 0.45);
        }
    }
}

// ============================================================================
// STAGE 3B: CANDIDATE HAPTIC CARRIER — SPARKFUN DA7280 (`HAP R2`)
// ============================================================================
module carrier_haptic_rob17590_solid() {
    tray_w = 31.40;
    tray_d = 28.80;
    z_pcb_bot = carrier_deck_z + 2.60;
    holes = [
        [-12.065,  10.16],
        [  8.255,  10.16],
        [  8.255, -10.16]
    ];

    difference() {
        union() {
            difference() {
                union() {
                    carrier_base_solid(c_active, 26.80, tray_d, carrier_deck_z);
                    hull() {
                        rbox(-13.30, 13.30, -tray_d/2, tray_d/2, carrier_deck_z - 0.20, carrier_deck_z, foot_corner_r);
                        rbox(-tray_w/2, tray_w/2, -tray_d/2, tray_d/2, z_pcb_bot - 0.10, z_pcb_bot + 1.70, foot_corner_r);
                    }
                }
                rbox(-14.92, 14.92, -13.02, 13.02, carrier_deck_z + 0.02, z_pcb_bot + 2.20, 0.8);
                rbox(-7.50, 7.50, -16.00, 16.00, carrier_deck_z + 0.02, z_pcb_bot + 2.20, 0.5);
            }

            for (h = holes) {
                hull() {
                    translate([h[0], h[1], carrier_deck_z - 0.15])
                        cylinder(d = 5.40, h = 0.20);
                    translate([h[0], h[1], z_pcb_bot - 0.10])
                        cylinder(d = 5.00, h = 0.10);
                }
            }

            rbox(-11.20, -8.80, -12.60, -10.80, carrier_deck_z - 0.15, z_pcb_bot, 0.4);

            // Physical ID `HAP R2` + North arrow on recessed deck (X in [-6.0, -1.8], Z = 6.20..6.80 mm):
            // Clear of M1 leads (X>=0.75), isolation slot (X>=-2.27), LRA (+8.485), J3/J4/J5, and 1.55 mm below JP1..4!
            mono_emboss_top("HAP R2", -3.90, -0.80, carrier_deck_z, cap_h = 4.20, std_w = 2.45, sw = 0.90, gap = 0.52, relief = 0.60, rot_deg = 90);
            north_arrow_emboss(0.00, 10.20, carrier_deck_z, w = 4.0, h = 2.6, relief = 0.60);
        }

        for (h = holes) {
            translate([h[0], h[1], z_pcb_bot - 3.05])
                cylinder(d = 2.30, h = 3.55);
            translate([h[0], h[1], z_pcb_bot - 0.35])
                cylinder(d1 = 2.30, d2 = 2.85, h = 0.50);
        }
    }
}

// ============================================================================
// STAGE 3C: UNIDENTIFIED PRESSURE BREAKOUT — OPEN BLANK (`BLK R2`)
// ============================================================================
module carrier_pressure_blank_open_solid() {
    union() {
        carrier_base_solid(c_active, foot_outer_w, foot_outer_w, carrier_deck_z);
        difference() {
            rbox(-foot_outer_w/2, foot_outer_w/2, -foot_outer_w/2, foot_outer_w/2, carrier_deck_z - 0.1, carrier_deck_z + 1.60, foot_corner_r);
            rbox(-9.40, 9.40, -9.40, 9.40, carrier_deck_z - 0.2, carrier_deck_z + 2.00, 1.2);
            rbox(-4.00, 4.00, -13.00, 13.00, carrier_deck_z + 0.05, carrier_deck_z + 2.00, 0.5);
        }
        north_arrow_emboss(0.0, 6.80, carrier_deck_z, w = 3.8, h = 2.4, relief = 0.60);
        mono_emboss_top("BLK R2", 0.0,  1.50, carrier_deck_z, cap_h = 4.00, std_w = 2.30, sw = 0.90, gap = 0.48, relief = 0.60);
        mono_emboss_top("ID?",    0.0, -4.40, carrier_deck_z, cap_h = 3.60, std_w = 2.35, sw = 0.88, gap = 0.52, relief = 0.60);
    }
}

// ============================================================================
// VERIFICATION REFERENCE HARDWARE ENVELOPES (Seated in Carrier Frame)
// ============================================================================
module ref_pcb_imu_4503_solid() {
    z0 = carrier_deck_z + 2.60;
    union() {
        difference() {
            rbox(-8.89, 8.89, -12.70, 12.70, z0, z0 + 1.60, 2.54);
            for (hy = [-10.16, 10.16])
                translate([-6.35, hy, z0 - 0.2])
                    cylinder(d = 2.50, h = 2.00);
        }
        rbox(5.45, 7.25, -10.90, 10.90, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(-7.25, -5.45, -5.80, 5.80, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(1.80, 3.60, -7.20, -5.10, z0 - 0.50, z0 + 0.05, 0.2);
        rbox(-1.50, 1.50, -1.50, 1.50, z0 + 1.55, z0 + 2.50, 0.2);
        for (sy = [-1, 1]) {
            rbox(-3.00, 3.00, sy * 10.16 - 2.15, sy * 10.16 + 2.15, z0 + 1.55, z0 + 4.55, 0.2);
            if (sy > 0 || include_fwd_plug)
                rbox(-3.10, 3.10, (sy > 0) ? 12.00 : -20.00, (sy > 0) ? 20.00 : -12.00, z0 + 1.40, z0 + 4.60, 0.3);
        }
    }
}

module ref_pcb_haptic_rob17590_solid() {
    z0 = carrier_deck_z + 2.60;
    holes = [[-12.065, 10.16], [8.255, 10.16], [8.255, -10.16]];
    union() {
        difference() {
            rbox(-14.605, 14.605, -12.70, 12.70, z0, z0 + 1.60, 0.4);
            for (h = holes)
                translate([h[0], h[1], z0 - 0.2])
                    cylinder(d = 3.048, h = 2.00);
            rbox(-2.274, 1.395, -4.30, 4.20, z0 - 0.2, z0 + 2.00, 1.2);
        }
        rbox(-14.25, -12.40, -12.00, 7.00, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(-8.50, -6.90, 10.50, 12.10, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(0.75, 2.50, -2.20, 2.20, z0 - 1.60, z0 + 0.05, 0.3);
        rbox(-5.50, 4.95, -11.50, 11.50, z0 - 0.45, z0 + 0.05, 0.3);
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
    coupon_foot_solid("FT1 R2", "0.12", c_active);
} else if (part == "coupon_foot_T2") {
    coupon_foot_solid("FT2 R2", "0.20", c_active);
} else if (part == "coupon_foot_T3") {
    coupon_foot_solid("FT3 R2", "0.28", c_active);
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
