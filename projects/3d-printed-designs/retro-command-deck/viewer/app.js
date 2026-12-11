// app.js — Offline Interactive 3D Assembly, Rear-Load & Sequenced Service Viewer
// Retro Command Deck (R1) · Exact exported CAD STLs + vendored MIT Three.js 0.185.1
// Zero runtime CDN calls. Simulated neutral display texture is reference only (no firmware).

import * as THREE from './vendor/three.module.min.js';
import { OrbitControls } from './vendor/OrbitControls.js';
import { fetchStlGeometry } from './stl-loader.js';

const ASSET_BASE = (document.documentElement.dataset.assetBase || '..').replace(/\/$/, '');
const GAMEPAD_STL = document.documentElement.dataset.gamepadStl || `${ASSET_BASE}/cad/sim/ref_adafruit_5743.stl`;
const TILT_RAD = THREE.MathUtils.degToRad(-32.0);

function scrOffset(podLift, pullY) {
  const dy = pullY * Math.cos(TILT_RAD) - podLift * Math.sin(TILT_RAD);
  const dz = pullY * Math.sin(TILT_RAD) + podLift * Math.cos(TILT_RAD);
  return [0, dy, dz];
}

const ASSEMBLED_PARTS = [
  { id: 'asm_control_tray', file: `${ASSET_BASE}/cad/sim/asm_control_tray.stl`, code: 'TR1 R1', label: 'Open 6-Station Control Tray', color: 0x3b4450, kind: 'pla', role: 'tray', meta: 'Printable PLA (Stage 2A · 345.0 g · 8h 26m · Supports OFF) · 260 × 240 × 54 mm unsplit on Snapmaker U1. 6 designed ModMount v0.1 lock stations (physical retention pending), 22 mm trough, rear 132 × 44 × 39 mm accessory bus bay.' },
  { id: 'asm_screen_pod', file: `${ASSET_BASE}/cad/sim/asm_screen_pod.stl`, code: 'SP1 R1', label: 'Removable 7" Screen Pod Shell', color: 0xd96626, kind: 'pla', role: 'pod', meta: 'Printable PLA (Stage 2B w/ 4× SP2 bars · 112.7 g · 3h 20m · Supports OFF) · Part of 5-piece screen pod assembly (1× SP1 R1 + 2× SP2L R1 + 2× SP2R R1). 216 × 134 bezel (145.5 w/ tongues) × 38.8 mm; open 193.96 × 111.76 mm rear cavity & drop-in M3 nut slots.' },
  { id: 'asm_screen_retainers', file: `${ASSET_BASE}/cad/sim/asm_screen_retainers.stl`, code: 'SP2L/R R1', label: '4× Rear M3 Clamp Bars', color: 0x5c6978, kind: 'pla', role: 'retainer', meta: 'Printable PLA (2× SP2L R1 + 2× SP2R R1 · Supports OFF) · Designed metal-standoff load path clamping 4 asymmetric Waveshare M3 standoffs (M3×8) to SP1 perimeter walls (M3×12); actual stress, engagement & fit pending physical test.' },
  { id: 'asm_carriers', file: `${ASSET_BASE}/cad/sim/asm_carriers.stl`, code: 'KNC/PAD R1', label: '3× Knob + 1× Gamepad Carriers', color: 0x627385, kind: 'pla', role: 'carrier', meta: 'Printable PLA (Stage 2C w/ 6 clips · 30.5 g · 1h 39m · Supports OFF) · Supportless flat-printed ModMount v0.1 carriers with untouched canonical 3×3 mating feet (0.000 mm³ Boolean difference).' },
  { id: 'asm_clips', file: `${ASSET_BASE}/cad/sim/asm_clips.stl`, code: 'CLP R2', label: '4× Canonical ModMount Clips', color: 0xd14343, kind: 'pla', role: 'clip_seated', meta: 'Printable PLA (canonical modmount_v02.scad · 0.000 mm³ Boolean difference) · Seated at rest (0.00 mm); switches to canonical 1.40 mm/side pinched mesh before carrier lift (physical PLA force NOT TESTED).' },
  { id: 'asm_clips_pinched', file: `${ASSET_BASE}/cad/sim/asm_clips_pinched.stl`, code: 'CLP R2', label: '4× Canonical Clips (Pinched 1.40 mm)', color: 0xd14343, kind: 'pla', role: 'clip_pinched', listHidden: true, meta: 'Canonical modmount_clip_solid(w_pad=1.40) release state from modmount_v02.scad (source-backed geometry, no invented flex).' },
  { id: 'asm_screen_glass', file: `${ASSET_BASE}/cad/sim/asm_screen_glass.stl`, code: 'WS-GLASS', label: 'Waveshare 7" Cover Glass (Ref)', color: 0x15191f, kind: 'hw', role: 'display', meta: 'Non-printed dimension-based reference envelope (192.96 × 110.76 mm, R7.89; active 154.88 × 86.72 mm). Modeled discrete-sampled rear insertion clearance 0.000 mm³ (physical fit pending).' },
  { id: 'asm_screen_rear_module', file: `${ASSET_BASE}/cad/sim/asm_screen_rear_module.stl`, code: 'WS-PCB', label: 'Waveshare Bracket & Rear PCB (Ref)', color: 0x1d7a42, kind: 'hw', role: 'display', meta: 'Non-printed dimension-based reference envelope (843 vendor STEP leaf AABBs checked inside SP1 rear cavity; 18.40 mm real STEP depth vs 8.50 mm PDF). Preserves USB-C, SD1, H1/H2, RESET/BOOT/SW1 access.' },
  { id: 'asm_knobs_pcb', file: `${ASSET_BASE}/cad/sim/asm_knobs_pcb.stl`, code: 'ABX-PCB', label: '3× ABX00107 Knob PCBs (Ref)', color: 0x0e8782, kind: 'hw', role: 'carrier_hw', meta: 'Non-printed hardware reference (datasheet p.9 sourced: 41.0 × 25.36 × 1.6 mm, 32 × 16 holes, portrait on 56 mm pitch for isolated +Y Qwiic home-runs).' },
  { id: 'asm_knobs_shafts', file: `${ASSET_BASE}/cad/sim/asm_knobs_shafts.stl`, code: 'ABX-SHF', label: '3× ABX00107 Shafts (Illus. Z)', color: 0xbac3cd, kind: 'hw', role: 'carrier_hw', meta: 'Non-printed hardware reference (Ø6.0 mm D-shaft / 4.5 mm flat sourced; overall encoder & shaft Z height explicitly ILLUSTRATIVE — omitted from datasheet p.9).' },
  { id: 'asm_knobs_caps', file: `${ASSET_BASE}/cad/sim/asm_knobs_caps.stl`, code: 'CAP-ILLUS', label: '3× Illustrative Ø22 Caps', color: 0x262c34, kind: 'hw', role: 'carrier_hw', meta: 'Non-printed ILLUSTRATIVE Ø22 × 13.5 mm knob caps (not vendor-specified; 34 mm clear finger gap between caps).' },
  { id: 'ref_adafruit_5743', file: GAMEPAD_STL, code: '#5743 STL', label: 'Adafruit Mini Gamepad QT (Ref)', color: 0x3b52a8, kind: 'hw', role: 'gamepad_hw', loc: [6.60, 20.57, 15.82], meta: 'Non-printed official Adafruit #5743 STL (50.8 × 22.86 × 13.07 mm) seated on PAD R1 at Station GP (32, 32) with 24.1 mm rear CONN3 Qwiic corridor.' },
  { id: 'asm_fasteners_cheek_left', file: `${ASSET_BASE}/cad/sim/asm_fasteners_cheek_left.stl`, code: 'M3×16 L', label: 'Left Pod Cheek Lock Bolt (Ref)', color: 0xc8cfd6, kind: 'hw', role: 'cheek_left', meta: 'Non-printed M3 × 16 mm left cheek lock bolt. Must back out (-X) before lifting screen pod SP1 R1.' },
  { id: 'asm_fasteners_cheek_right', file: `${ASSET_BASE}/cad/sim/asm_fasteners_cheek_right.stl`, code: 'M3×16 R', label: 'Right Pod Cheek Lock Bolt (Ref)', color: 0xc8cfd6, kind: 'hw', role: 'cheek_right', meta: 'Non-printed M3 × 16 mm right cheek lock bolt. Must back out (+X) before lifting screen pod SP1 R1.' },
  { id: 'asm_fasteners_nuts', file: `${ASSET_BASE}/cad/sim/asm_fasteners_nuts.stl`, code: 'M3 NUTS', label: '2× Captive M3 Hex Nuts (Ref)', color: 0xb0b8c2, kind: 'hw', role: 'pod_hw', meta: 'Non-printed 2× drop-in captive M3 hex nuts seated inside SP1 R1 side walls (X = ±101.5 mm); lift with SP1 R1.' },
  { id: 'asm_fasteners_retainers', file: `${ASSET_BASE}/cad/sim/asm_fasteners_retainers.stl`, code: 'M3×8/12', label: '8× Rear Clamp Bar Screws (Ref)', color: 0xc8cfd6, kind: 'hw', role: 'retainer_screws', meta: 'Non-printed 4× M3×8 (Waveshare metal standoffs) + 4× M3×12 (SP1 perimeter walls). Remove rearward (+Y_scr) before pulling SP2L/SP2R bars.' },
  { id: 'asm_fasteners_boards', file: `${ASSET_BASE}/cad/sim/asm_fasteners_boards.stl`, code: 'M3/M2.5', label: '16× Control Board Screws (Ref)', color: 0xc8cfd6, kind: 'hw', role: 'carrier_hw', meta: 'Non-printed 12× M3×6 (ABX00107 knobs) + 4× M2.5×6 (Adafruit #5743). Stay seated on carriers; never move with screen rear bars.' },
  { id: 'asm_future_com15168_pcb', file: `${ASSET_BASE}/cad/sim/asm_future_com15168_pcb.stl`, code: 'COM-15168', label: 'Future COM-15168 PCB (Reserved)', color: 0xf08c24, opacity: 0.55, kind: 'future', role: 'future', meta: 'RESERVED FUTURE BAY ONLY (NOT installed hardware) · Exact SparkFun EAGLE 25.4 × 50.8 mm elongated PCB with 6× Ø3.302 holes & dual ±X Qwiic headers at Station J (-88, 56).' },
  { id: 'asm_future_com15168_env', file: `${ASSET_BASE}/cad/sim/asm_future_com15168_env.stl`, code: 'COM-ENV', label: 'Future COM-15168 Sweep & Plugs', color: 0xf59e2d, opacity: 0.28, kind: 'future', role: 'future', meta: 'RESERVED FUTURE ENVELOPE ONLY · Ø46 mm thumb tilt sweep, Ø54 mm finger halo, and ±14 mm side Qwiic plug corridors.' },
  { id: 'asm_service_corridors', file: `${ASSET_BASE}/cad/sim/asm_service_corridors.stl`, code: 'SERVICE', label: 'Plug, SD1 & Rear Bus Keepouts', color: 0x32a8d9, opacity: 0.22, kind: 'corridor', role: 'corridor', meta: 'Non-printed service keepouts: Dual USB-C (-X), top RESET/BOOT/SW1, downward SD1 microSD, rear H1 HY2.0, 4× JST-SH plugs, and 132 × 44 × 39 mm rear bus/isolation bay (electrical design PENDING; zero servos).' },
];

