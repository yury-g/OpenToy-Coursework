// storage.js — Local-only persistence, specimen/revision record scoping, XSS-safe plain-text
// normalization, and JSON export builder (DOM-free ES module).

import {
  ASSEMBLY_VARIANTS,
  getBenchSteps,
  BENCH_GUIDE_VERSION,
  DESIGN_RELEASE,
  INTERFACE_VERSION,
  PART_REVISION,
  PRINTER_PROFILES,
  SCHEMA_BENCH_RECORD,
} from './bench-data.js';

export const STORAGE_KEY = 'opentoy_modmount_bench_v02_records';
export const VALID_RESULTS = ['Not tested', 'Pass', 'Fail', 'Stopped'];

export function sanitizePlainText(raw, maxLen = 600) {
  if (raw === null || raw === undefined) return '';
  const str = String(raw)
    .replace(/[\u0000-\u0008\u000B\u000C\u000E-\u001F\u007F]/g, '')
    .trim();
  return str.slice(0, maxLen);
}

export function parseOptionalMeasurement(raw) {
  if (raw === null || raw === undefined) return null;
  const trimmed = String(raw).trim();
  if (trimmed === '') return null;
  const num = Number(trimmed);
  return Number.isFinite(num) ? num : null;
}

export function computeVariantPartSummary(variantId, partIdsManifest) {
  const variant = ASSEMBLY_VARIANTS[variantId] || ASSEMBLY_VARIANTS.coupon_T2;
  const parts = (partIdsManifest && partIdsManifest.parts) || {};
  const sub = parts[variant.substratePartId] || null;
  const car = parts[variant.carrierPartId] || null;
  const clp = variant.clipPartId ? parts[variant.clipPartId] || null : null;

  const selectedParts = [];
  if (sub) {
    selectedParts.push({
      slotRole: 'substrate',
      partId: variant.substratePartId,
      shortCode: sub.short_code,
      partRevision: sub.part_revision || PART_REVISION,
      stlFile: sub.stl_file,
      stlSha256: sub.stl_sha256,
      labelBbox: sub.lettering?.label_bbox_mm,
    });
  }
  if (car) {
    selectedParts.push({
      slotRole: 'carrier_or_foot',
      partId: variant.carrierPartId,
      shortCode: car.short_code,
      partRevision: car.part_revision || PART_REVISION,
      stlFile: car.stl_file,
      stlSha256: car.stl_sha256,
      labelBbox: car.lettering?.label_bbox_mm,
    });
  }
  if (clp) {
    selectedParts.push({
      slotRole: 'retention_clip',
      partId: variant.clipPartId,
      shortCode: clp.short_code,
      partRevision: clp.part_revision || PART_REVISION,
      stlFile: clp.stl_file,
      stlSha256: clp.stl_sha256,
      labelBbox: clp.lettering?.label_bbox_mm,
    });
  }

  const compositeHashSignature = selectedParts
    .map((p) => `${p.partId}:${p.partRevision}:${(p.stlSha256 || 'unloaded').slice(0, 16)}`)
    .join('|');

  return {
    selectedParts,
    compositeHashSignature: compositeHashSignature || `${variant.id}:${PART_REVISION}`,
  };
}

export function buildScopeKey({
  printerProfileId,
  materialLot,
  specimenLabel,
  variantId,
  compositeHashSignature,
}) {
  const normPrinter = sanitizePlainText(printerProfileId || 'snapmaker_u1_0p4_0p20_pla', 80);
  const normMat = sanitizePlainText(materialLot || 'unspecified-pla', 120).toLowerCase();
  const normSpec = sanitizePlainText(specimenLabel || 'Clip #1', 80).toLowerCase();
  const normVar = sanitizePlainText(variantId || 'coupon_T2', 60);
  const normHash = sanitizePlainText(compositeHashSignature || PART_REVISION, 200);
  return `${normVar}::${normHash}::${normPrinter}::${normMat}::${normSpec}`;
}

export function createDefaultObservation() {
  return {
    result: 'Not tested',
    measuredValue: null,
    notes: '',
    recordedAt: null,
  };
}

