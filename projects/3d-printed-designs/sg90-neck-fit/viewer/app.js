// app.js — Interactive 3D Assembly & Motion Viewer for OpenToy sg90-neck-fit (R2)
// Loads actual exported CAD STLs and applies exact R2 kinematic transforms & servicing vectors.
// Offline-capable: uses vendored MIT Three.js 0.185.1 + OrbitControls (zero runtime CDN calls).

import * as THREE from './vendor/three.module.min.js';
import { OrbitControls } from './vendor/OrbitControls.js';
import { fetchStlGeometry } from './stl-loader.js';

const ASSET_BASE = (document.documentElement.dataset.assetBase || '..').replace(/\/$/, '');
const PITCH_AXIS_Z = 98.0;
const BROW_PIVOT_X = 15.5;
const BROW_PIVOT_Z = 17.5;

function rightBrowDeg(leftDeg) {
  const rad = THREE.MathUtils.degToRad(leftDeg);
  return -THREE.MathUtils.radToDeg(Math.atan2(Math.sin(rad), 2.0 - Math.cos(rad)));
}

const ASSEMBLED_PARTS = [
  { id: 'asm_m1a_base', code: 'B1 R2', label: 'M1A Desk Base', color: 0x5e7789, kind: 'pla', group: 'root', meta: 'Printable PLA (Module 1, piece 1/5) · Open-bottom roomy Yaw SG90 cradle (+0.75 mm/side) with 45° ear stop, 11.2 mm rear plug tunnel, lower glue windows, bayonet retention ledges (Supports OFF).' },
  { id: 'asm_m1b_yaw_turn', code: 'Y1 R2', label: 'M1B Yaw Turntable', color: 0x1c6b82, kind: 'pla', group: 'yaw', meta: 'Printable PLA (Module 1, piece 2/5) · Twist-lock captive across ±55° (software target ±45°), underside single-arm horn slot, top Ø6.0 mm screw bore + 2×2 16 mm DUPLO studs.' },
  { id: 'asm_m2a_neck_yoke', code: 'N1 R2', label: 'M2A Neck Pitch Yoke', color: 0xcf721e, kind: 'pla', group: 'yoke', meta: 'Printable PLA (Module 2, piece 3/5) · Bottom 2×2 DUPLO socket, dual keyed C-cup pitch bearings, outboard 45° open-top Pitch SG90 cradle + bottom plug chute (Supports OFF).' },
  { id: 'asm_m2b_pitch_carrier', code: 'P1 R2', label: 'M2B Pitch Carrier', color: 0xb53e24, kind: 'pla', group: 'pitch', meta: 'Printable PLA (Module 2, piece 4/5) · Outboard double-D keyed trunnions (drop-in +90°, captive ±40°, software target ±25°), open-top vertical single-arm horn slot, straight-through Ø6.4 mm screw bore, front 2×2 DUPLO studs.' },
  { id: 'asm_m3_face_body', code: 'F1 R2', label: 'M3 Face Shell (PIP)', color: 0xdecba6, kind: 'pla', group: 'face', meta: 'Printable PLA (Module 3, piece 5/5 — printed face-down with Brows L/R as 1 print-in-place object, Supports OFF, 0 ties) · Rear 2×2 DUPLO socket + roomy open-back Expression SG90 cradle.' },
  { id: 'asm_m3_brow_l', code: 'F1-L', label: 'M3 Left Brow (PIP)', color: 0x1d2c3c, kind: 'pla', group: 'browL', meta: 'Print-in-place captive 360° chevron pivot (0.45 mm radial / 0.60 mm axial gap) + nose coupler pin + rear +X single-arm horn crank + front Ø5.4 mm screw bore.' },
  { id: 'asm_m3_brow_r', code: 'F1-R', label: 'M3 Right Brow (PIP)', color: 0x1d2c3c, kind: 'pla', group: 'browR', meta: 'Print-in-place captive 360° chevron pivot (0.45 mm radial / 0.60 mm axial gap) + radial U-fork coupler driven symmetrically by Left Brow.' },
  { id: 'asm_servo_yaw', code: 'SG90-1', label: 'Servo 1 (Yaw · Ref)', color: 0x0f54a8, kind: 'hw', group: 'servoYaw', meta: 'Non-printed hardware reference · Slides straight UP (+Z) from open bottom of B1 R2 with H1 pre-mounted (zero spline twist).' },
  { id: 'asm_servo_pitch', code: 'SG90-2', label: 'Servo 2 (Pitch · Ref)', color: 0x0f54a8, kind: 'hw', group: 'servoPitch', meta: 'Non-printed hardware reference · Slides straight DOWN (-Z) into open top of N1 R2 with H2 pre-mounted; lifts out without removing P1/F1.' },
  { id: 'asm_servo_exp', code: 'SG90-3', label: 'Servo 3 (Brow · Ref)', color: 0x0f54a8, kind: 'hw', group: 'servoExp', meta: 'Non-printed hardware reference · Slides straight FORWARD (+Y) into open back of F1 R2 with H3 pre-mounted; balances Pitch CG within 1.6–2.8 mm of axis.' },
  { id: 'asm_horn_yaw', code: 'H1', label: 'Yaw Stock Horn (Ref)', color: 0xf4f4ee, kind: 'hw', group: 'hornYaw', meta: 'Non-printed supplied white single-arm horn (NEVER printed) · Center M2 spline screw recommended.' },
  { id: 'asm_horn_pitch', code: 'H2', label: 'Pitch Stock Horn (Ref)', color: 0xf4f4ee, kind: 'hw', group: 'hornPitch', meta: 'Non-printed supplied white single-arm horn (NEVER printed) · Center M2 spline screw recommended.' },
  { id: 'asm_horn_exp', code: 'H3', label: 'Brow Stock Horn (Ref)', color: 0xf4f4ee, kind: 'hw', group: 'hornExp', meta: 'Non-printed supplied white single-arm horn (NEVER printed) · Center M2 spline screw recommended.' },
  { id: 'asm_wire_yaw', code: 'W1', label: 'Yaw Lead Envelope', color: 0x20252c, kind: 'hw', group: 'servoYaw', meta: 'Non-printed lead envelope · 11.2 mm open-bottom rear tunnel passes full 8.2 × 3.0 × 14.5 mm 3-pin plug.' },
  { id: 'asm_wire_pitch', code: 'W2', label: 'Pitch Lead Envelope', color: 0x20252c, kind: 'hw', group: 'servoPitch', meta: 'Non-printed lead envelope · 11.4 × 11.2 mm bottom chute passes full 3-pin plug straight down.' },
  { id: 'asm_wire_exp', code: 'W3', label: 'Brow Lead Envelope', color: 0x20252c, kind: 'hw', group: 'servoExp', meta: 'Non-printed lead envelope · Open +X rear slot passes full 3-pin plug for loose pitch service loop.' },
];

