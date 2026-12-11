// ============================================================================
// sg90_neck_fit.scad — Three-SG90 Roomy-Pocket Desktop Face Prototype (R2)
//
// Revision R2 improvements (2026-12-11 coordinator & CAD review closure):
//   1. Single-arm supplied stock horns used consistently on ALL THREE axes
//      (Yaw, Pitch, Linked Eyebrows) for zero-spline-twist straight-line
//      insertion & reverse servicing with neighboring parts installed!
//   2. M1A_BASE (B1 R2) uses an open-bottom 45-deg ear-stop pocket so
//      pre-centered Servo 1 + pre-mounted single-arm horn H1 slides straight
//      UP from underneath into seated Y1 R2 (no twisting a seated spline!).
//   3. M2B_PITCH_CARRIER (P1 R2) uses an open-top vertical single-arm horn
//      capture channel so pre-centered Servo 2 + H2 slides straight DOWN into
//      N1 R2 + seated P1 R2 (and lifts straight out without removing P1/F1!).
//   4. M3_FACE_BROW_PIP (F1 R2) points BROW_L's rear single-arm horn crank
//      along +X (over Servo 3's body!) so pre-centered Servo 3 + H3 slides
//      straight FORWARD into F1 R2 from the open back (and pulls straight out
//      while F1 R2 remains snapped onto P1 R2!).
//   5. Explicit revision-unique physical part IDs (`R2`) on every printed part.
//   6. Reference hardware & 3-pin JR/Dupont plug meshes exported strictly for
//      non-printed assembly visualization and route collision verification
//      (NEVER placed on any print plate!).
//
// Functional Modules vs. Printed Pieces:
//   - 3 functional modules (M1 Yaw Base, M2 Pitch Neck, M3 Expressive Face)
//   - 5 structural print pieces (`m1a_base`, `m1b_yaw_turn`, `m2a_neck_yoke`,
//     `m2b_pitch_carrier`, `m3_face_brow_pip` [3 print-in-place bodies]) +
//     separate removable wedge shims (`shim_wedge_s1`, `shim_wedge_s2`).
//
// Attribution:
//   Unmodified 16 mm DUPLO geometry from cfinke/LEGO.scad (MIT license).
// ============================================================================

include <sg90_params.scad>
use <mono_label.scad>
use <../../modular-accessory-mounts/source/vendor/LEGO.scad>

part       = "preview";
yaw_deg    = 0;
pitch_deg  = 0;
brow_deg   = 0;
explode_mm = 0;

// ============================================================================
// UTILITY PRIMITIVES
// ============================================================================
module rbox(x0, x1, y0, y1, z0, z1, r = 2.0) {
    w = x1 - x0;
    d = y1 - y0;
    h = z1 - z0;
    rr = min(r, min(w, d) / 2 - 0.01);
    translate([x0, y0, z0])
        linear_extrude(height = h, convexity = 4)
            offset(r = rr) offset(r = -rr)
                square([w, d]);
}

module pip_chevron_pin(r_shaft = 3.2, r_lip = 4.6, h = 6.0, z_mid = 3.0, bed_chamf = pip_bed_chamfer) {
    dh = r_lip - r_shaft;
    pts = (bed_chamf > 0.01) ? [
        [0, 0], [r_shaft - bed_chamf, 0], [r_shaft, bed_chamf],
        [r_shaft, z_mid - dh], [r_lip, z_mid], [r_shaft, z_mid + dh],
        [r_shaft, h], [0, h]
    ] : [
        [0, 0], [r_shaft, 0],
        [r_shaft, z_mid - dh], [r_lip, z_mid], [r_shaft, z_mid + dh],
        [r_shaft, h], [0, h]
    ];
    rotate_extrude(convexity = 4) polygon(pts);
}

module pip_chevron_bore(r_shaft = 3.2, r_lip = 4.6, h = 6.0, z_mid = 3.0, g = pip_gap, bed_chamf = pip_bed_chamfer) {
    dh = r_lip - r_shaft;
    pts = (bed_chamf > 0.01) ? [
        [0, -0.2], [r_shaft + g + bed_chamf + 0.2, -0.2], [r_shaft + g, bed_chamf],
        [r_shaft + g, z_mid - dh - g], [r_lip + g, z_mid], [r_shaft + g, z_mid + dh + g],
        [r_shaft + g, h + 0.2], [0, h + 0.2]
    ] : [
        [0, -0.2], [r_shaft + g, -0.2],
        [r_shaft + g, z_mid - dh - g], [r_lip + g, z_mid], [r_shaft + g, z_mid + dh + g],
        [r_shaft + g, h + 0.2], [0, h + 0.2]
    ];
    rotate_extrude(convexity = 4) polygon(pts);
}

// ============================================================================
// NON-PRINTABLE REFERENCE HARDWARE ENVELOPES (NEVER ON PRINT PLATES!)
// Local servo origin (0,0,0) = spline axis at underside of ear flange.
// ============================================================================
module sg90_ref_body() {
    union() {
        translate([-sg90_shaft_offset, -sg90_body_w / 2, sg90_z_body_bot])
            cube([sg90_body_l, sg90_body_w, sg90_body_h]);
        translate([sg90_body_cx - sg90_ear_span / 2, -sg90_body_w / 2, 0])
            cube([sg90_ear_span, sg90_body_w, sg90_ear_thick]);
        translate([0, 0, sg90_z_body_top - 0.1])
            cylinder(d = sg90_turret_d, h = sg90_turret_h + 0.1);
        translate([sg90_sub_boss_dx, 0, sg90_z_body_top - 0.1])
            cylinder(d = sg90_sub_boss_d, h = sg90_turret_h - 0.6);
        translate([0, 0, sg90_z_turret_top - 0.1])
            cylinder(d = sg90_spline_d, h = sg90_spline_h + 0.1);
        translate([sg90_body_l - sg90_shaft_offset - 0.1, -sg90_wire_exit_w / 2, sg90_wire_z_bot])
            cube([4.0, sg90_wire_exit_w, sg90_wire_exit_h]);
    }
}

module sg90_ref_wire_stub(len_mm = 18.0) {
    translate([sg90_body_l - sg90_shaft_offset + 3.5, -2.2, sg90_wire_z_bot + 1.0])
        cube([len_mm, 4.4, 3.2]);
}

// Assumed 3-pin 2.54 mm JR/Dupont female plug housing (8.2 x 3.0 x 14.5 mm) for route checks
module sg90_ref_plug_box() {
    // Centered at origin: X = length (14.5), Y = width (8.2), Z = thickness (3.0)
    translate([-sg90_plug_l / 2, -sg90_plug_w / 2, -sg90_plug_t / 2])
        cube([sg90_plug_l, sg90_plug_w, sg90_plug_t]);
}

// Supplied stock single-arm white horn (local origin = spline axis at bottom of arm, arm along +X!)
module sg90_ref_horn_sgl_px() {
    difference() {
        union() {
            translate([0, 0, -2.0]) cylinder(d = horn_hub_d, h = horn_hub_h);
            hull() {
                cylinder(d = horn_arm_w_root, h = horn_arm_t);
                translate([horn_sgl_l - horn_arm_w_tip / 2, 0, 0])
                    cylinder(d = horn_arm_w_tip, h = horn_arm_t);
            }
        }
        translate([0, 0, -2.5]) cylinder(d = 2.2, h = 6.0);
    }
}

