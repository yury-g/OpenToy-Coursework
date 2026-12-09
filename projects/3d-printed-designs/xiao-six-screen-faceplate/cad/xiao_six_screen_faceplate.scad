// ============================================================================
// xiao_six_screen_faceplate.scad — OpenToy XIAO Six-Screen Faceplate (R1)
//
// Concept reference: projects/3d-printed-designs/orange-face/README.md
//   (flat rounded exterior at Z=0, open back, rear board loading, clean visible
//   windows; derived from reviewed xiao-five-eye-faceplate R1 pipeline).
//
// Six-display CAD topology (all OLEDs 0x3C behind SparkFun TCA9548A BOB-16784;
// ch7 third eye in the 7-display live rig is intentionally omitted from CAD):
//   - Row 1 (upper large eyes, viewer left -> right):
//       ch0 (LEFT, 1.30" SH1106) | ch5 (RIGHT, 1.30" SH1106)
//   - Row 2 (middle small eyes, viewer left -> right):
//       ch1 (FOURTH, 0.96" GME12864-11) | ch6 (FIFTH, 0.96" GME12864-11)
//   - Row 3 (lower mouths, viewer left -> right):
//       ch4 (MOUTH1, 0.91" Hosyond V1.6 / MC091GW 128x32) |
//       ch2 (MOUTH2, 0.91" Hosyond V1.6 / MC091GW 128x32)
//   - Rear lower deck:
//       SparkFun BOB-16784 TCA9548A Qwiic Mux (upper MAIN J3 active; lower MAIN
//       J2 blocked in-place by bottom rim; 9 usable ports) + Seeed Studio XIAO
//       ESP32-S3 with perimeter USB-C U-port and 45-deg strain-relief arches.
//
// Coordinate convention (print-bed right-handed mm):
//   - Z = 0.00 mm : Flat exterior front face on build plate (no front text).
//   - +Z          : Open rear interior (rim height = 16.00 mm).
//   - +Y / -Y     : Top edge / flat bottom desk-resting edge.
//   - Viewing exterior front upright (+Y up) rotates 180 deg about Y:
//     viewer LEFT = +X_print, viewer RIGHT = -X_print.
//
// License: CC BY-SA 4.0 (OpenToy coursework mechanical candidate)
// Units:   millimeters (mm)
// ============================================================================

/* [Export Target] */
part = "faceplate";
// Printable targets (all oriented flat on Z=0, zero supports required):
//   "faceplate"         -> print/xiao_six_screen_faceplate.stl   (ID: X6F R1)
//   "coupon_six_screen" -> print/fit_coupon_six_screen.stl       (ID: C6N R1)
//   "clamp_large_oled"  -> print/clamp_large_oled.stl            (ID: CLG1, unchanged R1)
//   "clamp_small_oled"  -> print/clamp_small_oled.stl            (ID: CSM1, unchanged R1)
//   "clamp_mouth_oled"  -> print/clamp_mouth_oled.stl            (ID: CMN1, new 0.91" mouth)
//   "clamp_xiao"        -> print/clamp_xiao.stl                  (ID: CXO1, unchanged R1)
//   "spacer_mux_2p6"    -> print/spacer_mux_2p6mm.stl            (ID: MW1,  unchanged R1)
//   "shim_0p4"          -> print/shim_corner_0p4mm.stl           (ID: S04,  unchanged R1)
//   "shim_0p8"          -> print/shim_corner_0p8mm.stl           (ID: S08,  unchanged R1)
//   "shim_custom"       -> custom thickness shim via `-D custom_shim_t=<mm>`
// Reference / interactive OpenSCAD preview targets (non-printed):
//   "ref_oled_large", "ref_oled_small", "ref_oled_mouth", "ref_mux", "ref_xiao", "assembly_preview"

/* [Faceplate Envelope (mm) — Targets Snapmaker U1 270x270 mm Bed] */
plate_w          = 172.00; // X_print in [-86.0, +86.0] -> 49.0 mm margin/side on 270 mm U1 bed
plate_h          = 204.00; // Y_print in [-102.0, +102.0] -> 33.0 mm margin/side on 270 mm U1 bed
plate_r          = 14.00;  // Exterior rounded sheet corner radius
rim_h            = 16.00;  // Protective open-back rim height (Z = 0..16.0 mm)
rim_w            = 2.80;   // Perimeter rim thickness
floor_z          = 2.00;   // General solid rear floor thickness (10 layers @ 0.20 mm)
bezel_skin_z     = 1.40;   // Display-pocket front floor thickness (7 layers @ 0.20 mm)
win_bevel        = 0.50;   // 45-deg front window chamfer (Z = 0..0.50 mm)
win_corner_r     = 0.50;   // Rounded visible window corners

/* [Display Row Window Centers (Print Coordinates, mm)] */
// Viewer LEFT = +X_print, Viewer RIGHT = -X_print
lg_offset_x      = 34.00;  // ch0 (+34.0), ch5 (-34.0)
lg_row_y         = 71.50;  // Row 1 upper large eyes active-window center Y
sm_offset_x      = 28.50;  // ch1 (+28.5), ch6 (-28.5)
sm_row_y         = 26.00;  // Row 2 middle small eyes active-window center Y
mn_offset_x      = 28.50;  // ch4 (+28.5), ch2 (-28.5) -> leaves 13.96 mm central J3 Qwiic aisle
mn_row_y         = -15.00; // Row 3 lower 0.91" mouths active-window center Y