const FIT_PARTS = [
  { id: 'fit_pockets', file: `${ASSET_BASE}/print/fit_pockets.stl`, code: 'PKT R2', label: '3-Pocket SG90 Gauge', color: 0x246f84, pos: [76 - 91, 48 - 94, 0], meta: 'Tests +0.40 (P.40), +0.75 (P.75 default roomy), and +1.10 (P1.1) mm/side clearances + 11.2 mm rear plug gate + lower glue windows + optional gentle ear tab (1.02% strain).' },
  { id: 'fit_horns', file: `${ASSET_BASE}/print/fit_horns.stl`, code: 'HRN R2', label: 'Stock Horn Capture Gauge', color: 0xcf721e, pos: [52 - 91, 104 - 94, 0], meta: 'Tests supplied single-arm (+0.40 S.40, +0.60 S.60 mm/side) and double-arm (+0.55 D.55 mm/side) horn capture + Ø5.8 mm center screw bores.' },
  { id: 'fit_pip_pivot', file: `${ASSET_BASE}/print/fit_pip_pivot.stl`, code: 'PIP R2', label: 'Print-in-Place Brow Pivot', color: 0x223446, pos: [124 - 91, 100 - 94, 0], meta: '3-body print-in-place dual 360° chevron pivot (G.45 R2 = 0.45 mm radial / 0.60 mm axial gap) + radial fork-and-pin coupler.' },
  { id: 'fit_duplo_base', file: `${ASSET_BASE}/print/fit_duplo_base.stl`, code: 'DB2 R2', label: '16 mm DUPLO Stud Base', color: 0x5e7789, pos: [54 - 91, 149 - 94, 0], meta: 'Unmodified cfinke/LEGO.scad (MIT) 2×2 DUPLO 16 mm stud comparator.' },
  { id: 'fit_duplo_plate', file: `${ASSET_BASE}/print/fit_duplo_plate.stl`, code: 'DP2 R2', label: '16 mm DUPLO Socket Plate', color: 0x7e95a5, pos: [104 - 91, 149 - 94, 0], meta: 'Unmodified cfinke/LEGO.scad (MIT) 2×2 DUPLO 16 mm socket comparator.' },
  { id: 'shim_wedge_s1', file: `${ASSET_BASE}/print/shim_wedge_s1.stl`, code: 'S1 R2', label: 'Wedge Shim S1 (0.6–1.2 mm)', color: 0xcf6035, pos: [146 - 91, 26 - 94, 0], meta: 'Separate drop-in tapered wedge to snug undersized clones without glue.' },
  { id: 'shim_wedge_s2', file: `${ASSET_BASE}/print/shim_wedge_s2.stl`, code: 'S2 R2', label: 'Wedge Shim S2 (1.0–1.8 mm)', color: 0xa83b1f, pos: [146 - 91, 52 - 94, 0], meta: 'Thicker separate drop-in tapered wedge for extra-roomy pockets or narrow clones.' },
];

