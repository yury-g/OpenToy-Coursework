// =============================================================================
// Retro Command Deck — R5 DUPLO Folding Saddle (Parametric Editable CAD)
// =============================================================================
// Owner-authorized R5 replacement (2026-12-12):
//   - Reuses existing printed SH1 R3 screen holder (59.03 g, completed Dec 12 00:23)
//     in rotating saddle cups — NO screen holder reprint.
//   - Preserves R4 Saddle localized captive print-in-place hinge modules (0.45 mm
//     radial / 0.60 mm axial nominal bearing allowance, printed upright at 98 deg,
//     22 mm tall, zero inserted pins/axle).
//   - Replaces fixed screw board stations & custom mounting grids with a TRUE
//     16.00 mm LEGO DUPLO-compatible stud/spline/tube clutch surface (12 x 7 = 84
//     hollow DUPLO studs, from OpenToy vendor/LEGO.scad, Christopher Finke, MIT).
//   - Removable functional DUPLO carriers:
//       * DK1 R5 (qty 3): 2 x 3 DUPLO carrier for Arduino ABX00107 Modulino Knob
//       * DP1 R5 (qty 1): 4 x 2 DUPLO carrier for Adafruit #5743 Mini Gamepad QT
//     Plus reserved 2 x 4 DUPLO space for future SparkFun COM-15168 (25.4 x 50.8 mm,
//     6 holes, sweep & cap — NOT installed hardware).
//   - LEGO and DUPLO are trademarks of the LEGO Group; no endorsement or stock-LEGO
//     physical qualification is implied.
// =============================================================================

use <../../r2-folding/cad/folding_deck.scad>
use <../../r3-stand/cad/stand_deck.scad>
use <../../../../modular-accessory-mounts/source/vendor/LEGO.scad>

$fn = 56;

part = "base";
gap = 0.45;  // Exact R4 Saddle nominal radial bearing allowance (0.60 mm axial)

// DUPLO deck parameters (12 x 7 = 84 hollow studs on 16.00 mm pitch)
duplo_cols = 12;
duplo_rows = 7;
duplo_pitch = 16.0;
duplo_stud_od = 9.40;       // Verified from LEGO.scad (brand="duplo", stud_rescale=1.00)
duplo_stud_id = 6.50;       // Authentic hollow DUPLO stud ID from LEGO.scad
duplo_stud_h  = 4.50;       // Exact DUPLO stud height from LEGO.scad
duplo_x0 = -88.0;           // Col 0 center (Col 11 = +88.0; outer stud span [-92.7, +92.7], brick span [-96, +96])
duplo_y0 =  20.0;           // Row 0 center (Row 6  = 116.0; outer brick span [12, 124])
deck_floor_z = 1.60;        // Thin-shell base floor top Z (identical to R4 Saddle)

// Carrier height stack (Z_pcb = 1.60 + 7.80 + 2.80 = 12.20 mm)
car_h_ratio = 0.375;        // 0.375 * 19.2 = 7.20 mm skirt (6.20 mm clutch cavity > 4.50 mm stud -> +1.70 mm top air!)
car_skirt_h = 7.20;
car_top_z   = 7.80;         // +0.60 mm top stiffener pad -> 1.60 mm solid roof above clutch cavity
car_st_h    = 2.80;         // Open underside solder clearance + 4.40 mm blind pilot depth for M3x6 / M2.5x6!

// Helpers (clean non-coplanar primitives)
module r5_box(x, y, z, w, d, h, r = 1.0) {
    rr = max(0.05, min(r, w / 2 - 0.05, d / 2 - 0.05));
    translate([x, y, z])
        linear_extrude(height = h, convexity = 6)
            offset(r = rr)
                square([w - 2 * rr, d - 2 * rr], center = true);
}

// =============================================================================
// 1. REUSED R4 SADDLE CAPTIVE PIP HINGES (`HL1 R5` / `HR1 R5`)
// =============================================================================
// Exact proven R4 Saddle conical trunnion bearing + SH1 R3 rotating saddle cups!
// Only physical ID updated to "S5" (flush debossed on base flange, away from mates).
module r5_hinge_foot() {
    difference() {
        hinge_base_body(gap, "");
        translate([0, -13.8, 21.6])
            linear_extrude(height = 1.0)
                text("S5", size = 3.4, font = "Liberation Mono:style=Bold",
                     halign = "center", valign = "center", $fn = 16);
    }
}

