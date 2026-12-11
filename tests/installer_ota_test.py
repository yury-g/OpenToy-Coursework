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
import struct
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
            self.assertTrue((out / "installer/lib/esptool_adapter.js").is_file())
            self.assertTrue((out / "installer/vendor/esptool-js/bundle.js").is_file())
            self.assertTrue((out / "installer/vendor/esptool-js/LICENSE.txt").is_file())
            self.assertTrue((out / "installer/vendor/esptool-js/PROVENANCE.json").is_file())
            self.assertTrue((out / "LICENSE.txt").is_file())

            prov = json.loads((out / "installer/vendor/esptool-js/PROVENANCE.json").read_text())
            self.assertEqual(prov["package"], "esptool-js")
            self.assertEqual(prov["version"], "0.7.1")
            self.assertEqual(prov["license"], "Apache-2.0")
            self.assertEqual(
                hashlib.sha256((out / "installer/vendor/esptool-js/bundle.js").read_bytes()).hexdigest(),
                prov["files"]["bundle.js"]["sha256"],
            )
            self.assertEqual(
                hashlib.sha256((out / "installer/vendor/esptool-js/LICENSE.txt").read_bytes()).hexdigest(),
                prov["files"]["LICENSE.txt"]["sha256"],
            )

            cat = json.loads((out / "installer/releases/catalog.json").read_text())
            self.assertEqual(cat["browserWriteTransportStatus"], "adapter-implemented-production-release-pending")
            by_id = {b["boardId"]: b for b in cat["boards"]}
            self.assertEqual(by_id["waveshare-1.85c-rev2"]["statusSummary"]["usbBrowser"], "adapter-ready-no-prod-release")
            self.assertEqual(
                by_id["waveshare-1.85c-rev2"]["browserTransportProfile"]["expectedPartitionTableSha256"],
                "290d1cd80e9e1e4f00f0f82f893f7ec675db596c03f2af0da0ac0e43cc796c63",
            )
            for b in cat["boards"]:
                self.assertIn(b["statusSummary"]["usbBrowser"], {"readonly-preflight-only", "adapter-ready-no-prod-release"})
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
import { evaluateInstallGate, evaluatePostBootVersion, isUrlInAllowlist, canonicalizePayload, sha256Hex } from './lib/manifest_policy.js';
import {
  FakeUsbTransport,
  WebSerialTransport,
  checkWebSerialSupport,
  parseIdentityFromSerialLine,
  formatWifiProvisionCommand,
  redactSerialLine,
} from './lib/usb_transport.js';
import { TelemetryStore, BoundedDiagnosticRunner, parseTelemetryLine } from './lib/telemetry_contract.js';
import { EsptoolAppSlotAdapter, parseEspPartitionTable, evaluateRomSecurityInfo } from './lib/esptool_adapter.js';
import * as EsptoolPkg from './vendor/esptool-js/bundle.js';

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

const fullLineId = parseIdentityFromSerialLine('STATUS version=2.4.0-ota-rc1 board=nesso_n1 rev=TPX00227-rev1 chip=esp32c6 layout=app3M_fat9M_16MB slot=0x10000 inactive=0x310000 dual_ota=1 pending_verify=0 rollback_verified=0 ota_stage=0 ota_trust=unprovisioned wifi_setup=1 wifi_opt_in=0 wifi_creds=none');
assert(fullLineId.confirmed && fullLineId.layoutQualified && fullLineId.wifiSetupCapable && fullLineId.dualSlotOta === true && fullLineId.boardId === 'arduino-nesso-n1', 'explicit Nesso v2.4.0 OTA wire identity qualifies');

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
assert(wsSilent.capabilities.flashWrite === true && wsSilent.capabilities.appSlotOnly === true && wsSilent.capabilities.fullEraseForbidden === true, 'WebSerialTransport advertises bounded app-slot capabilities');
assert(typeof EsptoolPkg.ESPLoader === 'function' && typeof EsptoolPkg.Transport === 'function', 'Same-origin esptool-js@0.7.1 bundle exports ESPLoader & Transport');
const blockedWrite = await wsSilent.runGatedInstall();
assert(!blockedWrite.ok, 'WebSerialTransport runGatedInstall must fail when disconnected');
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

// 8. Real EsptoolAppSlotAdapter unit & state-machine tests with recording injected loader
const makePtBytes = (entries) => {
  const buf = new Uint8Array(4096);
  buf.fill(0xff);
  const dv = new DataView(buf.buffer);
  let off = 0;
  for (const e of entries) {
    dv.setUint16(off, 0x50aa, true);
    buf[off + 2] = e.type;
    buf[off + 3] = e.subtype;
    dv.setUint32(off + 4, e.offset, true);
    dv.setUint32(off + 8, e.size, true);
    const lbl = new TextEncoder().encode(e.label);
    buf.fill(0, off + 12, off + 28);
    buf.set(lbl.subarray(0, 15), off + 12);
    dv.setUint32(off + 28, e.flags || 0, true);
    off += 32;
  }
  dv.setUint16(off, 0xebeb, true); // MD5 terminator entry
  return buf;
};
const validPtBytes = makePtBytes([
  { type: 0x01, subtype: 0x02, offset: 0x9000, size: 0x6000, label: 'nvs' },
  { type: 0x00, subtype: 0x00, offset: 0x10000, size: 0x300000, label: 'factory' },
  { type: 0x01, subtype: 0x81, offset: 0x310000, size: 0x84000, label: 'flash_test' },
  { type: 0x01, subtype: 0x82, offset: 0x394000, size: 0x5c3000, label: 'model' },
]);
const ptParsed = await parseEspPartitionTable(validPtBytes);
assert(ptParsed.ok && ptParsed.entries.length === 4 && ptParsed.entries[1].isApp && ptParsed.entries[1].label === 'factory', 'Partition table decoder parses all 4 entries');
assert(!evaluateRomSecurityInfo({ flags: 1, flashCryptCnt: 0, parsedFlags: { SECURE_BOOT_EN: true, SECURE_DOWNLOAD_ENABLE: false, DIS_USB: false } }).ok, 'SECURE_BOOT_EN must block flash');
assert(!evaluateRomSecurityInfo({ flags: 0, flashCryptCnt: 1, parsedFlags: { SECURE_BOOT_EN: false, SECURE_DOWNLOAD_ENABLE: false, DIS_USB: false } }).ok, 'flashCryptCnt != 0 must block flash');