const FIT_1A_PARTS = [
  { id: 'f1a_mm1', file: `${ASSET_BASE}/print/coupon_modmount_station.stl`, code: 'MM1 R1', label: 'ModMount 3×3 Station Coupon', color: 0x455a6e, pos: [46 - 90, 56 - 78, 0], meta: 'Stage 1A (17.4 g total · 55m · Supports OFF) · Canonical 3×3 opentoy-modmount-v0.1 bay station (0.000 mm³ symdiff vs modmount_v02).' },
  { id: 'f1a_clp1', file: `${ASSET_BASE}/print/modmount_clip.stl`, code: 'CLP R2 #1', label: 'Canonical ModMount Clip #1', color: 0xd14343, pos: [92 - 90, 44 - 78, 0], meta: 'Flat-printed replaceable V-detent clip (0.000 mm³ Boolean equivalence vs modmount_v02).' },
  { id: 'f1a_clp2', file: `${ASSET_BASE}/print/modmount_clip.stl`, code: 'CLP R2 #2', label: 'Canonical ModMount Clip #2', color: 0xd14343, pos: [92 - 90, 74 - 78, 0], meta: 'Second canonical clip so KNC R1 and PAD R1 can both be dry-tested immediately.' },
  { id: 'f1a_knc', file: `${ASSET_BASE}/print/carrier_knob_abx00107.stl`, code: 'KNC R1', label: 'Reusable ABX00107 Knob Carrier', color: 0x16807c, pos: [134 - 90, 62 - 78, 0], meta: 'Actual reusable knob carrier (supportless ±Y landing feet + 45° X flare + 4× M3×6 blind bosses).' },
  { id: 'f1a_pad', file: `${ASSET_BASE}/print/carrier_gamepad_5743.stl`, code: 'PAD R1', label: 'Reusable #5743 Gamepad Carrier', color: 0x3b52a8, pos: [64 - 90, 108 - 78, 0], meta: 'Actual reusable Adafruit #5743 carrier (flat outer wing feet + 4× M2.5×6 blind bosses + front pinch access).' },
];

