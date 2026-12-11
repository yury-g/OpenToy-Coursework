// ============================================================================
// retro_command_deck.scad — Retro Command Deck Parametric CAD Proposal (v0.1)
//
// Device:  Waveshare ESP32-S3-Touch-LCD-7 VER1.2 (SKU 27078)
//          + 3x Arduino Modulino Knob (ABX00107) [dimension-based envelope]
//          + 1x Adafruit Mini I2C Gamepad QT (#5743) [official STEP/STL]
//          + 1x Future SparkFun Qwiic Joystick (COM-15168) [RESERVED ONLY]
// Mounts:  Reuses canonical OpenToy ModMount v0.1 (8.0 / 16.0 mm grid)
// Status:  CAD PROPOSAL ONLY — PHYSICAL FIT NOT TESTED; NOT PRINT-RELEASED
// License: MIT (OpenToy original parametric CAD & dimension-based envelopes)
// Units:   millimeters (mm)
// ============================================================================

part = "assembly";
// Exportable parts:
//   Print / structural proposal solids:
//     "control_tray"             — Low open reconfigurable ModMount control deck & rear bay
//     "screen_pod"               — Independently removable rounded 7" screen enclosure
//     "carrier_knob"             — Releasable ModMount carrier for ABX00107 (local bay frame)
//     "carrier_gamepad"          — Releasable ModMount carrier for Adafruit #5743 (local bay frame)
//     "modmount_clip"            — Canonical ModMount v0.1 pinch-release clip (local clip frame)
//   Assembled-pose parts (for multi-material Blender preview & clearance checks):
//     "asm_control_tray"
//     "asm_screen_pod"
//     "asm_carriers"             — All 4 installed releasable carriers in seated pose
//     "asm_clips"                — All 4 ModMount LockClips in seated pose
//     "asm_screen_glass"         — Dimension-based touch cover glass bezel (192.96 x 110.76, R7.89)
//     "asm_screen_active"        — Exact 154.88 x 86.72 active viewing plane
//     "asm_screen_rear_module"   — Verified STEP envelope of bracket, rear PCB, ESP32, connectors
//     "asm_knobs_pcb"            — 3x ABX00107 dimension-based PCBs + Qwiic headers
//     "asm_knobs_shafts"         — 3x ABX00107 shafts + encoder bodies (illustrative Z)
//     "asm_knobs_caps"           — 3x illustrative Ø22 mm rotary knob caps (not vendor-specified)
//     "asm_future_com15168_pcb"  — Future COM-15168 full 25.4 x 50.8 mm PCB + 6 holes + J1/J4
//     "asm_future_com15168_env"  — Translucent thumb cap + tilt sweep + finger & plug reservation
//     "asm_service_corridors"    — USB-C, microSD, H1, RESET/BOOT/SW1 & rear bus bay keepouts
//     "assembly"                 — Full assembled preview

$fn = 48;
eps = 0.02;

// ============================================================================
// EDITABLE PARAMETRIC CONSOLE DIMENSIONS (mm) — COORDINATOR INITIAL PROPOSAL
// ============================================================================
console_w          = 260.0;   // X in [-130, +130]; fits Snapmaker U1 270 mm bed unsplit
console_d          = 224.0;   // Y in [0, 224]; fits Snapmaker U1 270 mm bed unsplit
console_r          = 14.0;    // Generous rounded outer plan corners

front_rim_h        = 18.0;    // Low ergonomic front palm lip
bay_floor_z        = 6.0;     // Solid floor thickness under ModMount bosses
bay_inner_x_half   = 120.0;   // 240 mm wide open bay (30 x 8 mm minor cells)
bay_y0             = 12.0;    // Front inner wall of open bay
bay_y1             = 124.0;   // Rear edge of open bay (112 mm deep = 14 x 8 mm cells)
bay_corner_r       = 8.0;

trough_y0          = 124.0;   // Open cable trough behind controls
trough_y1          = 146.0;   // 22 mm deep cable corridor into rear bay
rear_y0            = 146.0;   // Start of rear saddle & accessory bus bay
rear_y1            = console_d;
cheek_top_z        = 54.0;    // Rear saddle cheek height

// Screen Pod pose (tilted back from vertical by screen_tilt_deg)
screen_tilt_deg    = 32.0;    // 32 deg from vertical = 58 deg up from desk
screen_pivot_y     = 148.0;   // Bottom-front pivot in deck frame
screen_pivot_z     = 34.0;    // Clears 22 mm cable trough cleanly beneath bezel

// Screen Pod shell (in Screen Local Frame: +X right, -Y front glass normal, +Z up)
pod_w              = 216.0;   // X_scr in [-108, +108]
pod_h              = 134.0;   // Z_scr in [-68, +66] (centered at Z_scr = -1.0 matching glass)
pod_z_center       = -1.0;
pod_y_front        = -2.2;    // 1.4 mm protective lip proud of glass front face (Y_scr = -0.80)
pod_y_back         = 36.0;    // Clears full 18.40 mm STEP depth + 18.4 mm rear plenum!
pod_corner_r       = 14.0;

// Verified Waveshare ESP32-S3-Touch-LCD-7 VER1.2 SKU 27078 (Screen Local Frame)
// Derived from ESP32-S3-touch-lcd-7.stp with Rx(180 deg) upright transform
ws_glass_w         = 192.96;
ws_glass_h         = 110.76;
ws_glass_r         = 7.89;
ws_glass_z0        = -56.40;
ws_glass_z1        = 54.36;
ws_glass_y_front   = -0.80;
ws_glass_y_back    = 0.20;
ws_va_w            = 154.88;
ws_va_h            = 86.72;
ws_va_z0           = -43.36;
ws_va_z1           = 43.36;
ws_glass_clr       = 0.50;    // Per-side glass seat clearance