export function createStorageAdapter(backingStorage = undefined) {
  const memoryFallback = new Map();
  let accessible = false;
  let lastError = null;
  let target = null;
  try {
    target = backingStorage !== undefined ? backingStorage
      : typeof globalThis !== 'undefined' && 'localStorage' in globalThis
        ? globalThis.localStorage : null;
  } catch (err) {
    lastError = err && err.message ? String(err.message) : 'localStorage access blocked';
  }

  if (target) {
    try {
      const probeKey = `${STORAGE_KEY}__probe`;
      target.setItem(probeKey, '1');
      target.removeItem(probeKey);
      accessible = true;
    } catch (err) {
      accessible = false;
      lastError = err && err.message ? String(err.message) : 'localStorage unavailable';
    }
  } else {
    lastError = lastError || 'localStorage not present in this environment';
  }

  function loadAll() {
    let raw = null;
    if (accessible && target) {
      try {
        raw = target.getItem(STORAGE_KEY);
      } catch (err) {
        accessible = false;
        lastError = err && err.message ? String(err.message) : 'localStorage read blocked';
      }
    }
    if (raw === null && memoryFallback.has(STORAGE_KEY)) {
      raw = memoryFallback.get(STORAGE_KEY);
    }
    if (!raw) return { scopes: {} };
    try {
      const parsed = JSON.parse(raw);
      if (parsed && typeof parsed === 'object' && parsed.scopes && typeof parsed.scopes === 'object') {
        return parsed;
      }
    } catch (_err) {
      // Corrupted JSON falls back cleanly to empty store without throwing
    }
    return { scopes: {} };
  }

  function saveAll(storeObj) {
    const serialized = JSON.stringify(storeObj);
    memoryFallback.set(STORAGE_KEY, serialized);
    if (accessible && target) {
      try {
        target.setItem(STORAGE_KEY, serialized);
        return { persistedToLocalStorage: true, warning: null };
      } catch (err) {
        accessible = false;
        lastError = err && err.message ? String(err.message) : 'localStorage write blocked';
        return {
          persistedToLocalStorage: false,
          warning: `Browser storage unavailable (${lastError}); kept in session memory only — export JSON before closing tab.`,
        };
      }
    }
    return {
      persistedToLocalStorage: false,
      warning: `Browser localStorage unavailable (${lastError || 'restricted'}); kept in session memory only — export JSON before closing tab.`,
    };
  }

  function clearScope(scopeKey) {
    const store = loadAll();
    delete store.scopes[scopeKey];
    return saveAll(store);
  }

  function clearAll() {
    memoryFallback.delete(STORAGE_KEY);
    if (accessible && target) {
      try {
        target.removeItem(STORAGE_KEY);
      } catch (err) {
        accessible = false;
        lastError = err && err.message ? String(err.message) : 'localStorage clear blocked';
      }
    }
  }

  return {
    isAccessible: () => accessible,
    getLastError: () => lastError,
    loadAll,
    saveAll,
    clearScope,
    clearAll,
  };
}

export function buildExportPayload({
  variantId,
  printerProfileId,
  materialLot,
  specimenLabel,
  partIdsManifest,
  scopeObservations,
  exportedAtIso,
}) {
  const variant = ASSEMBLY_VARIANTS[variantId] || ASSEMBLY_VARIANTS.coupon_T2;
  const printer =
    PRINTER_PROFILES.find((p) => p.id === printerProfileId) || PRINTER_PROFILES[0];
  const { selectedParts, compositeHashSignature } = computeVariantPartSummary(
    variant.id,
    partIdsManifest
  );

  const stepsPayload = getBenchSteps(variant.id).map((step) => {
    const obs = (scopeObservations && scopeObservations[step.id]) || createDefaultObservation();
    const validRes = VALID_RESULTS.includes(obs.result) ? obs.result : 'Not tested';
    return {
      testId: step.id,
      stepNumber: step.number,
      tier: step.tier,
      title: step.title,
      result: validRes,
      measuredValue: validRes === 'Not tested' && obs.measuredValue === null ? null : obs.measuredValue,
      measurementUnit: obs.measuredValue !== null ? step.measurementUnit : null,
      notes: sanitizePlainText(obs.notes, 600),
      recordedAt: validRes === 'Not tested' && !obs.recordedAt ? null : obs.recordedAt,
    };
  });

  return {
    schema: SCHEMA_BENCH_RECORD,
    benchGuideVersion: BENCH_GUIDE_VERSION,
    scopeNotice:
      'Applies ONLY to the recorded physical specimen, exact R2 part revision/STL hashes, and printer/material setup below. Never a global PLA fatigue, thermal, or case-attachment certification.',
    designRelease: (partIdsManifest && partIdsManifest.design_release) || DESIGN_RELEASE,
    partRevision: (partIdsManifest && partIdsManifest.part_revision) || PART_REVISION,
    interfaceVersion: (partIdsManifest && partIdsManifest.interface_version) || INTERFACE_VERSION,
    manifestGeneratedTimestampUtc:
      (partIdsManifest && partIdsManifest.generated_timestamp_utc) || null,
    sourceHashes: (partIdsManifest && partIdsManifest.source_hashes) || {},
    selectedVariant: {
      id: variant.id,
      title: variant.title,
      cPerSideMm: variant.cPerSideMm,
      cDiametralMm: variant.cDiametralMm,
      attachmentStatus: variant.attachmentStatus,
      attachmentBadge: variant.attachmentBadge,
      recommendedPlate3mf: variant.plate3mf,
    },
    selectedPhysicalParts: selectedParts,
    compositeHashSignature,
    setup: {
      printerProfileId: printer.id,
      machine: printer.machine,
      slicerProfile: printer.slicerProfile,
      filamentProfile: printer.filamentProfile,
      nozzleMm: printer.nozzleMm,
      layerHeightMm: printer.layerHeightMm,
      wallLoops: printer.wallLoops,
      materialLot: sanitizePlainText(materialLot || 'Unspecified PLA', 120),
      specimenLabel: sanitizePlainText(specimenLabel || 'Clip #1', 80),
    },
    exportedAt: exportedAtIso || new Date().toISOString(),
    tests: stepsPayload,
  };
}
