// ============================================================================
// folding_deck.scad — Lightweight Folding Command Deck R2 Parametric CAD
//
// Authoritative parameters: parameters_gen.scad (generated from parameters.json)
// Canonical ModMount source: ../../../../modular-accessory-mounts/revisions/v0.2/cad/modmount_v02.scad
//   (100% solid-Boolean-identical opentoy-modmount-v0.1 mating geometry & CLP R2 clip)
//
// KEY ARCHITECTURE (Folding Command Deck R2 — R1 preserved intact):
//   - Localized Print-In-Place (PIP) captured-trunnion hinges (2x H35 R2 at X = +/-88 mm;
//     154 mm wide open space between them). Short integral 45 deg rounded-tip conical
//     trunnions captured in matching sockets on both ends of each knuckle.
//     NO separate pins, needles, rods, full-width axle, living hinge, or 360-deg joint.
//   - Thin-shell minimum-plastic Base (TB1 R2: 1.6 mm walls/floor + local ribs + 6 designed
//     ModMount v0.1 lock stations + open 146 x 44 x 26 mm rear bus bay) and Thin-shell
//     Rear-Loading Screen Lid (SL1 R2: 1.6 mm walls + 3.0 mm broad front lip + open rear
//     skeleton + 4x slim 3.4 mm M3 clamp straps SB1L/SB1R R2).
//   - Perimeter closed-stop landing ears on SL1 R2 + outer side-wall pads on TB1 R2 form
//     a designed perimeter load path (+7.38 mm modeled bezel clearance / +8.58 mm to cover glass
//     above tallest illustrative knob caps; physical stress, cap height & fit pending).
//   - Support generation OFF (enable_support = 0), Brim OFF across ALL coupons and full U1 plates.
//
// Status:  FIRST-FIT CAD & U1 SLICE STUDY — PHYSICAL FIT NOT TESTED
// License: MIT (OpenToy original geometry & dimension-based reference envelopes)
// Units:   millimeters (mm)
// ============================================================================

include <parameters_gen.scad>
use <../../../../modular-accessory-mounts/revisions/v0.2/cad/modmount_v02.scad>

/* [Export Target & Kinematic Parameters] */
part = "assembly";
hinge_angle_deg = open_angle_deg;   // 0.0 = folded travel, 110.0 = open laptop stop, 104.0 = print pose
hinge_gap_r_mm  = hng_default_gap_r; // 0.25 / 0.35 / 0.45 mm radial clearance
display_pull_mm = 0.0;              // Rear-loading translation of display along +Y_scr
strap_pull_mm   = 0.0;              // Rear-loading translation of SB1L/SB1R straps along +Y_scr
carrier_lift_mm = 0.0;              // Vertical lift of ModMount carriers (+Z)
clip_pinch_mm   = 0.0;              // Canonical CLP R2 squeeze (0.00 = seated, 1.40 = pinched)

$fn = 56;  // Exact match to canonical modmount_v02.scad ($fn = 56)
eps = 0.02;

knc_deck_z = 7.80;
pad_deck_z = mm_carrier_deck_z; // 6.20 mm
lid_y_hinge_local = 8.00;       // Hinge axis passes through y_s = +8.00 -> front bezel at Z_deck=45.0 when folded!

// ============================================================================
// BASIC NON-COPLANAR HELPERS
// ============================================================================
module r2_rrect2d(cx, cy, w, h, r) {
    rr = max(0.05, min(r, min(w, h) / 2 - 0.05));
    translate([cx, cy])
        offset(r = rr)
            square([w - 2 * rr, h - 2 * rr], center = true);
}

module r2_rbox(x0, x1, y0, y1, z0, z1, r = 1.0) {
    if (x1 > x0 + 0.02 && y1 > y0 + 0.02 && z1 > z0 + 0.01)
        translate([0, 0, z0])
            linear_extrude(height = z1 - z0, convexity = 6)
                r2_rrect2d((x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0, r);
}

module r2_annular_sector_2d(r_in, r_out, a0, a1, steps = 40) {
    pts_out = [for (i = [0 : steps]) let(a = a0 + (a1 - a0) * i / steps) [r_out * cos(a), r_out * sin(a)]];
    pts_in  = [for (i = [steps : -1 : 0]) let(a = a0 + (a1 - a0) * i / steps) [r_in * cos(a), r_in * sin(a)]];
    polygon(concat(pts_out, pts_in));
}

// ============================================================================
// LOCALIZED CAPTURED-TRUNNION PRINT-IN-PLACE HINGE (`H25/H35/H45 R2`)
// Print frame (x_h, y_h, z_h):
//   - Hinge axis = Z_h through (0, 0), height z_h in [0, 22.0] mm (flat on Z=0, Supports OFF!)
//   - Body A (Base Clevis Leaf): fixed to TB1 R2; lower cheek Z=0..5, upper cheek Z=17..22
//   - Body B (Lid Knuckle Leaf): rotates 0..110 deg; central knuckle Z=5+g_ax..17-g_ax + Z=0..22 foot
//   - Both ends capture short integral 45 deg conical-domed trunnions pointing +Z_h UP
//     (zero overhang >45 deg, zero supports, zero inserted pins/axle, >=1.4 mm Layer-1 & top-layer gap!)
// ============================================================================
function hng_axial_gap(g_r) = g_r + 0.15;  // 0.25->0.40, 0.35->0.50, 0.45->0.60 mm (2.0 / 2.5 / 3.0 layers!)

module trunnion_cone_solid(z_base) {
    translate([0, 0, z_base])
        rotate_extrude(angle = 360, convexity = 4)
            polygon([
                [0.0,       -0.30],
                [hng_tr_r0, -0.30],
                [hng_tr_r0,  0.00],
                [hng_tr_r1,  hng_tr_cone_h],
                [1.40,       hng_tr_cone_h + 0.90],
                [0.0,        hng_tr_cone_h + 0.90]
            ]);
}

module trunnion_socket_cut(z_base_of_trunnion, z_open, g_r, g_ax) {
    // Exact radial clearance g_r at every Z along the 45 deg flank; flat cap clearance g_ax above crown!
    z_top_tr  = z_base_of_trunnion + hng_tr_cone_h + 0.90;
    z_top_sk  = z_top_tr + g_ax;
    r_at_open = hng_tr_r0 - (z_open - z_base_of_trunnion) + g_r;
    r_at_mid  = hng_tr_r1 + g_r;
    z_mid     = z_base_of_trunnion + hng_tr_cone_h;
    r_at_top  = max(1.20, 1.40 + g_r - (z_top_sk - z_top_tr) * 0.6);
    rotate_extrude(angle = 360, convexity = 4)
        polygon([
            [0.0,              z_open - 0.40],
            [r_at_open + 0.40, z_open - 0.40],
            [r_at_open,        z_open],
            [r_at_mid,         z_mid],
            [1.40 + g_r,       z_top_tr],
            [r_at_top,         z_top_sk],
            [0.0,              z_top_sk]
        ]);
}

module hinge_base_body(g_r = hng_default_gap_r, id_label = "H2 R2") {
    g_ax = hng_axial_gap(g_r);
    z_lo = hng_cheek_t;              // 5.0
    z_hi = hng_w - hng_cheek_t;      // 17.0

