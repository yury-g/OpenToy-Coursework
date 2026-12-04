// ============================================================================
// xiao_five_eye_faceplate.scad — OpenToy XIAO 5-Eye Open-Back Faceplate (R1)
//
// Concept reference: projects/3d-printed-designs/orange-face/README.md
//   (flat rounded exterior at Z=0, open back, rear board loading, clean visible
//   windows; all geometry here is newly authored for the XIAO 5-eye rig).
//
// Hardware topology (all OLEDs 0x3C behind SparkFun TCA9548A Qwiic Mux BOB-16784):
//   - Upper large row (viewer left -> right):
//       ch0 (LEFT, 1.30" SH1106) | ch7 (THIRD, 1.30" SH1106) | ch5 (RIGHT, 1.30" SH1106)
//   - Lower small row (viewer left -> right):
//       ch1 (FOURTH, 0.96" GME12864-11) | ch6 (FIFTH, 0.96" GME12864-11)
//   - Rear lower deck:
//       SparkFun BOB-16784 TCA9548A Qwiic Mux (upper MAIN J3 active; lower MAIN J2
//       blocked in-place by bottom rim) + Seeed Studio XIAO ESP32-S3 with perimeter
//       USB-C U-port, 45-deg strain-relief arches, and captive strap tunnels.
//
// Coordinate convention (print-bed right-handed mm):
//   - Z = 0.00 mm : Flat exterior front face on build plate (no front text).
//   - +Z          : Open rear interior (rim height = 16.00 mm).
//   - +Y / -Y     : Top edge / flat bottom desk-resting edge.
//   - Viewing the exterior front upright (+Y up) rotates 180 deg about Y:
//     viewer LEFT = +X_print, viewer RIGHT = -X_print.
//
// License: CC BY-SA 4.0 (OpenToy coursework mechanical candidate)
// Units:   millimeters (mm)
// ============================================================================

/* [Export Target] */
part = "faceplate";
// Printable targets (all oriented flat on Z=0, zero supports required):
//   "faceplate"        -> print/xiao_five_eye_faceplate.stl      (ID: X5F R1)
//   "coupon_dual_eye"  -> print/fit_coupon_dual_eye.stl          (ID: CPN R1)
//   "clamp_large_oled" -> print/clamp_large_oled.stl             (ID: CLG1)
//   "clamp_small_oled" -> print/clamp_small_oled.stl             (ID: CSM1)
//   "clamp_xiao"       -> print/clamp_xiao.stl                   (ID: CXO1)
//   "spacer_mux_2p6"   -> print/spacer_mux_2p6mm.stl             (ID: MW1)
//   "shim_0p4"         -> print/shim_corner_0p4mm.stl            (ID: S04)
//   "shim_0p8"         -> print/shim_corner_0p8mm.stl            (ID: S08)
//   "shim_custom"      -> custom thickness shim via `-D custom_shim_t=<mm>`
// Reference / interactive OpenSCAD preview targets (non-printed):
//   "ref_oled_large", "ref_oled_small", "ref_mux", "ref_xiao", "assembly_preview"

/* [Faceplate Envelope (mm) — Fits Bambu A1 mini 180x180 & Snapmaker U1 270x270] */
plate_w          = 168.00; // X_print in [-84.0, +84.0] -> 6.0 mm margin per side on 180 mm bed
plate_h          = 157.00; // Y_print in [-78.5, +78.5] -> 11.5 mm margin per side on 180 mm bed
plate_r          = 14.00;  // Exterior rounded sheet corner radius
rim_h            = 16.00;  // Protective open-back rim height (Z = 0..16.0 mm)
rim_w            = 2.80;   // Perimeter rim thickness
floor_z          = 2.00;   // General solid rear floor thickness (10 layers @ 0.20 mm)
bezel_skin_z     = 1.40;   // Display-pocket front floor thickness (7 layers @ 0.20 mm)
win_bevel        = 0.50;   // 45-deg front window chamfer (Z = 0..0.50 mm)
win_corner_r     = 0.50;   // Rounded visible window corners (clears active corners across +/-0.50 XY)

/* [Display Row Window Centers (Print Coordinates, mm)] */
// Viewer LEFT = +X_print, Viewer CENTER = 0, Viewer RIGHT = -X_print
lg_pitch_x       = 52.00;  // ch0 (+52), ch7 (0), ch5 (-52)
lg_row_y         = 47.00;  // Upper row active-window center Y
sm_offset_x      = 28.20;  // ch1 (+28.2), ch6 (-28.2) -> leaves 7.80 mm central J3 Qwiic aisle!
sm_row_y         = 6.80;   // Lower eye row active-window center Y

/* [Large 1.30" SH1106 Candidate & Adjustable Bay Parameters (mm)] */
// Candidate ref: LCDWiki MC130GX / OLED130W (35.40 W x 33.50 H, active 29.42 x 14.70, +2.05 Y offset).
// Exact physical SKU is unknown; measure actual module on CPN R1 coupon before tightening.
lg_act_w         = 29.42;
lg_act_h         = 14.70;
lg_win_w         = 30.80;  // Inside 31.42 x 16.70 viewing area; +0.69/+0.70 mm/side around active pixels
lg_win_h         = 16.10;
lg_pcb_nom_w     = 35.40;
lg_pcb_nom_h     = 33.50;
lg_pcb_nom_t     = 1.20;
lg_act_off_y     = 2.05;   // Candidate active center +2.05 mm toward top header relative to PCB center
lg_glass_w       = 34.50;  // Candidate glass panel 34.50 x 23.00 x 1.40 mm (OLED130W spec p.5)
lg_glass_h       = 23.00;
lg_front_env_max = 1.85;   // Candidate panel 1.50 max + 0.20 polarizer + 0.15 tape (OLED130W p.5)
lg_bay_w         = 38.40;  // Centered pocket width; coupled +/-0.50 mm XY alignment checked on candidate
lg_bay_y_top     = 17.20;  // Bay top relative to window center (nominal PCB top = +14.70)
lg_bay_y_bot     = -21.20; // Bay bottom relative to window center (nominal PCB bot = -18.80)
lg_pad_x_in      = 10.50;  // Clears top 4-pin header (|x|<=6.0) and bottom 14 mm FPC (|x|<=7.5)
lg_pad_y_top0    = 10.80;  // Clears candidate glass top (+9.45) by 1.35 mm (0.85 mm @ +0.50 Y shift)
lg_pad_y_bot1    = -14.80; // Clears candidate glass bot (-13.55) by 1.25 mm (0.75 mm @ -0.50 Y shift)
lg_boss_dx       = 22.40;  // Boss X offset from bay center
lg_boss_stag_y   = 6.20;   // Staggered boss Y offset from bay Y-midpoint (-2.00 mm)