// Generate ephemeral test production-tier ECDSA P-256 keypair strictly in-memory for testing the adapter
const testKp = await crypto.subtle.generateKey({ name: 'ECDSA', namedCurve: 'P-256' }, true, ['sign', 'verify']);
const pubJwk = await crypto.subtle.exportKey('jwk', testKp.publicKey);
const prodTrustStore = { keys: [{ keyId: 'test-prod-185c', algorithm: 'ecdsa-p256-sha256', trustTier: 'production', jwk: pubJwk }] };

const signTestManifest = async (overrides = {}, binPayload = null) => {
  const fw = binPayload || new Uint8Array(512).fill(0x5a);
  if (!binPayload) fw[0] = 0xe9;
  const fwSha = await sha256Hex(fw);
  const man = {
    schemaVersion: 'opentoy.release.v1',
    releaseId: 'test-185c-prod-2.0.0',
    channel: 'stable',
    version: '2.0.0',
    publishedAt: '2026-12-11T00:00:00Z',
    target: {
      boardId: 'waveshare-1.85c-rev2',
      revision: 'Rev 2',
      chip: 'esp32s3',
      usbRoute: 'hwcdc',
      layoutId: 'factory_3m_1slot',
      appSlotOffset: '0x10000',
      appSlotSize: 3145728,
      dualSlotOta: false,
    },
    artifact: {
      url: 'https://yury-g.github.io/OpenToy-Coursework/installer/releases/test-185c.bin',
      byteLength: fw.length,
      sha256: fwSha,
      imageMagic: '0xe9',
    },
    provenance: { repository: 'https://github.com/yury-g/OpenToy-Coursework', verificationStage: 'bench-qualified' },
    security: { algorithm: 'ecdsa-p256-sha256', keyId: 'test-prod-185c', trustTier: 'production' },
    ...overrides,
  };
  const sigBuf = await crypto.subtle.sign({ name: 'ECDSA', hash: { name: 'SHA-256' } }, testKp.privateKey, canonicalizePayload(man));
  let bStr = '';
  for (const b of new Uint8Array(sigBuf)) bStr += String.fromCharCode(b);
  man.signature = btoa(bStr);
  return { manifest: man, fw };
};

const makeRecordingEnv = ({
  preId = null,
  postId = null,
  romChip = 'ESP32-S3',
  isStub = true,
  romMac = 'aa:bb:cc:dd:ee:01',
  romVid = 0x303a,
  romPid = 0x1001,
  secInfo = { flags: 0, flashCryptCnt: 0, parsedFlags: { SECURE_BOOT_EN: false, SECURE_DOWNLOAD_ENABLE: false, DIS_USB: false } },
  ptData = validPtBytes,
  readbackTransform = (b) => new Uint8Array(b),
  throwInWrite = null,
  nowStart = 5000,
} = {}) => {
  const calls = [];
  let clock = nowStart;
  const mockPort = { getInfo: () => ({ usbVendorId: 0x303a, usbProductId: 0x1001 }) };
  const preIdentity = preId || {
    confirmed: true,
    layoutQualified: true,
    fresh: true,
    identitySource: 'live-serial-observed',
    observedAtMs: 4900,
    boardId: 'waveshare-1.85c-rev2',
    revision: 'Rev 2',
    chip: 'esp32s3',
    layoutId: 'factory_3m_1slot',
    appSlotOffset: '0x10000',
    version: '1.0.0',
    rawKv: { mac: 'aa:bb:cc:dd:ee:01' },
  };
  const postIdentity = postId || {
    confirmed: true,
    layoutQualified: true,
    fresh: true,
    observedAtMs: 5200,
    boardId: 'waveshare-1.85c-rev2',
    version: '2.0.0',
  };
  let idCount = 0;
  const serialDriver = {
    connected: true,
    async identify() {
      idCount += 1;
      calls.push(['serial.identify', idCount]);
      return idCount === 1 ? preIdentity : postIdentity;
    },
    async suspendForRom() { calls.push(['serial.suspendForRom']); },
    async resumeAfterRom() { calls.push(['serial.resumeAfterRom']); },
  };
  let lastWriteOpts = null;
  const stats = { writeFlashCalls: 0, eraseFlashCalls: 0, eraseRegionCalls: 0, afterCalls: 0 };
  const mockTransport = {
    getVid: () => romVid,
    getPid: () => romPid,
    async disconnect() { calls.push(['transport.disconnect']); },
  };
  const mockLoader = {
    IS_STUB: isStub,
    chip: {
      CHIP_NAME: romChip,
      async readMac() { calls.push(['loader.readMac']); return romMac; },
    },
    async main(mode) { calls.push(['loader.main', mode]); },
    async getSecurityInfo() { calls.push(['loader.getSecurityInfo']); return secInfo; },
    async readFlash(addr, size) {
      calls.push(['loader.readFlash', addr, size]);
      if (addr === 0x8000) return ptData;
      return readbackTransform(lastWriteOpts.fileArray[0].data);
    },
    async writeFlash(opts) {
      stats.writeFlashCalls += 1;
      lastWriteOpts = opts;
      calls.push(['loader.writeFlash', opts.fileArray[0].address, opts.fileArray[0].data.length, opts.eraseAll]);
      if (throwInWrite) throw throwInWrite;
    },
    async eraseFlash() { stats.eraseFlashCalls += 1; calls.push(['loader.eraseFlash']); },
    async eraseRegion() { stats.eraseRegionCalls += 1; calls.push(['loader.eraseRegion']); },
    async after(mode) { stats.afterCalls += 1; clock += 100; calls.push(['loader.after', mode]); },
  };
  const profile = {
    resetMode: 'usb_reset',
    expectedPartitionTableSha256: ptParsed.sha256,
    expectedAppPartitionLabel: 'factory',
    expectedAppOffset: '0x10000',
    expectedMac: 'aa:bb:cc:dd:ee:01',
  };
  const adapter = new EsptoolAppSlotAdapter({
    port: mockPort,
    serialDriver,
    targetProfile: profile,
    transportFactory: () => mockTransport,
    loaderFactory: () => mockLoader,
    nowFn: () => clock,
  });
  return { adapter, calls, stats, getLastWriteOpts: () => lastWriteOpts };
};