const FIT_1B_PARTS = [
  { id: 'f1b_sc1', file: `${ASSET_BASE}/print/coupon_screen_corner_m3.stl`, code: 'SC1 R1', label: 'Left Glass Corner & USB-C Coupon', color: 0xd96626, pos: [46 - 105, 94 - 94, 0], meta: 'Stage 1B (80.3 g total · 2h 16m · Supports OFF) · Tests R7.89 cover glass corner, 3 mm front lip, left dual USB-C portal, and both SP2L M3 wall ledges.' },
  { id: 'f1b_sp2a', file: `${ASSET_BASE}/print/retainer_bar_left.stl`, code: 'SP2L R1 #1', label: 'Reusable Left M3 Clamp Bar #1', color: 0x5c6978, pos: [104 - 105, 142 - 94, 0], meta: 'Actual production left rear M3 clamp bar (reused in final 5-piece pod assembly).' },
  { id: 'f1b_sp2b', file: `${ASSET_BASE}/print/retainer_bar_left.stl`, code: 'SP2L R1 #2', label: 'Reusable Left M3 Clamp Bar #2', color: 0x5c6978, pos: [104 - 105, 118 - 94, 0], meta: 'Second production left rear M3 clamp bar for full top+bottom left standoff test.' },
  { id: 'f1b_sd1', file: `${ASSET_BASE}/print/coupon_saddle_cheek.stl`, code: 'SD1 R1', label: 'Right Tray Saddle Cheek Coupon', color: 0x3b4450, pos: [106 - 105, 72 - 94, 0], meta: 'Tests 32° tilted saddle pocket, bottom tongue slot (+0.40 mm slip), and horizontal M3×16 counterbored lock bore.' },
  { id: 'f1b_st1', file: `${ASSET_BASE}/print/coupon_saddle_tongue.stl`, code: 'ST1 R1', label: 'Pod Tongue & Captive Nut Coupon', color: 0xd96626, pos: [164 - 105, 72 - 94, 0], meta: 'Tests flat-printed bottom locating tongue slip fit and rear drop-in captive M3 hex nut pocket.' },
];

