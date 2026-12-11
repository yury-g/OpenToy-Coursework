#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Automated tests for OpenToy signed releases, browser WebCrypto/USB/telemetry modules,
Pages export, C++17 OTA policy engine, bench fleet gates, and privacy hygiene.
"""
from __future__ import annotations

import base64
import functools
import hashlib
import http.server
import json
import os
import re
import shutil
import socketserver
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools.ota import bench_fleet, release_crypto  # noqa: E402

MAC_RE = re.compile(r"\b(?:[0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}\b")
PRIV_KEY_RE = re.compile(r"BEGIN (?:EC |RSA )?PRIVATE KEY")


def _subprocess_env() -> dict[str, str]:
    env = dict(os.environ)
    if sys.platform == "darwin" and Path("/Library/Developer/CommandLineTools").is_dir():
        env.setdefault("DEVELOPER_DIR", "/Library/Developer/CommandLineTools")
        sdk = "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk"
        if Path(sdk).is_dir():
            env.setdefault("SDKROOT", sdk)
    return env


def _find_cxx() -> tuple[str, dict[str, str]]:
    env = _subprocess_env()
    cxx = env.get("CXX", "")
    if cxx and shutil.which(cxx):
        return cxx, env
    clt_clang = "/Library/Developer/CommandLineTools/usr/bin/clang++"
    if sys.platform == "darwin" and Path(clt_clang).exists():
        return clt_clang, env
    for candidate in ("clang++", "g++"):
        if shutil.which(candidate):
            return candidate, env
    raise RuntimeError("No C++17 compiler found")


def _find_chrome() -> str | None:
    mac_chrome = Path("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
    if mac_chrome.is_file():
        return str(mac_chrome)
    for c in ("google-chrome", "chromium", "chromium-browser"):
        p = shutil.which(c)
        if p:
            return p
    return None


def _node_works() -> bool:
    node = shutil.which("node")
    if not node:
        return False
    p = subprocess.run([node, "-e", "console.log(1)"], capture_output=True, text=True)
    return p.returncode == 0


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, format, *args):
        return


class InstallerOtaSuiteTest(unittest.TestCase):
    def test_01_cpp17_ota_policy_host_suite(self):
        cxx, env = _find_cxx()
        with tempfile.TemporaryDirectory(prefix="ota-cpp-") as td:
            bin_path = Path(td) / "ota_policy_host_test"
            cmd = [
                cxx,
                "-std=c++17",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-I",
                str(ROOT / "shared/opentoy_ota"),
                str(ROOT / "tests/ota_policy_host_test.cpp"),
                "-o",
                str(bin_path),
            ]
            subprocess.run(cmd, env=env, check=True)
            res = subprocess.run([str(bin_path), str(ROOT)], capture_output=True, text=True, check=True)
            self.assertIn("PASS: all OpenToy OtaPolicy C++17 host tests passed.", res.stdout)

    def test_02_release_crypto_positive_and_negative(self):
        manifest = json.loads((ROOT / "installer/releases/ci-fixture/manifest.json").read_text())
        trust = json.loads((ROOT / "installer/releases/trust-keys.json").read_text())
        artifact = (ROOT / "installer/releases/ci-fixture/opentoy-ci-fixture.bin").read_bytes()
        nesso_target = {
            "boardId": "arduino-nesso-n1",
            "revision": "TPX00227-rev1",
            "chip": "esp32c6",
            "layoutId": "app3M_fat9M_16MB",
            "appSlotOffset": "0x10000",
            "requireDualSlotOta": True,
        }

        ok_res = release_crypto.verify_manifest(
            manifest,
            trust,
            allow_ci_keys=True,
            expected_target=nesso_target,
            artifact_bytes=artifact,
        )
        self.assertTrue(ok_res.ok, ok_res.reasons)

        # Production mode rejects ci-test key
        r_ci = release_crypto.verify_manifest(manifest, trust, allow_ci_keys=False, expected_target=nesso_target, artifact_bytes=artifact)
        self.assertFalse(r_ci.ok)

        # Tampered signature rejected
        bad_sig = dict(manifest)
        raw_sig = bytearray(base64.b64decode(manifest["signature"]))
        raw_sig[0] ^= 0xFF
        bad_sig["signature"] = base64.b64encode(bytes(raw_sig)).decode("ascii")
        self.assertFalse(release_crypto.verify_manifest(bad_sig, trust, allow_ci_keys=True).ok)

        # Untrusted key rejected
        bad_key = json.loads(json.dumps(manifest))
        bad_key["security"]["keyId"] = "rogue-key-99"
        self.assertFalse(release_crypto.verify_manifest(bad_key, trust, allow_ci_keys=True).ok)

        # Tampered / truncated artifact rejected
        tampered = bytearray(artifact)
        tampered[-1] ^= 0x01
        self.assertFalse(release_crypto.verify_manifest(manifest, trust, allow_ci_keys=True, artifact_bytes=bytes(tampered)).ok)
        self.assertFalse(release_crypto.verify_manifest(manifest, trust, allow_ci_keys=True, artifact_bytes=artifact[:128]).ok)

        # URL outside canonical allowlist / traversal / userinfo / port / query / fragment / http rejected
        bad_urls = (
            "https://evil.example.org/OpenToy-Coursework/installer/releases/fw.bin",
            "http://yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin",
            "https://yury-g.github.io/OpenToy-Coursework/installer/releases/../../secret.bin",
            "https://yury-g.github.io/OpenToy-Coursework/installer/releases/%2e%2e/secret.bin",
            "https://yury-g.github.io/OpenToy-Coursework/installer/releases/%2Fetc/passwd",
            "https://user@yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin",
            "https://yury-g.github.io:8443/OpenToy-Coursework/installer/releases/fw.bin",
            "https://yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin?q=1",
            "https://yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin#frag",
            "https://yury-g.github.io/OpenToy-Coursework/installer/releases//fw.bin",
            "https://yury-g.github.io/OpenToy-Coursework/unrelated/fw.bin",
        )
        for bad_url in bad_urls:
            bad_u = json.loads(json.dumps(manifest))
            bad_u["artifact"]["url"] = bad_url
            self.assertFalse(release_crypto.verify_manifest(bad_u, trust, allow_ci_keys=True).ok, f"Should reject URL: {bad_url}")

        # Wrong board / revision / layout rejected; missing device identity rejected
        wrong_target = dict(nesso_target, boardId="waveshare-1.85c-rev2")
        self.assertFalse(release_crypto.verify_manifest(manifest, trust, allow_ci_keys=True, expected_target=wrong_target).ok)
        self.assertFalse(release_crypto.verify_manifest(manifest, trust, allow_ci_keys=True, expected_target={"boardId": ""}).ok)

        # Oversize & unsupported schema & experimental opt-in gate
        oversize = json.loads(json.dumps(manifest))
        oversize["artifact"]["byteLength"] = oversize["target"]["appSlotSize"] + 1
        self.assertFalse(release_crypto.verify_manifest(oversize, trust, allow_ci_keys=True).ok)

        bad_schema = json.loads(json.dumps(manifest))
        bad_schema["schemaVersion"] = "opentoy.release.v99"
        self.assertFalse(release_crypto.verify_manifest(bad_schema, trust, allow_ci_keys=True).ok)

        exp = json.loads(json.dumps(manifest))
        exp["channel"] = "experimental"
        self.assertFalse(release_crypto.verify_manifest(exp, trust, allow_ci_keys=True, allow_experimental=False).ok)

        # Refuse private key generation inside Git checkout
        with self.assertRaises(ValueError):
            release_crypto.generate_keypair(ROOT / "installer/evil.pem", ROOT / "installer/evil.pub.json", "k1", "production")

    def test_03_bench_fleet_locks_backup_and_one_slot_refusal(self):
        manifest = json.loads((ROOT / "installer/releases/ci-fixture/manifest.json").read_text())
        trust = json.loads((ROOT / "installer/releases/trust-keys.json").read_text())
        artifact = (ROOT / "installer/releases/ci-fixture/opentoy-ci-fixture.bin").read_bytes()

        with tempfile.TemporaryDirectory(prefix="bench-fleet-test-") as td:
            td_path = Path(td)
            bkp = td_path / "bkp.bin"
            bkp.write_bytes(b"\xe9\x04\x02\x20" + b"\x00" * 1020)
            bkp_sha = hashlib.sha256(bkp.read_bytes()).hexdigest()

            dev_1slot = {
                "deviceId": "round-185c-test",
                "boardId": "waveshare-1.85c-rev2",
                "revision": "Rev 2",
                "chip": "esp32s3",
                "partitionLayout": {"layoutId": "factory_3m_1slot", "appSlotOffset": "0x10000", "dualSlotOta": False},
                "bootloaderRollbackVerified": False,
                "backup": {"path": str(bkp), "byteLength": len(bkp.read_bytes()), "sha256": bkp_sha},
            }
            res_ota = bench_fleet.evaluate_usb_or_ota_plan(dev_1slot, manifest, trust, mode="ota", allow_ci_keys=True, artifact_bytes=artifact)
            self.assertFalse(res_ota.allowed)
            self.assertTrue(any("dual-slot" in r for r in res_ota.reasons))

            pwr = bench_fleet.evaluate_power_cut_gate(dev_1slot)
            self.assertFalse(pwr.allowed)

            lock_dir = td_path / "locks"
            with bench_fleet.acquire_device_lock("round-185c-test", lock_dir=lock_dir, owner="owner-a"):
                with self.assertRaises(RuntimeError):
                    with bench_fleet.acquire_device_lock("round-185c-test", lock_dir=lock_dir, owner="owner-b"):
                        pass
            self.assertEqual(list(lock_dir.glob("*.lock")), [])

    def test_04_pages_export_and_privacy_hygiene(self):
        with tempfile.TemporaryDirectory(prefix="opentoy-pages-") as td:
            out = Path(td) / "site"
            subprocess.run([sys.executable, str(ROOT / "tools/build_interactive_viewers.py"), "--output", str(out)], env=_subprocess_env(), check=True)
            self.assertTrue((out / "installer/index.html").is_file())
            self.assertTrue((out / "installer/releases/catalog.json").is_file())
            self.assertTrue((out / "installer/releases/trust-keys.json").is_file())
            self.assertTrue((out / "installer/releases/ci-fixture/manifest.json").is_file())
            self.assertTrue((out / "installer/releases/ci-fixture/opentoy-ci-fixture.bin").is_file())
            self.assertTrue((out / "LICENSE.txt").is_file())

            cat = json.loads((out / "installer/releases/catalog.json").read_text())
            self.assertEqual(cat["browserWriteTransportStatus"], "pending-readonly-preflight-only")
            for b in cat["boards"]:
                self.assertEqual(b["statusSummary"]["usbBrowser"], "readonly-preflight-only")
                self.assertFalse(b["statusSummary"]["publicProductionOffer"])

            for folder in ("installer", "tools/ota", "shared/opentoy_ota"):
                for p in (ROOT / folder).rglob("*"):
                    if p.is_file() and p.suffix in {".html", ".js", ".css", ".json", ".py", ".h", ".ino", ".md"}:
                        txt = p.read_text(errors="replace")
                        self.assertIsNone(PRIV_KEY_RE.search(txt), f"Private key leaked in {p}")
                        self.assertNotIn("/Users/", txt, f"Local home path leaked in {p}")
                        self.assertIsNone(MAC_RE.search(txt), f"Raw MAC leaked in {p}")

    def test_05_chrome_browser_ui_and_webcrypto(self):
        chrome = _find_chrome()
        self.assertIsNotNone(chrome, "Required Chrome/Chromium executable not found for mandatory browser verification")

        with tempfile.TemporaryDirectory(prefix="opentoy-web-test-") as td:
            out = Path(td) / "site"
            subprocess.run([sys.executable, str(ROOT / "tools/build_interactive_viewers.py"), "--output", str(out)], env=_subprocess_env(), check=True)

            test_html = out / "installer/_ci_test_harness.html"
            test_html.write_text(
                r"""<!doctype html>
