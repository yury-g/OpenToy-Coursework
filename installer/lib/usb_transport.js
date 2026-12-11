// SPDX-License-Identifier: MIT
/**
 * Web Serial read-only preflight + acknowledged transient Wi-Fi provisioning + deterministic FakeUsbTransport.
 * Never infers revision, chip, or partition layout from board names or USB VID/PID.
 */

import { evaluateInstallGate, evaluatePostBootVersion } from './manifest_policy.js';
import { EsptoolAppSlotAdapter } from './esptool_adapter.js';

const WIFI_REQ_BYTES = 4;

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

export function utf8ToBase64(text) {
  const bytes = new TextEncoder().encode(String(text || ''));
  let bin = '';
  for (let i = 0; i < bytes.length; i += 1) {
    bin += String.fromCharCode(bytes[i]);
  }
  if (typeof btoa === 'function') {
    return btoa(bin);
  }
  return Buffer.from(bytes).toString('base64');
}

function makeHexReqId() {
  if (globalThis.crypto?.getRandomValues) {
    const buf = new Uint8Array(WIFI_REQ_BYTES);
    globalThis.crypto.getRandomValues(buf);
    return Array.from(buf, (b) => b.toString(16).padStart(2, '0')).join('');
  }
  return Math.floor(Math.random() * 0xffffffff).toString(16).padStart(8, '0');
}

export function redactSerialLine(line, sensitiveValues = []) {
  if (typeof line !== 'string') {
    return '';
  }
  if (/\bOT_WIFI_SET\b/.test(line)) {
    return '[REDACTED_WIFI_COMMAND]';
  }
  let sanitized = line;
  for (const secret of sensitiveValues) {
    if (typeof secret === 'string' && secret.length >= 2 && sanitized.includes(secret)) {
      sanitized = sanitized.split(secret).join('[REDACTED]');
    }
  }
  return sanitized;
}

export function formatWifiProvisionCommand({ ssid, password = '', reqId = makeHexReqId() } = {}) {
  if (typeof ssid !== 'string' || !ssid.trim()) {
    throw new Error('SSID is required for local Wi-Fi provisioning');
  }
  for (let i = 0; i < ssid.length; i += 1) {
    const code = ssid.charCodeAt(i);
    if (code < 0x20 || code === 0x7f) {
      throw new Error('SSID cannot contain control characters or newlines');
    }
  }
  const passStr = typeof password === 'string' ? password : String(password || '');
  if (/[\r\n\0]/.test(passStr)) {
    throw new Error('Wi-Fi passphrase cannot contain CR, LF, or NUL bytes');
  }
  const ssidBytes = new TextEncoder().encode(ssid);
  const passBytes = new TextEncoder().encode(passStr);
  if (ssidBytes.length < 1 || ssidBytes.length > 32) {
    throw new Error('SSID UTF-8 length must be between 1 and 32 bytes');
  }
  if (passBytes.length > 63) {
    throw new Error('Wi-Fi passphrase UTF-8 length cannot exceed 63 bytes');
  }
  if (!/^[0-9a-f]{4,16}$/i.test(reqId)) {
    throw new Error('Invalid Wi-Fi request id format');
  }
  const cleanReqId = reqId.toLowerCase();
  const command = `OT_WIFI_SET ${cleanReqId} ${utf8ToBase64(ssid)} ${utf8ToBase64(passStr)}`;
  return { reqId: cleanReqId, command };
}

