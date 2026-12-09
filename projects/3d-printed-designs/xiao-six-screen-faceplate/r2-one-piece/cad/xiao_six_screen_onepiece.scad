// ============================================================================
// xiao_six_screen_onepiece.scad — OpenToy XIAO Six-Screen One-Piece Faceplate (R2)
//
// Owner correction (R2): ONE integral connected printed part. All eight boards
// (six OLEDs + Seeed XIAO ESP32-S3 + SparkFun Qwiic Mux BOB-16784) install into
// bare-PCB seats from the open back with zero screws, zero separate clamps,
// zero spacers, and zero shims.
//
// Conceptual reference & license distinction:
//   - projects/3d-printed-designs/orange-face/README.md (CC BY-SA 3.0) was
//     inspected strictly as a conceptual planar-spring mechanism reference;
//     zero Orange Face code or mesh geometry is copied here.
//   - Newly authored from scratch under CC BY-SA 4.0, reusing verified R1
//     source-qualified board envelopes and display window layout.
//
// Mechanism architecture (post-mechanical-review R2 closure):
//   - Unbroken flat Z = 0.00 mm exterior face (only the 6 beveled windows open
//     to the front; spring relief cavities sit above a solid 1.20 mm front skin).
//   - 15 long-span slender planar XY bridge-spring arms (span 34.2–35.6 mm,
//     t = 0.86 mm 2-wall ribbons with underside Z_cad = 2.20 mm over a 1.00 mm
//     nominal CAD air gap = 5 unextruded 0.20 mm G-code layers Z_gcode = 1.40..2.20 mm,
//     first bridge pass at Layer 12 Z_gcode = 2.40 mm) keep combined fixed-guided
//     bending + axial screening strain <= 1.00% across worst drift-to-wall release
//     and insertion/removal trajectories, and <= 1.17% at the 0.84 mm backstops.
//   - Lip undersides stay strictly >= z_pcb_top_max + 0.06 mm across v <= 0
//     (zero nominal seated deflection and zero max-thickness board collision).
//   - Widened glass/FPC pockets and tightened bare-PCB stops ensure glass never
//     acts as a lateral stop under any permitted rigid-body drift or yaw.
//   - Tilt-relieved XIAO bare-corner toe hoods + rear +X spring provide a
//     densely pose-sampled 13-14.5 deg staged tilt insertion/removal route across
//     [20.85..21.05] x [17.63..17.93] x [1.15..1.36] mm.
// ============================================================================

/* [Export & Regression Hooks] */
part = "faceplate_r2";
// Printable target:
//   "faceplate_r2"       -> print/xiao_six_screen_onepiece.stl (ID: X6F R2, 1 shell)
// Verification / regression hooks (never enabled for print export):
test_disable_lips  = false; // Negative regression: omits retaining lips to verify checker rejects empty pockets
test_collide_glass = false; // Negative regression: intrudes into glass keepout to verify checker rejects collision

/* [Faceplate Envelope (mm) — Snapmaker U1 270x270 mm Bed] */
plate_w          = 172.00;
plate_h          = 204.00;
plate_r          = 14.00;
rim_h            = 16.00;
rim_w            = 2.80;
floor_z          = 2.40;   // Solid interior floor (12 layers @ 0.20 mm)
bezel_skin_z     = 1.40;   // Display-pocket front skin (7 layers @ 0.20 mm -> 2.80 mm front pocket)
win_bevel        = 0.50;
win_corner_r     = 0.50;

/* [Shared Planar XY Bridge-Spring Parameters (mm)] */
spring_skin_z    = 1.20;   // Unbroken solid exterior skin beneath spring relief cavities (6 layers @ 0.20 mm)
spring_beam_z0   = 2.20;   // Bottom bridge plane of planar XY spring arms (1.00 mm = 5-layer air gap above spring_skin_z)
spring_root_r    = 1.20;   // Outward XY root fillet radius at both anchor ends of each bridge beam
spring_slot_back = 0.84;   // Outward flex relief slot width & integral physical over-travel backstop
spring_slot_in   = 0.90;   // Inward relief trench clearance under catch jaw
pcb_seat_z       = 4.20;   // OLED bare-PCB front seating plane (4.20 - 1.40 = 2.80 mm front display pocket)
oled_pcb_t_max   = 1.38;   // Unstressed seated PCB thickness ceiling on OLED bays
lip_clear_z      = 0.06;   // Explicit vertical clearance above z_pcb_top_max before lip projects into v < 0
lip_under_dz     = 0.62;   // Support-free (~45 deg) underside retention shelf rise
lip_land_dz      = 0.28;   // Vertical apex land height
lip_ramp_dz      = 1.25;   // Top push-in camming lead-in ramp height
release_tab_top_z = 10.40; // Accessible finger/fingernail release paddle top Z
backstop_top_z   = 6.35;   // Solid over-travel backstop wall top Z (leaves Z=6.35..10.40 open behind paddle)

/* [Row 1: 2x Large 1.30" SH1106 Eyes — ch0 (+X) & ch5 (-X)] */
lg_offset_x      = 34.00;
lg_row_y         = 71.50;
lg_act_w         = 29.42;
lg_act_h         = 14.70;
lg_win_w         = 30.80;
lg_win_h         = 16.10;
lg_pcb_nom_w     = 35.40;
lg_pcb_nom_h     = 33.50;
lg_pcb_nom_t     = 1.20;
lg_act_off_y     = 2.05;
lg_glass_w       = 34.50;
lg_glass_h       = 23.00;
lg_front_env_max = 1.85;
lg_pad_x_in      = 10.60;   // Clears [-6..+6] header & [-7.5..+7.5] FPC
lg_pad_y_in      = 12.15;   // +0.65 mm Y margin beyond [-11.5..+11.5] glass panel
lg_guide_half_x  = 17.85;   // Bare-corner X guide wall (supports 35.20..35.60 mm candidate PCB width)
lg_rest_half_y   = 16.865;  // Unstressed Y rest plane (supports 33.35..33.65 mm candidate PCB height)
lg_spring_cx     = 13.80;   // Centers Top-Left (-13.8) & Bottom-Right (+13.8) jaws on bare FR-4 corners
lg_spring_span   = 34.60;   // L_free = 32.20 mm; L_eff (excl. 2.20 mm stem & fillets) = 30.00 mm
lg_spring_t      = 0.86;    // 2 continuous 0.43 mm horizontal perimeter walls
lg_jaw_w         = 2.20;
lg_lip_ext       = 0.62;

