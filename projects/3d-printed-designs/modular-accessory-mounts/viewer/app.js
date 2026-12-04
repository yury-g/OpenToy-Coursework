// app.js — Browser UI wiring for ModMount v0.2 Fit-Test Dashboard.
// Uses `textContent` exclusively for all dynamic and user-supplied text (zero HTML injection).

import {
  ASSEMBLY_VARIANTS,
  HIGHLIGHT_MODES,
  POSE_PRESETS,
  PRINTER_PROFILES,
  SPECIMEN_PRESETS,
} from './bench-data.js';
import { createBenchController } from './bench-state.js';
import { VALID_RESULTS } from './storage.js';
import { createSceneController } from './scene-controller.js';

const assetBase = document.documentElement.dataset.assetBase || '../revisions/v0.2';
const prefersReducedMotion =
  typeof window !== 'undefined' &&
  window.matchMedia &&
  window.matchMedia('(prefers-reduced-motion: reduce)').matches;

const controller = createBenchController({ reducedMotion: prefersReducedMotion });

const els = {
  variantSelect: document.getElementById('variant-select'),
  printerSelect: document.getElementById('printer-select'),
  materialInput: document.getElementById('material-input'),
  specimenSelect: document.getElementById('specimen-select'),
  specimenCustom: document.getElementById('specimen-custom'),
  partsList: document.getElementById('selected-parts-list'),
  plateDownloadLink: document.getElementById('plate-download-link'),
  manifestLink: document.getElementById('manifest-link'),

  designedBadge: document.getElementById('designed-state-badge'),
  attachmentBadge: document.getElementById('attachment-state-badge'),
  attachmentNote: document.getElementById('attachment-note'),
  observedBadge: document.getElementById('observed-result-badge'),

  viewport: document.getElementById('viewport-canvas-wrap'),
  meshErrorBanner: document.getElementById('mesh-error-banner'),
  storageBanner: document.getElementById('storage-warning-banner'),
  poseButtonsWrap: document.getElementById('pose-buttons'),
  playBtn: document.getElementById('anim-play-btn'),
  resetViewBtn: document.getElementById('anim-reset-btn'),
  timelineSlider: document.getElementById('timeline-slider'),
  explodeSlider: document.getElementById('explode-slider'),
  highlightSelect: document.getElementById('highlight-select'),
  highlightDesc: document.getElementById('highlight-desc'),
  boardToggle: document.getElementById('board-envelope-toggle'),

  stepTabs: document.getElementById('step-tabs'),
  stepTierTag: document.getElementById('step-tier-tag'),
  stepTitle: document.getElementById('step-title'),
  stepAction: document.getElementById('step-action'),
  stepTarget: document.getElementById('step-target'),
  stepStop: document.getElementById('step-stop-cue'),
  prevStepBtn: document.getElementById('prev-step-btn'),
  nextStepBtn: document.getElementById('next-step-btn'),

  resultRadiosWrap: document.getElementById('result-radios'),
  measurementLabel: document.getElementById('measurement-label'),
  measurementInput: document.getElementById('measurement-input'),
  notesInput: document.getElementById('notes-input'),
  saveStepBtn: document.getElementById('save-step-btn'),
  saveFeedback: document.getElementById('save-feedback'),
  recordedTimestamp: document.getElementById('recorded-timestamp'),

  exportJsonBtn: document.getElementById('export-json-btn'),
  clearScopeBtn: document.getElementById('clear-scope-btn'),
};

function populateStaticControls() {
  for (const v of Object.values(ASSEMBLY_VARIANTS)) {
    const opt = document.createElement('option');
    opt.value = v.id;
    opt.textContent = v.title;
    els.variantSelect.appendChild(opt);
  }
  for (const p of PRINTER_PROFILES) {
    const opt = document.createElement('option');
    opt.value = p.id;
    opt.textContent = p.label;
    els.printerSelect.appendChild(opt);
  }
  for (const sp of [...SPECIMEN_PRESETS, 'Custom...']) {
    const opt = document.createElement('option');
    opt.value = sp;
    opt.textContent = sp;
    els.specimenSelect.appendChild(opt);
  }
  for (const hm of HIGHLIGHT_MODES) {
    const opt = document.createElement('option');
    opt.value = hm.id;
    opt.textContent = hm.label;
    els.highlightSelect.appendChild(opt);
  }
  for (const preset of POSE_PRESETS) {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'chip-btn';
    btn.dataset.poseId = preset.id;
    btn.textContent = preset.label;
    btn.addEventListener('click', () => controller.setPosePreset(preset.id));
    els.poseButtonsWrap.appendChild(btn);
  }
  for (const resVal of VALID_RESULTS) {
    const lbl = document.createElement('label');
    lbl.className = 'result-choice';
    const input = document.createElement('input');
    input.type = 'radio';
    input.name = 'observed-result';
    input.value = resVal;
    const span = document.createElement('span');
    span.textContent = resVal;
    lbl.append(input, span);
    els.resultRadiosWrap.appendChild(lbl);
  }
}