/* [Small 0.96" GME12864-11 Verified & Adjustable Bay Parameters (mm)] */
// Verified ref: GoldenMorning GME12864-11 p.4-5 (27.50+/-0.5 W x 27.80+/-0.2 H, PCB 1.20, max 3.50 total)
sm_act_w         = 21.744;
sm_act_h         = 10.864;
sm_win_w         = 23.10;  // Inside 23.744 x 12.864 viewing area; +0.678/+0.668 mm/side around active pixels
sm_win_h         = 12.20;
sm_pcb_nom_w     = 27.50;
sm_pcb_nom_h     = 27.80;
sm_pcb_nom_t     = 1.20;
sm_act_off_y     = 2.10;   // Active top 6.370 mm from PCB top -> center +2.098 mm above PCB center
sm_glass_w       = 26.70;  // Glass panel 26.70 x 19.26 mm (GME12864-11 p.5)
sm_glass_h       = 19.26;
sm_front_env_max = 2.45;   // Conservative front protrusion: 3.50 max total - 1.05 min PCB (2.30 @ 1.20 nom)
sm_bay_w         = 30.80;  // Clears 28.00 max PCB + +/-0.50 mm X alignment with >=0.90 mm side margin
sm_bay_y_top     = 13.80;  // Nominal PCB top = +11.80
sm_bay_y_bot     = -17.80; // Nominal PCB bot = -16.00
sm_pad_x_in      = 7.80;   // Clears top 4-pin header (|x|<=5.0) and bottom FPC cutout (|x|<=6.5)
sm_pad_y_top0    = 8.75;   // Clears glass top (+7.53) by 1.22 mm (0.72 mm @ +0.50 Y shift)
sm_pad_y_bot1    = -12.95; // Clears glass bot (-11.73) by 1.22 mm (0.72 mm @ -0.50 Y shift)
sm_boss_dx       = 19.20;  // Boss X offset from bay center
sm_boss_stag_y   = 4.40;   // Staggered boss Y offset from bay Y-midpoint (-2.05 mm)

/* [Shared Z-Datum, Fastener & Discrete Stack Parameters (mm)] */
pcb_seat_z       = 4.20;   // Bare-PCB corner seat -> 4.20 - 1.40 = 2.80 mm front pocket depth!
oled_boss_z      = 6.60;   // OLED M3 clamp boss top (6.60 - 1.20 jaw = 5.40 = 4.20 + 1.20 nom PCB!)
mux_boss_z       = 6.00;   // SparkFun Mux M3 standoff seat (6.00 + 1.60 PCB + 2.60 MW1 = 10.20 mm!)
boss_od_base     = 7.40;
boss_od_top      = 7.00;
m3_tap_d         = 2.82;   // Self-threading M3 pilot bore (4 walls = >=1.68 mm solid perimeter)
m3_clear_d       = 3.40;   // M3 clearance slot/hole width in clamps, MW1 spacer & forked shims
boss_blind_z     = 1.60;   // Solid front floor under blind bores (stop rule: tip_z must stay >= 2.20 mm!)
clamp_tab_t      = 4.20;   // Clamp mounting-tab thickness (M3x8 gives 3.80..3.00 mm bite for b=0..0.8 mm)
clamp_jaw_drop   = 1.20;   // Corner foot drop below boss; flat stack requires boss_shim - seat_shim = t_pcb - 1.20
clamp_slot_trv   = 3.00;   // Radial slot travel per clamp (+/-1.50 mm/side)
custom_shim_t    = 0.60;   // Used only when part == "shim_custom" for non-standard measured PCBs

/* [SparkFun BOB-16784 TCA9548A Mux & Seeed XIAO ESP32-S3 Parameters (mm)] */
mux_cx           = 0.00;
mux_cy           = -43.80; // Places lower holes at Y=-68.565 (7.135 mm clear of -75.70 inner bottom rim!)
mux_pcb_w        = 35.56;  // Verified Qwiic_Mux.brd: 35.56 x 54.61 x 1.60 mm
mux_pcb_h        = 54.61;
mux_hole_dx      = 15.24;  // 30.48 mm X hole pitch
mux_hole_dy      = 24.765; // 49.53 mm Y hole pitch
mux_spacer_t     = 2.60;   // Dedicated MW1 spacer thickness required with M3x8 on 6.00 mm Mux posts

xiao_cy          = -48.00;
xiao_usb_edge_x  = -80.85; // Bare-PCB USB-end stop X (non-coplanar with -81.20 inner rim)
xiao_pcb_len     = 20.96;  // Verified xiao-esp32s3-base-v3.step Solid 36: 20.955 x 17.780 x 1.250 mm
xiao_pcb_wid     = 17.78;
xiao_pcb_t       = 1.25;
xiao_seat_z      = 6.20;   // Leaves 4.20 mm deep solder-pin trenches under both 2.54 mm header rows
xiao_boss_x      = -53.15; // Slotted rear end-clamp boss X
xiao_boss_y      = -46.50; // Offset +1.5 mm in Y to clamp bare FR-4 clear of U.FL (dy=-6.28..-3.18)

/* [First-Fit Dual-Eye Coupon Parameters (mm)] */
cpn_w            = 114.00;
cpn_h            = 66.00;
cpn_r            = 8.00;
cpn_rim_h        = 10.00;
cpn_lg_x         = -24.00;
cpn_sm_x         = 27.00;
cpn_bay_y        = 4.50;

/* [Tolerance / Verification Override Hooks] */
ref_var_w        = 0.00;
ref_var_h        = 0.00;
ref_var_t        = 0.00;

$fn = 48;
eps = 0.02;

// ============================================================================
// PARAMETER VALIDATION ASSERTS
// ============================================================================
valid_parts = [
    "faceplate", "coupon_dual_eye",
    "clamp_large_oled", "clamp_small_oled", "clamp_xiao", "spacer_mux_2p6",
    "shim_0p4", "shim_0p8", "shim_custom",
    "ref_oled_large", "ref_oled_small", "ref_mux", "ref_xiao", "assembly_preview"
];
assert(len([for (p = valid_parts) if (p == part) p]) == 1, str("Unknown part target: ", part));
assert(plate_w <= 176.0 && plate_h <= 176.0, "Faceplate exceeds Bambu A1 mini 180x180 mm safe bed envelope");
assert(bezel_skin_z >= 1.00 && floor_z >= 1.60, "Front skin or floor too thin for face-down FDM printing");
assert(boss_blind_z >= 1.40, "M3 blind floor must stay >= 1.40 mm");
assert(pcb_seat_z - bezel_skin_z >= sm_front_env_max + 0.30, "Insufficient pocket depth for GME12864-11 max 3.50 mm envelope");
assert(abs((oled_boss_z - clamp_jaw_drop) - (pcb_seat_z + sm_pcb_nom_t)) < 0.001, "OLED boss/jaw Z mismatch at nominal 1.20 mm PCB");
assert(lg_pad_y_top0 >= (lg_glass_h / 2 - lg_act_off_y) + 0.80, "Large top corner pad encroaches on glass keepout");
assert(sm_pad_y_top0 >= (sm_glass_h / 2 - sm_act_off_y) + 0.80, "Small top corner pad encroaches on glass keepout");
assert(clamp_slot_trv >= 2.00 && clamp_slot_trv <= 5.00, "clamp_slot_trv out of bounded adjustment range");
assert(custom_shim_t >= 0.20 && custom_shim_t <= 1.60, "custom_shim_t must lie in [0.20, 1.60] mm");