const goodBackup = { confirmed: true, backupVerified: true, recoveryGuideReviewed: true };
const { manifest: prodMan185c, fw: prodFw185c } = await signTestManifest();

// A. Pre-flash negative gate tests (ALL must block with ZERO writeFlash/eraseFlash/eraseRegion!)
{
  const e1 = makeRecordingEnv();
  const r1 = await e1.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: { confirmed: true, backupVerified: false, recoveryGuideReviewed: true } });
  assert(!r1.ok && r1.state === 'blocked_before_write' && !r1.recoveryRequired && e1.stats.writeFlashCalls === 0 && e1.calls.length === 0, 'Unverified backup blocks before ROM access');

  const eCi = makeRecordingEnv({ preId: { confirmed: true, layoutQualified: true, fresh: true, identitySource: 'live-serial-observed', boardId: 'arduino-nesso-n1', revision: 'TPX00227-rev1', chip: 'esp32c6', layoutId: 'app3M_fat9M_16MB', appSlotOffset: '0x10000', version: '2.3.0' } });
  const rCi = await eCi.adapter.flashAppSlot({ manifest, trustStore, artifactBytes: binBytes, backupReview: goodBackup });
  assert(!rCi.ok && rCi.state === 'blocked_before_write' && eCi.stats.writeFlashCalls === 0 && !eCi.calls.some((c) => c[0] === 'loader.main'), 'CI fixture rejected before ROM sync');

  const eStale = makeRecordingEnv({ preId: { confirmed: true, layoutQualified: true, fresh: false, boardId: 'waveshare-1.85c-rev2', revision: 'Rev 2', chip: 'esp32s3', layoutId: 'factory_3m_1slot', appSlotOffset: '0x10000', version: '1.0.0' } });
  const rStale = await eStale.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!rStale.ok && rStale.state === 'blocked_before_write' && eStale.stats.writeFlashCalls === 0, 'Stale pre-flash identity blocks write');

  const eChip = makeRecordingEnv({ romChip: 'ESP32-C6' });
  const rChip = await eChip.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!rChip.ok && rChip.state === 'blocked_before_write' && eChip.stats.writeFlashCalls === 0, 'ROM chip mismatch blocks write');

  const eVid = makeRecordingEnv({ romPid: 0x9999 });
  const rVid = await eVid.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!rVid.ok && rVid.state === 'blocked_before_write' && eVid.stats.writeFlashCalls === 0, 'USB PID change in ROM blocks write');

  const eMac = makeRecordingEnv({ romMac: 'aa:bb:cc:dd:ee:ff' });
  const rMac = await eMac.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!rMac.ok && rMac.state === 'blocked_before_write' && eMac.stats.writeFlashCalls === 0, 'ROM MAC mismatch blocks write');

  const eSec = makeRecordingEnv({ secInfo: { flags: 1, flashCryptCnt: 0, parsedFlags: { SECURE_BOOT_EN: true, SECURE_DOWNLOAD_ENABLE: false, DIS_USB: false } } });
  const rSec = await eSec.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!rSec.ok && rSec.state === 'blocked_before_write' && eSec.stats.writeFlashCalls === 0, 'ROM secure boot blocks write');

  const badPt = validPtBytes.slice();
  badPt[50] ^= 0x01;
  const ePt = makeRecordingEnv({ ptData: badPt });
  const rPt = await ePt.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!rPt.ok && rPt.state === 'blocked_before_write' && ePt.stats.writeFlashCalls === 0, 'Partition table digest mismatch blocks write');

  const { manifest: nvsMan, fw: nvsFw } = await signTestManifest({ target: { ...prodMan185c.target, appSlotOffset: '0x9000', appSlotSize: 0x6000 } });
  const eNvs = makeRecordingEnv({ preId: { confirmed: true, layoutQualified: true, fresh: true, identitySource: 'live-serial-observed', boardId: 'waveshare-1.85c-rev2', revision: 'Rev 2', chip: 'esp32s3', layoutId: 'factory_3m_1slot', appSlotOffset: '0x9000', version: '1.0.0', rawKv: { mac: 'aa:bb:cc:dd:ee:01' } } });
  const rNvs = await eNvs.adapter.flashAppSlot({ manifest: nvsMan, trustStore: prodTrustStore, artifactBytes: nvsFw, backupReview: goodBackup });
  assert(!rNvs.ok && rNvs.state === 'blocked_before_write' && eNvs.stats.writeFlashCalls === 0, 'Non-app <0x10000 NVS offset blocked');
}

// B. Full happy path with recording loader call-order & write option verification
{
  const envOk = makeRecordingEnv();
  const resOk = await envOk.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(resOk.ok && resOk.state === 'verified_complete' && !resOk.recoveryRequired && !resOk.canAutoRetryWrite, 'Full happy path succeeds cleanly');
  assert(envOk.stats.writeFlashCalls === 1 && envOk.stats.eraseFlashCalls === 0 && envOk.stats.eraseRegionCalls === 0 && envOk.stats.afterCalls === 1, 'Bounded single app write only, zero full erase');
  const wOpts = envOk.getLastWriteOpts();
  assert(wOpts.eraseAll === false && wOpts.flashSize === 'keep' && wOpts.flashMode === 'keep' && wOpts.flashFreq === 'keep' && wOpts.compress === true && wOpts.fileArray.length === 1 && wOpts.fileArray[0].address === 0x10000, 'writeFlash options strictly bounded to app0');
  const callNames = envOk.calls.map((c) => c[0]);
  assert(callNames.indexOf('loader.getSecurityInfo') < callNames.indexOf('loader.writeFlash') && callNames.indexOf('loader.readFlash') < callNames.indexOf('loader.writeFlash') && callNames.indexOf('loader.writeFlash') < callNames.lastIndexOf('loader.readFlash') && callNames.lastIndexOf('loader.readFlash') < callNames.indexOf('loader.after'), 'Strict lifecycle ordering verified');
}

