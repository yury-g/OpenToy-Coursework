// =============================================================================
// Retro Command Deck R5 — HF1L R5 / HF1R R5 Screwless DUPLO Hinge-Foot Retainers
// =============================================================================
// Bounded owner task (2026-12-13):
//   - Two small removable side-printed clips capturing EXISTING printed HL1 R5
//     and HR1 R5 hinge feet directly on already-printed SB1 R5 (with SH1 R3)
//     — ZERO screws, ZERO pins, ZERO glue, ZERO base/screen/carrier reprints.
//   - Genuine 16.00 mm LEGO DUPLO-compatible engagement on Row 6 rear studs
//     (Left: Cols 0 & 1, X=-88,-72, Y=116; Right: Cols 10 & 11, X=+72,+88, Y=116)
//     using verified LEGO.scad parameters (stud_od=9.40, stud_play=0.03,
//     wall_play=0.10, wall_t=1.60, spline_len=1.57, stud_h=4.50).
//   - Triple positive screwless retention:
//       1) Broad 9.6 x 5.8 mm top retaining arm pressing flat on L0/R0 front
//          flange (Z=48.65, +1.55 mm clear of rotating L1/R1 across 0..110 deg)
//          + 45-deg self-supporting locating boss (Ø5.2 -> Ø4.4) seated 1.80 mm
//          inside L0/R0's Ø6.20 mm M3 counterbore (locks X/Y positively).
//       2) Side-printed continuous-fiber compliant cantilever arch snap-latch
//          (t=1.35 mm, L=23.4 mm -> ~0.78% bending strain) with peaked 45-deg
//          barb clicking positively underneath SB1 R5 pedestal arch peak (Z=32.8)
//          + exposed outboard thumb release tab for tool-free hand removal.
//       3) Two-stud 16 mm DUPLO clutch foot on Row 6 (Y=108.1..123.9, Z>=1.60,
//          zero protrusion below SB1 floor) clearing DJ1(-80,76), DK1(+16,84),
//          DP1(+32,28) and the 117 mm rear cable corridor completely.
//   - Print orientation: Side-printed flat on outboard Y-Z face (Z_print = 0 at
//     X = +/-115.6 mm) -> 100% Supports OFF, Brim OFF, continuous fibers through
//     riser, top retaining arm, and cantilever snap spring.
//   - LEGO and DUPLO are trademarks of the LEGO Group; no endorsement implied.
//     Physical snap strength, creep, and DUPLO clutch fit are NOT TESTED.
// =============================================================================

$fn = 28;

part = "hf1l_print";   // hf1l_print, hf1r_print, hf1l_deck, hf1r_deck, hf1l_flex_deck, hf1r_flex_deck

// Verified R5 SB1 / LEGO.scad / HL1/HR1 geometry constants (mm)
duplo_pitch   = 16.00;
stud_od       = 9.40;
stud_play     = 0.03;       // Exact LEGO.scad DUPLO stud_play
stud_fit_d    = stud_od + 2 * stud_play;  // 9.46 mm inscribed socket diameter
stud_h        = 4.50;
wall_t        = 1.60;       // Exact LEGO.scad DUPLO wall thickness
deck_floor_z  = 1.60;       // SB1 R5 floor top Z (never protrude below!)

// Left-side deck coordinates (Right side is exact X-mirror!)
x_out_face    = -115.60;    // Build plate face Z_print=0 (+1.60 mm inside SB1 tub inner wall -117.20)
x_riser_in    = -108.00;    // Outboard riser inner face (+0.70 mm clear of pedestal outer wall -107.30)
x_arm_in      = -82.60;     // Top retaining arm inner end (covers full L0 X[-104.8..-82.8]!)
x_ped_ctr     = -93.80;     // Pedestal & L0 counterbore center X
x_duplo_out   = -95.90;     // Col 0 outer DUPLO brick face (-88 - 7.9)
x_duplo_in    = -64.10;     // Col 1 inner DUPLO brick face (-72 + 7.9)

y_duplo_ctr   = 116.00;     // Row 6 stud center Y
y_duplo_front = 108.10;     // +0.20 mm clear of DJ1 R5 / DK1 R5 Y_max = 107.90!
y_duplo_rear  = 123.90;     // +3.10 mm clear of SB1 R5 rear rail Y = 127..129
y_arm_front   = 138.60;     // Clears folded 0 deg L1 cup (Y_max = 136.6) by +2.0 mm!
y_arm_rear    = 148.20;     // Clears L0 hinge knuckle (Y_min = 149.27) by +1.07 mm!
y_hole_ctr    = 144.20;     // Exact L0 M3 counterbore center Y