// ============================================================================
// DETERMINISTIC OS-INDEPENDENT MONOLINE BLOCK-STROKE LETTERING
// ============================================================================
// Nominal orthogonal bar stroke widths are 0.66 mm on compact clamp spines
// (CLG1/CSM1, preserving open G/S counters) and 0.86-0.90 mm on larger parts;
// diagonal strokes in M/W/N/R/X scale by 0.92 (minimum geometric stroke bound
// 0.66 * 0.92 = 0.607 mm on CSM1 'M', 0.791 mm on 0.86 mm labels).
// Stroke dimensions alone do not guarantee slicer survival or printed legibility:
// slice_verify.py verifies per-character extruded toolpaths in both slicers.

module bar2d(x0, y0, x1, y1) {
    if (x1 > x0 && y1 > y0)
        translate([x0, y0]) square([x1 - x0, y1 - y0]);
}

module dseg2d(x0, y0, x1, y1, d) {
    hull() {
        translate([x0, y0]) circle(d = d, $fn = 20);
        translate([x1, y1]) circle(d = d, $fn = 20);
    }
}

function mono_char_w(ch, w, sw) =
    (ch == " ") ? w * 0.46 :
    (ch == "I" || ch == "1") ? max(sw * 1.65, w * 0.68) :
    (ch == "M" || ch == "W") ? w * 1.24 :
    w;

function mono_str_w(txt, idx, w, sw, gap) =
    (idx >= len(txt)) ? 0.0 :
    mono_char_w(txt[idx], w, sw) +
    ((idx + 1 < len(txt)) ? (gap + mono_str_w(txt, idx + 1, w, sw, gap)) : 0.0);

function mono_off_x(txt, target, w, sw, gap, cur = 0) =
    (cur >= target) ? 0.0 :
    mono_char_w(txt[cur], w, sw) + gap + mono_off_x(txt, target, w, sw, gap, cur + 1);

module mono_glyph_2d(ch, w, h, sw) {
    ym = (h - sw) / 2.0;
    yt = h - sw;
    xr = w - sw;

    if (ch == " ") {
    } else if (ch == "A") {
        bar2d(0, 0, sw, h); bar2d(xr, 0, w, h); bar2d(0, yt, w, h); bar2d(0, ym * 0.88, w, ym * 0.88 + sw);
    } else if (ch == "C") {
        bar2d(0, 0, sw, h); bar2d(0, yt, w, h); bar2d(0, 0, w, sw);
    } else if (ch == "F") {
        bar2d(0, 0, sw, h); bar2d(0, yt, w, h); bar2d(0, ym, w - sw * 0.25, ym + sw);
    } else if (ch == "G") {
        bar2d(0, 0, sw, h); bar2d(0, yt, w, h); bar2d(0, 0, w, sw);
        bar2d(xr, 0, w, ym + sw); bar2d(w * 0.44, ym, w, ym + sw);
    } else if (ch == "H") {
        bar2d(0, 0, sw, h); bar2d(xr, 0, w, h); bar2d(0, ym, w, ym + sw);
    } else if (ch == "I") {
        bar2d((w - sw) / 2, 0, (w + sw) / 2, h); bar2d(0, yt, w, h); bar2d(0, 0, w, sw);
    } else if (ch == "L") {
        bar2d(0, 0, sw, h); bar2d(0, 0, w, sw);
    } else if (ch == "M") {
        bar2d(0, 0, sw, h); bar2d(xr, 0, w, h);
        dseg2d(sw * 0.55, h - sw * 0.50, w / 2, ym + sw * 0.30, sw * 0.92);
        dseg2d(w - sw * 0.55, h - sw * 0.50, w / 2, ym + sw * 0.30, sw * 0.92);
    } else if (ch == "W") {
        bar2d(0, 0, sw, h); bar2d(xr, 0, w, h);
        dseg2d(sw * 0.55, sw * 0.50, w / 2, ym + sw * 0.70, sw * 0.92);
        dseg2d(w - sw * 0.55, sw * 0.50, w / 2, ym + sw * 0.70, sw * 0.92);
    } else if (ch == "N") {
        bar2d(0, 0, sw, h); bar2d(xr, 0, w, h);
        dseg2d(sw * 0.55, h - sw * 0.50, w - sw * 0.55, sw * 0.50, sw * 0.92);
    } else if (ch == "O" || ch == "0") {
        bar2d(0, 0, sw, h); bar2d(xr, 0, w, h); bar2d(0, yt, w, h); bar2d(0, 0, w, sw);
    } else if (ch == "P") {
        bar2d(0, 0, sw, h); bar2d(0, yt, w, h); bar2d(0, ym, w, ym + sw); bar2d(xr, ym, w, h);
    } else if (ch == "R") {
        bar2d(0, 0, sw, h); bar2d(0, yt, w, h); bar2d(0, ym, w, ym + sw); bar2d(xr, ym, w, h);
        dseg2d(w * 0.48, ym + sw * 0.40, w - sw * 0.48, sw * 0.48, sw * 0.92);
    } else if (ch == "S" || ch == "5") {
        bar2d(0, yt, w, h); bar2d(0, ym, w, ym + sw); bar2d(0, 0, w, sw);
        bar2d(0, ym, sw, h); bar2d(xr, 0, w, ym + sw);
    } else if (ch == "U") {
        bar2d(0, 0, sw, h); bar2d(xr, 0, w, h); bar2d(0, 0, w, sw);
    } else if (ch == "X") {
        dseg2d(sw * 0.50, sw * 0.50, w - sw * 0.50, h - sw * 0.50, sw * 0.92);
        dseg2d(sw * 0.50, h - sw * 0.50, w - sw * 0.50, sw * 0.50, sw * 0.92);
    } else if (ch == "1") {
        bar2d((w - sw) / 2, 0, (w + sw) / 2, h);
        bar2d(0, 0, w, sw);
        bar2d(sw * 0.15, h - sw * 1.65, (w + sw) / 2, h);
    } else if (ch == "4") {
        bar2d(0, ym, sw, h); bar2d(xr, 0, w, h); bar2d(0, ym, w, ym + sw);
    } else if (ch == "6") {
        bar2d(0, 0, sw, h); bar2d(0, yt, w, h); bar2d(0, ym, w, ym + sw);
        bar2d(0, 0, w, sw); bar2d(xr, 0, w, ym + sw);
    } else if (ch == "7") {
        bar2d(0, yt, w, h); bar2d(xr, 0, w, h);
    } else if (ch == "8") {
        bar2d(0, 0, sw, h); bar2d(xr, 0, w, h);
        bar2d(0, yt, w, h); bar2d(0, ym, w, ym + sw); bar2d(0, 0, w, sw);
    } else {
        bar2d(0, 0, w, h);
    }
}