// Cutout cavity for supplied stock single-arm horn (arm along +X, hub at (0,0), opening faces z0)
module horn_sgl_capture_cut_px(c_side = horn_slot_c_nom, depth = 2.5, z0 = 0.0, extra_len = 2.0) {
    w_root = horn_arm_w_root + 2 * c_side;
    w_tip  = horn_arm_w_tip  + 2 * c_side;
    arm_l  = horn_sgl_l + extra_len;
    union() {
        translate([0, 0, z0 - 0.1]) cylinder(d = horn_hub_d + 2 * 0.80, h = depth + 0.2);
        hull() {
            translate([0, 0, z0 - 0.1]) cylinder(d = w_root, h = depth + 0.2);
            translate([arm_l - w_tip / 2, 0, z0 - 0.1]) cylinder(d = w_tip, h = depth + 0.2);
        }
    }
}

// Cutout cavity for supplied stock double-arm horn (tested on fit gauge HRN R2, arms along +/-Y)
module horn_dbl_capture_cut(c_side = horn_slot_c_nom, depth = 2.5, z0 = 0.0) {
    w_root = horn_arm_w_root + 2 * c_side;
    w_tip  = horn_arm_w_tip  + 2 * c_side;
    half_l = horn_dbl_half_l + 2.0;
    union() {
        translate([0, 0, z0 - 0.1]) cylinder(d = horn_hub_d + 2 * 0.80, h = depth + 0.2);
        for (sy = [-1, 1]) {
            hull() {
                translate([0, 0, z0 - 0.1]) cylinder(d = w_root, h = depth + 0.2);
                translate([0, sy * (half_l - w_tip / 2), z0 - 0.1]) cylinder(d = w_tip, h = depth + 0.2);
            }
        }
    }
}

// ============================================================================
// PRINTABLE SHIM / WEDGE SPACERS (`S1 R2`: 0.6->1.2 mm, `S2 R2`: 1.0->1.8 mm)
// ============================================================================
module shim_wedge_solid(t_tip = 0.60, t_top = 1.20, code = "S1") {
    w_shim = 13.0;
    h_shim = 15.5;
    tab_h  =  4.6;
    union() {
        hull() {
            translate([-w_shim / 2, 0, 0]) cube([w_shim, 0.8, t_tip]);
            translate([-w_shim / 2, h_shim - 0.8, 0]) cube([w_shim, 0.8, t_top]);
        }
        rbox(-w_shim / 2, w_shim / 2, h_shim - 0.5, h_shim + tab_h, 0, t_top + 1.4, 1.0);
        mono_emboss_top(code, 0, h_shim + tab_h / 2 - 0.1, t_top + 1.4, cap_h = 2.9, std_w = 1.9, sw = 0.86, gap = 0.42, relief = 0.50);
    }
}

// ============================================================================
// FIT PLATE PART 1: 3-POCKET SG90 CLEARANCE + EAR/GLUE/WIRE BLOCK (`PKT R2`)
// ============================================================================
module fit_pockets_solid() {
    p_cs   = [pocket_c_snug, pocket_c_roomy, pocket_c_wide];
    p_lbl1 = ["P.40", "P.75", "P1.1"];
    p_lbl2 = ["T.8",  "T1.5", "T2.2"];
    p_xs   = [-34.0, 0.0, 34.0];
    base_t = 2.6;
    wall_h = 18.0;

    difference() {
        union() {
            rbox(-52.0, 52.0, -25.0, 23.0, 0, base_t, 3.0);
            for (i = [0 : 2]) {
                cx = p_xs[i];
                c  = p_cs[i];
                pw = sg90_body_w + 2 * c;
                pl = sg90_body_l + 2 * c;
                rbox(cx - pw / 2 - 3.2, cx + pw / 2 + 3.2, -pl / 2 - 5.2, pl / 2 + 5.2, 0, wall_h, 2.0);
            }
            // Optional gentle compliant ear-retention lip on middle pocket P.75 (analytical strain 1.02%)
            translate([0, -(sg90_body_l / 2 + pocket_c_roomy + 5.2), 0]) {
                rbox(-3.6, 3.6, -2.2, 1.0, 0.0, wall_h + 4.8, 0.6);
                hull() {
                    rbox(-3.6, 3.6, -1.6, 0.1, wall_h + 2.8, wall_h + 3.0, 0.4);
                    rbox(-3.6, 3.6, -1.6, 0.95, wall_h + 3.7, wall_h + 4.1, 0.4);
                    rbox(-3.6, 3.6, -1.6, 0.1, wall_h + 4.6, wall_h + 4.8, 0.4);
                }
            }
            for (i = [0 : 2]) {
                mono_emboss_top(p_lbl1[i], p_xs[i], -21.2, base_t, cap_h = 3.4, std_w = 2.1, sw = 0.86, gap = 0.45, relief = 0.60);
                mono_emboss_top(p_lbl2[i], p_xs[i],  19.8, base_t, cap_h = 3.2, std_w = 2.0, sw = 0.86, gap = 0.45, relief = 0.60);
            }
            mono_emboss_top("R2", 46.5, -21.2, base_t, cap_h = 3.0, std_w = 1.9, sw = 0.86, gap = 0.42, relief = 0.60);
        }
        for (i = [0 : 2]) {
            cx = p_xs[i];
            c  = p_cs[i];
            pw = sg90_body_w + 2 * c;
            pl = sg90_body_l + 2 * c;
            translate([cx - pw / 2, -pl / 2, base_t]) cube([pw, pl, wall_h + 2.0]);
            translate([cx - wire_pass_w / 2, pl / 2 - 1.0, base_t]) cube([wire_pass_w, 12.0, wall_h + 2.0]);
            for (sx = [-1, 1]) {
                translate([cx + sx * (pw / 2 + 1.6) - 2.5, 0, 0])
                    hull() {
                        translate([0, -3.2, 3.6]) cube([5.0, 6.4, 4.2]);
                        translate([0, -0.5, 10.6]) cube([5.0, 1.0, 0.2]);
                    }
            }
        }
    }
}

// ============================================================================
// FIT PLATE PART 2: STOCK HORN CAPTURE GAUGE (`HRN R2`)
// Tests primary supplied SINGLE-ARM horn at +0.40 ("S.40") and +0.60 ("S.60")
// plus supplied DOUBLE-ARM horn comparator at +0.55 ("D.55") + Ø5.8 screw bores.
// ============================================================================
module fit_horns_solid() {
    plate_h = 5.4;
    difference() {
        union() {
            rbox(-27.0, 27.0, -23.0, 23.0, 0, plate_h, 3.0);
            mono_emboss_top("S.40", -16.0, -19.2, plate_h, cap_h = 3.2, std_w = 2.0, sw = 0.86, gap = 0.44, relief = 0.60);
            mono_emboss_top("S.60",   0.0, -19.2, plate_h, cap_h = 3.2, std_w = 2.0, sw = 0.86, gap = 0.44, relief = 0.60);
            mono_emboss_top("D.55",  16.0, -19.2, plate_h, cap_h = 3.2, std_w = 2.0, sw = 0.86, gap = 0.44, relief = 0.60);
            mono_emboss_top("R2",   -16.0,  18.8, plate_h, cap_h = 3.0, std_w = 1.9, sw = 0.86, gap = 0.42, relief = 0.60);
        }
        // Single-arm horn (+0.40 mm/side, pointing +Y)
        translate([-16.0, -7.5, 0]) {
            rotate([0, 0, 90]) horn_sgl_capture_cut_px(0.40, 2.5, plate_h - 2.5);
            translate([0, 0, -0.5]) cylinder(d = horn_screw_bore_d, h = plate_h + 1.5);
        }
        // Single-arm horn (+0.60 mm/side, pointing +Y — close to R2 default +0.55 mm/side!)
        translate([0.0, -7.5, 0]) {
            rotate([0, 0, 90]) horn_sgl_capture_cut_px(0.60, 2.5, plate_h - 2.5);
            translate([0, 0, -0.5]) cylinder(d = horn_screw_bore_d, h = plate_h + 1.5);
        }
        // Double-arm horn comparator (+0.55 mm/side)
        translate([16.0, 2.5, 0]) {
            horn_dbl_capture_cut(0.55, 2.5, plate_h - 2.5);
            translate([0, 0, -0.5]) cylinder(d = horn_screw_bore_d, h = plate_h + 1.5);
        }
    }
}