/* [Row 2: 2x Small 0.96" GME12864-11 Eyes — ch1 (+X) & ch6 (-X)] */
sm_offset_x      = 28.50;
sm_row_y         = 26.50;
sm_act_w         = 21.744;
sm_act_h         = 10.864;
sm_win_w         = 23.10;
sm_win_h         = 12.20;
sm_pcb_nom_w     = 27.50;
sm_pcb_nom_h     = 27.80;
sm_pcb_nom_t     = 1.20;
sm_act_off_y     = 2.10;
sm_glass_w       = 26.70;
sm_glass_h       = 19.26;
sm_front_env_max = 2.45;
sm_pad_x_in      = 7.80;    // Clears [-5..+5] header & [-6.5..+6.5] FPC
sm_pad_y_in      = 10.35;   // +0.72 mm Y margin beyond [-9.63..+9.63] glass (exceeds max 0.23 mm Y drift + yaw!)
sm_guide_half_x  = 14.04;   // Supports full datasheet 27.50 +/- 0.50 mm X width (front glass pocket widened +0.70 mm/side)
sm_rest_half_y   = 14.03;   // Unstressed Y rest plane across full datasheet 27.80 +/- 0.20 mm Y height
sm_spring_cx     = 10.10;   // Centers Top-Left (-10.10) & Bottom-Right (+10.10) jaws on bare FR-4 corners
sm_spring_span   = 35.60;   // L_free = 33.20 mm; L_eff (excl. 2.20 mm stem & fillets) = 31.00 mm
sm_spring_t      = 0.86;
sm_jaw_w         = 2.20;
sm_lip_ext       = 0.66;

/* [Row 3: 2x Mouth 0.91" Hosyond V1.6 / Vendor MC091GW 128x32 — ch4 (+X) & ch2 (-X)] */
mn_offset_x      = 29.00;
mn_row_y         = -12.50;
mn_act_w         = 22.384;
mn_act_h         = 5.584;
mn_win_w         = 23.80;
mn_win_h         = 7.00;
mn_pcb_nom_w     = 38.00;
mn_pcb_nom_h     = 12.00;
mn_pcb_nom_t     = 1.20;
mn_act_off_x     = -0.71;
mn_act_off_y     = 0.78;
mn_glass_w       = 30.00;
mn_glass_h       = 11.50;
mn_front_env_max = 2.15;
mn_ledge1_x0     = -15.25;  // 1.10 mm bare-FR4 silkscreen bridge [-15.25..-14.15] (>=0.38 mm clear of pads & shifted 30.4 mm max glass)
mn_ledge1_x1     = -14.15;
mn_ledge2_x0     = 18.72;   // Outer bare-FR4 tip shelf >= +18.72 (>=0.30 mm clear of shifted +17.45 mm front FPC fold)
mn_glass_pocket_half_y = 6.80; // 13.60 mm central Y glass pocket (gives >= +0.61 mm Y glass clearance across all drift + yaw!)
mn_guide_half_x  = 19.12;   // +/-X end-stop clearance around 38.00 +/- 0.15 mm PCB
mn_rest_half_y   = 6.12;    // Unstressed bare-end Y rest plane across 12.00 +/- 0.15 mm PCB (> 5.10 mm header corridor)
mn_spring_a_x    = -14.70;  // Directly over Ledge 1 bare-FR4 center (x_pcb_nom = -15.41 mm)
mn_spring_b_x    = 19.10;   // Directly over Ledge 2 outer bare-FR4 center (x_pcb_nom = +18.39 mm)
mn_spring_span   = 34.20;   // L_free = 31.80 mm; L_eff (excl. 1.80 mm stem & fillets) = 30.00 mm
mn_spring_t      = 0.86;
mn_jaw_a_w       = 0.92;    // Bare-FR4 jaw width over Ledge 1
mn_jaw_b_w       = 1.05;    // Bare-FR4 jaw width over Ledge 2
mn_lip_ext       = 0.60;

/* [SparkFun BOB-16784 TCA9548A Qwiic Mux — 4 Tapered Pins + 2 Long Planar XY Springs] */
mux_cx           = 0.00;
mux_cy           = -65.40;
mux_pcb_w        = 35.56;
mux_pcb_h        = 54.61;
mux_pcb_t_nom    = 1.60;
mux_pcb_t_max    = 1.72;
mux_seat_z       = 5.40;    // Raises J3 corridor to Z >= 7.05 mm so Z <= 6.75 mm spring anchor passes cleanly underneath!
mux_hole_dx      = 15.24;
mux_hole_dy      = 24.765;
mux_pin_d_base   = 2.92;    // 0.382 mm diametral (+/-0.191 mm radial) clearance inside 4x dia 3.302 mm Mux holes
mux_pin_d_tip    = 2.30;
mux_pin_h        = 1.35;    // Tapered self-centering locating pin height
mux_rest_half_y  = 27.42;   // Unstressed Y rest plane around 54.61 +/- 0.15 mm Mux height
mux_spring_cx    = 14.20;   // Top-Left (-14.20) & Bottom-Right (+14.20) bare PCB flanks, 11 mm clear of J3/J2
mux_spring_span  = 34.40;   // L_free = 32.00 mm; L_eff = 29.80 mm; inner anchor capped at Z = 6.75 mm < 7.05 mm J3 corridor!
mux_spring_t     = 0.86;
mux_jaw_w        = 2.20;
mux_lip_ext      = 0.58;

/* [Seeed Studio XIAO ESP32-S3 — Tilt-Relieved Bare-Corner Toe Hoods + Rear Planar XY Spring] */
xiao_cy          = -70.00;
xiao_usb_edge_x  = -82.85;
xiao_pcb_len     = 20.955;
xiao_pcb_wid     = 17.78;
xiao_pcb_t_nom   = 1.25;
xiao_pcb_t_max   = 1.36;
xiao_seat_z      = 6.20;
xiao_toe_overlap_x = 0.76;  // Bare-corner front toe hoods over X = [-82.85..-82.09] (clear of USB-C, BOOT, RESET)
xiao_toe_clear_z = 7.72;    // Tilt-relieved hood start Z (+0.16 mm above max-T flat top; clears 12-14 deg staged tilt!)
xiao_spring_rest_x = -61.68; // Unstressed +X rest plane (+0.12 mm clear of 21.05 mm max-length XIAO!)
xiao_guide_half_y = 9.01;   // Bare-corner +/-Y lateral stops supporting 17.78 +/- 0.15 mm width
xiao_spring_cy   = -68.20;  // Centered in 9.3 mm bare-FR4 rear zone (clear of RF shield & U.FL)
xiao_spring_span = 34.40;   // L_free = 32.00 mm; L_eff = 29.80 mm
xiao_spring_t    = 0.86;
xiao_jaw_w       = 2.20;
xiao_lip_ext     = 0.60;

$fn = 48;
eps = 0.02;