    union() {
        difference() {
            union() {
                // 1. Lower Clevis Cheek (flat on Z = 0..5.0) + Lower Integral Trunnion pointing UP!
                cylinder(r = hng_kn_r, h = z_lo);
                trunnion_cone_solid(z_lo);

                // 2. Upper Clevis Cheek (Z = 17.0..22.0, anchored across 208 deg C-cradle -> clean short bridge!)
                translate([0, 0, z_hi])
                    cylinder(r = hng_kn_r, h = hng_cheek_t);

                // 3. Continuous 208 deg Self-Supporting C-Cradle Spine (Z = 0..22.0, r = 8.4..11.2 mm)
                linear_extrude(height = hng_w, convexity = 6)
                    r2_annular_sector_2d(hng_cradle_r0, hng_cradle_r1, hng_arc_a0, hng_arc_a1);

                // Tie webs connecting C-cradle into Lower & Upper Cheeks (inset 0.08 mm in Z from cheek outer faces -> zero coplanar overlap!)
                translate([0, 0, 0.08])
                    linear_extrude(height = z_lo - 0.16, convexity = 6)
                        r2_annular_sector_2d(hng_kn_r - 0.80, hng_cradle_r0 + 0.60, hng_arc_a0 + 1.5, hng_arc_a1 - 1.5);
                translate([0, 0, z_hi + 0.08])
                    linear_extrude(height = hng_cheek_t - 0.16, convexity = 6)
                        r2_annular_sector_2d(hng_kn_r - 0.80, hng_cradle_r0 + 0.60, hng_arc_a0 + 1.5, hng_arc_a1 - 1.5);

                // 4. Broad 110 deg Open Hard-Stop Shoulder (22 mm full height, stops Lid Foot cleanly at theta = 110 deg!)
                //    Sits strictly outside u >= 12.2 & v >= +3.12 at theta = 110 deg -> connects cleanly into 134 deg C-cradle
                //    with ~1.4 mm air gap at 104 deg print pose and zero overlap at 110 deg!
                rotate([0, 0, open_angle_deg])
                    hull() {
                        translate([12.4, hng_lid_t / 2.0 + 0.15, 0.0])
                            r2_rbox(0.0, 5.4, 0.0, 3.8, 0.08, hng_w - 0.08, 0.8);
                        rotate([0, 0, hng_arc_a0 - open_angle_deg + 4.0])
                            translate([9.8, 0.0, 0.08])
                                cylinder(r = 1.4, h = hng_w - 0.16);
                    }

                // 5. Broad Base Attachment Flange (Z = 0..22.0 flat on bed; connects cleanly into C-cradle at y_h = -10.4!)
                r2_rbox(hng_base_x0, hng_base_x1, hng_base_y0, hng_base_y1, 0.0, hng_w, 1.4);
                // Clean bridge gusset tying Base Flange (y_h = -10.4) into C-cradle (r = 11.2 -> y_h = -11.2)
                r2_rbox(-7.5, 7.5, -11.6, -8.8, 0.08, hng_w - 0.08, 0.8);
            }

            // Subtract Upper Trunnion Socket inside Upper Cheek (matches Body B's upper trunnion!)
            trunnion_socket_cut(z_hi - g_ax, z_hi, g_r, g_ax);

            // Clearance bore for 1x M3 x 8 mm screw through Base Flange along Y_h at (x_h = +13.8, z_h = 11.0)
            // Placed cleanly in front of C-cradle (x_h <= +9.7) so a Ø7.0 x 80 mm vertical driver clears with 0.000 mm3 overlap!
            translate([13.8, hng_base_y0 - 0.5, hng_w / 2.0])
                rotate([-90, 0, 0])
                    cylinder(d = 3.40, h = (hng_base_y1 - hng_base_y0) + 1.0);
            translate([13.8, hng_base_y1 - 3.6, hng_w / 2.0])
                rotate([-90, 0, 0])
                    cylinder(d = 6.20, h = 4.2);

            // Flush debossed physical ID (-0.40 mm into flat Z_print = 22.0 top face of Base Flange):
            // >=10 mm clear of moving joint & screw bore AND strictly flush (<=22.00 mm) so Base Flange slips cleanly into TB1/HS1 pockets!
            if (id_label != "") {
                mono_deboss_top(id_label, -1.5, (hng_base_y0 + hng_base_y1) / 2.0, hng_w,
                                cap_h = 3.4, std_w = 1.95, sw = 0.72, gap = 0.42, depth = 0.40);
            }
        }
    }
}

module hinge_lid_body(theta = print_angle_deg, g_r = hng_default_gap_r) {
    g_ax = hng_axial_gap(g_r);
    z_lo = hng_cheek_t;              // 5.0
    z_hi = hng_w - hng_cheek_t;      // 17.0
    kn_z0 = z_lo + g_ax;             // 5.50 nominal
    kn_z1 = z_hi - g_ax;             // 16.50 nominal