// ============================================================================
// REUSABLE PRINT-IN-PLACE LINKED EYEBROWS (Used in PIP R2 & F1 R2!)
// R2: BROW_L rear horn crank points along +X (over Servo 3 body!) so Servo 3 +
// pre-mounted single-arm horn H3 slides straight forward into F1 R2!
// ============================================================================
module linked_brow_left_local(with_horn_hub = false) {
    px = brow_pivot_x;
    h_bar = 3.6;
    z_soc0 = 4.2;
    h_soc  = 6.2; // Z_print = 4.2..10.4 mm
    pin_r = 2.10;
    wing_dx = 9.5;
    wing_dy = 3.2;

    difference() {
        union() {
            // Front sculpted eyebrow bar + nose coupler pin ON pivot centerline (0, 0)
            hull() {
                translate([-px, 0, 0]) cylinder(r = 3.1, h = h_bar);
                translate([-px - wing_dx, wing_dy, 0]) cylinder(r = 2.2, h = h_bar);
            }
            hull() {
                translate([-px, 0, 0]) cylinder(r = 3.1, h = h_bar);
                translate([-7.5, 0.0, 0]) cylinder(r = 2.0, h = h_bar);
            }
            hull() {
                translate([-7.5, 0.0, 0]) cylinder(r = 1.65, h = h_bar);
                translate([-2.5, 0.0, 0]) cylinder(r = 1.50, h = h_bar);
            }
            translate([0.0, 0.0, 0]) cylinder(r = pin_r, h = h_bar);
            hull() {
                translate([-2.5, 0.0, 0]) cylinder(r = 1.50, h = h_bar);
                translate([0.0, 0.0, 0]) cylinder(r = 1.60, h = h_bar);
            }
            // Single continuous 360-deg 45-deg chevron pivot stem (Z = 0..10.4 mm)
            translate([-px, 0, 0])
                pip_chevron_pin(r_shaft = 3.2, r_lip = 4.6, h = z_soc0 + h_soc, z_mid = z_soc0 + h_soc / 2, bed_chamf = 0.0);

            // 45-deg self-supporting flared rear single-arm horn crank pointing ALONG +X (over Servo 3 body!)
            // Grips H3 from r=0 to r=11.0 mm (open outer +X end lets H3's 17.5 mm tip extend cleanly inside Servo 3 pocket!)
            if (with_horn_hub) {
                z_hub0 = z_soc0 + h_soc; // 10.4 mm
                translate([-px, 0, z_hub0 - 0.5]) cylinder(r = 3.15, h = 1.2);
                hull() {
                    translate([-px, 0, z_hub0 + 0.4]) cylinder(r = 3.15, h = 0.2);
                    translate([-px, 0, 15.0]) cylinder(r = 5.5, h = 2.6);
                    translate([-px + 9.2, 0, 15.0]) cylinder(r = 4.3, h = 2.6);
                }
            }
        }
        // Front screwdriver access bore through Left Brow pivot center
        translate([-px, 0, -0.5]) cylinder(d = 5.4, h = with_horn_hub ? 19.0 : 12.0);
        if (with_horn_hub) {
            // Recessed single-arm horn capture pocket opening straight UP (+Z_print) pointing +X!
            translate([-px, 0, 15.0])
                horn_sgl_capture_cut_px(horn_slot_c_nom, 2.8, 0.0, extra_len = 2.0);
        }
    }
}

module linked_brow_right_local() {
    px = brow_pivot_x;
    h_bar = 3.6;
    z_soc0 = 4.2;
    h_soc  = 6.2;
    pin_r = 2.10;
    slot_r = pin_r + pip_gap; // 2.55 mm radius -> 5.10 mm radial U-fork slot
    wing_dx = 9.5;
    wing_dy = 3.2;

    difference() {
        union() {
            hull() {
                translate([px, 0, 0]) cylinder(r = 3.1, h = h_bar);
                translate([px + wing_dx, wing_dy, 0]) cylinder(r = 2.2, h = h_bar);
            }
            hull() {
                translate([px, 0, 0]) cylinder(r = 3.1, h = h_bar);
                translate([6.2, 0.0, 0]) cylinder(r = 3.8, h = h_bar);
            }
            hull() {
                translate([6.2, 0.0, 0]) cylinder(r = 3.9, h = h_bar);
                translate([0.2, 0.0, 0]) cylinder(r = 3.9, h = h_bar);
            }
            translate([px, 0, 0])
                pip_chevron_pin(r_shaft = 3.2, r_lip = 4.6, h = z_soc0 + h_soc, z_mid = z_soc0 + h_soc / 2, bed_chamf = 0.0);
        }
        hull() {
            translate([2.8, 0.0, -0.5]) cylinder(r = slot_r, h = h_bar + 1.0);
            translate([-5.5, 0.0, -0.5]) cylinder(r = slot_r, h = h_bar + 1.0);
        }
        translate([-6.0, -5.0, -0.5]) cube([4.4, 10.0, h_bar + 1.0]);
        translate([px, 0, -0.5]) cylinder(d = 3.2, h = z_soc0 + h_soc + 1.0);
    }
}

// FIT PLATE PART 3: PRINT-IN-PLACE DUAL CHEVRON PIVOT COUPON (`PIP R2`)
module fit_pip_pivot_solid() {
    z_soc0 = 4.2;
    h_soc  = 6.2;
    h_tot  = z_soc0 + h_soc;
    px = brow_pivot_x;

    difference() {
        union() {
            rbox(-33.5, 33.5, -17.5, -10.8, 0, h_tot, 2.0);
            rbox(-33.5, 33.5,  12.0,  16.5, 0, h_tot, 2.0);
            rbox(-33.5, -29.8, -17.5, 16.5, 0, h_tot, 1.5);
            rbox( 29.8,  33.5, -17.5, 16.5, 0, h_tot, 1.5);
            for (sx = [-1, 1]) {
                rbox(sx * px - 6.8, sx * px + 6.8, -12.0, 13.0, z_soc0, h_tot, 1.5);
            }
            mono_emboss_top("G.45 R2", 0, -14.15, h_tot, cap_h = 3.4, std_w = 2.1, sw = 0.86, gap = 0.45, relief = 0.60);
        }
        for (sx = [-1, 1]) {
            translate([sx * px, 0, z_soc0])
                pip_chevron_bore(r_shaft = 3.2, r_lip = 4.6, h = h_soc, z_mid = h_soc / 2, g = pip_gap, bed_chamf = 0.0);
        }
    }
    linked_brow_left_local(false);
    linked_brow_right_local();
}

