// =============================================================================
// Retro Command Deck — Simple Stand-Style R3 (Parametric Editable CAD)
// =============================================================================
// Replaces hinge R2 per owner direction (2026-12-11):
//   - SH1 R3: ONE-PIECE standalone thin-shell top-loading 7-inch screen holder
//             (prints upright on its flat 204 x 24.4 mm bottom foot, Supports OFF,
//             zero loose straps, 4 integral rear M3 standoff bosses using only
//             4x M3 x 8 mm screws into the Waveshare factory metal bracket).
//   - BS1 R3: Thin-shell rounded open control base (6 designed ModMount v0.1
//             stations: 3x ABX00107 knobs + Adafruit #5743 + future COM-15168
//             reservation + 128 mm wide open rear bus/cable bay) with 3 broad
//             stepped laptop-like viewing seats (108 / 116 / 124 deg).
//   - NO hinges, NO pins, NO axles, NO trunnions, NO latches, NO coupons.
//   - R1 & R2 revisions remain completely preserved.
// =============================================================================

include <parameters_gen.scad>
use <../../../../modular-accessory-mounts/revisions/v0.2/cad/modmount_v02.scad>

$fn = 56;  // Exact match to canonical modmount_v02.scad ($fn = 56)

// Command-line export selectors
part                 = "assembly_open";
rest_angle_idx       = 1;     // 0=108 deg, 1=116 deg (nominal laptop), 2=124 deg
over_tilt_deg        = 0.0;   // +1.5 deg tests backrest stop engagement
screen_slide_z_mm    = 0.0;   // +Z_scr top-loading insertion/removal travel
plug_pull_mm         = 0.0;   // plug / SD1 extraction travel
sh_lift_z_mm         = 0.0;   // lifting SH1 R3 straight out of BS1 R3
carrier_lift_mm      = 0.0;
clip_pinched         = false;

// =============================================================================
// CLEAN NON-COPLANAR PRIMITIVES & LABELS
// =============================================================================
module r3_rbox(x0, x1, y0, y1, z0, z1, r = 2.0) {
    dx = x1 - x0;
    dy = y1 - y0;
    dz = z1 - z0;
    rr = max(0.05, min(r, dx / 2 - 0.05, dy / 2 - 0.05));
    translate([(x0 + x1) / 2.0, (y0 + y1) / 2.0, z0])
        linear_extrude(height = dz, convexity = 6)
            offset(r = rr)
                square([dx - 2 * rr, dy - 2 * rr], center = true);
}

// 45-degree teardrop cylinder along +Y (self-supporting horizontal hole when Z is up!)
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

module r3_deboss_bottom(txt, x, y, z_bot = 0.0, sz = 5.5, depth = 0.40) {
    translate([x, y, z_bot - 0.05])
        linear_extrude(height = depth + 0.05, convexity = 6)
            mirror([1, 0, 0])
                text(txt, size = sz, font = "Liberation Mono:style=Bold",
                     halign = "center", valign = "center", $fn = 16);
}

module r3_emboss_top(txt, x, y, z_surf, sz = 4.6, h = 0.60) {
    translate([x, y, z_surf - 0.15])
        linear_extrude(height = h + 0.15, convexity = 6)
            text(txt, size = sz, font = "Liberation Mono:style=Bold",
                 halign = "center", valign = "center", $fn = 16);
}

// =============================================================================
// KINEMATIC TRANSFORM: SCREEN-HOLDER LOCAL -> DECK COORDINATES
// =============================================================================
// Screen-local (x_s, y_s, z_s):
//   x_s: -left .. +right
//   y_s: -3.0 (front bezel) .. +21.4 (rear bumper)
//   z_s: -61.5 (flat bottom stand foot) .. +56.0 (open top edge)
// Front-bottom toe corner is at (y_s = sh_y_front = -3.0, z_s = sh_z_bot = -61.5).
// Resting in seat idx (0=108, 1=116, 2=124 deg), alpha = angle - 90 deg:
//   Front-bottom toe sits at (Y_toe, Z_toe) and SH1 R3 tilts back by alpha (+over_tilt_deg)
//   until its flat rear face (y_s = +21.4) rests cleanly against the rounded backrest rim.
module sh_to_deck(idx = rest_angle_idx, extra_tilt = 0.0, lift_z = 0.0) {
    ang = rest_angles_deg[idx];
    alpha = (ang - 90.0) + extra_tilt;
    seat = stand_toe_seats_yz[idx];
    translate([0, seat[0], seat[1] + lift_z])
        rotate([-alpha, 0, 0])
            translate([0, -sh_y_front, -sh_z_bot])
                children();
}