module mono_label_3d(txt, cap_h = 3.80, std_w = 2.45, sw = 0.88, gap = 0.55, h_ext = 0.60) {
    tot_w = mono_str_w(txt, 0, std_w, sw, gap);
    linear_extrude(height = h_ext)
        translate([-tot_w / 2, -cap_h / 2])
            for (i = [0 : len(txt) - 1]) {
                cw = mono_char_w(txt[i], std_w, sw);
                ox = mono_off_x(txt, i, std_w, sw, gap);
                translate([ox, 0]) mono_glyph_2d(txt[i], cw, cap_h, sw);
            }
}

// ============================================================================
// SHARED GEOMETRIC PRIMITIVES
// ============================================================================
module rrect2d(w, h, r) {
    rc = min(r, min(w, h) / 2 - 0.01);
    if (rc <= 0.05) {
        square([w, h], center = true);
    } else {
        offset(r = rc) square([w - 2 * rc, h - 2 * rc], center = true);
    }
}

module rrect_frustum(w0, h0, r0, w1, h1, r1, z0, z1) {
    hull() {
        translate([0, 0, z0]) linear_extrude(height = 0.01) rrect2d(w0, h0, r0);
        translate([0, 0, z1 - 0.01]) linear_extrude(height = 0.01) rrect2d(w1, h1, r1);
    }
}

module m3_boss_solid(z_base, z_top, od_bot = boss_od_base, od_top = boss_od_top) {
    translate([0, 0, z_base])
        cylinder(d1 = od_bot, d2 = od_top, h = z_top - z_base);
}

module m3_boss_bore(z_top, d_bore = m3_tap_d, z_floor = boss_blind_z) {
    translate([0, 0, z_floor])
        cylinder(d = d_bore, h = z_top - z_floor + 0.50, $fn = 32);
    translate([0, 0, z_top - 0.45])
        cylinder(d1 = d_bore, d2 = d_bore + 0.90, h = 0.50, $fn = 32);
}

// Support-free 45-deg gabled rear cable tie-down / captive strap arch!
module rear_tie_arch_solid(z_base = floor_z) {
    rotate([90, 0, 0])
        linear_extrude(height = 4.20, center = true)
            polygon(points = [
                [-4.30, z_base],
                [ 4.30, z_base],
                [ 4.30, z_base + 2.80],
                [ 2.40, z_base + 4.70],
                [-2.40, z_base + 4.70],
                [-4.30, z_base + 2.80]
            ]);
}

module rear_tie_arch_tunnel(z_base = floor_z) {
    tw = 3.40;
    rect_h = 1.50;
    rotate([90, 0, 0])
        linear_extrude(height = 5.00, center = true)
            polygon(points = [
                [-tw / 2, z_base - 0.02],
                [ tw / 2, z_base - 0.02],
                [ tw / 2, z_base + rect_h],
                [ 0.00,   z_base + rect_h + tw / 2],
                [-tw / 2, z_base + rect_h]
            ]);
}

// ============================================================================
// ADJUSTABLE OLED BAY MODULES (ADDITIVE PADS/BOSSES & SUBTRACTIVE CUTS)
// ============================================================================
module oled_bay_pads_and_bosses(
    bay_w, bay_y_bot, bay_y_top,
    pad_x_in, pad_y_bot1, pad_y_top0,
    boss_dx, boss_stag_y, max_z = rim_h
) {
    by_mid = ( (pad_y_top0 + bay_y_top) / 2 + (bay_y_bot + pad_y_bot1) / 2 ) / 2;

    // Monolithic bay block rising to pcb_seat_z (4.20 mm); subtracting the central
    // header/FPC channel and horizontal glass band in oled_bay_cuts() leaves the 4
    // Bare-PCB Corner Seating Pads + perimeter skirt cleanly with zero tangent edges!
    translate([0, (bay_y_top + bay_y_bot) / 2, bezel_skin_z - 0.20])
        linear_extrude(height = pcb_seat_z - bezel_skin_z + 0.20)
            rrect2d(bay_w + 2.50, (bay_y_top - bay_y_bot) + 2.50, 2.00);

    // Two rotationally symmetric M3 clamp bosses at oled_boss_z (6.60 mm)
    zc = min(oled_boss_z, max_z);
    translate([-boss_dx, by_mid + boss_stag_y, 0]) m3_boss_solid(floor_z - 0.25, zc);
    translate([ boss_dx, by_mid - boss_stag_y, 0]) m3_boss_solid(floor_z - 0.25, zc);
}

module oled_bay_cuts(
    win_w, win_h, bay_w, bay_y_bot, bay_y_top,
    pad_x_in, pad_y_bot1, pad_y_top0,
    boss_dx, boss_stag_y, max_z = rim_h
) {
    by_mid = ( (pad_y_top0 + bay_y_top) / 2 + (bay_y_bot + pad_y_bot1) / 2 ) / 2;
    bay_h = bay_y_top - bay_y_bot;
    bay_cy = (bay_y_top + bay_y_bot) / 2;
    zc = min(oled_boss_z, max_z);

    // 1. Exterior 45-deg window bevel (Z = -eps .. win_bevel)
    rrect_frustum(
        win_w + 2 * win_bevel, win_h + 2 * win_bevel, win_corner_r + win_bevel,
        win_w, win_h, win_corner_r,
        -eps, win_bevel + eps
    );
    // 2. Vertical visible window throat through front skin
    translate([0, 0, win_bevel - eps])
        linear_extrude(height = bezel_skin_z - win_bevel + 0.10)
            rrect2d(win_w, win_h, win_corner_r);

    // 3. 2.80 mm deep front display pocket (Z = 1.40 .. 4.20 mm) + open bay above:
    //    (a) Central vertical strip (clears top 4-pin header AND bottom FPC ribbon!)
    translate([0, bay_cy, bezel_skin_z])
        linear_extrude(height = max_z + 2.00)
            rrect2d(2 * pad_x_in, bay_h, 0.80);
    //    (b) Full-width horizontal display-stack pocket band
    glass_band_h = pad_y_top0 - pad_y_bot1;
    glass_band_cy = (pad_y_top0 + pad_y_bot1) / 2;
    translate([0, glass_band_cy, bezel_skin_z])
        linear_extrude(height = max_z + 2.00)
            rrect2d(bay_w, glass_band_h, 0.80);

    // 4. M3 blind pilot bores in the two clamp bosses
    translate([-boss_dx, by_mid + boss_stag_y, 0]) m3_boss_bore(zc);
    translate([ boss_dx, by_mid - boss_stag_y, 0]) m3_boss_bore(zc);
}