const host = document.getElementById('canvas-host');
const statusEl = document.getElementById('load-status');
const calloutEl = document.getElementById('part-callout');
const partListEl = document.getElementById('part-list');
const motionPanel = document.getElementById('motion-panel');
const seqStatusEl = document.getElementById('seq-status');

const slCheek = document.getElementById('sl-cheek');
const slPod = document.getElementById('sl-pod');
const slRscrew = document.getElementById('sl-rscrew');
const slRet = document.getElementById('sl-ret');
const slDisp = document.getElementById('sl-disp');
const chkPinch = document.getElementById('chk-pinch');
const slCar = document.getElementById('sl-car');

const valCheek = document.getElementById('val-cheek');
const valPod = document.getElementById('val-pod');
const valRscrew = document.getElementById('val-rscrew');
const valRet = document.getElementById('val-ret');
const valDisp = document.getElementById('val-disp');
const valCar = document.getElementById('val-car');

const rowPod = document.getElementById('row-pod');
const rowRet = document.getElementById('row-ret');
const rowDisp = document.getElementById('row-disp');
const rowCar = document.getElementById('row-car');

const btnAutoplay = document.getElementById('btn-autoplay');
const chkHw = document.getElementById('chk-hardware');
const chkFuture = document.getElementById('chk-future');
const chkCorr = document.getElementById('chk-corridors');

const scene = new THREE.Scene();
scene.background = new THREE.Color(0xd5dee8);

const camera = new THREE.PerspectiveCamera(40, 1, 1, 3000);
const renderer = new THREE.WebGLRenderer({ antialias: true });
renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
host.appendChild(renderer.domElement);

const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
controls.dampingFactor = 0.08;

scene.add(new THREE.HemisphereLight(0xffffff, 0x6c7c8c, 0.95));
const keyLight = new THREE.DirectionalLight(0xffffff, 1.08);
keyLight.position.set(220, 340, 280);
scene.add(keyLight);
const fillLight = new THREE.DirectionalLight(0xdbe8f4, 0.55);
fillLight.position.set(-240, 180, -200);
scene.add(fillLight);

const grid = new THREE.GridHelper(360, 36, 0x8fa1b2, 0xb8c6d4);
scene.add(grid);

// CAD Z-up -> Three.js Y-up via Rx(-90 deg)
const rootAssembled = new THREE.Group();
rootAssembled.rotation.x = -Math.PI / 2;
scene.add(rootAssembled);

const rootFit1A = new THREE.Group();
rootFit1A.rotation.x = -Math.PI / 2;
rootFit1A.visible = false;
scene.add(rootFit1A);

const rootFit1B = new THREE.Group();
rootFit1B.rotation.x = -Math.PI / 2;
rootFit1B.visible = false;
scene.add(rootFit1B);

// Physically separated kinematic groups inside rootAssembled
const grpCheekLeft = new THREE.Group();
const grpCheekRight = new THREE.Group();
const grpPod = new THREE.Group();
const grpRetainerScrews = new THREE.Group();
const grpRetainer = new THREE.Group();
const grpDisplay = new THREE.Group();
const grpCarrier = new THREE.Group();
rootAssembled.add(grpCheekLeft, grpCheekRight, grpPod, grpRetainerScrews, grpRetainer, grpDisplay, grpCarrier);

function makeSimScreenMesh() {
  const c = document.createElement('canvas');
  c.width = 800;
  c.height = 480;
  const ctx = c.getContext('2d');
  ctx.fillStyle = '#141a21';
  ctx.fillRect(0, 0, 800, 480);
  ctx.strokeStyle = '#1e2833';
  ctx.lineWidth = 1;
  for (let x = 0; x <= 800; x += 40) { ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, 480); ctx.stroke(); }
  for (let y = 0; y <= 480; y += 40) { ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(800, y); ctx.stroke(); }
  ctx.strokeStyle = '#4c88aa';
  ctx.lineWidth = 3;
  ctx.strokeRect(14, 14, 772, 452);
  ctx.fillStyle = '#18202a';
  ctx.strokeStyle = '#e8923e';
  ctx.lineWidth = 3;
  ctx.fillRect(140, 185, 520, 110);
  ctx.strokeRect(140, 185, 520, 110);
  ctx.fillStyle = '#f4b05c';
  ctx.font = 'bold 34px system-ui, sans-serif';
  ctx.textAlign = 'center';
  ctx.fillText('SIMULATED DISPLAY', 400, 234);
  ctx.fillStyle = '#b6cada';
  ctx.font = '19px system-ui, sans-serif';
  ctx.fillText('7.0" Active Viewport · No New Firmware', 400, 270);

  const tex = new THREE.CanvasTexture(c);
  tex.colorSpace = THREE.SRGBColorSpace;
  const geom = new THREE.PlaneGeometry(154.88, 86.72);
  const mat = new THREE.MeshStandardMaterial({ map: tex, roughness: 0.2, metalness: 0.05, side: THREE.FrontSide });
  const mesh = new THREE.Mesh(geom, mat);
  const pivot = new THREE.Group();
  pivot.position.set(0, 148.0, 34.0);
  pivot.rotation.x = TILT_RAD;
  const inner = new THREE.Group();
  inner.position.set(0, 2.2 - 0.92, 68.0);
  mesh.rotation.x = Math.PI / 2;
  inner.add(mesh);
  pivot.add(inner);
  pivot.userData = { partId: 'asm_screen_glass' };
  return pivot;
}