    rotate([0, 0, theta]) {
        difference() {
            union() {
                // 1. Central Rotating Knuckle (Z = kn_z0..kn_z1) + Upper Integral Trunnion pointing UP!
                translate([0, 0, kn_z0])
                    cylinder(r = hng_kn_r, h = kn_z1 - kn_z0);
                trunnion_cone_solid(kn_z1);

                // 2. Neck connecting Central Knuckle (r = 7.4) outward past C-cradle (r = 11.2) to Lid Foot (u = 12.2)
                r2_rbox(4.0, hng_lid_u0 + 0.80, -hng_lid_t / 2.0 + 0.12, hng_lid_t / 2.0 - 0.12, kn_z0 + 0.08, kn_z1 - 0.08, 0.7);

                // 3. Self-supporting >=45 deg transition ramps from flat Z=0..22 Lid Foot (u=12.2) to knuckle (u=7.2)
                //    Strictly inset in v & z from outer Lid Foot walls -> zero coplanar artifacts!
                hull() {
                    r2_rbox(hng_lid_u0 + 0.10, hng_lid_u0 + 1.30, -hng_lid_t / 2.0 + 0.16, hng_lid_t / 2.0 - 0.16, 0.08, hng_w - 0.08, 0.5);
                    r2_rbox(7.2, 8.6, -hng_lid_t / 2.0 + 0.16, hng_lid_t / 2.0 - 0.16, kn_z0 + 0.14, kn_z1 - 0.14, 0.5);
                }

                // 4. Broad Lid Attachment Foot (u = 12.2..21.8, flat on Z = 0..22.0 -> zero Layer-1 / top-layer fusion!)
                r2_rbox(hng_lid_u0, hng_lid_u1, -hng_lid_t / 2.0, hng_lid_t / 2.0, 0.0, hng_w, 0.9);
            }

            // Subtract Lower Trunnion Socket inside bottom of Central Knuckle (matches Body A's lower trunnion!)
            trunnion_socket_cut(z_lo, kn_z0, g_r, g_ax);

            // Clearance bore for 1x M3 x 8 mm screw through Lid Foot along Y_h (v-axis) at u = 17.2, z_h = 11.0
            translate([17.2, -hng_lid_t / 2.0 - 0.5, hng_w / 2.0])
                rotate([-90, 0, 0])
                    cylinder(d = 3.40, h = hng_lid_t + 1.0);
            translate([17.2, hng_lid_t / 2.0 - 2.4, hng_w / 2.0])
                rotate([-90, 0, 0])
                    cylinder(d = 6.20, h = 3.0);
        }
    }
}

module hinge_pip_assembly(theta = print_angle_deg, g_r = hng_default_gap_r, id_label = "H2 R2") {
    hinge_base_body(g_r, id_label);
    hinge_lid_body(theta, g_r);
}

// ============================================================================
// COORDINATE TRANSFORMS: DECK WORLD <-> HINGE & SCREEN LID LOCAL
// ============================================================================
module hinge_to_deck(hx) {
    // Pure right-handed rigid transform: X_deck = hx - (z_h - 11), Y_deck = 158 - x_h, Z_deck = 55 + y_h
    translate([hx, hng_axis_y, hng_axis_z])
        rotate([0, 0, -90])
            rotate([90, 0, 0])
                translate([0, 0, -hng_w / 2.0])
                    children();
}

module lid_to_deck(theta = hinge_angle_deg) {
    // Maps screen-local (x_s, y_s, z_s) onto rotating lid at angle theta (0 = folded travel, 110 = open laptop)!
    // Hinge axis passes through y_s = +8.00, z_s = lid_z0 - lid_hinge_off = -78.80:
    //   - At theta = 0: front bezel y_s=-2.0 faces DOWN at Z_deck = HINGE_AXIS_Z - 10.0 = 47.00 mm (+7.38 mm above illustrative knob caps; physical cap Z pending)
    //   - Body B Lid Foot (u in [12.2, 21.8], v in [-3, +3]) maps to z_s in [-66.6, -57.0], y_s in [+5.0, +11.0]!
    lid_z0 = lid_z_center - lid_h / 2.0; // -67.0
    translate([0, hng_axis_y, hng_axis_z])
        rotate([-theta, 0, 0])
            rotate([90, 0, 0])
                translate([0, -lid_y_hinge_local, -lid_z0 + lid_hinge_off])
                    children();
}

module screen_local_to_print() {
    translate([0, 0, -lid_y_front])
        rotate([90, 0, 0])
            children();
}

// ============================================================================
// THIN-SHELL REAR-LOADING SCREEN LID (`SL1 R2`) & SLIM M3 STRAPS (`SB1L/SB1R R2`)
// ============================================================================
module lid_shell_local() {
    z0 = lid_z_center - lid_h / 2.0; // -67.0
    z1 = lid_z_center + lid_h / 2.0; // +60.5
    cav_w = ws_glass_w + 2 * ws_glass_clr; // 193.96
    cav_h = ws_glass_h + 2 * ws_glass_clr; // 111.76
    cav_zc = (ws_glass_z0 + ws_glass_z1) / 2.0; // -1.02

