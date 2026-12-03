// SPDX-License-Identifier: MIT
import createVibesModule from './wasm/vibes_sim.js';

const Module = await createVibesModule();
if (!Module._vibes_init(400, 300)) {
  throw new Error('Failed to initialize Vibes WASM core');
}

Module._vibes_clock(Math.floor(performance.now()));

const catalog = JSON.parse(Module.UTF8ToString(Module._vibes_catalog_json()));
const W = Module._vibes_width();
const H = Module._vibes_height();

const canvas = document.getElementById('rlcd-canvas');
const ctx = canvas.getContext('2d');
const imageData = ctx.createImageData(W, H);

const sceneSelect = document.getElementById('scene-select');
const algoSelect = document.getElementById('algo-select');
const paramsContainer = document.getElementById('params-container');
const contactGrid = document.getElementById('contact-grid');
const infoDialog = document.getElementById('info-dialog');
const reducedMotionQuery = window.matchMedia('(prefers-reduced-motion: reduce)');

// Respect prefers-reduced-motion on startup: pause motion cleanly without autoplay.
let userSetMotion = false;
if (reducedMotionQuery.matches) {
  Module._vibes_set_playing(0);
}
// Start in Live mode on desktop/browser so motion is immediately observable when motion is allowed,
// while keeping Browse mode one click away (or toggled cleanly).
Module._vibes_set_mode(1);

function getState() {
  return JSON.parse(Module.UTF8ToString(Module._vibes_state_json()));
}

function getInfoPages(maxCols = 42, maxRows = 10) {
  return JSON.parse(Module.UTF8ToString(Module._vibes_info_pages_json(maxCols, maxRows)));
}

function paintCanvas() {
  const ptr = Module._vibes_rgba_ptr();
  if (!ptr) return;
  const bytes = Module.HEAPU8.subarray(ptr, ptr + W * H * 4);
  imageData.data.set(bytes);
  ctx.putImageData(imageData, 0, 0);
  Module._vibes_present(Math.floor(performance.now()));
}

let lastParamScene = -1;
function renderControls(state) {
  sceneSelect.value = String(state.sceneIndex);
  algoSelect.value = String(state.algoIndex);

  document.querySelectorAll('[data-mode]').forEach((btn) => {
    const active = btn.dataset.mode === state.mode && !state.menuOpen;
    btn.classList.toggle('active-mode', active);
    btn.setAttribute('aria-pressed', String(active));
  });

  const playBtn = document.getElementById('btn-play');
  playBtn.textContent = state.playing ? 'Pause' : 'Play';
  playBtn.setAttribute('aria-pressed', String(state.playing));

  const ovBtn = document.getElementById('btn-overlays');
  ovBtn.textContent = state.overlayVisible ? 'Hide Overlays (Perf)' : 'Show Overlays';
  ovBtn.setAttribute('aria-pressed', String(!state.overlayVisible));

  const menuBtn = document.getElementById('btn-menu');
  menuBtn.setAttribute('aria-pressed', String(state.menuOpen));

  if (lastParamScene !== state.sceneIndex || paramsContainer.children.length !== state.params.length) {
    lastParamScene = state.sceneIndex;
    paramsContainer.replaceChildren();
    state.params.forEach((p, idx) => {
      const wrap = document.createElement('div');
      wrap.className = 'param-item';
      const head = document.createElement('div');
      head.className = 'param-head';
      const label = document.createElement('label');
      label.setAttribute('for', `param-range-${idx}`);
      label.textContent = `${p.label} [${p.min}..${p.max}]`;
      const valOut = document.createElement('span');
      valOut.id = `param-val-${idx}`;
      valOut.textContent = String(p.val);
      head.append(label, valOut);

      const input = document.createElement('input');
      input.type = 'range';
      input.id = `param-range-${idx}`;
      input.min = String(p.min);
      input.max = String(p.max);
      input.value = String(p.val);
      input.addEventListener('input', () => {
        const v = parseInt(input.value, 10);
        valOut.textContent = String(v);
        Module._vibes_select_param(idx);
        Module._vibes_set_param(idx, v);
        syncUI();
      });

      wrap.append(head, input);
      paramsContainer.append(wrap);
    });
  } else {
    state.params.forEach((p, idx) => {
      const input = document.getElementById(`param-range-${idx}`);
      const valOut = document.getElementById(`param-val-${idx}`);
      if (input && document.activeElement !== input) input.value = String(p.val);
      if (valOut) valOut.textContent = String(p.val);
    });
  }

  const sceneMeta = catalog.scenes[state.sceneIndex];
  const kernelMeta = catalog.kernels[state.algoIndex];
  document.getElementById('summary-title').textContent = `${sceneMeta.name} (${sceneMeta.shortName})`;
  document.getElementById('summary-family').textContent =
    `${sceneMeta.family} · Dither: ${kernelMeta.name} · Screen simulation`;
  document.getElementById('summary-mech').textContent = sceneMeta.mechanism;
  document.getElementById('summary-note').textContent = sceneMeta.teachingNote;
  document.getElementById('summary-credit').textContent =
    `Technique: ${sceneMeta.histCredit} | Dither: ${kernelMeta.histCredit} | ${kernelMeta.implLicense}`;
  document.getElementById('summary-vibes-link').href = sceneMeta.vibesLink;

  document.querySelectorAll('.contact-tile').forEach((tile, idx) => {
    tile.setAttribute('aria-current', idx === state.sceneIndex ? 'true' : 'false');
  });
}