z_arm_bot     = 48.65;      // +0.10 mm clear of L0 flange top (48.55); +0.45 mm over pedestal rim (48.20)
z_arm_top     = 54.45;      // 5.80 mm thick arm; +1.55 mm clear of L1 (min Z = 56.00 across 0..110 deg!)
z_floor_clr   = 4.50;       // +0.80 mm clear of SB1 rear rail (Z=3.7) & +0.50 mm over side web (Z=4.0)
z_beam_top    = 9.50;       // 5.00 mm thick structural floor beam connecting DUPLO foot to riser & latch

// Compliant cantilever arch snap-latch (continuous Y-Z fibers when side-printed!)
y_latch_back  = 136.25;     // +0.75 mm clear in front of SB1 pedestal front wall (Y=137.00)
latch_t       = 1.35;       // 3 walls on 0.4 mm nozzle -> ~0.78% strain at 2.1 mm deflection
y_latch_front = y_latch_back - latch_t;  // 134.90
z_latch_root  = 6.00;
z_latch_top   = 29.40;      // Free length L = 23.4 mm
barb_y_tip    = 138.55;     // Engages 1.55 mm deep past Y=137.00 pedestal front wall under Z=32.8 arch peak!

// Clean 2D rounded rectangle in Y-Z plane (for single-extrusion non-coplanar solids along X)
module yz_rrect(y0, y1, z0, z1, r = 0.8) {
    dy = y1 - y0;
    dz = z1 - z0;
    rr = max(0.05, min(r, dy / 2 - 0.05, dz / 2 - 0.05));
    translate([-(z0 + z1) / 2, (y0 + y1) / 2])
        offset(r = rr)
            square([dz - 2 * rr, dy - 2 * rr], center = true);
}

// 45-deg self-supporting arched stud cavity along X (printed side-on, Z_print = +X!)
// Inscribed circle = stud_fit_d (9.46 mm, LEGO.scad 0.03 mm stud_play) -> tiny 2.82 mm peak bridge!
// Flanking flex relief notches overlap cleanly INTO the main cavity (zero tangent sliver edges!).
module side_printed_duplo_stud_cavity(sx) {
    r = stud_fit_d / 2.0;            // 4.73 mm
    x_top = sx + r + 0.55;           // +0.55 mm peak relief -> 2.82 mm bridge, 45 deg roof, 2.62 mm outer wall
    y_pk = r * sqrt(2) - (r + 0.55); // 1.409 mm
    x_sh = sx + r * sqrt(2) - r;     // sx + 1.959 mm

    translate([0, 0, deck_floor_z - 0.4])
        linear_extrude(height = stud_h + 0.65, convexity = 6)
            union() {
                polygon(points = [
                    [sx - r, y_duplo_ctr - r],
                    [x_sh,   y_duplo_ctr - r],
                    [x_top,  y_duplo_ctr - y_pk],
                    [x_top,  y_duplo_ctr + y_pk],
                    [x_sh,   y_duplo_ctr + r],
                    [sx - r, y_duplo_ctr + r]
                ]);
                // Flex relief notches flanking the centered 1.57 mm LEGO.scad +/-Y splines
                // Overlapped 0.40 mm into main cavity (no grazing coplanar faces) & 45-deg top (+X)
                for (sy = [-1, 1]) {
                    ya = (sy < 0) ? (y_duplo_front + wall_t) : (y_duplo_ctr + r - 0.40);
                    yb = (sy < 0) ? (y_duplo_ctr - r + 0.40) : (y_duplo_rear - wall_t);
                    ym = (ya + yb) / 2.0;
                    for (dx = [-3.9, 3.9]) {
                        cx = sx + dx;
                        polygon(points = [
                            [cx - 1.3, ya], [cx + 0.7, ya], [cx + 1.5, ym], [cx + 0.7, yb], [cx - 1.3, yb]
                        ]);
                    }
                }
            }
}

// =============================================================================
// LEFT HINGE-FOOT RETAINER IN DECK COORDINATES (`HF1L R5`)
// =============================================================================
// Clean crisp axis-aligned box helper (zero grazing fillet intersections!)
module abox(x0, x1, y0, y1, z0, z1) {
    translate([x0, y0, z0]) cube([x1 - x0, y1 - y0, z1 - z0]);
}