// C. Post-intent disconnect during write -> unknown/recovery state & NO auto-retry!
{
  const envDrop = makeRecordingEnv({ throwInWrite: new Error('USB cable disconnected mid-write') });
  const resDrop = await envDrop.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!resDrop.ok && resDrop.state === 'failed_post_intent_unknown_recovery' && resDrop.recoveryRequired && !resDrop.canAutoRetryWrite && envDrop.stats.writeFlashCalls === 1, 'Post-intent write loss sets unknown/recovery');
  const retryBlocked = await envDrop.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!retryBlocked.ok && retryBlocked.recoveryRequired && envDrop.stats.writeFlashCalls === 1, 'Auto-write retry after post-intent failure is refused');
}

// D. Exact byte readback mismatch -> recovery required, hard_reset skipped
{
  const envMismatch = makeRecordingEnv({
    readbackTransform: (b) => { const c = new Uint8Array(b); c[b.length - 1] ^= 0x01; return c; },
  });
  const resMm = await envMismatch.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!resMm.ok && resMm.state === 'failed_post_intent_unknown_recovery' && resMm.recoveryRequired && !resMm.canAutoRetryWrite && envMismatch.stats.afterCalls === 0, 'Readback 1-byte mismatch enters recovery without reboot');
}

// E. Post-boot wrong version / wrong board / stale timestamp -> recovery required
for (const badPost of [
  { confirmed: true, fresh: true, observedAtMs: 5200, boardId: 'waveshare-1.85c-rev2', version: '1.0.0' },
  { confirmed: true, fresh: true, observedAtMs: 5200, boardId: 'arduino-nesso-n1', version: '2.0.0' },
  { confirmed: true, fresh: true, observedAtMs: 4999, boardId: 'waveshare-1.85c-rev2', version: '2.0.0' },
]) {
  const envBadBoot = makeRecordingEnv({ postId: badPost });
  const resBadBoot = await envBadBoot.adapter.flashAppSlot({ manifest: prodMan185c, trustStore: prodTrustStore, artifactBytes: prodFw185c, backupReview: goodBackup });
  assert(!resBadBoot.ok && resBadBoot.state === 'failed_post_intent_unknown_recovery' && resBadBoot.recoveryRequired && !resBadBoot.canAutoRetryWrite, 'Bad post-boot confirmation triggers unknown/recovery');
}

document.getElementById('out').textContent = 'PASS_ALL_BROWSER_MODULE_TESTS';
</script>
"""
            )

            student_flow_html = out / "installer/_ci_student_flow_harness.html"
            student_flow_html.write_text(
                r"""<!doctype html>
<meta charset="utf-8">
<title>Student Install DOM Flow Harness</title>
<pre id="flow-out">RUNNING</pre>
<div id="app-mount"></div>
<script type="module">
globalThis.__OPENTOY_DISABLE_AUTO_INIT__ = true;
import { createInstallerApp } from './app.js';
import { canonicalizePayload, sha256Hex } from './lib/manifest_policy.js';

const assert = (cond, msg) => { if (!cond) throw new Error('FLOW_ASSERT_FAIL: ' + msg); };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const waitUntil = async (fn, timeoutMs = 2000, label = 'condition') => {
  const t0 = Date.now();
  while (Date.now() - t0 < timeoutMs) {
    if (fn()) return;
    await sleep(10);
  }
  throw new Error('TIMEOUT waiting for ' + label);
};

const indexHtmlText = await (await fetch('./index.html', { cache: 'no-store' })).text();
const realDoc = new DOMParser().parseFromString(indexHtmlText, 'text/html');
const baseMarkup =
  (realDoc.querySelector('header.topbar')?.outerHTML || '') +
  (realDoc.querySelector('main.container')?.outerHTML || '') +
  (realDoc.querySelector('#dialog-experimental')?.outerHTML || '') +
  (realDoc.querySelector('footer.footer')?.outerHTML || '');

const [realCatalogResp, realTrustResp] = await Promise.all([
  fetch('./releases/catalog.json', { cache: 'no-store' }),
  fetch('./releases/trust-keys.json', { cache: 'no-store' }),
]);
const realCatalog = await realCatalogResp.json();
const realTrust = await realTrustResp.json();

// Build valid 4096-byte 1.85C partition table (matching 290d1cd80e9e1e4f00f0f82f893f7ec675db596c03f2af0da0ac0e43cc796c63 format + valid MD5 terminator)
const makePtBytes = () => {
  const buf = new Uint8Array(4096).fill(0xff);
  const dv = new DataView(buf.buffer);
  const entries = [
    { type: 0x01, subtype: 0x02, offset: 0x9000, size: 0x6000, label: 'nvs' },
    { type: 0x00, subtype: 0x00, offset: 0x10000, size: 0x300000, label: 'factory' },
    { type: 0x01, subtype: 0x81, offset: 0x310000, size: 0x84000, label: 'flash_test' },
    { type: 0x01, subtype: 0x82, offset: 0x394000, size: 0x5c3000, label: 'model' },
  ];
  let off = 0;
  for (const e of entries) {
    dv.setUint16(off, 0x50aa, true);
    buf[off + 2] = e.type;
    buf[off + 3] = e.subtype;
    dv.setUint32(off + 4, e.offset, true);
    dv.setUint32(off + 8, e.size, true);
    buf.fill(0, off + 12, off + 28);
    buf.set(new TextEncoder().encode(e.label), off + 12);
    off += 32;
  }
  dv.setUint16(off, 0xebeb, true);
  return buf;
};
const ptBytes = makePtBytes();
const ptSha = await sha256Hex(ptBytes);

// Ephemeral production-tier P-256 test keypair + synthetic firmware for DOM button tests
const kp = await crypto.subtle.generateKey({ name: 'ECDSA', namedCurve: 'P-256' }, true, ['sign', 'verify']);
const prodTrust = {
  schemaVersion: 'opentoy.trust-keys.v1',
  keys: [{ keyId: 'dom-test-prod-1', algorithm: 'ecdsa-p256-sha256', trustTier: 'production', jwk: await crypto.subtle.exportKey('jwk', kp.publicKey) }],
};
const fwBytes = new Uint8Array(512).fill(0x5a);
fwBytes[0] = 0xe9;
const fwSha = await sha256Hex(fwBytes);