const simScreenObj = makeSimScreenMesh();
grpDisplay.add(simScreenObj);

const meshById = new Map();
const clickableByMode = { assembled: [], fit1a: [], fit1b: [] };
let currentMode = 'assembled';
let autoplay = false;
let animT = 0;
let illustrativeMode = false;

function stopAutoplay() {
  autoplay = false;
  btnAutoplay.setAttribute('aria-pressed', 'false');
  btnAutoplay.classList.remove('active');
}

function activeRoot() {
  if (currentMode === 'fit1a') return rootFit1A;
  if (currentMode === 'fit1b') return rootFit1B;
  return rootAssembled;
}

function resetCamera() {
  const root = activeRoot();
  root.updateMatrixWorld(true);
  const box = new THREE.Box3().setFromObject(root);
  if (box.isEmpty()) return;
  const center = box.getCenter(new THREE.Vector3());
  const radius = box.getSize(new THREE.Vector3()).length() / 2;
  const halfV = THREE.MathUtils.degToRad(camera.fov / 2);
  const halfH = Math.atan(Math.tan(halfV) * camera.aspect);
  const dist = (radius * 1.15) / Math.sin(Math.min(halfV, halfH));
  const dir = currentMode === 'assembled'
    ? new THREE.Vector3(-0.62, 0.56, 0.72).normalize()
    : new THREE.Vector3(0.0, 0.85, 0.52).normalize();
  camera.position.copy(center).addScaledVector(dir, dist);
  controls.target.copy(center);
  controls.update();
}

function resizeViewport() {
  const rect = host.getBoundingClientRect();
  const w = Math.max(200, Math.floor(rect.width));
  const h = Math.max(200, Math.floor(rect.height));
  camera.aspect = w / h;
  camera.updateProjectionMatrix();
  renderer.setSize(w, h, false);
}
new ResizeObserver(() => { resizeViewport(); }).observe(host);
resizeViewport();

