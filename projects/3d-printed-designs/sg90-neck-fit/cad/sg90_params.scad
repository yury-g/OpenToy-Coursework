// ============================================================================
// sg90_params.scad — Parametric SG90 Dimensions, Provenance & Clearances (R2)
// Project: OpenToy sg90-neck-fit (Three-SG90 Roomy-Pocket Desktop Prototype)
// Units:   millimeters (mm), degrees (deg)
//
// OWNER STEERING (2026-12-11 FINAL CORRECTION & CLARIFICATIONS):
//   - Owner has NO calipers; do not wait for measurements. Use deliberately
//     roomy pockets with separate printable wedge shims (S1/S2) and optional
//     external hot-glue tack zones isolated from shafts, horn engagement,
//     servo seams, and print-in-place moving gaps.
//   - Owner has original supplied white SG90 horns (single-arm, double-arm,
//     4-arm cross). Use existing stock horns ONLY; do NOT print replacement
//     horns or printed splines; exclude all reference horn meshes from print
//     plates. Prefer whichever supplied horn shape makes insertion, capture,
//     and removal easiest -> R2 uses the supplied SINGLE-ARM stock horn on
//     all three axes so every servo + pre-mounted horn inserts and services
//     in a straight line without twisting any seated spline!
//
// EXPLICIT PARAMETER PROVENANCE (checked 2026-12-11):
//   Source A (Candidate brand listing, internally inconsistent, NOT verified
//   against owner's exact physical units):
//     https://manuals.plus/asin/B07MLR1498 (Beffkkip SG90 9g listing)
//     Table records: item weight = 12 g, stall torque = 1.2-1.4 kg-cm,
//     dimensions = 20.3 x 12.7 x 30.5 mm (0.8 x 0.5 x 1.2 in).
//     Candidate diagram URL: https://m.media-amazon.com/images/I/61q%2ByZWxs7L._AC_SL1500_.jpg
//   Source B (Generic SG90 comparator, NOT proof of Beffkkip dimensions):
//     https://towerpro.com.tw/product/sg90-7/
//     Lists: 23 x 12.2 x 29 mm, 9 g, 1.8 kg-cm STALL at 4.8 V (not continuous
//     operating torque). Separate table on page lists A=30.3, B=22.7, C=27,
//     D=12.2, E=32.3, F=17 mm (without interpreted labeled drawing).
//   All individual ear/shaft/turret/horn/plug parameters below not directly
//   proven for the owner's physical units are explicitly tagged DESIGN ASSUMPTION.
// ============================================================================

// --- 1. Nominal SG90 Envelope (upper-side design envelope; owner units UNVERIFIED)
sg90_body_l       = 23.00;  // Comparator: TowerPro 23.0 mm (B=22.7 mm); Source A 20.3 mm (inconsistent)
sg90_body_w       = 12.50;  // Design envelope between TowerPro 12.2 mm and Source A 12.7 mm (+0.75/side pocket -> 14.00 mm clears both!)
sg90_body_h       = 22.80;  // DESIGN ASSUMPTION (comparator TowerPro B=22.7 mm)
sg90_ear_span     = 32.50;  // DESIGN ASSUMPTION (comparator TowerPro E=32.3 mm)
sg90_ear_pitch    = 27.50;  // DESIGN ASSUMPTION (not used for screws; no servo case screws)
sg90_ear_thick    =  2.50;  // DESIGN ASSUMPTION (nominal micro-servo flange thickness)
sg90_ear_z_bot    = 16.00;  // DESIGN ASSUMPTION (comparator TowerPro F=17 mm likely top or underside; roomy pocket tolerates +/-1.5 mm)
sg90_shaft_offset =  6.00;  // DESIGN ASSUMPTION (nominal centered on 12 mm turret)
sg90_turret_d     = 12.00;  // DESIGN ASSUMPTION (matches body width ~12 mm)
sg90_turret_h     =  4.20;  // DESIGN ASSUMPTION (reaches 27.0 mm; comparator TowerPro C=27 mm)
sg90_sub_boss_d   =  5.40;  // DESIGN ASSUMPTION
sg90_sub_boss_dx  =  6.00;  // DESIGN ASSUMPTION
sg90_spline_d     =  4.90;  // DESIGN ASSUMPTION (not used for printed spline; stock horn used)
sg90_spline_h     =  4.00;  // DESIGN ASSUMPTION (overall height 31.0 mm; comparator TowerPro A=30.3 mm, Source A 30.5 mm)

// Local servo coordinate frame:
//   Origin (0, 0, 0) = output spline axis at UNDERSIDE of ear flange.
sg90_body_cx      = sg90_body_l / 2 - sg90_shaft_offset; // +5.50 mm
sg90_z_body_bot   = -sg90_ear_z_bot;                      // -16.00 mm
sg90_z_body_top   = sg90_body_h - sg90_ear_z_bot;         // +6.80 mm
sg90_z_turret_top = sg90_z_body_top + sg90_turret_h;      // +11.00 mm
sg90_z_spline_top = sg90_z_turret_top + sg90_spline_h;    // +15.00 mm

// --- 2. Wire Exit & Full 3-Pin JR/Dupont Plug Envelope (DESIGN ASSUMPTIONS) -
sg90_wire_z_bot   = sg90_z_body_bot + 1.00;
sg90_wire_exit_w  =  5.00;  // DESIGN ASSUMPTION: rubber strain-relief boot width
sg90_wire_exit_h  =  6.00;  // DESIGN ASSUMPTION: strain-relief boot height
sg90_plug_w       =  8.20;  // DESIGN ASSUMPTION: standard 3-pin 2.54 mm JR/Dupont housing width
sg90_plug_t       =  3.00;  // DESIGN ASSUMPTION: plug housing thickness
sg90_plug_l       = 14.50;  // DESIGN ASSUMPTION: plug housing length
wire_pass_w       = 11.20;  // Clear passage width (> 8.20 mm plug + 1.50 mm/side ease of threading)
wire_pass_t       =  5.80;  // Clear passage thickness (> 3.00 mm plug + 1.40 mm/side)