// ============================================================================
// PARAMETER VALIDATION ASSERTS
// ============================================================================
assert(plate_w <= 250.0 && plate_h <= 250.0, "Plate exceeds Snapmaker U1 270x270 safe zone");
assert(bezel_skin_z >= 1.00, "Display bezel skin too thin (<5 layers @ 0.20 mm)");
assert(spring_skin_z >= 1.00, "Spring front skin too thin (<5 layers @ 0.20 mm)");
assert(spring_beam_z0 - spring_skin_z >= 0.80, "Under-beam air trench < 4 layers (risk of floor fusion)");
assert(pcb_seat_z - bezel_skin_z >= 2.60, "Front display pocket < 2.60 mm (violates GME12864-11 2.45 mm envelope)");
assert(lip_clear_z >= 0.04, "Lip underside vertical clearance above max PCB thickness too small");
assert(mn_ledge1_x1 <= -14.00, "Mouth Ledge 1 encroaches on shifted 30.40 mm max glass keepout");
assert(mn_ledge2_x0 >= 18.45, "Mouth Ledge 2 encroaches on shifted +17.45 mm front hot-bar FPC keepout");
assert(xiao_spring_rest_x >= xiao_usb_edge_x + 21.05 + 0.05, "XIAO rear rest face collides with 21.05 mm max PCB length");
assert(
    part == "faceplate_r2",
    str("Unknown export part target: ", part)
);

// ============================================================================
// 2D / 3D GEOMETRY & MONOLINE MOLDED FONT HELPERS
// ============================================================================
module rrect2d(w, h, r) {
    rc = min(r, min(w, h) / 2 - 0.01);
    if (rc <= 0.02) {
        square([w, h], center = true);
    } else {
        hull() {
            for (sx = [-1, 1], sy = [-1, 1])
                translate([sx * (w / 2 - rc), sy * (h / 2 - rc)])
                    circle(r = rc);
        }
    }
}

module rrect_frustum(w0, h0, r0, w1, h1, r1, z0, z1) {
    hull() {
        translate([0, 0, z0]) linear_extrude(height = 0.01) rrect2d(w0, h0, r0);
        translate([0, 0, z1 - 0.01]) linear_extrude(height = 0.01) rrect2d(w1, h1, r1);
    }
}

module stroke2d(p0, p1, sw) {
    hull() {
        translate(p0) circle(d = sw, $fn = 16);
        translate(p1) circle(d = sw, $fn = 16);
    }
}

function mono_char_w(ch, w, sw) =
    (ch == " ") ? w * 0.46 :
    (ch == "I" || ch == "1") ? max(sw * 1.65, w * 0.68) :
    (ch == "M" || ch == "W") ? w * 1.24 :
    w;

function mono_sum_w(txt, idx, w, sw, gap) =
    (idx >= len(txt)) ? 0 :
    mono_char_w(txt[idx], w, sw) + ((idx + 1 < len(txt)) ? gap : 0) + mono_sum_w(txt, idx + 1, w, sw, gap);

module mono_glyph_2d(ch, w, h, sw) {
    x0 = -w / 2 + sw / 2;
    x1 =  w / 2 - sw / 2;
    xm =  0;
    y0 = -h / 2 + sw / 2;
    y1 =  h / 2 - sw / 2;
    ym =  0;
    sw_d = sw * 0.92;

    if (ch == "0" || ch == "O") {
        stroke2d([x0, y0], [x1, y0], sw); stroke2d([x1, y0], [x1, y1], sw);
        stroke2d([x1, y1], [x0, y1], sw); stroke2d([x0, y1], [x0, y0], sw);
    } else if (ch == "1") {
        stroke2d([xm, y0], [xm, y1], sw);
        stroke2d([xm - 0.32 * w, y1 - 0.20 * h], [xm, y1], sw);
        stroke2d([x0, y0], [x1, y0], sw);
    } else if (ch == "2") {
        stroke2d([x0, y1], [x1, y1], sw); stroke2d([x1, y1], [x1, ym], sw);
        stroke2d([x1, ym], [x0, ym], sw); stroke2d([x0, ym], [x0, y0], sw);
        stroke2d([x0, y0], [x1, y0], sw);
    } else if (ch == "4") {
        stroke2d([x0, y1], [x0, ym], sw); stroke2d([x0, ym], [x1, ym], sw);
        stroke2d([x1, y1], [x1, y0], sw);
    } else if (ch == "5" || ch == "S") {
        stroke2d([x1, y1], [x0, y1], sw); stroke2d([x0, y1], [x0, ym], sw);
        stroke2d([x0, ym], [x1, ym], sw); stroke2d([x1, ym], [x1, y0], sw);
        stroke2d([x1, y0], [x0, y0], sw);
    } else if (ch == "6") {
        stroke2d([x1, y1], [x0, y1], sw); stroke2d([x0, y1], [x0, y0], sw);
        stroke2d([x0, y0], [x1, y0], sw); stroke2d([x1, y0], [x1, ym], sw);
        stroke2d([x1, ym], [x0, ym], sw);
    } else if (ch == "A") {
        stroke2d([x0, y0], [x0, ym + 0.16 * h], sw);
        stroke2d([x1, y0], [x1, ym + 0.16 * h], sw);
        stroke2d([x0, ym + 0.16 * h], [xm, y1], sw);
        stroke2d([x1, ym + 0.16 * h], [xm, y1], sw);
        stroke2d([x0, ym - 0.06 * h], [x1, ym - 0.06 * h], sw);
    } else if (ch == "C") {
        stroke2d([x1, y1], [x0, y1], sw); stroke2d([x0, y1], [x0, y0], sw);
        stroke2d([x0, y0], [x1, y0], sw);
    } else if (ch == "F") {
        stroke2d([x0, y0], [x0, y1], sw); stroke2d([x0, y1], [x1, y1], sw);
        stroke2d([x0, ym], [x1 - 0.15 * (x1 - x0), ym], sw);
    } else if (ch == "H") {
        stroke2d([x0, y0], [x0, y1], sw); stroke2d([x1, y0], [x1, y1], sw);
        stroke2d([x0, ym], [x1, ym], sw);
    } else if (ch == "I") {
        stroke2d([xm, y0], [xm, y1], sw);
        stroke2d([x0, y1], [x1, y1], sw);
        stroke2d([x0, y0], [x1, y0], sw);
    } else if (ch == "M") {
        stroke2d([x0, y0], [x0, y1], sw); stroke2d([x1, y0], [x1, y1], sw);
        stroke2d([x0, y1], [xm, ym + 0.04 * h], sw_d);
        stroke2d([x1, y1], [xm, ym + 0.04 * h], sw_d);
    } else if (ch == "R") {
        stroke2d([x0, y0], [x0, y1], sw); stroke2d([x0, y1], [x1, y1], sw);
        stroke2d([x1, y1], [x1, ym], sw); stroke2d([x1, ym], [x0, ym], sw);
        stroke2d([xm - 0.05 * w, ym], [x1, y0], sw_d);
    } else if (ch == "U") {
        stroke2d([x0, y1], [x0, y0], sw); stroke2d([x0, y0], [x1, y0], sw);
        stroke2d([x1, y0], [x1, y1], sw);
    } else if (ch == "X") {
        stroke2d([x0, y0], [x1, y1], sw_d); stroke2d([x0, y1], [x1, y0], sw_d);
    }
}