function renderInfoDialog(state) {
  const sceneMeta = catalog.scenes[state.sceneIndex];
  const kernelMeta = catalog.kernels[state.algoIndex];
  const pages = getInfoPages(31, 10);
  const pgIdx = Math.min(state.infoPage, Math.max(0, pages.length - 1));
  document.getElementById('info-page-badge').textContent =
    `PAGE ${pgIdx + 1} / ${pages.length}`;
  document.getElementById('info-family').textContent =
    `${sceneMeta.family} · ${sceneMeta.shortName} + ${kernelMeta.name}`;
  document.getElementById('info-dialog-title').textContent =
    `${sceneMeta.name} — Offline Credits & Sources`;
  document.getElementById('info-firmware-page').textContent = (pages[pgIdx] || []).join('\n');

  const rich = document.getElementById('info-rich-details');
  rich.replaceChildren();

  const addSection = (heading, text) => {
    const h = document.createElement('h3');
    h.textContent = heading;
    const p = document.createElement('p');
    p.textContent = text;
    rich.append(h, p);
  };
  addSection('Mechanism', sceneMeta.mechanism);
  addSection('Teaching Approximation / Scope', sceneMeta.teachingNote);
  addSection('Historical Contribution (Technique)', sceneMeta.histCredit);
  addSection('Algorithm Reference (Technique)', sceneMeta.algoRef);
  addSection('Implementation & License (Technique)', sceneMeta.implLicense);

  const srcHeading = document.createElement('h3');
  srcHeading.textContent = 'Primary Sources & Vibes Reference (Technique)';
  const ul = document.createElement('ul');
  sceneMeta.sources.forEach((src) => {
    const li = document.createElement('li');
    const code = document.createElement('code');
    code.textContent = src.shortId;
    const a = document.createElement('a');
    a.href = src.url;
    a.target = '_blank';
    a.rel = 'noopener noreferrer';
    a.textContent = `${src.title} (${src.role}) ↗`;
    li.append(code, ' — ', a);
    ul.append(li);
  });
  const vLi = document.createElement('li');
  const vA = document.createElement('a');
  vA.href = sceneMeta.vibesLink;
  vA.target = '_blank';
  vA.rel = 'noopener noreferrer';
  vA.textContent = `The Vibes Are People deep link (${sceneMeta.name}) ↗`;
  vLi.append(vA);
  ul.append(vLi);
  rich.append(srcHeading, ul);

  addSection(`Dither / Tone Algorithm: ${kernelMeta.name}`, kernelMeta.mechanism);
  addSection('Historical Contribution (Dither)', kernelMeta.histCredit);
  addSection('Algorithm Reference (Dither)', kernelMeta.algoRef);
  addSection('Implementation & License (Dither)', kernelMeta.implLicense);

  const kSrcHeading = document.createElement('h3');
  kSrcHeading.textContent = 'Primary Sources (Dither Algorithm)';
  const kUl = document.createElement('ul');
  kernelMeta.sources.forEach((src) => {
    const li = document.createElement('li');
    const code = document.createElement('code');
    code.textContent = src.shortId;
    const a = document.createElement('a');
    a.href = src.url;
    a.target = '_blank';
    a.rel = 'noopener noreferrer';
    a.textContent = `${src.title} (${src.role}) ↗`;
    li.append(code, ' — ', a);
    kUl.append(li);
  });
  if (kernelMeta.vibesLink) {
    const kvLi = document.createElement('li');
    const kvA = document.createElement('a');
    kvA.href = kernelMeta.vibesLink;
    kvA.target = '_blank';
    kvA.rel = 'noopener noreferrer';
    kvA.textContent = `The Vibes Are People reference (${kernelMeta.name}) ↗`;
    kvLi.append(kvA);
    kUl.append(kvLi);
  }
  rich.append(kSrcHeading, kUl);
}