// FIT PLATE PARTS 4/5: ESTABLISHED 16 MM DUPLO COMPARATOR (`DB2 R2` / `DP2 R2`)
module fit_duplo_base_solid() {
    difference() {
        block(width = 2, length = 2, height = 1, type = "baseplate", brand = "duplo",
              stud_type = "solid", stud_rescale = duplo_stud_scale);
        rotate([180, 0, 0])
            mono_deboss_top("DB2 R2", 0, 0, 0, cap_h = 4.6, std_w = 2.8, sw = 0.78, gap = 0.55, depth = 0.40);
    }
}

module fit_duplo_plate_solid() {
    union() {
        block(width = 2, length = 2, height = 0.5, type = "tile", brand = "duplo",
              block_bottom_type = "open", include_wall_splines = true, with_posts = true,
              stud_rescale = duplo_stud_scale);
        mono_emboss_top("DP2 R2", 0,  3.2, 9.60, cap_h = 4.2, std_w = 2.4, sw = 0.88, gap = 0.50, relief = 0.60);
        mono_emboss_top("16MM",   0, -3.4, 9.60, cap_h = 3.4, std_w = 2.2, sw = 0.88, gap = 0.50, relief = 0.60);
    }
}

// ============================================================================
// MODULE 1A: STATIONARY DESK BASE (`M1A_BASE` / ID `B1 R2`)
// R2: OPEN-BOTTOM Servo 1 cradle with 45-deg self-supporting ear-stop ledges at
// Z = 20.0 mm so pre-centered Servo 1 + pre-mounted single-arm horn H1 slides
// STRAIGHT UP (+Z) from underneath into seated Y1 R2 without twisting a spline!
// Prints flat right-side up (Z = 0..32.2 mm), Supports OFF!
// ============================================================================
module m1a_base_final() {
    c  = pocket_c_default; // +0.75 mm/side roomy pocket!
    pw = sg90_body_w + 2 * c;   // 14.00 mm (along X)
    // Servo 1 rotated -90 deg around Z: +X_s -> -Y_use (wire exits REAR -Y!)
    //   Body Y_use: [-17.0, +6.0] -> roomy pocket [-18.60, +6.75] (clears 17.5 mm single-arm horn H1 by 1.1 mm!)
    //   Ear span Y_use: [-21.75, +10.75] -> roomy ear entry [-22.65, +11.65] (34.30 mm!)
    y_body0 = -18.60;
    y_body1 =   6.75;
    y_ear0  = -(sg90_body_cx + sg90_ear_span / 2 + ear_span_c); // -22.65 mm
    y_ear1  = -(sg90_body_cx - sg90_ear_span / 2 - ear_span_c); // +11.65 mm
    z_ear_top = yaw_servo_ear_z + sg90_ear_thick;               //  20.00 mm (flat stop for top of ears!)

    r_track_in  = 24.5;
    r_track_out = 33.4;
    r_wall_out  = 39.0;
    r_ledge_in  = 29.8;
    ledge_half_ang = 34.0;

    union() {
        difference() {
            union() {
                rbox(-51.0, 51.0, -46.0, 46.0, 0, 4.0, 12.0);
                cylinder(r = r_wall_out, h = base_h);
                cylinder(r = r_track_out - 0.1, h = base_thrust_z);
                mono_emboss_top("B1 R2", -31.0, -37.0, 4.0, cap_h = 4.2, std_w = 2.4, sw = 0.88, gap = 0.50, relief = 0.60);
                mono_emboss_top("F",      35.5,  36.5, 4.0, cap_h = 4.4, std_w = 2.6, sw = 0.88, gap = 0.50, relief = 0.60);
            }
            // Bearing recess above thrust track
            translate([0, 0, base_thrust_z])
                cylinder(r = r_track_out, h = base_h - base_thrust_z + 1.0);
            // Hollow annular zone preserving central Servo 1 cradle walls (Z = 0..25.5 mm)
            difference() {
                translate([0, 0, 4.0]) cylinder(r = r_track_in, h = base_thrust_z + 1.0);
                // Keep outer collar around full ear-entry pocket up to Z = 25.5 mm?
                // Keep below Z = 22.0 mm (base_thrust_z) so Y1 skirt (R_in=25) & deck (Z=31) stay wide clear!
                rbox(-pw / 2 - 3.4, pw / 2 + 3.4, y_ear0 - 2.4, y_ear1 + 2.4, 0.0, base_thrust_z, 2.0);
            }
            // 1. OPEN-BOTTOM Servo 1 + Ear Entry Pocket (Z = -0.5..z_ear_top = 20.0 mm):
            //    Lets pre-centered Servo 1 + pre-mounted single-arm horn H1 slide straight UP from underneath!
            translate([-pw / 2, y_ear0, -0.5])
                cube([pw, y_ear1 - y_ear0, z_ear_top + 0.5]);

            // 2. Self-supporting 45-deg ear-stop transition (Z = 20.0..25.0 mm):
            //    Tapers inward at <= 45 deg from y_ear0..y_ear1 at Z=20.0 to y_body0..y_body1 at Z=24.8 mm!
            //    Flat ear top faces stop squarely at Z = 20.0 mm while H1 (Y in [-17.5, +3.7]) & turret pass straight up!
            hull() {
                translate([-pw / 2, y_ear0,  z_ear_top - 0.1]) cube([pw, y_ear1 - y_ear0, 0.2]);
                translate([-pw / 2, y_body0, z_ear_top + 4.9]) cube([pw, y_body1 - y_body0, 0.2]);
            }
            translate([-pw / 2, y_body0, z_ear_top])
                cube([pw, y_body1 - y_body0, base_h + 2.0]);

            // 3. Wide open-bottom REAR wire & full 3-pin JR plug exit corridor (-Y from pocket out back!)
            //    Open at Z = 0..10.5 mm + 45-deg vaulted ceiling -> 8.2x3.0x14.5 mm plug passes effortlessly!
            hull() {
                translate([-wire_pass_w / 2, -48.0, -0.5]) cube([wire_pass_w, 32.0, 11.0]);
                translate([-1.5, -48.0, 16.5]) cube([3.0, 32.0, 0.2]);
            }

            // 4. Two lower EXTERNAL hot-glue tack notches at the bottom-side of the cradle (Z = 4.2..11.2 mm,
            //    13+ mm below gearhead seam, shaft, horn, and yaw bearing!)
            for (sx = [-1, 1]) {
                translate([sx * (pw / 2 + 1.7) - 2.5, -5.5, 0])
                    hull() {
                        translate([0, -3.2, 4.2]) cube([5.0, 6.4, 4.0]);
                        translate([0, -0.5, 11.2]) cube([5.0, 1.0, 0.2]);
                    }
            }
        }

