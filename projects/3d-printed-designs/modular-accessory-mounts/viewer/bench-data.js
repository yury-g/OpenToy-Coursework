// bench-data.js — Canonical ModMount v0.2 (R2) variant catalog, source-backed kinematic poses,
// highlight regions, and one-test-at-a-time bench protocol (DOM-free ES module).

export const SCHEMA_BENCH_RECORD = 'opentoy-modmount-bench-record-v0.2';
export const BENCH_GUIDE_VERSION = '0.2.1';
export const DESIGN_RELEASE = '0.2.0';
export const PART_REVISION = 'R2';
export const INTERFACE_VERSION = 'opentoy-modmount-v0.1';

export const PRINTER_PROFILES = [
  {
    id: 'snapmaker_u1_0p4_0p20_pla',
    label: 'Snapmaker U1 · 0.4 mm nozzle · 0.20 mm PLA (4 walls, Supports OFF)',
    machine: 'Snapmaker U1',
    slicerProfile: '0.20mm Standard @Snapmaker U1 (0.4 nozzle)',
    filamentProfile: 'Snapmaker PLA SnapSpeed @U1 0.4 nozzle',
    nozzleMm: 0.4,
    layerHeightMm: 0.2,
    wallLoops: 4,
    supports: false,
  },
  {
    id: 'bambu_a1m_0p4_0p20_pla',
    label: 'Bambu Lab A1 mini · 0.4 mm nozzle · 0.20 mm PLA (4 walls, Supports OFF)',
    machine: 'Bambu Lab A1 mini',
    slicerProfile: '0.20mm Standard @BBL A1M',
    filamentProfile: 'Bambu PLA Basic @BBL A1M',
    nozzleMm: 0.4,
    layerHeightMm: 0.2,
    wallLoops: 4,
    supports: false,
  },
  {
    id: 'custom_0p4_0p20_pla',
    label: 'Custom / Other FDM · 0.4 mm nozzle · 0.20 mm PLA',
    machine: 'Custom FDM',
    slicerProfile: 'Custom 0.20 mm / 4 walls / Supports OFF',
    filamentProfile: 'Ordinary PLA',
    nozzleMm: 0.4,
    layerHeightMm: 0.2,
    wallLoops: 4,
    supports: false,
  },
];

export const SPECIMEN_PRESETS = ['Clip #1', 'Clip #2', 'Clip #3', 'Comparator #1'];