// =============================================================================
// 1. SH1 R3 — ONE-PIECE STANDALONE TOP-LOADING 7-INCH SCREEN HOLDER
// =============================================================================
// Prints UPRIGHT on its flat bottom stand foot (Z_print = z_s - sh_z_bot = 0..117.5 mm):
//   - ZERO loose printed straps, ZERO supports (enable_support=0), ZERO brim!
//   - Top-loading straight-down insertion (-Z_scr) clears all 4 integral rear M3 bosses
//     (every STEP feature at X < -56 or X > +53 has y_s <= 7.70 mm; bosses sit at y_s = 7.90..11.30).
//   - Held by ONLY 4x M3 x 8 mm screws into Waveshare factory metal bracket M3 standoffs.
//   - Dual USB-C (-X), H1/H2 (+Y), top BOOT/RESET/SW1 (+Z), and bottom SD1 (-Z) remain open.
module sh1_local_solid() {
    hx = sh_w / 2.0;                                    // 102.0
    cav_x = ws_glass_w / 2.0 + sh_glass_clr;            // 96.98
    cav_z0 = ws_glass_z0 - sh_glass_clr;                // -56.90
    open_x = ws_glass_w / 2.0 - sh_front_lip;           // 93.48
    open_z0 = ws_glass_z0 + sh_front_lip;               // -53.40
    lip_y1 = sh_y_front + sh_bezel_t;                   // -1.00 (+0.20 mm clear of glass at -0.80)

    // Left / right integral M3 boss X spans (strictly outside PCB [-55.09, +50.93]!)
    lx_in = -56.20;
    rx_in =  58.50;
    // Left rear offset spine behind USB-C plugs (y_s = 17.6..21.4 -> +3.7 mm behind USB-C plugs!)
    sp_x0 = -67.60;
    sp_x1 = -56.20;