function syncUI() {
  paintCanvas();
  const state = getState();
  renderControls(state);
  if (infoDialog.open) {
    renderInfoDialog(state);
  }
}

// Populate selectors
catalog.scenes.forEach((s) => {
  const opt = document.createElement('option');
  opt.value = String(s.index);
  opt.textContent = `${s.index + 1}. ${s.name} (${s.shortName})`;
  sceneSelect.append(opt);
});
catalog.kernels.forEach((k) => {
  const opt = document.createElement('option');
  opt.value = String(k.index);
  opt.textContent = `${k.index + 1}. ${k.name}`;
  algoSelect.append(opt);
});

// Build contact sheet using the real WASM core (temporarily stepping snapshots without altering live state)
function buildContactSheet() {
  const saved = getState();
  contactGrid.replaceChildren();
  catalog.scenes.forEach((s) => {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'contact-tile';
    btn.dataset.sceneIndex = String(s.index);
    const thumb = document.createElement('canvas');
    thumb.width = W;
    thumb.height = H;
    const tCtx = thumb.getContext('2d');
    const tImg = tCtx.createImageData(W, H);

    Module._vibes_set_mode(1);
    Module._vibes_select_scene(s.index);
    Module._vibes_set_overlay(0);
    Module._vibes_step(40);
    const ptr = Module._vibes_rgba_ptr();
    tImg.data.set(Module.HEAPU8.subarray(ptr, ptr + W * H * 4));
    tCtx.putImageData(tImg, 0, 0);

    const strong = document.createElement('strong');
    strong.textContent = `${s.index + 1}. ${s.name}`;
    const span = document.createElement('span');
    span.textContent = s.family;
    btn.append(thumb, strong, span);
    btn.addEventListener('click', () => {
      Module._vibes_select_scene(s.index);
      Module._vibes_set_mode(1);
      syncUI();
    });
    contactGrid.append(btn);
  });

  // Restore exact live state
  Module._vibes_select_scene(saved.sceneIndex);
  Module._vibes_select_algo(saved.algoIndex);
  saved.params.forEach((p, i) => Module._vibes_set_param(i, p.val));
  Module._vibes_set_overlay(saved.overlayVisible ? 1 : 0);
  Module._vibes_set_playing(saved.playing ? 1 : 0);
  const modeCode = { browse: 0, live: 1, parameter: 2, info: 3 }[saved.mode] ?? 1;
  Module._vibes_set_mode(modeCode);
  if (saved.menuOpen) Module._vibes_menu_open(1);
  syncUI();
}

