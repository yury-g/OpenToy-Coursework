// scene-controller.js — Three.js 0.185.1 3D viewport controller for ModMount v0.2 fit dashboard.

import * as THREE from './vendor/three.module.min.js';
import { OrbitControls } from './vendor/OrbitControls.js';
import { fetchStlGeometry } from './stl-loader.js';

const PART_FILE_MAP = {
  coupon_substrate_3x3: 'print/coupon_substrate_3x3.stl',
  coupon_foot_T1: 'print/coupon_foot_T1_tight.stl',
  coupon_foot_T2: 'print/coupon_foot_T2_nominal.stl',
  coupon_foot_T3: 'print/coupon_foot_T3_loose.stl',
  modmount_clip: 'print/modmount_clip.stl',
  duplo_comparator_base_2x2: 'print/duplo_comparator_base_2x2.stl',
  duplo_comparator_plate_2x2: 'print/duplo_comparator_plate_2x2.stl',
  section_retromini_staggered: 'print/section_retromini_staggered.stl',
  section_dithercam_rear_sole: 'print/section_dithercam_rear_sole.stl',
  carrier_imu_4503: 'print/carrier_imu_4503.stl',
  carrier_haptic_rob17590: 'print/carrier_haptic_rob17590.stl',
  carrier_pressure_blank_open: 'print/carrier_pressure_blank_open.stl',
};

const SIM_CLIP_MAP = {
  rest: 'print/modmount_clip.stl',
  half: 'cad/sim/sim_modmount_clip_half_pinch_0p70mm.stl',
  pinched: 'cad/sim/sim_modmount_clip_full_pinch_1p40mm.stl',
};