const host = document.getElementById('canvas-host');
const statusEl = document.getElementById('load-status');
const calloutEl = document.getElementById('part-callout');
const partListEl = document.getElementById('part-list');
const motionPanel = document.getElementById('motion-panel');

const slYaw = document.getElementById('sl-yaw');
const slPitch = document.getElementById('sl-pitch');
const slBrow = document.getElementById('sl-brow');
const slExplode = document.getElementById('sl-explode');
const valYaw = document.getElementById('val-yaw');
const valPitch = document.getElementById('val-pitch');
const valBrow = document.getElementById('val-brow');
const valExplode = document.getElementById('val-explode');
const btnAutoplay = document.getElementById('btn-autoplay');
const chkHardware = document.getElementById('chk-hardware');

const scene = new THREE.Scene();
scene.background = new THREE.Color(0xcbd5e1);

const camera = new THREE.PerspectiveCamera(42, 1, 1, 2000);
const renderer = new THREE.WebGLRenderer({ antialias: true });
renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
host.appendChild(renderer.domElement);

const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
controls.dampingFactor = 0.08;

scene.add(new THREE.HemisphereLight(0xffffff, 0x6c7c8c, 0.95));
const keyLight = new THREE.DirectionalLight(0xffffff, 1.05);
keyLight.position.set(160, 260, 220);
scene.add(keyLight);
const fillLight = new THREE.DirectionalLight(0xdbe8f4, 0.50);
fillLight.position.set(-180, 140, -140);
scene.add(fillLight);

const grid = new THREE.GridHelper(260, 26, 0x8fa1b2, 0xb2c0ce);
scene.add(grid);

const cadAssembledRoot = new THREE.Group();
cadAssembledRoot.rotation.x = -Math.PI / 2;
scene.add(cadAssembledRoot);

const cadFitRoot = new THREE.Group();
cadFitRoot.rotation.x = -Math.PI / 2;
cadFitRoot.visible = false;
scene.add(cadFitRoot);