export function parseIdentityFromSerialLine(line, { observedAtMs = Date.now(), seq = 0 } = {}) {
  if (typeof line !== 'string' || !line.trim()) {
    return null;
  }
  const text = line.trim();
  const kv = {};
  for (const match of text.matchAll(/([A-Za-z0-9_]+)=(?:"([^"]*)"|(\S+))/g)) {
    kv[match[1]] = match[2] !== undefined ? match[2] : match[3];
  }

  let boardId = null;
  if (kv.target === 'waveshare-7-st7262-v12' || kv.board === 'waveshare_7_v12' || kv.board === 'waveshare-7-v12') {
    boardId = 'waveshare-7-v12';
  } else if (kv.board === 'waveshare_185c_v2' || kv.board === 'waveshare-1.85c-rev2') {
    boardId = 'waveshare-1.85c-rev2';
  } else if (kv.board === 'nesso_n1' || kv.board === 'arduino-nesso-n1') {
    boardId = 'arduino-nesso-n1';
  } else if (kv.board === 'waveshare_147b' || kv.board === 'waveshare-1.47b') {
    boardId = 'waveshare-1.47b';
  } else if (kv.board === 'waveshare-rlcd-4.2' || kv.board === 'waveshare_rlcd_42') {
    boardId = 'waveshare-rlcd-4.2';
  } else if (kv.board === 'waveshare-1.69-v21' || kv.board === 'waveshare_169_v21') {
    boardId = 'waveshare-1.69-v21';
  }

  if (!boardId && !kv.version) {
    return null;
  }

  // Never synthesize revision, chip, layoutId, or appSlotOffset from board names.
  const revision = kv.rev || null;
  const chip = kv.chip || null;
  const layoutId = kv.layout || null;
  const appSlotOffset = kv.slot || null;
  const version = kv.version || null;
  const dualSlotOta = kv.dual_ota === '1' ? true : (kv.dual_ota === '0' ? false : null);
  const inactiveSlotOffset = kv.inactive || null;
  const wifiSetupCapable = kv.wifi_opt_in === '0' || kv.wifi_opt_in === '1' || kv.wifi_setup === '1';
  const wifiWindowOpen = kv.wifi_opt_in === '1';
  const bootId = kv.boot_id || kv.uptime_s || null;
  const confirmed = Boolean(boardId && version);
  const layoutQualified = Boolean(boardId && version && revision && chip && layoutId && appSlotOffset);

  return {
    confirmed,
    layoutQualified,
    fresh: true,
    identitySource: 'live-serial-observed',
    observedAtMs,
    seq,
    boardId,
    revision,
    chip,
    layoutId,
    appSlotOffset,
    inactiveSlotOffset,
    dualSlotOta,
    wifiSetupCapable,
    wifiWindowOpen,
    bootId,
    version,
    rawKv: kv,
  };
}

export class WebSerialTransport {
  constructor({ serialApi = globalThis.navigator?.serial, onLine = null, onDisconnect = null } = {}) {
    this.serialApi = serialApi || null;
    this.onLine = onLine;
    this.onDisconnect = onDisconnect;
    this.capabilities = Object.freeze({
      flashWrite: true,
      readback: true,
      reboot: true,
      appSlotOnly: true,
      fullEraseForbidden: true,
      engine: 'esptool-js@0.7.1',
    });
    this.port = null;
    this.reader = null;
    this.connected = false;
    this.deviceIdentity = null;
    this._readLoopActive = false;
    this._suspendedForRom = false;
    this._readerDonePromise = Promise.resolve();
    this._rxSeq = 0;
    this._activeSensitive = [];
    this._lineWaiters = new Set();
    this._flashAdapter = null;
  }

  _resetSessionState(reasonMsg = 'Serial connection closed or reset') {
    this.deviceIdentity = null;
    this._activeSensitive = [];
    const waiters = Array.from(this._lineWaiters);
    this._lineWaiters.clear();
    for (const w of waiters) {
      w.reject(new Error(reasonMsg));
    }
  }

  _waitForLine(predicate, timeoutMs, timeoutMsg) {
    return new Promise((resolve, reject) => {
      if (!this.connected) {
        reject(new Error('Serial port disconnected'));
        return;
      }
      const entry = {
        predicate,
        resolve: (val) => {
          clearTimeout(timer);
          this._lineWaiters.delete(entry);
          resolve(val);
        },
        reject: (err) => {
          clearTimeout(timer);
          this._lineWaiters.delete(entry);
          reject(err);
        },
      };
      const timer = setTimeout(() => {
        this._lineWaiters.delete(entry);
        reject(new Error(timeoutMsg));
      }, timeoutMs);
      this._lineWaiters.add(entry);
    });
  }

  _ingestSerialLine(line) {
    this._rxSeq += 1;
    const seq = this._rxSeq;
    const id = parseIdentityFromSerialLine(line, { observedAtMs: Date.now(), seq });
    if (id && id.confirmed) {
      this.deviceIdentity = id;
    }

    const safeLine = redactSerialLine(line, this._activeSensitive);
    if (this.onLine) {
      this.onLine(safeLine);
    }

    // Never pass echoed OT_WIFI_SET lines to ACK waiters; only control responses.
    if (safeLine !== '[REDACTED_WIFI_COMMAND]') {
      for (const entry of Array.from(this._lineWaiters)) {
        try {
          if (entry.predicate(line.trim(), { seq, identity: id })) {
            entry.resolve({ line: line.trim(), seq, identity: id });
          }
        } catch (err) {
          entry.reject(err);
        }
      }
    }
  }

