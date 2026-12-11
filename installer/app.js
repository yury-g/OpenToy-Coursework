// SPDX-License-Identifier: MIT
import { DEFAULT_ALLOWED_ORIGINS, evaluateInstallGate, isUrlInAllowlist, sha256Hex } from './lib/manifest_policy.js';
import { checkWebSerialSupport, WebSerialTransport, FakeUsbTransport, redactSerialLine } from './lib/usb_transport.js';
import { TelemetryStore, BoundedDiagnosticRunner, parseTelemetryLine } from './lib/telemetry_contract.js';

const REPO_BLOB_BASE = 'https://github.com/yury-g/OpenToy-Coursework/blob/main/';
const MAX_MANIFEST_BYTES = 16384;
const MANIFEST_FETCH_TIMEOUT_MS = 15000;
const ARTIFACT_FETCH_TIMEOUT_MS = 30000;
const BAD_PATH_PCT_RE = /%(?:2e|2f|5c|00)/i;

function resolveValidatedManifestUrl(manifestPath, allowedOrigins = DEFAULT_ALLOWED_ORIGINS) {
  if (typeof manifestPath !== 'string' || !manifestPath.trim()) {
    throw new Error('Missing release manifest path');
  }
  if (/[\s\\?#\u0000-\u001f\u007f]/.test(manifestPath) || BAD_PATH_PCT_RE.test(manifestPath)) {
    throw new Error('Manifest path contains invalid characters, query, fragment, or encoded traversal');
  }
  const baseHref = globalThis.location?.href;
  if (!baseHref) {
    throw new Error('Window location unavailable for same-origin manifest check');
  }
  const resolved = new URL(manifestPath, baseHref);
  const currentOrigin = new URL(baseHref).origin;
  if (resolved.origin !== currentOrigin) {
    throw new Error(`Manifest URL origin mismatch: ${resolved.origin} !== ${currentOrigin}`);
  }
  if (resolved.username || resolved.password || resolved.search || resolved.hash || resolved.pathname.includes('//')) {
    throw new Error('Manifest URL must be a clean canonical path without credentials, query, or fragment');
  }
  const segments = resolved.pathname.slice(1).split('/');
  if (segments.some((s) => s === '' || s === '.' || s === '..')) {
    throw new Error('Manifest path cannot contain empty or dot-traversal segments');
  }
  const allowedPath =
    resolved.pathname.startsWith('/installer/releases/') ||
    resolved.pathname.startsWith('/OpenToy-Coursework/installer/releases/');
  if (!allowedPath) {
    throw new Error(`Manifest path outside constrained installer releases directory: ${resolved.pathname}`);
  }
  if (globalThis.location.protocol === 'https:' && !isUrlInAllowlist(resolved.href, allowedOrigins)) {
    throw new Error(`HTTPS manifest URL outside release origin allowlist: ${resolved.href}`);
  }
  return resolved.href;
}

function validateArtifactDownloadUrl(artifactUrl, allowedOrigins = DEFAULT_ALLOWED_ORIGINS) {
  if (!isUrlInAllowlist(artifactUrl, allowedOrigins)) {
    throw new Error(`Artifact URL outside canonical HTTPS release allowlist: ${String(artifactUrl)}`);
  }
  if (globalThis.location?.protocol === 'https:') {
    const baseOrigin = new URL(globalThis.location.href).origin;
    const artOrigin = new URL(artifactUrl).origin;
    if (artOrigin !== baseOrigin) {
      throw new Error(`Cross-origin artifact URL blocked on HTTPS origin: ${artOrigin} !== ${baseOrigin}`);
    }
  }
  return artifactUrl;
}

async function fetchBoundedBytes(url, { maxBytes, timeoutMs, fetchFn }) {
  const ctrl = new AbortController();
  const timer = setTimeout(() => ctrl.abort(), timeoutMs);
  try {
    const resp = await fetchFn(url, {
      cache: 'no-store',
      redirect: 'error',
      credentials: 'omit',
      signal: ctrl.signal,
    });
    if (resp.redirected) {
      throw new Error(`Redirects are disallowed for release fetches: ${url}`);
    }
    if (!resp.ok) {
      throw new Error(`HTTP ${resp.status} fetching ${url}`);
    }
    const clHeader = resp.headers?.get?.('content-length');
    if (clHeader !== null && clHeader !== undefined && clHeader !== '') {
      const cl = Number.parseInt(clHeader, 10);
      if (Number.isFinite(cl) && cl > maxBytes) {
        throw new Error(`Declared Content-Length ${cl} B exceeds cap ${maxBytes} B`);
      }
    }
    if (resp.body && typeof resp.body.getReader === 'function') {
      const reader = resp.body.getReader();
      const chunks = [];
      let total = 0;
      while (true) {
        const { value, done } = await reader.read();
        if (done) break;
        if (value) {
          total += value.byteLength;
          if (total > maxBytes) {
            try {
              await reader.cancel();
            } catch {
              // ignore
            }
            throw new Error(`Download exceeded maximum bounded size (${maxBytes} B)`);
          }
          chunks.push(value);
        }
      }
      const out = new Uint8Array(total);
      let off = 0;
      for (const c of chunks) {
        out.set(c, off);
        off += c.byteLength;
      }
      return out;
    }
    const buf = new Uint8Array(await resp.arrayBuffer());
    if (buf.byteLength > maxBytes) {
      throw new Error(`Download exceeded maximum bounded size (${maxBytes} B)`);
    }
    return buf;
  } catch (err) {
    if (err?.name === 'AbortError') {
      throw new Error(`Timed out after ${timeoutMs} ms fetching ${url}`);
    }
    throw err;
  } finally {
    clearTimeout(timer);
  }
}

function mapAdapterStages(adapterStages = {}) {
  return {
    connected: Boolean(adapterStages.connected),
    identified: Boolean(adapterStages.preflightIdentity && adapterStages.backupReviewed),
    signatureVerified: Boolean(
      adapterStages.releaseGate && adapterStages.romIdentityAndSecurity && adapterStages.partitionTableVerified,
    ),
    transferComplete: Boolean(adapterStages.writeComplete),
    readbackVerified: Boolean(adapterStages.readbackVerified),
    rebooted: Boolean(adapterStages.rebooted),
    runningVersionConfirmed: Boolean(adapterStages.runningVersionConfirmed),
  };
}

export function createInstallerApp({
  fetchFn = globalThis.fetch.bind(globalThis),
  serialApi = globalThis.navigator?.serial,
  loaderFactory = null,
  transportFactory = null,
  nowFn = () => Date.now(),
} = {}) {
  const state = {
    catalog: null,
    trustStore: null,
    ciManifest: null,
    selectedBoardId: null,
    selectedChannel: 'classroom-pinned',
    experimentalAccepted: false,
    transport: null,
    deviceIdentity: null,
    installInProgress: false,
    recoveryRequired: false,
    telemetry: new TelemetryStore(),
    serialLines: [],
  };

  const els = {
    badgeHttps: document.getElementById('badge-https'),
    badgeSerial: document.getElementById('badge-webserial'),
    badgeFixture: document.getElementById('badge-fixture'),
    selectBoard: document.getElementById('select-board'),
    selectChannel: document.getElementById('select-channel'),
    selectRelease: document.getElementById('select-release'),
    boardGuidance: document.getElementById('board-guidance'),
    btnConnect: document.getElementById('btn-usb-connect'),
    btnIdentify: document.getElementById('btn-usb-identify'),
    btnInstall: document.getElementById('btn-usb-install'),
    btnDisconnect: document.getElementById('btn-usb-disconnect'),
    chkBackupReviewed: document.getElementById('chk-backup-reviewed'),
    btnWifiSend: document.getElementById('btn-wifi-send'),
    usbStatus: document.getElementById('usb-status-msg'),
    stageList: document.getElementById('stage-list'),
    btnSelfCheck: document.getElementById('btn-run-selfcheck'),
    selfCheckLog: document.getElementById('selfcheck-log'),
    wifiForm: document.getElementById('wifi-form'),
    wifiSsid: document.getElementById('wifi-ssid'),
    wifiPass: document.getElementById('wifi-pass'),
    wifiStatus: document.getElementById('wifi-status-msg'),
    dashSourceBadge: document.getElementById('dash-source-badge'),
    dashSimBanner: document.getElementById('dash-sim-banner'),
    dashMetrics: document.getElementById('dash-metrics'),
    dashOtaMetrics: document.getElementById('dash-ota-metrics'),
    btnSimTelemetry: document.getElementById('btn-sim-telemetry'),
    btnClearTelemetry: document.getElementById('btn-clear-telemetry'),
    btnBoundedDiag: document.getElementById('btn-bounded-diag'),
    diagLog: document.getElementById('diag-log'),
    serialLog: document.getElementById('serial-log'),
    matrixTbody: document.getElementById('matrix-tbody'),
    expDialog: document.getElementById('dialog-experimental'),
    btnExpConfirm: document.getElementById('btn-exp-confirm'),
    btnExpCancel: document.getElementById('btn-exp-cancel'),
  };

  function setupTabs() {
    const tabs = Array.from(document.querySelectorAll('[role="tab"]'));
    const panels = Array.from(document.querySelectorAll('[role="tabpanel"]'));

    const activate = (tab) => {
      for (const t of tabs) {
        const selected = t === tab;
        t.setAttribute('aria-selected', selected ? 'true' : 'false');
        t.tabIndex = selected ? 0 : -1;
      }
      for (const p of panels) {
        p.hidden = p.id !== tab.getAttribute('aria-controls');
      }
    };

    tabs.forEach((tab, idx) => {
      tab.addEventListener('click', () => activate(tab));
      tab.addEventListener('keydown', (ev) => {
        if (ev.key === 'ArrowRight' || ev.key === 'ArrowLeft') {
          ev.preventDefault();
          const nextIdx = ev.key === 'ArrowRight' ? (idx + 1) % tabs.length : (idx - 1 + tabs.length) % tabs.length;
          tabs[nextIdx].focus();
          activate(tabs[nextIdx]);
        }
      });
    });
  }

  function updateEnvironmentBadges() {
    const env = checkWebSerialSupport(serialApi ? { serial: serialApi } : undefined);
    els.badgeHttps.textContent = env.secureOrigin
      ? `Origin: ${globalThis.location.protocol.replace(':', '').toUpperCase()} verified`
      : 'Origin: insecure (HTTPS required)';
    els.badgeHttps.className = `pill ${env.secureOrigin ? 'pill-ok' : 'pill-danger'}`;

    els.badgeSerial.textContent = env.webSerialAvailable ? 'Web Serial: available' : 'Web Serial: unsupported browser';
    els.badgeSerial.className = `pill ${env.webSerialAvailable ? 'pill-ok' : 'pill-warn'}`;
  }

  function selectedBoardObj() {
    return state.catalog?.boards?.find((b) => b.boardId === state.selectedBoardId) || null;
  }

  function qualifiedReleasesForSelection() {
    const board = selectedBoardObj();
    if (!board || board.statusSummary?.publicProductionOffer !== true) {
      return [];
    }
    const list = Array.isArray(state.catalog?.releases) ? state.catalog.releases : [];
    return list.filter(
      (r) =>
        r &&
        r.ciTestOnly !== true &&
        r.qualifiedProduction === true &&
        r.boardId === board.boardId &&
        r.channel === state.selectedChannel &&
        typeof r.releaseId === 'string' &&
        r.releaseId.length > 0 &&
        typeof r.manifestPath === 'string' &&
        r.manifestPath.length > 0,
    );
  }

  function resolveSelectedReleaseOffer() {
    const board = selectedBoardObj();
    const rel = els.selectRelease?.value || 'none';
    if (!board || board.statusSummary?.publicProductionOffer !== true || rel === 'none' || rel === 'ci-fixture') {
      return null;
    }
    const offer = qualifiedReleasesForSelection().find((r) => r.releaseId === rel) || null;
    if (!offer) {
      return null;
    }
    return { board, offer, channel: state.selectedChannel };
  }

  function renderReleaseOptions() {
    const qualified = qualifiedReleasesForSelection();
    const prev = els.selectRelease.value;
    const opts = [
      ...qualified.map((r) => `<option value="${r.releaseId}">${r.label || r.releaseId}</option>`),
      '<option value="none">No production release published (blocked — identification &amp; recovery only)</option>',
      '<option value="ci-fixture">CI Signed Fixture (non-bootable verification test only)</option>',
    ];
    els.selectRelease.innerHTML = opts.join('');
    if (qualified.some((r) => r.releaseId === prev)) {
      els.selectRelease.value = prev;
    } else if (qualified.length > 0) {
      els.selectRelease.value = qualified[0].releaseId;
    } else {
      els.selectRelease.value = 'none';
    }
  }

  function renderStages(stages) {
    for (const li of els.stageList.querySelectorAll('li')) {
      const key = li.getAttribute('data-stage');
      const ok = Boolean(stages?.[key]);
      li.setAttribute('data-ok', ok ? 'true' : 'false');
      li.querySelector('.stage-val').textContent = ok ? 'PASS' : 'Pending';
    }
  }

  function updateWifiAvailability() {
    const ready = Boolean(
      !state.installInProgress &&
        !state.recoveryRequired &&
        state.transport?.connected &&
        state.deviceIdentity?.confirmed &&
        state.deviceIdentity?.wifiSetupCapable === true,
    );
    if (els.btnWifiSend) {
      els.btnWifiSend.disabled = !ready;
    }
    if (!ready) {
      els.wifiSsid.value = '';
      els.wifiPass.value = '';
      els.wifiStatus.textContent = state.transport?.connected
        ? 'Connected device has not confirmed OT_WIFI_OPEN/OT_WIFI_SET capability; Wi-Fi provisioning remains disabled.'
        : 'Pending: connect and identify a qualified device advertising Wi-Fi setup capability on Tab 1 first.';
    } else {
      els.wifiStatus.textContent = `Ready for acknowledged local USB setup on ${state.deviceIdentity.boardId} (credentials cleared after send).`;
    }
  }

  function syncControlsDisabled() {
    const busy = state.installInProgress;
    const lockSelection = busy || state.recoveryRequired;
    const connected = Boolean(state.transport?.connected);

    els.selectBoard.disabled = lockSelection;
    els.selectChannel.disabled = lockSelection;
    els.selectRelease.disabled = lockSelection;
    if (els.chkBackupReviewed) els.chkBackupReviewed.disabled = lockSelection;

    els.btnConnect.disabled = busy || connected || state.recoveryRequired;
    els.btnIdentify.disabled = busy || !connected || state.recoveryRequired;
    els.btnDisconnect.disabled = busy || !connected;

    const resolved = resolveSelectedReleaseOffer();
    const hasProdOffer = Boolean(resolved);
    const idOk = Boolean(connected && state.deviceIdentity?.confirmed && state.deviceIdentity?.layoutQualified);
    const bkpOk = Boolean(els.chkBackupReviewed?.checked);
    const canInstall = Boolean(!busy && !state.recoveryRequired && hasProdOffer && idOk && bkpOk);

    els.btnInstall.disabled = !canInstall;
    if (state.recoveryRequired) {
      els.btnInstall.textContent = 'Manual Recovery Required (Auto-Retry Blocked)';
    } else if (busy) {
      els.btnInstall.textContent = 'Flashing App Slot (Locked)…';
    } else if (hasProdOffer) {
      els.btnInstall.textContent = 'Verify & Flash Bounded App Slot';
    } else {
      els.btnInstall.textContent = 'Install App-Slot Update (No Qualified Release)';
    }
  }

  function resetUsbSessionUi(statusMsg, { clearRecovery = true } = {}) {
    state.deviceIdentity = null;
    state.serialLines = [];
    if (clearRecovery) {
      state.recoveryRequired = false;
    }
    els.serialLog.textContent = '(empty)';
    renderStages(state.transport?.connected ? { connected: true } : {});
    els.usbStatus.textContent = statusMsg;
    syncControlsDisabled();
    updateWifiAvailability();
    renderBoardGuidance();
  }

  function renderBoardGuidance() {
    const board = selectedBoardObj();
    if (!board) {
      els.boardGuidance.textContent = 'No board selected.';
      return;
    }
    const qualified = qualifiedReleasesForSelection();
    const hasProdOffer = Boolean(board.statusSummary?.publicProductionOffer === true && qualified.length > 0);
    els.boardGuidance.className = `callout ${hasProdOffer ? 'callout-info' : 'callout-warn'}`;
    els.boardGuidance.innerHTML = '';

    const p1 = document.createElement('p');
    p1.style.margin = '0 0 6px';
    p1.innerHTML = `<strong>Historical Profile — ${board.displayName} (${board.revision})</strong> · Chip <code>${board.chip}</code> · Layout <code>${board.layoutId}</code> · 2-slot OTA: <strong>${board.dualSlotOta ? 'YES (bootloader rollback check required)' : 'NO (1-slot USB only)'}</strong>`;
    els.boardGuidance.appendChild(p1);

    const pLive = document.createElement('p');
    pLive.style.margin = '0 0 6px';
    if (state.deviceIdentity?.confirmed) {
      const id = state.deviceIdentity;
      pLive.textContent = `Observed Live Serial Identity: board=${id.boardId}, version=${id.version}, rev=${id.revision || 'unreported'}, chip=${id.chip || 'unreported'}, layout=${id.layoutId || 'unreported'}, slot=${id.appSlotOffset || 'unreported'} (layoutQualified=${id.layoutQualified}).`;
    } else {
      pLive.textContent = 'Observed Live Serial Identity: none confirmed on current connection (not inferred from historical profile).';
    }
    els.boardGuidance.appendChild(pLive);

    const p2 = document.createElement('p');
    p2.style.margin = '0 0 6px';
    p2.textContent = board.manualIdentification;
    els.boardGuidance.appendChild(p2);

    const p3 = document.createElement('p');
    p3.style.margin = '0';
    p3.textContent = hasProdOffer
      ? `Qualified production release available (${qualified.map((q) => q.releaseId).join(', ')}); confirm live identity and private backup review before writing.`
      : 'Browser USB write & production OTA binaries are pending (no production binary published). Read-only identity preflight and CI fixture self-check only.';
    els.boardGuidance.appendChild(p3);
  }

  function renderMatrix() {
    if (!state.catalog?.boards) return;
    els.matrixTbody.innerHTML = '';
    for (const b of state.catalog.boards) {
      const tr = document.createElement('tr');
      const recoveryUrl = `${REPO_BLOB_BASE}${b.recoveryGuide}`;
      const guideUrl = `${REPO_BLOB_BASE}${b.projectGuide}`;
      tr.innerHTML = `
        <td><strong>${b.displayName}</strong><br><span class="muted">${b.revision}</span></td>
        <td><code>${b.chip}</code><br><span class="muted">${b.usbRoute}</span></td>
        <td><code>${b.layoutId}</code><br><span class="muted">${b.appSlotOffset} / ${b.appSlotSize.toLocaleString()} B</span></td>
        <td>${b.dualSlotOta ? 'Dual-slot' : '1-slot (blocked)'}</td>
        <td>${b.statusSummary.usbBrowser}</td>
        <td>${b.statusSummary.otaDevicePull}</td>
        <td>${b.priorCliBaseline || '—'}</td>
        <td><a href="${guideUrl}" target="_blank" rel="noopener">Guide</a> · <a href="${recoveryUrl}" target="_blank" rel="noopener">Recovery</a></td>
      `;
      els.matrixTbody.appendChild(tr);
    }
  }

  function renderDashboard(snap) {
    const badgeMap = {
      'serial-live-live': ['pill-ok', 'Source: USB Serial · LIVE'],
      'serial-live-stale': ['pill-warn', 'Source: USB Serial · STALE (>6s)'],
      'serial-live-disconnected': ['pill-danger', 'Source: USB Serial · DISCONNECTED'],
      'simulated-live': ['pill-sim', 'Source: SIMULATED · DEMO ONLY'],
      'simulated-stale': ['pill-sim', 'Source: SIMULATED · STALE'],
      'simulated-disconnected': ['pill-neutral', 'Source: SIMULATED · STOPPED'],
    };
    const key = `${snap.source}-${snap.connectionState}`;
    const [cls, text] = badgeMap[key] || ['pill-neutral', 'Source: none (disconnected)'];
    els.dashSourceBadge.className = `pill ${cls}`;
    els.dashSourceBadge.textContent = text;
    els.dashSimBanner.hidden = !snap.isSimulated;

    const fmt = (v, suffix = '') => (v === null || v === undefined ? '—' : `${v}${suffix}`);
    const rxTime = snap.receivedAtMs ? new Date(snap.receivedAtMs).toLocaleTimeString() : '—';
    const lastSeen = snap.lastSeenMs ? new Date(snap.lastSeenMs).toLocaleTimeString() : '—';

    const hwRows = [
      ['Board / Revision', snap.boardId ? `${snap.boardId}${snap.revision ? ` (${snap.revision})` : ''}` : '—'],
      ['Installed / Expected', `${fmt(snap.installedVersion)} / ${fmt(snap.expectedVersion)}`],
      ['Available / Provenance', `${fmt(snap.availableVersion)} · ${fmt(snap.provenance)}`],
      ['2-Slot OTA / Rollback', `${snap.capabilities.dualSlotOta === null ? '—' : (snap.capabilities.dualSlotOta ? 'Yes' : 'No (1-slot)')} / ${snap.capabilities.bootloaderRollback === null ? '—' : (snap.capabilities.bootloaderRollback ? 'Enabled' : 'Unverified')}`],
      ['Received / Last Seen', `${rxTime} / ${lastSeen}`],
      ['Wi-Fi RSSI / Reconnects', `${fmt(snap.rssi, ' dBm')} / ${fmt(snap.reconnectCount)}`],
      ['Free Heap / Uptime', `${fmt(snap.freeHeap, ' B')} / ${fmt(snap.uptimeSec, ' s')}`],
      ['App FPS / Errors', `${fmt(snap.fps)} / ${fmt(snap.errorCount)}`],
    ];
    els.dashMetrics.innerHTML = hwRows
      .map(([k, v]) => `<div class="kv-item"><dt>${k}</dt><dd>${v}</dd></div>`)
      .join('');

    const otaRows = [
      ['OTA Stage', snap.ota.stage],
      ['Transfer', snap.ota.bytes !== null && snap.ota.totalBytes ? `${snap.ota.bytes}/${snap.ota.totalBytes} B (${snap.ota.percent}%)` : '—'],
      ['Throughput', fmt(snap.ota.throughputBps, ' B/s')],
      ['Integrity / Reboot', `${snap.ota.integrityVerified ? 'Verified' : 'No'} / ${snap.ota.rebooted ? 'Yes' : 'No'}`],
      ['Version Ack / Rollback', `${snap.ota.expectedVersionAck ? 'Confirmed' : 'Pending'} / ${snap.ota.rollbackState}`],
      ['OTA Error', snap.ota.error || 'None'],
    ];
    els.dashOtaMetrics.innerHTML = otaRows
      .map(([k, v]) => `<div class="kv-item"><dt>${k}</dt><dd>${v}</dd></div>`)
      .join('');
  }

  async function runSignedCiFixtureSelfCheck() {
    els.selfCheckLog.textContent = 'Fetching same-origin trust-keys.json, ci-fixture/manifest.json, and binary…';
    try {
      const [trustResp, manResp, binResp] = await Promise.all([
        fetchFn('./releases/trust-keys.json', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
        fetchFn('./releases/ci-fixture/manifest.json', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
        fetchFn('./releases/ci-fixture/opentoy-ci-fixture.bin', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
      ]);
      if (!trustResp.ok || !manResp.ok || !binResp.ok) {
        throw new Error(`HTTP error (${trustResp.status}/${manResp.status}/${binResp.status})`);
      }
      const trustStore = await trustResp.json();
      const manifest = await manResp.json();
      const binBytes = new Uint8Array(await binResp.arrayBuffer());
      const binSha = await sha256Hex(binBytes);

      const okGate = await evaluateInstallGate({
        manifest,
        trustStore,
        deviceIdentity: {
          confirmed: true,
          layoutQualified: true,
          fresh: true,
          identitySource: 'live-serial-observed',
          boardId: 'arduino-nesso-n1',
          revision: 'TPX00227-rev1',
          chip: 'esp32c6',
          layoutId: 'app3M_fat9M_16MB',
          appSlotOffset: '0x10000',
        },
        allowCiTestKeys: true,
        allowSimulatedWrite: true,
        artifactBytes: binBytes,
      });

      const prodBlocked = await evaluateInstallGate({
        manifest,
        trustStore,
        deviceIdentity: {
          confirmed: true,
          layoutQualified: true,
          fresh: true,
          identitySource: 'live-serial-observed',
          boardId: 'arduino-nesso-n1',
          revision: 'TPX00227-rev1',
          chip: 'esp32c6',
          layoutId: 'app3M_fat9M_16MB',
          appSlotOffset: '0x10000',
        },
        allowCiTestKeys: false,
        allowSimulatedWrite: false,
        artifactBytes: binBytes,
      });

      const pass = okGate.allowed && !prodBlocked.allowed;
      els.badgeFixture.textContent = pass ? 'Signed Fixture: PASS' : 'Signed Fixture: FAIL';
      els.badgeFixture.className = `pill ${pass ? 'pill-ok' : 'pill-danger'}`;
      els.selfCheckLog.textContent = [
        `PASS_WEBCRYPTO_CI_FIXTURE=${pass ? 1 : 0}`,
        `origin=${globalThis.location.origin}`,
        `manifest=${manifest.releaseId} (key=${manifest.security.keyId}, tier=${manifest.security.trustTier})`,
        `artifact_bytes=${binBytes.length}`,
        `artifact_sha256=${binSha}`,
        `ci_gate_allowed=${okGate.allowed}`,
        `production_mode_rejected_ci_key=${!prodBlocked.allowed} (${prodBlocked.reasons.join('; ')})`,
      ].join('\n');
      return { pass, binSha, okGate, prodBlocked };
    } catch (err) {
      els.badgeFixture.textContent = 'Signed Fixture: FAIL';
      els.badgeFixture.className = 'pill pill-danger';
      els.selfCheckLog.textContent = `Self-check error: ${err?.message || String(err)}`;
      return { pass: false, error: err?.message || String(err) };
    }
  }

  async function init() {
    setupTabs();
    updateEnvironmentBadges();
    state.telemetry.subscribe(renderDashboard);
    renderDashboard(state.telemetry.snapshot());

    setInterval(() => {
      state.telemetry.refreshFreshness(nowFn());
    }, 1000);

    const [catResp, trustResp] = await Promise.all([
      fetchFn('./releases/catalog.json', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
      fetchFn('./releases/trust-keys.json', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
    ]);
    state.catalog = await catResp.json();
    state.trustStore = await trustResp.json();

    els.selectBoard.innerHTML = state.catalog.boards
      .map((b) => `<option value="${b.boardId}">${b.displayName} — ${b.revision}</option>`)
      .join('');
    state.selectedBoardId = state.catalog.boards[0]?.boardId || null;

    renderReleaseOptions();
    renderBoardGuidance();
    renderMatrix();
    syncControlsDisabled();

    els.selectBoard.addEventListener('change', () => {
      if (state.installInProgress || state.recoveryRequired) {
        els.selectBoard.value = state.selectedBoardId || '';
        return;
      }
      state.selectedBoardId = els.selectBoard.value;
      renderReleaseOptions();
      syncControlsDisabled();
      renderBoardGuidance();
    });

    els.selectRelease.addEventListener('change', () => {
      if (state.installInProgress || state.recoveryRequired) return;
      syncControlsDisabled();
      renderBoardGuidance();
    });

    els.chkBackupReviewed?.addEventListener('change', () => {
      if (state.installInProgress || state.recoveryRequired) return;
      syncControlsDisabled();
    });

    els.selectChannel.addEventListener('change', () => {
      if (state.installInProgress || state.recoveryRequired) {
        els.selectChannel.value = state.selectedChannel;
        return;
      }
      const val = els.selectChannel.value;
      if (val === 'experimental' && !state.experimentalAccepted) {
        els.expDialog.showModal();
      } else {
        state.selectedChannel = val;
        renderReleaseOptions();
        syncControlsDisabled();
        renderBoardGuidance();
      }
    });

    els.btnExpConfirm.addEventListener('click', () => {
      if (state.installInProgress || state.recoveryRequired) {
        els.expDialog.close();
        return;
      }
      state.experimentalAccepted = true;
      state.selectedChannel = 'experimental';
      renderReleaseOptions();
      syncControlsDisabled();
      renderBoardGuidance();
      els.expDialog.close();
    });

    els.btnExpCancel.addEventListener('click', () => {
      state.experimentalAccepted = false;
      state.selectedChannel = 'classroom-pinned';
      els.selectChannel.value = 'classroom-pinned';
      renderReleaseOptions();
      syncControlsDisabled();
      renderBoardGuidance();
      els.expDialog.close();
    });

    els.btnConnect.addEventListener('click', async () => {
      if (state.installInProgress || state.recoveryRequired) return;
      const env = checkWebSerialSupport(serialApi ? { serial: serialApi } : undefined);
      if (!env.webSerialAvailable) {
        els.usbStatus.textContent = env.reason;
        return;
      }
      try {
        state.deviceIdentity = null;
        state.serialLines = [];
        els.serialLog.textContent = '(empty)';
        state.transport = new WebSerialTransport({
          serialApi,
          onLine: (line) => {
            const safe = redactSerialLine(line, [els.wifiSsid.value, els.wifiPass.value]);
            state.serialLines.push(safe);
            if (state.serialLines.length > 40) state.serialLines.shift();
            els.serialLog.textContent = state.serialLines.join('\n');
            if (safe !== '[REDACTED_WIFI_COMMAND]') {
              const parsed = parseTelemetryLine(safe);
              if (parsed) {
                state.telemetry.applySample(parsed, { source: 'serial-live', nowMs: nowFn() });
              }
            }
          },
          onDisconnect: () => {
            state.transport = null;
            state.telemetry.markDisconnected(nowFn());
            if (!state.installInProgress) {
              resetUsbSessionUi('USB device disconnected (session identity and logs cleared).', {
                clearRecovery: !state.recoveryRequired,
              });
            }
          },
        });
        await state.transport.connect();
        renderStages({ connected: true });
        els.usbStatus.textContent = 'Connected. Click "Read Running Identity (?)" to inspect live firmware identity.';
        syncControlsDisabled();
        updateWifiAvailability();
      } catch (err) {
        state.transport = null;
        resetUsbSessionUi(err?.message || String(err));
      }
    });

    els.btnIdentify.addEventListener('click', async () => {
      if (state.installInProgress || state.recoveryRequired || !state.transport?.connected) return;
      state.deviceIdentity = null;
      syncControlsDisabled();
      updateWifiAvailability();
      els.usbStatus.textContent = 'Querying fresh running firmware identity (?)…';
      const id = await state.transport.identify();
      state.deviceIdentity = id.confirmed ? id : null;
      renderStages({ connected: true, identified: Boolean(id.confirmed && id.layoutQualified) });
      renderBoardGuidance();
      syncControlsDisabled();
      updateWifiAvailability();
      if (id.confirmed) {
        const resolved = resolveSelectedReleaseOffer();
        els.usbStatus.textContent = resolved
          ? `Observed live serial: board=${id.boardId}, version=${id.version}. Qualified release ${resolved.offer.releaseId} ready (confirm backup checkbox to enable bounded flash).`
          : `Observed live serial: board=${id.boardId}, version=${id.version}, rev=${id.revision || 'unreported'}, chip=${id.chip || 'unreported'}, layout=${id.layoutId || 'unreported'}, slot=${id.appSlotOffset || 'unreported'}. No qualified production release published.`;
      } else {
        els.usbStatus.textContent = id.reason || 'No fresh firmware identity observed. Writes remain disabled.';
      }
    });

    els.btnInstall.addEventListener('click', async () => {
      if (state.installInProgress) {
        return;
      }
      if (state.recoveryRequired) {
        els.usbStatus.textContent = 'Manual Recovery Required (auto-retry blocked). Follow Board Matrix recovery guide and disconnect to reset session.';
        syncControlsDisabled();
        return;
      }
      const resolved = resolveSelectedReleaseOffer();
      if (!resolved) {
        els.usbStatus.textContent = 'Blocked: no qualified production release exists for the selected board and channel (CI fixtures are blocked on hardware).';
        syncControlsDisabled();
        return;
      }
      if (!state.transport?.connected || !state.deviceIdentity?.confirmed || !state.deviceIdentity?.layoutQualified) {
        els.usbStatus.textContent = 'Blocked: connect over USB and confirm fresh layout-qualified firmware identity (?) before installing.';
        syncControlsDisabled();
        return;
      }
      if (!els.chkBackupReviewed?.checked) {
        els.usbStatus.textContent = 'Blocked: confirm private flash backup and recovery guide review before flashing.';
        syncControlsDisabled();
        return;
      }

      const { board, offer, channel } = resolved;
      const backupReview = { confirmed: true, backupVerified: true, recoveryGuideReviewed: true };
      const allowedOrigins = Array.isArray(state.catalog?.allowedReleaseOrigins) && state.catalog.allowedReleaseOrigins.length
        ? state.catalog.allowedReleaseOrigins
        : DEFAULT_ALLOWED_ORIGINS;

      state.installInProgress = true;
      syncControlsDisabled();
      updateWifiAvailability();

      try {
        els.usbStatus.textContent = `Fetching signed release manifest for ${offer.releaseId}…`;
        const manifestUrl = resolveValidatedManifestUrl(offer.manifestPath, allowedOrigins);
        const manifestBytes = await fetchBoundedBytes(manifestUrl, {
          maxBytes: MAX_MANIFEST_BYTES,
          timeoutMs: MANIFEST_FETCH_TIMEOUT_MS,
          fetchFn,
        });
        const manifest = JSON.parse(new TextDecoder().decode(manifestBytes));
        if (manifest.releaseId !== offer.releaseId) {
          throw new Error(`Fetched manifest releaseId '${manifest.releaseId}' does not match catalog offer '${offer.releaseId}'`);
        }

        const artUrl = validateArtifactDownloadUrl(manifest?.artifact?.url, allowedOrigins);
        els.usbStatus.textContent = `Downloading firmware binary for ${offer.releaseId}…`;
        const artifactBytes = await fetchBoundedBytes(artUrl, {
          maxBytes: Number(board.appSlotSize) || 0,
          timeoutMs: ARTIFACT_FETCH_TIMEOUT_MS,
          fetchFn,
        });

        els.usbStatus.textContent = `Running fail-closed preflight & bounded app-slot flash (${offer.releaseId})…`;
        const res = await state.transport.runGatedInstall({
          manifest,
          trustStore: state.trustStore,
          artifactBytes,
          targetProfile: board.browserTransportProfile || null,
          backupReview,
          selectedBoard: board,
          selectedChannel: channel,
          pinnedReleaseId: offer.releaseId,
          allowExperimental: channel === 'experimental',
          onProgress: (_idx, written, total) => {
            if (total > 0) {
              const pct = Math.min(100, Math.round((written / total) * 100));
              els.usbStatus.textContent = `Writing bounded app slot: ${written}/${total} B (${pct}%)…`;
            }
          },
          loaderFactory,
          transportFactory,
          nowFn,
        });

        renderStages(mapAdapterStages(res.stages));

        if (res.recoveryRequired) {
          state.recoveryRequired = true;
          els.usbStatus.textContent = `UNKNOWN FLASH STATE — MANUAL RECOVERY REQUIRED (${board.recoveryGuide}): ${(res.reasons || []).join('; ')}. Auto-retry is blocked.`;
        } else if (res.ok) {
          state.deviceIdentity = {
            ...state.deviceIdentity,
            version: manifest.version,
            confirmed: true,
            fresh: true,
          };
          renderBoardGuidance();
          els.usbStatus.textContent = `Verified complete: ${board.boardId} running ${manifest.version} (${res.postBoot?.reason || 'confirmed'}).`;
        } else {
          els.usbStatus.textContent = `Blocked before flash (${res.state || 'gate'}): ${(res.reasons || []).join('; ')}`;
        }
      } catch (err) {
        if (state.transport?._flashAdapter?.writeIntentEntered || state.transport?._flashAdapter?.recoveryRequired) {
          state.recoveryRequired = true;
          renderStages(mapAdapterStages(state.transport?._flashAdapter?.stages));
          els.usbStatus.textContent = `UNKNOWN FLASH STATE — MANUAL RECOVERY REQUIRED (${board.recoveryGuide}): ${err?.message || String(err)}. Auto-retry is blocked.`;
        } else {
          els.usbStatus.textContent = `Blocked before flash: ${err?.message || String(err)}`;
        }
      } finally {
        state.installInProgress = false;
        syncControlsDisabled();
        updateWifiAvailability();
      }
    });

    els.btnDisconnect.addEventListener('click', async () => {
      if (state.installInProgress) return;
      await state.transport?.disconnect();
      state.transport = null;
      state.telemetry.markDisconnected(nowFn());
      resetUsbSessionUi('Disconnected.', { clearRecovery: true });
    });

    els.wifiForm.addEventListener('submit', async (ev) => {
      ev.preventDefault();
      if (state.installInProgress || state.recoveryRequired) return;
      const ssid = els.wifiSsid.value;
      const password = els.wifiPass.value;
      try {
        if (!state.transport?.connected || !state.deviceIdentity?.confirmed || state.deviceIdentity.wifiSetupCapable !== true) {
          throw new Error('Pending: connect and identify a qualified device with OT_WIFI_OPEN/OT_WIFI_SET support first.');
        }
        const res = await state.transport.provisionWifi({ ssid, password });
        els.wifiStatus.textContent = `Acknowledged transient local USB provisioning (req=${res.reqId}; credentials cleared from page memory, never stored or uploaded).`;
      } catch (err) {
        els.wifiStatus.textContent = err?.message || String(err);
      } finally {
        els.wifiSsid.value = '';
        els.wifiPass.value = '';
      }
    });
    updateWifiAvailability();

    els.btnSelfCheck.addEventListener('click', runSignedCiFixtureSelfCheck);

    els.btnSimTelemetry.addEventListener('click', () => {
      state.telemetry.applySample(
        {
          boardId: 'arduino-nesso-n1',
          revision: 'TPX00227-rev1',
          installedVersion: '2.3.0',
          availableVersion: '2.4.0-sim',
          expectedVersion: '2.4.0-sim',
          provenance: 'sim-demo (not hardware)',
          rssi: -54,
          reconnectCount: 1,
          freeHeap: 214512,
          uptimeSec: 184,
          fps: 42,
          errorCount: 0,
          capabilities: { dualSlotOta: true, bootloaderRollback: true, wifi: true, usbRoute: 'usb-serial-jtag' },
          ota: {
            stage: 'staged-pending-verify',
            bytes: 622592,
            totalBytes: 622592,
            throughputBps: 194560,
            integrityVerified: true,
            rebooted: true,
            expectedVersionAck: false,
            rollbackState: 'armed-not-confirmed',
          },
        },
        { source: 'simulated', nowMs: nowFn() },
      );
    });

    els.btnClearTelemetry.addEventListener('click', () => {
      state.telemetry.markDisconnected(nowFn());
    });

    els.btnBoundedDiag.addEventListener('click', async () => {
      const runner = new BoundedDiagnosticRunner();
      const fake = new FakeUsbTransport({ chunkDelayMs: 5 });
      const res = await runner.run({
        sendPing: async () => {
          await new Promise((r) => setTimeout(r, 8));
          return { bytes: 128 };
        },
      });
      void fake;
      els.diagLog.textContent = JSON.stringify({ note: 'Bounded diagnostic (<=5s, <=4KB cap)', ...res }, null, 2);
    });
  }

  return {
    init,
    runSignedCiFixtureSelfCheck,
    resolveSelectedReleaseOffer,
    resolveValidatedManifestUrl,
    validateArtifactDownloadUrl,
    getState: () => state,
  };
}

if (!globalThis.__OPENTOY_DISABLE_AUTO_INIT__) {
  const defaultApp = createInstallerApp();
  globalThis.__OPENTOY_INSTALLER__ = {
    init: defaultApp.init,
    runSignedCiFixtureSelfCheck: defaultApp.runSignedCiFixtureSelfCheck,
    evaluateInstallGate,
  };
  defaultApp.init();
}
