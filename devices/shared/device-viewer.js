// SPDX-License-Identifier: MIT
// Reusable OpenToy Three.js device viewer runtime.
// Consumes a declarative mm-unit device manifest.json and a device renderer adapter.

import * as THREE from './vendor/three.module.min.js';
import { OrbitControls } from './vendor/OrbitControls.js';

function createRoundedRectShape(lengthX, widthY, radius) {
  const hx = lengthX / 2;
  const hy = widthY / 2;
  const r = Math.min(radius, hx * 0.9, hy * 0.9);
  const s = new THREE.Shape();
  s.moveTo(-hx + r, -hy);
  s.lineTo(hx - r, -hy);
  s.quadraticCurveTo(hx, -hy, hx, -hy + r);
  s.lineTo(hx, hy - r);
  s.quadraticCurveTo(hx, hy, hx - r, hy);
  s.lineTo(-hx + r, hy);
  s.quadraticCurveTo(-hx, hy, -hx, hy - r);
  s.lineTo(-hx, -hy + r);
  s.quadraticCurveTo(-hx, -hy, -hx + r, -hy);
  return s;
}

function buildRoundedSlabGeometry(lengthX, widthY, thicknessZ, cornerRadius, holes = []) {
  const shape = createRoundedRectShape(lengthX, widthY, cornerRadius);
  for (const h of holes) {
    const holePath = new THREE.Path();
    holePath.absarc(h.x, h.y, h.r, 0, Math.PI * 2, true);
    shape.holes.push(holePath);
  }
  const geom = new THREE.ExtrudeGeometry(shape, {
    depth: thicknessZ,
    bevelEnabled: false,
    curveSegments: 16,
  });
  geom.translate(0, 0, -thicknessZ / 2);
  geom.computeVertexNormals();
  return geom;
}

function createRearSilkscreenTexture(manifest) {
  const canvas = document.createElement('canvas');
  canvas.width = 728;
  canvas.height = 406;
  const ctx = canvas.getContext('2d');
  ctx.clearRect(0, 0, canvas.width, canvas.height);

  // Rear view looks from -Z toward +Z with +Y up: world +X maps to left of rear view,
  // or we map world (x, y) directly onto plane facing -Z (rotated Y by PI so u=0 is +X, u=1 is -X).
  const L = manifest.sourcedDimensionsMm.pcbLengthX;
  const W = manifest.sourcedDimensionsMm.pcbWidthY;
  const toPx = (wx, wy) => [
    ((L / 2 - wx) / L) * canvas.width,
    ((W / 2 - wy) / W) * canvas.height,
  ];

  ctx.fillStyle = '#dfe8f0';
  ctx.font = 'bold 18px ui-monospace, SFMono-Regular, Menlo, monospace';
  ctx.textAlign = 'center';
  ctx.textBaseline = 'middle';

  const rows = manifest.geometry?.headerRows;
  if (rows) {
    ctx.font = 'bold 13px ui-monospace, SFMono-Regular, Menlo, monospace';
    for (let i = 0; i < rows.count; i++) {
      const wx = rows.firstPinX + i * rows.pitchX;
      if (rows.topLabels?.[i]) {
        const [tx, ty] = toPx(wx, rows.rowY[0] - 2.35);
        ctx.fillText(rows.topLabels[i], tx, ty);
      }
      if (rows.bottomLabels?.[i]) {
        const [bx, by] = toPx(wx, rows.rowY[1] + 2.35);
        ctx.fillText(rows.bottomLabels[i], bx, by);
      }
    }
  }

  ctx.font = 'bold 17px ui-monospace, SFMono-Regular, Menlo, monospace';
  ctx.fillStyle = '#6ff7e8';
  const [bootX, bootY] = toPx(-11.35, 6.2);
  ctx.fillText('BOOT', bootX, bootY);

  ctx.fillStyle = '#cfd8e3';
  const [rstX, rstY] = toPx(-11.35, -6.2);
  ctx.fillText('RST', rstX, rstY);

  ctx.fillStyle = '#cfd8e3';
  ctx.font = 'bold 15px ui-sans-serif, system-ui, sans-serif';
  const [titleX, titleY] = toPx(9.0, 5.2);
  ctx.fillText(manifest.shortTitle || manifest.id, titleX, titleY);

  const tex = new THREE.CanvasTexture(canvas);
  tex.colorSpace = THREE.SRGBColorSpace;
  return tex;
}

export function applyScreenOrientationUV(planeGeometry, uvSpec, orientationKey) {
  const map = uvSpec?.orientations?.[orientationKey] || uvSpec?.orientations?.ROT1;
  if (!map) return;
  const pos = planeGeometry.attributes.position;
  const uv = planeGeometry.attributes.uv;
  for (let i = 0; i < pos.count; i++) {
    const x = pos.getX(i);
    const y = pos.getY(i);
    let pair;
    if (x <= 0 && y >= 0) pair = map.topLeft;
    else if (x > 0 && y >= 0) pair = map.topRight;
    else if (x <= 0 && y < 0) pair = map.bottomLeft;
    else pair = map.bottomRight;
    uv.setXY(i, pair[0], pair[1]);
  }
  uv.needsUpdate = true;
}