<meta charset="utf-8">
<title>CI Harness</title>
<pre id="out">RUNNING</pre>
<script type="module">
import { evaluateInstallGate, evaluatePostBootVersion, isUrlInAllowlist } from './lib/manifest_policy.js';
import {
  FakeUsbTransport,
  WebSerialTransport,
  checkWebSerialSupport,
  parseIdentityFromSerialLine,
  formatWifiProvisionCommand,
  redactSerialLine,
} from './lib/usb_transport.js';
import { TelemetryStore, BoundedDiagnosticRunner, parseTelemetryLine } from './lib/telemetry_contract.js';

const assert = (cond, msg) => { if (!cond) throw new Error('ASSERT_FAIL: ' + msg); };
const assertRejects = async (fn, substr, label) => {
  let rejected = false;
  try {
    await fn();
  } catch (err) {
    rejected = true;
    if (substr && !String(err?.message || err).includes(substr)) {
      throw new Error(`ASSERT_FAIL (${label}): unexpected error '${err?.message || err}' (expected '${substr}')`);
    }
  }
  assert(rejected, `${label} must reject rather than succeeding silently`);
};

const [trustResp, manResp, binResp, catResp] = await Promise.all([
  fetch('./releases/trust-keys.json', { cache: 'no-store', redirect: 'error' }),
  fetch('./releases/ci-fixture/manifest.json', { cache: 'no-store', redirect: 'error' }),
  fetch('./releases/ci-fixture/opentoy-ci-fixture.bin', { cache: 'no-store', redirect: 'error' }),
  fetch('./releases/catalog.json', { cache: 'no-store', redirect: 'error' }),
]);
const trustStore = await trustResp.json();
const manifest = await manResp.json();
const binBytes = new Uint8Array(await binResp.arrayBuffer());
const catalog = await catResp.json();
assert(catalog.boards.length === 6, 'expected 6 boards in catalog');

