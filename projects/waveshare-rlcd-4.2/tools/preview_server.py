#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Localhost developer preview server backed by compiled native SketchToy C++ core."""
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
import sys
import threading
import time
import urllib.request
import zlib

WIDTH = 400
HEIGHT = 300

HTML_PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>SketchToy v0.1.2 — Local Developer Preview (SIMULATED)</title>
<style>
  *, *::before, *::after { box-sizing: border-box; }
  body { font-family: ui-monospace, Menlo, Consolas, monospace; background: #14171c; color: #e6ebf2; margin: 12px; }
  .banner { background: #2b2112; border: 1px solid #d4962a; color: #ffd480; padding: 8px 12px; margin-bottom: 12px; border-radius: 6px; font-size: 13px; max-width: 100%; overflow-wrap: anywhere; }
  .layout { display: flex; flex-wrap: wrap; gap: 16px; align-items: flex-start; min-width: 0; }
  .screen-wrap { flex: 0 1 auto; max-width: 100%; min-width: 0; background: #222730; padding: 12px; border-radius: 8px; border: 1px solid #394252; }
  canvas { display: block; width: 600px; max-width: 100%; height: auto; aspect-ratio: 4 / 3; image-rendering: pixelated; border: 2px solid #606c80; background: #f5f5f5; }
  .panel { width: 390px; max-width: 100%; min-width: 0; background: #1c2028; padding: 12px; border-radius: 8px; border: 1px solid #323946; font-size: 12px; }
  .row { display: flex; gap: 8px; align-items: center; margin-bottom: 8px; flex-wrap: wrap; min-width: 0; }
  .stick-controls { flex: 1 1 150px; min-width: 0; }
  .stick-pad { width: 120px; height: 120px; max-width: 100%; border: 2px solid #728199; background: #101318; position: relative; border-radius: 8px; touch-action: none; cursor: crosshair; }
  .stick-dot { width: 16px; height: 16px; border-radius: 50%; background: #52c4ff; position: absolute; left: 52px; top: 52px; pointer-events: none; }
  button { background: #2c3544; color: #eef3fa; border: 1px solid #526178; border-radius: 5px; padding: 6px 10px; cursor: pointer; font-family: inherit; font-size: 12px; max-width: 100%; }
  button.active, button:active { background: #f2a93b; color: #14171c; font-weight: bold; }
  input { max-width: 100%; }
  .metrics { display: grid; grid-template-columns: repeat(auto-fit, minmax(135px, 1fr)); gap: 6px; background: #12151a; padding: 8px; border-radius: 6px; border: 1px solid #2c3340; min-width: 0; }
  .metrics > div { min-width: 0; overflow-wrap: anywhere; }
  .hint { color: #9aa7ba; font-size: 11px; line-height: 1.4; overflow-wrap: anywhere; }
  @media (max-width: 480px) {
    body { margin: 8px; }
    .screen-wrap, .panel { padding: 8px; }
  }
</style>
</head>
<body>
<div class="banner">
  <strong>SIMULATED LOCAL DEVELOPER PREVIEW</strong> — Exercises the compiled native C++ SketchToy production core (<code>SketchControllers</code>, <code>SketchEngine</code>, <code>SketchScheduler</code>, <code>SketchRenderer</code>) on virtual 10 ms / 40 ms timers. Not connected to hardware USB/SPI.
</div>
<div class="layout">
  <div class="screen-wrap">
    <canvas id="lcd" width="400" height="300"></canvas>
    <div class="row" style="margin-top:8px;">
      <button id="demoBtn">Run Demo Trace</button>
      <button id="resetBtn">Reset Canvas</button>
      <button id="stallPresetBtn">Preset: 27ms + 100ms/5th</button>
      <button id="fastPresetBtn">Preset: 0ms Ideal</button>
    </div>
  </div>
  <div class="panel">
    <div class="row">
      <div>
        <div><strong>Left Pad Stick (0x50 Erase)</strong></div>
        <div class="stick-pad" id="padStickPad"><div class="stick-dot" id="padStickDot" style="background:#ff7a59;"></div></div>
      </div>
      <div>
        <div><strong>Right SparkFun Stick (0x20 Draw)</strong></div>
        <div class="stick-pad" id="stickPad"><div class="stick-dot" id="stickDot"></div></div>
      </div>
      <div class="stick-controls">
        <div class="row"><button id="clickBtn">Hold Right Stick Click (Bold / Space)</button></div>
        <div class="row"><label><input type="checkbox" id="stickOnline" checked> Right Stick Online</label></div>
        <div class="row"><label><input type="checkbox" id="padOnline" checked> Left Gamepad Online</label></div>
        <div class="hint">Keys: Arrows=Draw Stick, WASD=Erase Stick, Space=Bold Click, 1/2/3=A/B/X Shape, Y/H=HUD, [/] or -/==Size</div>
      </div>
    </div>
    <div class="row">
      <strong>Adafruit Seesaw Gamepad (0x50) Buttons</strong>
    </div>
    <div class="row">
      <button data-bit="0" id="btnSel">SELECT (-1)</button>
      <button data-bit="16" id="btnStr">START (+1)</button>
      <button data-bit="5" id="btnA">A Round</button>
      <button data-bit="1" id="btnB">B Square</button>
      <button data-bit="6" id="btnX">X Diamond</button>
      <button data-bit="2" id="btnY">Y HUD</button>
    </div>
    <div style="margin:8px 0;">
      <strong>Simulated Display Timing</strong>
      <div class="row">
        <label>Base xfer ms: <input type="number" id="baseMs" value="27" min="0" max="250" style="width:52px;"></label>
        <label>Stall ms: <input type="number" id="stallMs" value="100" min="0" max="500" style="width:52px;"></label>
        <label>Every N: <input type="number" id="stallN" value="5" min="0" max="50" style="width:45px;"></label>
        <button id="applyTiming">Apply</button>
      </div>
    </div>
    <div class="metrics" id="metrics">Loading...</div>
  </div>
</div>
<script>
const canvas = document.getElementById('lcd');
const ctx = canvas.getContext('2d');
const img = ctx.createImageData(400, 300);
let rawX = 512, rawY = 512, clickDown = false, padMask = 0, padRawX = 512, padRawY = 512;
const keyDrawStick = new Set();
const keyEraseStick = new Set();

function recomputeDrawStickFromKeys() {
  if (keyDrawStick.size === 0) return;
  let sx = 0, sy = 0;
  if (keyDrawStick.has('ArrowLeft')) sx -= 1;
  if (keyDrawStick.has('ArrowRight')) sx += 1;
  if (keyDrawStick.has('ArrowUp')) sy -= 1;
  if (keyDrawStick.has('ArrowDown')) sy += 1;
  // Right stick: vx=-decodeAxis(rawY), vy=+decodeAxis(rawX).
  rawX = Math.max(0, Math.min(1023, 512 + sy * 460));
  rawY = Math.max(0, Math.min(1023, 512 - sx * 460));
  updateStickDot();
}

function recomputeEraseStickFromKeys() {
  if (keyEraseStick.size === 0) return;
  let sx = 0, sy = 0;
  if (keyEraseStick.has('KeyA')) sx -= 1;
  if (keyEraseStick.has('KeyD')) sx += 1;
  if (keyEraseStick.has('KeyW')) sy -= 1;
  if (keyEraseStick.has('KeyS')) sy += 1;
  // Left gamepad stick (#5743): vx=-decodeAxis(padRawX), vy=+decodeAxis(padRawY).
  padRawX = Math.max(0, Math.min(1023, 512 - sx * 460));
  padRawY = Math.max(0, Math.min(1023, 512 + sy * 460));
  updatePadStickDot();
}

function updateStickDot() {
  const dot = document.getElementById('stickDot');
  dot.style.left = Math.round(((1023 - rawY) / 1023) * 104) + 'px';
  dot.style.top = Math.round((rawX / 1023) * 104) + 'px';
}

function updatePadStickDot() {
  const dot = document.getElementById('padStickDot');
  dot.style.left = Math.round(((1023 - padRawX) / 1023) * 104) + 'px';
  dot.style.top = Math.round((padRawY / 1023) * 104) + 'px';
}

async function postJson(url, body) {
  await fetch(url, { method: 'POST', headers: {'Content-Type':'application/json'}, body: JSON.stringify(body) });
}

function sendInput() {
  return postJson('/api/input', {
    rawX, rawY, clickDown,
    stickOnline: document.getElementById('stickOnline').checked,
    padRawX, padRawY,
    padDownMask: padMask,
    padOnline: document.getElementById('padOnline').checked
  });
}

const stickPad = document.getElementById('stickPad');
let draggingRight = false;
function handleStickPointer(e) {
  const r = stickPad.getBoundingClientRect();
  const nx = Math.max(0, Math.min(1, (e.clientX - r.left) / r.width));
  const ny = Math.max(0, Math.min(1, (e.clientY - r.top) / r.height));
  rawX = Math.round(ny * 1023);
  rawY = Math.round((1 - nx) * 1023);
  updateStickDot();
  sendInput();
}
function releaseRightStickDrag() {
  if (!draggingRight) return;
  draggingRight = false;
  if (keyDrawStick.size === 0) {
    rawX = 512;
    rawY = 512;
    updateStickDot();
  } else {
    recomputeDrawStickFromKeys();
  }
  sendInput();
}
stickPad.addEventListener('pointerdown', e => {
  e.preventDefault();
  draggingRight = true;
  if (stickPad.setPointerCapture) stickPad.setPointerCapture(e.pointerId);
  handleStickPointer(e);
});
stickPad.addEventListener('pointermove', e => { if (draggingRight) handleStickPointer(e); });
stickPad.addEventListener('pointerup', releaseRightStickDrag);
stickPad.addEventListener('pointercancel', releaseRightStickDrag);
stickPad.addEventListener('lostpointercapture', releaseRightStickDrag);

const padStickPad = document.getElementById('padStickPad');
let draggingLeft = false;
function handlePadStickPointer(e) {
  const r = padStickPad.getBoundingClientRect();
  const nx = Math.max(0, Math.min(1, (e.clientX - r.left) / r.width));
  const ny = Math.max(0, Math.min(1, (e.clientY - r.top) / r.height));
  padRawX = Math.round((1 - nx) * 1023);
  padRawY = Math.round(ny * 1023);
  updatePadStickDot();
  sendInput();
}
function releaseLeftStickDrag() {
  if (!draggingLeft) return;
  draggingLeft = false;
  if (keyEraseStick.size === 0) {
    padRawX = 512;
    padRawY = 512;
    updatePadStickDot();
  } else {
    recomputeEraseStickFromKeys();
  }
  sendInput();
}
padStickPad.addEventListener('pointerdown', e => {
  e.preventDefault();
  draggingLeft = true;
  if (padStickPad.setPointerCapture) padStickPad.setPointerCapture(e.pointerId);
  handlePadStickPointer(e);
});
padStickPad.addEventListener('pointermove', e => { if (draggingLeft) handlePadStickPointer(e); });
padStickPad.addEventListener('pointerup', releaseLeftStickDrag);
padStickPad.addEventListener('pointercancel', releaseLeftStickDrag);
padStickPad.addEventListener('lostpointercapture', releaseLeftStickDrag);

const clickBtn = document.getElementById('clickBtn');
function releaseClickBtn() {
  if (!clickDown) return;
  clickDown = false;
  clickBtn.classList.remove('active');
  sendInput();
}
clickBtn.addEventListener('pointerdown', e => {
  e.preventDefault();
  clickDown = true;
  clickBtn.classList.add('active');
  sendInput();
});
clickBtn.addEventListener('pointerup', releaseClickBtn);
clickBtn.addEventListener('pointercancel', releaseClickBtn);
clickBtn.addEventListener('pointerleave', releaseClickBtn);

document.querySelectorAll('button[data-bit]').forEach(btn => {
  const bit = 1 << Number(btn.dataset.bit);
  btn.addEventListener('pointerdown', e => {
    e.preventDefault();
    padMask |= bit;
    btn.classList.add('active');
    sendInput();
  });
  const up = () => {
    if ((padMask & bit) === 0 && !btn.classList.contains('active')) return;
    padMask &= ~bit;
    btn.classList.remove('active');
    sendInput();
  };
  btn.addEventListener('pointerup', up);
  btn.addEventListener('pointercancel', up);
  btn.addEventListener('pointerleave', up);
});

const keyBitMap = { Digit1: 5, Digit2: 1, Digit3: 6, KeyH: 2, KeyY: 2, BracketLeft: 0, Minus: 0, BracketRight: 16, Equal: 16 };
function releaseAllVirtualInputs() {
  const hadAny = keyDrawStick.size > 0 || keyEraseStick.size > 0 || draggingRight || draggingLeft ||
                 clickDown || padMask !== 0 || rawX !== 512 || rawY !== 512 || padRawX !== 512 || padRawY !== 512;
  keyDrawStick.clear();
  keyEraseStick.clear();
  draggingRight = false;
  draggingLeft = false;
  rawX = 512;
  rawY = 512;
  padRawX = 512;
  padRawY = 512;
  updateStickDot();
  updatePadStickDot();
  clickDown = false;
  clickBtn.classList.remove('active');
  padMask = 0;
  document.querySelectorAll('button[data-bit]').forEach(btn => btn.classList.remove('active'));
  if (hadAny) sendInput();
}
window.addEventListener('blur', releaseAllVirtualInputs);
document.addEventListener('visibilitychange', () => {
  if (document.hidden) releaseAllVirtualInputs();
});
window.addEventListener('keydown', e => {
  if (e.ctrlKey || e.metaKey || e.altKey || e.repeat) return;
  if (['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.code)) {
    keyDrawStick.add(e.code); recomputeDrawStickFromKeys(); sendInput(); e.preventDefault();
  } else if (['KeyW','KeyA','KeyS','KeyD'].includes(e.code)) {
    keyEraseStick.add(e.code); recomputeEraseStickFromKeys(); sendInput(); e.preventDefault();
  } else if (e.code === 'Space') {
    clickDown = true; clickBtn.classList.add('active'); sendInput(); e.preventDefault();
  } else if (e.code in keyBitMap) {
    padMask |= (1 << keyBitMap[e.code]); sendInput();
  }
});
window.addEventListener('keyup', e => {
  if (['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.code)) {
    keyDrawStick.delete(e.code); if (keyDrawStick.size === 0) { rawX = 512; rawY = 512; updateStickDot(); } else recomputeDrawStickFromKeys(); sendInput();
  } else if (['KeyW','KeyA','KeyS','KeyD'].includes(e.code)) {
    keyEraseStick.delete(e.code); if (keyEraseStick.size === 0) { padRawX = 512; padRawY = 512; updatePadStickDot(); } else recomputeEraseStickFromKeys(); sendInput();
  } else if (e.code === 'Space') {
    clickDown = false; clickBtn.classList.remove('active'); sendInput();
  } else if (e.code in keyBitMap) {
    padMask &= ~(1 << keyBitMap[e.code]); sendInput();
  }
});

document.getElementById('demoBtn').onclick = () => postJson('/api/demo', {});
document.getElementById('resetBtn').onclick = () => postJson('/api/reset', {});
document.getElementById('applyTiming').onclick = () => postJson('/api/timing', {
  baseMs: Number(document.getElementById('baseMs').value),
  stallMs: Number(document.getElementById('stallMs').value),
  stallEveryN: Number(document.getElementById('stallN').value)
});
document.getElementById('stallPresetBtn').onclick = () => {
  document.getElementById('baseMs').value = 27;
  document.getElementById('stallMs').value = 100;
  document.getElementById('stallN').value = 5;
  document.getElementById('applyTiming').click();
};
document.getElementById('fastPresetBtn').onclick = () => {
  document.getElementById('baseMs').value = 0;
  document.getElementById('stallMs').value = 0;
  document.getElementById('stallN').value = 0;
  document.getElementById('applyTiming').click();
};

async function poll() {
  try {
    const res = await fetch('/api/state?dt=40');
    const data = await res.json();
    const raw = Uint8Array.from(atob(data.frame_b64), c => c.charCodeAt(0));
    for (let i = 0; i < raw.length; i++) {
      const v = raw[i];
      img.data[i * 4] = v;
      img.data[i * 4 + 1] = v;
      img.data[i * 4 + 2] = v;
      img.data[i * 4 + 3] = 255;
    }
    ctx.putImageData(img, 0, 0);
    const s = data.stats;
    document.getElementById('metrics').innerHTML = `
      <div><strong>FPS (sim):</strong> ${s.fps}</div>
      <div><strong>Mode:</strong> ${s.mode} (${s.effectiveBrushSize}/${s.brushSize} ${s.brushShape})</div>
      <div><strong>Render ms:</strong> ${s.lastRenderMs} (max ${s.maxRenderMs})</div>
      <div><strong>Xfer Gap (incl. idle/skip):</strong> ${s.hasTransferGap ? s.transferLastGapMs + ' (max ' + s.transferMaxGapMs + ') ms' : '--'}</div>
      <div><strong>Cycle Gap:</strong> ${s.displayLastGapMs} (max ${s.displayMaxGapMs}) ms</div>
      <div><strong>Lat Old/New:</strong> ${s.hasLatency ? s.lastOldestLatencyMs + '/' + s.lastLatestLatencyMs : '--'} ms</div>
      <div><strong>Lat Worst:</strong> ${s.hasLatency ? s.maxInputLatencyMs : '--'} ms</div>
      <div><strong>Input Gap max:</strong> ${s.inputMaxGapMs} ms</div>
      <div><strong>Marks / Coalesced:</strong> ${s.markedPixels} / ${s.coalescedInputs}</div>`;
  } catch (err) {}
  setTimeout(poll, 40);
}
poll();
</script>
</body>
</html>
"""


def write_gray_png(path: Path, width: int, height: int, pixels: bytes) -> None:
  def chunk(tag: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(tag + data) & 0xFFFFFFFF
    return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', crc)

  raw_rows = bytearray()
  for y in range(height):
    raw_rows.append(0)
    raw_rows.extend(pixels[y * width:(y + 1) * width])
  ihdr = struct.pack('>IIBBBBB', width, height, 8, 0, 0, 0, 0)
  idat = zlib.compress(bytes(raw_rows), level=9)
  path.write_bytes(
      b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', ihdr) + chunk(b'IDAT', idat) + chunk(b'IEND', b'')
  )


def lzw_compress_gif(indices: bytes, min_code_size: int = 2) -> bytes:
  clear_code = 1 << min_code_size
  eoi_code = clear_code + 1
  code_size = min_code_size + 1
  next_code = eoi_code + 1
  table = {(i,): i for i in range(clear_code)}

  out = bytearray()
  bit_buf = 0
  bit_cnt = 0

  def emit(code: int) -> None:
    nonlocal bit_buf, bit_cnt
    bit_buf |= (code << bit_cnt)
    bit_cnt += code_size
    while bit_cnt >= 8:
      out.append(bit_buf & 0xFF)
      bit_buf >>= 8
      bit_cnt -= 8

  emit(clear_code)
  w = (indices[0],)
  for b in indices[1:]:
    wk = w + (b,)
    if wk in table:
      w = wk
    else:
      emit(table[w])
      if next_code < 4096:
        table[wk] = next_code
        next_code += 1
        if next_code > (1 << code_size) and code_size < 12:
          code_size += 1
      else:
        emit(clear_code)
        table = {(i,): i for i in range(clear_code)}
        code_size = min_code_size + 1
        next_code = eoi_code + 1
      w = (b,)
  emit(table[w])
  emit(eoi_code)
  if bit_cnt > 0:
    out.append(bit_buf & 0xFF)

  blocks = bytearray([min_code_size])
  for i in range(0, len(out), 255):
    sub = out[i:i + 255]
    blocks.append(len(sub))
    blocks.extend(sub)
  blocks.append(0)
  return bytes(blocks)


def write_bw_gif(path: Path, width: int, height: int, frames: list, delay_cs: int = 6) -> None:
  header = b'GIF89a' + struct.pack('<HHBBB', width, height, 0x91, 0, 0)
  # 4-color global palette: 0=ink(18), 1=paper(245), 2=0, 3=0
  palette = bytes([18, 18, 18, 245, 245, 245, 0, 0, 0, 0, 0, 0])
  netscape = b'\x21\xFF\x0BNETSCAPE2.0\x03\x01\x00\x00\x00'
  parts = [header, palette, netscape]
  for px in frames:
    gce = b'\x21\xF9\x04\x00' + struct.pack('<H', delay_cs) + b'\x00\x00'
    img_desc = struct.pack('<BHHHHB', 0x2C, 0, 0, width, height, 0x00)
    idx = bytes(1 if b > 128 else 0 for b in px)
    parts.extend([gce, img_desc, lzw_compress_gif(idx, 2)])
  parts.append(b'\x3B')
  path.write_bytes(b''.join(parts))


def compile_bridge(root: Path, build_dir: Path) -> Path:
  build_dir.mkdir(parents=True, exist_ok=True)
  ext = '.dylib' if sys.platform == 'darwin' else '.so'
  lib_path = build_dir / f'libsketchtoy_bridge{ext}'
  cxx = shlex.split(os.environ.get('CXX', 'c++'))
  subprocess.run(
      cxx + [
          '-std=c++14', '-Wall', '-Wextra', '-Werror', '-O2', '-shared', '-fPIC',
          str(root / 'tools/preview_bridge.cpp'), '-o', str(lib_path),
      ],
      check=True,
  )
  return lib_path


class SimBridge:
  def __init__(self, lib_path: Path):
    self.lib = ctypes.CDLL(str(lib_path))
    self.lib.sketch_sim_create.restype = ctypes.c_void_p
    self.lib.sketch_sim_destroy.argtypes = [ctypes.c_void_p]
    self.lib.sketch_sim_reset.argtypes = [ctypes.c_void_p]
    self.lib.sketch_sim_set_stick.argtypes = [
        ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int]
    self.lib.sketch_sim_set_pad.argtypes = [
        ctypes.c_void_p, ctypes.c_uint32, ctypes.c_int]
    self.lib.sketch_sim_set_pad_stick.argtypes = [
        ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
    self.lib.sketch_sim_set_timing.argtypes = [
        ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int]
    self.lib.sketch_sim_start_demo.argtypes = [ctypes.c_void_p]
    self.lib.sketch_sim_tick.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    self.lib.sketch_sim_copy_pixels.argtypes = [
        ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint8), ctypes.c_int]
    self.lib.sketch_sim_get_stats.argtypes = [
        ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]

    self.handle = self.lib.sketch_sim_create()
    self.lock = threading.Lock()
    self.pix_buf = (ctypes.c_uint8 * (WIDTH * HEIGHT))()
    self.stat_buf = ctypes.create_string_buffer(2048)

  def close(self) -> None:
    with self.lock:
      if self.handle:
        self.lib.sketch_sim_destroy(self.handle)
        self.handle = None

  def state(self, dt_ms: int = 0) -> dict:
    with self.lock:
      if dt_ms > 0:
        self.lib.sketch_sim_tick(self.handle, int(dt_ms))
      self.lib.sketch_sim_copy_pixels(self.handle, self.pix_buf, WIDTH * HEIGHT)
      self.lib.sketch_sim_get_stats(self.handle, self.stat_buf, len(self.stat_buf))
      return {
          'stats': json.loads(self.stat_buf.value.decode('utf-8')),
          'frame_bytes': bytes(self.pix_buf),
      }

  def reset(self) -> None:
    with self.lock:
      self.lib.sketch_sim_reset(self.handle)

  def start_demo(self) -> None:
    with self.lock:
      self.lib.sketch_sim_start_demo(self.handle)

  def set_input(self, data: dict) -> None:
    with self.lock:
      self.lib.sketch_sim_set_stick(
          self.handle,
          int(data.get('rawX', 512)),
          int(data.get('rawY', 512)),
          1 if data.get('clickDown', False) else 0,
          1 if data.get('stickOnline', True) else 0,
      )
      self.lib.sketch_sim_set_pad(
          self.handle,
          int(data.get('padDownMask', 0)),
          1 if data.get('padOnline', True) else 0,
      )
      if 'padRawX' in data or 'padRawY' in data:
        self.lib.sketch_sim_set_pad_stick(
            self.handle,
            int(data.get('padRawX', 512)),
            int(data.get('padRawY', 512)),
        )

  def set_timing(self, data: dict) -> None:
    with self.lock:
      self.lib.sketch_sim_set_timing(
          self.handle,
          int(data.get('baseMs', 27)),
          int(data.get('stallMs', 100)),
          int(data.get('stallEveryN', 5)),
      )


def make_handler(bridge: SimBridge):
  class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
      pass

    def _send_json(self, obj: dict, status: int = 200) -> None:
      payload = json.dumps(obj).encode('utf-8')
      self.send_response(status)
      self.send_header('Content-Type', 'application/json')
      self.send_header('Content-Length', str(len(payload)))
      self.end_headers()
      self.wfile.write(payload)

    def do_GET(self) -> None:
      if self.path == '/' or self.path.startswith('/index.html'):
        body = HTML_PAGE.encode('utf-8')
        self.send_response(HTTPStatus.OK)
        self.send_header('Content-Type', 'text/html; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)
      elif self.path.startswith('/api/state'):
        dt = 0
        if 'dt=' in self.path:
          try:
            dt = max(0, min(500, int(self.path.split('dt=')[1].split('&')[0])))
          except ValueError:
            dt = 0
        st = bridge.state(dt)
        self._send_json({
            'stats': st['stats'],
            'frame_b64': base64.b64encode(st['frame_bytes']).decode('ascii'),
        })
      else:
        self.send_error(HTTPStatus.NOT_FOUND)

    def do_POST(self) -> None:
      length = int(self.headers.get('Content-Length', '0'))
      raw = self.rfile.read(length) if length > 0 else b'{}'
      data = json.loads(raw.decode('utf-8')) if raw else {}
      if self.path == '/api/input':
        bridge.set_input(data)
        self._send_json({'ok': True})
      elif self.path == '/api/timing':
        bridge.set_timing(data)
        self._send_json({'ok': True})
      elif self.path == '/api/demo':
        bridge.start_demo()
        self._send_json({'ok': True})
      elif self.path == '/api/reset':
        bridge.reset()
        self._send_json({'ok': True})
      else:
        self.send_error(HTTPStatus.NOT_FOUND)

  return Handler


def run_self_test_and_capture(bridge: SimBridge, capture_dir: Path | None) -> None:
  server = ThreadingHTTPServer(('127.0.0.1', 0), make_handler(bridge))
  port = server.server_address[1]
  thread = threading.Thread(target=server.serve_forever, daemon=True)
  thread.start()
  base = f'http://127.0.0.1:{port}'
  try:
    def get_json(path: str) -> dict:
      with urllib.request.urlopen(base + path, timeout=5) as r:
        return json.loads(r.read().decode('utf-8'))

    def post_json(path: str, body: dict) -> dict:
      req = urllib.request.Request(
          base + path,
          data=json.dumps(body).encode('utf-8'),
          headers={'Content-Type': 'application/json'},
          method='POST',
      )
      with urllib.request.urlopen(req, timeout=5) as r:
        return json.loads(r.read().decode('utf-8'))

    with urllib.request.urlopen(base + '/', timeout=5) as r:
      html = r.read().decode('utf-8')
      assert 'SIMULATED LOCAL DEVELOPER PREVIEW' in html
      assert '<meta name="viewport"' in html
      assert 'aspect-ratio: 4 / 3' in html
      assert 'max-width: 100%' in html
      assert 'min-width: 0' in html
      assert '1/2/3=A/B/X Shape' in html
      assert 'Arrows=Draw Stick' in html
      assert 'WASD=Erase Stick' in html
      assert 'Space=Bold Click' in html
      assert 'padStickPad' in html
      assert '0.1.2' in html
      assert 'A/B/X=Shape' not in html
      assert 'pointercancel' in html
      assert "'blur'" in html

    # Fast virtual tap (<25ms debounce) must register via bridge virtual pulse without sticking held.
    post_json('/api/reset', {})
    post_json('/api/timing', {'baseMs': 0, 'stallMs': 0, 'stallEveryN': 0})
    post_json('/api/input', {'rawX': 512, 'rawY': 512, 'clickDown': False, 'padDownMask': 1 << 16})
    post_json('/api/input', {'rawX': 512, 'rawY': 512, 'clickDown': False, 'padDownMask': 0})
    st_tap = get_json('/api/state?dt=40')
    assert st_tap['stats']['brushSize'] == 4
    st_after = get_json('/api/state?dt=40')
    assert st_after['stats']['padDownMask'] == 0

    # Idle/skipped frames (after recent pulse & initial FPS settle) must not overwrite
    # transferMaxGapMs; next transfer reflects true inter-transfer gap.
    for _ in range(13):
      st_idle = get_json('/api/state?dt=40')
    assert st_idle['stats']['skipped'] >= 5
    post_json('/api/input', {'rawX': 960, 'rawY': 512, 'clickDown': False, 'padDownMask': 0})
    st_wake = get_json('/api/state?dt=40')
    assert st_wake['stats']['transferMaxGapMs'] >= 200
    assert st_wake['stats']['displayLastGapMs'] == 40

    # Exercise live API: right stick draw, right click BOLD (2x, base preserved),
    # left pad stick ERASE priority, and 27ms/100ms stalls.
    post_json('/api/reset', {})
    post_json('/api/timing', {'baseMs': 27, 'stallMs': 100, 'stallEveryN': 5})
    post_json('/api/input', {'rawX': 512, 'rawY': 60, 'clickDown': False, 'padDownMask': 0, 'padRawX': 512, 'padRawY': 512})
    for _ in range(10):
      st = get_json('/api/state?dt=40')
    assert st['stats']['markedPixels'] > 50
    assert st['stats']['mode'] == 'DRAW'
    assert st['stats']['effectiveBrushSize'] == 3
    assert st['stats']['displayMaxGapMs'] >= 100
    assert st['stats']['transferMaxGapMs'] >= 100
    assert st['stats']['inputMaxGapMs'] == 10
    assert st['stats']['maxInputLatencyMs'] >= 100

    post_json('/api/input', {'rawX': 512, 'rawY': 60, 'clickDown': True, 'padDownMask': 0, 'padRawX': 512, 'padRawY': 512})
    for _ in range(4):
      st_bold = get_json('/api/state?dt=40')
    assert st_bold['stats']['mode'] == 'BOLD'
    assert st_bold['stats']['brushSize'] == 3
    assert st_bold['stats']['effectiveBrushSize'] == 6

    post_json('/api/input', {'rawX': 512, 'rawY': 60, 'clickDown': True, 'padDownMask': 0, 'padRawX': 960, 'padRawY': 512})
    for _ in range(4):
      st_erase = get_json('/api/state?dt=40')
    assert st_erase['stats']['mode'] == 'ERASE'
    assert st_erase['stats']['effectiveBrushSize'] == 3

    # Exercise demo trace and capture PNG + animated GIF frames if requested.
    post_json('/api/demo', {})
    gif_frames = []
    hud_active_px = None
    hud_hidden_px = None
    hud_stall_px = None
    for step_idx in range(120):
      st = get_json('/api/state?dt=40')
      px = base64.b64decode(st['frame_b64'])
      assert len(px) == WIDTH * HEIGHT
      if step_idx % 2 == 0:
        gif_frames.append(px)
      if st['stats']['demoActive'] and not st['stats']['overlayVisible'] and hud_hidden_px is None:
        hud_hidden_px = px
      if st['stats']['mode'] == 'ERASE' and st['stats']['overlayVisible']:
        hud_stall_px = px
      if st['stats']['demoActive'] and st['stats']['overlayVisible'] and (st['stats']['padDownMask'] & 32):
        hud_active_px = px
    assert hud_hidden_px is not None
    assert hud_stall_px is not None
    assert hud_active_px is not None
    assert st['stats']['overlayVisible'] is True
    assert st['stats']['markedPixels'] > 200

    if capture_dir is not None:
      capture_dir.mkdir(parents=True, exist_ok=True)
      write_gray_png(capture_dir / 'sketchtoy_hud_active.png', WIDTH, HEIGHT, hud_active_px)
      write_gray_png(capture_dir / 'sketchtoy_hud_erase_stall.png', WIDTH, HEIGHT, hud_stall_px)
      write_gray_png(capture_dir / 'sketchtoy_hud_hidden.png', WIDTH, HEIGHT, hud_hidden_px)
      write_bw_gif(capture_dir / 'sketchtoy_demo.gif', WIDTH, HEIGHT, gif_frames, delay_cs=8)
      print(f'SELF-TEST PASS + MEDIA WRITTEN: {capture_dir}')
    else:
      print('SELF-TEST PASS')
  finally:
    server.shutdown()
    server.server_close()


def main() -> None:
  root = Path(__file__).resolve().parents[1]
  checkout = root.parents[1]
  p = argparse.ArgumentParser(description=__doc__)
  p.add_argument('--port', type=int, default=8765)
  p.add_argument('--build-dir', type=Path, default=checkout.parent / 'build/preview')
  p.add_argument('--self-test', action='store_true')
  p.add_argument('--capture-media', type=Path, default=None)
  args = p.parse_args()

  build_dir = args.build_dir.resolve()
  if build_dir.is_relative_to(checkout):
    p.error('Bridge build directory must be outside the Git checkout')
  if args.capture_media is not None:
    cap = args.capture_media.resolve()
    if cap.is_relative_to(checkout):
      p.error('Captured media directory must be outside the Git checkout')

  lib_path = compile_bridge(root, build_dir)
  bridge = SimBridge(lib_path)
  try:
    if args.self_test or args.capture_media is not None:
      run_self_test_and_capture(bridge, args.capture_media.resolve() if args.capture_media else None)
      return

    server = ThreadingHTTPServer(('127.0.0.1', args.port), make_handler(bridge))
    actual_port = server.server_address[1]
    print(f'READY http://127.0.0.1:{actual_port}/', flush=True)
    server.serve_forever()
  except KeyboardInterrupt:
    pass
  finally:
    bridge.close()


if __name__ == '__main__':
  main()