export const ASSEMBLY_VARIANTS = {
  coupon_T2: {
    id: 'coupon_T2',
    group: 'stage1',
    title: 'First-Print T2 Nominal Coupon (Default · 0.20 mm/side)',
    shortSummary: 'FT2 R2 + SUB R2 + CLP R2 · c = 0.20 mm/side (0.40 mm diametral)',
    substratePartId: 'coupon_substrate_3x3',
    carrierPartId: 'coupon_foot_T2',
    clipPartId: 'modmount_clip',
    boardSimMesh: null,
    plate3mf: 'first-print-coupons-v02.3mf',
    cPerSideMm: 0.20,
    cDiametralMm: 0.40,
    maxGeometricYawDeg: 1.43,
    routeKind: 'vertical_lift',
    seatedDatumZMm: 2.20,
    liftHeightMm: 16.0,
    attachmentStatus: 'coupon_bench',
    attachmentBadge: 'Stage 1 Bench Coupon (Loose Test Piece)',
    attachmentNote: 'Print first-print-coupons-v02.3mf before printing case sections or carriers.',
  },
  coupon_T1: {
    id: 'coupon_T1',
    group: 'stage1',
    title: 'First-Print T1 Tight Coupon (0.12 mm/side)',
    shortSummary: 'FT1 R2 + SUB R2 + CLP R2 · c = 0.12 mm/side (0.24 mm diametral)',
    substratePartId: 'coupon_substrate_3x3',
    carrierPartId: 'coupon_foot_T1',
    clipPartId: 'modmount_clip',
    boardSimMesh: null,
    plate3mf: 'first-print-coupons-v02.3mf',
    cPerSideMm: 0.12,
    cDiametralMm: 0.24,
    maxGeometricYawDeg: 0.86,
    routeKind: 'vertical_lift',
    seatedDatumZMm: 2.20,
    liftHeightMm: 16.0,
    attachmentStatus: 'coupon_bench',
    attachmentBadge: 'Stage 1 Bench Coupon (Loose Test Piece)',
    attachmentNote: 'Tight clearance bound; stop immediately if seating binds or requires force.',
  },
  coupon_T3: {
    id: 'coupon_T3',
    group: 'stage1',
    title: 'First-Print T3 Loose Coupon (0.28 mm/side)',
    shortSummary: 'FT3 R2 + SUB R2 + CLP R2 · c = 0.28 mm/side (0.56 mm diametral)',
    substratePartId: 'coupon_substrate_3x3',
    carrierPartId: 'coupon_foot_T3',
    clipPartId: 'modmount_clip',
    boardSimMesh: null,
    plate3mf: 'first-print-coupons-v02.3mf',
    cPerSideMm: 0.28,
    cDiametralMm: 0.56,
    maxGeometricYawDeg: 2.00,
    routeKind: 'vertical_lift',
    seatedDatumZMm: 2.20,
    liftHeightMm: 16.0,
    attachmentStatus: 'coupon_bench',
    attachmentBadge: 'Stage 1 Bench Coupon (Loose Test Piece)',
    attachmentNote: 'Loose slip-fit bound for high-flow PLA.',
  },
  duplo_comparator: {
    id: 'duplo_comparator',
    group: 'stage1',
    title: '16 mm DUPLO 2×2 Comparator (MIT cfinke/LEGO.scad)',
    shortSummary: 'DP2 R2 + DB2 R2 · 16.0 mm stud pitch (12.20 mm mated stack vs 8.40 mm ModMount)',
    substratePartId: 'duplo_comparator_base_2x2',
    carrierPartId: 'duplo_comparator_plate_2x2',
    clipPartId: null,
    boardSimMesh: null,
    plate3mf: 'first-print-coupons-v02.3mf',
    cPerSideMm: null,
    cDiametralMm: null,
    maxGeometricYawDeg: null,
    routeKind: 'duplo_pry',
    seatedDatumZMm: 2.60,
    liftHeightMm: 14.0,
    attachmentStatus: 'comparator_friction',
    attachmentBadge: '16 mm Friction Clutch Comparator (No Pinch Clip)',
    attachmentNote: 'Evaluates taller 12.2 mm stack & pry-off clutch force side-by-side against ModMount.',
  },
  retromini_slot_C: {
    id: 'retromini_slot_C',
    group: 'case_sections',
    title: 'Retro Mini · Forward Slot C (BLK R2 Under Z=32.01 mm Crossbar)',
    shortSummary: 'RMS R2 + BLK R2 + CLP R2 · Two-leg route: pinch 1.40 mm/side → dz=16 mm → +Y=150 mm',
    substratePartId: 'section_retromini_staggered',
    carrierPartId: 'carrier_pressure_blank_open',
    clipPartId: 'modmount_clip',
    boardSimMesh: null,
    plate3mf: 'case-section-coupons-v02.3mf',
    cPerSideMm: 0.20,
    cDiametralMm: 0.40,
    maxGeometricYawDeg: 1.43,
    routeKind: 'retromini_two_leg',
    slotLocalXYMm: [0.0, -18.0],
    slotCaseXYMm: [0.0, 80.0],
    seatedDatumZMm: 2.20,
    liftHeightMm: 16.0,
    rearExitLocalYMm: 52.0, // Case Y = 150.0 mm (98.0 + 52.0)
    attachmentStatus: 'attachment_unqualified',
    attachmentBadge: 'Attachment Unqualified — 0 Floor Holes in Retro Mini 07',
    attachmentNote:
      'Retro Mini Print 07 floor has zero mounting holes; loose RMS R2 tray is NOT retained in an existing case. Blank top at dz=16 mm reaches Z_case = 30.20 mm (< 32.01 mm crossbar; dz=18 mm collides). BMP390 chip (0x77 / ID 0x60) breakout SKU remains unidentified.',
    neighbors: [
      { carrierPartId: 'carrier_imu_4503', clipPartId: 'modmount_clip', boardSimMesh: 'sim_ref_pcb_imu_4503.stl', xy: [-24.0, 14.0] },
      { carrierPartId: 'carrier_haptic_rob17590', clipPartId: 'modmount_clip', boardSimMesh: 'sim_ref_pcb_haptic_rob17590.stl', xy: [24.0, 14.0] },
    ],
  },
  retromini_slot_L: {
    id: 'retromini_slot_L',
    group: 'case_sections',
    title: 'Retro Mini · Aft-Left Slot L (Candidate #4503 IMU R2)',
    shortSummary: 'RMS R2 + IMU R2 + CLP R2 · Case (-24, 112) · Two-leg dz=16 mm → +Y=150 mm',
    substratePartId: 'section_retromini_staggered',
    carrierPartId: 'carrier_imu_4503',
    clipPartId: 'modmount_clip',
    boardSimMesh: 'sim_ref_pcb_imu_4503.stl',
    plate3mf: 'candidate-carriers-v02.3mf',
    cPerSideMm: 0.20,
    cDiametralMm: 0.40,
    maxGeometricYawDeg: 1.43,
    routeKind: 'retromini_two_leg',
    slotLocalXYMm: [-24.0, 14.0],
    slotCaseXYMm: [-24.0, 112.0],
    seatedDatumZMm: 2.20,
    liftHeightMm: 16.0,
    rearExitLocalYMm: 52.0,
    attachmentStatus: 'attachment_unqualified',
    attachmentBadge: 'Attachment Unqualified — 0 Floor Holes in Retro Mini 07',
    attachmentNote:
      'Suite 0.2.9 detected compatible ST IMU (0x6A / WHO_AM_I 0x6A), which does not prove physical #4503 PCB revision or hole tolerances. Loose RMS R2 insert attachment in Print 07 remains unqualified.',
    neighbors: [
      { carrierPartId: 'carrier_pressure_blank_open', clipPartId: 'modmount_clip', boardSimMesh: null, xy: [0.0, -18.0] },
      { carrierPartId: 'carrier_haptic_rob17590', clipPartId: 'modmount_clip', boardSimMesh: 'sim_ref_pcb_haptic_rob17590.stl', xy: [24.0, 14.0] },
    ],
  },
  retromini_slot_R: {
    id: 'retromini_slot_R',
    group: 'case_sections',
    title: 'Retro Mini · Aft-Right Slot R (Candidate ROB-17590 HAP R2)',
    shortSummary: 'RMS R2 + HAP R2 + CLP R2 · Case (+24, 112) · Two-leg dz=16 mm → +Y=150 mm',
    substratePartId: 'section_retromini_staggered',
    carrierPartId: 'carrier_haptic_rob17590',
    clipPartId: 'modmount_clip',
    boardSimMesh: 'sim_ref_pcb_haptic_rob17590.stl',
    plate3mf: 'candidate-carriers-v02.3mf',
    cPerSideMm: 0.20,
    cDiametralMm: 0.40,
    maxGeometricYawDeg: 1.43,
    routeKind: 'retromini_two_leg',
    slotLocalXYMm: [24.0, 14.0],
    slotCaseXYMm: [24.0, 112.0],
    seatedDatumZMm: 2.20,
    liftHeightMm: 16.0,
    rearExitLocalYMm: 52.0,
    attachmentStatus: 'attachment_unqualified',
    attachmentBadge: 'Attachment Unqualified — 0 Floor Holes in Retro Mini 07',
    attachmentNote:
      'Suite 0.2.9 detected DA7280 (0x4A / CHIP_REV 0xBA); owner confirmed attached LRA, but PCB revision & motor dimensions remain unverified on bench. Zero contact permitted on LRA can.',
    neighbors: [
      { carrierPartId: 'carrier_imu_4503', clipPartId: 'modmount_clip', boardSimMesh: 'sim_ref_pcb_imu_4503.stl', xy: [-24.0, 14.0] },
      { carrierPartId: 'carrier_pressure_blank_open', clipPartId: 'modmount_clip', boardSimMesh: null, xy: [0.0, -18.0] },
    ],
  },
  dithercam_rear_sole: {
    id: 'dithercam_rear_sole',
    group: 'case_sections',
    title: 'ditherCam · Vertical-Print Right Rear Sole (DCS R2 + HAP R2)',
    shortSummary: 'DCS R2 + HAP R2 + CLP R2 · Tabletop use pose (rear +Y Qwiic port only w/ 18650)',
    substratePartId: 'section_dithercam_rear_sole',
    carrierPartId: 'carrier_haptic_rob17590',
    clipPartId: 'modmount_clip',
    boardSimMesh: 'sim_ref_pcb_haptic_rob17590.stl',
    plate3mf: 'case-section-coupons-v02.3mf',
    cPerSideMm: 0.20,
    cDiametralMm: 0.40,
    maxGeometricYawDeg: 1.43,
    routeKind: 'dithercam_lift',
    seatedDatumZMm: 2.40,
    liftHeightMm: 35.0,
    attachmentStatus: 'section_proposal',
    attachmentBadge: 'Case-Section Coupon (Prints Vertically Z_print Up, Supports OFF)',
    attachmentNote:
      'Use rear +Y_bay Qwiic port only when RLCD 18650 cell is installed (forward -Y_bay straight plug encroaches 18650 keepout). Captive cone hinge clears seated carrier across 181 poses.',
  },
};