module mono_label_2d(txt, cap_h = 3.80, std_w = 2.40, sw = 0.88, gap = 0.52) {
    tot_w = mono_sum_w(txt, 0, std_w, sw, gap);
    for (i = [0 : len(txt) - 1]) {
        ch = txt[i];
        cw = mono_char_w(ch, std_w, sw);
        x_prev = (i == 0) ? 0 : mono_sum_w(txt, 0, std_w, sw, gap) - mono_sum_w(txt, i, std_w, sw, gap);
        cx = -tot_w / 2 + x_prev + cw / 2;
        if (ch != " ")
            translate([cx, 0]) mono_glyph_2d(ch, cw, cap_h, sw);
    }
}

module mono_label_3d(txt, cap_h = 3.80, std_w = 2.40, sw = 0.88, gap = 0.52, h_ext = 0.65) {
    linear_extrude(height = h_ext)
        mono_label_2d(txt, cap_h, std_w, sw, gap);
}

// ============================================================================
// SUPPORT-FREE 45-DEG CABLE TIE-DOWN ARCH
// ============================================================================
module rear_tie_arch_solid(z_base = floor_z - 0.10) {
    translate([0, 0, z_base])
        linear_extrude(height = 3.90)
            rrect2d(9.60, 5.40, 1.40);
}

module rear_tie_arch_tunnel(z_base = floor_z - 0.10) {
    translate([0, 0, z_base])
        rotate([90, 0, 0])
            linear_extrude(height = 8.00, center = true)
                polygon(points = [
                    [-1.95, -0.10],
                    [ 1.95, -0.10],
                    [ 1.95,  0.55],
                    [ 0.00,  2.50],
                    [-1.95,  0.55]
                ]);
}

// ============================================================================
// UNIFIED LONG-SPAN PLANAR XY BRIDGE-SPRING LATCH (SUPPORT-FREE, UNBROKEN Z=0)
// ============================================================================
// Local frame:
//   - u in [-span_L/2 .. +span_L/2]: beam longitudinal axis
//   - v = 0.00: unstressed inner rest face of beam (-v faces PCB edge; +v flexes outward)
//   - Lip underside starts at (v = +0.02, z = z_pcb_top_max + lip_clear_z) and rises
//     outward/upward to (-lip_ext, z + lip_under_dz), guaranteeing Z > z_pcb_top_max + 0.075 mm
//     everywhere in v <= 0 (zero max-thickness PCB interference; closes R2-M2).
//   - Narrow mid-span paddle stem (w_mid = max(jaw_w, 1.80)) preserves long flexing half-spans
//     L_half = (span_L - 2*spring_root_r - w_mid)/2 while flaring at 45 deg above backstop_top_z
//     into a comfortable 4.20 mm wide fingertip/fingernail release tab!
module xy_bridge_snap_housing(span_L, beam_t, z_anc_cap, anchor_w = 1.90, back_w = 1.60) {
    v_back0 = beam_t + spring_slot_back;
    v_back1 = v_back0 + back_w;
    tot_u = span_L + 2 * anchor_w;

    translate([0, 0, spring_skin_z - 0.15])
        linear_extrude(height = z_anc_cap - (spring_skin_z - 0.15)) {
            translate([0, (v_back0 + v_back1) / 2])
                rrect2d(tot_u, back_w, 0.45);
            for (su = [-1, 1])
                translate([su * (span_L / 2 + anchor_w / 2), (0.02 + v_back1) / 2])
                    rrect2d(anchor_w, v_back1 - 0.02, 0.45);
        }
}

module xy_bridge_snap_cavity(span_L, beam_t, slot_in = spring_slot_in) {
    cav_v0 = -slot_in;
    cav_v1 = beam_t + spring_slot_back + 0.02;
    translate([0, (cav_v0 + cav_v1) / 2, spring_skin_z])
        linear_extrude(height = rim_h + 2.00)
            square([span_L + 0.04, cav_v1 - cav_v0], center = true);
}

module xy_bridge_beam_2d(span_L, beam_t, rr) {
    difference() {
        union() {
            translate([0, beam_t / 2])
                square([span_L + 1.70, beam_t], center = true);
            for (su = [-1, 1])
                translate([su * (span_L / 2 + 0.42), (beam_t + rr) / 2])
                    square([2 * rr + 0.85, beam_t + rr], center = true);
        }
        for (su = [-1, 1])
            translate([su * (span_L / 2 - rr), beam_t + rr])
                circle(r = rr, $fn = 32);
    }
}

module xy_bridge_snap_beam(span_L, beam_t, z_pcb_top_max, jaw_w, lip_ext, beam_top_cap = 99.0) {
    eff_lip = test_disable_lips ? 0.00 : lip_ext;
    z_under0 = z_pcb_top_max + lip_clear_z;
    z_beam_top = min(z_under0 + 0.28, beam_top_cap);
    beam_h = z_beam_top - spring_beam_z0;
    rr = spring_root_r;

    stem_w = max(jaw_w, 1.80);
    tab_top_w = 4.20;
    z_stem_base = z_beam_top - 0.45;

    z_lip1 = z_under0 + lip_under_dz;
    z_lip2 = z_lip1 + lip_land_dz;
    z_lip3 = z_lip2 + lip_ramp_dz;
    z_flare0 = max(z_lip3 + 0.12, backstop_top_z + 0.40);
    z_flare1 = z_flare0 + (tab_top_w - stem_w) * 0.55 + 0.35;
    z_tab_top = max(release_tab_top_z, z_flare1 + 0.85);

    union() {
        // 1. Straight 2-wall planar XY bridge beam + outward (+v) root fillets over 1.00 mm air trench
        translate([0, 0, spring_beam_z0])
            linear_extrude(height = beam_h)
                xy_bridge_beam_2d(span_L, beam_t, rr);

        // 2. Mid-span catch lip: strictly v = +0.02 up to z_under0 = z_pcb_top_max + lip_clear_z,
        //    so v <= 0 is 100% above z_pcb_top_max across the entire tolerance range!
        if (eff_lip > 0.01) {
            rotate([90, 0, 90])
                linear_extrude(height = jaw_w, center = true)
                    polygon(points = [
                        [0.02,          z_stem_base],
                        [0.02,          z_under0],
                        [-eff_lip,      z_lip1],
                        [-eff_lip,      z_lip2],
                        [0.14,          z_lip3],
                        [beam_t - 0.06, z_lip3],
                        [beam_t - 0.06, z_stem_base]
                    ]);
        }