// 4x outer M3 standoffs from STEP (asymmetric in both X and Z!)
ws_m3_pts = [
    [-61.61,  32.78],
    [ 64.59,  32.78],
    [-61.61, -32.87],
    [ 64.59, -32.87]
];

// Canonical OpenToy ModMount v0.1 grid constants (mm)
mm_minor_pitch     = 8.00;
mm_boss_h          = 1.80;
mm_boss_half_x     = 2.60;
mm_boss_south_y    = 2.40;
mm_boss_north_y    = 3.50;
mm_foot_w          = 23.60;
mm_foot_r          = 2.00;
mm_carrier_deck_z  = 6.20;
mm_rail_inner_x    = 12.00;
mm_rail_outer_x    = 14.20;
mm_rail_h          = 4.65;
mm_v_apex_z        = 3.50;
mm_v_depth_x       = 0.70;
mm_clip_thick      = 2.10;
mm_clip_z_seated   = 2.45;
mm_c_tol           = 0.20;

// Control placements inside open bay (exact 8.0 mm grid centers, Y_bay = +Y deck)
knob_centers = [
    [-24.0, 88.0],
    [ 32.0, 88.0],
    [ 88.0, 88.0]
];
gamepad_center     = [ 32.0, 32.0];
future_joy_center  = [-88.0, 56.0];  // RESERVED ONLY — NOT INSTALLED (exact 8 mm ModMount grid)

// Arduino Modulino Knob ABX00107 dimensions (datasheet p.9 + explicitly illustrative Z)
abx_pcb_len        = 41.00;   // Placed along Y (portrait) so Qwiic exits +Y/-Y
abx_pcb_wid        = 25.36;   // Placed along X
abx_pcb_t          = 1.60;
abx_hole_span_len  = 32.00;   // Along Y
abx_hole_span_wid  = 16.00;   // Along X
abx_hole_d         = 3.20;
abx_shaft_d        = 6.00;
abx_shaft_flat     = 4.50;
abx_shaft_tip_l    = 5.00;
abx_shoulder_h     = 4.50;    // Measured from PCB bottom to shoulder on datasheet p.9
// Explicitly illustrative Z dimensions (unqualified on datasheet p.9):
abx_illus_body_h   = 6.50;
abx_illus_shaft_h  = 18.00;
abx_illus_cap_d    = 22.00;
abx_illus_cap_h    = 13.50;

// Adafruit #5743 Mini I2C Gamepad QT (verified from 5743-mini-gamepad-qt.step/.brd)
gp_pcb_w           = 50.80;
gp_pcb_d           = 22.86;
gp_pcb_t           = 1.57;
gp_hole_dx         = 45.72;   // 48.26 - 2.54
gp_hole_dy         = 17.78;   // 20.32 - 2.54

// Future SparkFun COM-15168 Qwiic Joystick (verified from Qwiic_Joystick.brd)
com_pcb_w          = 25.40;
com_pcb_d          = 50.80;
com_pcb_t          = 1.60;
com_holes_local    = [
    [ 2.54,  2.54], [22.86,  2.54],
    [ 2.54, 27.94], [22.86, 27.94],
    [ 2.54, 48.26], [22.86, 48.26]
];
com_joy_local      = [12.70, 12.70]; // Lower half of elongated PCB
com_cap_d          = 25.0;
com_sweep_d        = 46.0;
com_finger_d       = 54.0;
com_total_h        = 32.0;

// ============================================================================
// BASIC 2D / 3D HELPERS
// ============================================================================
module rrect2d(cx, cy, w, h, r) {
    rr = min(r, min(w, h) / 2 - 0.05);
    translate([cx, cy])
        offset(r = rr)
            square([w - 2 * rr, h - 2 * rr], center = true);
}