module r5_hinge_leaf(side = 1) {
    union() {
        intersection() {
            hinge_lid_body(0, gap);
            translate([-10, -10, -1]) cube([24, 20, 25]);
        }
        r5_box(17.45, 0, 0, 9.3, 6.0, 22.0, 0.6);
        // Exact R4 Saddle 25.30 mm mouth for SH1 R3 (24.40 mm depth -> 0.45 mm/face)
        r5_box(23.2, 0, 0, 3.6, 29.8, 22.0, 0.8);
        for (s = [-1, 1]) r5_box(29.0, s * 13.95, 0, 14.0, 2.6, 22.0, 0.8);
        // Side fence locates SH1 R3 outer end (+/-102 mm) with 0.60 mm/side allowance
        translate([0, 0, side > 0 ? 0 : 19.8])
            r5_box(31.0, 0, 0, 11.0, 27.6, 2.2, 0.85);
    }
}

module r5_hinge_left_print()  { r5_hinge_foot(); rotate(98) r5_hinge_leaf(-1); }
module r5_hinge_right_print() { r5_hinge_foot(); rotate(98) r5_hinge_leaf( 1); }

// =============================================================================
// 2. SB1 R5 — THIN-SHELL DUPLO FOLDING SADDLE BASE (12 x 7 = 84 HOLLOW STUDS)
// =============================================================================
// Hinge axis [0, 158.0, 59.0] (+2.0 mm over R4 so even tall 32 mm future COM-15168
// on a full-engagement DUPLO carrier clears folded SH1 R3 bezel at Z = 46.80 mm!).
// Front stops at X = +/-99.5 (X in +/-[96.9, 102.1]) sit strictly OUTSIDE the 12-col
// DUPLO brick envelope ([-96.0, +96.0]) while catching SH1 R3 outer walls cleanly!
module r5_duplo_studs_field() {
    // 84 authentic hollow DUPLO studs (Ø9.40 OD, Ø6.50 ID, 4.50 mm tall, top bevel 0.4 mm)
    // Built directly from verified LEGO.scad DUPLO stud parameters (stud_rescale = 1.00).
    for (ci = [0 : duplo_cols - 1]) {
        sx = duplo_x0 + ci * duplo_pitch;
        for (ri = [0 : duplo_rows - 1]) {
            sy = duplo_y0 + ri * duplo_pitch;
            translate([sx, sy, deck_floor_z - 0.15])
                difference() {
                    union() {
                        cylinder(d = duplo_stud_od, h = duplo_stud_h - 0.25 + 0.15);
                        translate([0, 0, duplo_stud_h - 0.25 + 0.15])
                            cylinder(d1 = duplo_stud_od, d2 = duplo_stud_od - 0.60, h = 0.25);
                    }
                    translate([0, 0, -0.5])
                        cylinder(d = duplo_stud_id, h = duplo_stud_h + 1.5);
                }
        }
    }
}