        // 3. Narrow mid-span paddle neck (preserves long L_half flex length!) flaring at 45 deg
        //    above backstop_top_z into an ergonomic 4.20 mm x 1.25 mm fingertip release tab!
        hull() {
            translate([0, beam_t * 0.50, (z_stem_base + z_flare0) * 0.5])
                cube([stem_w, beam_t - 0.08, z_flare0 - z_stem_base], center = true);
            translate([0, (0.14 + beam_t - 0.04) * 0.5, z_flare0])
                cube([stem_w, beam_t - 0.18, 0.04], center = true);
        }
        hull() {
            translate([0, (0.14 + beam_t - 0.04) * 0.5, z_flare0])
                cube([stem_w, beam_t - 0.18, 0.04], center = true);
            translate([0, (0.20 + beam_t + 0.58) * 0.5, z_flare1])
                cube([tab_top_w, beam_t + 0.38, 0.04], center = true);
        }
        translate([0, (0.20 + beam_t + 0.58) * 0.5, (z_flare1 + z_tab_top) * 0.5])
            cube([tab_top_w, beam_t + 0.38, z_tab_top - z_flare1], center = true);

        if (test_collide_glass) {
            translate([0, -6.00, bezel_skin_z + 1.20])
                cube([3.00, 3.00, 2.20], center = true);
        }
    }
}

// ============================================================================
// CORNER-PAD EYE BAY (USED FOR BOTH LARGE 1.30" AND SMALL 0.96" BAYS)
// ============================================================================
// Origin at visible active window center (0, 0); PCB center is at (0, -act_off_y).
module eye_bay_housing(act_off_y, pad_x_in, pad_y_in, guide_hx, rest_hy, spr_cx, spr_span, spr_t) {
    z_top_max = pcb_seat_z + oled_pcb_t_max;
    guide_w = 1.65;
    z_anc = max(backstop_top_z, z_top_max + 0.55);

    // 1. Monolithic bay seating slab up to pcb_seat_z (4.20 mm) with outer skirt
    translate([0, -act_off_y, bezel_skin_z - 0.20])
        linear_extrude(height = pcb_seat_z - (bezel_skin_z - 0.20))
            rrect2d(2 * (guide_hx + guide_w + 0.35), 2 * (rest_hy + guide_w + 0.35), 1.60);

    // 2. Bare-corner +/-X & +/-Y lateral guide walls extruded from a single clean 2D union
    translate([0, -act_off_y, pcb_seat_z - 0.20])
        linear_extrude(height = (z_top_max + 0.65) - (pcb_seat_z - 0.20)) {
            for (sx = [-1, 1], sy = [-1, 1]) {
                py0 = pad_y_in + 0.55;
                py_end = ((sx == 1 && sy == 1) || (sx == -1 && sy == -1)) ? (rest_hy + guide_w) : rest_hy;
                translate([sx * (guide_hx + guide_w / 2), sy * (py0 + py_end) / 2])
                    rrect2d(guide_w, py_end - py0, 0.40);
            }
            for (pair = [[1, 1], [-1, -1]]) {
                sx = pair[0];
                sy = pair[1];
                wx0 = max(pad_x_in + 0.65, spr_span / 2 - spr_cx + 2.35);
                wx1 = guide_hx + guide_w;
                translate([sx * (wx0 + wx1) / 2, sy * (rest_hy + guide_w / 2)])
                    rrect2d(wx1 - wx0, guide_w, 0.40);
            }
        }

    // 3. Two diagonally opposing long-span horizontal planar XY bridge-spring housings:
    translate([-spr_cx, -act_off_y + rest_hy, 0])
        xy_bridge_snap_housing(spr_span, spr_t, z_anc);
    translate([ spr_cx, -act_off_y - rest_hy, 0])
        rotate([0, 0, 180])
            xy_bridge_snap_housing(spr_span, spr_t, z_anc);
}

module eye_bay_cuts(win_w, win_h, act_off_y, pad_x_in, pad_y_in, guide_hx, rest_hy, spr_cx, spr_span, spr_t) {
    // 1. 45-deg front window chamfer & visible throat
    rrect_frustum(
        win_w + 2 * win_bevel, win_h + 2 * win_bevel, win_corner_r + win_bevel,
        win_w, win_h, win_corner_r,
        -eps, win_bevel + eps
    );
    translate([0, 0, win_bevel - eps])
        linear_extrude(height = bezel_skin_z - win_bevel + 0.15)
            rrect2d(win_w, win_h, win_corner_r);

    // 2. Central cross-shaped 2.80 mm deep pocket (Z >= bezel_skin_z = 1.40 mm):
    //    - Vertical arm (2*pad_x_in wide) clears header & FPC.
    //    - Horizontal glass arm (2*pad_y_in tall) extends to 2*(guide_hx + 0.70) in X so shifted glass
    //      on minimum-width boards still has >= 0.80 mm X pocket margin while +/-X corner guide walls
    //      (|y| >= pad_y_in + 0.55) sit on 100% solid corner bases!
    translate([0, -act_off_y, bezel_skin_z])
        linear_extrude(height = rim_h + 2.00)
            rrect2d(2 * pad_x_in, 2 * (rest_hy + 0.01), 0.35);
    translate([0, -act_off_y, bezel_skin_z])
        linear_extrude(height = rim_h + 2.00)
            rrect2d(2 * (guide_hx + 0.70), 2 * pad_y_in, 0.70);

    // 3. Spring flex relief cavities (Z >= spring_skin_z = 1.20 mm -> unbroken front skin!)
    translate([-spr_cx, -act_off_y + rest_hy, 0])
        xy_bridge_snap_cavity(spr_span, spr_t, 0.85);
    translate([ spr_cx, -act_off_y - rest_hy, 0])
        rotate([0, 0, 180])
            xy_bridge_snap_cavity(spr_span, spr_t, 0.85);
}

module eye_bay_beams(act_off_y, rest_hy, spr_cx, spr_span, spr_t, jaw_w, lip_ext) {
    z_top_max = pcb_seat_z + oled_pcb_t_max;
    translate([-spr_cx, -act_off_y + rest_hy, 0])
        xy_bridge_snap_beam(spr_span, spr_t, z_top_max, jaw_w, lip_ext);
    translate([ spr_cx, -act_off_y - rest_hy, 0])
        rotate([0, 0, 180])
            xy_bridge_snap_beam(spr_span, spr_t, z_top_max, jaw_w, lip_ext);
}

// ============================================================================
// 0.91" MOUTH BAY (38x12 MM STRIP — BARE-FR4 LEDGES + WIDENED GLASS POCKET)
// ============================================================================
// Origin at visible active window center (0, 0); nominal PCB center is at (-mn_act_off_x, -mn_act_off_y) = (+0.71, -0.78).
module mouth_bay_housing() {
    pcx = -mn_act_off_x;
    pcy = -mn_act_off_y;
    z_top_max = pcb_seat_z + oled_pcb_t_max;
    guide_w = 1.65;
    z_anc = max(backstop_top_z, z_top_max + 0.55);