function buildParametricBoard(manifest, screenTexture) {
  const boardGroup = new THREE.Group();
  boardGroup.name = manifest.id || 'opentoy-board';
  const g = manifest.geometry || {};
  const interactiveButtons = new Map();

  // Collect drill holes for main PCB (M2 standoffs + 2x9 through-hole headers).
  const holes = [];
  const standoffHoleR = g.standoffSpec?.holeRadius ?? 1.0;
  for (const st of g.standoffs || []) {
    holes.push({ x: st.x, y: st.y, r: standoffHoleR });
  }
  if (g.headerRows) {
    for (const ry of g.headerRows.rowY) {
      for (let i = 0; i < g.headerRows.count; i++) {
        holes.push({
          x: g.headerRows.firstPinX + i * g.headerRows.pitchX,
          y: ry,
          r: g.headerRows.drillRadius ?? 0.48,
        });
      }
    }
  }

  // 1. Main PCB
  if (g.pcb) {
    const pcbGeom = buildRoundedSlabGeometry(
      g.pcb.lengthX,
      g.pcb.widthY,
      g.pcb.thicknessZ,
      g.pcb.cornerRadius,
      holes
    );
    const pcbMat = new THREE.MeshStandardMaterial({
      color: g.pcb.color || '#171c21',
      roughness: 0.68,
      metalness: 0.14,
    });
    const pcbMesh = new THREE.Mesh(pcbGeom, pcbMat);
    pcbMesh.position.z = g.pcb.zCenter ?? 0;
    pcbMesh.name = 'pcb';
    boardGroup.add(pcbMesh);

    // Rear silkscreen overlay decal
    const silkTex = createRearSilkscreenTexture(manifest);
    const silkPlane = new THREE.Mesh(
      new THREE.PlaneGeometry(g.pcb.lengthX, g.pcb.widthY),
      new THREE.MeshBasicMaterial({
        map: silkTex,
        transparent: true,
        depthWrite: false,
      })
    );
    silkPlane.rotation.y = Math.PI;
    silkPlane.position.z = (g.pcb.zCenter ?? 0) - g.pcb.thicknessZ / 2 - 0.015;
    silkPlane.name = 'rear-silkscreen';
    boardGroup.add(silkPlane);
  }

  // 2. Copper/gold annular header pads
  if (g.headerRows && g.pcb) {
    const ringGeom = new THREE.RingGeometry(
      g.headerRows.drillRadius ?? 0.48,
      g.headerRows.padOuterRadius ?? 0.82,
      20
    );
    const padMat = new THREE.MeshStandardMaterial({
      color: '#d9b154',
      roughness: 0.32,
      metalness: 0.82,
      side: THREE.DoubleSide,
    });
    const zTop = (g.pcb.zCenter ?? 0) + g.pcb.thicknessZ / 2 + 0.01;
    const zBot = (g.pcb.zCenter ?? 0) - g.pcb.thicknessZ / 2 - 0.01;
    for (const ry of g.headerRows.rowY) {
      for (let i = 0; i < g.headerRows.count; i++) {
        const px = g.headerRows.firstPinX + i * g.headerRows.pitchX;
        for (const pz of [zTop, zBot]) {
          const pad = new THREE.Mesh(ringGeom, padMat);
          pad.position.set(px, ry, pz);
          boardGroup.add(pad);
        }
      }
    }
  }

  // 3. M2 Brass Standoffs
  if (g.standoffs && g.standoffSpec) {
    const spec = g.standoffSpec;
    const h = spec.zTop - spec.zBottom;
    const zMid = (spec.zTop + spec.zBottom) / 2;
    const stShape = new THREE.Shape();
    stShape.absarc(0, 0, spec.outerRadius, 0, Math.PI * 2, false);
    const bore = new THREE.Path();
    bore.absarc(0, 0, spec.holeRadius, 0, Math.PI * 2, true);
    stShape.holes.push(bore);
    const stGeom = new THREE.ExtrudeGeometry(stShape, {
      depth: h,
      bevelEnabled: false,
      curveSegments: 24,
    });
    stGeom.translate(0, 0, -h / 2);
    const stMat = new THREE.MeshStandardMaterial({
      color: spec.color || '#d4a843',
      roughness: 0.28,
      metalness: 0.85,
    });
    for (const st of g.standoffs) {
      const m = new THREE.Mesh(stGeom, stMat);
      m.position.set(st.x, st.y, zMid);
      boardGroup.add(m);
    }
  }

  // 4. Clear acrylic mid-plate
  if (g.acrylicPlate) {
    const acGeom = buildRoundedSlabGeometry(
      g.acrylicPlate.lengthX,
      g.acrylicPlate.widthY,
      g.acrylicPlate.thicknessZ,
      g.acrylicPlate.cornerRadius
    );
    const acMat = new THREE.MeshPhysicalMaterial({
      color: g.acrylicPlate.color || '#a8c5d8',
      transparent: true,
      opacity: g.acrylicPlate.opacity ?? 0.34,
      roughness: 0.22,
      metalness: 0.0,
    });
    const acMesh = new THREE.Mesh(acGeom, acMat);
    acMesh.position.z = g.acrylicPlate.zCenter;
    acMesh.name = 'acrylic-plate';
    boardGroup.add(acMesh);
  }

  // 5. Display bezel / rounded cover glass
  if (g.displayBezel) {
    const bzGeom = buildRoundedSlabGeometry(
      g.displayBezel.lengthX,
      g.displayBezel.widthY,
      g.displayBezel.thicknessZ,
      g.displayBezel.cornerRadius
    );
    const bzMat = new THREE.MeshStandardMaterial({
      color: g.displayBezel.color || '#0b0e12',
      roughness: 0.16,
      metalness: 0.08,
    });
    const bzMesh = new THREE.Mesh(bzGeom, bzMat);
    bzMesh.position.z = g.displayBezel.zCenter;
    bzMesh.name = 'display-bezel';
    boardGroup.add(bzMesh);
  }

  // 6. Folded orange Kapton FPC ribbon
  if (g.fpcRibbon) {
    const fpcMesh = new THREE.Mesh(
      new THREE.BoxGeometry(...g.fpcRibbon.size),
      new THREE.MeshStandardMaterial({
        color: g.fpcRibbon.color || '#c97428',
        roughness: 0.45,
        metalness: 0.2,
      })
    );
    fpcMesh.position.set(...g.fpcRibbon.center);
    fpcMesh.name = 'fpc-ribbon';
    boardGroup.add(fpcMesh);
  }

  // 7. USB Type-C receptacle shell + inner tongue
  if (g.usbTypeC) {
    const [ux, uy, uz] = g.usbTypeC.size;
    // Rounded stadium profile in Y-Z extruded along X
    const shellShape = createRoundedRectShape(uy, uz, Math.min(uz * 0.46, 1.4));
    const shellGeom = new THREE.ExtrudeGeometry(shellShape, {
      depth: ux,
      bevelEnabled: false,
      curveSegments: 16,
    });
    shellGeom.rotateY(Math.PI / 2);
    shellGeom.rotateX(Math.PI / 2);
    shellGeom.center();
    const shellMesh = new THREE.Mesh(
      shellGeom,
      new THREE.MeshStandardMaterial({
        color: g.usbTypeC.color || '#bfc7cf',
        roughness: 0.25,
        metalness: 0.85,
      })
    );
    shellMesh.position.set(...g.usbTypeC.center);
    shellMesh.name = 'usb-type-c';
    boardGroup.add(shellMesh);

    const cavityMesh = new THREE.Mesh(
      new THREE.BoxGeometry(1.2, uy - 1.4, uz - 1.0),
      new THREE.MeshBasicMaterial({ color: '#11161c' })
    );
    cavityMesh.position.set(
      g.usbTypeC.center[0] - ux / 2 + 0.55,
      g.usbTypeC.center[1],
      g.usbTypeC.center[2]
    );
    boardGroup.add(cavityMesh);
  }

  // 8. Side-actuated SMD tactile switches (BOOT & RESET)
  for (const btn of g.buttons || []) {
    const btnGroup = new THREE.Group();
    btnGroup.name = `button-${btn.id}`;
    const housing = new THREE.Mesh(
      new THREE.BoxGeometry(...btn.housingSize),
      new THREE.MeshStandardMaterial({
        color: btn.housingColor || '#ebeef2',
        roughness: 0.5,
        metalness: 0.1,
      })
    );
    housing.position.set(...btn.housingCenter);
    housing.userData.buttonId = btn.id;
    btnGroup.add(housing);

    const actuator = new THREE.Mesh(
      new THREE.BoxGeometry(...btn.actuatorSize),
      new THREE.MeshStandardMaterial({
        color: btn.actuatorColor || '#1f8f7a',
        roughness: 0.4,
        metalness: 0.12,
      })
    );
    actuator.position.set(...btn.actuatorCenter);
    actuator.userData.buttonId = btn.id;
    btnGroup.add(actuator);

    interactiveButtons.set(btn.id, {
      actuator,
      housing,
      restPos: new THREE.Vector3(...btn.actuatorCenter),
      pressOffset: new THREE.Vector3(...(btn.pressAxis || [0, 0, 0])),
    });
    boardGroup.add(btnGroup);
  }

  // 9. Rear/internal IC & component packages
  for (const comp of g.components || []) {
    const cm = new THREE.Mesh(
      new THREE.BoxGeometry(...comp.size),
      new THREE.MeshStandardMaterial({
        color: comp.color || '#252b33',
        roughness: 0.58,
        metalness: comp.name.includes('Slot') ? 0.72 : 0.18,
      })
    );
    cm.position.set(...comp.center);
    cm.name = comp.name;
    boardGroup.add(cm);
  }

  // 10. Active ST7789 320x172 landscape display plane
  const sp = manifest.screen.planeTransformMm;
  const screenGeom = new THREE.PlaneGeometry(sp.size[0], sp.size[1], 1, 1);
  applyScreenOrientationUV(screenGeom, manifest.screen.uv, 'ROT1');
  const screenMat = new THREE.MeshBasicMaterial({
    map: screenTexture,
    toneMapped: false,
  });
  const screenMesh = new THREE.Mesh(screenGeom, screenMat);
  screenMesh.position.set(...sp.center);
  if (sp.rotationEulerRad) {
    screenMesh.rotation.set(...sp.rotationEulerRad);
  }
  screenMesh.name = 'active-screen';
  screenMesh.userData.isScreen = true;
  boardGroup.add(screenMesh);

  return { boardGroup, screenMesh, interactiveButtons };
}