module sb1_r5_base_solid() {
    difference() {
        union() {
            // 1. Thin-shell rounded perimeter tub (238 x 172 x 12 mm, R15, 1.8 mm wall, 1.6 mm floor)
            difference() {
                r5_box(0, 86, 0, 238, 172, 12.0, 15.0);
                r5_box(0, 86, deck_floor_z, 234.4, 168.4, 18.0, 13.2);
                // Wide rear center cable exit notch (117 mm wide, open above Z=3.5)
                r5_box(0, 172, 3.5, 117, 10, 12.0, 2.0);
            }

            // 2. True 12 x 7 (84-stud) 16 mm LEGO DUPLO-compatible functional stud deck
            r5_duplo_studs_field();

            // 3. Left & Right hollow arched hinge pedestals (exact R4 pocket, +2.0 mm height -> axis Z=59.0)
            //    + Front folded-stop towers at X=+/-99.5 (strictly outside [-96, +96] DUPLO bay!)
            for (s = [-1, 1]) {
                translate([s * 93.8, 0, 0]) {
                    difference() {
                        r5_box(0, 153.5, 1.2, 27.0, 33.0, 47.0, 3.0);
                        r5_box(0, 156.0, 42.0, 22.7, 32.8, 10.0, 0.8);
                        translate([0, 144.2, 35.5]) cylinder(d = 2.75, h = 8.0);
                    }
                }
                // Front closed-stop pillar (top Z = 0.4 + 46.4 = 46.80 mm -> exact folded SH1 R3 bezel Z!)
                r5_box(s * 99.5, 29.0, 0.4, 5.2, 17.0, 46.4, 2.0);
                // Side floor stiffener web outside DUPLO bay (overlaps cleanly into stop & pedestal!)
                r5_box(s * 99.5, 87.0, 1.0, 2.4, 106.0, 3.0, 0.6);
            }

            // 4. Low rear stiffening rail between DUPLO deck (Y=124) & rear bus bay (Y=137)
            r5_box(0, 128.0, 1.1, 194.0, 2.0, 2.6, 0.6);

            // 5. Crisp embossed physical part ID ("SB1 R5 DUPLO") in open rear bus bay floor (away from studs!)
            translate([0, 140.0, deck_floor_z - 0.15])
                linear_extrude(height = 0.75, convexity = 6)
                    text("SB1 R5 DUPLO", size = 4.6, font = "Liberation Mono:style=Bold",
                         halign = "center", valign = "center", $fn = 16);
        }

        // --- SUBTRACTIVE LIGHTENING, HOLLOW STUDS, ARCHED TOWERS & WIRE PASS-THROUGHS ---

        // 1. Hollow arched windows through both rear hinge pedestals (45 deg self-supporting arch!)
        for (s = [-1, 1]) {
            translate([s * 93.8, 171.0, 0])
                rotate([90, 0, 0])
                    linear_extrude(height = 36.0)
                        polygon([[-10.8, -1], [10.8, -1], [10.8, 22.0], [0, 32.8], [-10.8, 22.0]]);
            // Hollow vertical lightening slot through front stop pillar (1.5 mm walls!)
            r5_box(s * 99.5, 29.0, -1.0, 2.2, 12.6, 44.5, 0.9);
        }

        // 2. Open-through hollow DUPLO stud bores (Ø6.50 mm straight through 1.60 mm floor -> huge PLA savings + wire ties!)
        for (ci = [0 : duplo_cols - 1]) {
            sx = duplo_x0 + ci * duplo_pitch;
            for (ri = [0 : duplo_rows - 1]) {
                sy = duplo_y0 + ri * duplo_pitch;
                translate([sx, sy, -0.5])
                    cylinder(d = duplo_stud_id, h = deck_floor_z + 1.0);
            }
        }

        // 3. Interstitial floor lightening holes centered inside DUPLO tube hollows (Ø6.4 mm -> leaves full Ø13.1 tube seat!)
        for (ci = [0 : duplo_cols - 2]) {
            tx = duplo_x0 + (ci + 0.5) * duplo_pitch;
            for (ri = [0 : duplo_rows - 2]) {
                ty = duplo_y0 + (ri + 0.5) * duplo_pitch;
                translate([tx, ty, -0.5])
                    cylinder(d = 6.40, h = deck_floor_z + 1.0);
            }
        }

        // 4. Perimeter & rear bus-bay underside lightening openings (keep perimeter web & ID pad intact)
        for (x = [-108, 108]) r5_box(x, 86, -1, 10, 74, 5, 3.5);
        for (x = [-54, -26, 26, 54]) r5_box(x, 155, -1, 20, 16, 5, 4);
        r5_box(0, 155, -1, 20, 16, 5, 4);
        for (x = [-64, -32, 0, 32, 64]) r5_box(x, 7.0, -1, 22, 6.0, 5, 2.5);
    }
}

// =============================================================================
// 3. REMOVABLE FUNCTIONAL DUPLO BOARD CARRIERS (`DK1 R5` & `DP1 R5`)
// =============================================================================
// Both carriers directly instantiate LEGO.scad `block(..., brand="duplo", type="tile",
// include_wall_splines=true, stud_rescale=1.0)` so underside outer walls, wall splines,
// and Ø13.10 mm clutch tubes are 100% genuine LEGO.scad DUPLO clutch geometry!
// Print upright flat on their skirt rim -> <= 7.75 mm internal bridges -> Supports OFF!

// DK1 R5: 2 x 3 DUPLO Carrier (31.8 x 47.8 mm) for Arduino ABX00107 Modulino Knob
module dk1_knob_carrier_solid() {
    difference() {
        union() {
            // Genuine LEGO.scad 2 x 3 DUPLO tile skirt (rotated so 2-stud=31.8 along X, 3-stud=47.8 along Y)
            rotate([0, 0, 90])
                block(width = 2, length = 3, height = car_h_ratio,
                      type = "tile", brand = "duplo",
                      include_wall_splines = true, stud_rescale = 1.0);

            // Top roof stiffener pad (inset 0.35 mm/side to avoid coplanar wall/fillet slivers; 1.60 mm total solid roof!)
            r5_box(0, 0, car_skirt_h - 0.2, 31.1, 47.1, car_top_z - (car_skirt_h - 0.2), 0.6);

            // 4x M3 PCB standoffs on exact 16 x 32 mm ABX00107 centers (2.80 mm open solder clearance!)
            for (sx = [-8.0, 8.0], sy = [-16.0, 16.0])
                translate([sx, sy, car_top_z - 0.2])
                    cylinder(d1 = 6.6, d2 = 5.8, h = car_st_h + 0.2);

            // 2x compact side alignment rails (leave front & rear +Y Qwiic ends 100% open!)
            for (sx = [-1, 1])
                r5_box(sx * (25.36 / 2 + 1.35), 0, car_top_z - 0.2, 1.9, 26.0, car_st_h + 1.8, 0.6);

            // Crisp physical ID ("DK1 R5") on top deck between standoffs (away from mating faces!)
            translate([0, 0, car_top_z - 0.15])
                linear_extrude(height = 0.65, convexity = 6)
                    text("DK1 R5", size = 3.6, font = "Liberation Mono:style=Bold",
                         halign = "center", valign = "center", $fn = 16);
        }
        // 4x blind Ø2.75 mm M3 pilot bores (depth 4.3 mm -> terminates cleanly at Z=6.30, NEVER enters clutch cavity!)
        for (sx = [-8.0, 8.0], sy = [-16.0, 16.0])
            translate([sx, sy, car_top_z + car_st_h - 4.3])
                cylinder(d = 2.75, h = 4.8);
    }
}