const grpYaw = new THREE.Group();
const grpHornYaw = new THREE.Group();
const grpYoke = new THREE.Group();
const grpPitch = new THREE.Group();
grpPitch.position.set(0, 0, PITCH_AXIS_Z);
const grpHornPitch = new THREE.Group();
const grpFace = new THREE.Group();
const grpBrowL = new THREE.Group();
grpBrowL.position.set(-BROW_PIVOT_X, 0, BROW_PIVOT_Z);
const grpHornExp = new THREE.Group();
const grpBrowR = new THREE.Group();
grpBrowR.position.set(BROW_PIVOT_X, 0, BROW_PIVOT_Z);

const grpServoYaw = new THREE.Group();
const grpServoPitch = new THREE.Group();
const grpServoExp = new THREE.Group();

cadAssembledRoot.add(grpServoYaw);
cadAssembledRoot.add(grpYaw);
grpYaw.add(grpHornYaw);
grpYaw.add(grpYoke);
grpYoke.add(grpServoPitch);
grpYoke.add(grpPitch);
grpPitch.add(grpHornPitch);
grpPitch.add(grpFace);
grpFace.add(grpServoExp);
grpFace.add(grpBrowL);
grpBrowL.add(grpHornExp);
grpFace.add(grpBrowR);

const GROUP_MAP = {
  root: cadAssembledRoot,
  yaw: grpYaw,
  hornYaw: grpHornYaw,
  yoke: grpYoke,
  pitch: grpPitch,
  hornPitch: grpHornPitch,
  face: grpFace,
  browL: grpBrowL,
  hornExp: grpHornExp,
  browR: grpBrowR,
  servoYaw: grpServoYaw,
  servoPitch: grpServoPitch,
  servoExp: grpServoExp,
};

const meshById = new Map();
const clickableAssembled = [];
const clickableFit = [];
const geomCache = new Map();
let currentMode = 'assembled';
let autoplay = false;
let animT = 0;

function resetCamera(mode) {
  const root = mode === 'fitplate' ? cadFitRoot : cadAssembledRoot;
  root.updateMatrixWorld(true);
  const bounds = new THREE.Box3().setFromObject(root);
  if (bounds.isEmpty()) return;
  const center = bounds.getCenter(new THREE.Vector3());
  const radius = bounds.getSize(new THREE.Vector3()).length() / 2;
  const halfVertical = THREE.MathUtils.degToRad(camera.fov / 2);
  const halfHorizontal = Math.atan(Math.tan(halfVertical) * camera.aspect);
  const distance = radius * 1.12 / Math.sin(Math.min(halfVertical, halfHorizontal));
  // CAD +Y (the face) becomes world -Z; frame actual meshes, including explosion.
  const direction = mode === 'fitplate'
    ? new THREE.Vector3(0, 1.4, 1).normalize()
    : new THREE.Vector3(1, 0.65, -1.5).normalize();
  controls.target.copy(center);
  camera.position.copy(center).addScaledVector(direction, distance);
  controls.update();
}

function updateKinematics() {
  const yDeg = Number(slYaw.value);
  const pDeg = Number(slPitch.value);
  const bDeg = Number(slBrow.value);
  const rDeg = rightBrowDeg(bDeg);
  const exp = Number(slExplode.value) / 100.0;

  valYaw.textContent = `${yDeg.toFixed(1)}°`;
  valPitch.textContent = `${pDeg.toFixed(1)}°`;
  valBrow.textContent = `${bDeg.toFixed(1)}° (R: ${rDeg.toFixed(1)}°)`;
  valExplode.textContent = `${Math.round(exp * 100)}%`;

  grpYaw.rotation.z = THREE.MathUtils.degToRad(yDeg);
  grpYaw.position.z = exp * 20.0;
  grpYoke.position.z = exp * 32.0;
  grpPitch.position.z = PITCH_AXIS_Z + exp * 22.0;
  grpPitch.rotation.x = THREE.MathUtils.degToRad(pDeg);
  grpFace.position.y = exp * 36.0;
  grpBrowL.rotation.y = THREE.MathUtils.degToRad(-bDeg);
  grpBrowR.rotation.y = THREE.MathUtils.degToRad(-rDeg);

  // R2 exact straight-line servicing explode vectors!
  grpServoYaw.position.z = -exp * 24.0;
  grpHornYaw.position.z = -exp * 14.0;
  grpServoPitch.position.z = exp * 28.0;
  grpHornPitch.position.z = exp * 18.0;
  grpServoExp.position.y = -exp * 28.0;
  grpHornExp.position.y = -exp * 14.0;
}