const goodId = {
  confirmed: true,
  layoutQualified: true,
  fresh: true,
  identitySource: 'live-serial-observed',
  boardId: 'arduino-nesso-n1',
  revision: 'TPX00227-rev1',
  chip: 'esp32c6',
  layoutId: 'app3M_fat9M_16MB',
  appSlotOffset: '0x10000',
};

// 1. WebCrypto positive + production ci-key reject
const gOk = await evaluateInstallGate({ manifest, trustStore, deviceIdentity: goodId, allowCiTestKeys: true, allowSimulatedWrite: true, artifactBytes: binBytes });
assert(gOk.allowed, 'CI fixture should verify with WebCrypto');
const gProd = await evaluateInstallGate({ manifest, trustStore, deviceIdentity: goodId, allowCiTestKeys: false, allowSimulatedWrite: false, artifactBytes: binBytes });
assert(!gProd.allowed, 'CI fixture must be blocked in production mode');

// 2. Canonical URL allowlist negative checks
for (const badUrl of [
  'http://yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin',
  'https://evil.example.org/OpenToy-Coursework/installer/releases/fw.bin',
  'https://yury-g.github.io/OpenToy-Coursework/installer/releases/../../secret.bin',
  'https://yury-g.github.io/OpenToy-Coursework/installer/releases/%2e%2e/secret.bin',
  'https://yury-g.github.io/OpenToy-Coursework/installer/releases/%2Fetc/passwd',
  'https://user@yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin',
  'https://yury-g.github.io:8443/OpenToy-Coursework/installer/releases/fw.bin',
  'https://yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin?q=1',
  'https://yury-g.github.io/OpenToy-Coursework/installer/releases/fw.bin#frag',
  'https://yury-g.github.io/OpenToy-Coursework/installer/releases/',
]) {
  assert(!isUrlInAllowlist(badUrl), `URL allowlist must reject ${badUrl}`);
}

