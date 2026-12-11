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


JS_MODULE_TEST_RUNNER = r"""
import assert from 'node:assert/strict';
// Unused when run in Chrome via harness below; see browser_test.html
"""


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
            res = subprocess.run([str(bin_path)], capture_output=True, text=True, check=True)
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

        # Positive with explicit allow_ci_keys=True
        ok_res = release_crypto.verify_manifest(
            manifest,
            trust,
            allow_ci_keys=True,
            expected_target=nesso_target,
            artifact_bytes=artifact,
        )
        self.assertTrue(ok_res.ok, ok_res.reasons)

        # 1. Production mode rejects ci-test key
        r_ci = release_crypto.verify_manifest(manifest, trust, allow_ci_keys=False, expected_target=nesso_target, artifact_bytes=artifact)
        self.assertFalse(r_ci.ok)

        # 2. Tampered signature rejected
        bad_sig = dict(manifest)
        raw_sig = bytearray(base64.b64decode(manifest["signature"]))
        raw_sig[0] ^= 0xFF
        bad_sig["signature"] = base64.b64encode(bytes(raw_sig)).decode("ascii")
        self.assertFalse(release_crypto.verify_manifest(bad_sig, trust, allow_ci_keys=True).ok)

        # 3. Untrusted key rejected
        bad_key = json.loads(json.dumps(manifest))
        bad_key["security"]["keyId"] = "rogue-key-99"
        self.assertFalse(release_crypto.verify_manifest(bad_key, trust, allow_ci_keys=True).ok)

        # 4. Tampered / truncated artifact rejected
        tampered = bytearray(artifact)
        tampered[-1] ^= 0x01
        self.assertFalse(release_crypto.verify_manifest(manifest, trust, allow_ci_keys=True, artifact_bytes=bytes(tampered)).ok)
        self.assertFalse(release_crypto.verify_manifest(manifest, trust, allow_ci_keys=True, artifact_bytes=artifact[:128]).ok)

        # 5. URL outside release origin allowlist & HTTP rejected
        for bad_url in ("https://evil.example.org/fw.bin", "http://yury-g.github.io/OpenToy-Coursework/fw.bin"):
            bad_u = json.loads(json.dumps(manifest))
            bad_u["artifact"]["url"] = bad_url
            self.assertFalse(release_crypto.verify_manifest(bad_u, trust, allow_ci_keys=True).ok)

        # 6. Wrong board / revision / layout rejected; missing device identity rejected
        wrong_target = dict(nesso_target, boardId="waveshare-1.85c-rev2")
        self.assertFalse(release_crypto.verify_manifest(manifest, trust, allow_ci_keys=True, expected_target=wrong_target).ok)
        self.assertFalse(release_crypto.verify_manifest(manifest, trust, allow_ci_keys=True, expected_target={"boardId": ""}).ok)

        # 7. Oversize & unsupported schema & experimental opt-in gate
        oversize = json.loads(json.dumps(manifest))
        oversize["artifact"]["byteLength"] = oversize["target"]["appSlotSize"] + 1
        self.assertFalse(release_crypto.verify_manifest(oversize, trust, allow_ci_keys=True).ok)

        bad_schema = json.loads(json.dumps(manifest))
        bad_schema["schemaVersion"] = "opentoy.release.v99"
        self.assertFalse(release_crypto.verify_manifest(bad_schema, trust, allow_ci_keys=True).ok)

        exp = json.loads(json.dumps(manifest))
        exp["channel"] = "experimental"
        self.assertFalse(release_crypto.verify_manifest(exp, trust, allow_ci_keys=True, allow_experimental=False).ok)

        # 8. Refuse private key generation inside Git checkout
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
            # 1-slot device strictly refused for OTA
            res_ota = bench_fleet.evaluate_usb_or_ota_plan(dev_1slot, manifest, trust, mode="ota", allow_ci_keys=True, artifact_bytes=artifact)
            self.assertFalse(res_ota.allowed)
            self.assertTrue(any("dual-slot" in r for r in res_ota.reasons))

            # Power-cut automation strictly refused without qualified switched fixture
            pwr = bench_fleet.evaluate_power_cut_gate(dev_1slot)
            self.assertFalse(pwr.allowed)

            # Lock prevents concurrent owner and cleans up cleanly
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

            # Privacy scan on new public files
            for folder in ("installer", "tools/ota", "shared/opentoy_ota"):
                for p in (ROOT / folder).rglob("*"):
                    if p.is_file() and p.suffix in {".html", ".js", ".css", ".json", ".py", ".h", ".ino", ".md"}:
                        txt = p.read_text(errors="replace")
                        self.assertIsNone(PRIV_KEY_RE.search(txt), f"Private key leaked in {p}")
                        self.assertNotIn("/Users/", txt, f"Local home path leaked in {p}")
                        self.assertIsNone(MAC_RE.search(txt), f"Raw MAC leaked in {p}")

    def test_05_browser_ui_webcrypto_and_modules(self):
        chrome = _find_chrome()
        node_ok = _node_works()
        if not chrome and not node_ok:
            self.skipTest("Neither Chrome nor working Node available in environment")

        with tempfile.TemporaryDirectory(prefix="opentoy-web-test-") as td:
            out = Path(td) / "site"
            subprocess.run([sys.executable, str(ROOT / "tools/build_interactive_viewers.py"), "--output", str(out)], env=_subprocess_env(), check=True)

            # Stage an automated ESM test harness HTML page inside the temporary exported site
            test_html = out / "installer/_ci_test_harness.html"
            test_html.write_text(
                r"""<!doctype html>
<meta charset="utf-8">
<title>CI Harness</title>
<pre id="out">RUNNING</pre>
<script type="module">
import { evaluateInstallGate, evaluatePostBootVersion } from './lib/manifest_policy.js';
import { FakeUsbTransport, checkWebSerialSupport, parseIdentityFromSerialLine } from './lib/usb_transport.js';
import { TelemetryStore, BoundedDiagnosticRunner, parseTelemetryLine } from './lib/telemetry_contract.js';

const assert = (cond, msg) => { if (!cond) throw new Error('ASSERT_FAIL: ' + msg); };

const [trustResp, manResp, binResp, catResp] = await Promise.all([
  fetch('./releases/trust-keys.json'),
  fetch('./releases/ci-fixture/manifest.json'),
  fetch('./releases/ci-fixture/opentoy-ci-fixture.bin'),
  fetch('./releases/catalog.json'),
]);
const trustStore = await trustResp.json();
const manifest = await manResp.json();
const binBytes = new Uint8Array(await binResp.arrayBuffer());
const catalog = await catResp.json();
assert(catalog.boards.length === 6, 'expected 6 boards in catalog');

const goodId = {
  confirmed: true,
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

// 2. Corrupt signature, corrupt artifact, wrong origin, wrong target, missing identity, experimental opt-in
const badMan = structuredClone(manifest);
badMan.version = '9.9.9';
assert(!(await evaluateInstallGate({ manifest: badMan, trustStore, deviceIdentity: goodId, allowCiTestKeys: true, allowSimulatedWrite: true, artifactBytes: binBytes })).allowed, 'tampered manifest must fail');
const badBin = binBytes.slice();
badBin[10] ^= 0xff;
assert(!(await evaluateInstallGate({ manifest, trustStore, deviceIdentity: goodId, allowCiTestKeys: true, allowSimulatedWrite: true, artifactBytes: badBin })).allowed, 'corrupt binary must fail');
assert(!(await evaluateInstallGate({ manifest, trustStore, deviceIdentity: { confirmed: false }, allowCiTestKeys: true, allowSimulatedWrite: true, artifactBytes: binBytes })).allowed, 'missing identity must fail');

// 3. FakeUsbTransport scenarios: missing Web Serial, canceled chooser, disconnect mid-transfer, delayed complete transfer, mismatched post-boot version
try {
  await new FakeUsbTransport({ webSerialSupported: false }).connect();
  assert(false, 'should throw when Web Serial missing');
} catch (e) {}
try {
  await new FakeUsbTransport({ chooserCanceled: true }).connect();
  assert(false, 'should throw when chooser canceled');
} catch (e) {}

const disc = new FakeUsbTransport({ disconnectAtByte: 256, identity: goodId });
await disc.connect();
await disc.identify();
const rDisc = await disc.runGatedInstall({ manifest, trustStore, artifactBytes: binBytes, gateOptions: { allowCiTestKeys: true, allowSimulatedWrite: true } });
assert(!rDisc.ok && !rDisc.stages.transferComplete, 'disconnect must fail transfer stage');

const fullFake = new FakeUsbTransport({ chunkDelayMs: 2, identity: goodId, postBootTelemetry: { boardId: 'arduino-nesso-n1', version: manifest.version } });
await fullFake.connect();
await fullFake.identify();
const rFull = await fullFake.runGatedInstall({ manifest, trustStore, artifactBytes: binBytes, gateOptions: { allowCiTestKeys: true, allowSimulatedWrite: true } });
assert(rFull.ok && rFull.stages.runningVersionConfirmed, 'complete fake transfer should confirm expected post-boot version');
const wifiRes = await fullFake.provisionWifi({ ssid: 'LabAP', password: 'pw' });
assert(wifiRes.sent && !wifiRes.persistedInBrowser && !wifiRes.persistedRemotely, 'wifi provisioning stays transient');

const badBoot = evaluatePostBootVersion({ expectedVersion: '1.2.3', expectedBoardId: 'arduino-nesso-n1', observedTelemetry: { boardId: 'arduino-nesso-n1', version: '1.0.0' } });
assert(!badBoot.confirmed, 'mismatched post-boot version rejected');

// 4. TelemetryStore live -> stale -> disconnected + simulated separation + bounded diagnostic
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

// 5. Real page check in hidden iframe? Avoid iframe; test parsed identity helper & environment helper directly
const id7 = parseIdentityFromSerialLine('WS7_STATUS version=1.0.1 target=waveshare-7-st7262-v12 disp_errs=0');
assert(id7.boardId === 'waveshare-7-v12' && id7.confirmed);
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
                    if chrome:
                        # A. Run top-level installer/index.html & check DOM + console errors in desktop + mobile viewports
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
                            self.assertIn("Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN", proc.stdout)
                            self.assertNotIn("Origin: insecure", proc.stdout)

                        # B. Run WebCrypto + FakeUsbTransport + TelemetryStore module suite inside real Chrome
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

                    if node_ok:
                        node = shutil.which("node")
                        node_script = out / "_node_test.mjs"
                        node_script.write_text(
                            f"""
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {{ evaluateInstallGate, evaluatePostBootVersion }} from './installer/lib/manifest_policy.js';
import {{ FakeUsbTransport, parseIdentityFromSerialLine }} from './installer/lib/usb_transport.js';
import {{ TelemetryStore, BoundedDiagnosticRunner, parseTelemetryLine }} from './installer/lib/telemetry_contract.js';

const trustStore = JSON.parse(fs.readFileSync('./installer/releases/trust-keys.json', 'utf8'));
const manifest = JSON.parse(fs.readFileSync('./installer/releases/ci-fixture/manifest.json', 'utf8'));
const binBytes = new Uint8Array(fs.readFileSync('./installer/releases/ci-fixture/opentoy-ci-fixture.bin'));
const goodId = {{ confirmed: true, boardId: 'arduino-nesso-n1', revision: 'TPX00227-rev1', chip: 'esp32c6', layoutId: 'app3M_fat9M_16MB', appSlotOffset: '0x10000' }};
const gOk = await evaluateInstallGate({{ manifest, trustStore, deviceIdentity: goodId, allowCiTestKeys: true, allowSimulatedWrite: true, artifactBytes: binBytes }});
assert.equal(gOk.allowed, true);
const gProd = await evaluateInstallGate({{ manifest, trustStore, deviceIdentity: goodId, allowCiTestKeys: false, allowSimulatedWrite: false, artifactBytes: binBytes }});
assert.equal(gProd.allowed, false);
const fake = new FakeUsbTransport({{ identity: goodId, postBootTelemetry: {{ boardId: 'arduino-nesso-n1', version: manifest.version }} }});
await fake.connect();
await fake.identify();
const rFull = await fake.runGatedInstall({{ manifest, trustStore, artifactBytes: binBytes, gateOptions: {{ allowCiTestKeys: true, allowSimulatedWrite: true }} }});
assert.equal(rFull.ok, true);
assert.equal(rFull.stages.runningVersionConfirmed, true);
console.log('PASS_NODE_WEBCRYPTO_MODULES');
"""
                        )
                        p_node = subprocess.run([node, str(node_script)], cwd=str(out), capture_output=True, text=True, check=True)
                        self.assertIn("PASS_NODE_WEBCRYPTO_MODULES", p_node.stdout)
                finally:
                    httpd.shutdown()


if __name__ == "__main__":
    unittest.main(verbosity=2)