  async connect({ baudRate = 115200 } = {}) {
    if (!this.serialApi || typeof this.serialApi.requestPort !== 'function') {
      throw new Error('Web Serial API is unavailable in this browser');
    }
    this._resetSessionState('Reconnecting serial session');
    this._rxSeq = 0;
    try {
      this.port = await this.serialApi.requestPort();
    } catch (err) {
      if (err?.name === 'NotFoundError' || err?.name === 'AbortError') {
        throw new Error('Serial port chooser canceled by user');
      }
      throw new Error(`Port selection failed: ${err?.message || String(err)}`);
    }
    await this.port.open({ baudRate });
    this._suspendedForRom = false;
    this.connected = true;
    this._flashAdapter = null;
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
    this._readerDonePromise = (async () => {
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
                this._ingestSerialLine(line);
              }
            }
          }
        }
      } catch {
        // Disconnected or stream read failed.
      } finally {
        this._readLoopActive = false;
        try {
          this.reader?.releaseLock();
        } catch {
          // ignore
        }
        this.reader = null;
        if (!this._suspendedForRom) {
          this.connected = false;
          this._resetSessionState('USB serial disconnected or read stream closed');
          if (this.onDisconnect) {
            this.onDisconnect();
          }
        }
      }
    })();
  }

  async suspendForRom() {
    if (!this.port) {
      throw new Error('No open Web Serial port to suspend for ROM transition');
    }
    this._suspendedForRom = true;
    this._readLoopActive = false;
    this.deviceIdentity = null;
    try {
      await this.reader?.cancel();
    } catch {
      // ignore
    }
    await this._readerDonePromise;
    try {
      await this.port.close();
    } catch {
      // port may already be closed
    }
  }

  async resumeAfterRom({ baudRate = 115200, expectedPortInfo = null } = {}) {
    if (!this.port) {
      throw new Error('No Web Serial port handle retained after ROM reset');
    }
    const curInfo = typeof this.port.getInfo === 'function' ? this.port.getInfo() : {};
    if (expectedPortInfo) {
      if (
        (expectedPortInfo.usbVendorId !== undefined && curInfo.usbVendorId !== expectedPortInfo.usbVendorId) ||
        (expectedPortInfo.usbProductId !== undefined && curInfo.usbProductId !== expectedPortInfo.usbProductId)
      ) {
        throw new Error('Port USB VID/PID changed after ROM reboot');
      }
    }
    if (!this.port.readable) {
      await this.port.open({ baudRate });
    }
    this._suspendedForRom = false;
    this.connected = true;
    this._rxSeq = 0;
    this.deviceIdentity = null;
    this._startReader();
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
    if (!this.connected) {
      throw new Error('Not connected to a serial device');
    }
    this.deviceIdentity = null;
    const reqSeq = this._rxSeq;
    const waitPromise = this._waitForLine(
      (_raw, meta) => Boolean(meta.identity?.confirmed && meta.seq > reqSeq),
      timeoutMs,
      'Timed out waiting for fresh firmware status after ?',
    );
    try {
      await this.sendCommand('?');
      const matched = await waitPromise;
      return matched.identity;
    } catch (err) {
      this.deviceIdentity = null;
      return {
        confirmed: false,
        layoutQualified: false,
        fresh: false,
        identitySource: 'live-serial-observed',
        boardId: null,
        revision: null,
        chip: null,
        layoutId: null,
        appSlotOffset: null,
        version: null,
        wifiSetupCapable: false,
        reason: err?.message || 'No fresh status response after ?',
      };
    }
  }

  async runGatedInstall({
    manifest,
    trustStore,
    artifactBytes,
    targetProfile = null,
    backupReview = null,
    selectedBoard = null,
    selectedChannel = null,
    pinnedReleaseId = null,
    allowExperimental = false,
    onProgress = null,
    loaderFactory = null,
    transportFactory = null,
    nowFn = null,
  } = {}) {
    if (!this.connected || !this.port) {
      return { ok: false, recoveryRequired: false, canAutoRetryWrite: false, reasons: ['Not connected to a USB serial port'] };
    }
    if (!this._flashAdapter) {
      this._flashAdapter = new EsptoolAppSlotAdapter({
        port: this.port,
        serialDriver: this,
        targetProfile,
        loaderFactory,
        transportFactory,
        ...(typeof nowFn === 'function' ? { nowFn } : {}),
      });
    } else if (targetProfile) {
      this._flashAdapter.targetProfile = targetProfile;
    }
    return this._flashAdapter.flashAppSlot({
      manifest,
      trustStore,
      artifactBytes,
      backupReview,
      selectedBoard,
      selectedChannel,
      pinnedReleaseId,
      allowExperimental,
      onProgress,
    });
  }

  async provisionWifi({ ssid, password = '', openWindow = true, ackTimeoutMs = 3000 } = {}) {
    if (!this.connected || !this.deviceIdentity?.confirmed) {
      throw new Error('Read and confirm running device identity before provisioning Wi-Fi');
    }
    if (this.deviceIdentity.wifiSetupCapable !== true) {
      throw new Error('Connected device does not advertise OT_WIFI_OPEN/OT_WIFI_SET provisioning support');
    }
    const { reqId, command } = formatWifiProvisionCommand({ ssid, password });
    this._activeSensitive = [ssid];
    if (typeof password === 'string' && password.length >= 2) {
      this._activeSensitive.push(password);
    }

    try {
      if (openWindow) {
        const winWait = this._waitForLine(
          (line) => line === 'OK OT_WIFI_WINDOW_OPEN' || line.startsWith('ERR OT_WIFI_'),
          ackTimeoutMs,
          'Timed out waiting for OK OT_WIFI_WINDOW_OPEN acknowledgement',
        );
        await this.sendCommand('OT_WIFI_OPEN');
        const winResp = await winWait;
        if (winResp.line.startsWith('ERR ')) {
          throw new Error(`Device rejected Wi-Fi setup window: ${winResp.line}`);
        }
      }

      const ackWait = this._waitForLine(
        (line) =>
          line === `OK OT_WIFI_PROVISIONED req=${reqId}` ||
          line.startsWith(`ERR OT_WIFI_REJECTED req=${reqId}`) ||
          line.startsWith('ERR OT_WIFI_'),
        ackTimeoutMs,
        `Timed out waiting for device ACK (req=${reqId})`,
      );
      await this.sendCommand(command);
      const ackResp = await ackWait;
      if (ackResp.line.startsWith('ERR ')) {
        throw new Error(`Device rejected Wi-Fi credentials (${ackResp.line})`);
      }
      return { sent: true, acknowledged: true, reqId, persistedInBrowser: false, persistedRemotely: false };
    } finally {
      this._activeSensitive = [];
    }
  }

  async disconnect() {
    this._readLoopActive = false;
    this.connected = false;
    this._resetSessionState('Disconnected by user');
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
    const defaultIdentity = {
      confirmed: true,
      layoutQualified: true,
      fresh: true,
      identitySource: 'live-serial-observed',
      boardId: 'arduino-nesso-n1',
      revision: 'TPX00227-rev1',
      chip: 'esp32c6',
      layoutId: 'app3M_fat9M_16MB',
      appSlotOffset: '0x10000',
      version: '2.3.0',
      wifiSetupCapable: true,
    };
    this.scenario = {
      webSerialSupported: true,
      chooserCanceled: false,
      disconnectAtByte: -1,
      chunkDelayMs: 0,
      readbackCorrupt: false,
      wifiWindowDenied: false,
      wifiAckTimeout: false,
      identity: defaultIdentity,
      postBootTelemetry: {
        boardId: 'arduino-nesso-n1',
        version: '0.0.1-cifixture',
        freshPostBoot: true,
      },
      ...scenario,
    };
    this.connected = false;
    this.identified = null;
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
    this.identified = null;
    this.connected = true;
    this.stages.connected = true;
    return { connected: true, simulated: true };
  }

  async identify() {
    if (!this.connected) {
      throw new Error('Not connected');
    }
    this.identified = { ...this.scenario.identity };
    this.stages.identified = Boolean(this.identified?.confirmed && this.identified?.layoutQualified);
    return this.identified;
  }

  async runGatedInstall({ manifest, trustStore, artifactBytes, gateOptions = {}, onProgress = null }) {
    const gate = await evaluateInstallGate({
      manifest,
      trustStore,
      deviceIdentity: this.identified,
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
        this.identified = null;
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
    const rebootIssuedAtMs = 1000;
    this.stages.rebooted = true;

    const bootSample = this.scenario.postBootTelemetry
      ? { observedAtMs: rebootIssuedAtMs + 500, ...this.scenario.postBootTelemetry }
      : null;
    const postBoot = evaluatePostBootVersion({
      expectedVersion: manifest.version,
      expectedBoardId: manifest.target.boardId,
      observedTelemetry: bootSample,
      rebootIssuedAtMs,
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

  async provisionWifi({ ssid, password = '' }) {
    if (!this.connected || !this.identified?.confirmed) {
      throw new Error('Connect and confirm running identity before provisioning Wi-Fi');
    }
    if (this.identified.wifiSetupCapable !== true) {
      throw new Error('Connected device does not advertise OT_WIFI_OPEN/OT_WIFI_SET provisioning support');
    }
    const { reqId } = formatWifiProvisionCommand({ ssid, password });
    if (this.scenario.wifiWindowDenied) {
      throw new Error('Device rejected Wi-Fi setup window: ERR OT_WIFI_UNSUPPORTED');
    }
    if (this.scenario.wifiAckTimeout) {
      throw new Error(`Timed out waiting for device ACK (req=${reqId})`);
    }
    this.wifiSentCount += 1;
    return { sent: true, acknowledged: true, reqId, persistedInBrowser: false, persistedRemotely: false };
  }

  async disconnect() {
    this.connected = false;
    this.identified = null;
  }
}