// 3. Exact observed identity non-inference: omitting rev/chip/layout MUST stay null & layoutQualified=false
const partialId = parseIdentityFromSerialLine('STATUS version=2.3.0 board=nesso_n1');
assert(partialId.confirmed === true, 'board + version identified');
assert(partialId.layoutQualified === false, 'missing rev/chip/layout/slot MUST NOT be inferred');
assert(partialId.revision === null && partialId.chip === null && partialId.layoutId === null && partialId.appSlotOffset === null, 'missing identity fields must stay null');
const gPartial = await evaluateInstallGate({ manifest, trustStore, deviceIdentity: partialId, allowCiTestKeys: true, allowSimulatedWrite: true, artifactBytes: binBytes });
assert(!gPartial.allowed, 'partial inferred identity must fail install gate');

const fullLineId = parseIdentityFromSerialLine('STATUS version=0.2.0-ref board=nesso_n1 rev=TPX00227-rev1 chip=esp32c6 layout=app3M_fat9M_16MB slot=0x10000 wifi_setup=1');
assert(fullLineId.confirmed && fullLineId.layoutQualified && fullLineId.wifiSetupCapable, 'explicit wire identity qualifies');

// 4. WebSerialTransport: read-only capability, stale identity clearing, fresh status requirement, ACKed Base64 Wi-Fi + echo redaction
const makeMockSerialPort = (responder) => {
  const listeners = [];
  let controller = null;
  let closed = false;
  const readable = new ReadableStream({
    start(ctrl) { controller = ctrl; },
    cancel() { closed = true; },
  });
  const pushLine = (txt) => {
    if (!closed && controller) controller.enqueue(new TextEncoder().encode(txt + '\n'));
  };
  const writable = new WritableStream({
    write(chunk) {
      const cmd = new TextDecoder().decode(chunk).trim();
      listeners.push(cmd);
      if (responder) responder(cmd, pushLine, controller);
    },
  });
  return {
    open: async () => {},
    close: async () => { closed = true; try { controller.close(); } catch {} },
    getInfo: () => ({}),
    readable,
    writable,
    commands: listeners,
    pushLine,
    failStream: () => { try { controller.error(new Error('USB unplug')); } catch {} },
  };
};