module rbox(x0, x1, y0, y1, z0, z1, r) {
    translate([0, 0, z0])
        linear_extrude(height = z1 - z0, convexity = 6)
            rrect2d((x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0, r);
}

// ============================================================================
// CANONICAL OPENTOY MODMOUNT v0.1 PRIMITIVES (8.0 / 16.0 mm GRID)
// ============================================================================
module north_key_poly_2d(c = 0.0) {
    offset(delta = c)
        polygon([
            [-mm_boss_half_x, -mm_boss_south_y],
            [ mm_boss_half_x, -mm_boss_south_y],
            [ mm_boss_half_x,  0.90],
            [ 0.00,            mm_boss_north_y],
            [-mm_boss_half_x,  0.90]
        ]);
}

module north_key_frustum(c = 0.0, h = mm_boss_h, z_drop = 0.0) {
    hull() {
        translate([0, 0, -z_drop])
            linear_extrude(height = 0.04)
                north_key_poly_2d(c);
        translate([0, 0, h - 0.04])
            linear_extrude(height = 0.04)
                offset(delta = -h)
                    north_key_poly_2d(c);
    }
}

module modmount_v_rail_one() {
    y_bot0 = -1.80 - 2.00 - mm_rail_h;
    y_bot1 = -1.80 + 2.00 + mm_rail_h;
    y_top0 = -1.80 - 2.00;
    y_top1 = -1.80 + 2.00;
    difference() {
        hull() {
            rbox(mm_rail_inner_x, mm_rail_outer_x, y_bot0, y_bot1, 0.0, 0.06, 0.4);
            rbox(mm_rail_inner_x, mm_rail_outer_x, y_top0, y_top1, mm_rail_h - 0.06, mm_rail_h, 0.4);
        }
        // 45 deg inward V-detent groove
        translate([0, y_bot1 + 1.0, 0])
            rotate([90, 0, 0])
                linear_extrude(height = (y_bot1 - y_bot0) + 2.0)
                    polygon([
                        [mm_rail_inner_x - 0.5, mm_v_apex_z - mm_v_depth_x - 0.5],
                        [mm_rail_inner_x + mm_v_depth_x, mm_v_apex_z],
                        [mm_rail_inner_x - 0.5, mm_v_apex_z + mm_v_depth_x + 0.5]
                    ]);
        // Top lead-in chamfer
        translate([0, y_bot1 + 1.0, 0])
            rotate([90, 0, 0])
                linear_extrude(height = (y_bot1 - y_bot0) + 2.0)
                    polygon([
                        [mm_rail_inner_x - 0.4, mm_rail_h + 0.4],
                        [mm_rail_inner_x + 0.4, mm_rail_h + 0.4],
                        [mm_rail_inner_x - 0.4, mm_rail_h - 0.4]
                    ]);
    }
}

module modmount_bay_rails() {
    modmount_v_rail_one();
    mirror([1, 0, 0]) modmount_v_rail_one();
}

module modmount_clip_solid() {
    // Simplified-render-identical canonical ModMount v0.1 pinch clip (29.22 x 22.65 x 2.10 mm)
    linear_extrude(height = mm_clip_thick, convexity = 6) {
        union() {
            rrect2d(0.0, 10.0, 16.8, 2.4, 0.8);
            rrect2d(0.0, 2.8, 4.6, 13.2, 0.6);
            for (sx = [-1, 1]) scale([sx, 1]) {
                rrect2d(8.8, 9.4, 3.6, 2.0, 0.5);
                rrect2d(10.15, -0.5, 1.30, 19.6, 0.4);
                polygon([
                    [10.0, -4.0], [12.5, -3.15], [12.5, -0.45], [10.0, 0.4]
                ]);
                rrect2d(12.25, -9.1, 4.3, 4.6, 0.65);
            }
        }
    }
}

module carrier_foot_base(body_w, body_d, deck_z = mm_carrier_deck_z) {
    difference() {
        union() {
            rbox(-mm_foot_w/2, mm_foot_w/2, -mm_foot_w/2, mm_foot_w/2, 0, 4.65, mm_foot_r);
            hull() {
                rbox(-mm_foot_w/2, mm_foot_w/2, -mm_foot_w/2, mm_foot_w/2, 4.55, 4.65, mm_foot_r);
                rbox(-body_w/2, body_w/2, -body_d/2, body_d/2, deck_z - 0.10, deck_z, mm_foot_r);
            }
        }
        // 4 corner tight sockets + 5 interior relief sockets
        for (sx = [-1, 1], sy = [-1, 1])
            translate([sx * mm_minor_pitch, sy * mm_minor_pitch, 0])
                north_key_frustum(c = mm_c_tol, h = mm_boss_h + 0.35, z_drop = 0.15);
        for (p = [[0,0], [-8,0], [8,0], [0,-8], [0,8]])
            translate([p[0], p[1], 0])
                north_key_frustum(c = 0.75, h = mm_boss_h + 0.50, z_drop = 0.15);
        // Clip slot cavity
        rbox(-8.2, 8.2, 8.4, 12.6, 2.30, 4.75, 0.3);
        rbox(-2.65, 2.65, -4.3, 9.2, 2.30, 4.75, 0.25);
        for (sx = [-1, 1]) scale([sx, 1, 1]) {
            rbox(7.4, 11.2, -11.6, 12.6, 2.30, 4.75, 0.25);
            rbox(8.2, 13.0, -11.5, -6.2, 2.30, 4.75, 0.2);
            rbox(8.8, 13.0, -4.4, 0.8, 2.30, 4.75, 0.2);
        }
    }
}

// ============================================================================
// RELEASABLE MODMOUNT CARRIERS (ABX00107 KNOB & ADAFRUIT #5743 GAMEPAD)
// ============================================================================
module carrier_knob_solid() {
    // Portrait carrier for Arduino Modulino Knob ABX00107 (25.36 W x 41.00 D mm)
    // Open +/-Y ends keep both JST-SH Qwiic ports unobstructed
    cw = abx_pcb_wid + 4.4;   // 29.76 mm
    cd = abx_pcb_len + 4.0;   // 45.00 mm
    standoff_h = 3.2;         // Underside solder/component clearance
    union() {
        carrier_foot_base(cw, cd, mm_carrier_deck_z);
        // Perimeter retaining rails on +/-X only (leaving +/-Y Qwiic ends wide open!)
        for (sx = [-1, 1]) {
            translate([sx * (abx_pcb_wid/2 + 1.15), 0, mm_carrier_deck_z])
                rbox(-1.05, 1.05, -abx_pcb_len/2 + 2.0, abx_pcb_len/2 - 2.0, 0, standoff_h + abx_pcb_t + 0.4, 0.6);
        }
        // 4x M3 mounting bosses on exact 16.0 x 32.0 mm centers (Ø3.2 PCB holes)
        for (sx = [-1, 1], sy = [-1, 1]) {
            translate([sx * abx_hole_span_wid/2, sy * abx_hole_span_len/2, mm_carrier_deck_z])
                difference() {
                    cylinder(d = 6.0, h = standoff_h);
                    translate([0, 0, -0.1]) cylinder(d = 2.6, h = standoff_h + 0.3);
                }
        }
    }
}

module carrier_gamepad_solid() {
    // Carrier for Adafruit #5743 Mini I2C Gamepad QT (50.80 W x 22.86 D mm)
    // Open +Y rear notch for CONN3 JST-SH Qwiic exit; open -Y for breakout pads
    cw = gp_pcb_w + 4.4;      // 55.20 mm
    cd = gp_pcb_d + 4.4;      // 27.26 mm
    standoff_h = 3.0;
    union() {
        carrier_foot_base(cw, cd, mm_carrier_deck_z);
        // Side cheeks on +/-X cradling board edges without blocking buttons/thumbstick
        for (sx = [-1, 1]) {
            translate([sx * (gp_pcb_w/2 + 1.15), 0, mm_carrier_deck_z])
                rbox(-1.05, 1.05, -gp_pcb_d/2 + 2.0, gp_pcb_d/2 - 2.0, 0, standoff_h + gp_pcb_t + 0.4, 0.6);
        }
        // 4x M2.5 mounting bosses on exact 45.72 x 17.78 mm centers
        for (sx = [-1, 1], sy = [-1, 1]) {
            translate([sx * gp_hole_dx/2, sy * gp_hole_dy/2, mm_carrier_deck_z])
                difference() {
                    cylinder(d = 5.4, h = standoff_h);
                    translate([0, 0, -0.1]) cylinder(d = 2.15, h = standoff_h + 0.3);
                }
        }
    }
}

// ============================================================================
// SCREEN LOCAL -> DECK WORLD TRANSFORM
// ============================================================================
// Screen Local Frame:
//   X_scr: Left (-X) to Right (+X)
//   Y_scr: Front glass normal is -Y (glass front at -0.80, rear PCB/headers to +17.60)
//   Z_scr: Screen bottom (-Z, pod_z0 = -68) to screen top (+Z, pod_z1 = +66)
// Tilting screen top backward (+Y) by screen_tilt_deg is rotate([+screen_tilt_deg, 0, 0])!
// Check: (0, 0, +1) under Rx(+32°) -> (0, -sin 32°, cos 32°) — WAIT!
// Right-hand rule around +X: +Y goes toward +Z, +Z goes toward -Y!
// So to tilt TOP (+Z) BACKWARD (+Y), we rotate by **-screen_tilt_deg** around +X!
// Check Rx(-32°): (0, 0, +1) -> (0, +sin 32°, +cos 32°)! And front normal (0, -1, 0) -> (0, -cos 32°, +sin 32°) facing user and UP!
module screen_to_deck() {
    translate([0, screen_pivot_y, screen_pivot_z])
        rotate([-screen_tilt_deg, 0, 0])
            translate([0, -pod_y_front, -(pod_z_center - pod_h/2)])
                children();
}

// ============================================================================
// PART 1: CONTROL TRAY & REAR ACCESSORY DISTRIBUTION BASE (`control_tray`)
// ============================================================================
module control_tray_solid() {
    difference() {
        union() {
            // Main low desk console body with generous R14 outer corners
            // Smooth wedge transition from low front rim (18 mm) up to rear saddle cheeks (54 mm)
            hull() {
                rbox(-console_w/2, console_w/2, 0.0, trough_y1, 0.0, front_rim_h, console_r);
                rbox(-console_w/2, console_w/2, rear_y0 + 18.0, rear_y1, 0.0, cheek_top_z, console_r);
            }
            // Subtle bottom desk feet pads (4 corners, 1.5 mm relief recess under base)
            rbox(-console_w/2, console_w/2, 0.0, console_d, 0.0, bay_floor_z, console_r);
        }

        // 1. OPEN RECONFIGURABLE CONTROL BAY (NO FIXED PERFORATED FACEPLATE!)
        rbox(-bay_inner_x_half, bay_inner_x_half, bay_y0, bay_y1, bay_floor_z, cheek_top_z + 20.0, bay_corner_r);

        // Low ergonomic wrist scallop along the front edge for comfortable thumb/gamepad reach
        translate([0, 0, front_rim_h - 4.0])
            rbox(-bay_inner_x_half + 8.0, bay_inner_x_half - 8.0, -2.0, bay_y0 + 4.0, 0.0, 20.0, 4.0);

        // 2. FULL-WIDTH OPEN CABLE TROUGH (Y = 124 .. 146 mm) behind controls
        rbox(-bay_inner_x_half, bay_inner_x_half, trough_y0 - 2.0, trough_y1 + 6.0, bay_floor_z, cheek_top_z + 20.0, 6.0);

        // 3. SCREEN POD REMOVABLE SADDLE POCKET (clears tilted rounded screen pod + 0.50 mm slip fit!)
        screen_to_deck() {
            // Clearance envelope around the XZ-rounded screen pod (+0.50 mm outward everywhere)
            translate([0, pod_y_front - 0.6, 0])
                rotate([-90, 0, 0])
                    linear_extrude(height = (pod_y_back - pod_y_front) + 1.2)
                        rrect2d(0.0, -pod_z_center, pod_w + 1.0, pod_h + 1.0, pod_corner_r + 0.5);
            // Open extraction upward along +Z_scr so screen pod lifts straight out!
            translate([0, pod_y_front - 0.6, 0])
                rotate([-90, 0, 0])
                    linear_extrude(height = (pod_y_back - pod_y_front) + 1.2)
                        rrect2d(0.0, -pod_z_center - 40.0, pod_w + 1.0, pod_h + 80.0, pod_corner_r + 0.5);
            // Dovetail / guide tongue slots under pod bottom edge (inside solid |X| > 70 pillars)
            for (sx = [-1, 1]) {
                translate([sx * 86.0, 14.0, pod_z_center - pod_h/2 - 12.5])
                    rbox(-12.5, 12.5, -7.5, 7.5, 0.0, 14.0, 2.5);
            }
        }

        // 4. RESERVED ACCESSORY BUS / ISOLATION / 3.3V DISTRIBUTION BAY (rear underside!)
        // Spacious 140 x 58 x 46 mm open-back service bay (X in [-70, +70], Y in [156, 226])
        rbox(-70.0, 70.0, 144.0, console_d + 4.0, bay_floor_z, 46.0, 6.0);

        // Cable routing archway from control trough straight into rear distribution bay
        rbox(-96.0, 96.0, trough_y0, 162.0, bay_floor_z, 24.0, 4.0);

        // Left cheek cable-relief pass-through for straight USB-C cable exit from screen left side
        rbox(-console_w/2 - 2.0, -bay_inner_x_half + 6.0, 128.0, 198.0, 18.0, cheek_top_z + 10.0, 5.0);

        // 2x Rear cheek M3 thumb-screw retention holes (captive release for removable screen pod)
        for (sx = [-1, 1]) {
            translate([sx * (pod_w/2 + 12.0), 174.0, 40.0])
                rotate([0, 90, 0])
                    cylinder(d = 3.4, h = 36.0, center = true);
        }
    }

