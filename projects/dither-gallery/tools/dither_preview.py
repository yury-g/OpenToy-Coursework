#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Local HOST SIMULATED browser preview (port 8773), self-test, and media generator."""
import argparse
import base64
import ctypes
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile
import threading
import zlib

WIDTH = 400
HEIGHT = 300
FORBIDDEN_PORTS = {8769, 8771}

HTML_PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Dither Gallery v0.1.4 — HOST SIMULATED RLCD Preview</title>
<style>
  body { font-family: ui-monospace, Menlo, monospace; background: #14171c; color: #e6ebf2; margin: 14px; }
  .banner { background: #222938; border: 1px solid #4c78c8; padding: 10px 14px; border-radius: 6px; margin-bottom: 12px; font-size: 13px; }
  .wrap { display: flex; flex-wrap: wrap; gap: 16px; align-items: flex-start; }
  canvas { display: block; width: 600px; max-width: 100%; height: auto; aspect-ratio: 4/3; image-rendering: pixelated; border: 2px solid #606c80; background: #f2f2f2; }
  .panel { min-width: 320px; max-width: 440px; background: #1c212b; border: 1px solid #353f52; border-radius: 6px; padding: 12px; }
  .row { display: flex; flex-wrap: wrap; gap: 6px; margin: 8px 0; }
  select, button { background: #2c3544; color: #eef3fa; border: 1px solid #526178; border-radius: 4px; padding: 6px 9px; cursor: pointer; font-family: inherit; font-size: 12px; }
  button:hover { background: #3b475b; }
  .param-row { margin: 8px 0; font-size: 12px; }
  .param-row input { width: 100%; }
  .kbd { color: #9db7e6; font-size: 11px; line-height: 1.5; }
</style>
</head>
<body>
<div class="banner">
  <strong>HOST SIMULATED</strong> — Native 400×300 C++ <code>DitherEngine</code> + <code>DitherGalleryApp</code> preview (not hardware footage or live USB telemetry).
  <br>Lineage: <em>OLED Dither Browser</em> (Yury Gitman, Feb 2026) → OpenToy RLCD port (2026-12-03).
</div>
<div class="wrap">
  <canvas id="lcd" width="400" height="300"></canvas>
  <div class="panel">
    <div><strong>Effect (8) &amp; Algorithm (9)</strong></div>
    <div class="row">
      <select id="eff-sel" onchange="selectEffect(this.value)">
        <option value="0">1. Ocean Waves</option>
        <option value="1">2. Plasma</option>
        <option value="2">3. Noise Field</option>
        <option value="3">4. Digital Rain</option>
        <option value="4">5. Starfield</option>
        <option value="5">6. Spiral</option>
        <option value="6">7. Game of Life</option>
        <option value="7">8. Waveform</option>
      </select>
      <select id="alg-sel" onchange="selectAlgo(this.value)">
        <option value="0">1. Bayer 2x2</option>
        <option value="1">2. Bayer 4x4</option>
        <option value="2">3. Bayer 8x8</option>
        <option value="3">4. Floyd-Steinberg</option>
        <option value="4">5. Atkinson</option>
        <option value="5">6. Stochastic</option>
        <option value="6">7. Blue Noise 8x8</option>
        <option value="7">8. Halftone 8x8</option>
        <option value="8">9. 128 Threshold</option>
      </select>
    </div>
    <div id="params"></div>
    <div class="row">
      <button onclick="act(1)">A: Play/Pause</button>
      <button onclick="act(2)">B: Randomize</button>
      <button onclick="act(3)">X: Autoplay</button>
      <button onclick="act(4)">Y: Overlays</button>
      <button onclick="act(5)">Sel+Str 0.8s: Menu</button>
    </div>
    <div class="row">
      <button onclick="act(6)">L-Stick Left</button>
      <button onclick="act(7)">L-Stick Right</button>
      <button onclick="act(8)">L-Stick Up</button>
      <button onclick="act(9)">L-Stick Down</button>
    </div>
    <div class="row">
      <button onclick="act(10)">R-Up (Zoom+/Parm)</button>
      <button onclick="act(11)">R-Dn (Zoom-/Parm)</button>
      <button onclick="act(12)">R-Left (Spd -)</button>
      <button onclick="act(13)">R-Right (Spd +)</button>
      <button onclick="act(17)">START: Adv Params</button>
      <button onclick="act(14)">R-Click Reset</button>
      <button onclick="act(15)">KEY Short</button>
    </div>
    <div class="param-row">
      Viewport Zoom (<span id="zoom-val">1.00x</span>): <input type="range" id="zoom-slider" min="1.0" max="4.0" step="0.25" value="1.0" onchange="setZoom(this.value)">
    </div>
    <div class="kbd">
      Keyboard: ←/→ Effect · ↑/↓ Algorithm · I/K Zoom/Param · J/L Speed/Val · U START Adv Mode · Space Play/Pause · R Randomize · X Autoplay · H Overlays · M Common Menu · Esc Back
    </div>
    <pre id="stats" style="font-size:11px; color:#9aa6b8; overflow:auto; max-height:170px;"></pre>
  </div>
</div>
<script>
const ctx = document.getElementById('lcd').getContext('2d');
const img = ctx.createImageData(400, 300);
let lastEffIdx = -1;

async function postJson(url, payload) {
  await fetch(url, {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload)});
}
async function act(a) { await postJson('/api/action', {action: a}); }
async function selectEffect(idx) { await postJson('/api/select', {effect: parseInt(idx, 10)}); }
async function selectAlgo(idx) { await postJson('/api/select', {algo: parseInt(idx, 10)}); }
async function setZoom(val) { await postJson('/api/zoom', {zoom: Number(val)}); }
async function setParam(idx, val) { await postJson('/api/param', {index: idx, value: parseInt(val, 10)}); }

function renderParams(st) {
  const box = document.getElementById('params');
  if (lastEffIdx !== st.effectIndex || box.children.length !== st.params.length) {
    lastEffIdx = st.effectIndex;
    box.innerHTML = '';
    st.params.forEach((p, idx) => {
      const div = document.createElement('div');
      div.className = 'param-row';
      div.innerHTML = `<div style="display:flex;justify-content:space-between"><span>${p.label}</span><span id="pv-${idx}">${p.val}</span></div>` +
        `<input type="range" id="pr-${idx}" min="${p.min}" max="${p.max}" value="${p.val}" oninput="document.getElementById('pv-${idx}').textContent=this.value; setParam(${idx}, this.value)">`;
      box.appendChild(div);
    });
  } else {
    st.params.forEach((p, idx) => {
      const r = document.getElementById(`pr-${idx}`);
      const v = document.getElementById(`pv-${idx}`);
      if (r && document.activeElement !== r) r.value = p.val;
      if (v) v.textContent = p.val;
    });
  }
}

document.addEventListener('keydown', (e) => {
  // Keep native keyboard behavior when a form control has focus.
  if (e.target.closest('input, select, textarea, button, [contenteditable="true"]')) return;
  const map = {
    ArrowLeft: 6, ArrowRight: 7, ArrowUp: 8, ArrowDown: 9,
    i: 10, k: 11, j: 12, l: 13, u: 17,
    ' ': 1, r: 2, x: 3, h: 4, m: 5, Escape: 2
  };
  if (map[e.key] !== undefined) {
    e.preventDefault();
    act(map[e.key]);
  }
});

async function poll() {
  const r = await fetch('/api/state?dt=40');
  const j = await r.json();
  const raw = Uint8Array.from(atob(j.pixelsB64), c => c.charCodeAt(0));
  for (let i = 0; i < raw.length; i++) {
    const v = raw[i];
    img.data[i*4] = v; img.data[i*4+1] = v; img.data[i*4+2] = v; img.data[i*4+3] = 255;
  }
  ctx.putImageData(img, 0, 0);
  document.getElementById('eff-sel').value = String(j.stats.effectIndex);
  document.getElementById('alg-sel').value = String(j.stats.algoIndex);
  renderParams(j.stats);
  const zoomSlider = document.getElementById('zoom-slider');
  if (document.activeElement !== zoomSlider) zoomSlider.value = String(j.stats.zoom);
  document.getElementById('zoom-val').textContent = Number(j.stats.zoom).toFixed(2) + 'x';
  document.title = 'Dither Gallery v' + j.stats.version + ' — HOST SIMULATED RLCD Preview';
  document.getElementById('stats').textContent = JSON.stringify(j.stats, null, 2);
}
setInterval(poll, 45);
</script>
</body>
</html>
"""


def encode_png(w: int, h: int, gray: bytes) -> bytes:
  raw = bytearray()
  for y in range(h):
    raw.append(0)
    raw.extend(gray[y * w:(y + 1) * w])
  compressed = zlib.compress(bytes(raw), level=6)

  def chunk(tag: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(tag + payload) & 0xFFFFFFFF
    return struct.pack('>I', len(payload)) + tag + payload + struct.pack('>I', crc)

  ihdr = struct.pack('>IIBBBBB', w, h, 8, 0, 0, 0, 0)
  return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', ihdr) + chunk(b'IDAT', compressed) + chunk(b'IEND', b'')


def build_grid_png(panels: list[bytes], cols: int, rows: int) -> bytes:
  sheet_w, sheet_h = WIDTH * cols, HEIGHT * rows
  out = bytearray(sheet_w * sheet_h)
  for idx, p in enumerate(panels[:cols * rows]):
    ox = (idx % cols) * WIDTH
    oy = (idx // cols) * HEIGHT
    for y in range(HEIGHT):
      dst = (oy + y) * sheet_w + ox
      src = y * WIDTH
      out[dst:dst + WIDTH] = p[src:src + WIDTH]
  return encode_png(sheet_w, sheet_h, bytes(out))


def encode_gif(w: int, h: int, frames: list[bytes], delay_cs: int = 8) -> bytes:
  header = b'GIF89a' + struct.pack('<HHBBB', w, h, 0x80, 0, 0) + bytes([18, 18, 18, 242, 242, 242])
  netscape = b'\x21\xff\x0bNETSCAPE2.0\x03\x01\x00\x00\x00'
  parts = [header, netscape]

  def lzw_encode(indices: bytes) -> bytes:
    clear_code, eoi_code = 4, 5
    code_size, next_code = 3, 6
    table = {(i,): i for i in range(4)}
    buf = 0
    bits = 0
    out = bytearray()
    blocks = bytearray()

    def emit(code: int) -> None:
      nonlocal buf, bits
      buf |= code << bits
      bits += code_size
      while bits >= 8:
        out.append(buf & 0xFF)
        buf >>= 8
        bits -= 8
        if len(out) == 255:
          blocks.append(255)
          blocks.extend(out)
          out.clear()

    emit(clear_code)
    cur = (indices[0],)
    for b in indices[1:]:
      nxt = cur + (b,)
      if nxt in table:
        cur = nxt
      else:
        emit(table[cur])
        if next_code < 4096:
          table[nxt] = next_code
          next_code += 1
          if next_code == (1 << code_size) + 1 and code_size < 12:
            code_size += 1
        else:
          emit(clear_code)
          table = {(i,): i for i in range(4)}
          code_size = 3
          next_code = 6
        cur = (b,)
    emit(table[cur])
    emit(eoi_code)
    if bits > 0:
      out.append(buf & 0xFF)
    if out:
      blocks.append(len(out))
      blocks.extend(out)
    blocks.append(0)
    return bytes(blocks)

  for g in frames:
    gce = b'\x21\xf9\x04\x00' + struct.pack('<H', delay_cs) + b'\x00\x00'
    desc = b'\x2c' + struct.pack('<HHHHB', 0, 0, w, h, 0) + b'\x02'
    idx = bytes(1 if b > 128 else 0 for b in g)
    parts.append(gce + desc + lzw_encode(idx))
  parts.append(b'\x3b')
  return b''.join(parts)


class PreviewBridge:
  def __init__(self, build_dir: Path | None) -> None:
    root = Path(__file__).resolve().parents[1]
    checkout = root.parents[1]
    if build_dir is not None:
      bdir = build_dir.resolve()
      if bdir.is_relative_to(checkout):
        raise ValueError('--build-dir must be outside Git checkout')
      bdir.mkdir(parents=True, exist_ok=True)
      self._tmp = None
    else:
      self._tmp = tempfile.TemporaryDirectory(prefix='dither-preview-')
      bdir = Path(self._tmp.name)

    so_path = bdir / 'libdithergallery.dylib'
    src = root / 'tools/dither_preview_bridge.cpp'
    cxx = shlex.split(os.environ.get('CXX', 'c++'))
    cmd = cxx + ['-std=c++14', '-O2', '-Wall', '-Wextra', '-shared', '-fPIC', str(src), '-o', str(so_path)]
    subprocess.run(cmd, check=True)
    self.lib = ctypes.CDLL(str(so_path))
    self.lib.dg_sim_create.restype = ctypes.c_void_p
    self.lib.dg_sim_destroy.argtypes = [ctypes.c_void_p]
    self.lib.dg_sim_reset.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    self.lib.dg_sim_tick.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    self.lib.dg_sim_select_effect.argtypes = [ctypes.c_void_p, ctypes.c_int]
    self.lib.dg_sim_select_algo.argtypes = [ctypes.c_void_p, ctypes.c_int]
    self.lib.dg_sim_set_param.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
    self.lib.dg_sim_set_zoom.argtypes = [ctypes.c_void_p, ctypes.c_float]
    self.lib.dg_sim_action.argtypes = [ctypes.c_void_p, ctypes.c_int]
    self.lib.dg_sim_copy_pixels.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int]
    self.lib.dg_sim_get_stats.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]

    self.ptr = self.lib.dg_sim_create()
    self.lock = threading.Lock()
    self.px = (ctypes.c_uint8 * (WIDTH * HEIGHT))()
    self.stat_buf = ctypes.create_string_buffer(4096)

  def close(self) -> None:
    if self.ptr:
      self.lib.dg_sim_destroy(self.ptr)
      self.ptr = None
    if self._tmp is not None:
      self._tmp.cleanup()

  def _read(self) -> tuple[bytes, dict]:
    self.lib.dg_sim_copy_pixels(self.ptr, ctypes.byref(self.px), WIDTH * HEIGHT)
    n = self.lib.dg_sim_get_stats(self.ptr, self.stat_buf, len(self.stat_buf))
    return bytes(self.px), json.loads(self.stat_buf.raw[:n].decode('utf-8'))

  def step(self, dt_ms: int) -> tuple[bytes, dict]:
    with self.lock:
      if dt_ms > 0:
        self.lib.dg_sim_tick(self.ptr, dt_ms)
      return self._read()

  def action(self, act: int) -> tuple[bytes, dict]:
    with self.lock:
      self.lib.dg_sim_action(self.ptr, act)
      return self._read()

  def select_effect(self, idx: int) -> tuple[bytes, dict]:
    with self.lock:
      self.lib.dg_sim_select_effect(self.ptr, idx)
      return self._read()

  def select_algo(self, idx: int) -> tuple[bytes, dict]:
    with self.lock:
      self.lib.dg_sim_select_algo(self.ptr, idx)
      return self._read()

  def set_param(self, idx: int, val: int) -> tuple[bytes, dict]:
    with self.lock:
      self.lib.dg_sim_set_param(self.ptr, idx, val)
      return self._read()

  def set_zoom(self, zoom: float) -> tuple[bytes, dict]:
    with self.lock:
      self.lib.dg_sim_set_zoom(self.ptr, ctypes.c_float(zoom))
      return self._read()


def run_selftest(capture_dir: Path | None, build_dir: Path | None) -> None:
  bridge = PreviewBridge(build_dir)
  try:
    gif_frames = []

    # 1. Default Plasma + Bayer 4x4 hero frame after advancing a few steps
    bridge.select_effect(1)
    bridge.select_algo(1)
    px_hero = b''
    for _ in range(10):
      px_hero, st_hero = bridge.step(50)
      gif_frames.append(px_hero)
    assert st_hero['effectId'] == 'plasma'
    assert st_hero['algoId'] == 'bayer4'
    assert st_hero['overlayVisible'] is True
    assert st_hero['battery'] == 'BAT --'

    # 2. Capture all 9 algorithms on Plasma (3x3 contact sheet)
    algo_panels = []
    algo_hashes = set()
    for a in range(9):
      px_a, st_a = bridge.select_algo(a)
      assert st_a['algoIndex'] == a
      algo_panels.append(px_a)
      algo_hashes.add(st_a['frameHash'])
    assert len(algo_hashes) >= 8, f'Expected distinct algorithm outputs, got {len(algo_hashes)}'

    # 3. Capture all 8 effects using Floyd-Steinberg (4x2 contact sheet)
    bridge.select_algo(3)  # Floyd-Steinberg
    effect_panels = []
    effect_hashes = set()
    for e in range(8):
      bridge.select_effect(e)
      px_e = b''
      steps = 36 if e == 3 else 14  # Warm up Digital Rain across full 300 px height
      for f_idx in range(steps):
        px_e, st_e = bridge.step(50)
        if e in (0, 1, 5, 7) and f_idx < 14:
          gif_frames.append(px_e)
      assert st_e['effectIndex'] == e
      effect_panels.append(px_e)
      effect_hashes.add(st_e['frameHash'])
    assert len(effect_hashes) == 8

    # 4. Verify zoom, START advanced param mode, Play/Pause, Randomize, Overlay toggle, Common Menu + About
    bridge.select_effect(5)  # Spiral
    _, st_z1 = bridge.action(10)  # R-Stick Up -> Zoom In (1.25x)
    assert abs(st_z1['zoom'] - 1.25) < 0.01
    _, st_z2 = bridge.set_zoom(2.5)
    assert abs(st_z2['zoom'] - 2.5) < 0.01
    _, st_adv = bridge.action(17)  # START tap -> Advanced Param Mode
    assert st_adv['advancedParamMode'] is True
    _, st_p = bridge.set_param(1, 7)  # turns = 7
    assert st_p['params'][1]['val'] == 7
    _, st_rst = bridge.action(14)  # R-Click -> Reset params & zoom 1.0
    assert abs(st_rst['zoom'] - 1.0) < 0.01
    _, st_adv_off = bridge.action(17)  # START tap -> back to Speed/Zoom mode
    assert st_adv_off['advancedParamMode'] is False
    _, st_pause = bridge.action(1)  # A -> Pause
    assert st_pause['isPlaying'] is False
    _, st_rnd = bridge.action(2)  # B -> Randomize & resume
    assert st_rnd['isPlaying'] is True
    px_no_hud, st_hud = bridge.action(4)  # Y -> Hide overlays
    assert st_hud['overlayVisible'] is False
    gif_frames.extend([px_no_hud] * 4)

    # Hold Select+Start 0.85s -> Common Menu (also restores overlays)
    px_menu, st_menu = bridge.action(5)
    assert st_menu['menuOpen'] is True
    assert st_menu['overlayVisible'] is True
    gif_frames.extend([px_menu] * 5)

    # Navigate down 6 items to About and open it
    for _ in range(6):
      bridge.action(9)  # Down
    px_about, st_about = bridge.action(1)  # A -> About
    assert st_about['menuPage'] == 6

    if capture_dir is not None:
      capture_dir.mkdir(parents=True, exist_ok=True)
      (capture_dir / 'dither-gallery-hero.png').write_bytes(encode_png(WIDTH, HEIGHT, px_hero))
      (capture_dir / 'dither-gallery-menu.png').write_bytes(encode_png(WIDTH, HEIGHT, px_menu))
      (capture_dir / 'dither-gallery-about.png').write_bytes(encode_png(WIDTH, HEIGHT, px_about))
      (capture_dir / 'dither-gallery-algorithms.png').write_bytes(build_grid_png(algo_panels, 3, 3))
      (capture_dir / 'dither-gallery-effects.png').write_bytes(build_grid_png(effect_panels, 4, 2))
      (capture_dir / 'dither-gallery-demo.gif').write_bytes(encode_gif(WIDTH, HEIGHT, gif_frames))
      print(f'DITHER GALLERY SELF-TEST PASS + MEDIA WRITTEN: {capture_dir}')
    else:
      print('DITHER GALLERY SELF-TEST PASS')
  finally:
    bridge.close()


def serve(port: int, build_dir: Path | None) -> None:
  if port in FORBIDDEN_PORTS:
    raise SystemExit(f'Port {port} is reserved/disallowed; use e.g. 8773.')
  bridge = PreviewBridge(build_dir)

  class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
      return

    def _send_json(self, obj: dict) -> None:
      body = json.dumps(obj).encode('utf-8')
      self.send_response(HTTPStatus.OK)
      self.send_header('Content-Type', 'application/json')
      self.send_header('Content-Length', str(len(body)))
      self.end_headers()
      self.wfile.write(body)

    def do_GET(self):
      if self.path == '/' or self.path.startswith('/index.html'):
        body = HTML_PAGE.encode('utf-8')
        self.send_response(HTTPStatus.OK)
        self.send_header('Content-Type', 'text/html; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)
      elif self.path.startswith('/api/state'):
        px, st = bridge.step(40)
        self._send_json({'pixelsB64': base64.b64encode(px).decode('ascii'), 'stats': st})
      else:
        self.send_error(HTTPStatus.NOT_FOUND)

    def do_POST(self):
      n = int(self.headers.get('Content-Length', '0'))
      data = json.loads(self.rfile.read(n).decode('utf-8'))
      if self.path == '/api/action':
        _, st = bridge.action(int(data.get('action', 0)))
        self._send_json({'ok': True, 'stats': st})
      elif self.path == '/api/select':
        if 'effect' in data:
          _, st = bridge.select_effect(int(data['effect']))
        elif 'algo' in data:
          _, st = bridge.select_algo(int(data['algo']))
        else:
          _, st = bridge.step(0)
        self._send_json({'ok': True, 'stats': st})
      elif self.path == '/api/param':
        _, st = bridge.set_param(int(data.get('index', 0)), int(data.get('value', 0)))
        self._send_json({'ok': True, 'stats': st})
      elif self.path == '/api/zoom':
        _, st = bridge.set_zoom(float(data.get('zoom', 1.0)))
        self._send_json({'ok': True, 'stats': st})
      else:
        self.send_error(HTTPStatus.NOT_FOUND)

  httpd = ThreadingHTTPServer(('127.0.0.1', port), Handler)
  print(f'Dither Gallery HOST SIMULATED preview on http://127.0.0.1:{port}/')
  try:
    httpd.serve_forever()
  finally:
    bridge.close()


if __name__ == '__main__':
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument('--port', type=int, default=8773)
  parser.add_argument('--self-test', action='store_true')
  parser.add_argument('--capture-media', type=Path, default=None)
  parser.add_argument('--build-dir', type=Path, default=None)
  args = parser.parse_args()
  if args.self_test:
    run_selftest(args.capture_media.resolve() if args.capture_media else None, args.build_dir)
  else:
    serve(args.port, args.build_dir)
