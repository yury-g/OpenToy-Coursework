// SPDX-License-Identifier: MIT
import { evaluateInstallGate, sha256Hex } from './lib/manifest_policy.js';
import { checkWebSerialSupport, WebSerialTransport, FakeUsbTransport, redactSerialLine } from './lib/usb_transport.js';
import { TelemetryStore, BoundedDiagnosticRunner, parseTelemetryLine } from './lib/telemetry_contract.js';

const REPO_BLOB_BASE = 'https://github.com/yury-g/OpenToy-Coursework/blob/main/';

const state = {
  catalog: null,
  trustStore: null,
  ciManifest: null,
  selectedBoardId: null,
  selectedChannel: 'classroom-pinned',
  experimentalAccepted: false,
  transport: null,
  deviceIdentity: null,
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
  const env = checkWebSerialSupport();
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

function renderStages(stages) {
  for (const li of els.stageList.querySelectorAll('li')) {
    const key = li.getAttribute('data-stage');
    const ok = Boolean(stages?.[key]);
    li.setAttribute('data-ok', ok ? 'true' : 'false');
    li.querySelector('.stage-val').textContent = ok ? 'PASS' : 'Pending';
  }
}

function updateWifiAvailability() {
  const ready = Boolean(state.transport?.connected && state.deviceIdentity?.confirmed && state.deviceIdentity?.wifiSetupCapable === true);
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

function updateInstallAvailability() {
  const board = selectedBoardObj();
  const rel = els.selectRelease?.value || 'none';
  const hasProdOffer = Boolean(board?.statusSummary?.publicProductionOffer === true && rel !== 'none' && rel !== 'ci-fixture');
  const idOk = Boolean(state.transport?.connected && state.deviceIdentity?.confirmed && state.deviceIdentity?.layoutQualified);
  const bkpOk = Boolean(els.chkBackupReviewed?.checked);
  const canInstall = Boolean(hasProdOffer && idOk && bkpOk);
  els.btnInstall.disabled = !canInstall;
  els.btnInstall.textContent = hasProdOffer
    ? 'Verify & Flash Bounded App Slot'
    : 'Install App-Slot Update (No Qualified Release)';
}

function resetUsbSessionUi(statusMsg) {
  state.deviceIdentity = null;
  state.serialLines = [];
  els.serialLog.textContent = '(empty)';
  renderStages(state.transport?.connected ? { connected: true } : {});
  els.btnIdentify.disabled = !state.transport?.connected;
  els.btnDisconnect.disabled = !state.transport?.connected;
  els.usbStatus.textContent = statusMsg;
  updateInstallAvailability();
  updateWifiAvailability();
  renderBoardGuidance();
}

function renderBoardGuidance() {
  const board = selectedBoardObj();
  if (!board) {
    els.boardGuidance.textContent = 'No board selected.';
    return;
  }
  const hasProdOffer = Boolean(board.statusSummary?.publicProductionOffer);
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
    ? 'Qualified production release available; confirm live identity before writing.'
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
      fetch('./releases/trust-keys.json', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
      fetch('./releases/ci-fixture/manifest.json', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
      fetch('./releases/ci-fixture/opentoy-ci-fixture.bin', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
    ]);
    if (!trustResp.ok || !manResp.ok || !binResp.ok) {
      throw new Error(`HTTP error (${trustResp.status}/${manResp.status}/${binResp.status})`);
    }
    const trustStore = await trustResp.json();
    const manifest = await manResp.json();
    const binBytes = new Uint8Array(await binResp.arrayBuffer());
    const binSha = await sha256Hex(binBytes);

    // 1. Positive verification with explicit CI key permission & explicit observed identity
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

    // 2. Negative verification: ensure CI test key is REJECTED in strict production mode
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
    state.telemetry.refreshFreshness(Date.now());
  }, 1000);

  const [catResp, trustResp] = await Promise.all([
    fetch('./releases/catalog.json', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
    fetch('./releases/trust-keys.json', { cache: 'no-store', redirect: 'error', credentials: 'omit' }),
  ]);
  state.catalog = await catResp.json();
  state.trustStore = await trustResp.json();

  els.selectBoard.innerHTML = state.catalog.boards
    .map((b) => `<option value="${b.boardId}">${b.displayName} — ${b.revision}</option>`)
    .join('');
  state.selectedBoardId = state.catalog.boards[0]?.boardId || null;

  els.selectRelease.innerHTML = `
    <option value="none">No production release published (blocked — identification &amp; recovery only)</option>
    <option value="ci-fixture">CI Signed Fixture (non-bootable verification test only)</option>
  `;

  renderBoardGuidance();
  renderMatrix();

  els.selectBoard.addEventListener('change', () => {
    state.selectedBoardId = els.selectBoard.value;
    updateInstallAvailability();
    renderBoardGuidance();
  });

  els.selectRelease.addEventListener('change', updateInstallAvailability);
  els.chkBackupReviewed?.addEventListener('change', updateInstallAvailability);

  els.selectChannel.addEventListener('change', () => {
    const val = els.selectChannel.value;
    if (val === 'experimental' && !state.experimentalAccepted) {
      els.expDialog.showModal();
    } else {
      state.selectedChannel = val;
    }
  });

  els.btnExpConfirm.addEventListener('click', () => {
    state.experimentalAccepted = true;
    state.selectedChannel = 'experimental';
    els.expDialog.close();
  });
  els.btnExpCancel.addEventListener('click', () => {
    state.experimentalAccepted = false;
    state.selectedChannel = 'classroom-pinned';
    els.selectChannel.value = 'classroom-pinned';
    els.expDialog.close();
  });

  els.btnConnect.addEventListener('click', async () => {
    const env = checkWebSerialSupport();
    if (!env.webSerialAvailable) {
      els.usbStatus.textContent = env.reason;
      return;
    }
    try {
      state.deviceIdentity = null;
      state.serialLines = [];
      els.serialLog.textContent = '(empty)';
      updateWifiAvailability();
      state.transport = new WebSerialTransport({
        onLine: (line) => {
          const safe = redactSerialLine(line, [els.wifiSsid.value, els.wifiPass.value]);
          state.serialLines.push(safe);
          if (state.serialLines.length > 40) state.serialLines.shift();
          els.serialLog.textContent = state.serialLines.join('\n');
          if (safe !== '[REDACTED_WIFI_COMMAND]') {
            const parsed = parseTelemetryLine(safe);
            if (parsed) {
              state.telemetry.applySample(parsed, { source: 'serial-live', nowMs: Date.now() });
            }
          }
        },
        onDisconnect: () => {
          state.transport = null;
          state.telemetry.markDisconnected(Date.now());
          resetUsbSessionUi('USB device disconnected (session identity and logs cleared).');
        },
      });
      await state.transport.connect();
      renderStages({ connected: true });
      els.btnIdentify.disabled = false;
      els.btnDisconnect.disabled = false;
      els.usbStatus.textContent = 'Connected. Click "Read Running Identity (?)" to inspect live firmware identity.';
      updateWifiAvailability();
    } catch (err) {
      state.transport = null;
      resetUsbSessionUi(err?.message || String(err));
    }
  });

  els.btnIdentify.addEventListener('click', async () => {
    if (!state.transport?.connected) return;
    state.deviceIdentity = null;
    updateInstallAvailability();
    updateWifiAvailability();
    els.usbStatus.textContent = 'Querying fresh running firmware identity (?)…';
    const id = await state.transport.identify();
    state.deviceIdentity = id.confirmed ? id : null;
    renderStages({ connected: true, identified: Boolean(id.confirmed && id.layoutQualified) });
    renderBoardGuidance();
    updateInstallAvailability();
    updateWifiAvailability();
    els.usbStatus.textContent = id.confirmed
      ? `Observed live serial: board=${id.boardId}, version=${id.version}, rev=${id.revision || 'unreported'}, chip=${id.chip || 'unreported'}, layout=${id.layoutId || 'unreported'}, slot=${id.appSlotOffset || 'unreported'}. No qualified production release published.`
      : (id.reason || 'No fresh firmware identity observed. Writes remain disabled.');
  });

  els.btnInstall.addEventListener('click', async () => {
    const board = selectedBoardObj();
    const rel = els.selectRelease?.value || 'none';
    if (!board?.statusSummary?.publicProductionOffer || rel === 'none' || rel === 'ci-fixture') {
      els.usbStatus.textContent = 'Blocked: no qualified production release exists for this board (CI fixtures are blocked on hardware).';
      updateInstallAvailability();
      return;
    }
    els.usbStatus.textContent = 'Blocked: production binary manifest fetch not configured.';
    updateInstallAvailability();
  });

  els.btnDisconnect.addEventListener('click', async () => {
    await state.transport?.disconnect();
    state.transport = null;
    state.telemetry.markDisconnected(Date.now());
    resetUsbSessionUi('Disconnected.');
  });

  els.wifiForm.addEventListener('submit', async (ev) => {
    ev.preventDefault();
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
      { source: 'simulated', nowMs: Date.now() },
    );
  });

  els.btnClearTelemetry.addEventListener('click', () => {
    state.telemetry.markDisconnected(Date.now());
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

globalThis.__OPENTOY_INSTALLER__ = { init, runSignedCiFixtureSelfCheck, evaluateInstallGate };
init();