function applyKinematics(customStatus) {
  let cheek = parseFloat(slCheek.value);
  let podLift = parseFloat(slPod.value);
  let rscrew = parseFloat(slRscrew.value);
  let retPull = parseFloat(slRet.value);
  let dispPull = parseFloat(slDisp.value);
  let pinched = chkPinch.checked;
  let carLift = parseFloat(slCar.value);

  // Enforce sequential mechanical release gates:
  const podUnlocked = cheek >= 14;
  if (!podUnlocked) {
    podLift = 0;
    slPod.value = 0;
  }
  slPod.disabled = !podUnlocked;
  rowPod.classList.toggle('locked', !podUnlocked);

  const retUnlocked = rscrew >= 18;
  if (!retUnlocked) {
    retPull = 0;
    slRet.value = 0;
  }
  slRet.disabled = !retUnlocked;
  rowRet.classList.toggle('locked', !retUnlocked);

  const dispUnlocked = retUnlocked && retPull >= 30;
  if (!dispUnlocked) {
    dispPull = 0;
    slDisp.value = 0;
  }
  slDisp.disabled = !dispUnlocked;
  rowDisp.classList.toggle('locked', !dispUnlocked);

  if (!pinched) {
    carLift = 0;
    slCar.value = 0;
  }
  slCar.disabled = !pinched;
  rowCar.classList.toggle('locked', !pinched);

  // Keep SP2L/SP2R physically clear behind display if both are pulled
  const effectiveRetPull = dispPull > 0 ? Math.max(retPull, dispPull + 24) : retPull;

  valCheek.textContent = cheek >= 14 ? `${cheek} mm (unlocked)` : `${cheek} mm`;
  valPod.textContent = podUnlocked ? `${podLift} mm` : '0 mm (unlock #1)';
  valRscrew.textContent = rscrew >= 18 ? `${rscrew} mm (removed)` : `${rscrew} mm`;
  valRet.textContent = retUnlocked ? `${retPull} mm` : '0 mm (remove #3)';
  valDisp.textContent = dispUnlocked ? `${dispPull} mm` : '0 mm (pull #4)';
  valCar.textContent = pinched ? `${carLift} mm` : '0 mm (pinch #6)';

  // Apply transforms to physically separated groups
  grpCheekLeft.position.set(-cheek, 0, 0);
  grpCheekRight.position.set(cheek, 0, 0);
  grpPod.position.set(...scrOffset(podLift, 0));
  grpRetainerScrews.position.set(...scrOffset(podLift, rscrew));
  grpRetainer.position.set(...scrOffset(podLift, effectiveRetPull));
  grpDisplay.position.set(...scrOffset(podLift, dispPull));
  grpCarrier.position.set(0, 0, carLift);

  // Hide rear clamp screws once withdrawn & bars start moving (clean visual release)
  const rscrewMesh = meshById.get('asm_fasteners_retainers');
  if (rscrewMesh) {
    rscrewMesh.visible = chkHw.checked && !(rscrew >= 20 && effectiveRetPull > 2);
  }
  // Hide cheek bolts once backed fully out and pod lifts
  const clMesh = meshById.get('asm_fasteners_cheek_left');
  const crMesh = meshById.get('asm_fasteners_cheek_right');
  const showCheek = chkHw.checked && !(cheek >= 16 && podLift > 4);
  if (clMesh) clMesh.visible = showCheek;
  if (crMesh) crMesh.visible = showCheek;

  // Swap seated vs canonical pinched CLP R2 clip mesh (source-backed 1.40 mm/side state)
  const clipSeated = meshById.get('asm_clips');
  const clipPinched = meshById.get('asm_clips_pinched');
  if (clipSeated) clipSeated.visible = !pinched;
  if (clipPinched) clipPinched.visible = pinched;

  if (customStatus) {
    seqStatusEl.textContent = customStatus;
  } else if (illustrativeMode) {
    seqStatusEl.textContent = 'Illustrative exploded view (inspection only — not a simultaneous collision-checked path).';
  } else if (cheek === 0 && podLift === 0 && rscrew === 0 && retPull === 0 && dispPull === 0 && !pinched && carLift === 0) {
    seqStatusEl.textContent = 'Seated assembly · Unlock fasteners/clips in sequence before lifting parts.';
  } else {
    const active = [];
    if (cheek >= 14) active.push('cheek bolts unlocked');
    if (podLift > 0) active.push(`pod +${podLift} mm`);
    if (rscrew >= 18) active.push('rear bar screws removed');
    if (retPull > 0) active.push(`SP2 bars +${retPull} mm`);
    if (dispPull > 0) active.push(`display +${dispPull} mm`);
    if (pinched) active.push(carLift > 0 ? `CLP R2 pinched + carriers +${carLift} mm` : 'CLP R2 pinched (1.40 mm/side)');
    seqStatusEl.textContent = `Active sequence: ${active.join(' → ') || 'partially unlocked'}`;
  }
}

function applyVisibility() {
  const showHw = chkHw.checked;
  const showFut = chkFuture.checked;
  const showCor = chkCorr.checked;
  simScreenObj.visible = showHw;
  for (const p of ASSEMBLED_PARTS) {
    const m = meshById.get(p.id);
    if (!m) continue;
    if (p.kind === 'hw') m.visible = showHw;
    if (p.kind === 'future') m.visible = showFut;
    if (p.kind === 'corridor') m.visible = showCor;
  }
  applyKinematics();
}

let selectedId = null;
function selectPart(partObj) {
  selectedId = partObj ? partObj.id : null;
  for (const el of partListEl.querySelectorAll('.part-item')) {
    el.classList.toggle('selected', el.dataset.partId === selectedId);
  }
  for (const [id, mesh] of meshById.entries()) {
    if (!mesh.material || !mesh.material.emissive) continue;
    mesh.material.emissive.setHex(id === selectedId ? 0x3b2a08 : 0x000000);
  }
  if (partObj) {
    calloutEl.innerHTML = `<strong><code>${partObj.code}</code> · ${partObj.label}</strong> — ${partObj.meta}`;
  }
}

function rebuildPartList() {
  partListEl.innerHTML = '';
  const list = currentMode === 'fit1a' ? FIT_1A_PARTS : currentMode === 'fit1b' ? FIT_1B_PARTS : ASSEMBLED_PARTS;
  for (const p of list) {
    if (p.listHidden) continue;
    const li = document.createElement('li');
    li.className = 'part-item';
    li.dataset.partId = p.id;
    const tagCls = p.kind === 'hw' || p.kind === 'future' || p.kind === 'corridor' ? 'tag hw' : 'tag';
    const tagTxt = p.kind === 'future' ? 'Reserved' : p.kind === 'corridor' ? 'Keepout' : p.kind === 'hw' ? 'HW Ref' : 'PLA';
    li.innerHTML = `
      <span class="part-left">
        <span class="swatch" style="background:#${p.color.toString(16).padStart(6, '0')}"></span>
        <span><strong>${p.code}</strong> ${p.label}</span>
      </span>
      <span class="${tagCls}">${tagTxt}</span>`;
    li.addEventListener('click', () => selectPart(p));
    partListEl.appendChild(li);
  }
}