// ============================================================================
// FULL 5-EYE OPEN-BACK FACEPLATE ("faceplate" -> ID: X5F R1)
// ============================================================================
module xiao_five_eye_faceplate() {
    lg_xs = [lg_pitch_x, 0.0, -lg_pitch_x]; // ch0 (LEFT), ch7 (THIRD), ch5 (RIGHT)
    sm_xs = [sm_offset_x, -sm_offset_x];    // ch1 (FOURTH), ch6 (FIFTH)

    // Cable strain-relief / captive strap arch coordinates (X, Y, rot_z)
    tie_arches = [
        [ 56.00,  16.50,  0],   // Upper-left outer harness tie + strap anchor
        [-56.00,  16.50,  0],   // Upper-right outer harness tie + strap anchor
        [  0.00,  19.50, 90],   // Central ch7 vertical drop tie
        [ 38.00, -26.50, 90],   // ch0/ch1 +X bundle into Mux ch0..3 (>18 mm clear of Mux!)
        [-38.00, -26.50, 90],   // ch5/ch6 -X bundle into Mux ch4..7 (>18 mm clear of Mux!)
        [-37.50, -56.00,  0],   // XIAO -> Mux upper MAIN J3 cable strain relief
        [ 52.00, -64.00,  0]    // External Qwiic controller (gamepad/IMU) strain relief
    ];

    // 4 Blind M3 rear stand / rig attachment bosses (Z = 8.00 mm)
    rig_mount_xy = [
        [ 66.00,  10.00],
        [-66.00,  10.00],
        [ 66.00, -65.00],
        [ 34.00, -65.00]
    ];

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

            // 2. 5 OLED bays (4.20 mm corner seats + 6.60 mm M3 clamp bosses)
            for (bx = lg_xs)
                translate([bx, lg_row_y, 0])
                    oled_bay_pads_and_bosses(
                        lg_bay_w, lg_bay_y_bot, lg_bay_y_top,
                        lg_pad_x_in, lg_pad_y_bot1, lg_pad_y_top0,
                        lg_boss_dx, lg_boss_stag_y, rim_h
                    );

            for (bx = sm_xs)
                translate([bx, sm_row_y, 0])
                    oled_bay_pads_and_bosses(
                        sm_bay_w, sm_bay_y_bot, sm_bay_y_top,
                        sm_pad_x_in, sm_pad_y_bot1, sm_pad_y_top0,
                        sm_boss_dx, sm_boss_stag_y, rim_h
                    );

            // 3. SparkFun BOB-16784 TCA9548A Qwiic Mux 4 verified standoff posts (Z = 6.00 mm)
            for (sx = [-1, 1], sy = [-1, 1])
                translate([mux_cx + sx * mux_hole_dx, mux_cy + sy * mux_hole_dy, 0])
                    m3_boss_solid(floor_z - 0.20, mux_boss_z, 6.80, 5.40);

            // 4. Seeed Studio XIAO ESP32-S3 raised cradle rails (Z = 6.20 mm) + USB shoulder stops
            //    + slotted bare-end clamp boss (Z = 7.45 mm)
            for (sy = [-1, 1])
                translate([xiao_usb_edge_x + xiao_pcb_len / 2, xiao_cy + sy * 4.10, floor_z - 0.20])
                    linear_extrude(height = xiao_seat_z - floor_z + 0.20)
                        rrect2d(xiao_pcb_len + 1.40, 1.80, 0.50);
            for (sy = [-1, 1]) {
                translate([xiao_usb_edge_x - 0.90, xiao_cy + sy * 6.85, floor_z - 0.20])
                    linear_extrude(height = xiao_seat_z + xiao_pcb_t - floor_z + 0.20)
                        rrect2d(1.80, 4.10, 0.40);
                translate([xiao_usb_edge_x + 0.90, xiao_cy + sy * (xiao_pcb_wid / 2 + 1.05), floor_z - 0.20])
                    linear_extrude(height = xiao_seat_z + xiao_pcb_t + 0.20 - floor_z + 0.20)
                        rrect2d(1.80, 1.40, 0.40);
                translate([xiao_usb_edge_x + xiao_pcb_len - 0.90, xiao_cy + sy * (xiao_pcb_wid / 2 + 1.05), floor_z - 0.20])
                    linear_extrude(height = xiao_seat_z + xiao_pcb_t + 0.20 - floor_z + 0.20)
                        rrect2d(1.80, 1.40, 0.40);
            }
            translate([xiao_boss_x, xiao_boss_y, 0])
                m3_boss_solid(floor_z - 0.20, xiao_seat_z + xiao_pcb_t, 8.40, 7.60);

            // 5. Rear cable strain-relief / captive strap arches
            for (a = tie_arches)
                translate([a[0], a[1], 0]) rotate([0, 0, a[2]]) rear_tie_arch_solid(floor_z - 0.10);

            // 6. Blind M3 rear stand / rig attachment bosses (Z = 8.00 mm)
            for (p = rig_mount_xy)
                translate([p[0], p[1], 0]) m3_boss_solid(floor_z - 0.20, 8.00, 8.60, 7.80);

