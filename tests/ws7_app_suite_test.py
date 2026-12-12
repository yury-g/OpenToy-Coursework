#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Host, staging, PNG preview, and headless-Chrome browser checks for Waveshare 7 App Suite."""
from __future__ import annotations

import functools
import http.server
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
SUITE_DIR = ROOT / "projects/waveshare-7/app-suite"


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


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, format: str, *args) -> None:  # noqa: A002
        return


class Ws7AppSuiteTests(unittest.TestCase):
    def test_01_host_cpp_suite_and_upstream_roadchase(self) -> None:
        cxx, env = _find_cxx()
        with tempfile.TemporaryDirectory(prefix="ws7-host-test-") as td:
            suite_bin = Path(td) / "test_ws7_suite"
            subprocess.run(
                [
                    cxx,
                    "-std=c++17",
                    "-O2",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    str(SUITE_DIR / "tests/test_ws7_suite.cpp"),
                    "-o",
                    str(suite_bin),
                ],
                env=env,
                check=True,
            )
            res = subprocess.run([str(suite_bin)], capture_output=True, text=True, check=True)
            self.assertIn("ALL_WS7_SUITE_HOST_TESTS_PASSED", res.stdout)

            tour_bin = Path(td) / "test_ws7_grand_tour"
            subprocess.run([cxx, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                            str(SUITE_DIR / "tests/test_ws7_grand_tour.cpp"), "-o", str(tour_bin)],
                           check=True, env=env)
            tour = subprocess.run([str(tour_bin)], check=True, env=env, capture_output=True, text=True)
            self.assertIn("PASS_DIAL_WRAP_PRESS_LOSS_AND_MULTITOUCH", tour.stdout)
            self.assertIn("ALL_WS7_GRAND_TOUR_HOST_TESTS_PASSED", tour.stdout)

            rc_bin = Path(td) / "roadchase_test"
            subprocess.run(
                [
                    cxx,
                    "-std=c++17",
                    "-O2",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    str(ROOT / "projects/waveshare-rlcd-4.2/tests/roadchase_test.cpp"),
                    "-o",
                    str(rc_bin),
                ],
                env=env,
                check=True,
            )
            res_rc = subprocess.run([str(rc_bin)], capture_output=True, text=True, check=True)
            self.assertIn("PASS all", res_rc.stdout)

    def test_02_stage_sketch_and_native_previews(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ws7-stage-") as td:
            subprocess.run(
                [
                    sys.executable,
                    str(SUITE_DIR / "tools/build_ws7_suite.py"),
                    "--build-path",
                    td,
                    "--stage-only",
                ],
                check=True,
                capture_output=True,
                text=True,
            )
            staged = Path(td) / "_staged/Ws7AppSuite"
            self.assertTrue((staged / "Ws7AppSuite.ino").is_file())
            self.assertTrue((staged / "Ws7AppSuiteMain.cpp").is_file())
            self.assertTrue((staged / "ws7_delsarte/ws7_delsarte_pack.h").is_file())
            self.assertTrue((staged / "rlcd_suite/RoadChaseAdapter.h").is_file())

        expected_pngs = (
            "ws7-suite-roadchase.png",
            "ws7-suite-picker.png",
            "ws7-suite-eyes1.png",
            "ws7-suite-dither.png",
            "ws7-suite-vibes.png",
            "ws7-suite-delsarte.png",
        )
        for name in expected_pngs:
            png = (SUITE_DIR / "previews" / name).read_bytes()
            self.assertEqual(png[:8], b"\x89PNG\r\n\x1a\n", name)
            width, height = struct.unpack(">II", png[16:24])
            self.assertEqual((width, height), (800, 480), name)

    def test_03_no_private_paths_or_macs_in_app_suite(self) -> None:
        private_prefix = b"/" + b"Users/"
        mac_re = re.compile(r"\b(?:[0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}\b")
        for fp in SUITE_DIR.rglob("*"):
            if not fp.is_file() or fp.suffix in {".png", ".gif"}:
                continue
            raw = fp.read_bytes()
            self.assertNotIn(private_prefix, raw, f"Private path in {fp.relative_to(ROOT)}")
            txt = raw.decode("utf-8", errors="replace")
            self.assertIsNone(mac_re.search(txt), f"MAC-like literal in {fp.relative_to(ROOT)}")

    def test_04_pages_export_and_headless_chrome_browser_smoke(self) -> None:
        chrome = _find_chrome()
        if not chrome:
            self.skipTest("Google Chrome / Chromium binary not found")

        with tempfile.TemporaryDirectory(prefix="ws7-pages-") as td:
            site = Path(td) / "site"
            subprocess.run(
                [sys.executable, str(ROOT / "tools/build_interactive_viewers.py"), "--output", str(site)],
                check=True,
                capture_output=True,
                text=True,
            )
            suite_site = site / "waveshare-7-suite"
            self.assertTrue((suite_site / "index.html").is_file())
            self.assertTrue((suite_site / "app.js").is_file())
            for name in ("tour-core.wasm", "tour-core.js", "tour-build.json", "tour.html", "tour.css", "tour.js"):
                self.assertEqual((suite_site / name).read_bytes(), (SUITE_DIR / "viewer" / name).read_bytes())
            self.assertTrue((suite_site / "styles.css").is_file())
            html_out = (suite_site / "index.html").read_text(encoding="utf-8")
            self.assertIn(
                "https://github.com/yury-g/OpenToy-Coursework/blob/main/projects/waveshare-7/app-suite/README.md",
                html_out,
            )
            self.assertIn('href="../LICENSE.txt"', html_out)

            # Inject an isolated harness into the exported site to drive interactions on the live markup.
            harness = suite_site / "_ci_harness.html"
            src_html = (suite_site / "index.html").read_text(encoding="utf-8")
            test_script = """
<div id="ci-status">PENDING</div>
<script>
window.addEventListener('load', () => {
  const errors = [];
  window.addEventListener('error', (e) => errors.push(e.message));
  const canvas = document.getElementById('ws7-canvas');
  const out = document.getElementById('ci-status');
  function assert(cond, msg) {
    if (!cond) {
      out.textContent = 'FAIL:' + msg;
      throw new Error(msg);
    }
  }
  assert(canvas && canvas.width === 800 && canvas.height === 480, 'canvas size');
  assert(canvas.dataset.activeApp === 'roadchase', 'boots roadchase first');
  assert(canvas.dataset.rcState === 'PLAY', 'boots in PLAY');

  // Toggle Pause & Resume
  document.getElementById('btn-pause').click();
  assert(canvas.dataset.rcState === 'PAUSE', 'paused');
  document.getElementById('btn-pause').click();
  assert(canvas.dataset.rcState === 'PLAY', 'resumed');

  assert(canvas.dataset.overlayVisible === '0', 'hud starts off by default');
  // Toggle HUD overlay ON -> OFF
  document.getElementById('btn-hud').click();
  assert(canvas.dataset.overlayVisible === '1', 'hud toggled on');
  document.getElementById('btn-hud').click();
  assert(canvas.dataset.overlayVisible === '0', 'hud toggled back off');

  // Picker switch through all 5 apps using real pointer coordinates scaled to canvas client rect
  const cards = [
    ['eyes1', 44 + 244 + 60, 88 + 60],
    ['dither', 44 + 488 + 60, 88 + 60],
    ['vibes', 44 + 60, 88 + 144 + 60],
    ['delsarte', 44 + 244 + 60, 88 + 144 + 60],
    ['roadchase', 44 + 60, 88 + 60],
  ];
  for (const [id, cx, cy] of cards) {
    document.getElementById('btn-apps').click();
    assert(canvas.dataset.pickerOpen === '1', 'picker opened');
    const r = canvas.getBoundingClientRect();
    canvas.dispatchEvent(new PointerEvent('pointerdown', {
      bubbles: true,
      clientX: r.left + (cx * r.width) / 800,
      clientY: r.top + (cy * r.height) / 480,
    }));
    canvas.dispatchEvent(new PointerEvent('pointerup', { bubbles: true }));
    assert(canvas.dataset.pickerOpen === '0', 'picker closed');
    assert(canvas.dataset.activeApp === id, 'switched to ' + id);
  }
  assert(errors.length === 0, 'no runtime errors');
  out.textContent = 'PASS_WS7_SUITE_BROWSER_SMOKE';
});
</script>
"""
            harness.write_text(src_html.replace("</body>", test_script + "\n</body>"), encoding="utf-8")

            # Exercise the compiled game itself without accelerating the board test.
            (suite_site / "_tour_test.html").write_text("""
<!doctype html><output>pending</output>
<script type="module">
import createGame from "./tour-core.js";
const g = await createGame();
const stat = g._ws_stat;
const check = (v, msg) => { if (!v) throw Error(msg); };
check(g._ws_init() === 0, 'init');
for (const idx of [0, 2]) {
  g._ws_visit(0, idx);
  check(stat(2) === idx && stat(1) === idx * 75000, 'practice');
  const shots = stat(15);
  const down = (t,x) => g._ws_input(t,x,200,715,275);
  for(let t=20;t<=900;t+=20) down(t,165);
  const left = stat(18);
  for(let t=920;t<=1900;t+=20) down(t,650);
  check(stat(18) > left+120 && stat(15) >= shots+3, 'drag and fire');
  g._ws_input(1920,-1,-1,-1,-1);
  check(g._ws_draw(1920) !== 0, 'compose');
}
g._ws_visit(2000,0);
for (let t=2200;t<=1802000;t+=200) g._ws_input(t,-1,-1,-1,-1);
check(stat(3)===2 && stat(1)===1800000 && stat(2)===23, 'finish');
check(stat(10)===255 && stat(11)===511 && stat(12)===6 && stat(13)===127, 'coverage');
check((stat(17)&60)===60, 'all rivals');
document.querySelector('output').textContent = 'TOUR_'+'PASSED';
</script>
""", encoding="utf-8")

            handler = functools.partial(QuietHandler, directory=str(site))
            with socketserver.TCPServer(("127.0.0.1", 0), handler) as httpd:
                port = httpd.server_address[1]
                t = threading.Thread(target=httpd.serve_forever, daemon=True)
                t.start()
                try:
                    proc = subprocess.run(
                        [
                            chrome,
                            "--headless=new",
                            "--disable-gpu",
                            "--no-sandbox",
                            "--window-size=1024,800",
                            "--virtual-time-budget=2500",
                            "--dump-dom",
                            f"http://127.0.0.1:{port}/waveshare-7-suite/_ci_harness.html",
                        ],
                        capture_output=True,
                        text=True,
                        timeout=20,
                    )
                    self.assertEqual(proc.returncode, 0, proc.stderr)
                    self.assertIn("BROWSER SIMULATION PREVIEW", proc.stdout)
                    self.assertIn("PASS_WS7_SUITE_BROWSER_SMOKE", proc.stdout)
                    tour = subprocess.run(
                        [chrome, "--headless=new", "--disable-gpu", "--no-sandbox",
                         "--virtual-time-budget=5000", "--dump-dom",
                         f"http://127.0.0.1:{port}/waveshare-7-suite/_tour_test.html"],
                        capture_output=True, text=True, timeout=25,
                    )
                    self.assertEqual(tour.returncode, 0, tour.stderr)
                    self.assertIn("<output>TOUR_PASSED</output>", tour.stdout, tour.stderr[-600:])
                finally:
                    httpd.shutdown()


if __name__ == "__main__":
    unittest.main()