    // 1. Monolithic bay pad block up to pcb_seat_z (4.20 mm)
    bay_x0 = pcx - mn_guide_half_x - 1.90;
    bay_x1 = pcx + mn_guide_half_x + guide_w + 0.35;
    bay_y0 = pcy - mn_glass_pocket_half_y - 1.25;
    bay_y1 = pcy + mn_glass_pocket_half_y + 1.25;
    translate([(bay_x0 + bay_x1) / 2, (bay_y0 + bay_y1) / 2, bezel_skin_z - 0.20])
        linear_extrude(height = pcb_seat_z - (bezel_skin_z - 0.20))
            rrect2d(bay_x1 - bay_x0, bay_y1 - bay_y0, 1.60);

    // 2. Bare-end +/-X & +/-Y perimeter stops placed STRICTLY OUTSIDE the central glass X interval
    //    [mn_ledge1_x1..mn_ledge2_x0], so the central glass pocket widens cleanly to +/-6.80 mm with zero overhang!
    translate([0, 0, pcb_seat_z - 0.20])
        linear_extrude(height = (z_top_max + 0.65) - (pcb_seat_z - 0.20)) {
            // Right +X end stop + right bare-end +Y guide wall (L-union opposite Spring B)
            translate([pcx + mn_guide_half_x + guide_w / 2, pcy + guide_w / 2])
                rrect2d(guide_w, 2 * mn_rest_half_y + guide_w, 0.40);
            rx0 = mn_ledge2_x0 + 0.16;
            rx1 = pcx + mn_guide_half_x + guide_w;
            translate([(rx0 + rx1) / 2, pcy + mn_rest_half_y + guide_w / 2])
                rrect2d(rx1 - rx0, guide_w, 0.40);

            // Left bare-end -Y guide wall (opposite Spring A; |y - pcy| >= 6.12 > 5.10 header corridor!)
            lx0 = pcx - mn_guide_half_x - 0.30;
            lx1 = mn_ledge1_x1 - 0.16;
            translate([(lx0 + lx1) / 2, pcy - mn_rest_half_y - guide_w / 2])
                rrect2d(lx1 - lx0, guide_w, 0.40);
        }

    // Low -X end stop (Z <= 5.34 mm, staying below the Z >= 5.41 mm rear header plug corridor!)
    translate([pcx - mn_guide_half_x - 0.80, pcy, bezel_skin_z - 0.15])
        linear_extrude(height = 5.34 - (bezel_skin_z - 0.15))
            rrect2d(1.60, 2 * mn_rest_half_y - 0.36, 0.40);

    // 3. Two diagonally opposing 34.2 mm horizontal planar XY bridge-spring housings:
    translate([mn_spring_a_x, pcy + mn_rest_half_y, 0])
        xy_bridge_snap_housing(mn_spring_span, mn_spring_t, z_anc);
    translate([mn_spring_b_x, pcy - mn_rest_half_y, 0])
        rotate([0, 0, 180])
            xy_bridge_snap_housing(mn_spring_span, mn_spring_t, z_anc);
}

module mouth_bay_cuts() {
    pcx = -mn_act_off_x;
    pcy = -mn_act_off_y;
    hdr_trench_h = 2 * mn_rest_half_y - 0.08;
    glass_pocket_h = 2 * mn_glass_pocket_half_y;

    // 1. Exterior 45-deg window bevel & visible throat (23.80 x 7.00 mm)
    rrect_frustum(
        mn_win_w + 2 * win_bevel, mn_win_h + 2 * win_bevel, win_corner_r + win_bevel,
        mn_win_w, mn_win_h, win_corner_r,
        -eps, win_bevel + eps
    );
    translate([0, 0, win_bevel - eps])
        linear_extrude(height = bezel_skin_z - win_bevel + 0.15)
            rrect2d(mn_win_w, mn_win_h, win_corner_r);

    // 2a. Header-end front pin/solder trench (x_win in [pcx - mn_guide_half_x + 0.04 .. mn_ledge1_x0])
    tr_x0 = pcx - mn_guide_half_x + 0.04;
    translate([(tr_x0 + mn_ledge1_x0) / 2, pcy, bezel_skin_z])
        linear_extrude(height = rim_h + 2.00)
            rrect2d(mn_ledge1_x0 - tr_x0, hdr_trench_h, 0.45);

    // 2b. Widened 13.60 mm tall central glass + front hot-bar FPC pocket (x_win in [mn_ledge1_x1 .. mn_ledge2_x0])
    //     Guarantees >= +0.61 mm Y glass margin across all permitted rigid-body translations & yaw rotations!
    translate([(mn_ledge1_x1 + mn_ledge2_x0) / 2, pcy, bezel_skin_z])
        linear_extrude(height = rim_h + 2.00)
            rrect2d(mn_ledge2_x0 - mn_ledge1_x1, glass_pocket_h, 0.55);

    // 3. Spring flex relief cavities (Z >= spring_skin_z = 1.20 mm; slot_in = 0.08 mm keeps Ledge 1/2 intact!)
    translate([mn_spring_a_x, pcy + mn_rest_half_y, 0])
        xy_bridge_snap_cavity(mn_spring_span, mn_spring_t, 0.08);
    translate([mn_spring_b_x, pcy - mn_rest_half_y, 0])
        rotate([0, 0, 180])
            xy_bridge_snap_cavity(mn_spring_span, mn_spring_t, 0.08);
}

module mouth_bay_beams() {
    pcy = -mn_act_off_y;
    z_top_max = pcb_seat_z + oled_pcb_t_max;
    translate([mn_spring_a_x, pcy + mn_rest_half_y, 0])
        xy_bridge_snap_beam(mn_spring_span, mn_spring_t, z_top_max, mn_jaw_a_w, mn_lip_ext);
    translate([mn_spring_b_x, pcy - mn_rest_half_y, 0])
        rotate([0, 0, 180])
            xy_bridge_snap_beam(mn_spring_span, mn_spring_t, z_top_max, mn_jaw_b_w, mn_lip_ext);
}

// ============================================================================
// SPARKFUN BOB-16784 MUX MOUNT (4 TAPERED CORNER PINS + 2 LONG 34.4 MM SPRINGS)
// ============================================================================
module mux_mount_housing() {
    // 1. Four solid corner seating posts (Z = floor_z..mux_seat_z = 5.40 mm) + tapered locating pins
    for (sx = [-1, 1], sy = [-1, 1]) {
        hx = mux_cx + sx * mux_hole_dx;
        hy = mux_cy + sy * mux_hole_dy;
        translate([hx, hy, floor_z - 0.20])
            cylinder(d1 = 7.40, d2 = 6.20, h = mux_seat_z - (floor_z - 0.20), $fn = 36);
        translate([hx, hy, mux_seat_z - 0.05])
            cylinder(d1 = mux_pin_d_base, d2 = mux_pin_d_tip, h = mux_pin_h + 0.05, $fn = 32);
    }