            // 7. Non-mating rear floor molded part ID & channel map labels (Z = 2.00..2.60 mm)
            translate([52.00, 70.00, floor_z - 0.05])
                mono_label_3d("CH0", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([ 0.00, 70.00, floor_z - 0.05])
                mono_label_3d("CH7", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([-52.00, 70.00, floor_z - 0.05])
                mono_label_3d("CH5", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([sm_offset_x, -15.40, floor_z - 0.05])
                mono_label_3d("CH1", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([-sm_offset_x, -15.40, floor_z - 0.05])
                mono_label_3d("CH6", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([ 0.00, -43.80, floor_z - 0.05])
                mono_label_3d("MUX", cap_h = 4.20, std_w = 2.65, sw = 0.90, gap = 0.58, h_ext = 0.65);
            translate([-68.50, -34.00, floor_z - 0.05])
                mono_label_3d("XIAO", cap_h = 3.40, std_w = 2.20, sw = 0.88, gap = 0.48, h_ext = 0.65);
            translate([50.00, -45.50, floor_z - 0.05])
                mono_label_3d("X5F R1", cap_h = 4.20, std_w = 2.65, sw = 0.90, gap = 0.58, h_ext = 0.65);
        }

        // --- SUBTRACTIVE CUTS ---
        for (bx = lg_xs)
            translate([bx, lg_row_y, 0])
                oled_bay_cuts(
                    lg_win_w, lg_win_h, lg_bay_w, lg_bay_y_bot, lg_bay_y_top,
                    lg_pad_x_in, lg_pad_y_bot1, lg_pad_y_top0,
                    lg_boss_dx, lg_boss_stag_y, rim_h
                );
        for (bx = sm_xs)
            translate([bx, sm_row_y, 0])
                oled_bay_cuts(
                    sm_win_w, sm_win_h, sm_bay_w, sm_bay_y_bot, sm_bay_y_top,
                    sm_pad_x_in, sm_pad_y_bot1, sm_pad_y_top0,
                    sm_boss_dx, sm_boss_stag_y, rim_h
                );

        for (sx = [-1, 1], sy = [-1, 1])
            translate([mux_cx + sx * mux_hole_dx, mux_cy + sy * mux_hole_dy, 0])
                m3_boss_bore(mux_boss_z);

        // XIAO clamp bore + open-top USB-C U-channel in -X rim (Z = 4.40..16.0 mm -> unbroken front!)
        translate([xiao_boss_x, xiao_boss_y, 0])
            m3_boss_bore(xiao_seat_z + xiao_pcb_t);
        translate([-plate_w / 2 + rim_w / 2, xiao_cy, 5.60 + 6.00])
            cube([rim_w + 4.00, 10.80, 12.00], center = true);
        translate([-plate_w / 2 + 1.10, xiao_cy, 4.40 + 6.50])
            cube([2.40, 15.60, 13.00], center = true);

        // Two smooth rear-rim Qwiic cable exit notches (Z = 10.50..16.5 mm -> unbroken front/lower rim!)
        translate([52.00, -plate_h / 2 + rim_w / 2, 10.50 + 4.00])
            cube([9.00, rim_w + 3.00, 8.00], center = true);
        translate([plate_w / 2 - rim_w / 2, -48.00, 10.50 + 4.00])
            cube([rim_w + 3.00, 9.00, 8.00], center = true);

        for (a = tie_arches)
            translate([a[0], a[1], 0]) rotate([0, 0, a[2]]) rear_tie_arch_tunnel(floor_z - 0.10);

        for (p = rig_mount_xy)
            translate([p[0], p[1], 0]) m3_boss_bore(8.00);
    }
}

// ============================================================================
// FIRST-FIT DUAL-EYE COUPON ("coupon_dual_eye" -> ID: CPN R1)
// ============================================================================
module fit_coupon_dual_eye() {
    difference() {
        union() {
            difference() {
                linear_extrude(height = cpn_rim_h)
                    rrect2d(cpn_w, cpn_h, cpn_r);
                translate([0, 0, floor_z])
                    linear_extrude(height = cpn_rim_h + 1.00)
                        rrect2d(cpn_w - 2 * 2.60, cpn_h - 2 * 2.60, cpn_r - 2.60);
            }

            translate([cpn_lg_x, cpn_bay_y, 0])
                oled_bay_pads_and_bosses(
                    lg_bay_w, lg_bay_y_bot, lg_bay_y_top,
                    lg_pad_x_in, lg_pad_y_bot1, lg_pad_y_top0,
                    lg_boss_dx, lg_boss_stag_y, cpn_rim_h
                );
            translate([cpn_sm_x, cpn_bay_y, 0])
                oled_bay_pads_and_bosses(
                    sm_bay_w, sm_bay_y_bot, sm_bay_y_top,
                    sm_pad_x_in, sm_pad_y_bot1, sm_pad_y_top0,
                    sm_boss_dx, sm_boss_stag_y, cpn_rim_h
                );

            // Standalone M3x8 self-threading test boss (Z = 6.60 mm) + 1 captive strap arch
            translate([46.00, -25.50, 0]) m3_boss_solid(floor_z - 0.20, oled_boss_z);
            translate([ 3.50, -25.50, 0]) rear_tie_arch_solid(floor_z - 0.10);

            // Non-mating rear floor labels: CPN R1, LG SM
            translate([-24.00, -26.20, floor_z - 0.05])
                mono_label_3d("CPN R1", cap_h = 3.60, std_w = 2.35, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([25.00, -26.20, floor_z - 0.05])
                mono_label_3d("LG SM", cap_h = 3.40, std_w = 2.20, sw = 0.88, gap = 0.48, h_ext = 0.65);
        }

        translate([cpn_lg_x, cpn_bay_y, 0])
            oled_bay_cuts(
                lg_win_w, lg_win_h, lg_bay_w, lg_bay_y_bot, lg_bay_y_top,
                lg_pad_x_in, lg_pad_y_bot1, lg_pad_y_top0,
                lg_boss_dx, lg_boss_stag_y, cpn_rim_h
            );
        translate([cpn_sm_x, cpn_bay_y, 0])
            oled_bay_cuts(
                sm_win_w, sm_win_h, sm_bay_w, sm_bay_y_bot, sm_bay_y_top,
                sm_pad_x_in, sm_pad_y_bot1, sm_pad_y_top0,
                sm_boss_dx, sm_boss_stag_y, cpn_rim_h
            );
        translate([46.00, -25.50, 0]) m3_boss_bore(oled_boss_z);
        translate([ 3.50, -25.50, 0]) rear_tie_arch_tunnel(floor_z - 0.10);
    }
}

// ============================================================================
// REPLACEABLE SLOTTED TWIN-CORNER OLED CLAMPS ("CLG1" & "CSM1")
// ============================================================================
// Printed flat on Z_print = 0 (top face down) so stepped corner clamping pads
// at Z_print = 4.20..5.40 mm point UPWARD with 0 deg overhang & 0 supports!
module twin_corner_clamp_print(
    jaw_span_half_v, boss_stag_v, boss_dx, pcb_nom_w, pad_x_in, label_txt
) {
    vp_top = -( jaw_span_half_v - boss_stag_v);
    vp_bot = -(-jaw_span_half_v - boss_stag_v);
    u_pcb_nom = boss_dx - pcb_nom_w / 2;
    u_jaw_tip = min(u_pcb_nom + 3.10, boss_dx - pad_x_in - 0.60);
    u_spine_in  = u_pcb_nom - 0.65;
    u_spine_out = u_spine_in - 2.90;
    v_lbl = (4.60 + (vp_bot - 2.70)) / 2;

    difference() {
        union() {
            linear_extrude(height = clamp_tab_t) {
                hull() {
                    translate([-clamp_slot_trv / 2, 0]) circle(d = 7.20, $fn = 36);
                    translate([ u_spine_in - 1.20,  0]) circle(d = 7.20, $fn = 36);
                }
                translate([(u_spine_out + u_spine_in) / 2, (vp_top + vp_bot) / 2])
                    rrect2d(u_spine_in - u_spine_out, abs(vp_bot - vp_top) + 5.20, 1.10);
                for (vp = [vp_top, vp_bot])
                    hull() {
                        translate([u_spine_out + 1.30, vp]) circle(d = 5.20, $fn = 32);
                        translate([u_jaw_tip - 1.60,   vp]) rrect2d(3.20, 5.20, 1.00);
                    }
            }

            // Stepped bare-PCB corner contact pads (Z_print = 4.20..5.40 mm)
            for (vp = [vp_top, vp_bot])
                hull() {
                    translate([(u_pcb_nom - 0.45 + u_jaw_tip - 0.25) / 2, vp, clamp_tab_t - 0.10])
                        linear_extrude(height = 0.10)
                            rrect2d((u_jaw_tip - 0.25) - (u_pcb_nom - 0.45), 4.70, 0.80);
                    translate([(u_pcb_nom - 0.05 + u_jaw_tip - 0.25) / 2, vp, clamp_tab_t + clamp_jaw_drop - 0.02])
                        linear_extrude(height = 0.02)
                            rrect2d((u_jaw_tip - 0.25) - (u_pcb_nom - 0.05), 4.30, 0.70);
                }

            // Revision-tagged ID centered on the 2.90 mm wide non-mating spine (open G/S counters!)
            translate([(u_spine_out + u_spine_in) / 2, v_lbl, clamp_tab_t - 0.05])
                rotate([0, 0, 90])
                    mono_label_3d(label_txt, cap_h = 2.60, std_w = 1.95, sw = 0.58, gap = 0.40, h_ext = 0.65);
        }

        translate([0, 0, -eps])
            linear_extrude(height = clamp_tab_t + 1.00)
                hull() {
                    translate([-clamp_slot_trv / 2, 0]) circle(d = m3_clear_d, $fn = 28);
                    translate([ clamp_slot_trv / 2, 0]) circle(d = m3_clear_d, $fn = 28);
                }
    }
}

module clamp_large_oled() {
    lg_half_v = ((lg_pad_y_top0 + lg_bay_y_top) / 2 - (lg_bay_y_bot + lg_pad_y_bot1) / 2) / 2; // 16.00 mm
    twin_corner_clamp_print(lg_half_v, lg_boss_stag_y, lg_boss_dx, lg_pcb_nom_w, lg_pad_x_in, "CLG1");
}

module clamp_small_oled() {
    sm_half_v = ((sm_pad_y_top0 + sm_bay_y_top) / 2 - (sm_bay_y_bot + sm_pad_y_bot1) / 2) / 2; // 13.325 mm
    twin_corner_clamp_print(sm_half_v, sm_boss_stag_y, sm_boss_dx, sm_pcb_nom_w, sm_pad_x_in, "CSM1");
}

// ============================================================================
// SLOTTED XIAO ESP32-S3 BARE-END CLAMP ("CXO1")
// ============================================================================
// Boss top (xiao_seat_z + xiao_pcb_t = 7.45 mm) is coplanar with the XIAO PCB
// rear/top surface (Z = 7.45 mm). The flat Z_print = 3.80 mm clamp face bears
// directly on both the boss and 2.45 mm of bare rear FR-4 at Z_inst = 7.45 mm
// (zero lowered step into the 6.20..7.45 mm PCB substrate; clears RF shield & U.FL).
module clamp_xiao() {
    dx_edge = (xiao_usb_edge_x + xiao_pcb_len) - xiao_boss_x; // -6.74 mm
    difference() {
        union() {
            linear_extrude(height = 3.80)
                hull() {
                    translate([-2.20, 0]) circle(d = 8.80, $fn = 36);
                    translate([ 2.20, 0]) circle(d = 8.80, $fn = 36);
                    translate([dx_edge - 0.85, 0]) rrect2d(3.20, 6.80, 1.00);
                }
            linear_extrude(height = 2.20)
                hull() {
                    translate([1.80, 0]) circle(d = 8.20, $fn = 36);
                    translate([16.60, 0]) rrect2d(4.00, 8.20, 1.40);
                }
            translate([12.00, 0, 2.15])
                mono_label_3d("CXO1", cap_h = 3.50, std_w = 2.15, sw = 0.82, gap = 0.42, h_ext = 0.65);
        }
        translate([0, 0, -eps])
            linear_extrude(height = 5.00)
                hull() {
                    translate([-2.20, 0]) circle(d = m3_clear_d, $fn = 28);
                    translate([ 2.20, 0]) circle(d = m3_clear_d, $fn = 28);
                }
    }
}

// ============================================================================
// DEDICATED 2.60 MM STEPPED MUX SPACER WASHER ("MW1")
// ============================================================================
// Required on all 4 SparkFun BOB-16784 M3x8 posts (6.00 post + 1.60 PCB + 2.60 MW1 = 10.20 mm
// -> screw tip Z = 2.20 mm, +0.60 mm above Z = 1.60 mm blind floor!).
// Printed top-down on Z_print = 0:
//   - Z_print = 0..1.30 mm : compact 6.80 mm wide flag (x in [-3.10..+6.85], clears bottom
//     rim at ALL 0/90/180/270 deg rotations when mux_cy = -43.80 mm!).
//   - Z_print = 1.30..2.60 mm : Ø 5.80 mm stepped PCB-contact collar around (0,0) ONLY
//     (fits inside SparkFun's Ø 5.59..7.68 mm LED/component keepout; MW1 text sits on the
//     stepped non-mating flag at Z_print = 1.30..1.85 mm, 0.75 mm clear of the PCB!).
module spacer_mux_2p6() {
    difference() {
        union() {
            // Top screw-head flange + compact side ID flag (Z_print = 0..1.00 mm -> Z_inst = 9.20..10.20 mm)
            linear_extrude(height = 1.00)
                hull() {
                    circle(d = 6.20, $fn = 36);
                    translate([5.10, 0]) rrect2d(3.50, 6.80, 1.10);
                }
            // Stepped circular PCB-contact collar (Z_print = 0.95..2.60 mm, Ø 6.00 -> Ø 5.60 mm)
            translate([0, 0, 0.95])
                cylinder(d1 = 6.00, d2 = 5.60, h = mux_spacer_t - 0.95, $fn = 36);
            // Molded MW1 ID on non-mating stepped flag (Z_print = 0.95..1.60 mm -> Z_inst = 8.60..9.20 mm, clears D2 LED!)
            translate([4.45, 0, 0.95])
                rotate([0, 0, 90])
                    mono_label_3d("MW1", cap_h = 2.20, std_w = 1.75, sw = 0.86, gap = 0.36, h_ext = 0.65);
        }
        translate([0, 0, -eps])
            cylinder(d = m3_clear_d, h = mux_spacer_t + 1.00, $fn = 28);
    }
}

// ============================================================================
// COMPACT FORKED DUAL-ROLE Z-SHIMS ("S04" = 0.40 mm, "S08" = 0.80 mm, + custom)
// ============================================================================
// Offset L-flag handle (x in [+3.80..+11.00], y in [+0.45..+5.65]) clears both
// the Ø 7.20 mm clamp boss ear and the inward clamp spine across full +/-1.50 mm
// travel using a single chiral part (180-deg rotational symmetry on left/right bosses!).
module forked_z_shim(blade_t, code_txt) {
    h_tab = max(1.15, blade_t + 0.35);
    difference() {
        union() {
            // Precision flat calibration blade (mating region: x in [-3.30..+4.00], y in [-3.50..+3.50])
            translate([0.35, 0, 0])
                linear_extrude(height = blade_t)
                    rrect2d(7.30, 7.00, 0.85);
            // Thin flat bridge linking blade to offset outboard L-handle (Z = 0..blade_t)
            translate([4.40, 1.80, 0])
                linear_extrude(height = blade_t)
                    rrect2d(2.40, 4.60, 0.60);
            // Offset outboard non-mating handle tab (x in [+3.80..+11.00], y in [+0.45..+5.65])
            translate([7.40, 3.05, 0])
                linear_extrude(height = h_tab)
                    rrect2d(7.20, 5.20, 0.90);
            translate([7.45, 3.05, h_tab - 0.05])
                mono_label_3d(code_txt, cap_h = 3.10, std_w = 1.85, sw = 0.86, gap = 0.36, h_ext = 0.60);
        }
        // Open U-fork slot out the -X end (clears M3 screw without removing screw!)
        translate([-2.00, 0, -eps])
            linear_extrude(height = blade_t + 1.00)
                hull() {
                    translate([-2.50, 0]) circle(d = 3.50, $fn = 24);
                    translate([ 2.05, 0]) circle(d = 3.50, $fn = 24);
                }
    }
}

// ============================================================================
// VERIFICATION & INTERACTIVE PREVIEW REFERENCE SOLIDS (NON-PRINTED)
// ============================================================================
module ref_oled_module(pcb_w, pcb_h, pcb_t, act_off_y, glass_w, glass_h, front_t, act_w, act_h) {
    color([0.10, 0.32, 0.58])
        translate([0, -act_off_y, pcb_t / 2])
            cube([pcb_w, pcb_h, pcb_t], center = true);
    color([0.12, 0.14, 0.18])
        translate([0, -act_off_y, -front_t / 2])
            cube([glass_w, glass_h, front_t], center = true);
    color([0.25, 0.88, 1.00])
        translate([0, 0, -front_t - 0.04])
            cube([act_w, act_h, 0.08], center = true);
}

module ref_mux_module() {
    color([0.72, 0.12, 0.16])
        difference() {
            translate([0, 0, 0.80]) cube([mux_pcb_w, mux_pcb_h, 1.60], center = true);
            for (sx = [-1, 1], sy = [-1, 1])
                translate([sx * mux_hole_dx, sy * mux_hole_dy, -0.5])
                    cylinder(d = 3.30, h = 3.0, $fn = 24);
        }
}

module ref_xiao_module() {
    color([0.12, 0.15, 0.18])
        translate([xiao_pcb_len / 2, 0, xiao_pcb_t / 2])
            cube([xiao_pcb_len, xiao_pcb_wid, xiao_pcb_t], center = true);
    color([0.78, 0.80, 0.83])
        translate([-1.53 + 7.30 / 2, 0, xiao_pcb_t + 3.21 / 2])
            cube([7.30, 8.94, 3.21], center = true);
}

// ============================================================================
// TOP-LEVEL DISPATCH
// ============================================================================
if (part == "faceplate") {
    xiao_five_eye_faceplate();
} else if (part == "coupon_dual_eye") {
    fit_coupon_dual_eye();
} else if (part == "clamp_large_oled") {
    clamp_large_oled();
} else if (part == "clamp_small_oled") {
    clamp_small_oled();
} else if (part == "clamp_xiao") {
    clamp_xiao();
} else if (part == "spacer_mux_2p6") {
    spacer_mux_2p6();
} else if (part == "shim_0p4") {
    forked_z_shim(0.40, "S04");
} else if (part == "shim_0p8") {
    forked_z_shim(0.80, "S08");
} else if (part == "shim_custom") {
    forked_z_shim(custom_shim_t, "CUS");
} else if (part == "ref_oled_large") {
    ref_oled_module(
        lg_pcb_nom_w + ref_var_w, lg_pcb_nom_h + ref_var_h, lg_pcb_nom_t + ref_var_t,
        lg_act_off_y, lg_glass_w, lg_glass_h, lg_front_env_max, lg_act_w, lg_act_h
    );
} else if (part == "ref_oled_small") {
    ref_oled_module(
        sm_pcb_nom_w + ref_var_w, sm_pcb_nom_h + ref_var_h, sm_pcb_nom_t + ref_var_t,
        sm_act_off_y, sm_glass_w, sm_glass_h, sm_front_env_max, sm_act_w, sm_act_h
    );
} else if (part == "ref_mux") {
    ref_mux_module();
} else if (part == "ref_xiao") {
    ref_xiao_module();
} else if (part == "assembly_preview") {
    xiao_five_eye_faceplate();
    for (bx = [lg_pitch_x, 0, -lg_pitch_x])
        translate([bx, lg_row_y, pcb_seat_z])
            ref_oled_module(lg_pcb_nom_w, lg_pcb_nom_h, lg_pcb_nom_t, lg_act_off_y, lg_glass_w, lg_glass_h, 1.45, lg_act_w, lg_act_h);
    for (bx = [sm_offset_x, -sm_offset_x])
        translate([bx, sm_row_y, pcb_seat_z])
            ref_oled_module(sm_pcb_nom_w, sm_pcb_nom_h, sm_pcb_nom_t, sm_act_off_y, sm_glass_w, sm_glass_h, 2.30, sm_act_w, sm_act_h);
    translate([mux_cx, mux_cy, mux_boss_z]) ref_mux_module();
    translate([xiao_usb_edge_x, xiao_cy, xiao_seat_z]) ref_xiao_module();
}