export const POSE_PRESETS = [
  { id: 'exploded', label: 'Exploded (+Y Clip)', t: 0.0 },
  { id: 'aligned', label: 'Aligned (0°)', t: 0.22 },
  { id: 'wrong_90', label: '90° Blocked Key', t: null },
  { id: 'seated', label: 'Seated (Rest)', t: 0.45 },
  { id: 'pinched', label: 'Pinched (1.40 mm/side)', t: 0.68 },
  { id: 'removable', label: 'Removed (Full Route)', t: 1.0 },
];

export const HIGHLIGHT_MODES = [
  {
    id: 'none',
    label: 'None (Clean CAD)',
    description: 'Actual generated R2 print meshes with no overlay markers.',
  },
  {
    id: 'corner_keys',
    label: '4-Corner 45° Keys & North Nose',
    description: 'Only the 4 outer corners (±8, ±8 mm) engage at c_per_side; North noses block 90°/180°/270°.',
  },
  {
    id: 'v_detent',
    label: 'Substrate V-Keepers (Engagement Area)',
    description: 'Spring V-detent at |X|=12.0..12.7 mm, Y=-1.8 mm, Z_bay=3.5 mm (45° cam faces, not a deadbolt).',
  },
  {
    id: 'pinch_paddles',
    label: '±X Pinch Paddles & 1.84 mm Stop',
    description: 'Squeeze -Y paddles 1.40 mm/side inward -> retracts hooks 0.60 mm/side; inner wall stops at 1.84 mm.',
  },
  {
    id: 'part_ids',
    label: 'R2 Physical ID Zones',
    description: 'Non-mating, non-flexing embossed/debossed R2 codes verified in U1 & A1 mini G-code.',
  },
];

