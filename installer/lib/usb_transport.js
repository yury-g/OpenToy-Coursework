// SPDX-License-Identifier: MIT
/**
 * Web Serial transport + deterministic FakeUsbTransport for automated browser/CI testing.
 * Never infers board revision from USB VID/PID alone; keeps Wi-Fi provisioning transient.
 */

import { evaluateInstallGate, evaluatePostBootVersion } from './manifest_policy.js';

export function checkWebSerialSupport(nav = globalThis.navigator, loc = globalThis.location) {
  const isLocalhost = loc?.hostname === 'localhost' || loc?.hostname === '127.0.0.1';
  const secureOrigin = Boolean(globalThis.isSecureContext || loc?.protocol === 'https:' || isLocalhost);
  const hasSerial = Boolean(nav && 'serial' in nav && nav.serial && typeof nav.serial.requestPort === 'function');
  return {
    secureOrigin,
    webSerialAvailable: hasSerial,
    reason: !secureOrigin
      ? 'Web Serial requires top-level HTTPS'
      : hasSerial
        ? 'Web Serial API available'
        : 'Web Serial unsupported in this browser (use desktop Chrome/Edge over HTTPS)',
  };
}

export function parseIdentityFromSerialLine(line) {
  if (typeof line !== 'string' || !line.trim()) {
    return null;
  }
  const text = line.trim();
  const kv = {};
  for (const token of text.split(/\s+/)) {
    const eq = token.indexOf('=');
    if (eq > 0) {
      kv[token.slice(0, eq)] = token.slice(eq + 1);
    }
  }
  let boardId = null;
  let revision = null;
  let layoutId = null;
  let chip = null;
  let appSlotOffset = '0x10000';

  if (kv.target === 'waveshare-7-st7262-v12') {
    boardId = 'waveshare-7-v12';
    revision = 'V1.2 (SKU 27078)';
    chip = 'esp32s3';
    layoutId = 'huge_app_3m_installed';
  } else if (kv.board === 'waveshare_185c_v2') {
    boardId = 'waveshare-1.85c-rev2';
    revision = 'Rev 2';
    chip = 'esp32s3';
    layoutId = 'factory_3m_1slot';
  } else if (kv.board === 'nesso_n1') {
    boardId = 'arduino-nesso-n1';
    revision = 'TPX00227-rev1';
    chip = 'esp32c6';
    layoutId = kv.layout || 'app3M_fat9M_16MB';
  } else if (kv.board === 'waveshare_147b') {
    boardId = 'waveshare-1.47b';
    revision = 'B-variant';
    chip = 'esp32s3';
    layoutId = kv.layout || 'huge_app_3m_installed';
  }

  if (!boardId && !kv.version) {
    return null;
  }
  if (kv.slot) {
    appSlotOffset = kv.slot;
  }
  return {
    confirmed: Boolean(boardId && kv.version),
    boardId,
    revision,
    chip,
    layoutId,
    appSlotOffset,
    version: kv.version || null,
    rawKv: kv,
  };
}

export class WebSerialTransport {
  constructor({ serialApi = globalThis.navigator?.serial, onLine = null, onDisconnect = null } = {}) {
    this.serialApi = serialApi || null;
    this.onLine = onLine;
    this.onDisconnect = onDisconnect;
    this.port = null;
    this.reader = null;
    this.writer = null;
    this.connected = false;
    this.deviceIdentity = null;
    this._readLoopActive = false;
  }

  async connect({ baudRate = 115200 } = {}) {
    if (!this.serialApi || typeof this.serialApi.requestPort !== 'function') {
      throw new Error('Web Serial API is unavailable in this browser');
    }
    try {
      this.port = await this.serialApi.requestPort();
    } catch (err) {
      if (err?.name === 'NotFoundError' || err?.name === 'AbortError') {
        throw new Error('Serial port chooser canceled by user');
      }
      throw new Error(`Port selection failed: ${err?.message || String(err)}`);
    }
    await this.port.open({ baudRate });
    this.connected = true;
    this._startReader();
    const info = typeof this.port.getInfo === 'function' ? this.port.getInfo() : {};
    return { portInfo: info, connected: true };
  }

  async _startReader() {
    if (!this.port?.readable || this._readLoopActive) {
      return;
    }
    this._readLoopActive = true;
    const decoder = new TextDecoder();
    let buffer = '';
    try {
      this.reader = this.port.readable.getReader();
      while (this._readLoopActive) {
        const { value, done } = await this.reader.read();
        if (done) {
          break;
        }
        if (value) {
          buffer += decoder.decode(value, { stream: true });
          const parts = buffer.split(/\r?\n/);
          buffer = parts.pop() || '';
          for (const line of parts) {
            if (line.trim()) {
              const id = parseIdentityFromSerialLine(line);
              if (id && id.confirmed) {
                this.deviceIdentity = id;
              }
              if (this.onLine) {
                this.onLine(line);
              }
            }
          }
        }
      }
    } catch {
      // Disconnected or stream closed cleanly.
    } finally {
      this._readLoopActive = false;
      this.connected = false;
      try {
        this.reader?.releaseLock();
      } catch {
        // ignore
      }
      this.reader = null;
      if (this.onDisconnect) {
        this.onDisconnect();
      }
    }
  }

  async sendCommand(cmd) {
    if (!this.connected || !this.port?.writable) {
      throw new Error('Not connected to a serial device');
    }
    const writer = this.port.writable.getWriter();
    try {
      await writer.write(new TextEncoder().encode(`${cmd}\n`));
    } finally {
      writer.releaseLock();
    }
  }