const makeSignedManifest = async (overrides = {}) => {
  const m = {
    schemaVersion: 'opentoy.release.v1',
    releaseId: 'dom-185c-prod-2.0.0',
    channel: 'classroom-pinned',
    version: '2.0.0',
    publishedAt: '2026-12-11T00:00:00Z',
    target: {
      boardId: 'waveshare-1.85c-rev2',
      revision: 'Rev 2',
      chip: 'esp32s3',
      usbRoute: 'hwcdc',
      layoutId: 'factory_3m_1slot',
      appSlotOffset: '0x10000',
      appSlotSize: 3145728,
      dualSlotOta: false,
    },
    artifact: {
      url: 'https://yury-g.github.io/OpenToy-Coursework/installer/releases/dom-185c-prod-2.0.0.bin',
      byteLength: fwBytes.length,
      sha256: fwSha,
      imageMagic: '0xe9',
    },
    provenance: { repository: 'https://github.com/yury-g/OpenToy-Coursework', verificationStage: 'bench-qualified' },
    security: { algorithm: 'ecdsa-p256-sha256', keyId: 'dom-test-prod-1', trustTier: 'production' },
    ...overrides,
  };
  const sig = new Uint8Array(await crypto.subtle.sign({ name: 'ECDSA', hash: { name: 'SHA-256' } }, kp.privateKey, canonicalizePayload(m)));
  let binStr = '';
  for (const b of sig) binStr += String.fromCharCode(b);
  m.signature = btoa(binStr);
  return m;
};

const makeHarnessInstance = ({
  catalogObj,
  trustObj,
  manifestObj = null,
  manifestPath = './releases/dom-185c-manifest.json',
  binaryData = fwBytes,
  manifestRedirected = false,
  artifactContentLength = null,
  romPtBytes = ptBytes,
  postVersionAfterReset = '2.0.0',
  onWriteFlash = null,
} = {}) => {
  document.getElementById('app-mount').innerHTML = baseMarkup;
  let currentVersion = '1.0.0';
  let writeFlashCalls = 0;
  let eraseFlashCalls = 0;
  let eraseRegionCalls = 0;
  let romMainCalls = 0;
  let afterCalls = 0;
  let lastWriteOpts = null;
  let clock = 5000;
  let binaryFetchCount = 0;

  let portOpen = false;
  let rxCtrl = null;
  let curReadable = null;
  let curWritable = null;

  const pushSerial = (txt) => {
    if (portOpen && rxCtrl) {
      rxCtrl.enqueue(new TextEncoder().encode(txt + '\n'));
    }
  };
  const mockPort = {
    getInfo: () => ({ usbVendorId: 0x303a, usbProductId: 0x1001 }),
    get readable() { return curReadable; },
    get writable() { return curWritable; },
    async open() {
      portOpen = true;
      curReadable = new ReadableStream({ start(c) { rxCtrl = c; } });
      curWritable = new WritableStream({
        write(chunk) {
          const cmd = new TextDecoder().decode(chunk).trim();
          if (cmd === '?') {
            setTimeout(() => {
              clock += 20;
              pushSerial(`STATUS version=${currentVersion} board=waveshare_185c_v2 rev="Rev 2" chip=esp32s3 layout=factory_3m_1slot slot=0x10000 mac=aa:bb:cc:dd:ee:01`);
            }, 5);
          }
        },
      });
    },
    async close() {
      portOpen = false;
      curReadable = null;
      curWritable = null;
      try { rxCtrl?.close(); } catch {}
    },
  };

  const mockTransport = {
    getVid: () => 0x303a,
    getPid: () => 0x1001,
    async disconnect() { portOpen = false; curReadable = null; curWritable = null; },
  };
  const mockLoader = {
    IS_STUB: true,
    chip: { CHIP_NAME: 'ESP32-S3', async readMac() { return 'aa:bb:cc:dd:ee:01'; } },
    async main() { romMainCalls += 1; },
    async getSecurityInfo() { return { flags: 0, flashCryptCnt: 0, parsedFlags: { SECURE_BOOT_EN: false, SECURE_DOWNLOAD_ENABLE: false, DIS_USB: false } }; },
    async readFlash(addr) { return addr === 0x8000 ? romPtBytes : lastWriteOpts.fileArray[0].data; },
    async writeFlash(opts) {
      writeFlashCalls += 1;
      lastWriteOpts = opts;
      if (onWriteFlash) await onWriteFlash(opts);
    },
    async eraseFlash() { eraseFlashCalls += 1; },
    async eraseRegion() { eraseRegionCalls += 1; },
    async after() { afterCalls += 1; clock += 100; currentVersion = postVersionAfterReset; },
  };

  const jsonResp = (obj) => new Response(JSON.stringify(obj), { status: 200, headers: { 'content-type': 'application/json' } });
  const fakeFetch = async (url) => {
    const u = String(url);
    if (u.endsWith('/releases/catalog.json') || u === './releases/catalog.json') return jsonResp(catalogObj);
    if (u.endsWith('/releases/trust-keys.json') || u === './releases/trust-keys.json') return jsonResp(trustObj);
    if (u.endsWith(manifestPath.replace(/^\./, ''))) {
      if (manifestRedirected) return { ok: true, status: 200, redirected: true, headers: new Headers(), arrayBuffer: async () => new TextEncoder().encode(JSON.stringify(manifestObj)).buffer };
      return jsonResp(manifestObj);
    }
    if (manifestObj && u === manifestObj.artifact?.url) {
      binaryFetchCount += 1;
      const hdrs = new Headers();
      if (artifactContentLength !== null) hdrs.set('content-length', String(artifactContentLength));
      return new Response(binaryData, { status: 200, headers: hdrs });
    }
    return new Response('Not found', { status: 404 });
  };

  const app = createInstallerApp({
    fetchFn: fakeFetch,
    serialApi: { requestPort: async () => mockPort },
    transportFactory: () => mockTransport,
    loaderFactory: () => mockLoader,
    nowFn: () => clock,
  });

  return {
    app,
    getStats: () => ({ writeFlashCalls, eraseFlashCalls, eraseRegionCalls, romMainCalls, afterCalls, binaryFetchCount }),
  };
};