export const BENCH_STEPS = [
  {
    id: 'step_01_first_layer_and_id',
    tier: 'primary',
    number: 1,
    title: 'Visual, First-Layer & R2 ID Inspection',
    recommendedPose: 'exploded',
    recommendedHighlight: 'part_ids',
    action:
      'Confirm molded R2 short codes match the selected parts (e.g. SUB R2, FT2 R2, CLP R2) and inspect 45° corner sockets, V-grooves, and T-slots for elephant-foot ridges or stringing.',
    target:
      'Target: SUB R2 outer width 32.00 ± 0.15 mm; CLP R2 beam thickness 1.30 ± 0.08 mm, spine 2.10 mm (+0.40 mm ID). Note: sliced toolpaths do not prove visual legibility until inspected.',
    stopCue:
      'STOP if corner sockets are bridged shut, clip arms show layer gaps/delamination, or mating surfaces have blobs.',
    measurementLabel: 'Measured substrate width (mm, optional)',
    measurementUnit: 'mm',
  },
  {
    id: 'step_02_clip_install_and_pinch',
    tier: 'primary',
    number: 2,
    title: 'CLP R2 +Y Slide-In & 1.40 mm/side Pinch Return',
    recommendedPose: 'pinched',
    recommendedHighlight: 'pinch_paddles',
    action:
      'With the foot unmounted, slide CLP R2 straight into the +Y (North ▲) mouth until the central tongue nibs click into the captive dimples. Squeeze the -Y paddles ~1.40 mm/side inward and release 5 times.',
    target:
      'Target: Smooth elastic return to full span with zero stress whitening; internal carrier wall stops over-squeeze at ~1.84 mm/side.',
    stopCue:
      'STOP immediately if PLA whitens at the +Y root fillet, cracks along perimeters, or takes a permanent inward set.',
    measurementLabel: 'Measured clip beam thickness (mm, optional)',
    measurementUnit: 'mm',
  },
  {
    id: 'step_03_orientation_rejection',
    tier: 'primary',
    number: 3,
    title: '90° / 180° / 270° Orientation Rejection (Zero Force)',
    recommendedPose: 'wrong_90',
    recommendedHighlight: 'corner_keys',
    action:
      'Lightly place the foot rotated 90°, 180°, and 270° onto SUB R2 (N ▲) without pressing hard.',
    target:
      'Target: Asymmetric North boss noses hold the foot > 1.0 mm proud at all three wrong angles and prevent V-hook latching.',
    stopCue:
      'STOP — never press hard on a mis-keyed part. Fail if any wrong angle drops into the V-grooves.',
    measurementLabel: 'Observed proud stand-off gap (mm, optional)',
    measurementUnit: 'mm',
  },
  {
    id: 'step_04_seat_play_and_release',
    tier: 'primary',
    number: 4,
    title: '0° Snap Seat, XY Play & Two-Finger Pinch Lift',
    recommendedPose: 'seated',
    recommendedHighlight: 'v_detent',
    action:
      'Align carrier ▲ with substrate N ▲ (0°) and press straight down by the outer rim until hooks click. Check planar XY play at rest, then squeeze paddles 1.40 mm/side and lift straight up. Compare feel against DB2 R2 / DP2 R2 if testing the 16 mm comparator.',
    target:
      'Target: Crisp snap-in, minimal XY rattle, and near-zero lift drag (< 1 N target) while pinched.',
    stopCue:
      'STOP if seating binds (switch T1 -> T2/T3) or if removal requires prying with a tool.',
    measurementLabel: 'Observed XY play or pull force (mm or N, optional)',
    measurementUnit: 'mm',
  },
  {
    id: 'step_05_insulated_dummy_inversion',
    tier: 'primary',
    number: 5,
    title: 'Insulated Dummy-Mass 180° Inversion (No Electronics)',
    recommendedPose: 'seated',
    recommendedHighlight: 'v_detent',
    action:
      'Tape an INSULATED non-conductive 15–25 g dummy weight (never bare conductive coins/washers, and ZERO live PCBs or batteries) to the coupon. Latch onto SUB R2, invert 180° over a soft/padded surface, and apply gentle wrist shakes.',
    target:
      'Target: Zero unlatching or clip slip under 15–25 g inverted mass. Remember the 45° V-detent is a spring detent (not a zero-angle deadbolt) and will cam out under high pull.',
    stopCue:
      'STOP if the coupon detaches or slips during gentle inversion over the soft pad.',
    measurementLabel: 'Insulated dummy mass used (g, optional)',
    measurementUnit: 'g',
  },
  {
    id: 'step_06_25_cycle_check',
    tier: 'secondary',
    number: 6,
    title: 'Secondary · 25-Cycle Seat & Pinch-Release Check',
    recommendedPose: 'removable',
    recommendedHighlight: 'pinch_paddles',
    action:
      'Perform 25 straight-seat + 1.40 mm/side pinch-lift cycles on the same specimen using only the side paddles. Inspect clip roots and V-groove apexes under light.',
    target:
      'Target: Zero stress whitening, zero wear powder flaking, and unchanged hook span across 25 cycles.',
    stopCue:
      'STOP if whitening, cracking, or noticeable detent loss appears.',
    measurementLabel: 'Hook outer span after 25 cycles (mm, optional)',
    measurementUnit: 'mm',
  },
  {
    id: 'step_07_100_cycle_and_swap',
    tier: 'secondary',
    number: 7,
    title: 'Secondary · 100-Cycle Wear & CLP R2 Specimen Swap',
    recommendedPose: 'exploded',
    recommendedHighlight: 'pinch_paddles',
    action:
      'Continue to 100 cycles on Clip #1, re-test inverted dummy hold, then slide Clip #1 out +Y and insert fresh Clip #2 to verify replaceable clip restoration.',
    target:
      'Target: Carrier body and substrate rails remain undamaged; fresh CLP R2 restores initial detent feel.',
    stopCue:
      'STOP if carrier slot walls crack or substrate V-rails deform.',
    measurementLabel: 'Completed cycles before swap (count, optional)',
    measurementUnit: 'cycles',
  },
  {
    id: 'step_08_24h_dwell',
    tier: 'secondary',
    number: 8,
    title: 'Secondary · 24-Hour Room-Temp Inverted Dwell',
    recommendedPose: 'seated',
    recommendedHighlight: 'v_detent',
    action:
      'Leave the insulated dummy-loaded coupon latched inverted over soft padding at 20–25 °C for 24 hours, then re-test XY play and pinch release.',
    target:
      'Target: Evaluate ordinary PLA creep under sustained inverted load (PLA softens near 55–60 °C; room-temp bench check only).',
    stopCue:
      'STOP / mark Fail if creep relaxes hook engagement enough to rattle loose.',
    measurementLabel: 'Dwell duration completed (hours, optional)',
    measurementUnit: 'h',
  },
  {
    id: 'step_09_case_and_connectors',
    tier: 'secondary',
    number: 9,
    title: 'Secondary · Case-Section Route, Dry SKU Fit & Qwiic/SD Check',
    recommendedPose: 'removable',
    recommendedHighlight: 'corner_keys',
    action:
      'Test RMS R2 two-leg exit (pinch 1.40 mm/side -> lift dz=16 mm under 32.01 mm crossbar -> slide +Y to 150 mm; note Print 07 floor attachment is unqualified) and vertical DCS R2 bay (rear +Y Qwiic port only w/ 18650). Only check dry unpowered boards after physical SKU/revision confirmation; keep BLK R2 empty for unidentified 0x77 BMP390 breakout.',
    target:
      'Target: Unobstructed ±X finger pinch with Qwiic cables plugged, zero contact on ROB-17590 LRA can or PTH pins, and unobstructed MicroSD portals. Zero motor or firmware actions.',
    stopCue:
      'STOP immediately if any PCB flexes, touches solder/PTH leads, contacts the LRA motor can, or encroaches on a battery.',
    measurementLabel: 'Minimum observed clearance margin (mm, optional)',
    measurementUnit: 'mm',
  },
];