// Event bindings
sceneSelect.addEventListener('change', () => {
  Module._vibes_select_scene(parseInt(sceneSelect.value, 10));
  if (getState().mode === 'browse') Module._vibes_set_mode(1);
  syncUI();
});
algoSelect.addEventListener('change', () => {
  Module._vibes_select_algo(parseInt(algoSelect.value, 10));
  syncUI();
});
document.getElementById('btn-prev-scene').addEventListener('click', () => {
  const st = getState();
  Module._vibes_select_scene((st.sceneIndex + catalog.scenes.length - 1) % catalog.scenes.length);
  syncUI();
});
document.getElementById('btn-next-scene').addEventListener('click', () => {
  const st = getState();
  Module._vibes_select_scene((st.sceneIndex + 1) % catalog.scenes.length);
  syncUI();
});
document.querySelectorAll('[data-mode]').forEach((btn) => {
  btn.addEventListener('click', () => {
    const code = { browse: 0, live: 1, parameter: 2 }[btn.dataset.mode];
    if (code !== undefined) {
      Module._vibes_menu_open(0);
      Module._vibes_set_mode(code);
      syncUI();
    }
  });
});

function openCreditsModal() {
  Module._vibes_open_info();
  syncUI();
  renderInfoDialog(getState());
  if (!infoDialog.open) infoDialog.showModal();
}

document.getElementById('btn-info').addEventListener('click', openCreditsModal);
document.getElementById('btn-open-credits').addEventListener('click', openCreditsModal);
document.getElementById('btn-info-prev').addEventListener('click', () => {
  Module._vibes_info_page(-1);
  syncUI();
});
document.getElementById('btn-info-next').addEventListener('click', () => {
  Module._vibes_info_page(1);
  syncUI();
});
document.getElementById('btn-info-close').addEventListener('click', () => {
  if (infoDialog.open) infoDialog.close();
  Module._vibes_return_back();
  syncUI();
});
infoDialog.addEventListener('cancel', () => {
  Module._vibes_return_back();
  syncUI();
});

document.getElementById('btn-menu').addEventListener('click', () => {
  const st = getState();
  Module._vibes_menu_open(st.menuOpen ? 0 : 1);
  syncUI();
});
document.getElementById('btn-return').addEventListener('click', () => {
  if (infoDialog.open) infoDialog.close();
  Module._vibes_return_back();
  syncUI();
});
document.getElementById('btn-play').addEventListener('click', () => {
  userSetMotion = true;
  const st = getState();
  Module._vibes_set_playing(st.playing ? 0 : 1);
  syncUI();
});
document.getElementById('btn-overlays').addEventListener('click', () => {
  const st = getState();
  Module._vibes_set_overlay(st.overlayVisible ? 0 : 1);
  syncUI();
});
document.getElementById('btn-random').addEventListener('click', () => {
  Module._vibes_randomize();
  syncUI();
});
document.getElementById('btn-key-short').addEventListener('click', () => {
  Module._vibes_key_event(0);
  syncUI();
});
document.getElementById('btn-key-hold').addEventListener('click', () => {
  Module._vibes_key_event(1);
  syncUI();
});
document.getElementById('btn-refresh-sheet').addEventListener('click', buildContactSheet);

// Reduced-motion listener
reducedMotionQuery.addEventListener?.('change', () => {
  if (!userSetMotion) {
    Module._vibes_set_playing(reducedMotionQuery.matches ? 0 : 1);
    syncUI();
  }
});