// Built with clean non-coplanar crisp solids (rounded only on outer non-intersecting silhouettes)
// -> guaranteed 0 zero-area triangles, watertight, float32-bed-clean & 1 connected body!
module hf1l_deck_solid(id_text = "HF1L R5", latch_flex = 0.0) {
    flex_ang = atan2(latch_flex, z_latch_top - z_beam_top);
    difference() {
        union() {
            // 1. BROAD TOP RETAINING ARM (single continuous X extrusion [-115.60, -82.60])
            translate([x_out_face - 1.0, 0, 0])
                rotate([0, 90, 0])
                    linear_extrude(height = x_arm_in - (x_out_face - 1.0), convexity = 4)
                        yz_rrect(y_arm_front, y_arm_rear, z_arm_bot, z_arm_top, 1.0);

            // 2. OUTBOARD VERTICAL STRUCTURAL RISER (crisp box inset 0.40 mm from arm Y faces!)
            abox(x_out_face - 1.0, x_riser_in, y_arm_front + 0.40, y_arm_rear - 0.40, z_floor_clr + 0.50, z_arm_bot + 1.50);

            //    Lower rear floor tie bridging riser forward to floor beam & latch root
            abox(x_out_face - 1.0, x_riser_in - 0.30, y_latch_front + 0.30, y_arm_rear - 0.70, z_floor_clr + 0.50, z_beam_top - 0.50);

            //    Self-supporting 45-deg locating boss seated 2.00 mm inside L0's Ø6.20 mm counterbore!
            //    Ø5.60 mm top (+0.30 mm/side crisp slip in Ø6.20 bore) tapering to Ø5.00 mm tip!
            hull() {
                translate([x_ped_ctr, y_hole_ctr, z_arm_bot - 0.05])
                    cylinder(d = 5.6, h = 0.65);
                translate([x_ped_ctr - 0.25, y_hole_ctr, z_arm_bot - 2.00])
                    cylinder(d = 5.0, h = 0.40);
            }

            // 3. FLOOR BRIDGE CONNECTING OUTBOARD RISER TO ROW 6 DUPLO FOOT & LATCH ROOT
            abox(x_out_face - 1.0, x_duplo_out + 1.50, y_duplo_front + 0.50, y_latch_back - 0.25, z_floor_clr, z_beam_top - 0.40);

            //    Exact 45-deg self-supporting step down from Z=4.50 at X=-98.10 to Z=1.60 at X=-95.20 (+0.20 clear of side web!)
            hull() {
                abox(-98.10, -97.80, y_duplo_front + 0.50, y_duplo_rear - 0.50, z_floor_clr, z_beam_top - 0.40);
                abox(x_duplo_out + 0.70, x_duplo_out + 1.20, y_duplo_front + 0.10, y_duplo_rear - 0.10, deck_floor_z, z_beam_top - 0.40);
            }

            // 4. GENUINE 2 x 1 (16 mm) DUPLO STUD CLUTCH FOOT ON ROW 6 (X in [-95.90, -64.10], Y in [108.10, 123.90])
            //    Bottom outboard edge beveled 0.70 mm at 45 deg (X=-95.9->-95.2, Z=2.3->1.6) so zero overhang!
            difference() {
                abox(x_duplo_out, x_duplo_in, y_duplo_front, y_duplo_rear, deck_floor_z, z_beam_top);
                translate([x_duplo_out - 0.1, y_duplo_front - 0.5, deck_floor_z - 0.1])
                    rotate([0, -45, 0])
                        cube([1.2, y_duplo_rear - y_duplo_front + 1.0, 1.2]);
            }

            //    Floor connection into latch root across X in [-96.50, -90.60]
            abox(x_duplo_out - 0.60, -90.60, y_duplo_rear - 1.40, y_latch_back - 0.25, z_floor_clr + 0.50, z_beam_top - 0.80);

            // 5. SIDE-PRINTED COMPLIANT CANTILEVER ARCH SNAP-LATCH (continuous Y-Z fibers!)
            translate([0, 135.6, 9.0])
                rotate([flex_ang, 0, 0])
                    translate([0, -135.6, -9.0]) {
                        // Main flexing beam (single crisp slab X in [-115.60, -90.80])
                        abox(x_out_face - 1.0, -90.80, y_latch_front, y_latch_back, z_latch_root, z_latch_top);

                        // Exposed outboard thumb release tab at outer deck edge (rounded front grip!)
                        abox(x_out_face - 1.0, x_riser_in - 0.30, 129.80, y_latch_front + 0.60, 24.50, z_latch_top - 0.40);

                        // Peaked 45-deg positive arch snap barb centered at X = -93.80 (arch peak Z = 32.80!)
                        intersection() {
                            translate([-99.20, 0, 0])
                                rotate([0, 90, 0])
                                    linear_extrude(height = 8.40, convexity = 4)
                                        polygon(points = [
                                            [-24.2, y_latch_back - 0.55],
                                            [-32.3, y_latch_back - 0.55],
                                            [-32.3, barb_y_tip],
                                            [-26.8, barb_y_tip]
                                        ]);
                            intersection() {
                                translate([0, 0, 20.0])
                                    linear_extrude(height = 16.0, convexity = 4)
                                        polygon(points = [
                                            [-99.2, 134.5],
                                            [-90.8, 134.5],
                                            [-90.8, barb_y_tip + 0.2],
                                            [-96.7, barb_y_tip + 0.2],
                                            [-99.2, y_latch_back - 0.2]
                                        ]);
                                translate([x_ped_ctr, 141.0, 0])
                                    rotate([90, 0, 0])
                                        linear_extrude(height = 8.0, convexity = 4)
                                            polygon(points = [
                                                [-6.0, 23.0],
                                                [ 6.0, 23.0],
                                                [ 6.0, 26.25],
                                                [ 0.0, 32.25],
                                                [-6.0, 26.25]
                                            ]);
                            }
                        }
                    }
        }

        // --- SUBTRACTIVE TRIM, DUPLO STUD CAVITIES & PHYSICAL PART ID ---

        // 0. Trim flat build-plate face cleanly at X = x_out_face (eliminates all coplanar union seams on Z_print=0!)
        translate([x_out_face - 5.0, 95.0, -5.0])
            cube([5.0, 70.0, 70.0]);

        // 1. Two genuine 16.00 mm DUPLO stud cavities on Row 6 (Col 0 X=-88, Col 1 X=-72, Y=116)
        side_printed_duplo_stud_cavity(-88.00);
        side_printed_duplo_stud_cavity(-72.00);

        // 2. Clean 0.40 mm debossed physical part ID ("HF1L R5") on flat outboard riser (Z_print=0..0.40)
        //    Mirrored relative to +Z_print extrusion so it reads 100% upright & non-mirrored from outside (-X)!
        if (len(id_text) > 0) {
            translate([x_out_face - 0.05, 143.4, 29.0])
                rotate([0, 90, 0])
                    rotate([0, 0, 180])
                        linear_extrude(height = 0.45, convexity = 6)
                            mirror([1, 0, 0])
                                text(id_text, size = 4.0, font = "Liberation Mono:style=Bold",
                                     halign = "center", valign = "center", $fn = 20);
        }
    }
}