export function getBenchSteps(variantId) {
  const v = ASSEMBLY_VARIANTS[variantId] || ASSEMBLY_VARIANTS.coupon_T2;
  const step = (id, title, action, target, pose='seated', highlight='part_ids') => ({
    id, title, action, target, tier:'primary', recommendedPose:pose,
    recommendedHighlight:highlight, stopCue:'Stop if a part binds, cracks, whitens, or needs force.',
    measurementLabel:'Optional measured clearance / play (mm)', measurementUnit:'mm',
  });
  let steps;
  if (v.routeKind === 'duplo_pry') {
    steps = [
      step('comparator_01_ids','Inspect DB2 R2 and DP2 R2',
        'Read DB2 R2 underneath the base and DP2 R2 on the plate. Inspect studs, tube surfaces and first layers for blobs or bridging.',
        'Use only these two comparator parts; no release clip is fitted.'),
      step('comparator_02_seat','Seat the friction comparator',
        'Align the four studs and lower DP2 R2 onto DB2 R2 by hand. Try a 90° rotation: this symmetric comparator has no directional key.',
        'Record binding or play. Designed seated stack is 12.20 mm; physical clutch force is unknown.'),
      step('comparator_03_release','Separate and compare feel',
        'Support DB2 R2 and lift DP2 R2 apart by hand. Compare its friction release with the separately tested ModMount coupon; there are no pinch paddles here.',
        'Record separation feel and any whitening. Do not infer a global pass from one specimen.','removable','none'),
    ];
  } else if (v.group === 'case_sections') {
    const retro = v.routeKind === 'retromini_two_leg';
    steps = [
      step('case_01_ids','Inspect the selected case-section parts',
        'Match every code in the active-parts list to your printed section, carrier and clip. Inspect the bay and slot first layers before fitting any electronics.',
        retro ? 'RMS R2 is a loose test insert. Its attachment to the original 07 case is unqualified.'
          : 'DCS R2 is a separate vertical-print section coupon; it does not replace or qualify the full camera case.'),
      step('case_02_route','Test seating and the removal route',
        retro ? 'With an empty carrier, pinch both paddles about 1.40 mm inward, lift 16 mm, then move rearward until the carrier center reaches case Y=150 mm. Reverse this route to insert; release when seated.'
          : 'Seat the same empty carrier used on the Retro section. Pinch both paddles about 1.40 mm inward and lift clear in the shown bay-up direction.',
        'Check finger access and clearance throughout the route. Carrier fit does not prove section-to-case retention.','removable','pinch_paddles'),
      {...BENCH_STEPS[8], id:'case_03_connectors', tier:'secondary',
        title:'Later: qualified board, cable and SD access',
        action: (retro ? 'After physical board SKU/revision confirmation, dry-fit the selected unpowered board and check connector insertion, cable bends, pinch access and RLCD SD service access. '
          : 'After physical board SKU/revision confirmation, dry-fit the selected unpowered board. With the 18650 envelope present use the rear +Y Qwiic port; preserve pod motion, optical paths and each separate SD socket. ')
          + 'Keep BLK R2 empty: the BMP390 breakout geometry is unidentified. See the acceptance sheet for later sensor-axis, vent and motor-coupling tests.'},
    ];
  } else {
    steps = BENCH_STEPS.slice(0,8);
  }
  return steps.map((s,i) => ({...s,number:i+1}));
}