export async function mountDeviceViewer({ manifestUrl, createAdapter, wasmUrl } = {}) {
  const response = await fetch(manifestUrl);
  if (!response.ok) {
    throw new Error(`Failed to load device manifest: ${response.status}`);
  }
  const manifest = await response.json();
  const adapter = await createAdapter({ wasmUrl, manifest });

  const reducedMotionQuery = window.matchMedia('(prefers-reduced-motion: reduce)');
  let reducedMotion = reducedMotionQuery.matches;
  let paused = reducedMotion;
  let tiltBoard3d = !reducedMotion;

  let currentOrientation = 'ROT1';
  let imuOnline = true;
  let tiltX = 0.0;
  let tiltY = 0.0;
  let holdBootAcrossReset = false;
  let activeBootPointer = false;
  let activeBootKeyboard = false;

  // Tour state (strictly opt-in)
  let tourActive = false;
  let tourStepIdx = 0;
  let tourElapsedMs = 0;

  // DOM references
  const stageCanvas = document.getElementById('stage-canvas');
  const mirrorCanvas = document.getElementById('mirror-canvas');
  const mirrorCtx = mirrorCanvas.getContext('2d');
  const mirrorImageData = mirrorCtx.createImageData(adapter.width, adapter.height);

  const livePolite = document.getElementById('live-announcer');
  let announceTimer = null;
  function announce(msg) {
    if (!livePolite) return;
    if (announceTimer) clearTimeout(announceTimer);
    announceTimer = setTimeout(() => {
      livePolite.textContent = msg;
    }, 90);
  }

  // Texture setup from generated RGBA buffer
  const initialRgba = new Uint8Array(adapter.getRgbaView());
  const screenTexture = new THREE.DataTexture(
    initialRgba,
    adapter.width,
    adapter.height,
    THREE.RGBAFormat,
    THREE.UnsignedByteType
  );
  screenTexture.flipY = Boolean(manifest.screen?.uv?.textureFlipY);
  screenTexture.colorSpace = THREE.SRGBColorSpace;
  screenTexture.magFilter = THREE.NearestFilter;
  screenTexture.minFilter = THREE.LinearFilter;
  screenTexture.generateMipmaps = false;
  screenTexture.needsUpdate = true;

  // Three.js Scene + WebGLRenderer (with graceful fallback if WebGL disabled)
  let renderer = null;
  let scene3d = null;
  let camera = null;
  let controls = null;
  let boardGroup = null;
  let screenMesh = null;
  let interactiveButtons = new Map();
  let currentPreset = 'angled';

  try {
    renderer = new THREE.WebGLRenderer({
      canvas: stageCanvas,
      antialias: true,
      alpha: true,
      powerPreference: 'high-performance',
    });
    renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
    renderer.outputColorSpace = THREE.SRGBColorSpace;

    scene3d = new THREE.Scene();
    camera = new THREE.PerspectiveCamera(34, 1, 0.5, 500);
    controls = new OrbitControls(camera, stageCanvas);
    controls.enableDamping = true;
    controls.dampingFactor = 0.08;
    controls.minDistance = 20;
    controls.maxDistance = 130;

    scene3d.add(new THREE.HemisphereLight(0xf3f8ff, 0x223042, 1.85));
    const keyLight = new THREE.DirectionalLight(0xffffff, 2.2);
    keyLight.position.set(-28, 34, 56);
    scene3d.add(keyLight);
    const rimLight = new THREE.DirectionalLight(0x9ad8ff, 1.15);
    rimLight.position.set(32, -26, -42);
    scene3d.add(rimLight);

    const built = buildParametricBoard(manifest, screenTexture);
    boardGroup = built.boardGroup;
    screenMesh = built.screenMesh;
    interactiveButtons = built.interactiveButtons;
    scene3d.add(boardGroup);
  } catch (err) {
    const overlay = document.getElementById('stage-hint');
    if (overlay) {
      overlay.textContent =
        'WebGL 3D context unavailable in this browser; live 320x172 C++ WASM framebuffer mirror and controls remain active.';
    }
  }

  function fitBoardToStage() {
    if (!camera || !controls || !boardGroup) return;
    const box = new THREE.Box3().setFromObject(boardGroup);
    camera.lookAt(controls.target);
    camera.updateMatrixWorld();
    const inverse = camera.quaternion.clone().invert();
    const tanY = Math.tan(THREE.MathUtils.degToRad(camera.fov / 2)) * 0.84;
    const tanX = tanY * camera.aspect;
    let distance = controls.minDistance;
    for (const x of [box.min.x, box.max.x]) for (const y of [box.min.y, box.max.y])
      for (const z of [box.min.z, box.max.z]) {
        const p = new THREE.Vector3(x,y,z).sub(controls.target).applyQuaternion(inverse);
        distance = Math.max(distance, Math.abs(p.x)/tanX+p.z, Math.abs(p.y)/tanY+p.z);
      }
    const direction = camera.position.clone().sub(controls.target).normalize();
    controls.maxDistance = Math.max(130, distance * 2.5);
    camera.position.copy(controls.target).addScaledVector(direction, distance);
    controls.update();
  }

  function applyCameraPreset(presetKey) {
    const preset = manifest.cameraPresets?.[presetKey] || manifest.cameraPresets?.angled;
    if (!preset || !camera || !controls) return;
    currentPreset = presetKey;
    if ((presetKey === 'front' || presetKey === 'rear') && boardGroup) {
      boardGroup.rotation.set(0, 0, 0);
    }
    const target = new THREE.Vector3(...preset.target);
    const offset = new THREE.Vector3(...preset.position).sub(target);
    camera.position.copy(target).add(offset);
    camera.up.set(...(preset.up || [0, 1, 0]));
    controls.target.copy(target);
    controls.update();
    fitBoardToStage();

    for (const btn of document.querySelectorAll('[data-cam-preset]')) {
      btn.setAttribute('aria-pressed', String(btn.dataset.camPreset === presetKey));
    }
  }

  function resizeStage() {
    if (!renderer || !camera) return;
    const wrap = stageCanvas.parentElement;
    if (!wrap) return;
    const rect = wrap.getBoundingClientRect();
    const w = Math.max(1, Math.floor(rect.width));
    const h = Math.max(1, Math.floor(rect.height));
    renderer.setSize(w, h, false);
    camera.aspect = w / h;
    camera.updateProjectionMatrix();
    fitBoardToStage();
  }

  if (renderer) {
    new ResizeObserver(resizeStage).observe(stageCanvas.parentElement);
    resizeStage();
    applyCameraPreset('angled');
  }

  // UI elements
  const btnPause = document.getElementById('btn-pause');
  const btnTour = document.getElementById('btn-tour');
  const tourBanner = document.getElementById('tour-banner');
  const btnBoot = document.getElementById('btn-boot');
  const btnBootTap = document.getElementById('btn-boot-tap');
  const btnBootHold = document.getElementById('btn-boot-hold');
  const holdMeterFill = document.getElementById('hold-meter-fill');
  const btnReset = document.getElementById('btn-reset');
  const chkHoldBootReset = document.getElementById('chk-hold-boot-reset');
  const appShortcutsWrap = document.getElementById('app-shortcuts');
  const personaShortcutsWrap = document.getElementById('persona-shortcuts');
  const sliderTiltX = document.getElementById('slider-tilt-x');
  const sliderTiltY = document.getElementById('slider-tilt-y');
  const valTiltX = document.getElementById('val-tilt-x');
  const valTiltY = document.getElementById('val-tilt-y');
  const chkImuOnline = document.getElementById('chk-imu-online');
  const chkTilt3d = document.getElementById('chk-tilt-3d');
  const chkReducedMotion = document.getElementById('chk-reduced-motion');
  const stageHint = document.getElementById('stage-hint');

  // Populate direct app shortcuts from canonical firmware catalog
  const appButtons = new Map();
  for (const app of adapter.catalog.apps) {
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'app-btn';
    b.dataset.appId = String(app.id);
    b.setAttribute('aria-pressed', 'false');
    b.innerHTML = `<span class="app-btn-short">${app.shortName}</span><span class="app-btn-desc">${app.menuLabel}</span>`;
    b.addEventListener('click', () => {
      stopTourIfRunning();
      const st = adapter.shortcutApp(app.id);
      syncVisuals(st);
      announce(`Shortcut: ${app.menuLabel}`);
    });
    appShortcutsWrap.appendChild(b);
    appButtons.set(app.id, b);
  }

  // Populate personality shortcuts from canonical firmware catalog
  const personaButtons = new Map();
  for (const pers of adapter.catalog.personalities) {
    const b = document.createElement('button');
    b.type = 'button';
    b.dataset.personaId = String(pers.id);
    b.setAttribute('aria-pressed', 'false');
    b.textContent = pers.name;
    b.addEventListener('click', () => {
      stopTourIfRunning();
      const st = adapter.shortcutPersona(pers.id);
      syncVisuals(st);
      announce(`Eyes 1 personality: ${pers.name}`);
    });
    personaShortcutsWrap.appendChild(b);
    personaButtons.set(pers.id, b);
  }

  // Populate provenance & approximations from manifest.json
  const approxList = document.getElementById('approx-list');
  if (approxList && Array.isArray(manifest.knownApproximations)) {
    for (const item of manifest.knownApproximations) {
      const li = document.createElement('li');
      li.textContent = item;
      approxList.appendChild(li);
    }
  }

  function updatePauseUi() {
    // Per WCAG / modern-web-guidance: do NOT combine changing Pause/Resume label with aria-pressed.
    btnPause.textContent = paused ? 'Resume Simulation' : 'Pause Simulation';
  }

  function stopTourIfRunning() {
    if (!tourActive) return;
    tourActive = false;
    btnTour.textContent = 'Start Autoplay Tour';
    tourBanner.hidden = true;
  }

  function syncBootPin() {
    const pressed = activeBootPointer || activeBootKeyboard || holdBootAcrossReset;
    adapter.setBootPressed(pressed);
    btnBoot.classList.toggle('is-held', pressed);
    const boot3d = interactiveButtons.get('boot');
    if (boot3d) {
      boot3d.actuator.position.copy(boot3d.restPos);
      if (pressed) boot3d.actuator.position.add(boot3d.pressOffset);
    }
  }

  let cancel3dPress = () => {};
  function cancelMomentaryInputs() {
    activeBootPointer = false;
    activeBootKeyboard = false;
    cancel3dPress();
    syncBootPin();
  }

  // Tour sensor changes use the same state as the sliders and the 3D pose.
  const tourApi = Object.create(adapter);
  tourApi.setImu = (online, x, y) => {
    imuOnline = Boolean(online);
    tiltX = x;
    tiltY = y;
    chkImuOnline.checked = imuOnline;
    sliderTiltX.value = String(x);
    sliderTiltY.value = String(y);
    pushImu();
  };

  function syncVisuals(state) {
    // Copy fresh RGBA bytes into Three.js DataTexture and crisp 2D mirror canvas
    const view = adapter.getRgbaView();
    screenTexture.image.data.set(view);
    screenTexture.needsUpdate = true;

    mirrorImageData.data.set(view);
    mirrorCtx.putImageData(mirrorImageData, 0, 0);

    if (state.orientation !== currentOrientation) {
      currentOrientation = state.orientation;
      if (screenMesh) {
        applyScreenOrientationUV(screenMesh.geometry, manifest.screen.uv, currentOrientation);
      }
    }

    // App & persona pressed states
    for (const [id, b] of appButtons.entries()) {
      b.setAttribute('aria-pressed', String(state.playing && state.activeApp === id));
    }
    for (const [id, b] of personaButtons.entries()) {
      b.setAttribute(
        'aria-pressed',
        String(state.activeApp === 0 && state.persona === id)
      );
    }

    // Hold progress bar (0..800 ms)
    const pct = state.buttonHeld
      ? Math.min(100, (state.holdElapsedMs / manifest.controls.holdThresholdMs) * 100)
      : 0;
    holdMeterFill.style.inlineSize = `${pct.toFixed(1)}%`;
    holdMeterFill.classList.toggle('is-fired', Boolean(state.holdFired));

    // Toggle states
    const btnPerf = document.getElementById('btn-shortcut-perf');
    if (btnPerf) btnPerf.setAttribute('aria-pressed', String(state.performanceMode));
    const btnRot = document.getElementById('btn-shortcut-rot');
    if (btnRot) {
      btnRot.textContent = `Orientation: ${state.orientation}`;
      btnRot.setAttribute('aria-pressed', String(state.orientation === 'ROT3'));
    }
    const btnImuAxis = document.getElementById('btn-shortcut-imuaxis');
    if (btnImuAxis) {
      btnImuAxis.textContent = `IMU Axis: ${state.imuAxisDeg}°`;
    }

    // Status readouts
    const setTxt = (id, txt) => {
      const el = document.getElementById(id);
      if (el) el.textContent = txt;
    };
    setTxt('st-app', state.playing ? state.appShort : `MENU:${state.menuPage}`);
    setTxt(
      'st-overlay',
      state.headerVisible ? `${state.appShort} V${state.version} · ${state.batteryText}` : 'HIDDEN (PERF)'
    );
    setTxt(
      'st-boot',
      state.buttonBootIgnored
        ? 'BOOT-HELD GATE'
        : `S:${state.buttonShort} L:${state.buttonLong}`
    );
    setTxt(
      'st-imu',
      state.imuOnline
        ? `${state.mappedAx.toFixed(2)}, ${state.mappedAy.toFixed(2)} g`
        : 'OFFLINE (0g)'
    );
    setTxt('st-orient', `${state.orientation} · ${state.imuAxisDeg}°`);
    setTxt('st-frames', String(state.frames));
  }

  // Camera preset buttons
  for (const btn of document.querySelectorAll('[data-cam-preset]')) {
    btn.addEventListener('click', () => {
      applyCameraPreset(btn.dataset.camPreset);
    });
  }

  // Pause / Resume
  btnPause.addEventListener('click', () => {
    paused = !paused;
    if (paused) stopTourIfRunning();
    updatePauseUi();
    announce(paused ? 'Simulation paused' : 'Simulation resumed');
  });

  // Opt-in Autoplay Tour
  btnTour.addEventListener('click', () => {
    if (tourActive) {
      stopTourIfRunning();
      announce('Autoplay tour stopped');
      return;
    }
    tourActive = true;
    paused = false;
    updatePauseUi();
    tourStepIdx = 0;
    tourElapsedMs = 0;
    btnTour.textContent = 'Stop Tour';
    const step = adapter.tourSteps[0];
    step.enter(tourApi);
    tourBanner.hidden = false;
    tourBanner.textContent = `Tour (1/${adapter.tourSteps.length}): ${step.title} — ${step.caption}`;
    syncVisuals(adapter.getState());
    announce(`Tour started: ${step.title}`);
  });

  // Momentary BOOT (GPIO 0) button
  btnBoot.addEventListener('pointerdown', (e) => {
    e.preventDefault();
    stopTourIfRunning();
    btnBoot.setPointerCapture?.(e.pointerId);
    activeBootPointer = true;
    syncBootPin();
  });
  const endBootPointer = () => {
    if (!activeBootPointer) return;
    activeBootPointer = false;
    syncBootPin();
  };
  btnBoot.addEventListener('pointerup', endBootPointer);
  btnBoot.addEventListener('pointercancel', endBootPointer);
  btnBoot.addEventListener('lostpointercapture', endBootPointer);

  // Accessible one-click Tap (<0.8s) and Hold (>=0.8s) routed strictly through ButtonDebouncer
  btnBootTap.addEventListener('click', () => {
    stopTourIfRunning();
    adapter.injectTap();
    if (paused) {
      const res = adapter.step(140);
      syncVisuals(res.state);
    }
  });

  btnBootHold.addEventListener('click', () => {
    stopTourIfRunning();
    adapter.injectHold();
    if (paused) {
      const res = adapter.step(920);
      syncVisuals(res.state);
    }
  });

  // Hardware RESET (CHIP_PU) + Boot-Held Gate checkbox
  chkHoldBootReset.addEventListener('change', () => {
    holdBootAcrossReset = chkHoldBootReset.checked;
    syncBootPin();
    if (paused) {
      const res = adapter.step(45);
      syncVisuals(res.state);
    }
  });

  btnReset.addEventListener('click', () => {
    stopTourIfRunning();
    const rst3d = interactiveButtons.get('reset');
    if (rst3d) {
      rst3d.actuator.position.copy(rst3d.restPos).add(rst3d.pressOffset);
      setTimeout(() => rst3d.actuator.position.copy(rst3d.restPos), 160);
    }
    const bootHeld = holdBootAcrossReset || activeBootKeyboard || activeBootPointer;
    const st = adapter.resetHardware(bootHeld);
    syncBootPin();
    syncVisuals(st);
    announce(
      bootHeld
        ? 'Hardware reset with BOOT held: boot-held gate active until BOOT is released'
        : 'Hardware reset: restarted at Eyes 1 Curious with status overlay visible'
    );
  });

  // Menu & display shortcut buttons
  for (const el of document.querySelectorAll('[data-shortcut-action]')) {
    el.addEventListener('click', () => {
      stopTourIfRunning();
      const act = el.dataset.shortcutAction;
      const st = adapter.shortcutAction(act);
      syncVisuals(st);
    });
  }

  // Simulated QMI8658 IMU sliders + buttons
  function pushImu() {
    valTiltX.textContent = `${tiltX >= 0 ? '+' : ''}${tiltX.toFixed(2)} g`;
    valTiltY.textContent = `${tiltY >= 0 ? '+' : ''}${tiltY.toFixed(2)} g`;
    const st = adapter.setImu(imuOnline, tiltX, tiltY);
    if (paused) {
      const res = adapter.step(32);
      syncVisuals(res.state);
    } else {
      syncVisuals(st);
    }
  }

  sliderTiltX.addEventListener('input', () => {
    stopTourIfRunning();
    tiltX = Number(sliderTiltX.value);
    pushImu();
  });
  sliderTiltY.addEventListener('input', () => {
    stopTourIfRunning();
    tiltY = Number(sliderTiltY.value);
    pushImu();
  });
  document.getElementById('btn-imu-level').addEventListener('click', () => {
    stopTourIfRunning();
    tiltX = 0;
    tiltY = 0;
    sliderTiltX.value = '0';
    sliderTiltY.value = '0';
    pushImu();
  });
  document.getElementById('btn-imu-shake').addEventListener('click', () => {
    stopTourIfRunning();
    adapter.triggerShake();
    if (paused) {
      const res = adapter.step(220);
      syncVisuals(res.state);
    }
    announce('Triggered simulated IMU shake burst');
  });
  chkImuOnline.addEventListener('change', () => {
    stopTourIfRunning();
    imuOnline = chkImuOnline.checked;
    pushImu();
  });

  chkTilt3d.checked = tiltBoard3d;
  chkTilt3d.addEventListener('change', () => {
    tiltBoard3d = chkTilt3d.checked;
    if (!tiltBoard3d && boardGroup) {
      boardGroup.rotation.set(0, 0, 0);
    }
  });

  chkReducedMotion.checked = reducedMotion;
  chkReducedMotion.addEventListener('change', () => {
    reducedMotion = chkReducedMotion.checked;
    if (reducedMotion) {
      paused = true;
      tiltBoard3d = false;
      chkTilt3d.checked = false;
      stopTourIfRunning();
      if (boardGroup) boardGroup.rotation.set(0, 0, 0);
      updatePauseUi();
    }
  });

  reducedMotionQuery.addEventListener('change', (e) => {
    reducedMotion = e.matches;
    chkReducedMotion.checked = reducedMotion;
    if (reducedMotion) {
      paused = true;
      tiltBoard3d = false;
      chkTilt3d.checked = false;
      stopTourIfRunning();
      if (boardGroup) boardGroup.rotation.set(0, 0, 0);
      updatePauseUi();
    }
  });

  // 3D canvas raycast for interactive 3D BOOT / RESET buttons and non-touch screen notice
  if (renderer && camera && boardGroup) {
    const raycaster = new THREE.Raycaster();
    const pointerNdc = new THREE.Vector2();
    let downPt = null;
    let active3dButton = null;

    cancel3dPress = () => {
      active3dButton = null;
      downPt = null;
      controls.enabled = true;
      for (const button of interactiveButtons.values()) button.actuator.position.copy(button.restPos);
    };
    stageCanvas.addEventListener('pointercancel', cancelMomentaryInputs);
    stageCanvas.addEventListener('lostpointercapture', cancelMomentaryInputs);

    stageCanvas.addEventListener('pointerdown', (e) => {
      const rect = stageCanvas.getBoundingClientRect();
      pointerNdc.x = ((e.clientX - rect.left) / rect.width) * 2 - 1;
      pointerNdc.y = -(((e.clientY - rect.top) / rect.height) * 2 - 1);
      downPt = { x: e.clientX, y: e.clientY };

      raycaster.setFromCamera(pointerNdc, camera);
      const hits = raycaster.intersectObjects(boardGroup.children, true);
      const first = hits[0]?.object;
      if (first?.userData?.buttonId === 'boot') {
        controls.enabled = false;
        active3dButton = 'boot';
        activeBootPointer = true;
        stopTourIfRunning();
        syncBootPin();
      } else if (first?.userData?.buttonId === 'reset') {
        controls.enabled = false;
        active3dButton = 'reset';
        const rst3d = interactiveButtons.get('reset');
        if (rst3d) rst3d.actuator.position.copy(rst3d.restPos).add(rst3d.pressOffset);
      }
    });

    window.addEventListener('pointerup', (e) => {
      if (active3dButton === 'boot') {
        active3dButton = null;
        activeBootPointer = false;
        controls.enabled = true;
        syncBootPin();
        return;
      }
      if (active3dButton === 'reset') {
        active3dButton = null;
        controls.enabled = true;
        const rst3d = interactiveButtons.get('reset');
        if (rst3d) rst3d.actuator.position.copy(rst3d.restPos);
        stopTourIfRunning();
        const st = adapter.resetHardware(holdBootAcrossReset || activeBootKeyboard);
        syncVisuals(st);
        return;
      }
      if (downPt && stageHint) {
        const dist = Math.hypot(e.clientX - downPt.x, e.clientY - downPt.y);
        downPt = null;
        if (dist < 4 && e.target === stageCanvas) {
          const rect = stageCanvas.getBoundingClientRect();
          pointerNdc.x = ((e.clientX - rect.left) / rect.width) * 2 - 1;
          pointerNdc.y = -(((e.clientY - rect.top) / rect.height) * 2 - 1);
          raycaster.setFromCamera(pointerNdc, camera);
          const hits = raycaster.intersectObjects(boardGroup.children, true);
          if (hits[0]?.object?.userData?.isScreen) {
            stageHint.textContent =
              'Non-touch ST7789 display — use BOOT (GPIO 0) or the labeled shortcuts.';
          }
        }
      }
    });
  }

  // Keyboard shortcuts (non-interfering with form inputs/buttons)
  stageCanvas.addEventListener('keydown', (e) => {
    if (!camera || !controls) return;
    const step = 3.2;
    if (e.key === 'ArrowLeft') {
      e.preventDefault();
      camera.position.x -= step;
      controls.update();
    } else if (e.key === 'ArrowRight') {
      e.preventDefault();
      camera.position.x += step;
      controls.update();
    } else if (e.key === 'ArrowUp') {
      e.preventDefault();
      camera.position.y += step;
      controls.update();
    } else if (e.key === 'ArrowDown') {
      e.preventDefault();
      camera.position.y -= step;
      controls.update();
    }
  });

  window.addEventListener('keydown', (e) => {
    if (e.metaKey || e.ctrlKey || e.altKey) return;
    const tag = document.activeElement?.tagName;
    if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') return;

    if (e.code === 'KeyB') {
      if (!activeBootKeyboard) {
        stopTourIfRunning();
        activeBootKeyboard = true;
        syncBootPin();
      }
    } else if (e.code === 'KeyT' && !e.repeat) {
      btnBootTap.click();
    } else if (e.code === 'KeyH' && !e.repeat) {
      btnBootHold.click();
    } else if (e.code === 'KeyF' && !e.repeat) {
      applyCameraPreset('front');
    } else if (e.code === 'KeyP' && !e.repeat) {
      btnPause.click();
    } else if (/^Digit[1-6]$/.test(e.code) && !e.repeat) {
      const idx = Number(e.code.slice(5)) - 1;
      stopTourIfRunning();
      syncVisuals(adapter.shortcutApp(idx));
    }
  });

  window.addEventListener('keyup', (e) => {
    if (e.code === 'KeyB' && activeBootKeyboard) {
      activeBootKeyboard = false;
      syncBootPin();
      if (paused) {
        syncVisuals(adapter.step(45).state);
      }
    }
  });

  window.addEventListener('blur', cancelMomentaryInputs);
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) cancelMomentaryInputs();
  });

  // Main animation loop
  updatePauseUi();
  syncVisuals(adapter.getState());

  let lastRafMs = performance.now();
  function frameLoop(nowRafMs) {
    const rawDt = Math.max(0, Math.min(50, nowRafMs - lastRafMs));
    lastRafMs = nowRafMs;

    if (!paused) {
      if (tourActive && adapter.tourSteps?.length) {
        tourElapsedMs += rawDt;
        const curStep = adapter.tourSteps[tourStepIdx];
        if (tourElapsedMs >= curStep.durationMs) {
          tourElapsedMs = 0;
          tourStepIdx = (tourStepIdx + 1) % adapter.tourSteps.length;
          const next = adapter.tourSteps[tourStepIdx];
          next.enter(tourApi);
          tourBanner.textContent = `Tour (${tourStepIdx + 1}/${adapter.tourSteps.length}): ${next.title} — ${next.caption}`;
        }
      }
      const res = adapter.step(rawDt || 16);
      syncVisuals(res.state);
    }

    if (boardGroup && tiltBoard3d && !reducedMotion && currentPreset !== 'front') {
      const targetRotY = THREE.MathUtils.clamp(tiltX * 0.36, -0.4, 0.4);
      const targetRotX = THREE.MathUtils.clamp(tiltY * 0.36, -0.4, 0.4);
      boardGroup.rotation.y += (targetRotY - boardGroup.rotation.y) * 0.14;
      boardGroup.rotation.x += (targetRotX - boardGroup.rotation.x) * 0.14;
    } else if (boardGroup && currentPreset === 'front') {
      boardGroup.rotation.set(0, 0, 0);
    }

    if (renderer && scene3d && camera && controls) {
      controls.update();
      renderer.render(scene3d, camera);
    }
    requestAnimationFrame(frameLoop);
  }
  requestAnimationFrame(frameLoop);

  // Public testing & inspection handle
  const viewerApi = {
    manifest,
    adapter,
    get paused() {
      return paused;
    },
    get tourActive() {
      return tourActive;
    },
    get currentPreset() {
      return currentPreset;
    },
    setPaused(nextPaused) {
      paused = Boolean(nextPaused);
      updatePauseUi();
    },
    stepManual(ms) {
      const res = adapter.step(ms);
      syncVisuals(res.state);
      if (renderer && scene3d && camera) renderer.render(scene3d, camera);
      return res;
    },
    applyCameraPreset,
    getScreenDiagnostics() {
      const st = adapter.getState();
      let uvCorners = null;
      let screenBoxMm = null;
      if (screenMesh) {
        const uvAttr = screenMesh.geometry.attributes.uv;
        const posAttr = screenMesh.geometry.attributes.position;
        uvCorners = [];
        for (let i = 0; i < posAttr.count; i++) {
          uvCorners.push({
            posMm: [posAttr.getX(i), posAttr.getY(i), posAttr.getZ(i)],
            uv: [uvAttr.getX(i), uvAttr.getY(i)],
          });
        }
        const box = new THREE.Box3().setFromObject(screenMesh);
        screenBoxMm = {
          min: box.min.toArray().map((v) => Number(v.toFixed(3))),
          max: box.max.toArray().map((v) => Number(v.toFixed(3))),
        };
      }
      return {
        projectedBoardBounds: boardGroup && camera ? (() => {
          const box = new THREE.Box3().setFromObject(boardGroup);
          camera.updateMatrixWorld();
          const points = [];
          for (const x of [box.min.x, box.max.x]) for (const y of [box.min.y, box.max.y])
            for (const z of [box.min.z, box.max.z]) points.push(new THREE.Vector3(x,y,z).project(camera));
          return { minX: Math.min(...points.map(p=>p.x)), maxX: Math.max(...points.map(p=>p.x)),
            minY: Math.min(...points.map(p=>p.y)), maxY: Math.max(...points.map(p=>p.y)) };
        })() : null,
        buttonPositions: camera ? Object.fromEntries([...interactiveButtons].map(([id, button]) => {
          const pos = button.actuator.getWorldPosition(new THREE.Vector3()).project(camera);
          const rect = stageCanvas.getBoundingClientRect();
          return [id, {x: rect.left+(pos.x+1)*rect.width/2, y: rect.top+(1-pos.y)*rect.height/2}];
        })) : {},
        orbitEnabled: controls?.enabled,
        webglActive: Boolean(renderer),
        preset: currentPreset,
        orientation: currentOrientation,
        uvCorners,
        screenBoxMm,
        state: st,
      };
    },
  };

  window.__OPENTOY_VIEWER__ = viewerApi;
  return viewerApi;
}