// 1. Real public catalog: no offer -> button disabled, direct click blocked cleanly
{
  const { app, getStats } = makeHarnessInstance({ catalogObj: realCatalog, trustObj: realTrust });
  await app.init();
  const btn = document.getElementById('btn-usb-install');
  assert(btn.disabled === true && btn.textContent.includes('No Qualified Release'), 'Real catalog disables install button');
  assert(app.resolveSelectedReleaseOffer() === null, 'Real catalog resolves zero production offers');
  btn.disabled = false;
  btn.click();
  await sleep(20);
  assert(document.getElementById('usb-status-msg').textContent.includes('Blocked: no qualified production release'), 'Direct bypass click blocked');
  assert(getStats().writeFlashCalls === 0 && getStats().binaryFetchCount === 0, 'No fetch or write on blocked offer');
}

const makeQualCatalog = (relOverrides = {}) => {
  const c = structuredClone(realCatalog);
  const b = c.boards.find((x) => x.boardId === 'waveshare-1.85c-rev2');
  b.statusSummary.publicProductionOffer = true;
  b.browserTransportProfile.expectedPartitionTableSha256 = ptSha;
  c.releases = [
    {
      label: 'Qualified 1.85C v2.0.0 Test',
      boardId: 'waveshare-1.85c-rev2',
      channel: 'classroom-pinned',
      releaseId: 'dom-185c-prod-2.0.0',
      manifestPath: './releases/dom-185c-manifest.json',
      qualifiedProduction: true,
      ciTestOnly: false,
      ...relOverrides,
    },
    ...c.releases,
  ];
  return c;
};

const driveConnectIdentifyAndBackup = async () => {
  const sel = document.getElementById('select-board');
  sel.value = 'waveshare-1.85c-rev2';
  sel.dispatchEvent(new Event('change'));
  document.getElementById('btn-usb-connect').click();
  await waitUntil(() => !document.getElementById('btn-usb-identify').disabled, 1000, 'identify button enabled');
  document.getElementById('btn-usb-identify').click();
  await waitUntil(() => document.getElementById('usb-status-msg').textContent.includes('Qualified release'), 1000, 'qualified identity msg');
  const chk = document.getElementById('chk-backup-reviewed');
  chk.click();
  await sleep(10);
  assert(!document.getElementById('btn-usb-install').disabled, 'Install button enabled once qualified release + fresh identity + backup checked');
};

// 2. Fetch security & pre-write guards via real DOM clicks (cross-origin manifest, redirect, disallowed artifact URL, oversize, bad PT)
{
  const hCross = makeHarnessInstance({ catalogObj: makeQualCatalog({ manifestPath: 'https://evil.example.org/OpenToy-Coursework/installer/releases/m.json' }), trustObj: prodTrust, manifestObj: await makeSignedManifest() });
  await hCross.app.init();
  await driveConnectIdentifyAndBackup();
  document.getElementById('btn-usb-install').click();
  await waitUntil(() => document.getElementById('usb-status-msg').textContent.includes('Blocked before flash'), 1000, 'cross-origin block');
  assert(hCross.getStats().romMainCalls === 0 && hCross.getStats().writeFlashCalls === 0, 'Cross-origin manifestPath blocked before ROM');

  const hRedir = makeHarnessInstance({ catalogObj: makeQualCatalog(), trustObj: prodTrust, manifestObj: await makeSignedManifest(), manifestRedirected: true });
  await hRedir.app.init();
  await driveConnectIdentifyAndBackup();
  document.getElementById('btn-usb-install').click();
  await waitUntil(() => document.getElementById('usb-status-msg').textContent.includes('Redirects are disallowed'), 1000, 'redirect block');
  assert(hRedir.getStats().romMainCalls === 0 && hRedir.getStats().writeFlashCalls === 0, 'Redirected response blocked before ROM');

  const hOver = makeHarnessInstance({ catalogObj: makeQualCatalog(), trustObj: prodTrust, manifestObj: await makeSignedManifest(), artifactContentLength: 99999999 });
  await hOver.app.init();
  await driveConnectIdentifyAndBackup();
  document.getElementById('btn-usb-install').click();
  await waitUntil(() => document.getElementById('usb-status-msg').textContent.includes('exceeds cap'), 1000, 'oversize block');
  assert(hOver.getStats().romMainCalls === 0 && hOver.getStats().writeFlashCalls === 0, 'Oversize binary blocked before ROM');

  const badPt = ptBytes.slice();
  badPt[40] ^= 0x01;
  const hBadPt = makeHarnessInstance({ catalogObj: makeQualCatalog(), trustObj: prodTrust, manifestObj: await makeSignedManifest(), romPtBytes: badPt });
  await hBadPt.app.init();
  await driveConnectIdentifyAndBackup();
  document.getElementById('btn-usb-install').click();
  await waitUntil(() => document.getElementById('usb-status-msg').textContent.includes('Blocked before flash'), 1000, 'PT mismatch block');
  assert(hBadPt.getStats().writeFlashCalls === 0 && !hBadPt.app.getState().recoveryRequired && !document.getElementById('btn-usb-install').disabled, 'Pre-write PT refusal does not write or trap in recovery');
}