  async identify({ timeoutMs = 2000 } = {}) {
    await this.sendCommand('?');
    const start = Date.now();
    while (Date.now() - start < timeoutMs) {
      if (this.deviceIdentity?.confirmed) {
        return this.deviceIdentity;
      }
      await new Promise((r) => setTimeout(r, 50));
    }
    return this.deviceIdentity || { confirmed: false, boardId: null, revision: null, layoutId: null };
  }

  async provisionWifi({ ssid, password }) {
    if (!ssid || typeof ssid !== 'string' || !ssid.trim()) {
      throw new Error('SSID is required for local Wi-Fi provisioning');
    }
    if (ssid.includes('\n') || ssid.includes('\r') || (password || '').includes('\n') || (password || '').includes('\r')) {
      throw new Error('Wi-Fi credentials cannot contain newlines');
    }
    // Credentials are transmitted transiently over local USB serial only and never stored in logs or Web Storage.
    await this.sendCommand(`OT_WIFI_SET ${ssid}\t${password || ''}`);
    return { sent: true, persistedInBrowser: false, persistedRemotely: false };
  }

  async disconnect() {
    this._readLoopActive = false;
    this.connected = false;
    try {
      await this.reader?.cancel();
    } catch {
      // ignore
    }
    try {
      await this.port?.close();
    } catch {
      // ignore
    }
    this.port = null;
  }
}

export class FakeUsbTransport {
  constructor(scenario = {}) {
    this.scenario = {
      webSerialSupported: true,
      chooserCanceled: false,
      disconnectAtByte: -1,
      chunkDelayMs: 0,
      readbackCorrupt: false,
      identity: {
        confirmed: true,
        boardId: 'arduino-nesso-n1',
        revision: 'TPX00227-rev1',
        chip: 'esp32c6',
        layoutId: 'app3M_fat9M_16MB',
        appSlotOffset: '0x10000',
        version: '2.3.0',
      },
      postBootTelemetry: {
        boardId: 'arduino-nesso-n1',
        version: '0.0.1-cifixture',
      },
      ...scenario,
    };
    this.connected = false;
    this.stages = {
      connected: false,
      identified: false,
      signatureVerified: false,
      transferComplete: false,
      readbackVerified: false,
      rebooted: false,
      runningVersionConfirmed: false,
    };
    this.wifiSentCount = 0;
  }

  async connect() {
    if (!this.scenario.webSerialSupported) {
      throw new Error('Web Serial API is unavailable in this browser');
    }
    if (this.scenario.chooserCanceled) {
      throw new Error('Serial port chooser canceled by user');
    }
    this.connected = true;
    this.stages.connected = true;
    return { connected: true, simulated: true };
  }

  async identify() {
    if (!this.connected) {
      throw new Error('Not connected');
    }
    this.stages.identified = Boolean(this.scenario.identity?.confirmed);
    return this.scenario.identity;
  }

  async runGatedInstall({ manifest, trustStore, artifactBytes, gateOptions = {}, onProgress = null }) {
    const gate = await evaluateInstallGate({
      manifest,
      trustStore,
      deviceIdentity: this.scenario.identity,
      artifactBytes,
      ...gateOptions,
    });
    if (!gate.allowed) {
      return { ok: false, gate, stages: { ...this.stages }, reasons: gate.reasons };
    }
    this.stages.signatureVerified = true;

    const total = artifactBytes.length;
    const chunkSize = 128;
    for (let off = 0; off < total; off += chunkSize) {
      if (!this.connected) {
        return { ok: false, stages: { ...this.stages }, reasons: ['Device disconnected'] };
      }
      if (this.scenario.disconnectAtByte >= 0 && off >= this.scenario.disconnectAtByte) {
        this.connected = false;
        return { ok: false, stages: { ...this.stages }, reasons: [`USB disconnect during transfer at byte ${off}`] };
      }
      if (this.scenario.chunkDelayMs > 0) {
        await new Promise((r) => setTimeout(r, this.scenario.chunkDelayMs));
      }
      if (onProgress) {
        onProgress({ bytes: Math.min(total, off + chunkSize), total });
      }
    }
    this.stages.transferComplete = true;

    if (this.scenario.readbackCorrupt) {
      return { ok: false, stages: { ...this.stages }, reasons: ['Readback digest mismatch after write'] };
    }
    this.stages.readbackVerified = true;
    this.stages.rebooted = true;

    const postBoot = evaluatePostBootVersion({
      expectedVersion: manifest.version,
      expectedBoardId: manifest.target.boardId,
      observedTelemetry: this.scenario.postBootTelemetry,
    });
    this.stages.runningVersionConfirmed = postBoot.confirmed;
    return {
      ok: postBoot.confirmed,
      gate,
      stages: { ...this.stages },
      postBoot,
      reasons: postBoot.confirmed ? [] : [postBoot.reason],
    };
  }

  async provisionWifi({ ssid, password }) {
    if (!this.connected) {
      throw new Error('Connect over USB before provisioning Wi-Fi');
    }
    if (!ssid || !ssid.trim()) {
      throw new Error('SSID required');
    }
    void password;
    this.wifiSentCount += 1;
    return { sent: true, persistedInBrowser: false, persistedRemotely: false };
  }

  async disconnect() {
    this.connected = false;
  }
}