    difference() {
        union() {
            // A. Outer U-frame shell (flat bottom foot + Left/Right vertical walls)
            difference() {
                // Full rounded outer prism in XY (vertical edges R4.5 = 0 deg overhang!)
                r3_rbox(-hx, hx, sh_y_front, sh_y_back, sh_z_bot, sh_z_top, sh_outer_r);

                // Carve interior display & rear PCB cavity (open TOP + open REAR!)
                // 1) Front viewing window through front bezel (open top)
                r3_rbox(-open_x, open_x, sh_y_front - 1.0, lip_y1 + 0.4, open_z0, sh_z_top + 2.0, 4.0);

                // 2) Glass & LCD channel (X in [-96.98, +96.98], Y >= -1.00, Z >= -56.90, open top & rear)
                //    Rounded bottom corners R8.39 match glass R7.89 + 0.50 clearance!
                translate([0, lip_y1, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = sh_y_back - lip_y1 + 2.0, convexity = 4)
                            offset(r = 8.39) offset(delta = -8.39)
                                polygon(points = [
                                    [-cav_x, -(sh_z_top + 10.0)],
                                    [ cav_x, -(sh_z_top + 10.0)],
                                    [ cav_x, -cav_z0],
                                    [-cav_x, -cav_z0]
                                ]);
            }

            // B. Right integral vertical rear M3 standoff cheek (X in [+58.5, +100.5], Y in [7.90, 11.30])
            //    Rises straight vertically from bottom foot Z=-61.5 to Z=+42.0 (0 deg overhang!)
            difference() {
                r3_rbox(rx_in, hx - 1.5, sh_m3_y_front, sh_m3_y_back, sh_z_bot + 0.2, 42.0, 1.5);
                // 45-degree peaked diamond weight/access window between lower & upper M3 standoffs
                translate([0, sh_m3_y_front - 1.0, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = sh_m3_thick + 2.0, convexity = 2)
                            polygon(points = [
                                [65.0, -(-19.0)],
                                [95.0, -(-19.0)],
                                [95.0, -( 12.0)],
                                [80.0, -( 23.0)],
                                [65.0, -( 12.0)]
                            ]);
            }
            // Right rear stabilizer web tying M3 cheek to rear bumper rim (Y=11.1..21.4, X=95..100.5)
            r3_rbox(95.0, hx - 1.5, sh_m3_y_back - 0.2, sh_y_back - 0.8, sh_z_bot + 0.2, 42.0, 1.0);

            // C. Left integral lower M3 standoff cheek (X in [-100.5, -56.2], Z in [-61.5, -20.5], Y in [7.90, 11.30])
            //    100% vertical from build plate -> ZERO overhang!
            r3_rbox(-hx + 1.5, lx_in, sh_m3_y_front, sh_m3_y_back, sh_z_bot + 0.2, -20.5, 1.5);

            // D + E. Unified Left Rear Offset Spine + 45-degree Forward Corbel + Upper-Left M3 Standoff Boss
            //    Single clean Y-Z polygon extruded from X=sp_x0 (-67.6) to X=sp_x1 (-56.2), embedded cleanly inside
            //    the bottom foot (Z_s = sh_z_bot + 1.5 -> zero coplanar face/fillet tangent slivers!) and rising to Z_s = 54.8.
            //    Corbel slopes 9.7 mm in Y over 9.7 mm in Z (Z=+18.1 -> +27.8 = exact 45.0 deg! Clears USB-C by +5.1 mm!)
            translate([sp_x0, 0, 0])
                rotate([90, 0, 90])
                    linear_extrude(height = sp_x1 - sp_x0, convexity = 4)
                        polygon(points = [
                            [sh_left_spine_y0, sh_z_bot + 1.5],
                            [sh_left_spine_y1 - 0.25, sh_z_bot + 1.5],
                            [sh_left_spine_y1 - 0.25, 54.8],
                            [sh_left_spine_y0, 54.8],
                            [sh_left_spine_y0, 42.0],
                            [sh_m3_y_front,    42.0],
                            [sh_m3_y_front,    27.8],
                            [sh_left_spine_y0, 18.1]
                        ]);

            // F. 45-degree Upper-Left Rigid Triangular Tie Web (connects Left outer wall X=-97.5 to Spine X=-67.6 at Y=17.8..21.0)
            //    Inset cleanly from both front/rear spine faces to guarantee zero coplanar faces!
            translate([0, sh_left_spine_y0 + 0.2, 0])
                rotate([-90, 0, 0])
                    linear_extrude(height = (sh_left_spine_y1 - sh_left_spine_y0) - 0.65, convexity = 2)
                        polygon(points = [
                            [-hx + 1.5, -(24.5)],
                            [-hx + 1.5, -(54.4)],
                            [sp_x0 + 2.5, -(54.4)],
                            [sp_x0 + 2.5, -(41.8)]
                        ]);
        }

        // --- SUBTRACTIVE SERVICE PORTALS, BORES, CHAMFERS & FLUSH ID ---

        // 1. Clean 45-degree outer bottom-left & bottom-right corner chamfers (curl-free upright first layer!)
        for (sx = [-1, 1]) {
            translate([sx * (hx - sh_bot_chamfer), sh_y_front - 2.0, sh_z_bot - 0.1])
                rotate([-90, 0, 0])
                    linear_extrude(height = sh_depth + 4.0)
                        polygon(points = [
                            [0, 0.2],
                            [sx * (sh_bot_chamfer + 2.0), 0.2],
                            [sx * (sh_bot_chamfer + 2.0), -(sh_bot_chamfer + 2.0)]
                        ]);
        }

        // 2. Left Outer Side-Wall Dual USB-C Portal (Z in [-18.5, +19.5], Y in [4.2, 17.6])
        //    Gable 45-deg roof at top (Z=19.5 -> 26.2) keeps overhang <= 45 deg!
        translate([-hx - 2.0, 0, 0])
            rotate([90, 0, 90])
                linear_extrude(height = 10.0, convexity = 2)
                    polygon(points = [
                        [ 4.2, sh_usbc_z0],
                        [17.6, sh_usbc_z0],
                        [17.6, sh_usbc_z1],
                        [10.9, sh_usbc_z1 + 6.7],
                        [ 4.2, sh_usbc_z1]
                    ]);

        // 3. Bottom-Rear microSD (SD1) Service Notch (X in [-48.0, -24.5], Y >= 5.5, Z in [-62.0, -56.5])
        //    Sits directly on build plate (Z_print = 0..5.0 mm) with open display cavity above -> zero bridge!
        r3_rbox(sh_sd1_x0, sh_sd1_x1, sh_sd1_y0, sh_y_back + 2.0, sh_z_bot - 1.0, cav_z0 + 0.5, 2.0);

        // 4. Four Coaxial Ø3.4 mm M3 Clearance Bores (45-deg teardrop tops for clean upright printing!)
        for (pt = ws_m3_pts) {
            translate([pt[0], 0, pt[1]])
                teardrop_y(sh_m3_bore_d, sh_m3_y_front - 1.0, sh_m3_y_back + 1.5);
        }

        // 5. Two Coaxial Ø8.2 mm Teardrop Screwdriver Access Ports through Left Rear Spine & Corbel
        //    Gives straight-line Ø7.0 x 80 mm driver access to BOTH Left M3 x 8 mm screws!
        for (sz = [-32.87, 32.78]) {
            translate([-61.61, 0, sz])
                teardrop_y(sh_driver_port_d, sh_m3_y_back - 0.1, sh_left_spine_y1 + 2.0);
        }

        // 6. Flush-debossed physical part ID ("SH1 R3") on flat bottom stand foot (Z_print = 0..0.40 mm)
        r3_deboss_bottom("SH1 R3", 28.0, 9.2, sh_z_bot, sz = 6.2, depth = 0.40);
    }
}

module sh1_print_solid() {
    // Print upright on flat bottom stand foot: Z_print = z_s - sh_z_bot in [0, 117.5] mm
    // Centered in XY on bed: X in [-102, +102], Y_print in [-12.2, +12.2]
    translate([0, -(sh_y_front + sh_y_back) / 2.0, -sh_z_bot])
        sh1_local_solid();
}

// =============================================================================
// 2. BS1 R3 — THIN-SHELL OPEN CONTROL BASE WITH 3 STEPPED LAPTOP-LIKE SEATS
// =============================================================================
// Prints FLAT on its desk bottom (Z=0..51.0 mm), Supports OFF, Brim OFF!
//   - Front open 6-station ModMount v0.1 control bay (Y=6..118 mm, 1.6 mm thin walls, 2.0 mm pad floor)
//   - Rear open 128 mm center cable/accessory-bus bay (X=-64..+64, Y=118..194 mm, 1.6 mm thin floor)
//   - Left & Right thin-shell 3-step stand cradles (X=+/-64..+/-106) + smooth R3 rounded rear backrest
//     holding SH1 R3 solidly at 108 deg, 116 deg (nominal), or 124 deg with instant one-hand lift-out.
function r3_near_any_keeper_rail(gx, gy, idx = 0) =
    (idx >= len(designed_stations_xy)) ? false :
    let(dx = abs(gx - designed_stations_xy[idx][0]), dy = gy - designed_stations_xy[idx][1])
    ((dx >= 9.0 && dx <= 17.5 && dy >= -11.0 && dy <= 8.0) || r3_near_any_keeper_rail(gx, gy, idx + 1));

function r3_is_station_boss(gx, gy, idx = 0) =
    (idx >= len(designed_stations_xy)) ? false :
    ((abs(gx - designed_stations_xy[idx][0]) <= 8.5 && abs(gy - designed_stations_xy[idx][1]) <= 8.5)
     || r3_is_station_boss(gx, gy, idx + 1));

module r3_modmount_bay_features() {
    translate([0, 0, bay_floor_z]) {
        for (st = designed_stations_xy) {
            translate([st[0], st[1], 0])
                modmount_bay_features(3, 3, true);
        }
        for (gx = [-104 : 8 : 104]) {
            for (gy = [18 : 8 : 106]) {
                if (!r3_is_station_boss(gx, gy) && !r3_near_any_keeper_rail(gx, gy)) {
                    translate([gx, gy, -0.05])
                        north_key_frustum(c = 0.0, h = mm_boss_h + 0.05, z_drop = 0.0);
                }
            }
        }
    }
}

module bs1_stand_cradle_side(sx = 1) {
    // Broad hollow-relieved Left/Right 3-step stand cradle (X in [64, 106] mirrored by sx)
    // Each step catches SH1 R3's front-bottom corner (Y_toe, Z_toe) with a 3.5 mm tall front stop lip!
    // Vertical walls + stepped horizontal ledges = 100% Supports OFF!
    x0 = (sx > 0) ? cradle_x0 : -cradle_x1;
    x1 = (sx > 0) ? cradle_x1 : -cradle_x0;
    w = x1 - x0;

    // 2D Y-Z profile of the 3-step amphitheater cradle (all vertical/stepped, zero overhang!)
    // Seat 2 (124 deg): toe=(148.93, 26.00), lip front Y=144.6..148.6, Z=29.5
    // Seat 1 (116 deg): toe=(151.47, 17.50), lip front Y=148.8..151.1, Z=21.0
    // Seat 0 (108 deg): toe=(155.85, 10.50), lip front Y=153.2..155.5, Z=14.0
    // Keep cradle hollow underneath by making two 3.2 mm structural side ribs + 2.4 mm top skin?
    // Even cleaner & lighter: two sturdy 3.6 mm wide Y-Z side ribs at inner/outer edges + 2.4 mm step treads!
    rib_t = 4.0;
    for (rx = [x0, x1 - rib_t]) {
        translate([rx, 0, 0])
            rotate([90, 0, 90])
                linear_extrude(height = rib_t, convexity = 4)
                    polygon(points = [
                        // Smooth ramp up from bay rear divider (Y=136, Z=1.4) to Seat 124 front stop lip
                        [136.0, 1.4],
                        [144.2, 29.5],
                        [148.60, 29.5],    // Seat 124 front stop lip
                        [148.60, 25.85],   // Seat 124 toe ledge
                        [149.10, 25.85],
                        [149.60, 20.80],   // Drop cleanly behind Seat 124 to Seat 116 lip
                        [151.15, 20.80],   // Seat 116 front stop lip
                        [151.15, 17.35],   // Seat 116 toe ledge
                        [151.75, 17.35],
                        [152.60, 13.80],   // Drop cleanly to Seat 108 lip
                        [155.50, 13.80],   // Seat 108 front stop lip
                        [155.50, 10.35],   // Seat 108 toe ledge
                        [156.20, 10.35],
                        [157.50,  1.4],    // Open drop behind Seat 108 for SH1 R3 rear heel!
                        [194.2,   1.4],    // Open floor under heel
                        [194.2,  48.0],    // Rear backrest support cheek up to R3 lip!
                        [200.0,  48.0],
                        [200.0,   1.4]
                    ]);
    }
    // Bridge the 3 step treads across the full 42 mm cradle width (only 2.4 mm thick steps, solid bottom on treads!)
    // Actually each tread is solid down to Z=1.4? No, keep it thin-shell (only 4.0 mm wide ribs x 3 = 12 mm total width)!
    // Add one central 4.0 mm rib at midpoint (x0 + w/2 - 2.0) -> 3 parallel 4 mm ribs per side = super stiff & ultra-light!
    translate([(x0 + x1) / 2.0 - rib_t / 2.0, 0, 0])
        rotate([90, 0, 90])
            linear_extrude(height = rib_t, convexity = 4)
                polygon(points = [
                    [136.0, 1.4],
                    [144.2, 29.5],
                    [148.60, 29.5],
                    [148.60, 25.85],
                    [149.10, 25.85],
                    [149.60, 20.80],
                    [151.15, 20.80],
                    [151.15, 17.35],
                    [151.75, 17.35],
                    [152.60, 13.80],
                    [155.50, 13.80],
                    [155.50, 10.35],
                    [156.20, 10.35],
                    [157.50,  1.4],
                    [194.2,   1.4],
                    [194.2,  48.0],
                    [200.0,  48.0],
                    [200.0,   1.4]
                ]);

    // Continuous thin 2.4 mm rear wall tying the 3 ribs together + 45-deg corbel supporting R3 rounded backrest lip (ZERO bridge!)
    translate([x0 + 0.2, 0, 0])
        rotate([90, 0, 90])
            linear_extrude(height = w - 0.4, convexity = 2)
                polygon(points = [
                    [197.6, 1.4],
                    [200.0, 1.4],
                    [200.0, 48.0],
                    [194.2, 48.0],
                    [194.2, 46.8],
                    [197.6, 43.4]
                ]);
    // Smooth R3.0 rounded backrest top lip (100% supported underneath by the 45-deg corbel above!)
    translate([x0, base_backrest_cy, base_backrest_cz])
        rotate([0, 90, 0])
            cylinder(r = base_backrest_r, h = w);
}

module bs1_base_solid() {
    hx = base_w / 2.0;  // 123.0
    difference() {
        union() {
            // 1. Thin-shell perimeter tub (1.6 mm walls, R12 outer corners)
            difference() {
                r3_rbox(-hx, hx, 0.0, base_d, 0.0, base_side_h, base_r);
                // Front rim relief
                r3_rbox(-hx - 1.0, hx + 1.0, -1.0, 24.0, base_front_h, base_side_h + 2.0, 2.0);
                // Open interior cavity (1.6 mm walls, 1.6 mm floor)
                r3_rbox(-hx + base_wall_t, hx - base_wall_t,
                        base_wall_t, base_d - base_wall_t,
                        base_floor_t, base_side_h + 2.0, base_r - base_wall_t);
            }

            // 2. Thin ModMount bay floor pad (2.0 mm thick under bay Y=4..120)
            r3_rbox(-bay_x_half - 2.0, bay_x_half + 2.0, 4.0, bay_y_max + 2.0, 0.0, bay_floor_z, 4.0);

            // 3. Canonical ModMount v0.1 bosses & 6 designed lock stations
            r3_modmount_bay_features();

            // 4. Low smooth cable-divider rib between control bay and rear stand/bus bay (Y=118..120.4, Z=0..5.5)
            r3_rbox(-hx + base_wall_t, hx - base_wall_t, 118.0, 120.4, 1.2, 5.5, 0.8);

            // 5. Left & Right 3-Step Stand Cradles & Rounded Backrest Rails (X=+/-64..+/-106, 128 mm open center!)
            for (sx = [-1, 1]) {
                bs1_stand_cradle_side(sx);
            }

            // 6. Low rear outer tie rail connecting left & right backrest towers at bottom (Y=195.5..200.4, Z=1.2..14.0)
            //    Leaves the entire center rear bus bay (X=-64..+64, Z=14..51) wide open for cables & airflow!
            r3_rbox(-cradle_x0 - 2.0, cradle_x0 + 2.0, 196.0, base_d - base_wall_t + 0.2, 1.2, 14.0, 1.0);

            // 7. Crisp embossed physical part ID ("BS1 R3") inside open central rear bus bay floor (away from mates!)
            r3_emboss_top("BS1 R3", 0.0, 142.0, base_floor_t, sz = 5.5, h = 0.60);
        }

        // Clean rear cable exit notch in center rear wall (X in [-24, +24], Z in [4.0, 16.0])
        r3_rbox(-24.0, 24.0, 194.0, base_d + 2.0, 4.0, 16.0, 2.0);
    }
}

// =============================================================================
// 3. REUSED CANONICAL MODMOUNT v0.1 CARRIERS (`KNC R1`, `PAD R1`, `CLP R2`)
// =============================================================================
knc_deck_z = 7.8;
pad_deck_z = 6.2;

module carrier_knob_solid() {
    cw = abx_pcb_d + 4.4;
    cd = abx_pcb_w + 4.0;
    union() {
        difference() {
            union() {
                carrier_base_solid(mm_c_default, 23.60, 23.60, 5.80);
                r3_rbox(-11.60, 11.60, -cd / 2 + 0.24, -11.40, 0.0, 4.80, 1.8);
                for (sx = [-1, 1]) {
                    r3_rbox(sx > 0 ? 11.50 : (-cw / 2 + 0.24),
                            sx > 0 ? (cw / 2 - 0.24) : -11.50,
                            12.10, cd / 2 - 0.24, 0.0, 5.60, 1.3);
                }
                hull() {
                    r3_rbox(-11.76, 11.76, -cd / 2 + 0.04, 11.60, 4.62, 4.70, 1.9);
                    r3_rbox(-cw / 2 + 0.16, cw / 2 - 0.16, -cd / 2 + 0.16, 11.60, 7.55, 7.65, 1.8);
                }
                r3_rbox(-cw / 2 + 0.08, cw / 2 - 0.08, 11.20, cd / 2 - 0.08, 5.40, 7.65, 1.9);
                r3_rbox(-cw / 2, cw / 2, -cd / 2, cd / 2, 7.50, knc_deck_z, 2.0);
                for (sx = [-1, 1]) {
                    translate([sx * (abx_pcb_d / 2 + 1.10), 0, knc_deck_z - 0.10])
                        r3_rbox(-0.90, 0.90, -abx_pcb_w / 2 + 2.5, abx_pcb_w / 2 - 2.5,
                                0, abx_standoff_h + abx_pcb_t + 0.50, 0.6);
                }
                for (sx = [-8.0, 8.0], sy = [-16.0, 16.0]) {
                    translate([sx, sy, knc_deck_z - 0.10])
                        cylinder(d = 6.2, h = abx_standoff_h + 0.10);
                }
            }
            carrier_foot_cuts(mm_c_default);
            for (gx = [-16 : 8 : 16], gy = [-24 : 8 : 24]) {
                if (abs(gx) > 8 || abs(gy) > 8)
                    translate([gx, gy, -0.10])
                        north_key_frustum(c = 0.75, h = mm_boss_h + 0.65, z_drop = 0.10);
            }
            for (sx = [-8.0, 8.0], sy = [-16.0, 16.0]) {
                translate([sx, sy, knc_deck_z + abx_standoff_h - 5.2])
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
                carrier_base_solid(mm_c_default, 23.60, 23.60, 5.80);
                for (sx = [-1, 1]) {
                    r3_rbox(sx > 0 ? 21.00 : (-cw / 2 + 0.20),
                            sx > 0 ? (cw / 2 - 0.20) : -21.00,
                            -cd / 2 + 0.20, cd / 2 - 0.20,
                            0.0, 5.10, 1.8);
                }
                r3_rbox(-cw / 2, cw / 2, -cd / 2, cd / 2, 4.95, pad_deck_z, 2.0);
                for (sx = [-1, 1]) {
                    translate([sx * (gp_pcb_w / 2 + 1.10), 0, pad_deck_z - 0.10])
                        r3_rbox(-0.90, 0.90, -gp_pcb_d / 2 + 2.2, gp_pcb_d / 2 - 2.2,
                                0, gp_standoff_h + gp_pcb_t + 0.50, 0.6);
                }
                for (sx = [-22.86, 22.86], sy = [-8.89, 8.89]) {
                    translate([sx, sy, pad_deck_z - 0.10])
                        cylinder(d = 5.4, h = gp_standoff_h + 0.10);
                }
            }
            carrier_foot_cuts(mm_c_default);
            for (gx = [-32 : 8 : 32], gy = [-16 : 8 : 16]) {
                if (abs(gx) >= 16)
                    translate([gx, gy, -0.10])
                        north_key_frustum(c = 0.75, h = mm_boss_h + 0.65, z_drop = 0.10);
            }
            for (sx = [-22.86, 22.86], sy = [-8.89, 8.89]) {
                translate([sx, sy, pad_deck_z + gp_standoff_h - 4.8])
                    cylinder(d = gp_pilot_d, h = 5.2);
            }
        }
        north_arrow_emboss(-12.0, 8.2, pad_deck_z, w = 3.6, h = 2.4, relief = 0.60);
        mono_emboss_top("PAD R1", 2.0, 0.0, pad_deck_z, cap_h = 3.8, std_w = 2.3, sw = 0.88, gap = 0.50, relief = 0.60);
    }
}

module clip_canonical_solid(pinched = false) {
    if (pinched) modmount_clip_solid(w_pad = 1.40);
    else         modmount_clip_solid(w_pad = 0.0);
}

// =============================================================================
// 4. REFERENCE HARDWARE & SERVICE ENVELOPES (NON-PRINT)
// =============================================================================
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

module ref_waveshare_active_local() {
    r3_rbox(-ws_view_w / 2, ws_view_w / 2, ws_glass_y0 - 0.08, ws_glass_y0 + 0.05,
            -ws_view_h / 2, ws_view_h / 2, 0.4);
}

module ref_waveshare_rear_local() {
    // Manufacturer-sourced Waveshare 7" VER1.2 envelope behind glass:
    //   - LCD + metal bracket outside PCB: X in [-81.05, +84.35], Z in [-51.80, +46.42], Y in [0.20, 7.70]
    //   - Center PCB + tall connectors (strictly inside X in [-55.09, +50.93]): Y up to 17.60
    union() {
        r3_rbox(-81.05, 84.35, 0.20, 7.70, -51.80, 46.42, 1.5);
        r3_rbox(-55.09, 50.93, 7.60, 10.60, -46.42, 46.27, 1.0);
        // ESP32-S3 WROOM shield
        r3_rbox(-51.6, -35.8, 10.0, 12.4, 21.8, 39.5, 0.5);
        // Dual USB-C receptacles (left PCB edge)
        for (zc = [-4.57, 10.53])
            r3_rbox(-55.05, -47.5, 8.4, 12.55, zc - 4.7, zc + 4.7, 0.4);
        // Right headers H1/H2/J6..J8
        r3_rbox(45.4, 50.45, 7.95, 17.60, -17.8, 12.7, 0.5);
        // Left header
        r3_rbox(-54.5, -49.5, 7.95, 17.60, -22.65, -12.6, 0.5);
        // Top K1/K2/SW1 switches
        r3_rbox(-10.1, 19.3, 6.35, 12.90, 41.1, 46.95, 0.5);
        // 4 factory metal M3 standoffs
        for (pt = ws_m3_pts)
            translate([pt[0], 5.0, pt[1]])
                rotate([-90, 0, 0])
                    cylinder(d = 6.0, h = 2.70);
    }
}

module ref_abx00107_pcb_local() {
    difference() {
        r3_rbox(-abx_pcb_d / 2, abx_pcb_d / 2, -abx_pcb_w / 2, abx_pcb_w / 2, 0.0, abx_pcb_t, 1.5);
        for (sx = [-8.0, 8.0], sy = [-16.0, 16.0])
            translate([sx, sy, -0.2]) cylinder(d = 3.2, h = abx_pcb_t + 0.4);
    }
}

module ref_abx00107_shaft_local() {
    union() {
        r3_rbox(-6.2, 6.2, -6.5, 6.5, abx_pcb_t, abx_pcb_t + abx_body_h, 0.8);
        translate([0, 0, abx_pcb_t + abx_body_h])
            cylinder(d = abx_shaft_d, h = abx_shaft_tot_h - abx_body_h);
    }
}

module ref_abx00107_cap_local() {
    translate([0, 0, abx_pcb_t + abx_shaft_tot_h - abx_cap_h + 6.0])
        cylinder(d = abx_cap_d, h = abx_cap_h);
}

module ref_com15168_pcb_local() {
    union() {
        difference() {
            r3_rbox(-com_pcb_w / 2, com_pcb_w / 2, -com_pcb_d / 2, com_pcb_d / 2, 0.0, com_pcb_t, 1.5);
            for (hx = [2.54, 22.86], hy = [2.54, 27.94, 48.26])
                translate([hx - com_pcb_w / 2, hy - com_pcb_d / 2, -0.2])
                    cylinder(d = 3.302, h = com_pcb_t + 0.4);
        }
        translate([com_joy_local[0] - com_pcb_w / 2, com_joy_local[1] - com_pcb_d / 2, com_pcb_t])
            r3_rbox(-10.5, 10.5, -11.0, 13.0, 0.0, 12.5, 1.0);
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
                r3_rbox(-7.0, 7.0, -5.5, 5.5, 0.0, 8.0, 1.0);
    }
}

// Service corridors: USB-C (-X), H1 (+Y), SD1 (-Z), and 4x M3x8 rear drivers (+Y)
module ref_usbc_plug_pair_local(pull_x = 0.0) {
    for (zc = [-4.57, 10.53])
        r3_rbox(-55.2 - 41.0 - pull_x, -55.2 - pull_x, 10.47 - 3.4, 10.47 + 3.4, zc - 6.2, zc + 6.2, 1.5);
}

module ref_hy20_h1_plug_local(pull_y = 0.0) {
    r3_rbox(44.8, 51.3, 17.7 + pull_y, 37.7 + pull_y, -3.7, 6.8, 1.0);
}

module ref_microsd_card_and_finger_local(pull_z = 0.0) {
    union() {
        r3_rbox(-42.0, -30.5, 9.2, 10.6, -41.7 - pull_z, -26.7 - pull_z, 0.2);
        r3_rbox(-44.3, -28.3, 6.5, 15.5, -61.7 - pull_z, -41.7 - pull_z, 2.0);
    }
}

module ref_m3_standoff_drivers_local() {
    // 4x conservative Ø7.0 x 80 mm screwdrivers approaching the 4 M3 x 8 mm standoff screws along +Y_scr
    for (pt = ws_m3_pts)
        translate([pt[0], sh_m3_y_back + 0.2, pt[1]])
            rotate([-90, 0, 0])
                cylinder(d = 7.0, h = 80.0);
}

module ref_sh1_m3_fasteners_local() {
    for (pt = ws_m3_pts)
        translate([pt[0], sh_m3_y_back - 4.6, pt[1]])
            rotate([-90, 0, 0]) {
                cylinder(d = 3.0, h = 8.0);
                translate([0, 0, 4.6]) cylinder(d = 5.6, h = 2.6);
            }
}

pcb_z_knob    = bay_floor_z + knc_deck_z + abx_standoff_h + 0.02;  // 14.02 mm
pcb_z_gamepad = bay_floor_z + pad_deck_z + gp_standoff_h + 0.02;   // 11.82 mm
pcb_z_com     = bay_floor_z + pad_deck_z + 3.62;                   // 11.82 mm

module asm_carriers_solid() {
    for (c = knob_centers)
        translate([c[0], c[1], bay_floor_z + carrier_lift_mm]) carrier_knob_solid();
    translate([gamepad_center[0], gamepad_center[1], bay_floor_z + carrier_lift_mm]) carrier_gamepad_solid();
}

module asm_clips_solid(pinched = false) {
    for (c = knob_centers)
        translate([c[0], c[1], bay_floor_z + 1.95 + carrier_lift_mm]) clip_canonical_solid(pinched);
    translate([gamepad_center[0], gamepad_center[1], bay_floor_z + 1.95 + carrier_lift_mm]) clip_canonical_solid(pinched);
}

// =============================================================================
// TOP-LEVEL DISPATCH
// =============================================================================
if (part == "screen_holder") {
    sh1_print_solid();
} else if (part == "base_stand") {
    bs1_base_solid();
} else if (part == "carrier_knob") {
    carrier_knob_solid();
} else if (part == "carrier_gamepad") {
    carrier_gamepad_solid();
} else if (part == "modmount_clip") {
    clip_canonical_solid(false);
} else if (part == "asm_sh1_seated") {
    sh_to_deck(rest_angle_idx, over_tilt_deg, sh_lift_z_mm) sh1_local_solid();
} else if (part == "asm_sh1_standalone") {
    sh1_print_solid();
} else if (part == "asm_screen_glass") {
    sh_to_deck(rest_angle_idx, over_tilt_deg, sh_lift_z_mm)
        translate([0, 0, screen_slide_z_mm]) ref_waveshare_glass_local();
} else if (part == "asm_screen_active") {
    sh_to_deck(rest_angle_idx, over_tilt_deg, sh_lift_z_mm)
        translate([0, 0, screen_slide_z_mm]) ref_waveshare_active_local();
} else if (part == "asm_screen_rear") {
    sh_to_deck(rest_angle_idx, over_tilt_deg, sh_lift_z_mm)
        translate([0, 0, screen_slide_z_mm]) ref_waveshare_rear_local();
} else if (part == "asm_sh1_fasteners") {
    sh_to_deck(rest_angle_idx, over_tilt_deg, sh_lift_z_mm) ref_sh1_m3_fasteners_local();
} else if (part == "asm_sh1_local_glass") {
    translate([0, -(sh_y_front + sh_y_back) / 2.0, -sh_z_bot + screen_slide_z_mm]) ref_waveshare_glass_local();
} else if (part == "asm_sh1_local_active") {
    translate([0, -(sh_y_front + sh_y_back) / 2.0, -sh_z_bot + screen_slide_z_mm]) ref_waveshare_active_local();
} else if (part == "asm_sh1_local_rear") {
    translate([0, -(sh_y_front + sh_y_back) / 2.0, -sh_z_bot + screen_slide_z_mm]) ref_waveshare_rear_local();
} else if (part == "asm_sh1_local_fasteners") {
    translate([0, -(sh_y_front + sh_y_back) / 2.0, -sh_z_bot]) ref_sh1_m3_fasteners_local();
} else if (part == "asm_carriers") {
    asm_carriers_solid();
} else if (part == "asm_clips") {
    asm_clips_solid(clip_pinched);
} else if (part == "asm_knobs_pcb") {
    for (c = knob_centers) translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_pcb_local();
} else if (part == "asm_knobs_shafts") {
    for (c = knob_centers) translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_shaft_local();
} else if (part == "asm_knobs_caps") {
    for (c = knob_centers) translate([c[0], c[1], pcb_z_knob + carrier_lift_mm]) ref_abx00107_cap_local();
} else if (part == "asm_com_pcb") {
    translate([com_center[0], com_center[1], pcb_z_com]) ref_com15168_pcb_local();
} else if (part == "asm_com_env") {
    translate([com_center[0], com_center[1], pcb_z_com]) ref_com15168_env_local();
} else if (part == "assembly_open") {
    bs1_base_solid();
    sh_to_deck(rest_angle_idx, over_tilt_deg, sh_lift_z_mm) sh1_local_solid();
    asm_carriers_solid();
    asm_clips_solid(false);
} else {
    assert(false, str("Unknown part selector: ", part));
}