// Safe global keyboard handler: NEVER steal Arrow/Space from focused controls.
document.addEventListener('keydown', (e) => {
  if (e.key === 'Escape') {
    if (infoDialog.open) {
      infoDialog.close();
      Module._vibes_return_back();
      syncUI();
    } else {
      Module._vibes_return_back();
      syncUI();
    }
    return;
  }

  const active = document.activeElement;
  if (active && active.closest('input, select, textarea, button, a, [role="slider"]')) {
    return;
  }

  const st = getState();
  if (e.key === 'ArrowRight') {
    e.preventDefault();
    if (st.mode === 'info') Module._vibes_info_page(1);
    else Module._vibes_select_scene((st.sceneIndex + 1) % catalog.scenes.length);
    syncUI();
  } else if (e.key === 'ArrowLeft') {
    e.preventDefault();
    if (st.mode === 'info') Module._vibes_info_page(-1);
    else Module._vibes_select_scene((st.sceneIndex + catalog.scenes.length - 1) % catalog.scenes.length);
    syncUI();
  } else if (e.key === 'ArrowUp') {
    e.preventDefault();
    Module._vibes_select_algo((st.algoIndex + catalog.kernels.length - 1) % catalog.kernels.length);
    syncUI();
  } else if (e.key === 'ArrowDown') {
    e.preventDefault();
    Module._vibes_select_algo((st.algoIndex + 1) % catalog.kernels.length);
    syncUI();
  } else if (e.key === ' ') {
    e.preventDefault();
    userSetMotion = true;
    Module._vibes_set_playing(st.playing ? 0 : 1);
    syncUI();
  } else if (e.key === 'i' || e.key === 'I') {
    e.preventDefault();
    openCreditsModal();
  } else if (e.key === 'h' || e.key === 'H') {
    e.preventDefault();
    Module._vibes_set_overlay(st.overlayVisible ? 0 : 1);
    syncUI();
  } else if (e.key === 'm' || e.key === 'M') {
    e.preventDefault();
    Module._vibes_menu_open(st.menuOpen ? 0 : 1);
    syncUI();
  }
});

// Initialize sheet and start animation loop
buildContactSheet();
syncUI();

// Accumulate elapsed time across requestAnimationFrame callbacks. Resetting the
// clock on every 60/120 Hz callback would never reach the 30 Hz step threshold.
let lastTick = performance.now();
let lastIdlePaint = lastTick;
let lastRaf = lastTick;
let accumulatedMs = 0;
function tick(now) {
  accumulatedMs += Math.max(0, now - lastRaf);
  lastRaf = now;
  Module._vibes_clock(Math.floor(now));
  if (!document.hidden) {
    const st = getState();
    const active = st.playing && !infoDialog.open && !st.menuOpen &&
                   (st.mode === 'live' || st.mode === 'parameter');
    if (active && accumulatedMs >= 1000 / 30) {
      const dt = Math.min(200, Math.max(0, Math.round(now - lastTick)));
      lastTick = now;
      accumulatedMs %= 1000 / 30;
      Module._vibes_step(dt);
      paintCanvas();
      lastIdlePaint = now;
    } else if (!active) {
      lastTick = now;
      accumulatedMs = 0;
      if (now - lastIdlePaint >= 250) {
        Module._vibes_render_now();
        paintCanvas();
        lastIdlePaint = now;
      }
    }
  } else {
    lastTick = now;
    accumulatedMs = 0;
  }
  requestAnimationFrame(tick);
}
document.addEventListener('visibilitychange', () => {
  lastTick = lastRaf = performance.now();
  accumulatedMs = 0;
  Module._vibes_clock(Math.floor(lastTick));
  if (!document.hidden) {
    Module._vibes_render_now();
    paintCanvas();
  }
});
requestAnimationFrame(tick);

window.__VIBES_VIEWER__ = {
  getState,
  getCatalog: () => catalog,
  getInfoPages,
  stepManual: (ms) => {
    Module._vibes_step(ms);
    syncUI();
  },
  getPixelHash: () => {
    const ptr = Module._vibes_rgba_ptr();
    const bytes = Module.HEAPU8.subarray(ptr, ptr + W * H * 4);
    let h = 2166136261;
    for (let i = 0; i < bytes.length; i += 4) {
      h ^= bytes[i];
      h = Math.imul(h, 16777619) >>> 0;
    }
    return h;
  },
  selectScene: (idx) => { Module._vibes_select_scene(idx); syncUI(); },
  selectAlgo: (idx) => { Module._vibes_select_algo(idx); syncUI(); },
  setParam: (idx, v) => { Module._vibes_set_param(idx, v); syncUI(); },
  menuActivate: (idx) => { Module._vibes_menu_activate(idx); syncUI(); },
};