    union() {
        difference() {
            union() {
                // 1. Sleek rounded thin-shell outer perimeter frame (206 x 127.5 x 22.5 mm, R12 corners)
                hull() {
                    translate([0, lid_y_front, 0])
                        rotate([-90, 0, 0])
                            linear_extrude(height = 0.10)
                                r2_rrect2d(0.0, -lid_z_center, lid_w - 1.6, lid_h - 1.6, lid_r - 0.8);
                    translate([0, lid_y_front + 0.90, 0])
                        rotate([-90, 0, 0])
                            linear_extrude(height = lid_d - 1.90)
                                r2_rrect2d(0.0, -lid_z_center, lid_w, lid_h, lid_r);
                    translate([0, lid_y_back - 0.10, 0])
                        rotate([-90, 0, 0])
                            linear_extrude(height = 0.10)
                                r2_rrect2d(0.0, -lid_z_center, lid_w - 2.0, lid_h - 2.0, lid_r - 1.0);
                }

                // 2. Top-Left & Top-Right Perimeter Closed-Stop / Finger-Lift Ears (X = +/-100..+/-121, Z = +46.5..+58.5)
                //    At theta = 0 deg folded, front face (y_s = -2.0 -> Z_deck = 45.0) lands squarely on TB1 R2 outer side-wall stop pads!
                //    Flat on Z_print = 0 (y_s = -2.0..+3.2) -> 100% Supports OFF!
                for (sx = [-1, 1]) {
                    r2_rbox(
                        sx > 0 ? (lid_w / 2.0 - 3.0) : -ear_x_outer,
                        sx > 0 ? ear_x_outer : -(lid_w / 2.0 - 3.0),
                        lid_y_front, lid_y_front + 5.2,
                        z1 - ear_h - 2.0, z1 - 2.0,
                        2.5
                    );
                }
            }

            // 1. Broad Front Retaining Lip Window (3.0 mm perimeter lip over black glass border; 100% clear of 154.88x86.72 active area!)
            translate([0, lid_y_front - 0.5, 0])
                rotate([-90, 0, 0])
                    linear_extrude(height = 3.0)
                        r2_rrect2d(0.0, -cav_zc,
                                   ws_glass_w - 2 * lid_lip_overlap, ws_glass_h - 2 * lid_lip_overlap,
                                   max(2.0, ws_glass_r - lid_lip_overlap));

            // 2. Full-Size Open Rear-Loading Cavity (193.96 x 111.76 mm, R8.39, ALL THE WAY to open rear y_s = +22.5!)
            translate([0, ws_glass_y_front - 0.04, 0])
                rotate([-90, 0, 0])
                    linear_extrude(height = lid_y_back - ws_glass_y_front + 2.5)
                        r2_rrect2d(0.0, -cav_zc, cav_w, cav_h, ws_glass_r + ws_glass_clr);

            // 3. Roomy Thin-Shell Service Portals (USB-C, H1/H2/J6..J8, RESET/BOOT/SW1, SD1 microSD)
            r2_rbox(-lid_w / 2.0 - 2.0, -95.0, 4.2, lid_y_back + 2.0, -22.0, 23.0, 2.0); // Left dual USB-C
            r2_rbox(95.0, lid_w / 2.0 + 2.0, 6.0, lid_y_back + 2.0, -22.0, 23.0, 2.0);   // Right H1/H2/J6..J8
            r2_rbox(-24.0, 32.0, 5.0, lid_y_back + 2.0, 53.0, z1 + 2.0, 2.5);            // Top K1/K2/SW1
            r2_rbox(-68.0, 68.0, 5.5, lid_y_back + 2.0, z0 - 2.0, -54.5, 3.0);           // Bottom SD1 & harness

            // 4. 4x Indexed Rear M3 Strap Pockets & Blind Ø2.75 mm Pilots (outside glass cavity!)
            for (pt = ws_m3_pts) {
                sx = (pt[0] < 0) ? -1 : 1;
                r2_rbox(
                    sx > 0 ? 96.4 : -101.6,
                    sx > 0 ? 101.6 : -96.4,
                    7.70, lid_y_back + 2.0,
                    pt[1] - 7.10, pt[1] + 7.10,
                    0.5
                );
                translate([sx * strap_outer_x, 0.20, pt[1]])
                    rotate([-90, 0, 0])
                        cylinder(d = 2.75, h = 7.90);
            }

            // 5. 2x Broad Rear-Open Hinge Pockets in Lower Chin (X = +/-88 +/- 11.20, Z = -67.5..-56.85, Y >= +4.90!)
            //    Leaves 6.90 mm solid front chin wall (y_s = -2.0..+4.90) for full 5.0 mm M3 x 8 mm thread engagement!
            //    Open straight rearward (+Y_s = +Z_print UP -> 100% Supports OFF!)
            for (hx = hng_x_centers) {
                r2_rbox(hx - hng_w / 2.0 - 0.20, hx + hng_w / 2.0 + 0.20,
                        4.90, lid_y_back + 2.0,
                        z0 - 0.5, -56.85,
                        0.5);
                // Blind Ø2.75 mm M3 pilot at exact Lid Foot hole (u = 17.2 -> z_s = -78.8 + 17.2 = -61.60 mm!)
                translate([hx, -0.30, -61.60])
                    rotate([-90, 0, 0])
                        cylinder(d = 2.75, h = 5.60);
            }
        }

        // Physical embossed ID `SL1 R2` on upper-left rear rim (y_s = +20.5 -> Z_print = 22.5 mm!)
        translate([-60.0, lid_y_back, 57.3])
            rotate([-90, 0, 0])
                mono_emboss_top("SL1 R2", 0.0, 0.0, 0.0, cap_h = 3.6, std_w = 2.15, sw = 0.86, gap = 0.45, relief = 0.60);
    }
}

module retainer_strap_print(side = "left") {
    // Slim 3.4 mm thick flat-printed rear M3 clamp strap (`SB1L R2` left / `SB1R R2` right)
    // Clamps Waveshare metal bracket M3 standoffs (M3x8) to SL1 R2 perimeter walls (M3x10/12) -> designed standoff load path!
    is_left = (side == "left");
    x_lo = is_left ? -101.1 : 60.2;
    x_hi = is_left ? -57.2  : 101.1;
    xc   = (x_lo + x_hi) / 2.0;
    h_outer = is_left ? -strap_outer_x : strap_outer_x;
    h_inner = is_left ? -61.61 : 64.59;
    id_txt  = is_left ? "SB1L R2" : "SB1R R2";

