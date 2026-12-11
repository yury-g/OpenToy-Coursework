// stl-loader.js — Compact binary & ASCII STL parser into Three.js BufferGeometry.
// Uses vendored MIT Three.js 0.185.1 (`./vendor/three.module.min.js`).

import * as THREE from './vendor/three.module.min.js';

export function parseStlArrayBuffer(buffer) {
  const view = new DataView(buffer);
  if (buffer.byteLength >= 84) {
    const triCount = view.getUint32(80, true);
    const expectedBytes = 84 + triCount * 50;
    if (expectedBytes === buffer.byteLength) {
      return parseBinaryStl(view, triCount);
    }
  }
  const text = new TextDecoder('utf-8').decode(buffer);
  if (text.trimStart().startsWith('solid')) {
    return parseAsciiStl(text);
  }
  if (buffer.byteLength >= 84) {
    const triCount = Math.floor((buffer.byteLength - 84) / 50);
    return parseBinaryStl(view, triCount);
  }
  throw new Error('Invalid STL buffer (too short)');
}

function parseBinaryStl(view, triCount) {
  const positions = new Float32Array(triCount * 9);
  let offset = 84;
  let pIdx = 0;
  for (let i = 0; i < triCount; i++) {
    // Skip 12-byte facet normal; compute crisp vertex/face normals directly
    offset += 12;
    for (let v = 0; v < 9; v++) {
      positions[pIdx++] = view.getFloat32(offset, true);
      offset += 4;
    }
    offset += 2; // 2-byte attribute byte count
  }
  const geom = new THREE.BufferGeometry();
  geom.setAttribute('position', new THREE.BufferAttribute(positions, 3));
  geom.computeVertexNormals();
  geom.computeBoundingBox();
  geom.computeBoundingSphere();
  return geom;
}

function parseAsciiStl(text) {
  const verts = [];
  const re = /vertex\s+([-+]?\d*\.?\d+(?:[eE][-+]?\d+)?)\s+([-+]?\d*\.?\d+(?:[eE][-+]?\d+)?)\s+([-+]?\d*\.?\d+(?:[eE][-+]?\d+)?)/g;
  let m;
  while ((m = re.exec(text)) !== null) {
    verts.push(Number(m[1]), Number(m[2]), Number(m[3]));
  }
  const geom = new THREE.BufferGeometry();
  geom.setAttribute('position', new THREE.BufferAttribute(new Float32Array(verts), 3));
  geom.computeVertexNormals();
  geom.computeBoundingBox();
  geom.computeBoundingSphere();
  return geom;
}

export async function fetchStlGeometry(url, cacheMap) {
  if (cacheMap && cacheMap.has(url)) {
    return cacheMap.get(url);
  }
  const resp = await fetch(url);
  if (!resp.ok) {
    throw new Error(`Failed to load STL (${resp.status}): ${url}`);
  }
  const buf = await resp.arrayBuffer();
  const geom = parseStlArrayBuffer(buf);
  if (cacheMap) cacheMap.set(url, geom);
  return geom;
}
