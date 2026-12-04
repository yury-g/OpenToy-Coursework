// bench-state.js — Testable state machine for ModMount v0.2 fit dashboard (DOM-free ES module).
// Enforces strict separation between Designed CAD State and Observed Physical Result (`Not tested` default).

import {
  ASSEMBLY_VARIANTS,
  getBenchSteps,
  HIGHLIGHT_MODES,
  POSE_PRESETS,
  PRINTER_PROFILES,
  computeKinematicState,
} from './bench-data.js';
import {
  VALID_RESULTS,
  buildExportPayload,
  buildScopeKey,
  computeVariantPartSummary,
  createDefaultObservation,
  createStorageAdapter,
  parseOptionalMeasurement,
  sanitizePlainText,
} from './storage.js';

export function createBenchController({
  partIdsManifest = null,
  storageAdapter = null,
  reducedMotion = false,
  nowFn = () => new Date().toISOString(),
} = {}) {
  const storage = storageAdapter || createStorageAdapter();
  let manifest = partIdsManifest;

  const state = {
    variantId: 'coupon_T2', // Required default: First-print T2 nominal coupon
    printerProfileId: PRINTER_PROFILES[0].id,
    materialLot: 'Ordinary PLA (Lot Unspecified)',
    specimenLabel: 'Clip #1',
    activeStepIndex: 0,
    poseId: 'seated',
    timelineT: 0.45,
    explode: 0.0,
    highlightMode: 'none',
    showBoardEnvelope: true,
    isPlaying: false,
    reducedMotion: Boolean(reducedMotion),
    lastStorageWarning: storage.isAccessible()
      ? null
      : `Browser localStorage unavailable (${storage.getLastError() || 'restricted'}); records stay in memory until exported as JSON.`,
  };

  const savedContext = storage.loadAll().context || {};
  if (ASSEMBLY_VARIANTS[savedContext.variantId]) state.variantId = savedContext.variantId;
  if (PRINTER_PROFILES.some(p => p.id === savedContext.printerProfileId)) state.printerProfileId = savedContext.printerProfileId;
  for (const [key, limit] of [['materialLot',120],['specimenLabel',80]]) {
    const value = sanitizePlainText(savedContext[key], limit);
    if (value) state[key] = value;
  }
  function persistContext() {
    const all = storage.loadAll();
    all.context = {variantId:state.variantId, printerProfileId:state.printerProfileId,
      materialLot:state.materialLot, specimenLabel:state.specimenLabel};
    const status = storage.saveAll(all);
    state.lastStorageWarning = status.warning;
  }

  const listeners = new Set();
  function emit() {
    const snap = getSnapshot();
    for (const fn of listeners) fn(snap);
  }

  function currentPartSummary() {
    return computeVariantPartSummary(state.variantId, manifest);
  }

  function currentScopeKey() {
    const { compositeHashSignature } = currentPartSummary();
    return buildScopeKey({
      printerProfileId: state.printerProfileId,
      materialLot: state.materialLot,
      specimenLabel: state.specimenLabel,
      variantId: state.variantId,
      compositeHashSignature,
    });
  }

  function getScopeObservations() {
    const all = storage.loadAll();
    const key = currentScopeKey();
    return all.scopes[key] || {};
  }

  function getObservationForStep(stepId) {
    const scopeObs = getScopeObservations();
    const raw = scopeObs[stepId];
    if (!raw) return createDefaultObservation();
    return {
      result: VALID_RESULTS.includes(raw.result) ? raw.result : 'Not tested',
      measuredValue: raw.measuredValue !== undefined ? raw.measuredValue : null,
      notes: sanitizePlainText(raw.notes, 600),
      recordedAt: raw.recordedAt || null,
    };
  }

  function getSnapshot() {
    const steps = getBenchSteps(state.variantId);
    const step = steps[state.activeStepIndex] || steps[0];
    const kinematics = computeKinematicState(
      state.variantId,
      state.poseId,
      state.timelineT,
      state.explode
    );
    const { selectedParts, compositeHashSignature } = currentPartSummary();
    const scopeKey = currentScopeKey();
    const activeObservation = getObservationForStep(step.id);

    const stepSummaries = steps.map((s) => ({
      id: s.id,
      number: s.number,
      tier: s.tier,
      title: s.title,
      result: getObservationForStep(s.id).result,
    }));

    return {
      ...state,
      scopeKey,
      selectedParts,
      compositeHashSignature,
      activeStep: step,
      stepCount: steps.length,
      activeObservation,
      stepSummaries,
      kinematics,
      storageAccessible: storage.isAccessible(),
    };
  }

  // --- Mutations ---
  function setManifest(newManifest) {
    manifest = newManifest;
    emit();
  }

  function selectVariant(variantId) {
    if (!ASSEMBLY_VARIANTS[variantId]) return;
    state.variantId = variantId;
    state.activeStepIndex = 0;
    if (ASSEMBLY_VARIANTS[variantId].routeKind === 'duplo_pry') state.highlightMode = 'none';
    persistContext();
    state.isPlaying = false;
    state.poseId = 'seated';
    state.timelineT = 0.45;
    state.explode = 0.0;
    emit();
  }

  function setSetupContext({ printerProfileId, materialLot, specimenLabel }) {
    if (printerProfileId && PRINTER_PROFILES.some((p) => p.id === printerProfileId)) {
      state.printerProfileId = printerProfileId;
    }
    if (materialLot !== undefined) {
      state.materialLot = sanitizePlainText(materialLot, 120) || 'Ordinary PLA (Lot Unspecified)';
    }
    if (specimenLabel !== undefined) {
      state.specimenLabel = sanitizePlainText(specimenLabel, 80) || 'Clip #1';
    }
    persistContext();
    emit();
  }

  function setPosePreset(poseId) {
    const preset = POSE_PRESETS.find((p) => p.id === poseId);
    if (!preset) return;
    state.isPlaying = false;
    state.poseId = preset.id;
    if (preset.t !== null) {
      state.timelineT = preset.t;
    }
    emit();
  }

  // Animation timeline progress NEVER alters any physical observation!
  function setTimelineProgress(t) {
    const clamped = Math.max(0, Math.min(1, Number(t) || 0));
    state.poseId = 'timeline';
    state.timelineT = clamped;
    emit();
  }

  function setExplode(val) {
    state.explode = Math.max(0, Math.min(1, Number(val) || 0));
    emit();
  }

  function setHighlightMode(modeId) {
    if (HIGHLIGHT_MODES.some((m) => m.id === modeId)) {
      state.highlightMode = modeId;
      emit();
    }
  }

  function setShowBoardEnvelope(show) {
    state.showBoardEnvelope = Boolean(show);
    emit();
  }

  function setPlaying(playing) {
    if (playing && state.reducedMotion) {
      // Under prefers-reduced-motion, jump discretely instead of continuous autoplay
      state.isPlaying = false;
      emit();
      return;
    }
    state.isPlaying = Boolean(playing);
    if (state.isPlaying && state.poseId === 'wrong_90') {
      state.poseId = 'exploded';
      state.timelineT = 0.0;
    }
    emit();
  }

  function resetViewAndPose() {
    state.isPlaying = false;
    state.poseId = 'seated';
    state.timelineT = 0.45;
    state.explode = 0.0;
    emit();
  }

  function selectStep(index, syncRecommendedPose = true) {
    const steps = getBenchSteps(state.variantId);
    const idx = Math.max(0, Math.min(steps.length - 1, Number(index) || 0));
    state.activeStepIndex = idx;
    state.isPlaying = false;
    if (syncRecommendedPose) {
      const step = steps[idx];
      const preset = POSE_PRESETS.find((p) => p.id === step.recommendedPose);
      if (preset) {
        state.poseId = preset.id;
        if (preset.t !== null) state.timelineT = preset.t;
      }
      if (step.recommendedHighlight) {
        state.highlightMode = step.recommendedHighlight;
      }
    }
    emit();
  }

  function saveStepObservation({ stepId, result, measuredValue, notes }) {
    const steps = getBenchSteps(state.variantId);
    const targetStep = steps.find((s) => s.id === (stepId || steps[state.activeStepIndex].id));
    if (!targetStep) throw new Error(`Unknown bench step: ${stepId}`);
    if (!VALID_RESULTS.includes(result)) {
      throw new Error(`Invalid observed result: ${result}`);
    }

    const cleanNotes = sanitizePlainText(notes, 600);
    const cleanMeas = parseOptionalMeasurement(measuredValue);
    const store = storage.loadAll();
    const key = currentScopeKey();
    if (!store.scopes[key]) store.scopes[key] = {};

    if (result === 'Not tested' && cleanNotes === '' && cleanMeas === null) {
      delete store.scopes[key][targetStep.id];
    } else {
      store.scopes[key][targetStep.id] = {
        result,
        measuredValue: cleanMeas,
        notes: cleanNotes,
        recordedAt: result === 'Not tested' ? null : nowFn(),
      };
    }

    const writeStatus = storage.saveAll(store);
    state.lastStorageWarning = writeStatus.warning;
    emit();
    return writeStatus;
  }

  function resetCurrentScopeRecords() {
    const writeStatus = storage.clearScope(currentScopeKey());
    state.lastStorageWarning = writeStatus.warning;
    emit();
    return writeStatus;
  }

  function resetAllRecords() {
    storage.clearAll();
    emit();
  }

  function exportCurrentRecordJson() {
    return buildExportPayload({
      variantId: state.variantId,
      printerProfileId: state.printerProfileId,
      materialLot: state.materialLot,
      specimenLabel: state.specimenLabel,
      partIdsManifest: manifest,
      scopeObservations: getScopeObservations(),
      exportedAtIso: nowFn(),
    });
  }

  function subscribe(listener) {
    listeners.add(listener);
    return () => listeners.delete(listener);
  }

  return {
    getSnapshot,
    setManifest,
    selectVariant,
    setSetupContext,
    setPosePreset,
    setTimelineProgress,
    setExplode,
    setHighlightMode,
    setShowBoardEnvelope,
    setPlaying,
    resetViewAndPose,
    selectStep,
    saveStepObservation,
    resetCurrentScopeRecords,
    resetAllRecords,
    exportCurrentRecordJson,
    subscribe,
  };
}