// Case A: Stale identity cleared on reconnect & identify rejects without fresh response after '?'
const silentPort = makeMockSerialPort(() => {});
const silentLogs = [];
const wsSilent = new WebSerialTransport({
  serialApi: { requestPort: async () => silentPort },
  onLine: (l) => silentLogs.push(l),
});
assert(wsSilent.capabilities.flashWrite === false, 'WebSerialTransport must advertise read-only flashWrite=false');
const blockedWrite = await wsSilent.runGatedInstall();
assert(!blockedWrite.ok, 'WebSerialTransport runGatedInstall must fail honestly');
await wsSilent.connect();
// Inject pre-query status without wifi capability: subsequent identify() MUST clear cached identity and fail on timeout!
silentPort.pushLine('STATUS version=1.0.0 board=nesso_n1 rev=TPX00227-rev1 chip=esp32c6 layout=app3M_fat9M_16MB slot=0x10000');
await new Promise((r) => setTimeout(r, 30));
assert(wsSilent.deviceIdentity?.confirmed === true, 'unsolicited status captured');
const staleCheck = await wsSilent.identify({ timeoutMs: 80 });
assert(!staleCheck.confirmed && wsSilent.deviceIdentity === null, 'identify() must reject stale cached identity if ? receives no fresh line');
await assertRejects(() => wsSilent.provisionWifi({ ssid: 'Lab', password: 'pw' }), 'confirm running device identity', 'unidentified wifi blocked');