    // 5. INTEGRATED OPENTOY MODMOUNT v0.1 GRID ON OPEN BAY FLOOR (Z = bay_floor_z = 6.0 mm)
    // Continuous 8.0 mm minor pitch North-keyed bosses on EXACT 8*k coordinates!
    translate([0, 0, bay_floor_z]) {
        for (gx = [-104 : 8 : 104]) {
            for (gy = [24 : 8 : 112]) {
                translate([gx, gy, 0])
                    north_key_frustum(c = 0.0, h = mm_boss_h, z_drop = 0.2);
            }
        }
        // ModMount v0.1 V-detent keeper rail pairs at installed & future station centers
        for (c = knob_centers)
            translate([c[0], c[1], 0]) modmount_bay_rails();
        translate([gamepad_center[0], gamepad_center[1], 0]) modmount_bay_rails();
        // Future COM-15168 station rails (already ready for future drop-in carrier!)
        translate([future_joy_center[0], future_joy_center[1], 0]) modmount_bay_rails();
    }
}

// ============================================================================
// PART 2: INDEPENDENTLY REMOVABLE 7-INCH SCREEN POD (`screen_pod`)
// ============================================================================
module screen_pod_local() {
    pod_z0 = pod_z_center - pod_h/2; // -68.0
    pod_z1 = pod_z_center + pod_h/2; // +66.0