function setMode(mode) {
  stopAutoplay();
  currentMode = mode;
  rootAssembled.visible = mode === 'assembled';
  rootFit1A.visible = mode === 'fit1a';
  rootFit1B.visible = mode === 'fit1b';
  motionPanel.style.display = mode === 'assembled' ? '' : 'none';
  for (const [id, m] of [['mode-assembled', 'assembled'], ['mode-fit1a', 'fit1a'], ['mode-fit1b', 'fit1b']]) {
    const btn = document.getElementById(id);
    btn.classList.toggle('active', m === mode);
    btn.setAttribute('aria-pressed', String(m === mode));
  }
  rebuildPartList();
  resetCamera();
}

document.getElementById('mode-assembled').addEventListener('click', () => setMode('assembled'));
document.getElementById('mode-fit1a').addEventListener('click', () => setMode('fit1a'));
document.getElementById('mode-fit1b').addEventListener('click', () => setMode('fit1b'));
document.getElementById('btn-reset-cam').addEventListener('click', resetCamera);

for (const sl of [slCheek, slPod, slRscrew, slRet, slDisp, slCar]) {
  sl.addEventListener('input', () => {
    stopAutoplay();
    illustrativeMode = false;
    applyKinematics();
  });
}
chkPinch.addEventListener('change', () => {
  stopAutoplay();
  illustrativeMode = false;
  applyKinematics();
});
for (const chk of [chkHw, chkFuture, chkCorr]) {
  chk.addEventListener('change', applyVisibility);
}

document.getElementById('btn-seated').addEventListener('click', () => {
  stopAutoplay();
  illustrativeMode = false;
  slCheek.value = 0;
  slPod.value = 0;
  slRscrew.value = 0;
  slRet.value = 0;
  slDisp.value = 0;
  chkPinch.checked = false;
  slCar.value = 0;
  applyKinematics('Seated assembly · All fasteners & canonical CLP R2 clips locked.');
});

document.getElementById('btn-rear-load').addEventListener('click', () => {
  stopAutoplay();
  illustrativeMode = false;
  slCheek.value = 18;
  slPod.value = 40;
  slRscrew.value = 24;
  slRet.value = 55;
  slDisp.value = 60;
  chkPinch.checked = false;
  slCar.value = 0;
  applyKinematics('Rear-load service pose: cheek bolts out → pod lifted → rear M3 screws removed → SP2L/R pulled → display clear.');
});

document.getElementById('btn-explode').addEventListener('click', () => {
  stopAutoplay();
  illustrativeMode = true;
  slCheek.value = 18;
  slPod.value = 55;
  slRscrew.value = 24;
  slRet.value = 55;
  slDisp.value = 60;
  chkPinch.checked = true;
  slCar.value = 32;
  applyKinematics();
});

btnAutoplay.addEventListener('click', () => {
  illustrativeMode = false;
  autoplay = !autoplay;
  btnAutoplay.setAttribute('aria-pressed', String(autoplay));
  btnAutoplay.classList.toggle('active', autoplay);
  if (autoplay) {
    animT = 0;
  } else {
    applyKinematics();
  }
});

// Raycasting click-to-inspect
const raycaster = new THREE.Raycaster();
const pointer = new THREE.Vector2();
renderer.domElement.addEventListener('click', (ev) => {
  const rect = renderer.domElement.getBoundingClientRect();
  pointer.x = ((ev.clientX - rect.left) / rect.width) * 2 - 1;
  pointer.y = -((ev.clientY - rect.top) / rect.height) * 2 + 1;
  raycaster.setFromCamera(pointer, camera);
  const visibleTargets = clickableByMode[currentMode].filter((m) => m.visible);
  const hits = raycaster.intersectObjects(visibleTargets, false);
  if (hits.length > 0 && hits[0].object.userData.part) {
    selectPart(hits[0].object.userData.part);
  }
});

async function loadAll() {
  const cache = new Map();
  async function getGeom(url) {
    if (!cache.has(url)) cache.set(url, await fetchStlGeometry(url));
    return cache.get(url);
  }

  let loaded = 0;
  const total = ASSEMBLED_PARTS.length + FIT_1A_PARTS.length + FIT_1B_PARTS.length;

  for (const p of ASSEMBLED_PARTS) {
    const geom = await getGeom(p.file);
    const transp = p.opacity !== undefined && p.opacity < 1.0;
    const isMetal = p.code.startsWith('M3') || p.code === 'ABX-SHF';
    const mat = new THREE.MeshStandardMaterial({
      color: p.color,
      roughness: p.kind === 'hw' ? 0.30 : 0.44,
      metalness: isMetal ? 0.68 : 0.06,
      transparent: transp,
      opacity: transp ? p.opacity : 1.0,
      depthWrite: !transp,
    });
    const mesh = new THREE.Mesh(geom, mat);
    if (p.loc) mesh.position.set(...p.loc);
    mesh.userData.part = p;
    if (p.role === 'cheek_left') grpCheekLeft.add(mesh);
    else if (p.role === 'cheek_right') grpCheekRight.add(mesh);
    else if (p.role === 'pod' || p.role === 'pod_hw') grpPod.add(mesh);
    else if (p.role === 'retainer_screws') grpRetainerScrews.add(mesh);
    else if (p.role === 'retainer') grpRetainer.add(mesh);
    else if (p.role === 'display') grpDisplay.add(mesh);
    else if (
      p.role === 'carrier' || p.role === 'carrier_hw' || p.role === 'gamepad_hw' ||
      p.role === 'clip_seated' || p.role === 'clip_pinched'
    ) grpCarrier.add(mesh);
    else rootAssembled.add(mesh);
    meshById.set(p.id, mesh);
    clickableByMode.assembled.push(mesh);
    statusEl.textContent = `Loaded ${++loaded}/${total} STLs…`;
  }

  for (const [list, root, key] of [[FIT_1A_PARTS, rootFit1A, 'fit1a'], [FIT_1B_PARTS, rootFit1B, 'fit1b']]) {
    for (const p of list) {
      const geom = await getGeom(p.file);
      const mat = new THREE.MeshStandardMaterial({ color: p.color, roughness: 0.42, metalness: 0.05 });
      const mesh = new THREE.Mesh(geom, mat);
      mesh.position.set(...p.pos);
      mesh.userData.part = p;
      root.add(mesh);
      meshById.set(p.id, mesh);
      clickableByMode[key].push(mesh);
      statusEl.textContent = `Loaded ${++loaded}/${total} STLs…`;
    }
  }

  statusEl.textContent = `Ready · ${total} exact CAD STLs`;
  applyVisibility();
  rebuildPartList();
  resetCamera();
}