// 3. Concurrent click & selection change guard + exact readback & reboot success via real DOM buttons
{
  let releaseWrite;
  const writeGate = new Promise((r) => { releaseWrite = r; });
  const hConc = makeHarnessInstance({
    catalogObj: makeQualCatalog(),
    trustObj: prodTrust,
    manifestObj: await makeSignedManifest(),
    onWriteFlash: async () => { await writeGate; },
  });
  await hConc.app.init();
  await driveConnectIdentifyAndBackup();

  document.getElementById('btn-usb-install').click();
  await waitUntil(() => hConc.getStats().writeFlashCalls === 1, 1500, 'writeFlash entered');

  // While write is active: controls locked, second click & board switch ignored!
  assert(hConc.app.getState().installInProgress === true, 'installInProgress active');
  assert(document.getElementById('select-board').disabled === true, 'select-board disabled during write');
  assert(document.getElementById('btn-usb-install').disabled === true, 'btn-usb-install disabled during write');
  assert(document.getElementById('btn-usb-disconnect').disabled === true, 'btn-usb-disconnect disabled during write');
  document.getElementById('btn-usb-install').click();
  document.getElementById('select-board').value = 'arduino-nesso-n1';
  document.getElementById('select-board').dispatchEvent(new Event('change'));
  await sleep(20);
  assert(hConc.getStats().writeFlashCalls === 1 && hConc.app.getState().selectedBoardId === 'waveshare-1.85c-rev2', 'Concurrent click & board switch did not race or reset');

  releaseWrite();
  await waitUntil(() => document.getElementById('usb-status-msg').textContent.includes('Verified complete: waveshare-1.85c-rev2 running 2.0.0'), 2000, 'verified complete');
  const st = hConc.getStats();
  assert(st.writeFlashCalls === 1 && st.eraseFlashCalls === 0 && st.eraseRegionCalls === 0 && st.afterCalls === 1, 'Bounded single app write + readback + reboot completed');
  const passedStages = document.querySelectorAll('#stage-list li[data-ok="true"]');
  assert(passedStages.length === 7, 'All 7 DOM stages marked PASS after verified complete');
}

// 4. Post-intent write loss preserves UNKNOWN/RECOVERY state and blocks retry / selection changes
{
  const hLoss = makeHarnessInstance({
    catalogObj: makeQualCatalog(),
    trustObj: prodTrust,
    manifestObj: await makeSignedManifest(),
    onWriteFlash: async () => { throw new Error('Simulated USB disconnect during write'); },
  });
  await hLoss.app.init();
  await driveConnectIdentifyAndBackup();
  document.getElementById('btn-usb-install').click();
  await waitUntil(() => document.getElementById('usb-status-msg').textContent.includes('MANUAL RECOVERY REQUIRED'), 1500, 'manual recovery banner');

  assert(hLoss.app.getState().recoveryRequired === true, 'recoveryRequired set on post-intent loss');
  assert(document.getElementById('btn-usb-install').disabled === true && document.getElementById('btn-usb-install').textContent.includes('Manual Recovery Required'), 'Install button locked in Manual Recovery Required');
  assert(document.getElementById('select-board').disabled === true, 'Board selection locked in recovery state');

  // Even a forced click or board change event cannot clear recovery or retry write!
  document.getElementById('btn-usb-install').click();
  document.getElementById('select-board').value = 'arduino-nesso-n1';
  document.getElementById('select-board').dispatchEvent(new Event('change'));
  await sleep(20);
  assert(hLoss.getStats().writeFlashCalls === 1 && hLoss.app.getState().recoveryRequired === true, 'No auto-write retry allowed after post-intent failure');
}