function selectPart(id) {
  const activeDefs = currentMode === 'assembled' ? ASSEMBLED_PARTS : FIT_PARTS;
  for (const [mid, mesh] of meshById.entries()) {
    mesh.material.emissive.setHex(mid === id ? 0x553300 : 0x000000);
  }
  for (const li of partListEl.querySelectorAll('.part-item')) {
    li.classList.toggle('selected', li.dataset.id === id);
  }
  const def = activeDefs.find((p) => p.id === id);
  if (def) {
    calloutEl.innerHTML = `<strong>${def.code} — ${def.label}</strong>: ${def.meta}`;
  }
}

function renderPartList() {
  const defs = currentMode === 'assembled' ? ASSEMBLED_PARTS : FIT_PARTS;
  partListEl.innerHTML = '';
  for (const d of defs) {
    const li = document.createElement('li');
    li.className = 'part-item';
    li.dataset.id = d.id;
    li.tabIndex = 0;
    const hex = `#${d.color.toString(16).padStart(6, '0')}`;
    const isHw = d.kind === 'hw';
    li.innerHTML = `
      <span class="part-left">
        <span class="swatch" style="background:${hex}"></span>
        <span><strong>${d.code}</strong> ${d.label}</span>
      </span>
      <span class="tag ${isHw ? 'hw' : ''}">${isHw ? 'Hardware' : 'Printable'}</span>
    `;
    li.addEventListener('click', () => selectPart(d.id));
    li.addEventListener('keydown', (e) => {
      if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); selectPart(d.id); }
    });
    partListEl.appendChild(li);
  }
}

async function loadAllMeshes() {
  let loaded = 0;
  const total = ASSEMBLED_PARTS.length + FIT_PARTS.length;
  for (const def of ASSEMBLED_PARTS) {
    const geom = await fetchStlGeometry(`${ASSET_BASE}/viewer/assets/${def.id}.stl`, geomCache);
    const mat = new THREE.MeshStandardMaterial({
      color: def.color,
      roughness: def.kind === 'hw' ? 0.34 : 0.48,
      metalness: 0.04,
    });
    const mesh = new THREE.Mesh(geom, mat);
    mesh.userData = { id: def.id, kind: def.kind };
    GROUP_MAP[def.group].add(mesh);
    meshById.set(def.id, mesh);
    clickableAssembled.push(mesh);
    loaded++;
    statusEl.textContent = `Loading CAD STLs (${loaded}/${total})…`;
  }
  for (const def of FIT_PARTS) {
    const geom = await fetchStlGeometry(def.file, geomCache);
    const mat = new THREE.MeshStandardMaterial({ color: def.color, roughness: 0.48, metalness: 0.03 });
    const mesh = new THREE.Mesh(geom, mat);
    mesh.position.set(def.pos[0], def.pos[1], def.pos[2]);
    mesh.userData = { id: def.id, kind: 'pla' };
    cadFitRoot.add(mesh);
    meshById.set(def.id, mesh);
    clickableFit.push(mesh);
    loaded++;
    statusEl.textContent = `Loading CAD STLs (${loaded}/${total})…`;
  }
  statusEl.textContent = `Loaded ${total} exact R2 CAD STLs · Ready`;
  renderPartList();
  updateKinematics();
  resetCamera('assembled');
}