export function createSceneController({ container, assetBase, onMeshLoadError }) {
  const geomCache = new Map();
  let renderer = null;
  try {
    renderer = new THREE.WebGLRenderer({ antialias: true, alpha: false });
  } catch (err) {
    if (onMeshLoadError) {
      onMeshLoadError(`WebGL unavailable in this browser environment (${err.message || err}). Bench guide and records remain usable.`);
    }
    return {
      syncSnapshot: () => {},
      resetCamera: () => {},
      dispose: () => {},
    };
  }

  renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
  renderer.setClearColor(0x0f1722, 1);
  container.appendChild(renderer.domElement);

  const scene = new THREE.Scene();
  const camera = new THREE.PerspectiveCamera(36, 1.5, 1.0, 900.0);
  camera.position.set(52, 54, 68);

  const controls = new OrbitControls(camera, renderer.domElement);
  controls.enableDamping = true;
  controls.dampingFactor = 0.08;
  controls.minDistance = 24;
  controls.maxDistance = 360;
  controls.target.set(0, 6, 0);

  // Studio 3-point lighting
  scene.add(new THREE.AmbientLight(0xd9e6f5, 0.78));
  const keyLight = new THREE.DirectionalLight(0xfffaf0, 1.35);
  keyLight.position.set(85, 130, 95);
  scene.add(keyLight);
  const fillLight = new THREE.DirectionalLight(0x9dc4ff, 0.65);
  fillLight.position.set(-95, 75, -60);
  scene.add(fillLight);
  const rimLight = new THREE.DirectionalLight(0xffffff, 0.50);
  rimLight.position.set(10, 60, -110);
  scene.add(rimLight);

  // Subtle 8 mm minor / 16 mm major reference grid on build bed Y=0
  const grid = new THREE.GridHelper(160, 20, 0x355270, 0x1e2d3f);
  grid.position.y = -0.05;
  scene.add(grid);

  // Root CAD group converts OpenSCAD Z-up (X right, Y North/away, Z up) -> Three.js Y-up
  const cadRoot = new THREE.Group();
  cadRoot.rotation.x = -Math.PI / 2;
  scene.add(cadRoot);

  const substrateHolder = new THREE.Group();
  const carrierGroup = new THREE.Group();
  const carrierMeshHolder = new THREE.Group();
  const clipMeshHolder = new THREE.Group();
  const boardMeshHolder = new THREE.Group();
  const neighborsHolder = new THREE.Group();
  const keepoutsHolder = new THREE.Group();
  const highlightsHolder = new THREE.Group();

  carrierGroup.add(carrierMeshHolder, clipMeshHolder, boardMeshHolder);
  cadRoot.add(substrateHolder, carrierGroup, neighborsHolder, keepoutsHolder, highlightsHolder);

  const mats = {
    substrate: new THREE.MeshStandardMaterial({ color: 0x26798e, roughness: 0.38, metalness: 0.06 }),
    foot: new THREE.MeshStandardMaterial({ color: 0x3b82c4, roughness: 0.36, metalness: 0.06 }),
    carrier: new THREE.MeshStandardMaterial({ color: 0x47586c, roughness: 0.38, metalness: 0.08 }),
    blank: new THREE.MeshStandardMaterial({ color: 0xd8a32a, roughness: 0.36, metalness: 0.06 }),
    duploBase: new THREE.MeshStandardMaterial({ color: 0x7b848f, roughness: 0.42, metalness: 0.05 }),
    duploPlate: new THREE.MeshStandardMaterial({ color: 0x9aa3ae, roughness: 0.40, metalness: 0.05 }),
    clipRest: new THREE.MeshStandardMaterial({ color: 0xe66f22, roughness: 0.34, metalness: 0.05 }),
    clipPinched: new THREE.MeshStandardMaterial({ color: 0xff9f2e, roughness: 0.30, metalness: 0.05 }),
    pcbImu: new THREE.MeshStandardMaterial({
      color: 0x21834d,
      roughness: 0.45,
      metalness: 0.1,
      transparent: true,
      opacity: 0.82,
    }),
    pcbHap: new THREE.MeshStandardMaterial({
      color: 0xb52b31,
      roughness: 0.45,
      metalness: 0.1,
      transparent: true,
      opacity: 0.82,
    }),
    neighbor: new THREE.MeshStandardMaterial({
      color: 0x566678,
      roughness: 0.48,
      metalness: 0.05,
      transparent: true,
      opacity: 0.55,
    }),
    crossbarKeepout: new THREE.MeshBasicMaterial({
      color: 0xf59e0b,
      transparent: true,
      opacity: 0.22,
      depthWrite: false,
    }),
    batteryKeepout: new THREE.MeshBasicMaterial({
      color: 0xef4444,
      transparent: true,
      opacity: 0.16,
      depthWrite: false,
    }),
    highlightCyan: new THREE.MeshBasicMaterial({
      color: 0x38bdf8,
      transparent: true,
      opacity: 0.38,
      depthWrite: false,
    }),
    highlightGold: new THREE.MeshBasicMaterial({
      color: 0xfacc15,
      transparent: true,
      opacity: 0.42,
      depthWrite: false,
    }),
  };

  let loadedVariantId = null;
  let loadedClipKind = null;
  let loadToken = 0;

  function clearGroup(grp, dispose = false) {
    while (grp.children.length > 0) {
      const child = grp.children[0];
      if (dispose) child.traverse(obj => {
        if (obj.geometry) obj.geometry.dispose();
        if (obj.isLineSegments && obj.material) obj.material.dispose();
      });
      grp.remove(child);
    }
  }

  function makeWireBox(minMm, maxMm, fillMat, edgeHex) {
    const sx = maxMm[0] - minMm[0];
    const sy = maxMm[1] - minMm[1];
    const sz = maxMm[2] - minMm[2];
    const boxGeom = new THREE.BoxGeometry(sx, sy, sz);
    const group = new THREE.Group();
    const fill = new THREE.Mesh(boxGeom, fillMat);
    const edges = new THREE.LineSegments(
      new THREE.EdgesGeometry(boxGeom),
      new THREE.LineBasicMaterial({ color: edgeHex })
    );
    group.add(fill, edges);
    group.position.set(
      0.5 * (minMm[0] + maxMm[0]),
      0.5 * (minMm[1] + maxMm[1]),
      0.5 * (minMm[2] + maxMm[2])
    );
    return group;
  }

  function buildHighlights(highlightMode, snapshot) {
    clearGroup(highlightsHolder, true);
    if (!highlightMode || highlightMode === 'none') return;
    const v = snapshot.kinematics.variant;
    const [sx, sy] = v.slotLocalXYMm || [0, 0];
    const z0 = v.seatedDatumZMm;
    const kin = snapshot.kinematics;
    if (!v.clipPartId && highlightMode !== 'part_ids') return;
    function addCarrierOverlay(box, onClip=false) {
      const group = new THREE.Group();
      group.position.fromArray(kin.carrierPos);
      group.rotation.z = kin.carrierRotZRad;
      if (onClip) box.position.add(new THREE.Vector3(...kin.clipLocalPos));
      group.add(box);
      highlightsHolder.add(group);
    }

    if (highlightMode === 'corner_keys') {
      for (const dx of [-8, 8]) {
        for (const dy of [-8, 8]) {
          highlightsHolder.add(
            makeWireBox(
              [sx + dx - 2.8, sy + dy - 2.6, z0 - 0.1],
              [sx + dx + 2.8, sy + dy + 3.7, z0 + 2.0],
              mats.highlightCyan,
              0x38bdf8
            )
          );
        }
      }
    } else if (highlightMode === 'v_detent') {
      for (const sgn of [-1, 1]) {
        highlightsHolder.add(
          makeWireBox(
            [sx + sgn * 13.1 - 1.3, sy - 4.2, z0 + 2.5],
            [sx + sgn * 13.1 + 1.3, sy + 0.6, z0 + 4.6],
            mats.highlightGold,
            0xfacc15
          )
        );
      }
    } else if (highlightMode === 'pinch_paddles') {
      for (const sgn of [-1,1]) {
        addCarrierOverlay(makeWireBox(
          [sgn*12.2-2.6,-11.6,-0.25], [sgn*12.2+2.6,-6.6,2.25],
          mats.highlightGold,0xfacc15),true);
      }
    } else if (highlightMode === 'part_ids') {
      for (const part of snapshot.selectedParts) {
        const b=part.labelBbox;
        if (!b || b.length !== 6) continue;
        const box=makeWireBox(b.slice(0,3).map(n=>n-0.12),b.slice(3).map(n=>n+0.12),mats.highlightCyan,0x38bdf8);
        if (part.slotRole !== 'substrate') {
          addCarrierOverlay(box,part.slotRole === 'retention_clip');
        } else {
          if (v.substratePartId === 'section_dithercam_rear_sole') {
            const group=new THREE.Group();
            group.rotation.x=-Math.PI/2;
            group.position.set(3.25,-15,4.50);
            group.add(box);
            highlightsHolder.add(group);
          } else highlightsHolder.add(box);
        }
      }
    }
  }

  function resetCamera(variantId) {
    if (variantId && variantId.startsWith('retromini_')) {
      camera.position.set(105, 88, 118);
      controls.target.set(0, 14, -4);
    } else if (variantId === 'dithercam_rear_sole') {
      camera.position.set(64, 58, 74);
      controls.target.set(2, 12, 0);
    } else {
      camera.position.set(48, 46, 58);
      controls.target.set(0, 6, 0);
    }
    controls.update();
  }

  async function ensureVariantMeshes(snapshot) {
    const v = snapshot.kinematics.variant;
    const clipKind = snapshot.kinematics.clipMeshKind;
    const token = ++loadToken;

    try {
      if (loadedVariantId !== v.id) {
        clearGroup(substrateHolder);
        clearGroup(carrierMeshHolder);
        clearGroup(boardMeshHolder);
        clearGroup(neighborsHolder);
        clearGroup(keepoutsHolder);

        const subUrl = `${assetBase}/${PART_FILE_MAP[v.substratePartId]}`;
        const carUrl = `${assetBase}/${PART_FILE_MAP[v.carrierPartId]}`;
        const [subGeom, carGeom] = await Promise.all([
          fetchStlGeometry(subUrl, geomCache),
          fetchStlGeometry(carUrl, geomCache),
        ]);
        if (token !== loadToken) return;

        const subMat = v.substratePartId.startsWith('duplo_') ? mats.duploBase : mats.substrate;
        const subMesh = new THREE.Mesh(subGeom, subMat);
        if (v.substratePartId === 'section_dithercam_rear_sole') {
          // Exact rigid transform from vertical print STL pose to Tabletop Use Pose centered at bay (0,0,2.40)
          subMesh.rotation.x = -Math.PI / 2;
          subMesh.position.set(3.25, -15.0, 4.50);
        }
        substrateHolder.add(subMesh);

        let carMat = mats.foot;
        if (v.carrierPartId.startsWith('duplo_')) carMat = mats.duploPlate;
        else if (v.carrierPartId === 'carrier_pressure_blank_open') carMat = mats.blank;
        else if (v.carrierPartId.startsWith('carrier_')) carMat = mats.carrier;
        carrierMeshHolder.add(new THREE.Mesh(carGeom, carMat));

        if (v.boardSimMesh) {
          const bGeom = await fetchStlGeometry(`${assetBase}/cad/sim/${v.boardSimMesh}`, geomCache);
          if (token !== loadToken) return;
          const bMat = v.boardSimMesh.includes('imu') ? mats.pcbImu : mats.pcbHap;
          boardMeshHolder.add(new THREE.Mesh(bGeom, bMat));
        }

        if (v.routeKind === 'retromini_two_leg') {
          // Show Z_case = 32.01 mm (Z_local = 27.81 mm) forward crossbar & RLCD 18650 keepouts
          keepoutsHolder.add(
            makeWireBox([-44.5, -30.0, 27.81], [44.5, -8.9, 31.0], mats.crossbarKeepout, 0xf59e0b)
          );
          keepoutsHolder.add(
            makeWireBox([-43.5, -21.74, 38.22], [43.5, 1.98, 52.0], mats.batteryKeepout, 0xef4444)
          );
          if (Array.isArray(v.neighbors)) {
            for (const nb of v.neighbors) {
              const nbGeom = await fetchStlGeometry(
                `${assetBase}/${PART_FILE_MAP[nb.carrierPartId]}`,
                geomCache
              );
              if (token !== loadToken) return;
              const nbMesh = new THREE.Mesh(nbGeom, mats.neighbor);
              nbMesh.position.set(nb.xy[0], nb.xy[1], 2.20);
              neighborsHolder.add(nbMesh);
            }
          }
        }

        loadedVariantId = v.id;
        loadedClipKind = null;
        resetCamera(v.id);
      }

      if (v.clipPartId) {
        if (loadedClipKind !== clipKind) {
          const clipUrl = `${assetBase}/${SIM_CLIP_MAP[clipKind] || SIM_CLIP_MAP.rest}`;
          const clipGeom = await fetchStlGeometry(clipUrl, geomCache);
          if (token !== loadToken) return;
          clearGroup(clipMeshHolder);
          clipMeshHolder.add(
            new THREE.Mesh(clipGeom, clipKind === 'rest' ? mats.clipRest : mats.clipPinched)
          );
          loadedClipKind = clipKind;
        }
      } else {
        clearGroup(clipMeshHolder);
        loadedClipKind = null;
      }
    } catch (err) {
      if (onMeshLoadError) {
        onMeshLoadError(err && err.message ? err.message : String(err));
      }
    }
  }

  function syncSnapshot(snapshot) {
    ensureVariantMeshes(snapshot);
    const kin = snapshot.kinematics;
    carrierGroup.position.set(kin.carrierPos[0], kin.carrierPos[1], kin.carrierPos[2]);
    carrierGroup.rotation.set(0, 0, kin.carrierRotZRad);
    clipMeshHolder.position.set(kin.clipLocalPos[0], kin.clipLocalPos[1], kin.clipLocalPos[2]);
    boardMeshHolder.position.set(kin.boardLocalPos[0], kin.boardLocalPos[1], kin.boardLocalPos[2]);
    boardMeshHolder.visible = Boolean(snapshot.showBoardEnvelope);
    buildHighlights(snapshot.highlightMode, snapshot);
  }

  function resize() {
    const w = Math.max(260, container.clientWidth || 640);
    const h = Math.max(260, container.clientHeight || 420);
    camera.aspect = w / h;
    camera.updateProjectionMatrix();
    renderer.setSize(w, h, false);
  }

  const ro = typeof ResizeObserver !== 'undefined' ? new ResizeObserver(resize) : null;
  if (ro) ro.observe(container);
  window.addEventListener('resize', resize);
  resize();

  let rafId = 0;
  function animate() {
    rafId = requestAnimationFrame(animate);
    controls.update();
    renderer.render(scene, camera);
  }
  animate();

  return {
    syncSnapshot,
    resetCamera: () => resetCamera(loadedVariantId),
    dispose: () => {
      cancelAnimationFrame(rafId);
      if (ro) ro.disconnect();
      window.removeEventListener('resize', resize);
      renderer.dispose();
    },
  };
}