    // 2. Two 34.4 mm horizontal planar XY bridge-spring housings on bare top-left & bottom-right Mux flanks:
    //    Capping housing/anchor height at Z = 6.75 mm keeps the +X anchor of the top-left spring 0.30 mm
    //    BELOW upper MAIN J3's Z >= 7.05 mm plug corridor while the Z=10.4 mm jaw/paddle sits at X=-14.2 mm!
    translate([mux_cx - mux_spring_cx, mux_cy + mux_rest_half_y, 0])
        xy_bridge_snap_housing(mux_spring_span, mux_spring_t, 6.75, 1.90, 1.50);
    translate([mux_cx + mux_spring_cx, mux_cy - mux_rest_half_y, 0])
        rotate([0, 0, 180])
            xy_bridge_snap_housing(mux_spring_span, mux_spring_t, 6.75, 1.90, 1.50);
}

module mux_mount_cuts() {
    translate([mux_cx - mux_spring_cx, mux_cy + mux_rest_half_y, 0])
        xy_bridge_snap_cavity(mux_spring_span, mux_spring_t, 0.85);
    translate([mux_cx + mux_spring_cx, mux_cy - mux_rest_half_y, 0])
        rotate([0, 0, 180])
            xy_bridge_snap_cavity(mux_spring_span, mux_spring_t, 0.85);
}

module mux_mount_beams() {
    z_top_max = mux_seat_z + mux_pcb_t_max;
    translate([mux_cx - mux_spring_cx, mux_cy + mux_rest_half_y, 0])
        xy_bridge_snap_beam(mux_spring_span, mux_spring_t, z_top_max, mux_jaw_w, mux_lip_ext, 6.75);
    translate([mux_cx + mux_spring_cx, mux_cy - mux_rest_half_y, 0])
        rotate([0, 0, 180])
            xy_bridge_snap_beam(mux_spring_span, mux_spring_t, z_top_max, mux_jaw_w, mux_lip_ext, 6.75);
}

// ============================================================================
// SEEED XIAO ESP32-S3 MOUNT (RAILS + TILT-RELIEVED TOE HOODS + 34.4 MM SPRING)
// ============================================================================
module xiao_mount_housing() {
    z_top_max = xiao_seat_z + xiao_pcb_t_max;
    z_anc = max(backstop_top_z, z_top_max + 0.55);

    // 1. Two longitudinal cradle rails at Z = 6.20 mm (starting +0.40 mm inside xiao_usb_edge_x so tilted USB-C shell clears!)
    for (sy = [-1, 1])
        translate([xiao_usb_edge_x + xiao_pcb_len / 2 + 0.15, xiao_cy + sy * 4.10, floor_z - 0.25])
            linear_extrude(height = xiao_seat_z - (floor_z - 0.25))
                rrect2d(xiao_pcb_len - 0.50, 1.80, 0.45);

    // 2. -X USB-end shoulder stops + tilt-relieved bare-corner 45-deg front toe hoods + +/-Y lateral stops:
    //    Above Z = 6.85 mm, the inner face relieves -0.35 mm toward -X before overhanging +0.60 mm at Z >= 7.72 mm,
    //    allowing a 12-14 deg rear-up tilted XIAO (up to 21.05 x 1.36 mm) to tuck cleanly under the hoods!
    for (sy = [-1, 1]) {
        y_hood_c = xiao_cy + sy * 7.60;
        translate([xiao_usb_edge_x, y_hood_c, 0])
            rotate([90, 0, 0])
                linear_extrude(height = 1.12, center = true)
                    polygon(points = [
                        [-1.60,              floor_z - 0.20],
                        [ 0.85,              floor_z - 0.20],
                        [ 0.85,              xiao_seat_z],
                        [ 0.00,              xiao_seat_z],
                        [ 0.00,              xiao_seat_z + 0.24],
                        [-0.38,              xiao_seat_z + 0.62],
                        [-0.38,              xiao_toe_clear_z],
                        [ xiao_toe_overlap_x, xiao_toe_clear_z + 0.95],
                        [ xiao_toe_overlap_x, xiao_toe_clear_z + 1.25],
                        [-0.25,              xiao_toe_clear_z + 2.25],
                        [-1.60,              xiao_toe_clear_z + 2.25]
                    ]);

        // +/-Y lateral guide stops at USB end & rear end (supporting 17.78 +/- 0.15 mm width)
        translate([xiao_usb_edge_x + 1.10, xiao_cy + sy * (xiao_guide_half_y + 0.75), floor_z - 0.20])
            linear_extrude(height = (z_top_max + 0.45) - (floor_z - 0.20))
                rrect2d(2.20, 1.50, 0.40);
        translate([xiao_usb_edge_x + xiao_pcb_len - 1.65, xiao_cy + sy * (xiao_guide_half_y + 0.75), floor_z - 0.20])
            linear_extrude(height = (z_top_max + 0.45) - (floor_z - 0.20))
                rrect2d(2.30, 1.50, 0.40);
    }

    // 3. +X rear-end 34.4 mm vertical planar XY bridge-spring housing (rotated -90 deg so +v flexes +X outward!)
    translate([xiao_spring_rest_x, xiao_spring_cy, 0])
        rotate([0, 0, -90])
            xy_bridge_snap_housing(xiao_spring_span, xiao_spring_t, z_anc);
}

module xiao_mount_cuts() {
    translate([xiao_spring_rest_x, xiao_spring_cy, 0])
        rotate([0, 0, -90])
            xy_bridge_snap_cavity(xiao_spring_span, xiao_spring_t, 0.90);
}

module xiao_mount_beams() {
    z_top_max = xiao_seat_z + xiao_pcb_t_max;
    translate([xiao_spring_rest_x, xiao_spring_cy, 0])
        rotate([0, 0, -90])
            xy_bridge_snap_beam(xiao_spring_span, xiao_spring_t, z_top_max, xiao_jaw_w, xiao_lip_ext);
}

// ============================================================================
// COMPLETE ONE-PIECE SIX-SCREEN FACEPLATE ("faceplate_r2" -> ID: X6F R2)
// ============================================================================
module xiao_six_screen_onepiece() {
    lg_xs = [lg_offset_x, -lg_offset_x]; // ch0 (LEFT, +X), ch5 (RIGHT, -X)
    sm_xs = [sm_offset_x, -sm_offset_x]; // ch1 (FOURTH, +X), ch6 (FIFTH, -X)
    mn_xs = [mn_offset_x, -mn_offset_x]; // ch4 (MOUTH1, +X), ch2 (MOUTH2, -X)

    // 9 integral 45-deg cable strain-relief arches (all >3 mm clear of long-span spring housings & corridors)
    tie_arches = [
        [ 75.50,  50.00, 90],
        [-75.50,  50.00, 90],
        [  7.20,  50.50,  0],
        [ 75.50,   6.00, 90],
        [-75.50,   6.00, 90],
        [ 46.00, -44.00, 90],
        [-44.00, -44.00, 90],
        [-40.00, -89.00,  0],
        [ 54.00, -89.00,  0]
    ];