/* [Large 1.30" SH1106 Candidate & Adjustable Bay Parameters (mm)] */
// Candidate ref: LCDWiki MC130GX / OLED130W (35.40 W x 33.50 H, active 29.42 x 14.70, +2.05 Y offset).
// Exact physical SKU is unknown; measure actual module on C6N R1 coupon before tightening.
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
lg_bay_w         = 38.40;
lg_bay_y_top     = 17.20;
lg_bay_y_bot     = -21.20;
lg_pad_x_in      = 10.50;
lg_pad_y_top0    = 10.80;
lg_pad_y_bot1    = -14.80;
lg_boss_dx       = 22.40;
lg_boss_stag_y   = 6.20;

/* [Small 0.96" GME12864-11 Verified & Adjustable Bay Parameters (mm)] */
// Verified ref: GoldenMorning GME12864-11 p.4-5 (27.50+/-0.5 W x 27.80+/-0.2 H, PCB 1.20, max 3.50 total)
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
sm_bay_w         = 30.80;
sm_bay_y_top     = 13.80;
sm_bay_y_bot     = -17.80;
sm_pad_x_in      = 7.80;
sm_pad_y_top0    = 8.75;
sm_pad_y_bot1    = -12.95;
sm_boss_dx       = 19.20;
sm_boss_stag_y   = 4.40;

/* [Mouth 0.91" Hosyond V1.6 / Vendor MC091GW 128x32 Adjustable Bay Parameters (mm)] */
// Vendor ref: LCDWiki MC091GX 0.91_size.png & QDtech SPEC_LED091W_V1.0.pdf (2019-07-24):
//   Dimensioned on drawings: PCB 38.00 x 12.00; glass 30.00+/-0.2 x 11.50+/-0.2 x 1.20+/-0.1
//   (5.00 from header end, 3.00 from FPC end); active 22.384 x 5.584 (7.10 from header end,
//   8.52 from FPC end, 2.43 from SDA top PCB edge -> center offset (-0.712, +0.778));
//   4-pin 2.54 mm header at 1.50 mm from header end; bare-panel FPC width 9.0+/-0.2 mm.
//   Photo-estimated study envelopes (not dimensioned on drawings): front hot-bar FPC fold
//   (~1.40 mm past glass on 3.00 mm right tab) and central rear SMD cluster (~11.5 mm span).
// Physical Hosyond B09MZ8DW4R "0.91 OLED V1.6" equivalence & thickness are unmeasured (experimental).
mn_act_w         = 22.384;
mn_act_h         = 5.584;
mn_win_w         = 23.80;  // Inside 24.384 x 7.584 viewing area; +0.708 mm/side around active pixels
mn_win_h         = 7.00;
mn_pcb_nom_w     = 38.00;
mn_pcb_nom_h     = 12.00;
mn_pcb_nom_t     = 1.20;
mn_act_off_x     = -0.71;  // Active center -0.712 mm toward -X header end relative to PCB center
mn_act_off_y     = 0.78;   // Active center +0.778 mm toward +Y SDA top edge relative to PCB center
mn_glass_w       = 30.00;
mn_glass_h       = 11.50;
mn_front_env_max = 2.15;   // Conservative 1.30 max glass + 0.20 polarizer + 0.15 film + 0.50 adhesive allowance
mn_bay_x_left    = -20.10; // 1.81 mm clear past nominal -18.29 mm header PCB edge
mn_bay_x_right   = 20.90;  // 1.19 mm clear past nominal +19.71 mm FPC PCB edge
mn_bay_y_top     = 6.42;   // 1.20 mm clear above nominal +5.22 mm top PCB edge
mn_bay_y_bot     = -7.98;  // 1.20 mm clear below nominal -6.78 mm bottom PCB edge
mn_ledge1_x0     = -15.04; // Header-side bare-FR4 front bridge [-15.04..-13.94] (x_pcb [-15.75..-14.65])
mn_ledge1_x1     = -13.94; // Clears front/rear header shroud (x_pcb<=-16.23) & 30.40 max glass (x_pcb>=-14.20)
mn_ledge2_x0     = 18.71;  // FPC-side outer bare-FR4 front shelf [+18.71..+20.90] (x_pcb>=+18.00, clears +17.45 FPC)
mn_sym_x         = 2.37;   // 180-deg rotational symmetry X center between Ledge 1 (-15.20) & Ledge 2 (+18.52)
mn_sym_y         = -0.78;  // 180-deg rotational symmetry Y center (PCB Y centerline)
mn_clamp_dx      = 16.86;  // Places CMN1 clamping lines at x_win = -14.49 (x_pcb -15.20) & +19.23 (x_pcb +18.52)
mn_boss_dy       = 11.20;  // Places M3 bosses above (+Y) and below (-Y) the 14.40 mm bay pocket
mn_slot_trv      = 2.40;   // CMN1 radial Y-slot travel (+/-1.20 mm)