// Case B: Connected capable device with echoed OT_WIFI_SET + matching ACK + disconnect clearing
let capturedCmd = '';
const ackPort = makeMockSerialPort((cmd, push) => {
  if (cmd === '?') {
    setTimeout(() => push('STATUS version=0.2.0-ref board=nesso_n1 rev=TPX00227-rev1 chip=esp32c6 layout=app3M_fat9M_16MB slot=0x10000 wifi_setup=1'), 10);
  } else if (cmd === 'OT_WIFI_OPEN') {
    setTimeout(() => push('OK OT_WIFI_WINDOW_OPEN'), 10);
  } else if (cmd.startsWith('OT_WIFI_SET ')) {
    capturedCmd = cmd;
    const reqId = cmd.split(' ')[1];
    // Simulate a manual serial echo PLUS secret leakage BEFORE the ACK to verify redaction!
    setTimeout(() => {
      push(cmd);
      push('DEBUG echoed SecretPass123');
      push(`OK OT_WIFI_PROVISIONED req=${reqId}`);
    }, 10);
  }
});
const ackLogs = [];
const wsAck = new WebSerialTransport({
  serialApi: { requestPort: async () => ackPort },
  onLine: (l) => ackLogs.push(l),
});
await wsAck.connect();
const freshId = await wsAck.identify({ timeoutMs: 500 });
assert(freshId.confirmed && freshId.wifiSetupCapable === true, 'fresh ? status observed');
const wAck = await wsAck.provisionWifi({ ssid: 'Lab 5G', password: 'SecretPass123', ackTimeoutMs: 500 });
assert(wAck.acknowledged && capturedCmd.startsWith('OT_WIFI_SET '), 'acknowledged Base64 command sent');
assert(ackLogs.every((l) => !l.includes('SecretPass123') && !l.includes('OT_WIFI_SET ')), 'echoed credentials must be redacted from logs');
ackPort.failStream();
await new Promise((r) => setTimeout(r, 30));
assert(!wsAck.connected && wsAck.deviceIdentity === null, 'stream failure clears connected + deviceIdentity');

// 5. Real rejection checks (no swallowed assert(false) inside try/catch!)
await assertRejects(() => new FakeUsbTransport({ webSerialSupported: false }).connect(), 'Web Serial API is unavailable', 'missing Web Serial');
await assertRejects(() => new FakeUsbTransport({ chooserCanceled: true }).connect(), 'canceled', 'canceled chooser');
await assertRejects(
  async () => {
    const fNoWifi = new FakeUsbTransport({ identity: { ...goodId, version: '2.3.0', wifiSetupCapable: false } });
    await fNoWifi.connect();
    await fNoWifi.identify();
    await fNoWifi.provisionWifi({ ssid: 'Lab', password: 'pw' });
  },
  'does not advertise OT_WIFI_OPEN',
  'non-wifi-capable device rejection',
);
await assertRejects(
  async () => {
    const fTimeout = new FakeUsbTransport({ identity: { ...goodId, version: '2.3.0', wifiSetupCapable: true }, wifiAckTimeout: true });
    await fTimeout.connect();
    await fTimeout.identify();
    await fTimeout.provisionWifi({ ssid: 'Lab', password: 'pw' });
  },
  'Timed out waiting for device ACK',
  'unacknowledged Wi-Fi write rejection',
);

const badMan = structuredClone(manifest);
badMan.version = '9.9.9';
assert(!(await evaluateInstallGate({ manifest: badMan, trustStore, deviceIdentity: goodId, allowCiTestKeys: true, allowSimulatedWrite: true, artifactBytes: binBytes })).allowed, 'tampered manifest must fail');
const badBin = binBytes.slice();
badBin[10] ^= 0xff;
assert(!(await evaluateInstallGate({ manifest, trustStore, deviceIdentity: goodId, allowCiTestKeys: true, allowSimulatedWrite: true, artifactBytes: badBin })).allowed, 'corrupt binary must fail');

// 6. FakeUsbTransport disconnect + complete + strict post-boot version+board+freshness checks
const disc = new FakeUsbTransport({ disconnectAtByte: 256, identity: { ...goodId, version: '2.3.0' } });
await disc.connect();
await disc.identify();
const rDisc = await disc.runGatedInstall({ manifest, trustStore, artifactBytes: binBytes, gateOptions: { allowCiTestKeys: true, allowSimulatedWrite: true } });
assert(!rDisc.ok && !rDisc.stages.transferComplete, 'disconnect must fail transfer stage');