    union() {
        difference() {
            union() {
                // 1. Base rounded sheet + open-back protective perimeter rim
                difference() {
                    linear_extrude(height = rim_h)
                        rrect2d(plate_w, plate_h, plate_r);
                    translate([0, 0, floor_z])
                        linear_extrude(height = rim_h + 1.00)
                            rrect2d(plate_w - 2 * rim_w, plate_h - 2 * rim_w, plate_r - rim_w);
                }

                // 2a. Row 1: 2x Large 1.30" SH1106 housings (ch0, ch5)
                for (bx = lg_xs)
                    translate([bx, lg_row_y, 0])
                        eye_bay_housing(
                            lg_act_off_y, lg_pad_x_in, lg_pad_y_in,
                            lg_guide_half_x, lg_rest_half_y,
                            lg_spring_cx, lg_spring_span, lg_spring_t
                        );

                // 2b. Row 2: 2x Small 0.96" GME12864-11 housings (ch1, ch6)
                for (bx = sm_xs)
                    translate([bx, sm_row_y, 0])
                        eye_bay_housing(
                            sm_act_off_y, sm_pad_x_in, sm_pad_y_in,
                            sm_guide_half_x, sm_rest_half_y,
                            sm_spring_cx, sm_spring_span, sm_spring_t
                        );

                // 2c. Row 3: 2x Mouth 0.91" Hosyond V1.6 / MC091GW housings (ch4, ch2)
                for (bx = mn_xs)
                    translate([bx, mn_row_y, 0])
                        mouth_bay_housing();

                // 3. SparkFun BOB-16784 Mux corner pin posts & 32.4 mm planar XY spring housings
                mux_mount_housing();

                // 4. Seeed Studio XIAO ESP32-S3 cradle rails, tilt-relieved toe hoods & rear 32.4 mm spring housing
                xiao_mount_housing();

                // 5. Integral 45-deg cable strain-relief arches
                for (a = tie_arches)
                    translate([a[0], a[1], 0]) rotate([0, 0, a[2]]) rear_tie_arch_solid(floor_z - 0.10);

                // 6. Non-mating rear floor molded part ID (X6F R2) & channel map labels (Z = 2.40..3.00 mm)
                translate([ lg_offset_x, 95.20, floor_z - 0.05])
                    mono_label_3d("CH0", cap_h = 3.40, std_w = 2.25, sw = 0.88, gap = 0.50, h_ext = 0.65);
                translate([-lg_offset_x, 95.20, floor_z - 0.05])
                    mono_label_3d("CH5", cap_h = 3.40, std_w = 2.25, sw = 0.88, gap = 0.50, h_ext = 0.65);
                translate([ 0.00, 24.40, floor_z - 0.05])
                    mono_label_3d("CH6 CH1", cap_h = 3.20, std_w = 2.00, sw = 0.86, gap = 0.42, h_ext = 0.65);
                translate([ 72.00, -13.28, floor_z - 0.05])
                    mono_label_3d("CH4", cap_h = 3.40, std_w = 2.25, sw = 0.88, gap = 0.50, h_ext = 0.65);
                translate([-72.00, -13.28, floor_z - 0.05])
                    mono_label_3d("CH2", cap_h = 3.40, std_w = 2.25, sw = 0.88, gap = 0.50, h_ext = 0.65);
                translate([ 0.00, mux_cy, floor_z - 0.05])
                    mono_label_3d("MUX", cap_h = 4.20, std_w = 2.65, sw = 0.90, gap = 0.58, h_ext = 0.65);
                translate([-72.00, -42.00, floor_z - 0.05])
                    mono_label_3d("XIAO", cap_h = 4.20, std_w = 2.65, sw = 0.90, gap = 0.58, h_ext = 0.65);
                translate([ 56.00, -66.00, floor_z - 0.05])
                    mono_label_3d("X6F R2", cap_h = 4.20, std_w = 2.65, sw = 0.90, gap = 0.58, h_ext = 0.65);
            }

            // --- SUBTRACTIVE WINDOW, POCKET, SPRING CAVITY & PORT CUTS ---
            for (bx = lg_xs)
                translate([bx, lg_row_y, 0])
                    eye_bay_cuts(
                        lg_win_w, lg_win_h, lg_act_off_y, lg_pad_x_in, lg_pad_y_in,
                        lg_guide_half_x, lg_rest_half_y, lg_spring_cx, lg_spring_span, lg_spring_t
                    );
            for (bx = sm_xs)
                translate([bx, sm_row_y, 0])
                    eye_bay_cuts(
                        sm_win_w, sm_win_h, sm_act_off_y, sm_pad_x_in, sm_pad_y_in,
                        sm_guide_half_x, sm_rest_half_y, sm_spring_cx, sm_spring_span, sm_spring_t
                    );
            for (bx = mn_xs)
                translate([bx, mn_row_y, 0])
                    mouth_bay_cuts();

            mux_mount_cuts();
            xiao_mount_cuts();

            // Open-top USB-C U-channel in -X rim (Z = 4.40..16.0 mm -> unbroken front!)
            translate([-plate_w / 2 + rim_w / 2, xiao_cy, 5.60 + 6.00])
                cube([rim_w + 4.00, 10.80, 12.00], center = true);
            translate([-plate_w / 2 + 1.10, xiao_cy, 4.40 + 6.50])
                cube([2.40, 15.60, 13.00], center = true);

            // Two smooth rear-rim Qwiic cable exit notches (Z = 10.50..16.5 mm -> unbroken front!)
            translate([52.00, -plate_h / 2 + rim_w / 2, 10.50 + 4.00])
                cube([9.00, rim_w + 3.00, 8.00], center = true);
            translate([plate_w / 2 - rim_w / 2, -70.00, 10.50 + 4.00])
                cube([rim_w + 3.00, 9.00, 8.00], center = true);

            for (a = tie_arches)
                translate([a[0], a[1], 0]) rotate([0, 0, a[2]]) rear_tie_arch_tunnel(floor_z - 0.10);
        }

        // --- MONOLITHICALLY FUSED PLANAR XY BRIDGE BEAMS, ROOT FILLETS, LIPS & RELEASE PADDLES ---
        for (bx = lg_xs)
            translate([bx, lg_row_y, 0])
                eye_bay_beams(lg_act_off_y, lg_rest_half_y, lg_spring_cx, lg_spring_span, lg_spring_t, lg_jaw_w, lg_lip_ext);
        for (bx = sm_xs)
            translate([bx, sm_row_y, 0])
                eye_bay_beams(sm_act_off_y, sm_rest_half_y, sm_spring_cx, sm_spring_span, sm_spring_t, sm_jaw_w, sm_lip_ext);
        for (bx = mn_xs)
            translate([bx, mn_row_y, 0])
                mouth_bay_beams();

        mux_mount_beams();
        xiao_mount_beams();
    }
}

if (part == "faceplate_r2") {
    xiao_six_screen_onepiece();
}