populateStaticControls();

const sceneCtrl = createSceneController({
  container: els.viewport,
  assetBase,
  onMeshLoadError: (msg) => {
    els.meshErrorBanner.hidden = false;
    els.meshErrorBanner.textContent = `3D mesh notice: ${msg}`;
  },
});

let lastSyncedStepKey = '';

function renderUI(snap) {
  els.variantSelect.value = snap.variantId;
  els.printerSelect.value = snap.printerProfileId;
  if (document.activeElement !== els.specimenCustom && document.activeElement !== els.specimenSelect) {
    const custom = !SPECIMEN_PRESETS.includes(snap.specimenLabel);
    els.specimenSelect.value = custom ? 'Custom...' : snap.specimenLabel;
    els.specimenCustom.hidden = !custom;
    els.specimenCustom.value = snap.specimenLabel;
  }
  if (document.activeElement !== els.materialInput) {
    els.materialInput.value = snap.materialLot;
  }

  // Selected physical R2 parts table
  while (els.partsList.firstChild) els.partsList.removeChild(els.partsList.firstChild);
  for (const p of snap.selectedParts) {
    const li = document.createElement('li');
    const code = document.createElement('strong');
    code.textContent = `${p.shortCode} `;
    const meta = document.createElement('span');
    meta.textContent = `(${p.partId} · rev ${p.partRevision} · sha256 ${(p.stlSha256 || '').slice(0, 12)}…) `;
    const dl = document.createElement('a');
    const relStl = (p.stlFile || '').replace(/^revisions\/v0\.2\//, '');
    dl.href = `${assetBase}/${relStl}`;
    dl.textContent = 'STL';
    li.append(code, meta, dl);
    els.partsList.appendChild(li);
  }

  const v = snap.kinematics.variant;
  els.plateDownloadLink.href = `${assetBase}/print/${v.plate3mf}`;
  els.plateDownloadLink.textContent = `Download ${v.plate3mf} (A1 mini 180² + U1 270²)`;
  els.manifestLink.href = `${assetBase}/part-ids.json`;

  // Two strictly separated status channels
  els.designedBadge.textContent = snap.kinematics.designedStateLabel;
  els.designedBadge.dataset.state = snap.kinematics.designedState;

  els.attachmentBadge.textContent = snap.kinematics.attachmentBadge;
  els.attachmentBadge.dataset.unqualified =
    snap.kinematics.attachmentStatus === 'attachment_unqualified' ? 'true' : 'false';
  els.attachmentNote.textContent = v.attachmentNote;

  const obs = snap.activeObservation;
  els.observedBadge.textContent = `${obs.result} (Step ${snap.activeStep.number}/${snap.stepCount} · ${snap.specimenLabel})`;
  els.observedBadge.dataset.result = obs.result;

  // Storage accessibility banner
  if (snap.lastStorageWarning) {
    els.storageBanner.hidden = false;
    els.storageBanner.textContent = snap.lastStorageWarning;
  } else {
    els.storageBanner.hidden = true;
  }

  // Viewport controls
  for (const btn of els.poseButtonsWrap.querySelectorAll('button')) {
    btn.hidden = !v.clipPartId && btn.dataset.poseId === 'pinched';
    if (btn.dataset.poseId === 'wrong_90') btn.textContent = v.clipPartId ? '90° Blocked Key' : '90° Symmetry';
    btn.setAttribute('aria-pressed', btn.dataset.poseId === snap.poseId ? 'true' : 'false');
  }
  els.playBtn.textContent = snap.reducedMotion
    ? 'Autoplay Disabled (Reduced Motion)'
    : snap.isPlaying
      ? 'Pause Route'
      : 'Animate Route';
  els.playBtn.disabled = snap.reducedMotion;
  els.timelineSlider.value = String(snap.timelineT);
  els.explodeSlider.value = String(snap.explode);
  for (const option of els.highlightSelect.options) option.disabled = !v.clipPartId && !['none','part_ids'].includes(option.value);
  els.highlightSelect.value = snap.highlightMode;
  const hmObj = HIGHLIGHT_MODES.find((h) => h.id === snap.highlightMode) || HIGHLIGHT_MODES[0];
  els.highlightDesc.textContent = hmObj.description;
  els.boardToggle.checked = snap.showBoardEnvelope;

  // Step tabs
  while (els.stepTabs.firstChild) els.stepTabs.removeChild(els.stepTabs.firstChild);
  snap.stepSummaries.forEach((st, idx) => {
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'step-pill';
    b.dataset.result = st.result;
    b.setAttribute('aria-current', idx === snap.activeStepIndex ? 'step' : 'false');
    b.textContent = `${st.number}. ${st.result === 'Not tested' ? '○' : st.result === 'Pass' ? '✓' : '!'} `;
    b.title = `${st.number}. ${st.title} (${st.result})`;
    b.addEventListener('click', () => controller.selectStep(idx, true));
    els.stepTabs.appendChild(b);
  });

  // Active bench step content
  const step = snap.activeStep;
  els.stepTierTag.textContent =
    step.tier === 'primary'
      ? (v.group === 'case_sections' ? 'Case-section test' : v.routeKind === 'duplo_pry' ? 'First-print comparison' : 'Primary · First-print coupon test')
      : 'Secondary · Extended / Case Qualification';
  els.stepTierTag.dataset.tier = step.tier;
  els.stepTitle.textContent = `Step ${step.number} of ${snap.stepCount} — ${step.title}`;
  els.stepAction.textContent = step.action;
  els.stepTarget.textContent = step.target;
  els.stepStop.textContent = step.stopCue;
  els.prevStepBtn.disabled = snap.activeStepIndex === 0;
  els.nextStepBtn.disabled = snap.activeStepIndex === snap.stepCount - 1;
  els.measurementLabel.textContent = step.measurementLabel;

  const stepScopeId = `${snap.scopeKey}::${step.id}`;
  if (stepScopeId !== lastSyncedStepKey) {
    lastSyncedStepKey = stepScopeId;
    for (const radio of els.resultRadiosWrap.querySelectorAll('input[type="radio"]')) {
      radio.checked = radio.value === obs.result;
    }
    els.measurementInput.value = obs.measuredValue !== null ? String(obs.measuredValue) : '';
    els.notesInput.value = obs.notes || '';
    els.saveFeedback.textContent = '';
  }
  els.recordedTimestamp.textContent = obs.recordedAt
    ? `Saved locally for this specimen/setup at ${obs.recordedAt}`
    : 'Not yet saved for this specimen, variant revision, printer, and material.';

  sceneCtrl.syncSnapshot(snap);
}

controller.subscribe(renderUI);

// Event listeners
els.variantSelect.addEventListener('change', () => {
  lastSyncedStepKey = '';
  controller.selectVariant(els.variantSelect.value);
});

els.printerSelect.addEventListener('change', () => {
  lastSyncedStepKey = '';
  controller.setSetupContext({ printerProfileId: els.printerSelect.value });
});

els.materialInput.addEventListener('change', () => {
  lastSyncedStepKey = '';
  controller.setSetupContext({ materialLot: els.materialInput.value });
});

els.specimenSelect.addEventListener('change', () => {
  lastSyncedStepKey = '';
  if (els.specimenSelect.value === 'Custom...') {
    els.specimenCustom.hidden = false;
    els.specimenCustom.focus();
  } else {
    els.specimenCustom.hidden = true;
    controller.setSetupContext({ specimenLabel: els.specimenSelect.value });
  }
});

els.specimenCustom.addEventListener('change', () => {
  lastSyncedStepKey = '';
  controller.setSetupContext({ specimenLabel: els.specimenCustom.value });
});

els.playBtn.addEventListener('click', () => {
  const cur = controller.getSnapshot();
  if (!cur.isPlaying && cur.timelineT >= 0.99) {
    controller.setTimelineProgress(0.0);
  }
  controller.setPlaying(!cur.isPlaying);
});

els.resetViewBtn.addEventListener('click', () => {
  controller.resetViewAndPose();
  sceneCtrl.resetCamera();
});

els.timelineSlider.addEventListener('input', () => {
  controller.setPlaying(false);
  controller.setTimelineProgress(Number(els.timelineSlider.value));
});

els.explodeSlider.addEventListener('input', () => {
  controller.setExplode(Number(els.explodeSlider.value));
});

els.highlightSelect.addEventListener('change', () => {
  controller.setHighlightMode(els.highlightSelect.value);
});

els.boardToggle.addEventListener('change', () => {
  controller.setShowBoardEnvelope(els.boardToggle.checked);
});

els.prevStepBtn.addEventListener('click', () => {
  lastSyncedStepKey = '';
  controller.selectStep(controller.getSnapshot().activeStepIndex - 1, true);
});

els.nextStepBtn.addEventListener('click', () => {
  lastSyncedStepKey = '';
  controller.selectStep(controller.getSnapshot().activeStepIndex + 1, true);
});

els.saveStepBtn.addEventListener('click', () => {
  const checkedRadio = els.resultRadiosWrap.querySelector('input[type="radio"]:checked');
  const chosen = checkedRadio ? checkedRadio.value : 'Not tested';
  const snap = controller.getSnapshot();
  const status = controller.saveStepObservation({
    stepId: snap.activeStep.id,
    result: chosen,
    measuredValue: els.measurementInput.value,
    notes: els.notesInput.value,
  });
  lastSyncedStepKey = '';
  renderUI(controller.getSnapshot());
  els.saveFeedback.textContent = status.persistedToLocalStorage
    ? `Saved "${chosen}" for Step ${snap.activeStep.number}.`
    : 'Saved in session memory (localStorage unavailable — export JSON before closing).';
});

els.exportJsonBtn.addEventListener('click', () => {
  try {
    const payload = controller.exportCurrentRecordJson();
    const jsonText = JSON.stringify(payload, null, 2) + '\n';
    const blob = new Blob([jsonText], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    const safeSpec = payload.setup.specimenLabel.replace(/[^a-zA-Z0-9_-]+/g, '-');
    a.href = url;
    a.download = `modmount-v02-${payload.selectedVariant.id}-${safeSpec}.json`;
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    setTimeout(() => URL.revokeObjectURL(url), 1500);
    els.saveFeedback.textContent = `Exported ${a.download}.`;
  } catch (err) {
    els.saveFeedback.textContent = `JSON export failed: ${err && err.message ? err.message : err}`;
  }
});

els.clearScopeBtn.addEventListener('click', () => {
  const snap = controller.getSnapshot();
  const ok = window.confirm(
    `Clear saved bench results for "${snap.kinematics.variant.title}" (${snap.specimenLabel} / ${snap.materialLot})? Other specimens and variants stay intact.`
  );
  if (!ok) return;
  lastSyncedStepKey = '';
  controller.resetCurrentScopeRecords();
  els.saveFeedback.textContent = 'Reset current specimen/variant observations to Not tested.';
});

// Animation loop for timeline playback (strictly visual — never alters observed results)
let prevTs = 0;
function tickAnimation(ts) {
  requestAnimationFrame(tickAnimation);
  const dt = prevTs ? Math.min(0.08, (ts - prevTs) / 1000) : 0.016;
  prevTs = ts;
  const snap = controller.getSnapshot();
  if (snap.isPlaying && !snap.reducedMotion) {
    const nextT = snap.timelineT + dt * 0.14;
    if (nextT >= 1.0) {
      controller.setTimelineProgress(1.0);
      controller.setPlaying(false);
    } else {
      controller.setTimelineProgress(nextT);
    }
  }
}
requestAnimationFrame(tickAnimation);

// Load canonical `part-ids.json` manifest
(async function init() {
  renderUI(controller.getSnapshot());
  try {
    const resp = await fetch(`${assetBase}/part-ids.json`);
    if (!resp.ok) throw new Error(`HTTP ${resp.status}`);
    const manifest = await resp.json();
    lastSyncedStepKey = '';
    controller.setManifest(manifest);
  } catch (err) {
    els.meshErrorBanner.hidden = false;
    els.meshErrorBanner.textContent = `Could not load part-ids.json (${err.message || err}); SHA-256 manifest fields unavailable.`;
  }
})();