        // Opposing 45-deg self-supporting bayonet retention ledges at 0 and 180 deg (+/-34 deg)
        for (ang = [0, 180]) {
            rotate([0, 0, ang])
                intersection() {
                    linear_extrude(height = 33.0)
                        polygon([
                            [0, 0],
                            [45 * cos(-ledge_half_ang), 45 * sin(-ledge_half_ang)],
                            [45 * cos( ledge_half_ang), 45 * sin( ledge_half_ang)]
                        ]);
                    rotate_extrude(convexity = 4)
                        polygon([
                            [r_track_out - 0.05, 22.0],
                            [r_wall_out,         22.0],
                            [r_wall_out,         32.2],
                            [r_ledge_in,         32.2],
                            [r_ledge_in,         29.5],
                            [r_track_out - 0.05, 25.9]
                        ]);
                }
        }
    }
}

// ============================================================================
// MODULE 1B: TWIST-LOCK CAPTIVE YAW TURNTABLE (`M1B_YAW_TURN` / ID `Y1 R2`)
// R2: Underside capture pocket receives supplied SINGLE-ARM horn H1 pointing -Y!
// Prints flat right-side up (Supports OFF).
// ============================================================================
module m1b_yaw_turn_assembled() {
    z0 = yaw_turn_bot_z;
    z_deck = yaw_deck_top_z;
    r_skirt_in  = 25.0;
    r_skirt_out = 29.2;
    r_ear_out   = 32.8;
    ear_half_ang = 24.0;
    z_horn_plane = yaw_horn_z; // 31.0 mm

    difference() {
        union() {
            rotate_extrude(convexity = 4)
                polygon([
                    [r_skirt_in,  z0],
                    [r_skirt_out, z0],
                    [r_skirt_out, z_deck - 0.20],
                    [0.0,         z_deck - 0.20],
                    [0.0,         z_horn_plane],
                    [19.2,        z_horn_plane],
                    [r_skirt_in,  z_horn_plane - (r_skirt_in - 19.2)]
                ]);

            for (ang = [0, 180]) {
                rotate([0, 0, ang])
                    intersection() {
                        linear_extrude(height = z0 + 4.5)
                            polygon([
                                [0, 0],
                                [40 * cos(-ear_half_ang), 40 * sin(-ear_half_ang)],
                                [40 * cos( ear_half_ang), 40 * sin( ear_half_ang)]
                            ]);
                        rotate_extrude(convexity = 4)
                            polygon([
                                [27.5,            z0],
                                [r_ear_out,       z0],
                                [r_ear_out,       z0 + 2.4],
                                [r_ear_out - 0.6, z0 + 3.0],
                                [27.5,            z0 + 3.0]
                            ]);
                    }
            }

            translate([0, 0, z_deck - 2.60])
                block(width = 2, length = 2, height = 1, type = "baseplate", brand = "duplo",
                      stud_type = "solid", stud_rescale = duplo_stud_scale);

            mono_emboss_top("Y1 R2", 0, 22.2, z_deck - 0.20, cap_h = 3.8, std_w = 2.2, sw = 0.88, gap = 0.45, relief = 0.60);
        }

        // Underside recessed SINGLE-ARM horn capture channel pointing -Y (matches Servo 1 body!)
        translate([0, 0, z_horn_plane])
            rotate([0, 0, -90])
                horn_sgl_capture_cut_px(horn_slot_c_nom, 2.6, -0.1, extra_len = 2.0);

        // Central vertical Ø6.0 mm screwdriver bore straight down through DUPLO center!
        translate([0, 0, z_horn_plane - 0.5])
            cylinder(d = horn_screw_bore_d + 0.2, h = z_deck - z_horn_plane + 5.5);
    }
}

module m1b_yaw_turn_print() {
    translate([0, 0, -yaw_turn_bot_z]) m1b_yaw_turn_assembled();
}

// ============================================================================
// MODULE 2A: NECK PITCH YOKE (`M2A_NECK_YOKE` / ID `N1 R2`)
// Prints flat right-side up (Supports OFF).
// ============================================================================
module m2a_neck_yoke_final() {
    z0    = yaw_deck_top_z;
    c     = pocket_c_default;
    pw    = sg90_body_w + 2 * c;
    pl    = sg90_body_l + 2 * c;
    arm_x = yoke_arm_x;
    arm_t = yoke_arm_t;
    z_p   = pitch_axis_z;
    bore_d = pitch_trunnion_d + 2 * pitch_rad_gap;

    sx_ear_top    = pitch_servo_ear_x + sg90_ear_thick;          // -62.00 mm
    sx_bot        = pitch_servo_ear_x + sg90_z_body_bot;         // -80.50 mm
    sx_cradle_out = sx_bot - 2.4;                                // -82.90 mm
    sx_cradle_in  = sx_ear_top;                                  // -62.00 mm
    sz_bot        = z_p - (sg90_body_l - sg90_shaft_offset) - c; //  80.25 mm
    sz_top        = z_p + sg90_shaft_offset + c;                 // 104.75 mm

    difference() {
        union() {
            translate([0, 0, z0])
                block(width = 2, length = 2, height = 0.5, type = "tile", brand = "duplo",
                      block_bottom_type = "open", include_wall_splines = true, with_posts = true,
                      stud_rescale = duplo_stud_scale);

            for (sx = [-1, 1]) {
                x0 = sx < 0 ? -(arm_x + arm_t / 2) : 14.2;
                x1 = sx < 0 ? -14.2 : (arm_x + arm_t / 2);
                rbox(x0, x1, -11.5, 11.5, z0, z0 + 12.0, 2.5);
            }
            rbox(-15.70, 15.70, -15.70, 15.70, z0 + 8.8, z0 + 12.0, 2.0);

            for (sx = [-1, 1]) {
                x0 = sx < 0 ? -(arm_x + arm_t / 2) : (arm_x - arm_t / 2);
                x1 = sx < 0 ? -(arm_x - arm_t / 2) : (arm_x + arm_t / 2);
                rbox(x0, x1, -11.5, 11.5, z0, z_p, 2.0);
                translate([x0, 0, z_p])
                    rotate([0, 90, 0])
                        cylinder(r = 11.5, h = arm_t);
            }

            // Outboard 45-deg self-supporting Pitch SG90 Cradle arm on Left (-X)
            hull() {
                rbox(-(arm_x + arm_t / 2), -(arm_x - arm_t / 2), -10.5, 10.5, z0, z0 + 16.0, 2.0);
                rbox(sx_cradle_out, sx_cradle_in + 3.2, -(pw / 2 + 3.2), pw / 2 + 3.2, sz_bot - 3.0, sz_bot + 2.0, 2.0);
            }
            rbox(sx_cradle_out, sx_cradle_in + 3.2, -(pw / 2 + 3.2), pw / 2 + 3.2, sz_bot - 3.0, sz_top + 4.5, 2.0);

            mono_emboss_top("N1 R2", 0, 0, z0 + 12.0, cap_h = 4.2, std_w = 2.4, sw = 0.88, gap = 0.50, relief = 0.60);
        }

        // Left & Right Keyed C-Cup Pitch Bearings (Ø12.90 bore, 9.60 mm top entry throat)
        for (sx = [-1, 1]) {
            x0 = sx < 0 ? -(arm_x + arm_t / 2) - 0.5 : (arm_x - arm_t / 2) - 0.5;
            translate([x0, 0, z_p])
                rotate([0, 90, 0])
                    cylinder(d = bore_d, h = arm_t + 1.0);
            translate([x0, -4.80, z_p])
                cube([arm_t + 1.0, 9.60, 15.0]);
        }

        // Roomy open-top Pitch SG90 Cradle Pocket
        translate([sx_bot - 0.5, -pw / 2, sz_bot])
            cube([sx_ear_top - sx_bot + 0.6, pw, pl + 14.0]);
        translate([pitch_servo_ear_x - 0.4, -pw / 2, z_p - sg90_body_cx - sg90_ear_span / 2 - ear_span_c])
            cube([sg90_ear_thick + 0.5, pw, sg90_ear_span + 2 * ear_span_c + 14.0]);
        translate([sx_ear_top - 0.5, -pw / 2, sz_bot])
            cube([5.5, pw, pl + 14.0]);
        // Open bottom wire & full 3-pin JR plug exit chute straight down (-Z, 11.4 x 11.2 mm!)
        translate([sx_bot - 1.0, -wire_pass_w / 2, sz_bot - 18.0])
            cube([11.4, wire_pass_w, 20.0]);
        // Two lower external hot-glue tack windows on outer -X back wall (isolated 18+ mm from shaft/seams!)
        for (sy = [-1, 1]) {
            translate([sx_cradle_out - 0.5, sy * 3.8 - 2.2, sz_bot + 5.0])
                hull() {
                    cube([5.0, 4.4, 5.0]);
                    translate([0, 1.8, 7.0]) cube([5.0, 0.8, 0.2]);
                }
        }
        // Cylindrical clearance relief for P1's left horn plate & single-arm horn swing
        translate([-58.5, 0, z_p])
            rotate([0, 90, 0])
                cylinder(r = 20.5, h = 14.2);
    }
}