// DP1 R5: 4 x 2 DUPLO Carrier (63.8 x 31.8 mm) for Adafruit #5743 Mini I2C Gamepad QT
module dp1_gamepad_carrier_solid() {
    difference() {
        union() {
            // Genuine LEGO.scad 4 x 2 DUPLO tile skirt (4-stud=63.8 along X, 2-stud=31.8 along Y)
            block(width = 2, length = 4, height = car_h_ratio,
                  type = "tile", brand = "duplo",
                  include_wall_splines = true, stud_rescale = 1.0);

            // Top roof stiffener pad (inset 0.35 mm/side to avoid coplanar wall/fillet slivers; 1.60 mm total solid roof!)
            r5_box(0, 0, car_skirt_h - 0.2, 63.1, 31.1, car_top_z - (car_skirt_h - 0.2), 0.6);

            // 4x M2.5 PCB standoffs on exact 45.72 x 17.78 mm #5743 centers (2.80 mm open solder clearance!)
            for (sx = [-22.86, 22.86], sy = [-8.89, 8.89])
                translate([sx, sy, car_top_z - 0.2])
                    cylinder(d1 = 5.8, d2 = 5.0, h = car_st_h + 0.2);

            // 4x compact corner-side alignment bumpers (leave center rear CONN3 Qwiic exit 100% open!)
            for (sx = [-1, 1], sy = [-1, 1])
                r5_box(sx * (50.8 / 2 + 1.35), sy * 7.5, car_top_z - 0.2, 1.9, 5.5, car_st_h + 1.8, 0.6);

            // Crisp physical ID ("DP1 R5") on top deck center (away from mating faces!)
            translate([0, 0, car_top_z - 0.15])
                linear_extrude(height = 0.65, convexity = 6)
                    text("DP1 R5", size = 3.8, font = "Liberation Mono:style=Bold",
                         halign = "center", valign = "center", $fn = 16);
        }
        // 4x blind Ø2.20 mm M2.5 pilot bores (depth 4.3 mm -> terminates cleanly at Z=6.30, NEVER enters clutch cavity!)
        for (sx = [-22.86, 22.86], sy = [-8.89, 8.89])
            translate([sx, sy, car_top_z + car_st_h - 4.3])
                cylinder(d = 2.20, h = 4.8);
    }
}

// =============================================================================
// 4. FUTURE SPARKFUN COM-15168 RESERVATION ENVELOPE (NON-PRINT REFERENCE ONLY)
// =============================================================================
module r5_future_com15168_reserve() {
    union() {
        // Indicative 2 x 4 DUPLO future carrier silhouette (not printed on Plate 2)
        r5_box(0, 0, 0, 31.8, 63.8, car_top_z + car_st_h, 0.8);
        // Official EAGLE 25.4 x 50.8 mm PCB + 6 holes + thumbstick body + Ø46 sweep halo + 32 mm cap env
        translate([0, 0, car_top_z + car_st_h]) {
            ref_com15168_pcb_local();
            ref_com15168_env_local();
        }
    }
}

// =============================================================================
// TOP-LEVEL DISPATCH
// =============================================================================
if (part == "base")           sb1_r5_base_solid();
else if (part == "left")      r5_hinge_left_print();
else if (part == "right")     r5_hinge_right_print();
else if (part == "fixed")     r5_hinge_foot();
else if (part == "leafL")     r5_hinge_leaf(-1);
else if (part == "leafR")     r5_hinge_leaf(1);
else if (part == "dk1")       dk1_knob_carrier_solid();
else if (part == "dp1")       dp1_gamepad_carrier_solid();
else if (part == "board")     ref_abx00107_pcb_local();
else if (part == "shaft")     ref_abx00107_shaft_local();
else if (part == "knob")      ref_abx00107_cap_local();
else if (part == "reserve")   r5_future_com15168_reserve();
else assert(false, str("Unknown R5 part: ", part));
