// SPDX-License-Identifier: MIT
// Device renderer adapter for Waveshare ESP32-S3-LCD-1.47B.
// Bridges the Emscripten-compiled canonical C++ Scene.h / AppMenuController /
// ButtonDebouncer module (./wasm/ws147b_sim.js) to the shared Three.js viewer.

import initWs147bWasm from './wasm/ws147b_sim.js';

export const TOUR_STEPS = [
  {
    title: 'Animatronic Eyes 1 · Curious',
    caption: 'Curious eyes with the app status overlay.',
    durationMs: 2800,
    enter: (api) => {
      api.shortcutPersona(1);
      api.setImu(true, 0, 0);
    },
  },
  {
    title: 'Animatronic Eyes 1 · Cheeky',
    caption: 'Cheeky eyes, autonomous gaze and blinks.',
    durationMs: 2400,
    enter: (api) => {
      api.shortcutPersona(3);
    },
  },
  {
    title: 'Common Menu · Single-Button BOOT',
    caption: 'Hold BOOT for the Common Menu.',
    durationMs: 2600,
    enter: (api) => {
      api.shortcutAction('openMenu');
    },
  },
  {
    title: 'Animatronic Eyes 2 · Doodle',
    caption: 'Animatronic Eyes 2.',
    durationMs: 2600,
    enter: (api) => {
      api.shortcutApp(1);
    },
  },
  {
    title: 'Gravity Water · Simulated Tilt & Shake',
    caption: 'Gravity Water responds to simulated tilt and shake.',
    durationMs: 3200,
    enter: (api) => {
      api.shortcutApp(2);
      api.setImu(true, 0.55, 0.48);
      api.triggerShake();
    },
  },
  {
    title: 'Orange Face · IMU Gaze & Smile',
    caption: 'Orange Face responds to simulated tilt.',
    durationMs: 2500,
    enter: (api) => {
      api.shortcutApp(3);
      api.setImu(true, -0.35, 0.25);
      api.shortcutAction('tickle');
    },
  },
  {
    title: 'Nesso Face · Distinct Reactions',
    caption: 'Nesso Face responds to simulated motion.',
    durationMs: 2400,
    enter: (api) => {
      api.shortcutApp(4);
      api.setImu(true, 0.0, 0.2);
      api.shortcutAction('tickle');
    },
  },
  {
    title: 'Hello / Hardware Diagnostic',
    caption: 'Screen pattern and simulated sensor readouts.',
    durationMs: 2800,
    enter: (api) => {
      api.shortcutApp(5);
      api.setImu(true, 0.12, -0.08);
    },
  },
];

const ACTION_CODES = {
  openMenu: 0,
  nextItem: 1,
  prevItem: 2,
  selectFocused: 3,
  back: 4,
  togglePerformance: 5,
  toggleOrientation: 6,
  cycleImuAxis: 7,
  poke: 8,
  tickle: 9,
  closeToPlay: 10,
};

export async function createDeviceAdapter({ wasmUrl } = {}) {
  const locateOpts = wasmUrl
    ? { locateFile: (path) => (path.endsWith('.wasm') ? wasmUrl : path) }
    : undefined;
  const wasm = await initWs147bWasm(locateOpts);

  wasm._sim_init(0);
  const width = wasm._sim_width();
  const height = wasm._sim_height();
  const byteLength = width * height * 4;
  const catalog = JSON.parse(wasm.UTF8ToString(wasm._sim_catalog_json()));

  function readRgbaSlice() {
    const ptr = wasm._sim_rgba_ptr();
    // Always read wasm.HEAPU8 fresh after WASM calls in case ALLOW_MEMORY_GROWTH resized the buffer.
    return new Uint8Array(wasm.HEAPU8.buffer, ptr, byteLength);
  }

  function readState() {
    return JSON.parse(wasm.UTF8ToString(wasm._sim_state_json()));
  }

  return {
    kind: 'wasm-canonical-scene',
    width,
    height,
    catalog,
    tourSteps: TOUR_STEPS,

    init(bootHeldAtReset = false) {
      wasm._sim_init(bootHeldAtReset ? 1 : 0);
      return readState();
    },

    resetHardware(bootHeldAtReset = false) {
      wasm._sim_reset_hardware(bootHeldAtReset ? 1 : 0);
      return readState();
    },

    setBootPressed(pressed) {
      wasm._sim_set_boot_pressed(pressed ? 1 : 0);
    },

    injectTap() {
      wasm._sim_inject_tap();
    },

    injectHold() {
      wasm._sim_inject_hold();
    },

    step(deltaMs) {
      const eventMask = wasm._sim_step(Math.max(0, Math.round(deltaMs)));
      return {
        eventMask,
        shortFired: (eventMask & 1) !== 0,
        longFired: (eventMask & 2) !== 0,
        state: readState(),
      };
    },

    renderNow() {
      wasm._sim_render_now();
      return readState();
    },

    setImu(online, tiltX, tiltY) {
      wasm._sim_set_imu(online ? 1 : 0, Number(tiltX) || 0, Number(tiltY) || 0);
      return readState();
    },

    triggerShake() {
      wasm._sim_trigger_shake();
      return readState();
    },

    shortcutApp(appId) {
      wasm._sim_shortcut_app(Number(appId));
      return readState();
    },

    shortcutPersona(personaId) {
      wasm._sim_shortcut_persona(Number(personaId));
      return readState();
    },

    shortcutAction(nameOrCode) {
      const code = typeof nameOrCode === 'number' ? nameOrCode : ACTION_CODES[nameOrCode];
      if (typeof code === 'number') {
        wasm._sim_shortcut_action(code);
      }
      return readState();
    },

    getRgbaView() {
      return readRgbaSlice();
    },

    getState() {
      return readState();
    },
  };
}
