// =============================================================================
// Retro Command Deck R5 — DJ1 R5 DUPLO Carrier for SparkFun COM-15168 Joystick
// =============================================================================
// Bounded R5 three-controls addition (2026-12-13):
//   - Reuses exact R5 16.00 mm LEGO DUPLO-compatible clutch geometry from
//     OpenToy vendor/LEGO.scad (Christopher Finke, MIT; stud_rescale = 1.00,
//     height = 0.375 -> 7.20 mm skirt, 1.60 mm walls, 1.57 mm inner splines,
//     Ø13.10 mm clutch tubes, 6.20 mm internal cavity = 4.50 mm stud engagement
//     + 1.70 mm top air gap; <= 7.75 mm internal roof bridges -> Supports OFF).
//   - Matches DK1 R5 and DP1 R5 unchanged meshes on the combined 3-control plate.
//   - Dimensions verified directly from manufacturer EAGLE file:
//       projects/3d-printed-designs/retro-mini/proposals/accessories-v0.1/
//         source/vendor/Qwiic_Joystick.brd
//       git blob: 192ada4285d81558d03dc56e868513e83b40377f
//     PCB: 25.40 x 50.80 x 1.60 mm; SIX Ø3.302 mm holes at:
//       x = 2.54, 22.86 mm (centered +/-10.16 mm)
//       y = 2.54, 27.94, 48.26 mm (centered -22.86, +2.54, +22.86 mm)
//     Dual Qwiic JST-SH RA connectors J1 (-X) & J4 (+X) at y = 38.10 mm
//       (centered Y = +12.70 mm); thumbstick S1 centered at (12.70, 12.70)
//       (centered X = 0.0, Y = -12.70 mm).
//   - LEGO and DUPLO are trademarks of the LEGO Group; no endorsement or
//     stock-LEGO physical qualification is implied. Physical fit NOT TESTED.
// =============================================================================

use <../../../../modular-accessory-mounts/source/vendor/LEGO.scad>

$fn = 56;

part = "dj1";

// Exact R5 DUPLO carrier clutch parameters (identical to r5_duplo_saddle.scad)
car_h_ratio = 0.375;   // 0.375 * 19.2 = 7.20 mm skirt (6.20 mm clutch cavity)
car_skirt_h = 7.20;
car_top_z   = 7.80;    // +0.60 mm top stiffener pad -> 1.60 mm solid roof
dj1_st_h    = 3.00;    // Open underside solder clearance (3.50 mm in recessed S1 bay)
dj1_pilot_d = 2.75;    // Blind M3 self-tapping pilot (4.40 mm deep -> Z=6.40 > 6.20 cavity)
dj1_pilot_depth = 4.40;

// Verified SparkFun COM-15168 EAGLE dimensions (blob 192ada4285d81558d03dc56e868513e83b40377f)
com_pcb_w = 25.40;
com_pcb_d = 50.80;
com_pcb_t = 1.60;
com_holes_xy = [
    [-10.16, -22.86], [ 10.16, -22.86],  // H5, H6 (y = 2.54)
    [-10.16,   2.54], [ 10.16,   2.54],  // H4, H3 (y = 27.94)
    [-10.16,  22.86], [ 10.16,  22.86],  // H2, H1 (y = 48.26)
];
com_joy_xy   = [0.0, -12.70];            // S1 center (12.70, 12.70)
com_qwiic_y  = 12.70;                    // J1 (-X) & J4 (+X) y = 38.10

// Source-limited illustrative thumbstick cap/sweep heights (unmeasured physical part!)
com_gimbal_h = 12.50;
com_cap_top_h = 32.00;  // Conservative total height above PCB top (incl. cap + tilt)
com_sweep_d  = 46.00;   // Conservative thumb sweep halo diameter

module dj1_rbox(x, y, z, w, d, h, r = 0.8) {
    rr = max(0.05, min(r, w / 2 - 0.05, d / 2 - 0.05));
    translate([x, y, z])
        linear_extrude(height = h, convexity = 6)
            offset(r = rr)
                square([w - 2 * rr, d - 2 * rr], center = true);
}

