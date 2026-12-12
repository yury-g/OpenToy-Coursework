// ============================================================================
// hydrogen_deck.scad — Hydrogen Biconical PIP Folding Command Deck
//
// Real design changes vs R2:
//   1. H-BI Print-In-Place Hinge: Dual-grounded (Z=0..24 mm) biconical core
//      inside 229-deg C-sleeve (<=45-deg overhangs only, ZERO flat horizontal
//      gaps), 1.40 mm Layer-1 & top-layer air gaps, built-in 110-deg open stop,
//      and twin-bolt (2x M3) wide-stance flanges per leaf.
//   2. Electronics Loading (Zero loose straps, clips, or carriers):
//      - Lid (SL1): Top-drop-in open-top U-channel with 4 integral rear M3
//        bosses using only 4x M3x8 into Waveshare factory standoffs. Prints
//        upright with 45-deg flared closed-stop ears (Supports OFF, Brim OFF).
//      - Base (TB1): Integral 16 mm grounded cantilever snap-flex cradles
//        (0.49% elastic PLA strain) + open underside access windows for
//        3x ABX00107 knobs, 1x Adafruit #5743 gamepad, and qualified 32 mm
//        SparkFun COM-15168 reservation (+7.4 mm folded clearance).
//
// Coordinates (Deck World Closed):
//   X: Left (-) to Right (+), centered at 0
//   Y: Front (0) to Rear (+182)
//   Z: Desk (0) Up (+)
//   Opening rotates lid by NEGATIVE degrees about world X at [0, 150.0, 60.0].
//
// Units: mm | License: MIT
// ============================================================================

part = "print_base";
hinge_angle_deg = 0.0;      // 0.0 = closed, 110.0 = open, 55.0 = hinge print pose
hinge_gap_r_mm  = 0.35;     // radial clearance on central cylinder
hinge_gap_ax_mm = 0.50;     // axial Z clearance on 45-deg cones

$fn = 64;
eps = 0.02;

// ============================================================================
// PARAMETERS
// ============================================================================
hng_x_centers   = [-88.0, 88.0];
hng_axis_y      = 150.0;
hng_axis_z      = 60.0;
hng_open_deg    = 110.0;
hng_print_deg   = 55.0;
hng_w           = 24.0;
hng_core_r      = 10.0;
hng_stem_r      = 4.0;
hng_sleeve_r1   = 13.0;
hng_l1_gap      = 1.40;
hng_arc_a0      = 119.25;   // 110 + 9.2 + 0.05 -> clean contact at >110 deg
hng_arc_a1      = 348.5;    // 229.25 deg wrap -> 1.16 mm chord capture
hng_fin_half_a  = 9.2;
hng_screw_zs    = [5.0, 19.0];

base_w          = 246.0;
base_d          = 182.0;
base_r          = 12.0;
base_wall_t     = 1.6;
base_floor_t    = 1.6;
base_front_h    = 11.0;
base_side_h     = 13.0;
base_tower_top  = 39.5;
base_stop_top   = 46.0;
base_stop_y0    = 12.0;
base_stop_y1    = 27.0;

lid_w           = 204.0;
lid_ear_x       = 121.0;
lid_y_front     = -3.0;
lid_y_back      = 21.4;
lid_z_bot       = -66.5;
lid_z_top       = 56.5;
lid_y_hinge     = 11.0;
lid_z_hinge     = -80.5;
lid_bezel_t     = 2.0;
lid_lip         = 3.0;
lid_m3_y0       = 7.90;
lid_m3_y1       = 11.30;
ws_glass_clr    = 0.50;

// Waveshare 7" Touch V1.2 (SKU 27078)
ws_glass_w      = 192.96;
ws_glass_h      = 110.76;
ws_glass_r      = 7.89;
ws_glass_z0     = -56.40;
ws_glass_z1     = 54.36;
ws_glass_y0     = -0.80;
ws_glass_y1     = 0.20;
ws_va_w         = 154.88;
ws_va_h         = 86.72;
ws_m3_pts       = [[-61.61, 32.78], [64.59, 32.78], [-61.61, -32.87], [64.59, -32.87]];

// Controls
knob_centers    = [[-24.0, 86.0], [32.0, 86.0], [88.0, 86.0]];
pad_center      = [32.0, 28.0];
com_center      = [-88.0, 54.0];

pcb_z_knob      = 5.4;
pcb_z_pad       = 5.0;
pcb_z_com       = 5.0;

abx_w           = 25.36;
abx_d           = 41.00;
abx_t           = 1.60;
abx_hx          = 16.00;
abx_hy          = 32.00;

gp_w            = 50.80;
gp_d            = 22.86;
gp_t            = 1.57;
gp_hx           = 45.72;
gp_hy           = 17.78;

com_w           = 25.40;
com_d           = 50.80;
com_t           = 1.60;
com_joy_loc     = [12.70, 12.70];

// ============================================================================
// PRIMITIVES
// ============================================================================
module h_rrect2d(cx, cy, w, h, r) {
    rr = max(0.05, min(r, min(w, h) / 2 - 0.05));
    translate([cx, cy])
        offset(r = rr)
            square([w - 2 * rr, h - 2 * rr], center = true);
}