function lerp(a, b, u) {
  return a + (b - a) * Math.max(0, Math.min(1, u));
}

/**
 * Compute deterministic, source-backed CAD coordinates (mm, Z-up frame) and designed-state labels
 * for any variant, pose/timeline progress `t in [0, 1]`, and explode factor `explode in [0, 1]`.
 */
export function computeKinematicState(variantId, poseId, timelineT = 0.45, explode = 0.0) {
  const variant = ASSEMBLY_VARIANTS[variantId] || ASSEMBLY_VARIANTS.coupon_T2;
  const baseXY = variant.slotLocalXYMm || [0.0, 0.0];
  const zDatum = variant.seatedDatumZMm;
  const liftDz = variant.liftHeightMm;
  const expZ = explode * 18.0;
  const expClipY = explode * 22.0;
  const expBoardZ = explode * 14.0;

  let carrierPos = [baseXY[0], baseXY[1], zDatum + expZ];
  let carrierRotZRad = 0.0;
  let clipMeshKind = 'rest'; // 'rest' (0.00 mm) | 'half' (0.70 mm) | 'pinched' (1.40 mm)
  let clipLocalPos = [0.0, expClipY, 2.45];
  let boardLocalPos = [0.0, 0.0, expBoardZ];
  let designedState = 'seated';
  let designedStateLabel = 'Seated (0.00 mm³ unloaded rest)';

  if (poseId === 'wrong_90') {
    if (variant.routeKind === 'duplo_pry') {
      carrierPos = [baseXY[0], baseXY[1], zDatum + expZ];
      carrierRotZRad = Math.PI / 2;
      designedState = 'symmetric_comparator';
      designedStateLabel = '90° Symmetric Studs (Comparator lacks directional North key)';
    } else {
      carrierPos = [baseXY[0], baseXY[1], zDatum + 1.45 + expZ];
      carrierRotZRad = Math.PI / 2;
      designedState = 'orientation_blocked';
      designedStateLabel = 'Orientation Blocked (90° Poka-Yoke holds foot >1.4 mm proud)';
    }
    return {
      variant,
      carrierPos,
      carrierRotZRad,
      clipMeshKind,
      clipLocalPos,
      boardLocalPos,
      designedState,
      designedStateLabel,
      attachmentStatus: variant.attachmentStatus,
      attachmentBadge: variant.attachmentBadge,
    };
  }

  // Timeline parameterization t in [0..1]:
  //   [0.00 .. 0.18]: Clip slides into carrier from +Y_bay (+22 -> 0 mm) above bay
  //   [0.18 .. 0.45]: Pinch-assisted descent (-Z_bay); release only at the seated datum.
  //   [0.45 .. 0.56]: Seated upright rest (w_pad = 0.00 mm)
  //   [0.56 .. 0.68]: Pinch squeeze builds (0.70 mm -> 1.40 mm/side modeled beam deflection)
  //   [0.68 .. 0.84]: Leg 1 vertical pinched lift (dz = 0 -> liftDz mm; Retro Blank top 30.20 < 32.01 crossbar)
  //   [0.84 .. 1.00]: Leg 2 completion (Retro Mini +Y slide to Y_case = 150 mm; others hold clear removed pose)
  const t = Math.max(0, Math.min(1, timelineT));

  if (variant.routeKind === 'duplo_pry') {
    if (t < 0.40) {
      const u = t / 0.40;
      carrierPos = [0, 0, lerp(zDatum + 18.0, zDatum, u) + expZ];
      designedState = u < 0.85 ? 'aligned' : 'seated';
      designedStateLabel =
        designedState === 'aligned'
          ? 'Aligned Over Ø9.40 mm DUPLO Studs'
          : 'Seated Friction Clutch (12.20 mm stack)';
    } else if (t <= 0.68) {
      carrierPos = [0, 0, zDatum + expZ];
      designedState = 'seated';
      designedStateLabel = 'Seated Friction Clutch (12.20 mm stack · No Pinch Release)';
    } else {
      const u = (t - 0.68) / 0.32;
      carrierPos = [0, 0, lerp(zDatum, zDatum + liftDz, u) + expZ];
      designedState = 'removable';
      designedStateLabel = 'Pry-Off Separation (Friction Tube/Stud Extraction)';
    }
  } else {
    if (t < 0.18) {
      const u = t / 0.18;
      clipLocalPos = [0.0, lerp(22.0, 0.0, u) + expClipY, 2.45];
      carrierPos = [baseXY[0], baseXY[1], zDatum + 14.0 + expZ];
      designedState = 'aligned';
      designedStateLabel = 'Exploded / +Y North Clip Slide-In';
    } else if (t < 0.45) {
      const u = (t - 0.18) / 0.27;
      carrierPos = [baseXY[0], baseXY[1], lerp(zDatum + 14.0, zDatum, u) + expZ];
      clipMeshKind = 'pinched';
      designedState = 'aligned';
      designedStateLabel = 'Pinch-assisted insertion · Hold paddles until fully seated (modeled route)';
    } else if (t < 0.56) {
      carrierPos = [baseXY[0], baseXY[1], zDatum + expZ];
      clipMeshKind = 'rest';
      designedState = 'seated';
      designedStateLabel = 'Seated (45° V-Detent Engaged · Nominally Unloaded at Upright Rest)';
    } else if (t < 0.68) {
      const u = (t - 0.56) / 0.12;
      carrierPos = [baseXY[0], baseXY[1], zDatum + expZ];
      clipMeshKind = u < 0.5 ? 'half' : 'pinched';
      designedState = 'pinched';
      designedStateLabel =
        clipMeshKind === 'half'
          ? 'Pinching Paddles (0.70 mm/side Modeled Beam Shape)'
          : 'Pinched Release (1.40 mm/side → 0.60 mm/side Hook Retraction)';
    } else if (t < 0.84) {
      const u = (t - 0.68) / 0.16;
      const zCur = lerp(zDatum, zDatum + liftDz, u) + expZ;
      carrierPos = [baseXY[0], baseXY[1], zCur];
      clipMeshKind = 'pinched';
      designedState = u < 0.9 ? 'pinched' : 'removable';
      designedStateLabel =
        variant.routeKind === 'retromini_two_leg'
          ? `Pinched Lift Leg 1 (dz = ${(u * liftDz).toFixed(1)} / 16.0 mm · Under 32.01 mm Crossbar)`
          : `Pinched Vertical Extraction (dz = ${(u * liftDz).toFixed(1)} mm · 0.00 mm³ Rail Hit)`;
    } else {
      const u = (t - 0.84) / 0.16;
      clipMeshKind = 'pinched';
      designedState = 'removable';
      if (variant.routeKind === 'retromini_two_leg') {
        const yCur = lerp(baseXY[1], variant.rearExitLocalYMm, u);
        const yCase = (yCur + 98.0).toFixed(1);
        carrierPos = [baseXY[0], yCur, zDatum + liftDz + expZ];
        designedStateLabel = `Removable · Leg 2 Rearward Exit (+Y_case = ${yCase} / 150.0 mm at dz = 16.0 mm)`;
      } else {
        carrierPos = [baseXY[0], baseXY[1], zDatum + liftDz + expZ];
        designedStateLabel = 'Removable · Cleared Substrate Rails & Keepouts';
      }
    }
  }

  return {
    variant,
    carrierPos,
    carrierRotZRad,
    clipMeshKind,
    clipLocalPos,
    boardLocalPos,
    designedState,
    designedStateLabel,
    attachmentStatus: variant.attachmentStatus,
    attachmentBadge: variant.attachmentBadge,
  };
}