module m2a_neck_yoke_print() {
    translate([0, 0, -yaw_deck_top_z]) m2a_neck_yoke_final();
}

// ============================================================================
// MODULE 2B: KEYED PITCH CARRIER (`M2B_PITCH_CARRIER` / ID `P1 R2`)
// R2: Left outer plate has an OPEN-TOP VERTICAL SINGLE-ARM HORN CAPTURE CHANNEL
// pointing straight DOWN (-Z_local) so pre-centered Servo 2 + H2 slides straight
// DOWN into N1 R2 + seated P1 R2 (and lifts straight out for servicing!).
// Prints flat BACK-DOWN (Supports OFF).
// ============================================================================
module m2b_pitch_carrier_local() {
    y_back  = -5.20;
    y_deck  = m2b_duplo_y_deck;
    z_duplo = m2b_duplo_z_off;

    difference() {
        union() {
            rbox(-36.5, 36.5, y_back, y_deck - 0.20, -6.2, 5.4, 1.5);

            // Left & Right Double-D Keyed Cylindrical Trunnions ONLY at outboard ends (X <= -35.5 and X >= +35.5)
            // so the central spine front stays flush at Y = y_deck - 0.20 (zero protrusion into M3 DUPLO wall!)
            for (xr = [[-45.5, 10.5], [35.0, 9.5]]) {
                intersection() {
                    translate([xr[0], 0, 0]) rotate([0, 90, 0]) cylinder(d = pitch_trunnion_d, h = xr[1]);
                    translate([xr[0] - 0.5, y_back, -4.40]) cube([xr[1] + 1.0, 12.0, 8.80]);
                }
            }

            // Left Outboard Pitch Single-Arm Horn Capture Plate (X = -50.8..-45.0 mm, Z in [-20.0, +7.0] mm)
            // Compact: no wasted upper wing! Open top lets Servo 2 + pre-mounted H2 slide straight DOWN (-Z)!
            rbox(-50.8, -45.0, y_back, 4.80, -20.0, 7.0, 2.0);

            rbox(-15.70, 15.70, y_back, y_deck - 0.20, z_duplo - 15.70, 0.0, 2.0);

            translate([0, y_deck - 2.60, z_duplo])
                rotate([-90, 0, 0])
                    block(width = 2, length = 2, height = 1, type = "baseplate", brand = "duplo",
                          stud_type = "solid", stud_rescale = duplo_stud_scale);

            translate([0, y_deck - 0.20, 2.4])
                rotate([-90, 0, 0])
                    mono_emboss_top("P1 R2", 0, 0, 0, cap_h = 3.6, std_w = 2.2, sw = 0.88, gap = 0.45, relief = 0.60);
        }

        // Open-top vertical SINGLE-ARM horn capture channel on -X outer face (X = -50.8..-48.2 mm)!
        // Arm runs straight DOWN (-Z_local, Z = 0..-19.5 mm); top (Z = 0..+7.5 mm) opens straight UP for drop-in!
        translate([-50.8, 0, 0])
            rotate([0, 90, 0])
                rotate([0, 0, 90]) {
                    // Single-arm capture pointing along +X_rot = -Z_local!
                    // Wait: verify rotate([0,90,0]) * rotate([0,0,90]) on +X:
                    //   rotate([0,0,90]) maps +X -> +Y; rotate([0,90,0]) maps +Y -> +Y!
                    // Better: use rotate([0,90,0]) directly: +X_local -> -Z_world, +Z_local -> +X_world!
                }
        // Direct exact transform: rotate([0, 90, 0]) maps local +X -> -Z_pitch, local +Z -> +X_pitch!
        translate([-50.8, 0, 0])
            rotate([0, 90, 0]) {
                horn_sgl_capture_cut_px(horn_slot_c_nom, 2.6, -0.1, extra_len = 2.0);
                // Open top entry ramp (+Z_pitch = -X_local) so H2 hub & arm slide straight DOWN from above!
                translate([-8.5, -(horn_hub_d / 2 + 0.80), -0.1])
                    cube([8.5, horn_hub_d + 1.60, 2.8]);
            }
        // 45-deg self-supporting chamfer on +Y_local (top in print!) edge of groove -> ZERO overhangs!
        hull() {
            translate([-51.0, 3.3, -20.5]) cube([2.7, 0.5, 28.0]);
            translate([-51.0, 5.2, -20.5]) cube([0.3, 0.5, 28.0]);
        }

        // Straight-through Ø6.4 mm teardrop-crowned screwdriver bore along entire Pitch Axis (X = -52..+46 mm)!
        translate([-52.0, 0, 0])
            rotate([0, 90, 0])
                cylinder(d = 6.4, h = 98.0);
        translate([-52.0, 0, 0])
            rotate([0, 90, 0])
                linear_extrude(height = 98.0)
                    polygon([[-2.3, 2.2], [2.3, 2.2], [0, 4.5]]);
    }
}

module m2b_pitch_carrier_print() {
    translate([0, 0, 5.20])
        rotate([90, 0, 0])
            m2b_pitch_carrier_local();
}

// ============================================================================
// MODULE 3: PRINT-IN-PLACE EXPRESSIVE FACE + LINKED EYEBROWS (`F1 R2`)
// 1 print-in-place object containing 3 watertight bodies (FACE_BODY + BROW_L + BROW_R),
// printed FACE-DOWN, Supports OFF, 0 breakaway ties!
// R2: BROW_L horn crank & H3 point along +X (over Servo 3 body) so pre-centered
// Servo 3 + H3 slides straight FORWARD from the open back and services cleanly!
// ============================================================================
module m3_face_body_print_space() {
    z_soc0 = 4.2;
    h_soc  = 6.2;
    h_face = 10.4;
    c = pocket_c_default;
    pw = sg90_body_w + 2 * c; // 14.00 mm
    pl = sg90_body_l + 2 * c; // 24.50 mm
    px = brow_pivot_x;        // 15.50 mm
    pz = brow_pivot_z;        // 17.50 mm