    difference() {
        union() {
            // Outer rounded-corner screen enclosure shell (216 x 134 x 38.2 mm)
            // TRUE generous R14 rounded corners around the XZ screen face matching the R7.89 glass!
            hull() {
                // Soft beveled front rim (Y_scr = -2.2)
                translate([0, pod_y_front, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = 0.1)
                            rrect2d(0.0, -pod_z_center, pod_w - 4.4, pod_h - 4.4, pod_corner_r - 2.0);
                // Main full-width rounded shell body (Y_scr = +0.2 .. +32.5)
                translate([0, pod_y_front + 2.4, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = (pod_y_back - pod_y_front) - 5.9)
                            rrect2d(0.0, -pod_z_center, pod_w, pod_h, pod_corner_r);
                // Soft rear taper lip (Y_scr = +36.0)
                translate([0, pod_y_back - 0.1, 0])
                    rotate([-90, 0, 0])
                        linear_extrude(height = 0.1)
                            rrect2d(0.0, -pod_z_center, pod_w - 5.0, pod_h - 5.0, pod_corner_r - 2.2);
            }

            // Two bottom locating tongues that drop cleanly into control_tray saddle pillars
            for (sx = [-1, 1]) {
                translate([sx * 86.0, 14.0, pod_z0 - 11.5])
                    rbox(-11.8, 11.8, -6.8, 6.8, 0.0, 13.0, 2.2);
            }
        }

        // 1. FRONT TOUCH COVER GLASS SEAT (192.96 x 110.76 + 0.50 mm/side clearance, R7.89+0.5)
        // Front glass sits at Y_scr in [-0.80, +0.20]; recessed 1.40 mm behind bezel front (-2.20)
        translate([0, pod_y_front - 0.5, 0])
            rotate([-90, 0, 0])
                linear_extrude(height = 3.1) // clears from Y = -2.7 to Y = +0.40
                    rrect2d(0.0, -(ws_glass_z0 + ws_glass_z1)/2,
                            ws_glass_w + 2*ws_glass_clr, ws_glass_h + 2*ws_glass_clr,
                            ws_glass_r + ws_glass_clr);

        // 2. INNER LCD & METAL BRACKET CLEARANCE CAVITY (Y = +0.20 .. +9.0)
        // Metal bracket is X[-81.05, 84.35], Z[-51.18, 46.42] (center Z = -2.38 -> 2D y = +2.38 under Rx(-90))
        translate([0, 0.15, 0])
            rotate([-90, 0, 0])
                linear_extrude(height = 9.0)
                    rrect2d(1.65, 2.38, 168.8, 100.8, 4.0);

        // 3. DEEP REAR PCB & PROTRUDING CONNECTOR PLENUM (Y = +6.0 .. +37.0)
        // Full STEP depth is 18.40 mm (Y_scr = +17.60); plenum spans Z[-46, +52] (center Z=+3 -> 2D y=-3)
        translate([0, 6.0, 0])
            rotate([-90, 0, 0])
                linear_extrude(height = pod_y_back - 5.0)
                    rrect2d(0.0, -3.0, 152.0, 98.0, 8.0);

        // 4. LEFT-SIDE (-X) DUAL USB-C SERVICE PORTAL (Type_C1 UART1 & Type_C2 USB)
        // Real STEP USB-C bounds: X[-55.05,-47.52], Y[+8.39,+12.55], Z[-9.36,+0.22] & [+5.74,+15.32]
        // Generous 44 mm tall x 30 mm deep side bay for full USB-C plug overmolds & finger grip!
        rbox(-pod_w/2 - 2.0, -54.0, 5.5, pod_y_back + 2.0, -18.0, 24.0, 4.0);

        // 5. TOP-REAR (+Z) ACCESS SLOT FOR K1 RESET, K2 BOOT, SW1 (UART1/UART2)
        // Real STEP bounds: X[-10.03,+19.26], Y[+6.35,+12.90], Z[+41.16,+46.92]
        rbox(-20.0, 28.0, 5.5, pod_y_back + 2.0, 38.0, pod_z1 + 2.0, 4.0);

        // 6. BOTTOM-REAR (-Z) OPEN SERVICE ARCH FOR SD1 microSD EJECT & H1 HARNESS ROUTING
        // Real STEP SD1 bounds: X[-44.32,-28.22], Z[-26.65,-11.65] (card ejects -Z!)
        rbox(-58.0, 58.0, 6.5, pod_y_back + 2.0, pod_z0 - 2.0, -24.0, 5.0);

        // 7. RIGHT-SIDE (+X) VENTILATION & H1/J6/J7/J8 FINGER RELIEF NOTCH
        rbox(66.0, pod_w/2 + 2.0, 12.0, pod_y_back + 2.0, -20.0, 24.0, 4.0);
    }

    // 4x INTERNAL M3 MOUNTING STANDOFF BRIDGES AT EXACT ASYMMETRIC STEP COORDINATES
    // Bracket M3 standoffs sit at Y_scr in [+6.0, +7.70] OUTSIDE the rear PCB (X in [-55.09, +50.93])
    for (pt = ws_m3_pts) {
        sx = (pt[0] < 0) ? -1 : 1;
        // Bridge gusset from side inner wall to exact M3 standoff center
        difference() {
            union() {
                hull() {
                    translate([pt[0], 7.75, pt[1]])
                        rotate([-90, 0, 0])
                            cylinder(d = 8.4, h = 6.5);
                    translate([sx * 84.0, 7.75, pt[1]])
                        rotate([-90, 0, 0])
                            cylinder(d = 8.4, h = 6.5);
                }
            }
            // M3 screw clearance hole (Ø3.4 mm) + rear counterbore for M3 head
            translate([pt[0], 7.20, pt[1]])
                rotate([-90, 0, 0])
                    cylinder(d = 3.4, h = 8.0);
            translate([pt[0], 11.20, pt[1]])
                rotate([-90, 0, 0])
                    cylinder(d = 6.4, h = 4.0);
        }
    }
}

// ============================================================================
// DIMENSION-BASED REFERENCE ENVELOPES (CLEAN OPEN-SOURCE FOR GIT REPO)
// ============================================================================
module ref_waveshare_glass_local() {
    // Exact Touch SKU 27078 cover glass bezel (192.96 x 110.76 x 1.00 mm, R7.89)
    translate([0, ws_glass_y_front, 0])
        rotate([-90, 0, 0])
            linear_extrude(height = ws_glass_y_back - ws_glass_y_front)
                rrect2d(0.0, -(ws_glass_z0 + ws_glass_z1)/2, ws_glass_w, ws_glass_h, ws_glass_r);
}

module ref_waveshare_active_local() {
    // Exact 154.88 x 86.72 mm viewing area proud by 0.06 mm for clean shader separation
    translate([0, ws_glass_y_front - 0.06, 0])
        rotate([-90, 0, 0])
            linear_extrude(height = 0.08)
                square([ws_va_w, ws_va_h], center = true);
}

module ref_waveshare_rear_local() {
    // Dimension-based verified STEP envelope of bracket + LCD + rear PCB + key rear connectors
    // All bounds directly match ESP32-S3-touch-lcd-7.stp (18.40 mm full depth!)
    union() {
        // LCD & metal bracket (165.40 x 97.60, Y_scr in [+1.50, +5.20])
        rbox(-81.05, 84.35, 1.50, 5.20, -51.18, 46.42, 1.0);
        // 4x bracket M3 standoffs (Y_scr in [+5.20, +7.70])
        for (pt = ws_m3_pts)
            translate([pt[0], 5.20, pt[1]])
                rotate([-90, 0, 0])
                    cylinder(d = 5.0, h = 2.50);
        // Rear PCB (106.02 x 73.02 x 1.60, Y_scr in [+7.70, +9.30])
        rbox(-55.09, 50.93, 7.70, 9.30, -26.74, 46.27, 1.0);
        // ESP32-S3-WROOM-1 shield (Y to +12.40)
        rbox(-51.60, -35.80, 9.30, 12.40, 21.88, 39.48, 0.4);
        // Type_C1 (UART1) & Type_C2 (USB) (Y to +12.55)
        rbox(-55.05, -47.52, 8.39, 12.55, -9.36, 0.22, 0.5);
        rbox(-55.05, -47.52, 8.39, 12.55,  5.74, 15.32, 0.5);
        // SD1 microSD socket (Y to +11.15)
        rbox(-44.32, -28.22, 8.70, 11.15, -26.65, -11.65, 0.4);
        // K1 RESET, K2 BOOT, SW1 slide switch (Y to +12.90, top edge)
        rbox(-10.03, -3.93, 6.35, 12.90, 41.92, 46.92, 0.3);
        rbox(  1.07,  7.17, 6.35, 12.90, 41.92, 46.92, 0.3);
        rbox( 10.26, 19.26, 6.40, 12.80, 41.16, 46.77, 0.3);
        // Deepest rear HY2.0 headers: H1 I2C, J6 CAN, J7 RS485, J8 Sensor, H3 UART2 (Y to +17.60!)
        rbox( 45.44,  50.44, 7.95, 17.60, -3.44,  6.56, 0.4);  // H1 I2C
        rbox( 45.44,  50.44, 7.95, 17.60, -9.62, -3.62, 0.4);  // J6 CAN
        rbox( 45.42,  50.42, 7.95, 17.60,  6.68, 12.68, 0.4);  // J7 RS485
        rbox( 45.40,  50.40, 7.95, 17.60, -17.78, -9.78, 0.4); // J8 Sensor
        rbox(-54.48, -49.48, 7.95, 17.60, -22.64, -12.64, 0.4);// H3 UART2
        rbox( 40.62,  48.62, 9.30, 15.00, 13.71, 23.21, 0.4);  // J3 Battery
    }
}

module ref_abx00107_pcb_local() {
    // Portrait orientation: X in [-12.68, +12.68] (25.36), Y in [-20.50, +20.50] (41.00)
    // Measured datasheet p.9 PCB + 4x Ø3.2 holes (16 x 32 mm) + dual JST-SH Qwiic headers (+/-Y)
    union() {
        difference() {
            rbox(-abx_pcb_wid/2, abx_pcb_wid/2, -abx_pcb_len/2, abx_pcb_len/2, 0.0, abx_pcb_t, 3.5);
            for (sx = [-1, 1], sy = [-1, 1])
                translate([sx * abx_hole_span_wid/2, sy * abx_hole_span_len/2, -0.2])
                    cylinder(d = abx_hole_d, h = abx_pcb_t + 0.5);
        }
        // Dual JST-SH Qwiic headers on +/-Y ends (total height to 4.50 mm from PCB bottom)
        for (sy = [-1, 1])
            translate([0, sy * (abx_pcb_len/2 - 2.3), abx_pcb_t])
                rbox(-3.0, 3.0, -2.2, 2.2, 0.0, abx_shoulder_h - abx_pcb_t, 0.3);
    }
}

module ref_abx00107_shaft_local() {
    // Encoder body + Ø6.0 mm D-shaft (flat 4.5 mm, tip 5.0 mm measured; full Z ILLUSTRATIVE)
    translate([0, 0, abx_pcb_t]) {
        // Encoder housing (12 x 12.5 x 6.5 mm illustrative)
        rbox(-6.2, 6.2, -6.5, 6.5, 0.0, abx_illus_body_h, 0.8);
        // Threaded bushing
        cylinder(d = 7.0, h = abx_illus_body_h + 4.5);
        // Ø6.00 mm shaft with 4.50 mm D-flat on upper 5.00 mm tip
        difference() {
            cylinder(d = abx_shaft_d, h = abx_illus_shaft_h);
            translate([abx_shaft_flat - abx_shaft_d/2, -4.0, abx_illus_shaft_h - abx_shaft_tip_l])
                cube([5.0, 8.0, abx_shaft_tip_l + 0.5]);
        }
    }
}

module ref_abx00107_cap_local() {
    // Explicitly ILLUSTRATIVE Ø22 mm knurled-style knob cap (not vendor-specified)
    z0 = abx_pcb_t + abx_illus_body_h + 2.5;
    translate([0, 0, z0])
        difference() {
            union() {
                cylinder(d1 = abx_illus_cap_d, d2 = abx_illus_cap_d - 1.2, h = abx_illus_cap_h - 1.2);
                translate([0, 0, abx_illus_cap_h - 1.2])
                    cylinder(d1 = abx_illus_cap_d - 1.2, d2 = abx_illus_cap_d - 3.0, h = 1.2);
            }
            // Pointer indicator notch on top (+Y)
            translate([-0.8, 3.0, abx_illus_cap_h - 0.8])
                cube([1.6, abx_illus_cap_d/2, 1.2]);
        }
}

module ref_com15168_pcb_local() {
    // Exact SparkFun COM-15168 Qwiic Joystick EAGLE outline: 25.40 x 50.80 x 1.60 mm
    // Centered at (0, 0) -> local EAGLE x = X + 12.70, y = Y + 25.40
    union() {
        difference() {
            rbox(-com_pcb_w/2, com_pcb_w/2, -com_pcb_d/2, com_pcb_d/2, 0.0, com_pcb_t, 1.2);
            for (h = com_holes_local)
                translate([h[0] - com_pcb_w/2, h[1] - com_pcb_d/2, -0.2])
                    cylinder(d = 3.302, h = com_pcb_t + 0.5);
        }
        // Dual Qwiic headers J1 (-X) and J4 (+X) at EAGLE y = 38.10 mm
        translate([5.08 - com_pcb_w/2, 38.10 - com_pcb_d/2, com_pcb_t])
            rbox(-2.3, 2.3, -3.0, 3.0, 0.0, 3.0, 0.3);
        translate([20.32 - com_pcb_w/2, 38.10 - com_pcb_d/2, com_pcb_t])
            rbox(-2.3, 2.3, -3.0, 3.0, 0.0, 3.0, 0.3);
        // Joystick gimbal base block at EAGLE (12.70, 12.70)
        translate([com_joy_local[0] - com_pcb_w/2, com_joy_local[1] - com_pcb_d/2, com_pcb_t])
            rbox(-10.5, 10.5, -11.0, 13.0, 0.0, 12.5, 1.0);
    }
}

module ref_com15168_reservation_envelope_local() {
    // Translucent reservation volume ONLY (NOT installed hardware):
    // 1. Thumb cap + ±30 deg tilt sweep cone at EAGLE (12.70, 12.70)
    // 2. Finger-clearance ring (Ø54 mm)
    // 3. ±X Qwiic plug & cable bend corridors at EAGLE y = 38.10 mm
    jx = com_joy_local[0] - com_pcb_w/2;
    jy = com_joy_local[1] - com_pcb_d/2;
    union() {
        // Swept thumbstick cap & tilt envelope
        translate([jx, jy, com_pcb_t + 10.0])
            cylinder(d1 = 22.0, d2 = com_sweep_d, h = com_total_h - 10.0);
        // Finger-travel halo ring on bay floor
        translate([jx, jy, 0.0])
            difference() {
                cylinder(d = com_finger_d, h = 2.0);
                translate([0, 0, -0.2]) cylinder(d = com_finger_d - 3.0, h = 2.5);
            }
        // ±X Qwiic plug & bend keepout blocks at y_eagle = 38.10
        for (sx = [-1, 1])
            translate([sx * (com_pcb_w/2 + 7.0), 38.10 - com_pcb_d/2, 0.0])
                rbox(-7.0, 7.0, -5.5, 5.5, 0.0, 8.0, 1.0);
    }
}

module service_corridors_asm() {
    // Visual/checkable service & keepout envelopes (translucent overlay in preview!)
    union() {
        // 1. Dual USB-C plug insertion & strain-relief corridor (-X side of screen)
        screen_to_deck() {
            rbox(-pod_w/2 - 36.0, -55.0, 6.0, 16.0, -14.0, 20.0, 2.0);
            // 2. Top-rear K1 RESET / K2 BOOT / SW1 finger access corridor (+Z)
            rbox(-14.0, 22.0, 6.0, 18.0, 44.0, 74.0, 2.0);
            // 3. microSD card downward extraction corridor (-Z)
            rbox(-45.5, -27.0, 8.0, 12.5, -52.0, -26.0, 1.0);
            // 4. Rear H1 I2C / J6-J8 plug & cable bend corridor (+Y)
            rbox(42.0, 54.0, 17.6, 36.0, -18.0, 22.0, 1.5);
        }
        // 5. Reserved rear accessory bus / isolation / 3.3V power distribution bay
        rbox(-66.0, 66.0, 158.0, 214.0, bay_floor_z + 1.0, 42.0, 4.0);
    }
}

// ============================================================================
// ASSEMBLED POSES
// ============================================================================
pcb_z_knob    = bay_floor_z + mm_carrier_deck_z + 3.22; // 15.42 mm (+0.02 mm seating clearance on 3.2 mm standoffs)
pcb_z_gamepad = bay_floor_z + mm_carrier_deck_z + 3.02; // 15.22 mm (+0.02 mm seating clearance on 3.0 mm standoffs)
pcb_z_com     = bay_floor_z + mm_carrier_deck_z + 3.02; // 15.22 mm (reserved)

module asm_carriers_solid() {
    for (c = knob_centers)
        translate([c[0], c[1], bay_floor_z]) carrier_knob_solid();
    translate([gamepad_center[0], gamepad_center[1], bay_floor_z]) carrier_gamepad_solid();
}

module asm_clips_solid() {
    for (c = knob_centers)
        translate([c[0], c[1], bay_floor_z + mm_clip_z_seated]) modmount_clip_solid();
    translate([gamepad_center[0], gamepad_center[1], bay_floor_z + mm_clip_z_seated]) modmount_clip_solid();
}

// ============================================================================
// EXPORT DISPATCH
// ============================================================================
if (part == "control_tray" || part == "asm_control_tray") {
    control_tray_solid();
} else if (part == "screen_pod") {
    // Print-friendly orientation: front bezel face flat on bed? Or keep screen local
    screen_pod_local();
} else if (part == "asm_screen_pod") {
    screen_to_deck() screen_pod_local();
} else if (part == "carrier_knob") {
    carrier_knob_solid();
} else if (part == "carrier_gamepad") {
    carrier_gamepad_solid();
} else if (part == "modmount_clip") {
    modmount_clip_solid();
} else if (part == "asm_carriers") {
    asm_carriers_solid();
} else if (part == "asm_clips") {
    asm_clips_solid();
} else if (part == "asm_screen_glass") {
    screen_to_deck() ref_waveshare_glass_local();
} else if (part == "asm_screen_active") {
    screen_to_deck() ref_waveshare_active_local();
} else if (part == "asm_screen_rear_module") {
    screen_to_deck() ref_waveshare_rear_local();
} else if (part == "asm_knobs_pcb") {
    for (c = knob_centers)
        translate([c[0], c[1], pcb_z_knob]) ref_abx00107_pcb_local();
} else if (part == "asm_knobs_shafts") {
    for (c = knob_centers)
        translate([c[0], c[1], pcb_z_knob]) ref_abx00107_shaft_local();
} else if (part == "asm_knobs_caps") {
    for (c = knob_centers)
        translate([c[0], c[1], pcb_z_knob]) ref_abx00107_cap_local();
} else if (part == "asm_future_com15168_pcb") {
    translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) ref_com15168_pcb_local();
} else if (part == "asm_future_com15168_env") {
    translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) ref_com15168_reservation_envelope_local();
} else if (part == "asm_service_corridors") {
    service_corridors_asm();
} else if (part == "assembly") {
    color("#343a44") control_tray_solid();
    color("#e87d2e") screen_to_deck() screen_pod_local();
    color("#52606e") asm_carriers_solid();
    color("#d94e4e") asm_clips_solid();
    color("#101418") screen_to_deck() ref_waveshare_glass_local();
    color("#1f2e3a") screen_to_deck() ref_waveshare_active_local();
    color("#1d6b3a") screen_to_deck() ref_waveshare_rear_local();
    color("#0e7a78") for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) ref_abx00107_pcb_local();
    color("#aeb7c2") for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) ref_abx00107_shaft_local();
    color("#2c323b") for (c = knob_centers) translate([c[0], c[1], pcb_z_knob]) ref_abx00107_cap_local();
    color([0.95, 0.55, 0.15, 0.35]) translate([future_joy_center[0], future_joy_center[1], pcb_z_com]) {
        ref_com15168_pcb_local();
        ref_com15168_reservation_envelope_local();
    }
} else {
    assert(false, str("Unknown part: ", part));
}