/* [Shared Z-Datum, Fastener & Discrete Stack Parameters (mm)] */
pcb_seat_z       = 4.20;   // Bare-PCB front seat -> 4.20 - 1.40 = 2.80 mm front pocket depth
oled_boss_z      = 6.60;   // OLED M3 clamp boss top (6.60 - 1.20 jaw = 5.40 = 4.20 + 1.20 nom PCB)
mux_boss_z       = 6.00;   // SparkFun Mux M3 standoff seat (6.00 + 1.60 PCB + 2.60 MW1 = 10.20 mm)
boss_od_base     = 7.40;
boss_od_top      = 7.00;
m3_tap_d         = 2.82;   // Self-threading M3 pilot bore (OLED boss radial wall 1.90..2.69 mm; Mux post top 1.10..1.99 mm)
m3_clear_d       = 3.40;   // M3 clearance slot/hole width in clamps, MW1 spacer & forked shims
boss_blind_z     = 1.60;   // Solid front floor under blind bores (stop rule: tip_z must stay >= 2.20 mm)
clamp_tab_t      = 4.20;   // Clamp mounting-tab thickness (M3x8 gives 3.80..3.00 mm bite for b=0..0.8 mm)
clamp_jaw_drop   = 1.20;   // Stepped foot drop below boss; flat stack requires boss_shim - seat_shim = t_pcb - 1.20
clamp_slot_trv   = 3.00;   // Radial slot travel on CLG1/CSM1 (+/-1.50 mm/side)
custom_shim_t    = 0.60;   // Used only when part == "shim_custom" for non-standard measured PCBs

/* [SparkFun BOB-16784 TCA9548A Mux & Seeed XIAO ESP32-S3 Parameters (mm)] */
mux_cx           = 0.00;
mux_cy           = -67.20; // Lower holes at Y=-91.965 (7.235 mm clear of -99.20 inner bottom rim)
mux_pcb_w        = 35.56;
mux_pcb_h        = 54.61;
mux_hole_dx      = 15.24;
mux_hole_dy      = 24.765;
mux_spacer_t     = 2.60;

xiao_cy          = -70.00;
xiao_usb_edge_x  = -82.85; // Bare-PCB USB-end stop X (+3.15 mm from -86.00 outer wall, matching five-eye R1)
xiao_pcb_len     = 20.96;
xiao_pcb_wid     = 17.78;
xiao_pcb_t       = 1.25;
xiao_seat_z      = 6.20;
xiao_boss_x      = -55.15; // Preserves dx_edge = -6.74 mm so CXO1 is bitwise identical to five-eye R1
xiao_boss_y      = -68.50;

/* [Tri-Bay First-Fit Coupon Parameters (mm) — Large + Small + 0.91" Mouth] */
cpn_w            = 172.00;
cpn_h            = 68.00;
cpn_r            = 8.00;
cpn_rim_h        = 10.00;
cpn_lg_x         = -51.50;
cpn_sm_x         = 0.00;
cpn_mn_x         = 52.00;
cpn_bay_y        = 5.00;
cpn_mn_y         = 6.00;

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
    "faceplate", "coupon_six_screen",
    "clamp_large_oled", "clamp_small_oled", "clamp_mouth_oled",
    "clamp_xiao", "spacer_mux_2p6",
    "shim_0p4", "shim_0p8", "shim_custom",
    "ref_oled_large", "ref_oled_small", "ref_oled_mouth",
    "ref_mux", "ref_xiao", "assembly_preview"
];
assert(len([for (p = valid_parts) if (p == part) p]) == 1, str("Unknown part target: ", part));
assert(plate_w <= 250.0 && plate_h <= 250.0, "Faceplate exceeds Snapmaker U1 270x270 mm safe bed envelope");
assert(bezel_skin_z >= 1.00 && floor_z >= 1.60, "Front skin or floor too thin for face-down FDM printing");
assert(boss_blind_z >= 1.40, "M3 blind floor must stay >= 1.40 mm");
assert(pcb_seat_z - bezel_skin_z >= sm_front_env_max + 0.30, "Insufficient pocket depth for GME12864-11 max 3.50 mm envelope");
assert(pcb_seat_z - bezel_skin_z >= mn_front_env_max + 0.30, "Insufficient pocket depth for 0.91-inch mouth front envelope");
assert(abs((oled_boss_z - clamp_jaw_drop) - (pcb_seat_z + sm_pcb_nom_t)) < 0.001, "OLED boss/jaw Z mismatch at nominal 1.20 mm PCB");
assert(lg_pad_y_top0 >= (lg_glass_h / 2 - lg_act_off_y) + 0.80, "Large top corner pad encroaches on glass keepout");
assert(sm_pad_y_top0 >= (sm_glass_h / 2 - sm_act_off_y) + 0.80, "Small top corner pad encroaches on glass keepout");
assert(mn_ledge1_x1 <= (-mn_pcb_nom_w / 2 - mn_act_off_x + 5.00 - 0.40), "Mouth Ledge 1 encroaches on 30.0 mm glass keepout");
assert(mn_ledge2_x0 >= ( mn_pcb_nom_w / 2 - mn_act_off_x - 3.00 + 1.95), "Mouth Ledge 2 encroaches on front FPC fold keepout");
assert(clamp_slot_trv >= 2.00 && clamp_slot_trv <= 5.00, "clamp_slot_trv out of bounded adjustment range");
assert(custom_shim_t >= 0.20 && custom_shim_t <= 1.60, "custom_shim_t must lie in [0.20, 1.60] mm");