    sx0 = -px - sg90_shaft_offset - c;                  // -22.25 mm
    sx1 = -px + (sg90_body_l - sg90_shaft_offset) + c;  //  +2.25 mm (widen slightly to +3.2 mm to clear H3 +17.5 mm tip!)
    sx1_horn = -px + horn_sgl_l + 1.8;                  //  +3.80 mm (clears 17.5 mm H3 + 1.8 mm margin!)
    sy0 = pz - pw / 2;                                  // +10.50 mm
    sy1 = pz + pw / 2;                                  // +24.50 mm
    s_ear_x0 = -px + sg90_body_cx - sg90_ear_span / 2 - ear_span_c; // -27.15 mm
    s_ear_x1 = -px + sg90_body_cx + sg90_ear_span / 2 + ear_span_c; //  +7.15 mm
    z_ear_shelf  = 27.70;
    z_cradle_top = 36.00;

    difference() {
        union() {
            rbox(-face_w / 2, face_w / 2, -37.0, 35.0, 0, 6.4, 10.0);
            for (sx = [-1, 1]) {
                rbox(sx * px - 6.8, sx * px + 6.8, pz - 11.5, pz + 13.0, z_soc0, h_face, 1.5);
            }
            rbox(-30.0, 30.0, pz + 10.5, 33.5, z_soc0, h_face, 2.0);
            rbox(-30.0, 30.0, pz - 13.5, pz - 10.2, z_soc0, h_face, 2.0);

            translate([0, m2b_duplo_z_off, 13.50])
                rotate([180, 0, 0])
                    block(width = 2, length = 2, height = 0.5, type = "tile", brand = "duplo",
                          block_bottom_type = "open", include_wall_splines = true, with_posts = true,
                          stud_rescale = duplo_stud_scale);

            // Rear Roomy Open-Back Expression SG90 Cradle (sy0 - 3.6 = +6.9 mm -> 1.5 mm clear above M2B spine +5.4 mm!)
            rbox(sx0 - 3.2, sx1_horn + 3.4, sy0 - 3.6, sy1 + 3.6, h_face - 1.0, z_cradle_top, 2.0);
            hull() {
                rbox(sx0 - 3.2, sx1_horn + 3.4, sy0 - 3.6, sy1 + 3.6, z_ear_shelf - 5.5, z_ear_shelf - 5.0, 2.0);
                rbox(s_ear_x0 - 3.0, s_ear_x1 + 3.0, sy0 - 3.6, sy1 + 3.6, z_ear_shelf, z_cradle_top, 2.0);
            }

            mono_emboss_top("F1 R2", -24.0, -24.5, 6.4, cap_h = 4.0, std_w = 2.2, sw = 0.88, gap = 0.45, relief = 0.60);
        }

        // Stylized eyes & gentle smile on front face
        for (sx = [-1, 1]) {
            translate([sx * eye_x, eye_z, -0.2])
                difference() {
                    cylinder(d = 16.4, h = 1.2);
                    cylinder(d = 13.0, h = 1.6);
                }
            translate([sx * eye_x, eye_z + 1.0, -0.2])
                cylinder(d = 6.8, h = 1.4);
        }
        translate([0, -13.5, -0.2])
            difference() {
                cylinder(r = 10.5, h = 1.2);
                cylinder(r = 8.4, h = 1.6);
                translate([-12, -3.2, -0.5]) cube([24, 16, 2.5]);
            }

        // Front forehead brow motion window (Z_print = -0.5..4.2 mm -> 0.60 mm clear behind 3.6 mm brows)
        rbox(-31.0, 31.0, pz - 10.6, pz + 12.0, -0.5, z_soc0, 3.0);
        rbox(-7.5, 7.5, pz - 9.0, pz + 9.5, -0.5, h_face + 0.5, 2.0);

        for (sx = [-1, 1]) {
            translate([sx * px, pz, z_soc0])
                pip_chevron_bore(r_shaft = 3.2, r_lip = 4.6, h = h_soc, z_mid = h_soc / 2, g = pip_gap, bed_chamf = 0.0);
        }

        // Rear Expression SG90 Cradle Pocket (straight-through from rear down to BROW_L crank!)
        // a) Main roomy servo + pre-mounted H3 insertion channel (Z_print = 10.4..38.0 mm):
        translate([sx0, sy0, h_face])
            cube([sx1_horn - sx0, pw, z_cradle_top - h_face + 2.0]);
        // b) Clean 45-deg vaulted +/-Y side relief along BROW_L crank & H3 swing zone (X in [-15.5, +4.7],
        //    Z_print = 10.4..19.2 mm) so crank & H3 tip swing +/-25 deg cleanly with >= 1.5 mm outer wall & ZERO overhang step!
        hull() {
            translate([-15.5, pz - 9.0, h_face]) cube([20.2, 18.0, 9.2]);
            translate([-15.5, pz - 4.5, 24.1])   cube([20.2,  9.0, 0.2]);
        }
        // c) Wider ear flange seat above z_ear_shelf (Z_print = 27.7..36.0 -> flat upward-facing ear stop!)
        translate([s_ear_x0, sy0, z_ear_shelf])
            cube([s_ear_x1 - s_ear_x0, pw, z_cradle_top - z_ear_shelf + 2.0]);
        // d) Wide +X wire & full 3-pin JR plug exit slot (open straight out +X at Z_print = 28.0..38.0!)
        translate([sx1_horn - 1.0, pz - wire_pass_w / 2, z_ear_shelf + 0.2])
            cube([14.0, wire_pass_w, z_cradle_top - z_ear_shelf + 2.0]);
        // e) Two external hot-glue tack notches on outer rear rim (Z_print = 30.2..38.0 mm, > 25 mm from brows!)
        for (sy = [-1, 1]) {
            translate([-11.0, pz + sy * (pw / 2 + 1.6) - 2.5, z_ear_shelf + 2.5])
                cube([6.4, 5.0, 8.0]);
        }
    }
}

module m3_brow_l_print_space(deg = 0) {
    translate([-brow_pivot_x, brow_pivot_z, 0])
        rotate([0, 0, deg])
            translate([brow_pivot_x, 0, 0])
                linked_brow_left_local(true);
}

module m3_brow_r_print_space(deg = 0) {
    r_deg = -atan2(sin(deg), 2 - cos(deg));
    translate([brow_pivot_x, brow_pivot_z, 0])
        rotate([0, 0, r_deg])
            translate([-brow_pivot_x, 0, 0])
                linked_brow_right_local();
}

module m3_face_brow_pip_print() {
    m3_face_body_print_space();
    m3_brow_l_print_space(0);
    m3_brow_r_print_space(0);
}

module m3_print_to_pitch_local() {
    translate([0, face_front_y, 0])
        rotate([90, 0, 0])
            children();
}

// ============================================================================
// KINEMATIC TRANSFORMS & PLACED REFERENCE HARDWARE (NON-PRINTING!)
// ============================================================================
module tx_yaw(deg = yaw_deg, dz = 0) {
    translate([0, 0, dz]) rotate([0, 0, deg]) children();
}