    union() {
        difference() {
            r2_rbox(x_lo - xc, x_hi - xc, -6.80, 6.80, 0.0, strap_t, 2.0);
            // Outer M3x10 clearance bore
            translate([h_outer - xc, 0.0, -0.2]) cylinder(d = 3.40, h = strap_t + 0.5);
            // Inner M3x8 clearance bore (3.4 mm seat -> 4.6 mm designed standoff engagement; stop if bottoms!)
            translate([h_inner - xc, 0.0, -0.2]) cylinder(d = 3.40, h = strap_t + 0.5);
        }
        mono_emboss_top(id_txt, 0.0, 0.0, strap_t, cap_h = 3.4, std_w = 2.0, sw = 0.84, gap = 0.42, relief = 0.60);
    }
}

module asm_straps_local(pull_mm = strap_pull_mm) {
    for (pt = ws_m3_pts) {
        is_left = (pt[0] < 0);
        x_lo = is_left ? -101.1 : 60.2;
        x_hi = is_left ? -57.2  : 101.1;
        xc   = (x_lo + x_hi) / 2.0;
        translate([xc, 7.75 + pull_mm, pt[1]])
            rotate([-90, 0, 0])
                retainer_strap_print(is_left ? "left" : "right");
    }
}

// ============================================================================
// THIN-SHELL FOLDING CONTROL BASE (`TB1 R2`) — MINIMUM PLASTIC + LOCAL RIBS!
// 246 W x 168 D x 45 H mm (1.6 mm thin floor/walls + 2.0 mm ModMount pads + 2 slim rear hinge towers
// + 2 compact side closed-stop pads at X = +/-119, Y = 18..32 -> >65% lighter than R1's 345 g solid base!)
// ============================================================================
function near_any_keeper_rail(gx, gy, idx = 0) =
    (idx >= len(locked_stations)) ? false :
    let(dx = abs(gx - locked_stations[idx][0]), dy = gy - locked_stations[idx][1])
    ((dx >= 9.0 && dx <= 17.5 && dy >= -11.0 && dy <= 8.0) || near_any_keeper_rail(gx, gy, idx + 1));

function is_station_boss(gx, gy, idx = 0) =
    (idx >= len(locked_stations)) ? false :
    ((abs(gx - locked_stations[idx][0]) <= 8.5 && abs(gy - locked_stations[idx][1]) <= 8.5)
     || is_station_boss(gx, gy, idx + 1));

module base_shell_solid() {
    // 1. Thin-shell perimeter tub (246 x 168 x 12 mm front/sides, 1.6 mm wall, 2.0 mm floor under bay)
    // 2. Two localized hollow-ribbed rear hinge towers (X = +/-88 +/- 13.4, Y = 140..168, Z = 0..46.4)
    //    with open-top broad pockets (X = +/-88 +/- 11.2, Y = 141.8..168.5, Z = 37.9..48.0) for Body A Base Flange!
    // 3. Two localized thin-walled side closed-stop landing towers (X = +/-116..+/-123, Y = 18..32, Z = 0..45.0)
    //    designed perimeter stop path catching SL1 R2's top corner ears at Z_deck = BASE_STOP_TOP_Z (47.0 mm; physical load/fit pending)
    union() {
        difference() {
            union() {
                // Main thin-shell base tray body (246 x 168 x 12 mm, rounded R12)
                r2_rbox(-base_w / 2.0, base_w / 2.0, 0.0, base_d, 0.0, base_front_h, base_r);

                // Two localized rear corner hinge towers (top at Z=46.6 -> +0.40 mm below Z=47.0 folded lid bezel!)
                for (hx = hng_x_centers) {
                    r2_rbox(hx - hng_w / 2.0 - 2.6, hx + hng_w / 2.0 + 2.6,
                            138.0, base_d - 0.20, 0.0, 46.6, 2.4);
                }

                // Two compact outer side-wall closed-stop landing towers at X = +/-115.4..+/-122.8, Y = 18..32, Z = 0..45.0
                // Inset 0.20 mm from +/-123.0 outer wall -> crisp reveal & zero coplanar union triangles!
                for (sx = [-1, 1]) {
                    r2_rbox(
                        sx > 0 ? (base_w / 2.0 - 7.6) : (-base_w / 2.0 + 0.20),
                        sx > 0 ? (base_w / 2.0 - 0.20) : (-base_w / 2.0 + 7.6),
                        stop_y0, stop_y1,
                        0.0, stop_top_z,
                        1.8
                    );
                }

                // Slim 2.0 mm local longitudinal stiffness rib along bay/bus boundary (Y = 118..120.4)
                r2_rbox(-base_w / 2.0 + 3.0, base_w / 2.0 - 3.0, 118.0, 120.4, bay_floor_z - 0.2, 7.0, 0.6);
            }

            // 1. Unified interior hollow cutout (single Z = bay_floor_z floor -> zero coplanar cut seams!)
            translate([0, 0, bay_floor_z])
                linear_extrude(height = 55.0, convexity = 8)
                    union() {
                        r2_rrect2d(0.0, (2.4 + 137.6) / 2.0, base_w - 4.8, 137.6 - 2.4, base_r - 2.4);
                        r2_rrect2d(0.0, (120.0 + base_d + 4.0) / 2.0, 148.0, (base_d + 4.0) - 120.0, 4.0);
                        for (sx = [-1, 1]) {
                            r2_rrect2d(sx * 114.0, (138.0 + base_d + 2.0) / 2.0, 24.0, (base_d + 2.0) - 138.0, 2.0);
                        }
                    }

            // 2. Weight-saving underside floor relief pocket strictly under open rear bus bay (thins to 1.6 mm!)
            r2_rbox(-64.0, 64.0, 124.0, 162.0, -0.2, 0.40, 4.0);

            // 3. Open-top broad hinge pockets + hollow lower tower reliefs (Body A flange at Y=140..168, Z=40.0..46.6 -> floor at Z=39.9!)
            for (hx = hng_x_centers) {
                r2_rbox(hx - hng_w / 2.0 - 0.20, hx + hng_w / 2.0 + 0.20,
                        139.80, base_d + 2.0,
                        39.90, 50.0,
                        0.6);
                // Blind Ø2.75 mm M3 pilot at exact Body A hole (x_h = +13.8 -> Y_deck = 158.0 - 13.8 = 144.2 mm!)
                translate([hx, 144.20, 34.0])
                    cylinder(d = 2.75, h = 6.50);
                r2_rbox(hx - 9.0, hx + 9.0, 141.0, base_d + 2.0, bay_floor_z + 0.10, 32.0, 1.5);
            }

            // 4. Hollow interior of closed-stop landing towers (open inward toward bay -> featherweight!)
            for (sx = [-1, 1]) {
                r2_rbox(
                    sx > 0 ? (base_w / 2.0 - 8.5) : (-base_w / 2.0 + 2.2),
                    sx > 0 ? (base_w / 2.0 - 2.2) : (-base_w / 2.0 + 8.5),
                    stop_y0 + 2.2, stop_y1 - 2.2,
                    bay_floor_z + 0.15, stop_top_z - 2.4,
                    0.8
                );
            }

            // 5. Cable pass-through notch in center of Y=118..120.4 stiffness rib
            r2_rbox(-66.0, 66.0, 117.5, 121.0, bay_floor_z + 0.12, 8.0, 1.0);
        }

