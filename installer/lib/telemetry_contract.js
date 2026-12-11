// SPDX-License-Identifier: MIT
/**
 * Explicit developer dashboard telemetry contract separating live serial, stale,
 * disconnected, and distinctly labeled simulated feeds. Missing fields stay null.
 */

export const STALE_AFTER_MS = 6000;
export const DISCONNECT_AFTER_MS = 15000;
export const DIAG_MAX_MS = 5000;
export const DIAG_MAX_BYTES = 4096;

export function createEmptyTelemetryState(source = 'none') {
  return {
    source, // 'none' | 'serial-live' | 'simulated'
    isSimulated: source === 'simulated',
    connectionState: 'disconnected', // 'live' | 'stale' | 'disconnected'
    receivedAtMs: null,
    lastSeenMs: null,
    boardId: null,
    revision: null,
    installedVersion: null,
    availableVersion: null,
    expectedVersion: null,
    provenance: null,
    capabilities: {
      dualSlotOta: null,
      bootloaderRollback: null,
      wifi: null,
      usbRoute: null,
    },
    rssi: null,
    reconnectCount: null,
    freeHeap: null,
    uptimeSec: null,
    fps: null,
    errorCount: null,
    ota: {
      stage: 'idle',
      bytes: null,
      totalBytes: null,
      percent: null,
      throughputBps: null,
      integrityVerified: false,
      rebooted: false,
      expectedVersionAck: false,
      rollbackState: 'none',
      error: null,
    },
    remoteTelemetryAvailable: false,
    remoteStatusNote: 'No authenticated remote fleet endpoint enrolled; local USB serial only.',
  };
}

export function parseTelemetryLine(line) {
  if (typeof line !== 'string' || !line.trim()) {
    return null;
  }
  const kv = {};
  for (const tok of line.trim().split(/\s+/)) {
    const idx = tok.indexOf('=');
    if (idx > 0) {
      kv[tok.slice(0, idx)] = tok.slice(idx + 1);
    }
  }
  if (!kv.version && !kv.ota_stage && !kv.board && !kv.target) {
    return null;
  }
  const intOrNull = (val) => {
    if (val === undefined) return null;
    const n = Number.parseInt(val, 10);
    return Number.isFinite(n) ? n : null;
  };
  const errSum = ['touch_errs', 'touchErrors', 'disp_errs', 'knob_errs', 'ota_errs']
    .map((k) => intOrNull(kv[k]))
    .filter((v) => v !== null);

  return {
    boardId: kv.board || kv.target || null,
    installedVersion: kv.version || null,
    expectedVersion: kv.expected_ver || null,
    rssi: intOrNull(kv.rssi),
    reconnectCount: intOrNull(kv.reconn ?? kv.wifi_reconn),
    freeHeap: intOrNull(kv.free_heap),
    uptimeSec: intOrNull(kv.uptime_s),
    fps: intOrNull(kv.fps),
    errorCount: errSum.length ? errSum.reduce((a, b) => a + b, 0) : null,
    otaStage: kv.ota_stage || null,
    otaBytes: intOrNull(kv.ota_bytes),
    otaTotal: intOrNull(kv.ota_total),
    otaIntegrity: kv.ota_sha === '1' ? true : (kv.ota_sha === '0' ? false : null),
    otaRollback: kv.rollback || null,
    otaError: kv.ota_err || null,
  };
}

export class TelemetryStore {
  constructor() {
    this.state = createEmptyTelemetryState('none');
    this.listeners = new Set();
  }

  subscribe(fn) {
    this.listeners.add(fn);
    return () => this.listeners.delete(fn);
  }

  _emit() {
    for (const fn of this.listeners) {
      fn(this.snapshot());
    }
  }

  snapshot() {
    return structuredClone(this.state);
  }

  applySample(patch, { source = 'serial-live', nowMs = Date.now() } = {}) {
    if (source !== 'serial-live' && source !== 'simulated') {
      throw new Error(`Invalid telemetry source: ${source}`);
    }
    const prevSource = this.state.source;
    if (prevSource !== source) {
      const next = createEmptyTelemetryState(source);
      this.state = next;
    }
    this.state.source = source;
    this.state.isSimulated = source === 'simulated';
    this.state.connectionState = 'live';
    this.state.receivedAtMs = nowMs;
    this.state.lastSeenMs = nowMs;

    for (const key of ['boardId', 'revision', 'installedVersion', 'availableVersion', 'expectedVersion', 'provenance', 'rssi', 'reconnectCount', 'freeHeap', 'uptimeSec', 'fps', 'errorCount']) {
      if (patch[key] !== undefined) {
        this.state[key] = patch[key];
      }
    }
    if (patch.capabilities) {
      Object.assign(this.state.capabilities, patch.capabilities);
    }
    if (patch.ota) {
      Object.assign(this.state.ota, patch.ota);
      if (Number.isFinite(this.state.ota.bytes) && Number.isFinite(this.state.ota.totalBytes) && this.state.ota.totalBytes > 0) {
        this.state.ota.percent = Math.min(100, Math.round((this.state.ota.bytes / this.state.ota.totalBytes) * 100));
      }
    }
    this._emit();
  }

  refreshFreshness(nowMs = Date.now()) {
    if (this.state.lastSeenMs === null) {
      return this.state.connectionState;
    }
    const age = nowMs - this.state.lastSeenMs;
    let nextState = 'live';
    if (age >= DISCONNECT_AFTER_MS) {
      nextState = 'disconnected';
    } else if (age >= STALE_AFTER_MS) {
      nextState = 'stale';
    }
    if (nextState !== this.state.connectionState) {
      this.state.connectionState = nextState;
      this._emit();
    }
    return this.state.connectionState;
  }

  markDisconnected(nowMs = Date.now()) {
    this.state.connectionState = 'disconnected';
    if (this.state.receivedAtMs === null) {
      this.state.receivedAtMs = nowMs;
    }
    this._emit();
  }
}

export class BoundedDiagnosticRunner {
  constructor({ maxMs = DIAG_MAX_MS, maxBytes = DIAG_MAX_BYTES } = {}) {
    this.maxMs = Math.min(DIAG_MAX_MS, maxMs);
    this.maxBytes = Math.min(DIAG_MAX_BYTES, maxBytes);
    this.running = false;
  }

  async run({ sendPing, nowFn = () => Date.now() }) {
    if (this.running) {
      throw new Error('Bounded diagnostic already in progress');
    }
    this.running = true;
    const t0 = nowFn();
    let bytesTransferred = 0;
    let samples = 0;
    const latenciesMs = [];
    try {
      while (nowFn() - t0 < this.maxMs && bytesTransferred + 64 <= this.maxBytes && samples < 16) {
        const s0 = nowFn();
        const res = await sendPing();
        const s1 = nowFn();
        bytesTransferred += Number(res?.bytes || 64);
        samples += 1;
        latenciesMs.push(Math.max(0, s1 - s0));
      }
      const elapsedMs = Math.max(1, nowFn() - t0);
      return {
        completed: true,
        samples,
        bytesTransferred,
        elapsedMs,
        throughputBps: Math.round((bytesTransferred * 1000) / elapsedMs),
        maxLatencyMs: latenciesMs.length ? Math.max(...latenciesMs) : null,
      };
    } finally {
      this.running = false;
    }
  }
}