// --- 3. Stock White Plastic Horn Envelopes (DESIGN ASSUMPTIONS — Test on HRN R2)
horn_hub_d        =  7.40;  // DESIGN ASSUMPTION: central spline hub OD
horn_hub_h        =  3.80;  // DESIGN ASSUMPTION: central spline hub height
horn_arm_t        =  1.80;  // DESIGN ASSUMPTION: wing arm thickness
horn_arm_w_root   =  5.50;  // DESIGN ASSUMPTION: arm width near hub
horn_arm_w_tip    =  3.80;  // DESIGN ASSUMPTION: arm width at rounded tip
horn_dbl_half_l   = 15.50;  // DESIGN ASSUMPTION: straight double-arm half-length (tested on fit gauge)
horn_sgl_l        = 17.50;  // DESIGN ASSUMPTION: single-arm horn reach from shaft center (used on all 3 axes in R2!)
horn_slot_c_nom   =  0.55;  // Roomy per-side width allowance in printed horn capture pocket
horn_screw_bore_d =  5.80;  // Screwdriver access bore diameter for supplied center spline screw

// --- 4. Roomy Motor Pocket Allowances (Final Owner Correction) --------------
pocket_c_snug     =  0.40;  // +0.40 mm/side (+0.80 mm total) — baseline envelope check
pocket_c_roomy    =  0.75;  // +0.75 mm/side (+1.50 mm total) — DEFAULT roomy shim/glue pocket
pocket_c_wide     =  1.10;  // +1.10 mm/side (+2.20 mm total) — extra-roomy oversized clone pocket
pocket_c_default  = pocket_c_roomy;

ear_span_c        =  0.90;  // Per-side length clearance on ear span (+1.80 mm total)

// --- 5. Print-in-Place & Bearing Clearances (0.4 mm nozzle, 0.20 mm PLA) ----
pip_gap           =  0.45;  // Radial & axial print-in-place chevron bearing gap (0.90 mm diametral)
pip_bed_chamfer   =  0.60;  // Layer-1 chamfer where needed
yaw_rad_gap       =  0.45;  // Radial clearance on twist-lock yaw journal
yaw_ax_gap        =  0.50;  // Axial clearance under twist-lock bayonet retention ledge
pitch_rad_gap     =  0.45;  // Radial clearance on keyed C-cup pitch trunnion bearing
pitch_trunnion_d  = 12.00;  // Male cylindrical pitch trunnion diameter
pitch_key_flat    =  8.80;  // Double-D flat thickness for +90 deg drop-in assembly key
pitch_throat_w    =  9.60;  // C-cup top entry throat width (9.60 > 8.80 flat; 9.60 < 11.20 round -> captive!)

// --- 6. Established 16 mm DUPLO Interface (cfinke/LEGO.scad, MIT) -----------
duplo_pitch       = 16.00;  // Major DUPLO stud pitch (2x2 footprint = 31.80 x 31.80 mm)
duplo_stud_scale  =  1.00;  // Unmodified comparator scale from ModMount v0.2

// --- 7. Master Assembly Coordinates (Assembled Desk Frame: +Y Front, +Z Up) -
base_h            = 27.00;  // Stationary base outer rim height
base_thrust_z     = 22.00;  // Smooth elevated circular thrust track Z_use
yaw_turn_bot_z    = 22.40;  // Rotating turntable thrust bottom
yaw_servo_ear_z   = 17.50;  // Yaw servo ear underside Z_use (ear top stops at Z = 20.0 mm; bottom at +1.5 mm above desk!)
yaw_horn_z        = yaw_servo_ear_z + sg90_z_spline_top - 1.50; // 31.00 mm (single-arm horn plane)
yaw_deck_top_z    = 36.00;  // Top flat deck of Yaw Turntable (base of 2x2 DUPLO studs!)

yoke_arm_x        = 41.00;  // Pitch bearing centerline X = +/-41.0 mm
yoke_arm_t        =  7.00;  // Arm thickness along X
pitch_axis_z      = 98.00;  // Pitch axis height in desk frame (62.0 mm above yaw_deck_top_z)
pitch_axis_y      =  0.00;

pitch_horn_x      = -51.00; // Single-arm Pitch horn plane at X = -51.0 mm
pitch_servo_ear_x = pitch_horn_x - (sg90_z_spline_top - 1.50); // -64.50 mm

m2b_duplo_z_off   = -19.00;
m2b_duplo_y_deck  =   2.00;
face_w            =  72.00;
face_h            =  72.00;
face_front_y      =  15.50;
brow_pivot_x      =  15.50;
brow_pivot_z      =  17.50;
eye_x             =  15.50;
eye_z             =  -3.50;

// --- 8. Software / Manual Travel Limits (degrees) ---------------------------
// NOTE: Yaw and Pitch joints intentionally have NO fixed mechanical end stops
// at +/-45 or +/-25 deg so tool-free +90 deg assembly/disassembly remains open.
// Mechanical captive retention spans roughly +/-55 deg (Yaw bayonet) and
// +/-42 deg (Pitch double-D C-cup); actual motion limits are enforced in
// software / manual bench testing.
yaw_limit_deg     = 45.0;
pitch_limit_deg   = 25.0;
brow_limit_deg    = 25.0;

$fn = 56;
eps = 0.02;