const fullFake = new FakeUsbTransport({ chunkDelayMs: 2, identity: { ...goodId, version: '2.3.0' }, postBootTelemetry: { boardId: 'arduino-nesso-n1', version: manifest.version, freshPostBoot: true } });
await fullFake.connect();
await fullFake.identify();
const rFull = await fullFake.runGatedInstall({ manifest, trustStore, artifactBytes: binBytes, gateOptions: { allowCiTestKeys: true, allowSimulatedWrite: true } });
assert(rFull.ok && rFull.stages.runningVersionConfirmed, 'complete fake transfer confirms fresh expected board + version');

// Negative post-boot cases: version-only (no boardId), stale freshPostBoot=false, stale timestamp
assert(!evaluatePostBootVersion({ expectedVersion: '1.2.3', expectedBoardId: 'arduino-nesso-n1', observedTelemetry: { version: '1.2.3', freshPostBoot: true, observedAtMs: 2000 }, rebootIssuedAtMs: 1000 }).confirmed, 'version-only post-boot telemetry must fail');
assert(!evaluatePostBootVersion({ expectedVersion: '1.2.3', expectedBoardId: 'arduino-nesso-n1', observedTelemetry: { boardId: 'arduino-nesso-n1', version: '1.2.3', freshPostBoot: false, observedAtMs: 2000 }, rebootIssuedAtMs: 1000 }).confirmed, 'non-fresh post-boot sample must fail');
assert(!evaluatePostBootVersion({ expectedVersion: '1.2.3', expectedBoardId: 'arduino-nesso-n1', observedTelemetry: { boardId: 'arduino-nesso-n1', version: '1.2.3', freshPostBoot: true, observedAtMs: 900 }, rebootIssuedAtMs: 1000 }).confirmed, 'pre-reboot sample timestamp must fail');

// 7. TelemetryStore live -> stale -> disconnected + simulated separation + bounded diagnostic
const store = new TelemetryStore();
const parsed = parseTelemetryLine('STATUS version=1.0.0 board=waveshare_185c_v2 free_heap=200000 rssi=-60 touch_errs=0 disp_errs=0');
store.applySample(parsed, { source: 'serial-live', nowMs: 1000 });
assert(store.snapshot().connectionState === 'live' && !store.snapshot().isSimulated);
assert(store.refreshFreshness(7500) === 'stale');
assert(store.refreshFreshness(17000) === 'disconnected');
store.applySample(parsed, { source: 'simulated', nowMs: 18000 });
assert(store.snapshot().isSimulated === true);

const diag = new BoundedDiagnosticRunner();
const dres = await diag.run({ sendPing: async () => ({ bytes: 256 }) });
assert(dres.completed && dres.bytesTransferred <= 4096 && dres.elapsedMs <= 5000);
assert(redactSerialLine('OT_WIFI_SET abcd SSID PASS') === '[REDACTED_WIFI_COMMAND]');
const cmdFmt = formatWifiProvisionCommand({ reqId: 'abcd1234', ssid: 'My Lab', password: 'pw' });
assert(cmdFmt.command.startsWith('OT_WIFI_SET abcd1234 '));
assert(typeof checkWebSerialSupport().secureOrigin === 'boolean');