document.getElementById('flow-out').textContent = 'PASS_STUDENT_DOM_FLOW_TESTS';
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
                        self.assertIn("esptool-js@0.7.1", proc.stdout)
                        self.assertIn('id="chk-backup-reviewed"', proc.stdout)
                        self.assertIn("adapter-ready-no-prod-release", proc.stdout)
                        self.assertNotIn("Origin: insecure", proc.stdout)
                        btn_m = re.search(r'<button id="btn-usb-install"[^>]*>', proc.stdout)
                        self.assertIsNotNone(btn_m)
                        self.assertIn("disabled", btn_m.group(0))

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

                    proc_flow = subprocess.run(
                        [
                            chrome,
                            "--headless=new",
                            "--disable-gpu",
                            "--no-sandbox",
                            "--virtual-time-budget=5000",
                            "--dump-dom",
                            f"http://127.0.0.1:{port}/installer/_ci_student_flow_harness.html",
                        ],
                        capture_output=True,
                        text=True,
                        timeout=20,
                    )
                    self.assertEqual(proc_flow.returncode, 0, proc_flow.stderr)
                    self.assertIn("PASS_STUDENT_DOM_FLOW_TESTS", proc_flow.stdout, proc_flow.stdout + "\n" + proc_flow.stderr)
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

    def test_07_nesso_delsarte_ota_candidate_host_suite(self):
        # Refuse any tracked or leftover private enrollment header inside the Git checkout.
        self.assertEqual(list(ROOT.rglob("NessoOtaPrivateEnrollment.h")), [], "Private Nesso enrollment header must never enter Git")

        cxx, env = _find_cxx()
        with tempfile.TemporaryDirectory(prefix="nesso-ota-host-") as td:
            bin_path = Path(td) / "test_nesso_delsarte"
            cmd = [
                cxx,
                "-std=c++17",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-I",
                str(ROOT / "shared/opentoy_ota"),
                str(ROOT / "projects/nesso-n1/delsarte-loop/tests/test_nesso_delsarte.cpp"),
                "-o",
                str(bin_path),
            ]
            subprocess.run(cmd, env=env, check=True)
            res = subprocess.run([str(bin_path)], capture_output=True, text=True, check=True)
            self.assertIn("PASS: all 8 Nesso v2.4.0-ota-rc1", res.stdout)

    def test_08_ws7_migration_and_ota_deck_host_suites(self):
        # Refuse any tracked or leftover private WS7 enrollment header inside Git.
        self.assertEqual(list(ROOT.rglob("Ws7OtaPrivateEnrollment.h")), [], "Private WS7 enrollment header must never enter Git")

        # 1. Partition migration round-trip + negative rejection + interrupted recovery simulation.
        sys.path.insert(0, str(ROOT / "tools/ota"))
        import ws7_partition_migration as wpm  # type: ignore

        orig_entries = [
            wpm.PartitionEntry("nvs", 0x01, 0x02, 0x9000, 0x5000),
            wpm.PartitionEntry("otadata", 0x01, 0x00, 0xE000, 0x2000),
            wpm.PartitionEntry("app0", 0x00, 0x10, 0x10000, 0x300000),
            wpm.PartitionEntry("spiffs", 0x01, 0x82, 0x310000, 0xE0000),
            wpm.PartitionEntry("coredump", 0x01, 0x03, 0x3F0000, 0x10000),
        ]
        orig_pt = wpm.encode_partition_table(orig_entries)
        self.assertEqual(hashlib.sha256(orig_pt).hexdigest(), wpm.INSTALLED_5ENTRY_TABLE_SHA256)

        csv_entries = wpm.parse_partition_csv(
            (ROOT / "projects/waveshare-7/delsarte-loop/partitions/ws7_dual_ota_16mb.csv").read_text()
        )
        fake_16m = bytearray(b"\xff" * wpm.FLASH_16MB_BYTES)
        fake_16m[0x0000:0x0004] = b"\xe9\x03\x02\x4f"
        fake_16m[0x8000:0x9000] = orig_pt
        fake_16m[0x9000:0x9004] = b"NVSD"
        fake_16m[0x7F0000:0x7F0004] = b"CDUP"  # historical upper data preserved
        # Historical factory otadata: sector 0 seq=1 state=UNDEFINED with valid CRC, sector 1 seq=0 unused.
        fake_16m[0xE000:0xE020] = struct.pack("<I20sII", 1, b"\xff" * 20, wpm.OTA_IMG_UNDEFINED, wpm.esp_otadata_crc32(1))
        fake_16m[0xF000:0xF020] = struct.pack("<I20sII", 0, b"\xff" * 20, wpm.OTA_IMG_UNDEFINED, 0xFFFFFFFF)

        sim = wpm.simulate_staged_migration(bytes(fake_16m), csv_entries)
        self.assertTrue(sim["ok"], sim)
        self.assertEqual(sim["executionMode"], "offline-dry-run-only")
        self.assertFalse(sim["livePreflightImplemented"])
        self.assertEqual(sim["candidateTableSha256"], wpm.EXPECTED_CANDIDATE_TABLE_SHA256)
        self.assertEqual(sim["originalImageSha256"], sim["rollbackRestoredSha256"])
        self.assertEqual(sim["parsedTargetNames"], ["nvs", "otadata", "app0", "spiffs", "coredump", "app1"])
        self.assertEqual(sim["upperNonFfPreserved"], 4)
        self.assertTrue(sim["otadataPreflight"]["ok"])

        # Sequence modulo shift (seq=2 maps to ota_0 on 1-slot vs ota_1 on 2-slot) MUST reject.
        seq2_img = bytearray(fake_16m)
        seq2_img[0xF000:0xF020] = struct.pack("<I20sII", 2, b"\xff" * 20, wpm.OTA_IMG_VALID, wpm.esp_otadata_crc32(2))
        bad_seq2 = wpm.validate_migration_plan(bytes(seq2_img), csv_entries)
        self.assertFalse(bad_seq2["ok"])
        self.assertTrue(any("modulo" in r for r in bad_seq2["reasons"]), bad_seq2)

        # Invalid/unsettled otadata states (PENDING_VERIFY, NEW, INVALID, ABORTED) and bad CRC MUST reject.
        for bad_state in (wpm.OTA_IMG_NEW, wpm.OTA_IMG_PENDING_VERIFY, wpm.OTA_IMG_INVALID, wpm.OTA_IMG_ABORTED):
            st_img = bytearray(fake_16m)
            st_img[0xE000:0xE020] = struct.pack("<I20sII", 1, b"\xff" * 20, bad_state, wpm.esp_otadata_crc32(1))
            res_st = wpm.validate_migration_plan(bytes(st_img), csv_entries)
            self.assertFalse(res_st["ok"], bad_state)

        bad_crc_img = bytearray(fake_16m)
        bad_crc_img[0xE01C:0xE020] = b"\x00\x00\x00\x00"
        self.assertFalse(wpm.validate_migration_plan(bytes(bad_crc_img), csv_entries)["ok"])

        # Candidate drift against fixed EXPECTED_CANDIDATE_TABLE_SHA256 MUST reject.
        drifted = [e if e.name != "app1" else wpm.PartitionEntry("app1", 0x00, 0x11, 0x410000, 0x300000) for e in csv_entries]
        bad_cand = wpm.validate_migration_plan(bytes(fake_16m), drifted)
        self.assertFalse(bad_cand["ok"])
        self.assertTrue(any("Candidate partition table SHA-256" in r for r in bad_cand["reasons"]), bad_cand)

        # Reject 1 non-0xFF byte in candidate app1 0x400000..0x700000
        dirty_dest = bytearray(fake_16m)
        dirty_dest[0x500000] = 0xAA
        bad_plan = wpm.validate_migration_plan(bytes(dirty_dest), csv_entries)
        self.assertFalse(bad_plan["ok"])
        self.assertTrue(any("non-blank" in r for r in bad_plan["reasons"]), bad_plan)

        # Reject wrong capacity, altered nvs partition, or mismatched table hash
        self.assertFalse(wpm.validate_migration_plan(bytes(fake_16m[:1024]), csv_entries)["ok"])
        altered = [e if e.name != "nvs" else wpm.PartitionEntry("nvs", 0x01, 0x02, 0x9000, 0x4000) for e in csv_entries]
        self.assertFalse(wpm.validate_migration_plan(bytes(fake_16m), altered)["ok"])

        # 2. Compile & run both Waveshare 7 host C++ suite and CommandDeckInput host C++ suite.
        cxx, env = _find_cxx()
        with tempfile.TemporaryDirectory(prefix="ws7-ota-host-") as td:
            ws7_bin = Path(td) / "test_ws7_delsarte"
            subprocess.run(
                [
                    cxx,
                    "-std=c++17",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-I",
                    str(ROOT / "shared/opentoy_ota"),
                    str(ROOT / "projects/waveshare-7/delsarte-loop/tests/test_ws7_delsarte.cpp"),
                    "-o",
                    str(ws7_bin),
                ],
                env=env,
                check=True,
            )
            res = subprocess.run([str(ws7_bin)], capture_output=True, text=True, check=True)
            self.assertIn("PASS: all Waveshare 7\" v1.1.0-ota-rc1", res.stdout)

            deck_bin = Path(td) / "command_deck_host_test"
            subprocess.run(
                [
                    cxx,
                    "-std=c++17",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    str(ROOT / "tests/command_deck_host_test.cpp"),
                    "-o",
                    str(deck_bin),
                ],
                env=env,
                check=True,
            )
            res_deck = subprocess.run([str(deck_bin)], capture_output=True, text=True, check=True)
            self.assertIn("PASS: all CommandDeckInput", res_deck.stdout)


if __name__ == "__main__":
    unittest.main(verbosity=2)