loadAll().catch((err) => {
  statusEl.textContent = `Load error: ${err.message}`;
  console.error(err);
});

function seg(t, a, b) {
  if (t <= a) return 0;
  if (t >= b) return 1;
  const u = (t - a) / (b - a);
  return u * u * (3 - 2 * u);
}

// Physical sequential service animation (14-second cycle, returns cleanly to Seated!)
function stepServiceSequence(t) {
  const cycle = 14.0;
  const phase = t % cycle;
  // Disassembly (0..7.5s) -> Hold (7.5..8.5s) -> Reverse re-assembly (8.5..13.0s) -> Seated pause (13.0..14.0s)
  let cheek = 0, pod = 0, rscrew = 0, ret = 0, disp = 0, pinch = false, car = 0;
  let label = 'Seated assembly';

  if (phase < 7.5) {
    cheek = Math.round(18 * seg(phase, 0.2, 1.2));
    pod = Math.round(45 * seg(phase, 1.3, 2.5));
    rscrew = Math.round(24 * seg(phase, 2.6, 3.6));
    ret = Math.round(55 * seg(phase, 3.7, 4.7));
    disp = Math.round(62 * seg(phase, 4.8, 5.9));
    pinch = phase >= 6.0;
    car = Math.round(32 * seg(phase, 6.3, 7.4));
    if (phase < 1.3) label = 'Service Step 1: Backing out side M3×16 cheek bolts (±X)…';
    else if (phase < 2.6) label = 'Service Step 2: Lifting removable 5-piece screen pod (+Z_scr)…';
    else if (phase < 3.7) label = 'Service Step 3: Removing 8× rear clamp bar M3 screws (+Y_scr)…';
    else if (phase < 4.8) label = 'Service Step 4: Pulling 4× SP2L/SP2R clamp bars (+Y_scr)…';
    else if (phase < 6.0) label = 'Service Step 5: Pulling Waveshare 7" display rearward (+Y_scr)…';
    else if (phase < 6.3) label = 'Service Step 6: Pinching canonical CLP R2 clips (1.40 mm/side)…';
    else label = 'Service Step 7: Lifting unlocked ModMount carriers (+Z)…';
  } else if (phase < 8.5) {
    cheek = 18; pod = 45; rscrew = 24; ret = 55; disp = 62; pinch = true; car = 32;
    label = 'Fully serviced · Returning to seated assembly in reverse order…';
  } else if (phase < 13.0) {
    const r = phase - 8.5; // 0..4.5s reverse
    car = Math.round(32 * (1 - seg(r, 0.0, 0.8)));
    pinch = r < 0.95;
    disp = Math.round(62 * (1 - seg(r, 1.0, 1.8)));
    ret = Math.round(55 * (1 - seg(r, 1.9, 2.6)));
    rscrew = Math.round(24 * (1 - seg(r, 2.7, 3.2)));
    pod = Math.round(45 * (1 - seg(r, 3.3, 3.9)));
    cheek = Math.round(18 * (1 - seg(r, 4.0, 4.5)));
    label = 'Re-assembling in reverse physical order → Seated…';
  } else {
    label = 'Seated assembly · All fasteners & canonical CLP R2 clips locked.';
  }

  slCheek.value = cheek;
  slPod.value = pod;
  slRscrew.value = rscrew;
  slRet.value = ret;
  slDisp.value = disp;
  chkPinch.checked = pinch;
  slCar.value = car;
  applyKinematics(label);
}

let lastNow = performance.now();
function animate(now) {
  requestAnimationFrame(animate);
  const dt = Math.min(0.05, (now - lastNow) / 1000);
  lastNow = now;
  if (autoplay && currentMode === 'assembled') {
    animT += dt;
    stepServiceSequence(animT);
  }
  controls.update();
  renderer.render(scene, camera);
}
requestAnimationFrame(animate);