document.getElementById('out').textContent = 'PASS_ALL_BROWSER_MODULE_TESTS';
</script>
"""
            )

            handler = functools.partial(QuietHandler, directory=str(out))
            with socketserver.TCPServer(("127.0.0.1", 0), handler) as httpd:
                port = httpd.server_address[1]
                t = threading.Thread(target=httpd.serve_forever, daemon=True)
                t.start()
                try:
                    for vw, vh in ((1280, 900), (390, 844)):
                        proc = subprocess.run(
                            [
                                chrome,
                                "--headless=new",
                                "--disable-gpu",
                                "--no-sandbox",
                                f"--window-size={vw},{vh}",
                                "--virtual-time-budget=3500",
                                "--dump-dom",
                                f"http://127.0.0.1:{port}/installer/index.html",
                            ],
                            capture_output=True,
                            text=True,
                            timeout=20,
                        )
                        self.assertEqual(proc.returncode, 0, proc.stderr)
                        self.assertIn("Arduino Nesso N1", proc.stdout)
                        self.assertIn("Browser Flashing Pending", proc.stdout)
                        self.assertIn("readonly-preflight-only", proc.stdout)
                        self.assertNotIn("Origin: insecure", proc.stdout)

                    proc_mod = subprocess.run(
                        [
                            chrome,
                            "--headless=new",
                            "--disable-gpu",
                            "--no-sandbox",
                            "--virtual-time-budget=3500",
                            "--dump-dom",
                            f"http://127.0.0.1:{port}/installer/_ci_test_harness.html",
                        ],
                        capture_output=True,
                        text=True,
                        timeout=20,
                    )
                    self.assertEqual(proc_mod.returncode, 0, proc_mod.stderr)
                    self.assertIn("PASS_ALL_BROWSER_MODULE_TESTS", proc_mod.stdout, proc_mod.stdout + "\n" + proc_mod.stderr)
                finally:
                    httpd.shutdown()

    def test_06_node_module_smoke_optional(self):
        if not _node_works():
            self.skipTest("Optional Node runtime unavailable (Chrome suite already verified all ES modules)")
        node = shutil.which("node")
        with tempfile.TemporaryDirectory(prefix="opentoy-node-test-") as td:
            out = Path(td) / "site"
            subprocess.run([sys.executable, str(ROOT / "tools/build_interactive_viewers.py"), "--output", str(out)], env=_subprocess_env(), check=True)
            node_script = out / "_node_test.mjs"
            node_script.write_text(
                """
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { evaluateInstallGate, evaluatePostBootVersion } from './installer/lib/manifest_policy.js';
import { FakeUsbTransport } from './installer/lib/usb_transport.js';

const trustStore = JSON.parse(fs.readFileSync('./installer/releases/trust-keys.json', 'utf8'));
const manifest = JSON.parse(fs.readFileSync('./installer/releases/ci-fixture/manifest.json', 'utf8'));
const binBytes = new Uint8Array(fs.readFileSync('./installer/releases/ci-fixture/opentoy-ci-fixture.bin'));
const goodId = {
  confirmed: true, layoutQualified: true, fresh: true, identitySource: 'live-serial-observed',
  boardId: 'arduino-nesso-n1', revision: 'TPX00227-rev1', chip: 'esp32c6', layoutId: 'app3M_fat9M_16MB', appSlotOffset: '0x10000',
};
const gOk = await evaluateInstallGate({ manifest, trustStore, deviceIdentity: goodId, allowCiTestKeys: true, allowSimulatedWrite: true, artifactBytes: binBytes });
assert.equal(gOk.allowed, true);
const gProd = await evaluateInstallGate({ manifest, trustStore, deviceIdentity: goodId, allowCiTestKeys: false, allowSimulatedWrite: false, artifactBytes: binBytes });
assert.equal(gProd.allowed, false);
const fake = new FakeUsbTransport({ identity: { ...goodId, version: '2.3.0', wifiSetupCapable: true }, postBootTelemetry: { boardId: 'arduino-nesso-n1', version: manifest.version, freshPostBoot: true } });
await fake.connect();
await fake.identify();
const rFull = await fake.runGatedInstall({ manifest, trustStore, artifactBytes: binBytes, gateOptions: { allowCiTestKeys: true, allowSimulatedWrite: true } });
assert.equal(rFull.ok, true);
assert.equal(evaluatePostBootVersion({ expectedVersion: manifest.version, expectedBoardId: 'arduino-nesso-n1', observedTelemetry: { version: manifest.version, freshPostBoot: true } }).confirmed, false);
console.log('PASS_NODE_WEBCRYPTO_MODULES');
"""
            )
            p_node = subprocess.run([node, str(node_script)], cwd=str(out), capture_output=True, text=True, check=True)
            self.assertIn("PASS_NODE_WEBCRYPTO_MODULES", p_node.stdout)


if __name__ == "__main__":
    unittest.main(verbosity=2)