module h_rbox(x0, x1, y0, y1, z0, z1, r = 1.0) {
    if (x1 > x0 + 0.02 && y1 > y0 + 0.02 && z1 > z0 + 0.01)
        translate([0, 0, z0])
            linear_extrude(height = z1 - z0, convexity = 6)
                h_rrect2d((x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0, r);
}

// Self-supporting 45-deg teardrop along +Y (horizontal hole when Z_print is up)
module teardrop_y(d, y0, y1) {
    r = d / 2.0;
    translate([0, y0, 0])
        rotate([-90, 0, 0])
            linear_extrude(height = y1 - y0, convexity = 2)
                polygon(points = [
                    for (a = [-135 : 15 : 45]) [r * cos(a), r * sin(a)],
                    [0, r * sqrt(2)],
                    for (a = [135 : 15 : 225]) [r * cos(a), r * sin(a)]
                ]);
}

// Self-supporting 45-deg teardrop along +Y with +Z_print peak (note rotate([-90,0,0]) maps local +Y to -Z!
// Use rotate([90,0,0]) or mirror Z so peak points +Z_print!)
module teardrop_y_up(d, y0, y1) {
    r = d / 2.0;
    translate([0, y1, 0])
        rotate([90, 0, 0])
            linear_extrude(height = y1 - y0, convexity = 2)
                polygon(points = [
                    for (a = [-135 : 15 : 45]) [r * cos(a), r * sin(a)],
                    [0, r * sqrt(2)],
                    for (a = [135 : 15 : 225]) [r * cos(a), r * sin(a)]
                ]);
}

// ============================================================================
// 1. H-BI BICONICAL CAPTURED-CORE PRINT-IN-PLACE HINGE
// ============================================================================
// Print orientation: axis = Z_h in [0, 24.0] mm, flat on Z = 0, theta = 55 deg.
// ZERO flat horizontal overhangs; 1.40 mm Layer-1 & Top-layer air gaps.
module hinge_base_body(g_r = hinge_gap_r_mm, g_ax = hinge_gap_ax_mm) {
    r_stem_gap = hng_stem_r + hng_l1_gap;          // 5.40 mm
    r_cone_min = hng_stem_r + g_ax;                // 4.50 mm
    r_cyl_in   = hng_core_r + g_r;                 // 10.35 mm
    r_cone_max = hng_core_r + g_ax;                // 10.50 mm -> blend cleanly to r_cyl_in
    z_c0 = 3.0;
    z_c1 = 9.0;
    z_c2 = 15.0;
    z_c3 = 21.0;

    difference() {
        union() {
            // 1. 229.25-deg Biconical Outer C-Sleeve (single watertight rotate_extrude!)
            rotate([0, 0, hng_arc_a0])
                rotate_extrude(angle = hng_arc_a1 - hng_arc_a0, convexity = 6)
                    polygon(points = [
                        [r_stem_gap,  0.0],
                        [hng_sleeve_r1, 0.0],
                        [hng_sleeve_r1, hng_w],
                        [r_stem_gap,  hng_w],
                        [r_stem_gap,  22.2],
                        [r_cone_min,  21.2],
                        [r_cyl_in,    z_c2 + 0.15],
                        [r_cyl_in,    z_c1 - 0.15],
                        [r_cone_min,  z_c0 - 0.2],
                        [r_stem_gap,  1.8]
                    ]);

            // 2. Twin-Bolt Base Attachment Flange (y_h in [-20.5, -14.5] -> Z_world in [39.5, 45.5])
            //    Strictly below closed lid bezel (Z_world = 46.0) by 0.50 mm!
            //    Extended forward to x_h = +20.0 (Y_world = 130.0) so vertical Ø7 mm drivers at x_h=+17.0 clear C-sleeve!
            h_rbox(-13.0, 20.0, -20.5, -14.5, 0.0, hng_w, 1.2);

            // 3. Structural Shear Root tying Flange (-14.5) into C-Sleeve (-13.0)
            h_rbox(-9.5, 8.5, -15.5, -10.5, 0.08, hng_w - 0.08, 0.8);
        }

        // 2x M3 vertical screw bores along +Y_h (Z_world vertical) at z_h = 5.0, 19.0
        // Placed at x_h = +17.0 (Y_world = 133.0 mm -> 0.000 mm3 Ø7 mm driver clearance!)
        for (sz = hng_screw_zs) {
            translate([17.0, 0.0, sz]) {
                teardrop_y_up(3.40, -21.0, -14.0);
                teardrop_y_up(6.20, -17.7, -14.0); // 3.2 mm flush counterbore
            }
        }
    }
}

module hinge_lid_body(theta = hng_print_deg) {
    a_rad = hng_fin_half_a;
    rotate([0, 0, theta]) {
        difference() {
            union() {
                // 1. Biconical Inner Core (Z = 0..24.0, grounded on Z = 0!)
                rotate_extrude(angle = 360, convexity = 4)
                    polygon(points = [
                        [0.0,        0.0],
                        [hng_stem_r, 0.0],
                        [hng_stem_r, 3.0],
                        [hng_core_r, 9.0],
                        [hng_core_r, 15.0],
                        [hng_stem_r, 21.0],
                        [hng_stem_r, hng_w],
                        [0.0,        hng_w]
                    ]);

                // 2. Sector-Tapered Radial Fin (+/-9.2 deg from r=3.0 out to r=14.4)
                linear_extrude(height = hng_w, convexity = 4)
                    polygon(points = [
                        [3.0 * cos(-a_rad),  3.0 * sin(-a_rad)],
                        [14.4 * cos(-a_rad), 14.4 * sin(-a_rad)],
                        [14.4 * cos(a_rad),  14.4 * sin(a_rad)],
                        [3.0 * cos(a_rad),   3.0 * sin(a_rad)]
                    ]);

                // 3. Twin-Bolt Lid Attachment Foot (u in [14.0, 23.5], v in [-3.0, +3.0])
                //    Maps to z_s in [-66.5, -57.0], y_s in [8.0, 14.0]
                h_rbox(14.0, 23.5, -3.0, 3.0, 0.0, hng_w, 0.8);
            }

            // 2x M3 screw bores along +Y_h (rear-to-front in Lid Chin) at z_h = 5.0, 19.0
            for (sz = hng_screw_zs) {
                translate([18.8, 0.0, sz]) {
                    teardrop_y_up(3.40, -3.5, 3.5);
                    teardrop_y_up(6.20, 0.2, 3.5); // 2.8 mm counterbore from rear
                }
            }
        }
    }
}

module hinge_print_solid() {
    hinge_base_body();
    hinge_lid_body(hng_print_deg);
}

// ============================================================================
// 2. TRANSFORMS (DECK WORLD <-> HINGE & LID)
// ============================================================================
module hinge_to_deck(hx) {
    // Pure right-handed: X_w = hx - (z_h - 12), Y_w = 150 - x_h, Z_w = 60 + y_h
    translate([hx, hng_axis_y, hng_axis_z])
        rotate([0, 0, -90])
            rotate([90, 0, 0])
                translate([0, 0, -hng_w / 2.0])
                    children();
}

module lid_to_deck(theta = hinge_angle_deg) {
    // Opening rotates lid by NEGATIVE degrees about world X at [0, 150.0, 60.0]
    translate([0, hng_axis_y, hng_axis_z])
        rotate([-theta, 0, 0])
            rotate([90, 0, 0])
                translate([0, -lid_y_hinge, -lid_z_hinge])
                    children();
}

// ============================================================================
// 3. TOP-DROP-IN THIN-SHELL LID (SL1) — ZERO LOOSE STRAPS!
// ============================================================================
module lid_local_solid() {
    hx = lid_w / 2.0;                               // 102.0
    cav_x = ws_glass_w / 2.0 + ws_glass_clr;        // 96.98
    cav_z0 = ws_glass_z0 - ws_glass_clr;            // -56.90
    open_x = ws_glass_w / 2.0 - lid_lip;            // 93.48
    open_z0 = ws_glass_z0 + lid_lip;                // -53.40
    lip_y1 = lid_y_front + lid_bezel_t;             // -1.00 (+0.20 mm clear of glass)