const raycaster = new THREE.Raycaster();
const ptr = new THREE.Vector2();
let downPos = null;
renderer.domElement.addEventListener('pointerdown', (e) => { downPos = [e.clientX, e.clientY]; });
renderer.domElement.addEventListener('pointerup', (e) => {
  if (!downPos) return;
  if (Math.hypot(e.clientX - downPos[0], e.clientY - downPos[1]) > 5) return;
  const rect = renderer.domElement.getBoundingClientRect();
  ptr.x = ((e.clientX - rect.left) / rect.width) * 2 - 1;
  ptr.y = -((e.clientY - rect.top) / rect.height) * 2 + 1;
  raycaster.setFromCamera(ptr, camera);
  const targets = (currentMode === 'assembled' ? clickableAssembled : clickableFit).filter((m) => m.visible);
  const hits = raycaster.intersectObjects(targets, false);
  if (hits.length > 0) selectPart(hits[0].object.userData.id);
});

for (const sl of [slYaw, slPitch, slBrow, slExplode]) {
  sl.addEventListener('input', () => {
    if (sl !== slExplode && autoplay) toggleAutoplay(false);
    updateKinematics();
  });
}

function toggleAutoplay(force) {
  autoplay = typeof force === 'boolean' ? force : !autoplay;
  btnAutoplay.setAttribute('aria-pressed', String(autoplay));
  btnAutoplay.textContent = autoplay ? 'Pause Motion' : 'Play Motion';
}

btnAutoplay.addEventListener('click', () => toggleAutoplay());
document.getElementById('btn-neutral').addEventListener('click', () => {
  toggleAutoplay(false);
  slYaw.value = 0; slPitch.value = 0; slBrow.value = 0;
  updateKinematics();
});
document.getElementById('btn-curious').addEventListener('click', () => {
  toggleAutoplay(false);
  slYaw.value = 22; slPitch.value = 12; slBrow.value = 22;
  updateKinematics();
});
document.getElementById('btn-determined').addEventListener('click', () => {
  toggleAutoplay(false);
  slYaw.value = -18; slPitch.value = -10; slBrow.value = -22;
  updateKinematics();
});

chkHardware.addEventListener('change', () => {
  const show = chkHardware.checked;
  for (const m of clickableAssembled) {
    if (m.userData.kind === 'hw') m.visible = show;
  }
});

function setMode(mode) {
  currentMode = mode;
  cadAssembledRoot.visible = mode === 'assembled';
  cadFitRoot.visible = mode === 'fitplate';
  motionPanel.hidden = mode !== 'assembled';
  document.getElementById('mode-assembled').classList.toggle('active', mode === 'assembled');
  document.getElementById('mode-assembled').setAttribute('aria-pressed', String(mode === 'assembled'));
  document.getElementById('mode-fitplate').classList.toggle('active', mode === 'fitplate');
  document.getElementById('mode-fitplate').setAttribute('aria-pressed', String(mode === 'fitplate'));
  if (mode !== 'assembled') toggleAutoplay(false);
  renderPartList();
  resetCamera(mode);
}

document.getElementById('mode-assembled').addEventListener('click', () => setMode('assembled'));
document.getElementById('mode-fitplate').addEventListener('click', () => setMode('fitplate'));
document.getElementById('btn-reset-cam').addEventListener('click', () => resetCamera(currentMode));
slExplode.addEventListener('input', () => resetCamera(currentMode));

function resize() {
  const w = host.clientWidth || 800;
  const h = host.clientHeight || 600;
  camera.aspect = w / h;
  camera.updateProjectionMatrix();
  renderer.setSize(w, h, false);
  resetCamera(currentMode);
}
window.addEventListener('resize', resize);
resize();

let lastTs = performance.now();
function tick(now) {
  requestAnimationFrame(tick);
  const dt = Math.min(0.05, (now - lastTs) / 1000);
  lastTs = now;
  if (autoplay && currentMode === 'assembled') {
    animT += dt;
    slYaw.value = (40 * Math.sin(animT * 0.9)).toFixed(1);
    slPitch.value = (20 * Math.sin(animT * 1.45)).toFixed(1);
    slBrow.value = (23 * Math.sin(animT * 1.9 + 0.5)).toFixed(1);
    updateKinematics();
  }
  controls.update();
  renderer.render(scene, camera);
}

loadAllMeshes().catch((err) => {
  statusEl.textContent = `Load error: ${err.message}`;
  console.error(err);
});
requestAnimationFrame(tick);