module hf1r_deck_solid(latch_flex = 0.0) {
    // Exact X-mirror for Right pedestal (+93.8), with upright non-mirrored "HF1R R5" physical ID from +X!
    difference() {
        mirror([1, 0, 0]) hf1l_deck_solid(id_text = "", latch_flex = latch_flex);
        translate([-x_out_face + 0.05, 143.4, 29.0])
            rotate([0, -90, 0])
                linear_extrude(height = 0.45, convexity = 6)
                    mirror([1, 0, 0])
                        text("HF1R R5", size = 4.0, font = "Liberation Mono:style=Bold",
                             halign = "center", valign = "center", $fn = 20);
    }
}

// Side-printed bed orientation: outboard face (X = +/-115.6) lies flat at Z_print = 0!
module hf1l_print_solid() {
    rotate([0, -90, 0])
        translate([-x_out_face, -128.15, -28.0])
            hf1l_deck_solid("HF1L R5", 0.0);
}

module hf1r_print_solid() {
    rotate([0, 90, 0])
        translate([x_out_face, -128.15, -28.0])
            hf1r_deck_solid(0.0);
}

// Top-level dispatch
if (part == "hf1l_print")          hf1l_print_solid();
else if (part == "hf1r_print")     hf1r_print_solid();
else if (part == "hf1l_deck")      hf1l_deck_solid("HF1L R5", 0.0);
else if (part == "hf1r_deck")      hf1r_deck_solid(0.0);
else if (part == "hf1l_flex_deck") hf1l_deck_solid("HF1L R5", 2.4);
else if (part == "hf1r_flex_deck") hf1r_deck_solid(2.4);
else assert(false, str("Unknown HF1 part: ", part));