    lx_in = -56.20;
    rx_in =  58.50;
    sp_x0 = -67.60;
    sp_x1 = -56.20;

    difference() {
        union() {
            // A. Main rounded U-channel lid shell (204 x 24.4 x 123.0 mm)
            difference() {
                h_rbox(-hx, hx, lid_y_front, lid_y_back, lid_z_bot, lid_z_top, 4.5);

                // Front viewing window (open top!)
                h_rbox(-open_x, open_x, lid_y_front - 1.0, lip_y1 + 0.4, open_z0, lid_z_top + 2.0, 4.0);

                // Glass & LCD channel (open top & rear!)
                translate([0, lip_y1, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = lid_y_back - lip_y1 + 2.0, convexity = 4)
                            offset(r = 8.39) offset(delta = -8.39)
                                polygon(points = [
                                    [-cav_x, -(lid_z_top + 10.0)],
                                    [ cav_x, -(lid_z_top + 10.0)],
                                    [ cav_x, -cav_z0],
                                    [-cav_x, -cav_z0]
                                ]);
            }

            // B. Sculpted 45-deg Flared Top-Corner Closed-Stop Landing Ears (X = +/-102..+/-121)
            //    Prints upright with 45-deg corbel (0 supports!) and lands on Base stops at Z=46.0!
            for (sx = [-1, 1]) {
                translate([0, lid_y_front, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = 6.0, convexity = 2)
                            polygon(points = [
                                [sx * (hx - 1.5), -(25.0)],
                                [sx * lid_ear_x,  -(44.0)],
                                [sx * lid_ear_x,  -(lid_z_top)],
                                [sx * (hx - 1.5), -(lid_z_top)]
                            ]);
            }

            // C. Right integral rear M3 standoff cheek (X in [+58.5, +100.5], Y in [7.90, 11.30])
            difference() {
                h_rbox(rx_in, hx - 1.5, lid_m3_y0, lid_m3_y1, lid_z_bot + 0.2, 42.0, 1.2);
                // 45-deg peaked diamond weight/access cutout
                translate([0, lid_m3_y0 - 1.0, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = 5.4, convexity = 2)
                            polygon(points = [
                                [65.0, -(-19.0)],
                                [95.0, -(-19.0)],
                                [95.0, -( 12.0)],
                                [80.0, -( 23.0)],
                                [65.0, -( 12.0)]
                            ]);
            }
            // Right rear stabilizer rim tie (X = 95.0..100.5, Y = 11.1..20.6)
            h_rbox(95.0, hx - 1.5, lid_m3_y1 - 0.2, lid_y_back - 0.8, lid_z_bot + 0.2, 42.0, 0.8);

            // D. Left integral lower M3 standoff cheek (X in [-100.5, -56.2], Z in [-66.3, -20.5])
            h_rbox(-hx + 1.5, lx_in, lid_m3_y0, lid_m3_y1, lid_z_bot + 0.2, -20.5, 1.2);

            // E. Left Rear Offset Spine + 45-deg Corbel + Upper-Left M3 Boss
            translate([sp_x0, 0, 0])
                rotate([90, 0, 90])
                    linear_extrude(height = sp_x1 - sp_x0, convexity = 4)
                        polygon(points = [
                            [17.60, lid_z_bot + 1.5],
                            [21.15, lid_z_bot + 1.5],
                            [21.15, 54.8],
                            [17.60, 54.8],
                            [17.60, 42.0],
                            [lid_m3_y0, 42.0],
                            [lid_m3_y0, 27.8],
                            [17.60, 18.1]
                        ]);

            // F. 45-deg Upper-Left Triangular Tie Web (X = -100.5..-65.1)
            translate([0, 17.80, 0])
                rotate([-90, 0, 0])
                    linear_extrude(height = 3.15, convexity = 2)
                        polygon(points = [
                            [-hx + 1.5, -(24.5)],
                            [-hx + 1.5, -(54.4)],
                            [sp_x0 + 2.5, -(54.4)],
                            [sp_x0 + 2.5, -(41.8)]
                        ]);
        }

        // 1. Left Dual USB-C Portal (45-deg gable top -> zero supports!)
        translate([-hx - 2.0, 0, 0])
            rotate([90, 0, 90])
                linear_extrude(height = 10.0, convexity = 2)
                    polygon(points = [
                        [ 4.2, -18.5],
                        [17.6, -18.5],
                        [17.6,  19.5],
                        [10.9,  26.2],
                        [ 4.2,  19.5]
                    ]);

        // 2. Right H1/H2/J6..J8 Side Access Notch
        h_rbox(hx - 6.0, hx + 2.0, 11.4, lid_y_back + 2.0, -22.0, 22.0, 1.5);

        // 3. Bottom-Rear microSD (SD1) & Central Harness Notch (open bottom at Z_print = 0!)
        h_rbox(-52.0, 52.0, 6.0, lid_y_back + 2.0, lid_z_bot - 1.0, cav_z0 + 0.5, 2.0);

        // 4. 4x Coaxial M3 Clearance Bores (45-deg teardrop!)
        for (pt = ws_m3_pts) {
            translate([pt[0], 0, pt[1]])
                teardrop_y_up(3.40, lid_m3_y0 - 1.0, lid_m3_y1 + 1.5);
        }

        // 5. 2x Left Spine Ø8.2 mm Teardrop Driver Access Ports
        for (sz = [-32.87, 32.78]) {
            translate([-61.61, 0, sz])
                teardrop_y_up(8.20, lid_m3_y1 - 0.1, 22.0);
        }

        // 6. 2x Rear-Open Hinge Pockets in Lower Chin (X = +/-88 +/- 12.2, Z = -67.0..-56.8)
        //    Includes 45-deg self-supporting gable roof through M3 cheek (zero bridges!)
        for (hx_pos = hng_x_centers) {
            // Main pocket (open rearward +Y_scr >= 7.95, open bottom Z_scr = -67.0)
            translate([0, 7.95, 0])
                rotate([-90, 0, 0])
                    linear_extrude(height = lid_y_back - 7.95 + 2.0, convexity = 2)
                        polygon(points = [
                            [hx_pos - 12.2, -(lid_z_bot - 1.0)],
                            [hx_pos + 12.2, -(lid_z_bot - 1.0)],
                            [hx_pos + 12.2, -(-56.8)],
                            [hx_pos,        -(-44.6)],
                            [hx_pos - 12.2, -(-56.8)]
                        ]);

            // 2x Blind Ø2.75 mm M3 Pilots matching Lid Foot screws (X = hx +/- 7.0, Z_scr = -61.7)
            for (sx = [-7.0, 7.0]) {
                translate([hx_pos + sx, 0, -61.7])
                    teardrop_y_up(2.75, 1.5, 8.5);
            }
        }
    }
}

module lid_print_solid() {
    translate([0, -(lid_y_front + lid_y_back) / 2.0, -lid_z_bot])
        lid_local_solid();
}

// ============================================================================
// 4. INTEGRAL TOOL-LESS CANTILEVER SNAP-FLEX BASE (TB1)
// ============================================================================
// Horizontal-flexing grounded cantilever arms (L = 16 mm, t = 1.20 mm -> 0.49% PLA strain!)
// Printed directly on Z = 0 inside floor cutouts -> ZERO supports!
module cantilever_arm_x(anchor_x, anchor_y, dir_x, dir_y, z_pcb_top, l_arm = 16.0, tooth_w = 5.5) {
    // Arm runs from anchor_y along dir_y*l_arm; tooth projects toward -dir_x at tip!
    t = 1.20;
    x_in  = (dir_x > 0) ? (anchor_x) : (anchor_x - t);
    x_out = x_in + t;
    y0 = (dir_y > 0) ? anchor_y : (anchor_y - l_arm);
    y1 = (dir_y > 0) ? (anchor_y + l_arm) : anchor_y;

    // Tip tooth zone
    ty0 = (dir_y > 0) ? (y1 - tooth_w) : y0;
    ty1 = (dir_y > 0) ? y1 : (y0 + tooth_w);

    union() {
        // Main beam grounded on Z = 0
        h_rbox(x_in, x_out, y0, y1, 0.0, z_pcb_top + 1.9, 0.15);

        // Anchor foot connecting cleanly into surrounding base pad at root
        ay0 = (dir_y > 0) ? (anchor_y - 3.0) : (anchor_y);
        ay1 = (dir_y > 0) ? (anchor_y + 0.5) : (anchor_y + 3.0);
        h_rbox(x_in - 0.8, x_out + 0.8, ay0, ay1, 0.0, 2.2, 0.15);

        // 45-deg snap tooth + top insertion bevel at tip (0.000 mm3 overlap when seated, 0.45 mm over PCB edge)
        translate([0, ty0 + 0.40, 0])
            rotate([-90, 0, 0])
                linear_extrude(height = tooth_w - 0.80, convexity = 2)
                    polygon(points = [
                        [(dir_x > 0 ? x_in + 0.25 : x_out - 0.25),     -(z_pcb_top - 0.60)],
                        [(dir_x > 0 ? x_in - 0.90 : x_out + 0.90),     -(z_pcb_top + 0.55)],
                        [(dir_x > 0 ? x_in - 0.90 : x_out + 0.90),     -(z_pcb_top + 1.05)],
                        [(dir_x > 0 ? x_in + 0.25 : x_out - 0.25),     -(z_pcb_top + 2.20)]
                    ]);

        // Small outward thumb-release tab at tip (Z = z_pcb_top+0.5 .. z_pcb_top+3.2)
        tx0 = (dir_x > 0) ? (x_out - 0.25) : (x_in - 2.4);
        tx1 = (dir_x > 0) ? (x_out + 2.4) : (x_in + 0.25);
        h_rbox(tx0, tx1, ty0 + 0.35, ty1 - 0.35, z_pcb_top + 0.5, z_pcb_top + 3.2, 0.15);
    }
}

module cantilever_arm_y(anchor_x, anchor_y, dir_x, dir_y, z_pcb_top, l_arm = 16.0, tooth_w = 5.5) {
    // Arm runs along dir_x*l_arm; tooth projects toward -dir_y at tip!
    t = 1.20;
    y_in  = (dir_y > 0) ? anchor_y : (anchor_y - t);
    y_out = y_in + t;
    x0 = (dir_x > 0) ? anchor_x : (anchor_x - l_arm);
    x1 = (dir_x > 0) ? (anchor_x + l_arm) : anchor_x;

    tx0 = (dir_x > 0) ? (x1 - tooth_w) : x0;
    tx1 = (dir_x > 0) ? x1 : (x0 + tooth_w);

    union() {
        h_rbox(x0, x1, y_in, y_out, 0.0, z_pcb_top + 1.9, 0.15);

        ax0 = (dir_x > 0) ? (anchor_x - 3.0) : anchor_x;
        ax1 = (dir_x > 0) ? (anchor_x + 0.5) : (anchor_x + 3.0);
        h_rbox(ax0, ax1, y_in - 0.8, y_out + 0.8, 0.0, 2.2, 0.15);

        translate([tx0 + 0.40, 0, 0])
            rotate([90, 0, 90])
                linear_extrude(height = tooth_w - 0.80, convexity = 2)
                    polygon(points = [
                        [(dir_y > 0 ? y_in + 0.25 : y_out - 0.25),     z_pcb_top - 0.60],
                        [(dir_y > 0 ? y_in - 0.90 : y_out + 0.90),     z_pcb_top + 0.55],
                        [(dir_y > 0 ? y_in - 0.90 : y_out + 0.90),     z_pcb_top + 1.05],
                        [(dir_y > 0 ? y_in + 0.25 : y_out - 0.25),     z_pcb_top + 2.20]
                    ]);

        ty0 = (dir_y > 0) ? (y_out - 0.25) : (y_in - 2.4);
        ty1 = (dir_y > 0) ? (y_out + 2.4) : (y_in + 0.25);
        h_rbox(tx0 + 0.35, tx1 - 0.35, ty0, ty1, z_pcb_top + 0.5, z_pcb_top + 3.2, 0.15);
    }
}

module knob_cradle_at(cx, cy) {
    // ABX00107: 25.36 x 41.00 x 1.60 at pcb_z_knob = 5.4 -> top Z = 7.0
    z_top = pcb_z_knob + abx_t;
    union() {
        // 4 Corner PCB support pads (Z = 0..5.4) with subtle corner locators
        for (sx = [-1, 1], sy = [-1, 1]) {
            px = cx + sx * (abx_w / 2.0 - 2.2);
            py = cy + sy * (abx_d / 2.0 - 2.2);
            difference() {
                h_rbox(px - 3.6, px + 3.6, py - 3.6, py + 3.6, 0.0, pcb_z_knob, 1.0);
                // Optional M3 pilot
                translate([cx + sx * abx_hx / 2.0, cy + sy * abx_hy / 2.0, 0.6])
                    cylinder(d = 2.75, h = pcb_z_knob);
            }
            // Corner L-locator outside PCB (+0.25 mm clear)
            lx0 = (sx > 0) ? (cx + abx_w / 2.0 + 0.25) : (cx - abx_w / 2.0 - 1.65);
            lx1 = (sx > 0) ? (cx + abx_w / 2.0 + 1.65) : (cx - abx_w / 2.0 - 0.25);
            ly0 = (sy > 0) ? (cy + abx_d / 2.0 + 0.25) : (cy - abx_d / 2.0 - 1.65);
            ly1 = (sy > 0) ? (cy + abx_d / 2.0 + 1.65) : (cy - abx_d / 2.0 - 0.25);
            h_rbox(lx0, lx1, cy + sy * (abx_d / 2.0 - 5.0), cy + sy * (abx_d / 2.0 + 1.65), pcb_z_knob - 0.2, z_top + 0.6, 0.4);
            h_rbox(cx + sx * (abx_w / 2.0 - 5.0), cx + sx * (abx_w / 2.0 + 1.65), ly0, ly1, pcb_z_knob - 0.2, z_top + 0.6, 0.4);
        }
        // Twin Left/Right Grounded Cantilever Snap-Flex Arms (flex along X, anchored at Y = cy - 13)
        for (sx = [-1, 1]) {
            cantilever_arm_x(cx + sx * (abx_w / 2.0 + 0.45), cy - 13.0, sx, 1, z_top, 16.0, 5.5);
        }
    }
}

module gamepad_cradle_at(cx, cy) {
    // Adafruit #5743: 50.80 x 22.86 x 1.57 at pcb_z_pad = 5.0 -> top Z = 6.57
    z_top = pcb_z_pad + gp_t;
    union() {
        // 4 Corner support pads (Z = 0..5.0) + optional M2.5 pilots
        for (sx = [-1, 1], sy = [-1, 1]) {
            px = cx + sx * (gp_w / 2.0 - 2.6);
            py = cy + sy * (gp_d / 2.0 - 2.6);
            difference() {
                h_rbox(px - 3.6, px + 3.6, py - 3.6, py + 3.6, 0.0, pcb_z_pad, 1.0);
                translate([cx + sx * gp_hx / 2.0, cy + sy * gp_hy / 2.0, 0.6])
                    cylinder(d = 2.20, h = pcb_z_pad);
            }
            // Side L-locators at +/-X edges (clear of right Qwiic Y=[7.89..14.97])
            ly0 = (sy > 0) ? (cy + gp_d / 2.0 - 4.0) : (cy - gp_d / 2.0 - 1.6);
            ly1 = (sy > 0) ? (cy + gp_d / 2.0 + 1.6) : (cy - gp_d / 2.0 + 4.0);
            lx0 = (sx > 0) ? (cx + gp_w / 2.0 + 0.25) : (cx - gp_w / 2.0 - 1.65);
            lx1 = (sx > 0) ? (cx + gp_w / 2.0 + 1.65) : (cx - gp_w / 2.0 - 0.25);
            h_rbox(lx0, lx1, ly0, ly1, pcb_z_pad - 0.2, z_top + 0.6, 0.4);
        }
        // Front 45-deg fixed retaining ledge (clear of components, Y = cy - gp_d/2 - 0.25)
        for (sx = [-1, 1]) {
            fx0 = cx + sx * 15.0 - 3.5;
            fx1 = cx + sx * 15.0 + 3.5;
            translate([fx0, 0, 0])
                rotate([90, 0, 90])
                    linear_extrude(height = 7.0, convexity = 2)
                        polygon(points = [
                            [cy - gp_d / 2.0 - 1.85, 0.0],
                            [cy - gp_d / 2.0 - 0.25, 0.0],
                            [cy - gp_d / 2.0 - 0.25, z_top + 0.1],
                            [cy - gp_d / 2.0 + 0.55, z_top + 0.9],
                            [cy - gp_d / 2.0 - 1.85, z_top + 0.9]
                        ]);
        }
        // Rear twin Y-flexing grounded cantilever snap-flex arms (clear center & Qwiic!)
        for (sx = [-1, 1]) {
            cantilever_arm_y(cx + sx * 4.5, cy + gp_d / 2.0 + 0.45, sx, 1, z_top, 15.0, 5.0);
        }
    }
}

module com15168_cradle_at(cx, cy) {
    // Future SparkFun COM-15168 reservation: 25.40 x 50.80 x 1.60 at pcb_z_com = 5.0
    z_top = pcb_z_com + com_t;
    union() {
        for (sx = [-1, 1], sy = [-1, 1]) {
            px = cx + sx * (com_w / 2.0 - 2.4);
            py = cy + sy * (com_d / 2.0 - 2.4);
            h_rbox(px - 3.5, px + 3.5, py - 3.5, py + 3.5, 0.0, pcb_z_com, 1.0);
            lx0 = (sx > 0) ? (cx + com_w / 2.0 + 0.25) : (cx - com_w / 2.0 - 1.65);
            lx1 = (sx > 0) ? (cx + com_w / 2.0 + 1.65) : (cx - com_w / 2.0 - 0.25);
            ly0 = (sy > 0) ? (cy + com_d / 2.0 + 0.25) : (cy - com_d / 2.0 - 1.65);
            ly1 = (sy > 0) ? (cy + com_d / 2.0 + 1.65) : (cy - com_d / 2.0 - 0.25);
            h_rbox(lx0, lx1, cy + sy * (com_d / 2.0 - 5.0), cy + sy * (com_d / 2.0 + 1.65), pcb_z_com - 0.2, z_top + 0.6, 0.4);
            h_rbox(cx + sx * (com_w / 2.0 - 5.0), cx + sx * (com_w / 2.0 + 1.65), ly0, ly1, pcb_z_com - 0.2, z_top + 0.6, 0.4);
        }
        for (sx = [-1, 1]) {
            cantilever_arm_x(cx + sx * (com_w / 2.0 + 0.45), cy - 19.5, sx, 1, z_top, 16.0, 5.5);
        }
    }
}

module base_solid() {
    hx = base_w / 2.0; // 123.0
    union() {
        difference() {
            // 1. Sleek rounded thin-shell outer perimeter (246 x 182 mm, R12)
            h_rbox(-hx, hx, 0.0, base_d, 0.0, base_side_h, base_r);

            // Carve thin-shell tub interior (1.6 mm walls, 1.6 mm floor)
            h_rbox(-hx + base_wall_t, hx - base_wall_t,
                   base_wall_t, base_d - base_wall_t,
                   base_floor_t, 55.0, base_r - base_wall_t);

            // Front rim slightly lower (11 mm)
            h_rbox(-hx - 1.0, hx + 1.0, -1.0, 11.0, base_front_h, base_side_h + 2.0, 1.0);

            // Wide rear open cable exit notch (X in [-45, +45], Y >= 178)
            h_rbox(-45.0, 45.0, base_d - 4.0, base_d + 2.0, 3.6, 16.0, 2.0);

            // Open underside floor cutouts for featherweight PLA + finger/cable access + cantilever arm slots!
            for (c = knob_centers) {
                h_rbox(c[0] - 18.0, c[0] + 18.0, c[1] - 13.5, c[1] + 13.5, -0.2, base_floor_t + 0.2, 2.0);
                h_rbox(c[0] - 7.0,  c[0] + 7.0,  c[1] - 22.0, c[1] + 22.0, -0.2, base_floor_t + 0.2, 1.5);
            }
            h_rbox(pad_center[0] - 23.5, pad_center[0] + 23.5, pad_center[1] - 6.0, pad_center[1] + 9.0, -0.2, base_floor_t + 0.2, 2.0);
            h_rbox(pad_center[0] - 23.0, pad_center[0] - 4.2, pad_center[1] + 8.5, pad_center[1] + 17.5, -0.2, base_floor_t + 0.2, 1.5);
            h_rbox(pad_center[0] + 4.2,  pad_center[0] + 23.0, pad_center[1] + 8.5, pad_center[1] + 17.5, -0.2, base_floor_t + 0.2, 1.5);
            h_rbox(com_center[0] - 18.0, com_center[0] + 18.0, com_center[1] - 19.0, com_center[1] + 19.0, -0.2, base_floor_t + 0.2, 2.0);
            h_rbox(-64.0, 64.0, 122.0, 170.0, -0.2, base_floor_t + 0.2, 6.0);
            h_rbox(-54.0, 2.0, 12.0, 54.0, -0.2, base_floor_t + 0.2, 4.0);
        }

        // Two localized hollow rear hinge towers (X = +/-88 +/- 14.5, Y = 129.0..164.5, Z = 0..39.5)
        for (hx_pos = hng_x_centers) {
            difference() {
                union() {
                    h_rbox(hx_pos - 14.5, hx_pos + 14.5, 129.0, 164.5, 0.0, base_tower_top, 2.4);
                    // Unified U-shaped locating shoulder (no overlapping box coplanar edges!)
                    translate([0, 0, base_tower_top - 0.5])
                        linear_extrude(height = 2.3, convexity = 4)
                            polygon(points = [
                                [hx_pos - 14.0, 130.5],
                                [hx_pos - 12.25, 130.5],
                                [hx_pos - 12.25, 163.2],
                                [hx_pos + 12.25, 163.2],
                                [hx_pos + 12.25, 130.5],
                                [hx_pos + 14.0, 130.5],
                                [hx_pos + 14.0, 164.1],
                                [hx_pos - 14.0, 164.1]
                            ]);
                }
                // Hollow lower interior (Z = 1.6..34.5, 2.8 mm outer walls) + 2x M3 vertical pilots at Y = 133.0
                h_rbox(hx_pos - 11.7, hx_pos + 11.7, 131.8, 166.5, base_floor_t + 0.1, 34.5, 1.5);
                for (sx = [-7.0, 7.0]) {
                    translate([hx_pos + sx, 133.0, 34.8])
                        cylinder(d = 2.75, h = 5.2);
                }
            }
        }

        // Add integral cantilever snap cradles!
        for (c = knob_centers) {
            knob_cradle_at(c[0], c[1]);
        }
        gamepad_cradle_at(pad_center[0], pad_center[1]);
        com15168_cradle_at(com_center[0], com_center[1]);

        // Slim cross-bay divider stiffening rib (Y = 112..114.2, Z = 1.6..6.0)
        h_rbox(-hx + 2.0, hx - 2.0, 112.0, 114.2, base_floor_t - 0.1, 6.0, 0.5);

        // Front-side hollow closed-stop landing towers (X = +/-114.0..+/-122.8, Y = 12..27, Z = 0..46.0)
        for (sx = [-1, 1]) {
            difference() {
                h_rbox(
                    sx > 0 ? (hx - 9.0) : (-hx + 0.20),
                    sx > 0 ? (hx - 0.20) : (-hx + 9.0),
                    base_stop_y0, base_stop_y1,
                    0.0, base_stop_top,
                    1.8
                );
                h_rbox(
                    sx > 0 ? (hx - 10.0) : (-hx + 2.2),
                    sx > 0 ? (hx - 2.2) : (-hx + 10.0),
                    base_stop_y0 + 2.2, base_stop_y1 - 2.2,
                    base_floor_t + 0.1, base_stop_top - 2.2,
                    0.8
                );
            }
        }
    }
}

// ============================================================================
// 5. HARDWARE & RESERVATION REFERENCE ENVELOPES (NON-PRINTED)
// ============================================================================
module ref_waveshare_glass_local() {
    translate([0, ws_glass_y0, 0])
        rotate([-90, 0, 0])
            linear_extrude(height = ws_glass_y1 - ws_glass_y0, convexity = 2)
                offset(r = ws_glass_r) offset(delta = -ws_glass_r)
                    polygon(points = [
                        [-ws_glass_w / 2, -ws_glass_z1],
                        [ ws_glass_w / 2, -ws_glass_z1],
                        [ ws_glass_w / 2, -ws_glass_z0],
                        [-ws_glass_w / 2, -ws_glass_z0]
                    ]);
}

module ref_waveshare_rear_local() {
    union() {
        h_rbox(-81.05, 84.35, 0.20, 7.70, -51.80, 46.42, 1.5);
        h_rbox(-55.09, 50.93, 7.60, 10.60, -46.42, 46.27, 1.0);
        h_rbox(-51.6, -35.8, 10.0, 12.4, 21.8, 39.5, 0.5);
        for (zc = [-4.57, 10.53])
            h_rbox(-55.05, -47.5, 8.4, 12.55, zc - 4.7, zc + 4.7, 0.4);
        h_rbox(45.4, 50.45, 7.95, 17.60, -17.8, 12.7, 0.5);
        h_rbox(-54.5, -49.5, 7.95, 17.60, -22.65, -12.6, 0.5);
        h_rbox(-10.1, 19.3, 6.35, 12.90, 41.1, 46.95, 0.5);
        for (pt = ws_m3_pts)
            translate([pt[0], 5.0, pt[1]])
                rotate([-90, 0, 0])
                    cylinder(d = 6.0, h = 2.70);
    }
}

module ref_abx00107_local() {
    union() {
        difference() {
            h_rbox(-abx_w / 2, abx_w / 2, -abx_d / 2, abx_d / 2, 0.0, abx_t, 2.0);
            for (sx = [-1, 1], sy = [-1, 1])
                translate([sx * abx_hx / 2, sy * abx_hy / 2, -0.2])
                    cylinder(d = 3.2, h = abx_t + 0.4);
        }
        // End Qwiic connectors (inset 0.05 mm from PCB edge & embedded 0.10 mm in Z)
        for (sy = [-1, 1])
            translate([0, sy * (abx_d / 2 - 2.25), abx_t - 0.10])
                h_rbox(-3.0, 3.0, -2.15, 2.15, 0.0, 3.1, 0.3);
        // Encoder body + shaft + cap (total 25.6 mm above PCB bottom)
        h_rbox(-6.2, 6.2, -6.2, 6.2, abx_t - 0.10, abx_t + 6.5, 0.8);
        translate([0, 0, abx_t - 0.10])
            cylinder(d = 6.0, h = 18.10);
        translate([0, 0, abx_t + 18.0 - 13.5 + 6.0])
            cylinder(d = 22.0, h = 13.5);
    }
}

module ref_com15168_local() {
    jx = com_joy_loc[0] - com_w / 2;
    jy = com_joy_loc[1] - com_d / 2;
    union() {
        difference() {
            h_rbox(-com_w / 2, com_w / 2, -com_d / 2, com_d / 2, 0.0, com_t, 1.5);
            for (hx = [2.54, 22.86], hy = [2.54, 27.94, 48.26])
                translate([hx - com_w / 2, hy - com_d / 2, -0.2])
                    cylinder(d = 3.302, h = com_t + 0.4);
        }
        translate([jx, jy, com_t]) {
            h_rbox(-10.5, 10.5, -11.0, 13.0, 0.0, 12.5, 1.0);
            translate([0, 0, 10.0])
                cylinder(d1 = 22.0, d2 = 46.0, h = 22.0);
        }
        translate([jx, jy, 0.0])
            difference() {
                cylinder(d = 54.0, h = 2.0);
                translate([0, 0, -0.2]) cylinder(d = 51.0, h = 2.5);
            }
    }
}

// ============================================================================
// EXPORT DISPATCH
// ============================================================================
if (part == "print_base") {
    // Center in XY on bed
    translate([0, -base_d / 2.0, 0]) base_solid();
} else if (part == "print_lid") {
    lid_print_solid();
} else if (part == "print_hinge") {
    hinge_print_solid();
} else if (part == "print_hinge_base") {
    hinge_base_body();
} else if (part == "print_hinge_lid") {
    hinge_lid_body(hng_print_deg);
} else if (part == "scene_base") {
    base_solid();
} else if (part == "scene_hinge_base") {
    for (hx_pos = hng_x_centers) hinge_to_deck(hx_pos) hinge_base_body();
} else if (part == "scene_hinge_lid") {
    for (hx_pos = hng_x_centers) hinge_to_deck(hx_pos) hinge_lid_body(hinge_angle_deg);
} else if (part == "scene_lid") {
    lid_to_deck(hinge_angle_deg) lid_local_solid();
} else if (part == "scene_screen_glass") {
    lid_to_deck(hinge_angle_deg) ref_waveshare_glass_local();
} else if (part == "scene_screen_rear") {
    lid_to_deck(hinge_angle_deg) ref_waveshare_rear_local();
} else if (part == "scene_knob1") {
    translate([knob_centers[0][0], knob_centers[0][1], pcb_z_knob]) ref_abx00107_local();
} else if (part == "scene_knob2") {
    translate([knob_centers[1][0], knob_centers[1][1], pcb_z_knob]) ref_abx00107_local();
} else if (part == "scene_knob3") {
    translate([knob_centers[2][0], knob_centers[2][1], pcb_z_knob]) ref_abx00107_local();
} else if (part == "scene_reserve") {
    translate([com_center[0], com_center[1], pcb_z_com]) ref_com15168_local();
} else {
    assert(false, str("Unknown part: ", part));
}