        // 6. SIX (6) DESIGNED CANONICAL OPENTOY MODMOUNT v0.1 LOCKING BAY STATIONS (physical retention pending)
        //    Direct call to canonical modmount_v02.scad -> 0.000 mm3 Boolean equivalence!
        translate([0, 0, bay_floor_z]) {
            for (st = locked_stations) {
                translate([st[0], st[1], 0])
                    modmount_bay_features(3, 3, true);
            }
            for (gx = [-104 : 8 : 104]) {
                for (gy = [18 : 8 : 106]) {
                    if (!is_station_boss(gx, gy) && !near_any_keeper_rail(gx, gy)) {
                        translate([gx, gy, -eps])
                            north_key_frustum(c = 0.0, h = mm_boss_h + eps, z_drop = 0.0);
                    }
                }
            }
            // Physical ID `TB1 R2` cleanly on open rear bay floor (Y = 134, X = 0)
            mono_emboss_top("TB1 R2", 0.0, 134.0, 0.0, cap_h = 4.4, std_w = 2.6, sw = 0.88, gap = 0.55, relief = 0.60);
        }
    }
}

// ============================================================================
// REUSED SUPPORTLESS MANIFOLD MODMOUNT CARRIERS (`KNC R1` & `PAD R1` — 100% compatible!)
// ============================================================================
module carrier_knob_solid() {
    cw = abx_pcb_wid + 4.4;
    cd = abx_pcb_len + 4.0;
    union() {
        difference() {
            union() {
                carrier_base_solid(mm_c_tol, 23.60, 23.60, 5.80);
                r2_rbox(-11.60, 11.60, -cd / 2 + 0.24, -11.40, 0.0, 4.80, 1.8);
                for (sx = [-1, 1]) {
                    r2_rbox(sx > 0 ? 11.50 : (-cw / 2 + 0.24),
                            sx > 0 ? (cw / 2 - 0.24) : -11.50,
                            12.10, cd / 2 - 0.24, 0.0, 5.60, 1.3);
                }
                hull() {
                    r2_rbox(-11.76, 11.76, -cd / 2 + 0.04, 11.60, 4.62, 4.70, 1.9);
                    r2_rbox(-cw / 2 + 0.16, cw / 2 - 0.16, -cd / 2 + 0.16, 11.60, 7.55, 7.65, 1.8);
                }
                r2_rbox(-cw / 2 + 0.08, cw / 2 - 0.08, 11.20, cd / 2 - 0.08, 5.40, 7.65, 1.9);
                r2_rbox(-cw / 2, cw / 2, -cd / 2, cd / 2, 7.50, knc_deck_z, 2.0);
                for (sx = [-1, 1]) {
                    translate([sx * (abx_pcb_wid / 2 + 1.10), 0, knc_deck_z - 0.10])
                        r2_rbox(-0.90, 0.90, -abx_pcb_len / 2 + 2.5, abx_pcb_len / 2 - 2.5,
                                0, abx_standoff_h + abx_pcb_t + 0.50, 0.6);
                }
                for (sx = [-1, 1], sy = [-1, 1]) {
                    translate([sx * abx_hole_span_wid / 2, sy * abx_hole_span_len / 2, knc_deck_z - 0.10])
                        cylinder(d = 6.2, h = abx_standoff_h + 0.10);
                }
            }
            carrier_foot_cuts(mm_c_tol);
            for (gx = [-16 : 8 : 16], gy = [-24 : 8 : 24]) {
                if (abs(gx) > 8 || abs(gy) > 8)
                    translate([gx, gy, -0.10])
                        north_key_frustum(c = 0.75, h = mm_boss_h + 0.65, z_drop = 0.10);
            }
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
    cw = gp_pcb_w + 4.4;
    cd = gp_pcb_d + 4.4;
    union() {
        difference() {
            union() {
                carrier_base_solid(mm_c_tol, 23.60, 23.60, 5.80);
                for (sx = [-1, 1]) {
                    r2_rbox(sx > 0 ? 21.00 : (-cw / 2 + 0.20),
                            sx > 0 ? (cw / 2 - 0.20) : -21.00,
                            -cd / 2 + 0.20, cd / 2 - 0.20,
                            0.0, 5.10, 1.8);
                }
                r2_rbox(-cw / 2, cw / 2, -cd / 2, cd / 2, 4.95, pad_deck_z, 2.0);
                for (sx = [-1, 1]) {
                    translate([sx * (gp_pcb_w / 2 + 1.10), 0, pad_deck_z - 0.10])
                        r2_rbox(-0.90, 0.90, -gp_pcb_d / 2 + 2.2, gp_pcb_d / 2 - 2.2,
                                0, gp_standoff_h + gp_pcb_t + 0.50, 0.6);
                }
                for (sx = [-1, 1], sy = [-1, 1]) {
                    translate([sx * gp_hole_dx / 2, sy * gp_hole_dy / 2, pad_deck_z - 0.10])
                        cylinder(d = 5.4, h = gp_standoff_h + 0.10);
                }
            }
            carrier_foot_cuts(mm_c_tol);
            for (gx = [-32 : 8 : 32], gy = [-16 : 8 : 16]) {
                if (abs(gx) >= 16)
                    translate([gx, gy, -0.10])
                        north_key_frustum(c = 0.75, h = mm_boss_h + 0.65, z_drop = 0.10);
            }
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
// STAGE 1 BOUNDED FIT COUPONS (`LC1 R2` Broad Retaining Lip + `HS1 R2` Hinge Socket)
// ============================================================================
module coupon_lip_corner_print() {
    // LC1 R2 — Top-left corner crop of actual SL1 R2 lid shell in print pose (Z_print = 0..16.5 mm, Supports OFF!):
    //   Tests: 3.0 mm broad front retaining lip, R7.89 cover glass corner, top-left perimeter stop ear,
    //          left dual USB-C portal edge, AND upper-left SB1L R2 indexed M3 strap ledge & pilot!
    union() {
        intersection() {
            screen_local_to_print() lid_shell_local();
            // Crop X in [-122, -56], Y_print (= -z_s) in [-62, +6] (captures top ear + corner + upper USB-C!), Z in [0, 16.5]
            translate([-123.0, -62.0, 0.0])
                cube([67.0, 68.0, 16.5]);
        }
        // Clean embossed ID `LC1 R2` on upper rear flat face (Z_print = 16.5, away from glass lip & strap ledge!)
        mono_emboss_top("LC1 R2", -80.0, -57.3, 16.5, cap_h = 3.4, std_w = 2.0, sw = 0.84, gap = 0.42, relief = 0.60);
    }
}

module coupon_hinge_socket_print() {
    // HS1 R2 — Representative Base Hinge Tower Pocket & M3x8 Retention Coupon (27.6 x 36.8 x 12.6 mm, Supports OFF!)
    //   Tests sliding Body A Base Flange (28.0 x 22.0 x 6.6 mm) of H1/H2/H3 R2 into the exact TB1 R2 pocket + M3x8 screw!
    union() {
        difference() {
            r2_rbox(-13.8, 13.8, -16.0, 14.0, 0.0, 12.6, 2.0);
            // Exact same pocket clearance as TB1 R2 (+0.20 mm/side in X, open to +Y rear, floor at Z = 6.0 mm!)
            r2_rbox(-hng_w / 2.0 - 0.20, hng_w / 2.0 + 0.20, -14.20, 16.0, 6.0, 16.0, 0.6);
            // Exact blind Ø2.75 mm M3 pilot matching Body A screw hole (x_h = 13.8 -> Y = -14.20 + 4.40 = -9.80 mm!)
            translate([0.0, -9.80, 0.6])
                cylinder(d = 2.75, h = 6.0);
        }
        r2_rbox(-13.8, 13.8, -22.8, -14.5, 0.0, 6.0, 1.8);
        mono_emboss_top("HS1 R2", 0.0, -19.0, 6.0, cap_h = 3.4, std_w = 2.0, sw = 0.84, gap = 0.42, relief = 0.60);
    }
}

// ============================================================================
// MANUFACTURER-SOURCED DIMENSION-BASED HARDWARE REFERENCES (NON-PRINTED)
// ============================================================================
module ref_waveshare_glass_local() {
    translate([0, ws_glass_y_front, 0])
        rotate([-90, 0, 0])
            linear_extrude(height = ws_glass_y_back - ws_glass_y_front)
                r2_rrect2d(0.0, -(ws_glass_z0 + ws_glass_z1) / 2, ws_glass_w, ws_glass_h, ws_glass_r);
}

module ref_waveshare_rear_local() {
    union() {
        r2_rbox(-82.70, 82.70, 0.20, 7.70, -48.80, 48.80, 1.0);
        for (pt = ws_m3_pts)
            translate([pt[0], 0.20, pt[1]])
                rotate([-90, 0, 0])
                    cylinder(d = 6.0, h = 7.50);
        r2_rbox(-53.01, 53.01, 7.70, 9.30, -36.51, 36.51, 0.8);
        r2_rbox(-55.20, -44.20, 8.90, 12.10, -9.10, -0.05, 0.4);
        r2_rbox(-55.20, -44.20, 8.90, 12.10,  6.00, 15.05, 0.4);
        r2_rbox(-10.00,  18.00, 9.30, 14.50, 29.00, 36.80, 0.4);
        r2_rbox(-43.60, -28.90, 9.30, 11.40, -37.20, -24.00, 0.3);
        r2_rbox(44.50,   51.50, 9.30, 17.60, -4.00,   7.00, 0.4);
        r2_rbox(32.00,   52.00, 9.30, 15.60, 10.00,  34.00, 0.4);
        r2_rbox(18.00,   42.00, 9.30, 15.00, -34.00, -14.00, 0.4);
    }
}

module ref_abx00107_pcb_local() {
    union() {
        difference() {
            r2_rbox(-abx_pcb_wid / 2, abx_pcb_wid / 2, -abx_pcb_len / 2, abx_pcb_len / 2, 0.0, abx_pcb_t, 2.0);
            for (sx = [-1, 1], sy = [-1, 1])
                translate([sx * abx_hole_span_wid / 2, sy * abx_hole_span_len / 2, -0.2])
                    cylinder(d = 3.20, h = abx_pcb_t + 0.4);
        }
        for (sy = [-1, 1])
            translate([0, sy * (abx_pcb_len / 2 - 2.2), abx_pcb_t])
                r2_rbox(-3.0, 3.0, -2.2, 2.2, 0.0, 3.0, 0.3);
        r2_rbox(-6.2, 6.2, -6.2, 6.2, abx_pcb_t, abx_pcb_t + abx_illus_body_h, 0.8);
    }
}

module ref_abx00107_shaft_local() {
    translate([0, 0, abx_pcb_t])
        difference() {
            cylinder(d = abx_shaft_d, h = abx_illus_shaft_h);
            translate([-abx_shaft_d, abx_shaft_flat - abx_shaft_d / 2, abx_illus_shaft_h - abx_shaft_tip_l])
                cube([2 * abx_shaft_d, abx_shaft_d, abx_shaft_tip_l + 0.5]);
        }
}

module ref_abx00107_cap_local() {
    translate([0, 0, abx_pcb_t + abx_illus_shaft_h - abx_illus_cap_h + 6.0])
        cylinder(d = abx_illus_cap_d, h = abx_illus_cap_h);
}

module ref_com15168_pcb_local() {
    union() {
        difference() {
            r2_rbox(-com_pcb_w / 2, com_pcb_w / 2, -com_pcb_d / 2, com_pcb_d / 2, 0.0, com_pcb_t, 1.5);
            for (hx = [2.54, 22.86], hy = [2.54, 27.94, 48.26])
                translate([hx - com_pcb_w / 2, hy - com_pcb_d / 2, -0.2])
                    cylinder(d = 3.302, h = com_pcb_t + 0.4);
        }
        translate([com_joy_local[0] - com_pcb_w / 2, com_joy_local[1] - com_pcb_d / 2, com_pcb_t])
            r2_rbox(-10.5, 10.5, -11.0, 13.0, 0.0, 12.5, 1.0);
    }
}

module ref_com15168_env_local() {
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
                r2_rbox(-7.0, 7.0, -5.5, 5.5, 0.0, 8.0, 1.0);
    }
}

// Service corridors: USB-C (-X), H1 (+Y), SD1 (-Z), JST-SH Qwiic plugs, rear bus bay & open inter-hinge cable bridge!
module ref_usbc_plug_pair_local(pull_x = 0.0) {
    for (zc = [-4.57, 10.53])
        r2_rbox(-55.2 - 41.0 - pull_x, -55.2 - pull_x, 10.47 - 3.4, 10.47 + 3.4, zc - 6.2, zc + 6.2, 1.5);
}

module ref_hy20_h1_plug_local(pull_y = 0.0) {
    r2_rbox(44.8, 51.3, 17.7 + pull_y, 37.7 + pull_y, -3.7, 6.8, 1.0);
}

module ref_microsd_card_and_finger_local(pull_z = 0.0) {
    union() {
        r2_rbox(-42.0, -30.5, 9.2, 10.6, -41.7 - pull_z, -26.7 - pull_z, 0.2);
        r2_rbox(-44.3, -28.3, 6.5, 15.5, -61.7 - pull_z, -41.7 - pull_z, 2.0);
    }
}

// Explicit conservative screwdriver envelopes (Ø7.0 mm shaft x 80 mm length) for all 4 hinge M3x8 screws!
module ref_hinge_base_drivers_deck() {
    // 2x vertical drivers along +Z_deck onto Body A Base Flange M3x8 screws at (X = +/-88, Y = 144.2, Z >= 47.0)
    // Accessed during Stage 1 (before SL1 R2 is attached) with H2 R2 Lid Leaves pivoted to 110 deg!
    for (hx = hng_x_centers)
        translate([hx, 144.20, 47.0])
            cylinder(d = 7.0, h = 80.0);
}

module ref_hinge_lid_drivers_local() {
    // 2x drivers along +Y_scr onto Body B Lid Foot M3x8 screws at (X = +/-88, z_s = -61.60, y_s >= 11.4)
    // Accessed from rear at 110 deg open pose (or top at 0 deg folded pose)!
    for (hx = hng_x_centers)
        translate([hx, 11.40, -61.60])
            rotate([-90, 0, 0])
                cylinder(d = 7.0, h = 80.0);
}

// Conservative parameterized internal cable/slack keepout corridor through the 154 mm open central
// inter-hinge span (X in [-52, +52], >=25 mm clear of both X=+/-88 hinges), routing rearward behind
// the bottom chin through SL1 R2's open bottom-rear cable arch (y_s >= 8.0, z_s in [-66, -50]).
// Geometric keepout ONLY — real wire stiffness, bend radius, and flex fatigue are NOT physically tested.
module ref_internal_cable_keepout_deck(theta = hinge_angle_deg) {
    union() {
        // 1. Stationary bus-bay harness bundle inside TB1 R2 open rear bus bay (Y in [128, 162], Z in [6, 26])
        r2_rbox(-52.0, 52.0, 128.0, 162.0, 6.0, 26.0, 4.0);
        // 2. Vertical rear slack riser inside open central inter-hinge span (Y in [156, 168], Z in [22, 62] -> cleanly behind chin!)
        r2_rbox(-48.0, 48.0, 156.0, 168.0, 22.0, 62.0, 3.0);
        // 3. Swept slack bridge from rear hinge loop (Y=158..168, Z=58..66) into SL1 R2 open bottom-rear arch (y_s=13..19)
        hull() {
            r2_rbox(-48.0, 48.0, 158.0, 168.0, 58.0, 66.0, 2.5);
            lid_to_deck(theta)
                r2_rbox(-48.0, 48.0, 13.0, 19.5, -66.0, -56.0, 2.0);
        }
    }
}

pcb_z_knob    = bay_floor_z + knc_deck_z + abx_standoff_h + 0.02;  // 2.0 + 7.8 + 4.2 + 0.02 = 14.02 mm
pcb_z_gamepad = bay_floor_z + pad_deck_z + gp_standoff_h + 0.02;   // 2.0 + 6.2 + 3.6 + 0.02 = 11.82 mm
pcb_z_com     = bay_floor_z + pad_deck_z + 3.62;                   // 11.82 mm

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

module asm_hinges_base_solid() {
    for (hx = hng_x_centers)
        hinge_to_deck(hx) hinge_base_body(hinge_gap_r_mm, "H2 R2");
}

module asm_hinges_lid_solid(theta = hinge_angle_deg) {
    for (hx = hng_x_centers)
        hinge_to_deck(hx) hinge_lid_body(theta, hinge_gap_r_mm);
}

// ============================================================================
// EXPORT DISPATCH
// ============================================================================
if (part == "coupon_hinge_025") {
    hinge_pip_assembly(print_angle_deg, 0.25, "H1 R2");
} else if (part == "coupon_hinge_035") {
    hinge_pip_assembly(print_angle_deg, 0.35, "H2 R2");
} else if (part == "coupon_hinge_045") {
    hinge_pip_assembly(print_angle_deg, 0.45, "H3 R2");
} else if (part == "coupon_lip_corner") {
    translate([89.5, 28.0, 0.0]) coupon_lip_corner_print();
} else if (part == "coupon_hinge_socket") {
    translate([0.0, 3.4, 0.0]) coupon_hinge_socket_print();
} else if (part == "retainer_strap_left") {
    retainer_strap_print("left");
} else if (part == "retainer_strap_right") {
    retainer_strap_print("right");
} else if (part == "base_shell") {
    translate([0.0, -base_d / 2.0, 0.0]) base_shell_solid();
} else if (part == "lid_shell") {
    translate([0.0, -3.25, 0.0]) screen_local_to_print() lid_shell_local();
} else if (part == "carrier_knob") {
    carrier_knob_solid();
} else if (part == "carrier_gamepad") {
    carrier_gamepad_solid();
} else if (part == "modmount_clip") {
    modmount_clip_solid(w_pad = clip_pinch_mm);
} else if (part == "asm_base_shell") {
    base_shell_solid();
} else if (part == "asm_hinges_base") {
    asm_hinges_base_solid();
} else if (part == "asm_hinges_lid") {
    asm_hinges_lid_solid(hinge_angle_deg);
} else if (part == "asm_lid_shell") {
    lid_to_deck(hinge_angle_deg) lid_shell_local();
} else if (part == "asm_straps") {
    lid_to_deck(hinge_angle_deg) asm_straps_local(strap_pull_mm);
} else if (part == "asm_screen_glass") {
    lid_to_deck(hinge_angle_deg) translate([0, display_pull_mm, 0]) ref_waveshare_glass_local();
} else if (part == "asm_screen_rear") {
    lid_to_deck(hinge_angle_deg) translate([0, display_pull_mm, 0]) ref_waveshare_rear_local();
} else if (part == "asm_carriers") {
    asm_carriers_solid();
} else if (part == "asm_clips") {
    asm_clips_solid(0.0);
} else if (part == "asm_clips_pinched") {
    asm_clips_solid(1.40);
} else if (part == "asm_knobs_pcb") {
    for (c = knob_centers) translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_pcb_local();
} else if (part == "asm_knobs_shafts") {
    for (c = knob_centers) translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_shaft_local();
} else if (part == "asm_knobs_caps") {
    for (c = knob_centers) translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_cap_local();
} else if (part == "asm_future_com_pcb") {
    translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) ref_com15168_pcb_local();
} else if (part == "asm_future_com_env") {
    translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) ref_com15168_env_local();
} else {
    assert(false, str("Unknown part: ", part));
}
