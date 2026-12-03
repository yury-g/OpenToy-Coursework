#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Isolated local browser preview, self-test, and media generator for optional RlcdSuite."""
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
import time
import zlib

WIDTH = 400
HEIGHT = 300

HTML_PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>RLCD Suite v0.2.8 — Local Host Simulator (HOST / SYNTHETIC)</title>
<style>
  body { font-family: ui-monospace, Menlo, monospace; background: #14171c; color: #e6ebf2; margin: 12px; }
  .banner { background: #222938; border: 1px solid #4c78c8; padding: 8px 12px; border-radius: 6px; margin-bottom: 12px; font-size: 13px; }
  canvas { display: block; width: 600px; max-width: 100%; height: auto; aspect-ratio: 4/3; image-rendering: pixelated; border: 2px solid #606c80; background: #f5f5f5; }
  .row { display: flex; flex-wrap: wrap; gap: 8px; margin: 8px 0; }
  button { background: #2c3544; color: #eef3fa; border: 1px solid #526178; border-radius: 5px; padding: 6px 10px; cursor: pointer; font-family: inherit; }
</style>
</head>
<body>
<div class="banner"><strong>HOST / SYNTHETIC 4-APP SUITE PREVIEW</strong> — Native C++ <code>SuiteRouter</code> hosting real <code>RoadChase</code> + canonical <code>Eyes 1</code> + <code>Dither Gallery</code> + <code>Vibes</code>. Not physical device telemetry.</div>
<canvas id="lcd" width="400" height="300"></canvas>
<div class="row">
  <button onclick="act(3)">Up</button>
  <button onclick="act(2)">Down</button>
  <button onclick="act(1)">A (Launch/PP)</button>
  <button onclick="act(5)">B (Back/Rnd)</button>
  <button onclick="act(4)">Menu Chord (SEL+STR 0.8s)</button>
  <button onclick="act(7)">SELECT (Menu/Style)</button>
  <button onclick="act(6)">Y (HUD)</button>
  <button onclick="act(14)">X (Autoplay/Mood)</button>
</div>
<div class="row">
  <button onclick="act(9)">Dither L (Prev Eff)</button>
  <button onclick="act(10)">Dither R (Next Eff)</button>
  <button onclick="act(11)">Dither R-Stk Dn (Param)</button>
  <button onclick="act(12)">Dither Param +</button>
  <button onclick="act(13)">Dither Param -</button>
  <button onclick="act(15)">KEY Short</button>
</div>
<pre id="stats"></pre>
<script>
const ctx = document.getElementById('lcd').getContext('2d');
const img = ctx.createImageData(400, 300);
async function act(a) { await fetch('/api/action', {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({action:a})}); }
async function poll() {
  const r = await fetch('/api/state?dt=40'); const j = await r.json();
  const raw = Uint8Array.from(atob(j.pixelsB64), c => c.charCodeAt(0));
  for (let i=0; i<raw.length; i++) { const v = raw[i]; img.data[i*4]=v; img.data[i*4+1]=v; img.data[i*4+2]=v; img.data[i*4+3]=255; }
  ctx.putImageData(img, 0, 0);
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


def build_contact_sheet(panels: list[bytes]) -> bytes:
  sheet_w, sheet_h = WIDTH * 2, HEIGHT * 2
  out = bytearray(sheet_w * sheet_h)
  for idx, p in enumerate(panels[:4]):
    ox = (idx % 2) * WIDTH
    oy = (idx // 2) * HEIGHT
    for y in range(HEIGHT):
      dst = (oy + y) * sheet_w + ox
      src = y * WIDTH
      out[dst:dst + WIDTH] = p[src:src + WIDTH]
  return encode_png(sheet_w, sheet_h, bytes(out))


def encode_gif(w: int, h: int, frames: list[bytes], delay_cs: int = 8) -> bytes:
  header = b'GIF89a' + struct.pack('<HHBBB', w, h, 0x80, 0, 0) + bytes([18, 18, 18, 245, 245, 245])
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


class SuiteBridge:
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
      self._tmp = tempfile.TemporaryDirectory(prefix='rlcd-suite-preview-')
      bdir = Path(self._tmp.name)

    so_path = bdir / 'libsuitebridge.dylib'
    src = root / 'tools/rlcd_suite_bridge.cpp'
    cxx = shlex.split(os.environ.get('CXX', 'c++'))
    cmd = cxx + ['-std=c++14', '-O2', '-Wall', '-Wextra', '-shared', '-fPIC', str(src), '-o', str(so_path)]
    subprocess.run(cmd, check=True)
    self.lib = ctypes.CDLL(str(so_path))
    self.lib.suite_sim_create.restype = ctypes.c_void_p
    self.lib.suite_sim_destroy.argtypes = [ctypes.c_void_p]
    self.lib.suite_sim_reset.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    self.lib.suite_sim_tick.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    self.lib.suite_sim_trigger_action.argtypes = [ctypes.c_void_p, ctypes.c_int]
    self.lib.suite_sim_copy_pixels.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int]
    self.lib.suite_sim_get_stats.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]

    self.ptr = self.lib.suite_sim_create()
    self.lock = threading.Lock()
    self.px = (ctypes.c_uint8 * (WIDTH * HEIGHT))()
    self.stat_buf = ctypes.create_string_buffer(2048)

  def close(self) -> None:
    if self.ptr:
      self.lib.suite_sim_destroy(self.ptr)
      self.ptr = None
    if self._tmp is not None:
      self._tmp.cleanup()

  def step(self, dt_ms: int) -> tuple[bytes, dict]:
    with self.lock:
      if dt_ms > 0:
        self.lib.suite_sim_tick(self.ptr, dt_ms)
      self.lib.suite_sim_copy_pixels(self.ptr, ctypes.byref(self.px), WIDTH * HEIGHT)
      n = self.lib.suite_sim_get_stats(self.ptr, self.stat_buf, len(self.stat_buf))
      return bytes(self.px), json.loads(self.stat_buf.raw[:n].decode('utf-8'))

  def action(self, act: int) -> None:
    with self.lock:
      self.lib.suite_sim_trigger_action(self.ptr, act)

  def reset(self, seed: int = 0x1234567) -> None:
    with self.lock:
      self.lib.suite_sim_reset(self.ptr, seed)


def run_selftest(capture_dir: Path | None, build_dir: Path | None) -> None:
  bridge = SuiteBridge(build_dir)
  try:
    gif_frames = []
    # 1. Cold boot MENU
    px_menu, st_menu = bridge.step(40)
    assert st_menu['route'] == 'MENU'
    assert st_menu['selected'] == 'ROADCHASE'
    assert st_menu['audioMutedBySuite'] is True
    assert st_menu['audioPeakAbs'] == 0
    for _ in range(4):
      gif_frames.append(px_menu)

    # 2. Launch ROADCHASE, start active PLAY, verify audio active + driving
    bridge.action(1)  # Launch ROADCHASE (Title)
    bridge.action(1)  # Start PLAY
    px_rc = px_menu
    for _ in range(30):
      px_rc, st_rc = bridge.step(40)
      gif_frames.append(px_rc)
    assert st_rc['route'] == 'ROADCHASE'
    assert st_rc['rcState'] == 'PLAY'
    assert st_rc['rcScore'] > 0
    assert st_rc['audioMutedBySuite'] is False
    saved_score = st_rc['rcScore']

    # 3. Hold SELECT+START 850 ms -> MENU; RoadChase paused, audio quiet!
    bridge.action(4)
    for _ in range(10):
      px_m2, st_m2 = bridge.step(40)
    assert st_m2['route'] == 'MENU'
    assert st_m2['hasReturnApp'] is True
    assert st_m2['rcState'] == 'PAUSE'
    assert st_m2['audioMutedBySuite'] is True
    assert st_m2['audioPeakAbs'] == 0

    # 4. Select DOWN -> EYES 1, launch, cycle personality, verify quiet audio & black background
    bridge.action(2)  # Down to EYES 1
    px_sel_eyes, st_sel_eyes = bridge.step(40)
    assert st_sel_eyes['selected'] == 'EYES 1'
    for _ in range(4):
      gif_frames.append(px_sel_eyes)
    bridge.action(1)  # Launch EYES 1
    for _ in range(15):
      px_eyes1, st_eyes1 = bridge.step(40)
      gif_frames.append(px_eyes1)
    assert st_eyes1['route'] == 'EYES1'
    assert st_eyes1['eyesPersona'] == 'CURIOUS'
    assert st_eyes1['audioMutedBySuite'] is True
    assert st_eyes1['audioPeakAbs'] == 0
    assert px_eyes1[299 * WIDTH + 0] < 32  # Black polarity background
    assert px_eyes1[150 * WIDTH + 120] > 200  # White eye sclera

    bridge.action(7)  # Cycle -> DREAMY -> CHEEKY
    bridge.action(7)
    for _ in range(15):
      px_eyes_cheeky, st_eyes2 = bridge.step(40)
      gif_frames.append(px_eyes_cheeky)
    assert st_eyes2['eyesPersona'] == 'CHEEKY'

    # 5. Chord to MENU -> Select DOWN to DITHER -> launch, verify audio quiet, controls, params, Y HUD, and Apps menu switch
    bridge.action(4)
    _, st_m3 = bridge.step(40)
    assert st_m3['route'] == 'MENU'
    bridge.action(2)  # Down to DITHER
    px_sel_dg, st_sel_dg = bridge.step(40)
    assert st_sel_dg['selected'] == 'DITHER'
    for _ in range(3):
      gif_frames.append(px_sel_dg)
    bridge.action(1)  # Launch DITHER
    for _ in range(12):
      px_dg, st_dg = bridge.step(40)
      gif_frames.append(px_dg)
    assert st_dg['route'] == 'DITHER'
    assert st_dg['audioMutedBySuite'] is True
    assert st_dg['audioPeakAbs'] == 0
    assert st_dg['dgEffect'] == 'plasma'

    # Cycle effect -> spiral (index 5) and test right-stick param select & adjust + Y HUD toggle + A pause/B randomize
    for _ in range(4):
      bridge.action(10)  # Next effect -> noise -> rain -> stars -> spiral
    for _ in range(10):
      px_dg_spiral, st_dg2 = bridge.step(40)
      gif_frames.append(px_dg_spiral)
    assert st_dg2['dgEffect'] == 'spiral'
    bridge.action(16)  # R-stick up -> Zoom 1.25x
    bridge.action(12)  # R-stick right -> Spiral speed 2 -> 3
    _, st_dg_z = bridge.step(40)
    assert abs(st_dg_z['dgZoom'] - 1.25) < 0.01
    assert st_dg_z['dgParamVal'] == 3
    bridge.action(8)   # Solo START tap -> Advanced Params Mode
    bridge.action(11)  # R-stick down -> select param 1 (turns=3)
    bridge.action(12)  # R-stick right -> turns=4
    _, st_dg3 = bridge.step(40)
    assert st_dg3['dgAdvMode'] is True
    assert st_dg3['dgSelectedParam'] == 1
    assert st_dg3['dgParamVal'] == 4
    bridge.action(17)  # Right Stick Click -> Reset params + zoom 1.00x
    bridge.action(8)   # Solo START tap -> return to Speed/Zoom mode
    _, st_dg_rst = bridge.step(40)
    assert abs(st_dg_rst['dgZoom'] - 1.0) < 0.01
    assert st_dg_rst['dgAdvMode'] is False
    bridge.action(6)  # Y hide overlays
    _, st_dg_ov = bridge.step(40)
    assert st_dg_ov['overlayVisible'] is False
    bridge.action(6)  # Y restore overlays
    _, st_dg_ov2 = bridge.step(40)
    assert st_dg_ov2['overlayVisible'] is True
    bridge.action(1)  # A pause
    _, st_dg_p = bridge.step(40)
    assert st_dg_p['dgPlaying'] is False
    bridge.action(5)  # B randomize + play
    _, st_dg_r = bridge.step(40)
    assert st_dg_r['dgPlaying'] is True

    # 6. Switch to VIBES via Dither Apps menu -> Browse -> Live -> Info -> Return -> RoadChase
    bridge.action(7)  # Solo SELECT
    for _ in range(5):
      _, st_dgm = bridge.step(40)
    assert st_dgm['dgMenuOpen'] is True
    bridge.action(2)  # Down to Apps
    bridge.action(1)  # Enter Apps
    for _ in range(3):
      bridge.action(2)  # Down to index 3 (VIBES)
    bridge.action(1)  # Launch VIBES
    _, st_vb = bridge.step(40)
    assert st_vb['route'] == 'VIBES'
    assert st_vb['vibesMode'] == 'browse'
    bridge.action(1)  # A -> Live
    _, st_vb2 = bridge.step(40)
    assert st_vb2['vibesMode'] == 'live'
    bridge.action(14)  # X -> Info
    _, st_vb_info = bridge.step(40)
    assert st_vb_info['vibesMode'] == 'info'
    bridge.action(5)  # B -> Return to Live
    _, st_vb_live = bridge.step(40)
    assert st_vb_live['vibesMode'] == 'live'
    bridge.action(4)  # Menu chord -> test SENSORS modal (X in MENU) + then select ROADCHASE (idx 0)
    _, st_m4 = bridge.step(40)
    assert st_m4['route'] == 'MENU'
    bridge.action(14)  # X -> open SENSORS modal (Page 0)
    px_sens0, st_sens0 = bridge.step(40)
    assert st_sens0['sensorsModal'] is True
    assert st_sens0['sensorsPage'] == 0
    bridge.action(10)  # Left-stick Right -> Page 1 (CONTROLS 2/3)
    px_sens1, st_sens1 = bridge.step(40)
    assert st_sens1['sensorsPage'] == 1
    assert st_sens1['tiltEnabled'] is False
    assert st_sens1['hapticMode'] == 'OFF'
    bridge.action(1)  # A -> Toggle Tilt ON (cursor 0)
    _, st_sens_t = bridge.step(40)
    assert st_sens_t['tiltEnabled'] is True
    bridge.action(1)  # A -> Toggle Tilt back OFF so state clean
    bridge.action(10)  # Left-stick Right -> Page 2 (ABOUT 3/3)
    px_sens2, st_sens2 = bridge.step(40)
    assert st_sens2['sensorsPage'] == 2
    bridge.action(5)  # B -> close modal cleanly back to MENU
    _, st_m4_close = bridge.step(40)
    assert st_m4_close['sensorsModal'] is False
    for _ in range(3):
      bridge.action(3)  # Up to ROADCHASE
    bridge.action(1)  # Launch ROADCHASE
    _, st_res = bridge.step(40)
    assert st_res['route'] == 'ROADCHASE'
    assert st_res['rcState'] == 'PAUSE'
    assert st_res['rcScore'] >= saved_score

    if capture_dir is not None:
      capture_dir.mkdir(parents=True, exist_ok=True)
      (capture_dir / 'rlcd-suite-menu.png').write_bytes(encode_png(WIDTH, HEIGHT, px_menu))
      (capture_dir / 'rlcd-suite-roadchase.png').write_bytes(encode_png(WIDTH, HEIGHT, px_rc))
      (capture_dir / 'rlcd-suite-eyes1.png').write_bytes(encode_png(WIDTH, HEIGHT, px_eyes1))
      (capture_dir / 'rlcd-suite-dither.png').write_bytes(encode_png(WIDTH, HEIGHT, px_dg_spiral))
      (capture_dir / 'rlcd-suite-sensors-0.png').write_bytes(encode_png(WIDTH, HEIGHT, px_sens0))
      (capture_dir / 'rlcd-suite-sensors-1.png').write_bytes(encode_png(WIDTH, HEIGHT, px_sens1))
      (capture_dir / 'rlcd-suite-sensors-2.png').write_bytes(encode_png(WIDTH, HEIGHT, px_sens2))
      (capture_dir / 'rlcd-suite-contact.png').write_bytes(
          build_contact_sheet([px_menu, px_rc, px_eyes1, px_dg_spiral]))
      (capture_dir / 'rlcd-suite-demo.gif').write_bytes(encode_gif(WIDTH, HEIGHT, gif_frames))
      print(f'SUITE SELF-TEST PASS + MEDIA WRITTEN: {capture_dir}')
    else:
      print('SUITE SELF-TEST PASS')
  finally:
    bridge.close()


def serve(port: int, build_dir: Path | None) -> None:
  if port == 8769:
    raise SystemExit('Port 8769 is reserved/disallowed; use e.g. 8772.')
  bridge = SuiteBridge(build_dir)

  class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
      return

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
        body = json.dumps({
            'pixelsB64': base64.b64encode(px).decode('ascii'),
            'stats': st,
        }).encode('utf-8')
        self.send_response(HTTPStatus.OK)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)
      else:
        self.send_error(HTTPStatus.NOT_FOUND)

    def do_POST(self):
      if self.path == '/api/action':
        n = int(self.headers.get('Content-Length', '0'))
        data = json.loads(self.rfile.read(n).decode('utf-8'))
        bridge.action(int(data.get('action', 0)))
        self.send_response(HTTPStatus.OK)
        self.send_header('Content-Type', 'application/json')
        self.end_headers()
        self.wfile.write(b'{"ok":true}')
      else:
        self.send_error(HTTPStatus.NOT_FOUND)

  httpd = ThreadingHTTPServer(('127.0.0.1', port), Handler)
  print(f'RLCD Suite local host preview on http://127.0.0.1:{port}/')
  try:
    httpd.serve_forever()
  finally:
    bridge.close()


if __name__ == '__main__':
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument('--port', type=int, default=8772)
  parser.add_argument('--self-test', action='store_true')
  parser.add_argument('--capture-media', type=Path, default=None)
  parser.add_argument('--build-dir', type=Path, default=None)
  args = parser.parse_args()
  if args.self_test:
    run_selftest(args.capture_media.resolve() if args.capture_media else None, args.build_dir)
  else:
    serve(args.port, args.build_dir)