module tx_pitch(deg = pitch_deg, dz = 0) {
    translate([0, pitch_axis_y, pitch_axis_z + dz])
        rotate([deg, 0, 0])
            children();
}

module ref_servo_yaw_placed() {
    translate([0, 0, yaw_servo_ear_z])
        rotate([0, 0, -90])
            sg90_ref_body();
}

module ref_wire_yaw_placed() {
    translate([0, 0, yaw_servo_ear_z])
        rotate([0, 0, -90])
            sg90_ref_wire_stub(26.0);
}

module ref_horn_yaw_placed() {
    // Supplied single-arm stock horn H1 pointing -Y (aligned over Servo 1 body for straight bottom-up insertion!)
    translate([0, 0, yaw_horn_z])
        rotate([0, 0, -90])
            sg90_ref_horn_sgl_px();
}

module ref_servo_pitch_placed() {
    translate([pitch_servo_ear_x, 0, pitch_axis_z])
        rotate([0, 90, 0])
            sg90_ref_body();
}

module ref_wire_pitch_placed() {
    translate([pitch_servo_ear_x, 0, pitch_axis_z])
        rotate([0, 90, 0])
            sg90_ref_wire_stub(20.0);
}

module ref_horn_pitch_placed() {
    // Supplied single-arm stock horn H2 pointing -Z (aligned over Servo 2 body for straight top-down insertion!)
    // rotate([0, 90, 0]) maps +X_horn -> -Z_pitch, +Z_horn -> +X_pitch!
    translate([-50.5, 0, 0])
        rotate([0, 90, 0])
            sg90_ref_horn_sgl_px();
}

module ref_servo_exp_placed() {
    translate([-brow_pivot_x, face_front_y - 30.20, brow_pivot_z])
        rotate([-90, 0, 0])
            sg90_ref_body();
}

module ref_wire_exp_placed() {
    translate([-brow_pivot_x, face_front_y - 30.20, brow_pivot_z])
        rotate([-90, 0, 0])
            sg90_ref_wire_stub(18.0);
}

module ref_horn_exp_placed(deg = brow_deg) {
    // Supplied single-arm stock horn H3 pointing +X (aligned over Servo 3 body for straight rear-forward insertion!)
    m3_print_to_pitch_local()
        translate([-brow_pivot_x, brow_pivot_z, 17.20])
            rotate([0, 0, deg])
                rotate([180, 0, 0])
                    sg90_ref_horn_sgl_px();
}

module assembly_preview(exp = 0) {
    color("#6E8596") m1a_base_final();
    color("#145CA8") translate([0, 0, -exp * 0.8]) ref_servo_yaw_placed();
    color("#2A2F36") translate([0, 0, -exp * 0.8]) ref_wire_yaw_placed();

    tx_yaw(yaw_deg, exp * 0.6) {
        color("#246F84") m1b_yaw_turn_assembled();
        color("#F2F2EE") translate([0, 0, -exp * 0.4]) ref_horn_yaw_placed();

        translate([0, 0, exp * 1.3]) {
            color("#CC7222") m2a_neck_yoke_final();
            color("#145CA8") translate([0, 0, exp * 0.8]) ref_servo_pitch_placed();
            color("#2A2F36") translate([0, 0, exp * 0.8]) ref_wire_pitch_placed();

            tx_pitch(pitch_deg, exp * 0.8) {
                color("#B54228") m2b_pitch_carrier_local();
                color("#F2F2EE") translate([0, 0, exp * 0.4]) ref_horn_pitch_placed();

                translate([0, exp * 1.4, 0]) {
                    color("#D9C5A0") m3_print_to_pitch_local() m3_face_body_print_space();
                    color("#1F2E3E") m3_print_to_pitch_local() m3_brow_l_print_space(brow_deg);
                    color("#1F2E3E") m3_print_to_pitch_local() m3_brow_r_print_space(brow_deg);
                    color("#145CA8") translate([0, -exp * 0.8, 0]) ref_servo_exp_placed();
                    color("#2A2F36") translate([0, -exp * 0.8, 0]) ref_wire_exp_placed();
                    color("#F2F2EE") translate([0, -exp * 0.4, 0]) ref_horn_exp_placed(brow_deg);
                }
            }
        }
    }
}

// ============================================================================
// TOP-LEVEL DISPATCHER
// ============================================================================
if (part == "fit_pockets") {
    fit_pockets_solid();
} else if (part == "fit_shim_s1") {
    shim_wedge_solid(0.60, 1.20, "S1 R2");
} else if (part == "fit_shim_s2") {
    shim_wedge_solid(1.00, 1.80, "S2 R2");
} else if (part == "fit_horns") {
    fit_horns_solid();
} else if (part == "fit_pip_pivot") {
    fit_pip_pivot_solid();
} else if (part == "fit_duplo_base") {
    fit_duplo_base_solid();
} else if (part == "fit_duplo_plate") {
    fit_duplo_plate_solid();
} else if (part == "m1a_base") {
    m1a_base_final();
} else if (part == "m1b_yaw_turn") {
    m1b_yaw_turn_print();
} else if (part == "m2a_neck_yoke") {
    m2a_neck_yoke_print();
} else if (part == "m2b_pitch_carrier") {
    m2b_pitch_carrier_print();
} else if (part == "m3_face_brow_pip") {
    m3_face_brow_pip_print();
} else if (part == "asm_m1a_base") {
    m1a_base_final();
} else if (part == "asm_m1b_yaw_turn") {
    m1b_yaw_turn_assembled();
} else if (part == "asm_m2a_neck_yoke") {
    m2a_neck_yoke_final();
} else if (part == "asm_m2b_pitch_carrier") {
    m2b_pitch_carrier_local();
} else if (part == "asm_m3_face_body") {
    m3_print_to_pitch_local() m3_face_body_print_space();
} else if (part == "asm_m3_brow_l") {
    translate([brow_pivot_x, 0, -brow_pivot_z])
        m3_print_to_pitch_local()
            m3_brow_l_print_space(0);
} else if (part == "asm_m3_brow_r") {
    translate([-brow_pivot_x, 0, -brow_pivot_z])
        m3_print_to_pitch_local()
            m3_brow_r_print_space(0);
} else if (part == "asm_servo_yaw") {
    ref_servo_yaw_placed();
} else if (part == "asm_servo_pitch") {
    ref_servo_pitch_placed();
} else if (part == "asm_servo_exp") {
    ref_servo_exp_placed();
} else if (part == "asm_horn_yaw") {
    ref_horn_yaw_placed();
} else if (part == "asm_horn_pitch") {
    ref_horn_pitch_placed();
} else if (part == "asm_horn_exp") {
    translate([brow_pivot_x, 0, -brow_pivot_z])
        ref_horn_exp_placed(0);
} else if (part == "asm_wire_yaw") {
    ref_wire_yaw_placed();
} else if (part == "asm_wire_pitch") {
    ref_wire_pitch_placed();
} else if (part == "asm_wire_exp") {
    ref_wire_exp_placed();
} else if (part == "ref_plug_box") {
    sg90_ref_plug_box();
} else if (part == "preview") {
    assembly_preview(0);
} else if (part == "preview_exploded") {
    assembly_preview(explode_mm > 0 ? explode_mm : 26);
} else {
    assert(false, str("Unknown part: ", part));
}