// ============================================================================
// DETERMINISTIC OS-INDEPENDENT MONOLINE BLOCK-STROKE LETTERING
// ============================================================================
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
    } else if (ch == "2") {
        bar2d(0, yt, w, h); bar2d(0, ym, w, ym + sw); bar2d(0, 0, w, sw);
        bar2d(xr, ym, w, h); bar2d(0, 0, sw, ym + sw);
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
// ADJUSTABLE EYE BAY MODULES (1.30" LARGE & 0.96" SMALL — CORNERS + BOSSES)
// ============================================================================
module oled_bay_pads_and_bosses(
    bay_w, bay_y_bot, bay_y_top,
    pad_x_in, pad_y_bot1, pad_y_top0,
    boss_dx, boss_stag_y, max_z = rim_h
) {
    by_mid = ((pad_y_top0 + bay_y_top) / 2 + (bay_y_bot + pad_y_bot1) / 2) / 2;

    translate([0, (bay_y_top + bay_y_bot) / 2, bezel_skin_z - 0.20])
        linear_extrude(height = pcb_seat_z - bezel_skin_z + 0.20)
            rrect2d(bay_w + 2.50, (bay_y_top - bay_y_bot) + 2.50, 2.00);

    zc = min(oled_boss_z, max_z);
    translate([-boss_dx, by_mid + boss_stag_y, 0]) m3_boss_solid(floor_z - 0.25, zc);
    translate([ boss_dx, by_mid - boss_stag_y, 0]) m3_boss_solid(floor_z - 0.25, zc);
}

module oled_bay_cuts(
    win_w, win_h, bay_w, bay_y_bot, bay_y_top,
    pad_x_in, pad_y_bot1, pad_y_top0,
    boss_dx, boss_stag_y, max_z = rim_h
) {
    by_mid = ((pad_y_top0 + bay_y_top) / 2 + (bay_y_bot + pad_y_bot1) / 2) / 2;
    bay_h = bay_y_top - bay_y_bot;
    bay_cy = (bay_y_top + bay_y_bot) / 2;
    zc = min(oled_boss_z, max_z);

    rrect_frustum(
        win_w + 2 * win_bevel, win_h + 2 * win_bevel, win_corner_r + win_bevel,
        win_w, win_h, win_corner_r,
        -eps, win_bevel + eps
    );
    translate([0, 0, win_bevel - eps])
        linear_extrude(height = bezel_skin_z - win_bevel + 0.10)
            rrect2d(win_w, win_h, win_corner_r);

    translate([0, bay_cy, bezel_skin_z])
        linear_extrude(height = max_z + 2.00)
            rrect2d(2 * pad_x_in, bay_h, 0.80);
    glass_band_h = pad_y_top0 - pad_y_bot1;
    glass_band_cy = (pad_y_top0 + pad_y_bot1) / 2;
    translate([0, glass_band_cy, bezel_skin_z])
        linear_extrude(height = max_z + 2.00)
            rrect2d(bay_w, glass_band_h, 0.80);

    translate([-boss_dx, by_mid + boss_stag_y, 0]) m3_boss_bore(zc);
    translate([ boss_dx, by_mid - boss_stag_y, 0]) m3_boss_bore(zc);
}

// ============================================================================
// ADJUSTABLE 0.91" MOUTH BAY MODULES (38x12 MM STRIP — BARE-FR4 LEDGES + BOSSES)
// ============================================================================
module mouth_bay_pads_and_bosses(max_z = rim_h) {
    bay_cx = (mn_bay_x_left + mn_bay_x_right) / 2;
    bay_cy = (mn_bay_y_bot + mn_bay_y_top) / 2;
    bay_w  = mn_bay_x_right - mn_bay_x_left;
    bay_h  = mn_bay_y_top - mn_bay_y_bot;
    zc     = min(oled_boss_z, max_z);

    // Monolithic bay block rising to pcb_seat_z (4.20 mm); subtracting the -X header
    // pin trench and the central glass+FPC pocket in mouth_bay_cuts() leaves Ledge 1
    // (1.10 mm wide bare-FR4 silkscreen bridge, X = -15.04..-13.94 mm) and Ledge 2
    // (2.19 mm wide outer bare FR-4 tip shelf, X = +18.71..+20.90 mm) fused into the skirt!
    translate([bay_cx, bay_cy, bezel_skin_z - 0.20])
        linear_extrude(height = pcb_seat_z - bezel_skin_z + 0.20)
            rrect2d(bay_w + 2.50, bay_h + 2.50, 2.00);

    // Two 180-deg rotationally symmetric M3 clamp bosses above (+Y) and below (-Y)
    translate([mn_sym_x - mn_clamp_dx, mn_sym_y + mn_boss_dy, 0]) m3_boss_solid(floor_z - 0.25, zc);
    translate([mn_sym_x + mn_clamp_dx, mn_sym_y - mn_boss_dy, 0]) m3_boss_solid(floor_z - 0.25, zc);
}

module mouth_bay_cuts(max_z = rim_h) {
    bay_cy = (mn_bay_y_bot + mn_bay_y_top) / 2;
    bay_h  = mn_bay_y_top - mn_bay_y_bot;
    zc     = min(oled_boss_z, max_z);

    // 1. Exterior 45-deg window bevel & vertical visible window throat (23.80 x 7.00 mm)
    rrect_frustum(
        mn_win_w + 2 * win_bevel, mn_win_h + 2 * win_bevel, win_corner_r + win_bevel,
        mn_win_w, mn_win_h, win_corner_r,
        -eps, win_bevel + eps
    );
    translate([0, 0, win_bevel - eps])
        linear_extrude(height = bezel_skin_z - win_bevel + 0.10)
            rrect2d(mn_win_w, mn_win_h, win_corner_r);

    // 2a. Header-end front pin/solder trench (X = -20.10 .. -15.04 mm, Z = 1.40 mm+)
    trench_w  = mn_ledge1_x0 - mn_bay_x_left;
    trench_cx = (mn_bay_x_left + mn_ledge1_x0) / 2;
    translate([trench_cx, bay_cy, bezel_skin_z])
        linear_extrude(height = max_z + 2.00)
            rrect2d(trench_w, bay_h, 0.55);

    // 2b. Central 2.80 mm deep glass + front hot-bar FPC pocket (X = -13.94 .. +18.71 mm, Z = 1.40 mm+)
    glass_pock_w  = mn_ledge2_x0 - mn_ledge1_x1;
    glass_pock_cx = (mn_ledge1_x1 + mn_ledge2_x0) / 2;
    translate([glass_pock_cx, bay_cy, bezel_skin_z])
        linear_extrude(height = max_z + 2.00)
            rrect2d(glass_pock_w, bay_h, 0.65);

    // 3. M3 blind pilot bores in Boss A (+Y) and Boss B (-Y)
    translate([mn_sym_x - mn_clamp_dx, mn_sym_y + mn_boss_dy, 0]) m3_boss_bore(zc);
    translate([mn_sym_x + mn_clamp_dx, mn_sym_y - mn_boss_dy, 0]) m3_boss_bore(zc);
}

// ============================================================================
// FULL SIX-SCREEN OPEN-BACK FACEPLATE ("faceplate" -> ID: X6F R1)
// ============================================================================
module xiao_six_screen_faceplate() {
    lg_xs = [lg_offset_x, -lg_offset_x]; // ch0 (LEFT, +X), ch5 (RIGHT, -X)
    sm_xs = [sm_offset_x, -sm_offset_x]; // ch1 (FOURTH, +X), ch6 (FIFTH, -X)
    mn_xs = [mn_offset_x, -mn_offset_x]; // ch4 (MOUTH1, +X), ch2 (MOUTH2, -X)

    // Cable strain-relief / captive strap arch coordinates (X, Y, rot_z)
    // Placed clear of all bay skirts, S04/S08 handles, and 14.5 mm Mux Qwiic corridors!
    tie_arches = [
        [ 70.00,  46.00, 90],   // Upper-left (+X) ch0/ch1 outer harness drop
        [-70.00,  46.00, 90],   // Upper-right (-X) ch5/ch6 outer harness drop
        [  0.00,  48.00,  0],   // Upper central tie / strap anchor between large eyes
        [ 70.00,   4.00, 90],   // Middle-left (+X) ch0/ch1/ch4 harness guide
        [-70.00,   4.00, 90],   // Middle-right (-X) ch5/ch6/ch2 harness guide
        [ 42.00, -44.00, 90],   // +X display bundle into Mux ch0..2 (>24 mm clear of Mux!)
        [-42.00, -44.00, 90],   // -X display bundle into Mux ch4..6 (>24 mm clear of Mux!)
        [-38.00, -82.00,  0],   // XIAO -> Mux upper MAIN J3 cable strain relief
        [ 52.00, -88.00,  0]    // External Qwiic controller (gamepad/IMU) strain relief
    ];

    // 4 Blind M3 rear stand / rig attachment bosses (Z = 8.00 mm)
    rig_mount_xy = [
        [ 72.00,  26.00],
        [-72.00,  26.00],
        [ 70.00, -88.00],
        [ 34.00, -88.00]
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

            // 2a. Row 1: 2x Large 1.30" SH1106 bays (ch0, ch5)
            for (bx = lg_xs)
                translate([bx, lg_row_y, 0])
                    oled_bay_pads_and_bosses(
                        lg_bay_w, lg_bay_y_bot, lg_bay_y_top,
                        lg_pad_x_in, lg_pad_y_bot1, lg_pad_y_top0,
                        lg_boss_dx, lg_boss_stag_y, rim_h
                    );

            // 2b. Row 2: 2x Small 0.96" GME12864-11 bays (ch1, ch6)
            for (bx = sm_xs)
                translate([bx, sm_row_y, 0])
                    oled_bay_pads_and_bosses(
                        sm_bay_w, sm_bay_y_bot, sm_bay_y_top,
                        sm_pad_x_in, sm_pad_y_bot1, sm_pad_y_top0,
                        sm_boss_dx, sm_boss_stag_y, rim_h
                    );

            // 2c. Row 3: 2x Mouth 0.91" Hosyond V1.6 / MC091GW bays (ch4, ch2)
            for (bx = mn_xs)
                translate([bx, mn_row_y, 0])
                    mouth_bay_pads_and_bosses(rim_h);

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
            translate([ lg_offset_x, 94.40, floor_z - 0.05])
                mono_label_3d("CH0", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([-lg_offset_x, 94.40, floor_z - 0.05])
                mono_label_3d("CH5", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([ 0.00, 40.00, floor_z - 0.05])
                mono_label_3d("CH6 CH1", cap_h = 3.20, std_w = 2.00, sw = 0.86, gap = 0.42, h_ext = 0.65);
            translate([ 61.50, -15.80, floor_z - 0.05])
                mono_label_3d("CH4", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([-61.50, -15.80, floor_z - 0.05])
                mono_label_3d("CH2", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
            translate([ 0.00, mux_cy, floor_z - 0.05])
                mono_label_3d("MUX", cap_h = 4.20, std_w = 2.65, sw = 0.90, gap = 0.58, h_ext = 0.65);
            translate([-70.00, -55.00, floor_z - 0.05])
                mono_label_3d("XIAO", cap_h = 4.20, std_w = 2.65, sw = 0.90, gap = 0.58, h_ext = 0.65);
            translate([ 54.00, -68.00, floor_z - 0.05])
                mono_label_3d("X6F R1", cap_h = 4.20, std_w = 2.65, sw = 0.90, gap = 0.58, h_ext = 0.65);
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
        for (bx = mn_xs)
            translate([bx, mn_row_y, 0])
                mouth_bay_cuts(rim_h);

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
        translate([plate_w / 2 - rim_w / 2, -70.00, 10.50 + 4.00])
            cube([rim_w + 3.00, 9.00, 8.00], center = true);

        for (a = tie_arches)
            translate([a[0], a[1], 0]) rotate([0, 0, a[2]]) rear_tie_arch_tunnel(floor_z - 0.10);

        for (p = rig_mount_xy)
            translate([p[0], p[1], 0]) m3_boss_bore(8.00);
    }
}

// ============================================================================
// TRI-BAY FIRST-FIT COUPON ("coupon_six_screen" -> ID: C6N R1)
// ============================================================================
// Includes 1:1 Large 1.30" + Small 0.96" + Mouth 0.91" retention bays, standalone
// M3x8 self-threading test boss, and captive 45-deg strap arch.
module fit_coupon_six_screen() {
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
            translate([cpn_mn_x, cpn_mn_y, 0])
                mouth_bay_pads_and_bosses(cpn_rim_h);

            // Standalone M3x8 self-threading test boss (Z = 6.60 mm) + 1 captive strap arch
            translate([ 26.00, -25.50, 0]) m3_boss_solid(floor_z - 0.25, oled_boss_z);
            translate([-24.00, -25.50, 0]) rear_tie_arch_solid(floor_z - 0.10);

            // Non-mating rear floor labels: C6N R1, LG SM, MN
            translate([-52.50, -26.80, floor_z - 0.05])
                mono_label_3d("C6N R1", cap_h = 3.80, std_w = 2.45, sw = 0.88, gap = 0.52, h_ext = 0.65);
            translate([  1.00, -26.80, floor_z - 0.05])
                mono_label_3d("LG SM", cap_h = 3.40, std_w = 2.20, sw = 0.88, gap = 0.48, h_ext = 0.65);
            translate([ 51.00, -26.80, floor_z - 0.05])
                mono_label_3d("MN", cap_h = 3.50, std_w = 2.30, sw = 0.88, gap = 0.50, h_ext = 0.65);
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
        translate([cpn_mn_x, cpn_mn_y, 0])
            mouth_bay_cuts(cpn_rim_h);

        translate([ 26.00, -25.50, 0]) m3_boss_bore(oled_boss_z);
        translate([-24.00, -25.50, 0]) rear_tie_arch_tunnel(floor_z - 0.10);
    }
}

// ============================================================================
// REPLACEABLE SLOTTED TWIN-CORNER EYE CLAMPS ("CLG1" & "CSM1" — UNCHANGED R1)
// ============================================================================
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

            for (vp = [vp_top, vp_bot])
                hull() {
                    translate([(u_pcb_nom - 0.45 + u_jaw_tip - 0.25) / 2, vp, clamp_tab_t - 0.10])
                        linear_extrude(height = 0.10)
                            rrect2d((u_jaw_tip - 0.25) - (u_pcb_nom - 0.45), 4.70, 0.80);
                    translate([(u_pcb_nom - 0.05 + u_jaw_tip - 0.25) / 2, vp, clamp_tab_t + clamp_jaw_drop - 0.02])
                        linear_extrude(height = 0.02)
                            rrect2d((u_jaw_tip - 0.25) - (u_pcb_nom - 0.05), 4.30, 0.70);
                }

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
    lg_half_v = ((lg_pad_y_top0 + lg_bay_y_top) / 2 - (lg_bay_y_bot + lg_pad_y_bot1) / 2) / 2;
    twin_corner_clamp_print(lg_half_v, lg_boss_stag_y, lg_boss_dx, lg_pcb_nom_w, lg_pad_x_in, "CLG1");
}

module clamp_small_oled() {
    sm_half_v = ((sm_pad_y_top0 + sm_bay_y_top) / 2 - (sm_bay_y_bot + sm_pad_y_bot1) / 2) / 2;
    twin_corner_clamp_print(sm_half_v, sm_boss_stag_y, sm_boss_dx, sm_pcb_nom_w, sm_pad_x_in, "CSM1");
}

// ============================================================================
// REPLACEABLE SLOTTED 0.91" MOUTH CLAMP ("CMN1" — NEW SIX-SCREEN PART)
// ============================================================================
// Printed flat on Z_print = 0 (top face down, zero supports):
//   - Installed at 0 deg on Boss A (-X Header side, +Y) and 180 deg on Boss B
//     (+X FPC side, -Y) after 180-deg X flip.
//   - 0.96 x 7.90 mm base tapering to 0.92 x 7.70 mm contact foot (Z_print = 4.10..5.40 mm)
//     bears geometrically over Ledge 1 (1.10 mm bare silkscreen FR-4) and Ledge 2
//     (2.19 mm outer bare FR-4 tip), crossing the PCB Y centerline on both ends
//     without contacting modeled glass, front FPC fold, rear SMDs, or 4-pin header joints.
//   - 5.60 mm wide inboard spine clears the -X 4-pin header shroud on Boss A and
//     hovers 1.20 mm above bare rear FR-4 on Boss B.
module clamp_mouth_oled() {
    difference() {
        union() {
            // Main 4.20 mm thick boss ear + inboard stiffening spine (Z_print = 0..4.20 mm)
            linear_extrude(height = clamp_tab_t) {
                hull() {
                    translate([0, -mn_slot_trv / 2]) circle(d = 7.40, $fn = 36);
                    translate([0,  mn_slot_trv / 2]) circle(d = 7.40, $fn = 36);
                    translate([2.32, 0.00]) rrect2d(5.60, 7.40, 1.20);
                }
                translate([2.32, 5.55])
                    rrect2d(5.60, 16.90, 1.15);
            }

            // Stepped bare-FR4 contact foot (Z_print = 4.10..5.40 mm, centered at x = 0.00, clears boss across full +/-1.20 mm Y-slot!)
            hull() {
                translate([0.00, 9.00, clamp_tab_t - 0.10])
                    linear_extrude(height = 0.10)
                        rrect2d(0.96, 7.90, 0.30);
                translate([0.00, 9.00, clamp_tab_t + clamp_jaw_drop - 0.02])
                    linear_extrude(height = 0.02)
                        rrect2d(0.92, 7.70, 0.28);
            }

            // Molded CMN1 ID on non-mating upward inboard spine face (clears slot & boss across full +/-1.20 mm travel!)
            translate([3.05, 8.95, clamp_tab_t - 0.05])
                rotate([0, 0, 90])
                    mono_label_3d("CMN1", cap_h = 2.60, std_w = 1.95, sw = 0.60, gap = 0.40, h_ext = 0.65);
        }

        // Radial M3 adjustment slot along Y (+/-1.20 mm)
        translate([0, 0, -eps])
            linear_extrude(height = clamp_tab_t + 1.00)
                hull() {
                    translate([0, -mn_slot_trv / 2]) circle(d = m3_clear_d, $fn = 28);
                    translate([0,  mn_slot_trv / 2]) circle(d = m3_clear_d, $fn = 28);
                }
    }
}

// ============================================================================
// SLOTTED XIAO ESP32-S3 BARE-END CLAMP ("CXO1" — UNCHANGED R1)
// ============================================================================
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
// DEDICATED 2.60 MM STEPPED MUX SPACER WASHER ("MW1" — UNCHANGED R1)
// ============================================================================
module spacer_mux_2p6() {
    difference() {
        union() {
            linear_extrude(height = 1.00)
                hull() {
                    circle(d = 6.20, $fn = 36);
                    translate([5.10, 0]) rrect2d(3.50, 6.80, 1.10);
                }
            translate([0, 0, 0.95])
                cylinder(d1 = 6.00, d2 = 5.60, h = mux_spacer_t - 0.95, $fn = 36);
            translate([4.45, 0, 0.95])
                rotate([0, 0, 90])
                    mono_label_3d("MW1", cap_h = 2.20, std_w = 1.75, sw = 0.86, gap = 0.36, h_ext = 0.65);
        }
        translate([0, 0, -eps])
            cylinder(d = m3_clear_d, h = mux_spacer_t + 1.00, $fn = 28);
    }
}

// ============================================================================
// COMPACT FORKED DUAL-ROLE Z-SHIMS ("S04" = 0.40 MM, "S08" = 0.80 MM, + CUSTOM)
// ============================================================================
module forked_z_shim(blade_t, code_txt) {
    h_tab = max(1.15, blade_t + 0.35);
    difference() {
        union() {
            translate([0.35, 0, 0])
                linear_extrude(height = blade_t)
                    rrect2d(7.30, 7.00, 0.85);
            translate([4.40, 1.80, 0])
                linear_extrude(height = blade_t)
                    rrect2d(2.40, 4.60, 0.60);
            translate([7.40, 3.05, 0])
                linear_extrude(height = h_tab)
                    rrect2d(7.20, 5.20, 0.90);
            translate([7.45, 3.05, h_tab - 0.05])
                mono_label_3d(code_txt, cap_h = 3.10, std_w = 1.85, sw = 0.86, gap = 0.36, h_ext = 0.60);
        }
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
module ref_oled_module(pcb_w, pcb_h, pcb_t, act_off_x, act_off_y, glass_w, glass_h, glass_off_x, glass_off_y, front_t, act_w, act_h) {
    color([0.10, 0.32, 0.58])
        translate([-act_off_x, -act_off_y, pcb_t / 2])
            cube([pcb_w, pcb_h, pcb_t], center = true);
    color([0.12, 0.14, 0.18])
        translate([-act_off_x + glass_off_x, -act_off_y + glass_off_y, -front_t / 2])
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
                translate([sx * mux_hole_dx, sy * mux_hole_dy, -0.50])
                    cylinder(d = 3.30, h = 3.00, $fn = 24);
        }
}

module ref_xiao_module() {
    color([0.12, 0.15, 0.18])
        translate([xiao_pcb_len / 2, 0, xiao_pcb_t / 2])
            cube([xiao_pcb_len, xiao_pcb_wid, xiao_pcb_t], center = true);
    color([0.76, 0.78, 0.82])
        translate([2.12, 0, xiao_pcb_t + 1.60])
            cube([7.30, 8.94, 3.20], center = true);
}

module assembly_preview() {
    color([0.94, 0.45, 0.14]) xiao_six_screen_faceplate();
    for (bx = [lg_offset_x, -lg_offset_x])
        translate([bx, lg_row_y, pcb_seat_z])
            ref_oled_module(lg_pcb_nom_w + ref_var_w, lg_pcb_nom_h + ref_var_h, lg_pcb_nom_t + ref_var_t, 0, lg_act_off_y, lg_glass_w, lg_glass_h, 0, 0, lg_front_env_max, lg_act_w, lg_act_h);
    for (bx = [sm_offset_x, -sm_offset_x])
        translate([bx, sm_row_y, pcb_seat_z])
            ref_oled_module(sm_pcb_nom_w + ref_var_w, sm_pcb_nom_h + ref_var_h, sm_pcb_nom_t + ref_var_t, 0, sm_act_off_y, sm_glass_w, sm_glass_h, 0, 0, sm_front_env_max, sm_act_w, sm_act_h);
    for (bx = [mn_offset_x, -mn_offset_x])
        translate([bx, mn_row_y, pcb_seat_z])
            ref_oled_module(mn_pcb_nom_w + ref_var_w, mn_pcb_nom_h + ref_var_h, mn_pcb_nom_t + ref_var_t, mn_act_off_x, mn_act_off_y, mn_glass_w, mn_glass_h, 1.00, -0.08, mn_front_env_max, mn_act_w, mn_act_h);
    translate([mux_cx, mux_cy, mux_boss_z]) rotate([0, 0, 180]) ref_mux_module();
    translate([xiao_usb_edge_x, xiao_cy, xiao_seat_z]) ref_xiao_module();
}

// ============================================================================
// PART DISPATCHER
// ============================================================================
if (part == "faceplate") {
    xiao_six_screen_faceplate();
} else if (part == "coupon_six_screen") {
    fit_coupon_six_screen();
} else if (part == "clamp_large_oled") {
    clamp_large_oled();
} else if (part == "clamp_small_oled") {
    clamp_small_oled();
} else if (part == "clamp_mouth_oled") {
    clamp_mouth_oled();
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
    ref_oled_module(lg_pcb_nom_w + ref_var_w, lg_pcb_nom_h + ref_var_h, lg_pcb_nom_t + ref_var_t, 0, lg_act_off_y, lg_glass_w, lg_glass_h, 0, 0, lg_front_env_max, lg_act_w, lg_act_h);
} else if (part == "ref_oled_small") {
    ref_oled_module(sm_pcb_nom_w + ref_var_w, sm_pcb_nom_h + ref_var_h, sm_pcb_nom_t + ref_var_t, 0, sm_act_off_y, sm_glass_w, sm_glass_h, 0, 0, sm_front_env_max, sm_act_w, sm_act_h);
} else if (part == "ref_oled_mouth") {
    ref_oled_module(mn_pcb_nom_w + ref_var_w, mn_pcb_nom_h + ref_var_h, mn_pcb_nom_t + ref_var_t, mn_act_off_x, mn_act_off_y, mn_glass_w, mn_glass_h, 1.00, -0.08, mn_front_env_max, mn_act_w, mn_act_h);
} else if (part == "ref_mux") {
    ref_mux_module();
} else if (part == "ref_xiao") {
    ref_xiao_module();
} else if (part == "assembly_preview") {
    assembly_preview();
}