// =============================================================================
// 1. DJ1 R5 — PRINTABLE 2 x 4 DUPLO CARRIER (31.8 x 63.8 x 12.4 mm)
// =============================================================================
module dj1_joystick_carrier_solid() {
    difference() {
        union() {
            // Sourced LEGO.scad 2 x 4 DUPLO tile skirt (rotated 90 deg: 2-stud=31.8 X, 4-stud=63.8 Y)
            rotate([0, 0, 90])
                block(width = 2, length = 4, height = car_h_ratio,
                      type = "tile", brand = "duplo",
                      include_wall_splines = true, stud_rescale = 1.0);

            // Top roof stiffener pad (inset 0.35 mm/side to prevent coplanar fillet slivers; 1.60 mm roof)
            dj1_rbox(0, 0, car_skirt_h - 0.2, 31.1, 63.1, car_top_z - (car_skirt_h - 0.2), 0.6);

            // 6x rigid M3 PCB standoffs on all 6 verified Qwiic_Joystick.brd Ø3.302 mm holes
            // d2 = 5.4 mm top gives +0.47 mm radial clearance from nearest S1 MOUNT2/3 solder pads!
            for (pt = com_holes_xy)
                translate([pt[0], pt[1], car_top_z - 0.2])
                    cylinder(d1 = 6.0, d2 = 5.4, h = dj1_st_h + 0.2);

            // 2x compact side locating rails along gimbal zone ONLY (Y in [-19.0, -2.0]):
            //   - Leaves J1 (-X) and J4 (+X) Qwiic connectors at Y = +12.70 100% open!
            //   - Leaves J2 (+Y) header and both ends 100% open!
            //   - Top Z = 12.40 mm (flush with PCB top, clear of gimbal & thumb sweep)
            for (sx = [-1, 1])
                dj1_rbox(sx * (com_pcb_w / 2 + 1.35), -10.5, car_top_z - 0.2,
                         1.9, 17.0, dj1_st_h + com_pcb_t + 0.2, 0.6);

            // Crisp embossed physical ID ("DJ1 R5") on open rear non-mating deck strip (Y = +28.4)
            // Remains 100% visible even with COM-15168 installed!
            translate([0, 28.4, car_top_z - 0.15])
                linear_extrude(height = 0.65, convexity = 6)
                    text("DJ1 R5", size = 3.5, font = "Liberation Mono:style=Bold",
                         halign = "center", valign = "center", $fn = 16);
        }

        // Shallow 0.50 mm solder-pin relief pocket under S1 gimbal retaining legs & center pins
        // Floor sits at Z = 7.30 mm (+1.10 mm solid plastic above 6.20 mm DUPLO clutch ceiling -> NEVER pierces!)
        // Gives 3.50 mm total underside clearance under S1 through-hole retaining tabs (3.00 mm everywhere else)!
        dj1_rbox(0, -12.5, car_top_z - 0.50, 17.4, 13.8, 1.0, 1.5);

        // 6x blind Ø2.75 mm M3 pilot bores (depth 4.40 mm -> bottom at Z = 6.40 mm, +0.20 mm above clutch cavity!)
        for (pt = com_holes_xy)
            translate([pt[0], pt[1], car_top_z + dj1_st_h - dj1_pilot_depth])
                cylinder(d = dj1_pilot_d, h = dj1_pilot_depth + 0.5);
    }
}

// =============================================================================
// 2. NON-PRINT REFERENCE GEOMETRY (EAGLE PCB + SOURCE-LIMITED CAP/SWEEP/PLUGS)
// =============================================================================
module com15168_pcb_and_gimbal_ref() {
    union() {
        // Exact 25.4 x 50.8 x 1.6 mm EAGLE PCB with all 6 Ø3.302 mm holes
        difference() {
            dj1_rbox(0, 0, 0, com_pcb_w, com_pcb_d, com_pcb_t, 0.4);
            for (pt = com_holes_xy)
                translate([pt[0], pt[1], -0.2])
                    cylinder(d = 3.302, h = com_pcb_t + 0.4);
        }
        // S1 gimbal body (EAGLE silk/docu bbox 20.7 x 25.4 mm around (0, -12.70); height 12.5 mm illustrative)
        dj1_rbox(-0.82, -12.70 + 1.27, com_pcb_t, 20.70, 25.40, com_gimbal_h, 0.8);
        // Dual Qwiic JST-SH RA receptacles J1 (-X) and J4 (+X) at Y = +12.70 (6.0 x 4.25 x 3.0 mm)
        for (sx = [-1, 1])
            dj1_rbox(sx * (com_pcb_w / 2 - 2.3), com_qwiic_y, com_pcb_t, 4.3, 6.0, 3.0, 0.3);
        // Exact 14 through-hole S1 solder-pin keepouts from Qwiic_Joystick.brd (2.20 mm max underside protrusion)
        for (mp = [[-7.62, -6.0325], [7.62, -6.0325], [7.62, -19.3675], [-7.62, -19.3675]])
            translate([mp[0], mp[1], -2.20]) cylinder(d = 2.30, h = 2.25);
        for (pp = [[-2.54, -22.86], [0.0, -22.86], [2.54, -22.86],
                   [-10.16, -15.24], [-10.16, -12.70], [-10.16, -10.16],
                   [-3.175, -5.08], [3.175, -5.08], [-3.175, 0.0], [3.175, 0.0]])
            translate([pp[0], pp[1], -2.20]) cylinder(d = 1.80, h = 2.25);
    }
}

module com15168_cap_sweep_ref() {
    // Source-limited illustrative thumbstick shaft + domed cap + Ø46 mm sweep cone (Z up to 32 mm above PCB top)
    union() {
        // Stem + cap (illustrative)
        translate([com_joy_xy[0], com_joy_xy[1], com_pcb_t + com_gimbal_h])
            cylinder(d = 7.5, h = 11.5);
        translate([com_joy_xy[0], com_joy_xy[1], com_pcb_t + 22.0])
            cylinder(d1 = 23.0, d2 = 25.5, h = 10.0);
        // Translucent Ø46 mm sweep envelope halo (illustrative finger/tilt envelope)
        translate([com_joy_xy[0], com_joy_xy[1], com_pcb_t + 12.0])
            cylinder(d1 = 24.0, d2 = com_sweep_d, h = com_cap_top_h - 12.0);
    }
}

module com15168_qwiic_plug_ref(side = -1, pull_x = 0.0) {
    // Conservative Qwiic JST-SH plug + strain relief (8.0 mm Y wide x 14.0 mm X long x 4.0 mm Z tall)
    // Enters J1 (-X, side=-1) or J4 (+X, side=+1) at Y = +12.70, Z = pcb_top
    px = side * (com_pcb_w / 2 + 7.0 + pull_x);
    dj1_rbox(px, com_qwiic_y, com_pcb_t + 0.1, 14.0, 8.0, 4.0, 0.5);
}

// Top-level dispatch
if (part == "dj1")               dj1_joystick_carrier_solid();
else if (part == "com_pcb")      com15168_pcb_and_gimbal_ref();
else if (part == "com_sweep")    com15168_cap_sweep_ref();
else if (part == "com_plug_l")   com15168_qwiic_plug_ref(-1, 0.0);
else if (part == "com_plug_r")   com15168_qwiic_plug_ref( 1, 0.0);
else assert(false, str("Unknown DJ1 part: ", part));
