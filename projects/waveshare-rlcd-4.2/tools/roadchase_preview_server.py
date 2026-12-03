#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Localhost developer preview server backed by compiled native RoadChase C++ core."""
import argparse
import base64
import ctypes
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import shlex
import socket
import struct
import subprocess
import sys
import tempfile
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
<title>RoadChase v0.2.1 — Local Developer Preview (HOST / SYNTHETIC)</title>
<style>
  *, *::before, *::after { box-sizing: border-box; }
  body { font-family: ui-monospace, Menlo, Consolas, monospace; background: #14171c; color: #e6ebf2; margin: 12px; }
  .banner { background: #2b2112; border: 1px solid #d4962a; color: #ffd480; padding: 8px 12px; margin-bottom: 12px; border-radius: 6px; font-size: 13px; max-width: 100%; overflow-wrap: anywhere; }
  .layout { display: flex; flex-wrap: wrap; gap: 16px; align-items: flex-start; min-width: 0; }
  .screen-wrap { flex: 0 1 auto; max-width: 100%; min-width: 0; background: #222730; padding: 12px; border-radius: 8px; border: 1px solid #394252; }
  canvas { display: block; width: 600px; max-width: 100%; height: auto; aspect-ratio: 4 / 3; image-rendering: pixelated; border: 2px solid #606c80; background: #f5f5f5; }
  .panel { width: 410px; max-width: 100%; min-width: 0; background: #1c2028; padding: 12px; border-radius: 8px; border: 1px solid #323946; font-size: 12px; }
  .row { display: flex; gap: 8px; align-items: center; margin-bottom: 8px; flex-wrap: wrap; min-width: 0; }
  .stick-controls { flex: 1 1 150px; min-width: 0; }
  .stick-pad { width: 116px; height: 116px; max-width: 100%; border: 2px solid #728199; background: #101318; position: relative; border-radius: 8px; touch-action: none; cursor: crosshair; }
  .stick-dot { width: 16px; height: 16px; border-radius: 50%; background: #52c4ff; position: absolute; left: 50px; top: 50px; pointer-events: none; }
  button { background: #2c3544; color: #eef3fa; border: 1px solid #526178; border-radius: 5px; padding: 6px 10px; cursor: pointer; font-family: inherit; font-size: 12px; max-width: 100%; }
  button.primary { background: #24573a; border-color: #4aa971; }
  button.active, button:active { background: #f2a93b; color: #14171c; font-weight: bold; }
  input { max-width: 100%; }
  .kbd-card { background: #12151a; padding: 8px 10px; border-radius: 6px; border: 1px solid #2c3340; margin-bottom: 8px; line-height: 1.45; }
  .metrics { display: grid; grid-template-columns: repeat(auto-fit, minmax(128px, 1fr)); gap: 6px; background: #12151a; padding: 8px; border-radius: 6px; border: 1px solid #2c3340; min-width: 0; }
  .metrics > div { min-width: 0; overflow-wrap: anywhere; }
  @media (max-width: 480px) {
    body { margin: 8px; }
    .screen-wrap, .panel { padding: 8px; }
  }
</style>
</head>
<body>
<div class="banner">
  <strong>HOST / SYNTHETIC LOCAL PREVIEW</strong> — Runs the compiled native C++ RoadChase core &amp; 1-bit renderer (adapted from MIT <code>AGENT RUN</code>) on virtual 10 ms / 40 ms timers. Timing shown is host/simulated, not physical RLCD USB/I2C/SPI or optical latency.
</div>
<div class="layout">
  <div class="screen-wrap">
    <canvas id="lcd" width="400" height="300"></canvas>
    <div class="row" style="margin-top:8px;">
      <button class="primary" id="startBtn">Start / Play (Enter)</button>
      <button id="pauseBtn">Pause (P)</button>
      <button id="restartBtn">Restart Creative (R)</button>
      <button id="helpBtn">Help (I)</button>
      <button id="autoBtn">Watch AUTO (G)</button>
      <button id="hudBtn">Toggle HUD (Y)</button>
      <button id="demoBtn">Run Demo Trace</button>
    </div>
  </div>
  <div class="panel">
    <div class="kbd-card">
      <strong>Immediate Keyboard Controls (Default: Invincible Creative)</strong><br>
      &bull; <strong>Arrows</strong> (Right Stick) or <strong>WASD</strong> (Left Stick): Steer + Throttle / Brake<br>
      &bull; <strong>Space / Z</strong>: Fire Twin Cannons &nbsp;|&nbsp; <strong>X</strong>: Deploy Selected Gadget (&infin;)<br>
      &bull; <strong>Tab</strong> (SELECT): Cycle Gadget (Smoke/Oil/Missile) in Play, or Help on Title<br>
      &bull; <strong>Shift / C</strong>: Brake (B) &nbsp;|&nbsp; <strong>Enter / P</strong>: Play / Pause &nbsp;|&nbsp; <strong>R</strong>: Restart &nbsp;|&nbsp; <strong>G</strong>: Watch AUTO &nbsp;|&nbsp; <strong>Y / H</strong>: HUD
    </div>
    <div class="row">
      <div>
        <div><strong>Left Gamepad Stick (0x50)</strong></div>
        <div class="stick-pad" id="padStickPad"><div class="stick-dot" id="padStickDot" style="background:#ff7a59;"></div></div>
      </div>
      <div>
        <div><strong>Right SparkFun Stick (0x20)</strong></div>
        <div class="stick-pad" id="stickPad"><div class="stick-dot" id="stickDot"></div></div>
      </div>
      <div class="stick-controls">
        <div class="row"><button id="clickBtn">Right Stick Click (Fire)</button></div>
        <div class="row"><label><input type="checkbox" id="stickOnline" checked> Right Stick Online</label></div>
        <div class="row"><label><input type="checkbox" id="padOnline" checked> Left Gamepad Online</label></div>
      </div>
    </div>
    <div class="row">
      <strong>Adafruit Seesaw Gamepad (0x50) Buttons</strong>
    </div>
    <div class="row">
      <button data-bit="0" id="btnSel">SELECT (Gadget/Help/Rst)</button>
      <button data-bit="16" id="btnStr">START (Play/Pause)</button>
      <button data-bit="5" id="btnA">A Fire</button>
      <button data-bit="1" id="btnB">B Brake</button>
      <button data-bit="6" id="btnX">X Gadget</button>
      <button data-bit="2" id="btnY">Y HUD</button>
    </div>
    <div style="margin:8px 0;">
      <strong>Session Audio Controls (Host Synth Preview Only — Not Physical DAC)</strong>
      <div class="row">
        <label>Vol: <input type="range" id="volRange" min="0" max="10" value="2" style="width:90px;"> <span id="volVal">2/10</span></label>
        <button id="muteBtn">Mute</button>
        <button id="musicBtn">Music: ON</button>
        <button id="playWavBtn">Play Host Sample</button>
      </div>
    </div>
    <div style="margin:8px 0;">
      <strong>Simulated Transfer Timing (Synthetic)</strong>
      <div class="row">
        <label>Base ms: <input type="number" id="baseMs" value="16" min="0" max="250" style="width:50px;"></label>
        <label>Stall ms: <input type="number" id="stallMs" value="0" min="0" max="500" style="width:50px;"></label>
        <label>Every N: <input type="number" id="stallN" value="0" min="0" max="50" style="width:45px;"></label>
        <button id="applyTiming">Apply</button>
        <button id="stallPresetBtn">100ms Stall Stress</button>
      </div>
    </div>
    <div class="metrics" id="metrics">Loading...</div>
  </div>
</div>
<script>
const canvas = document.getElementById('lcd');
const ctx = canvas.getContext('2d');
const img = ctx.createImageData(400, 300);
const clientId = (window.crypto && crypto.randomUUID)
  ? crypto.randomUUID()
  : ('rc-' + Date.now() + '-' + Math.random().toString(16).slice(2));
let inputSeq = 0;
let inputInFlight = false;
let pendingInputBodies = [];
let rawX = 512, rawY = 512, clickDown = false, padMask = 0, padRawX = 512, padRawY = 512;
const keyRightStick = new Set();
const keyLeftStick = new Set();

function recomputeRightStickFromKeys() {
  let sx = 0, sy = 0;
  if (keyRightStick.has('ArrowLeft')) sx -= 1;
  if (keyRightStick.has('ArrowRight')) sx += 1;
  if (keyRightStick.has('ArrowUp')) sy -= 1;
  if (keyRightStick.has('ArrowDown')) sy += 1;
  rawX = Math.max(0, Math.min(1023, 512 + sy * 460));
  rawY = Math.max(0, Math.min(1023, 512 - sx * 460));
  updateStickDot();
}

function recomputeLeftStickFromKeys() {
  let sx = 0, sy = 0;
  if (keyLeftStick.has('KeyA')) sx -= 1;
  if (keyLeftStick.has('KeyD')) sx += 1;
  if (keyLeftStick.has('KeyW')) sy -= 1;
  if (keyLeftStick.has('KeyS')) sy += 1;
  padRawX = Math.max(0, Math.min(1023, 512 - sx * 460));
  padRawY = Math.max(0, Math.min(1023, 512 + sy * 460));
  updatePadStickDot();
}

function updateStickDot() {
  const dot = document.getElementById('stickDot');
  dot.style.left = Math.round(((1023 - rawY) / 1023) * 100) + 'px';
  dot.style.top = Math.round((rawX / 1023) * 100) + 'px';
}

function updatePadStickDot() {
  const dot = document.getElementById('padStickDot');
  dot.style.left = Math.round(((1023 - padRawX) / 1023) * 100) + 'px';
  dot.style.top = Math.round((padRawY / 1023) * 100) + 'px';
}

function postJson(url, body, keepalive = false) {
  return fetch(url, {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify(body),
    keepalive: Boolean(keepalive)
  }).catch(() => {});
}

function buildInputPayload() {
  inputSeq += 1;
  return {
    clientId,
    seq: inputSeq,
    rawX, rawY, clickDown,
    stickOnline: document.getElementById('stickOnline').checked,
    padRawX, padRawY,
    padDownMask: padMask,
    padOnline: document.getElementById('padOnline').checked
  };
}

async function flushInputQueue() {
  if (inputInFlight) return;
  inputInFlight = true;
  try {
    while (pendingInputBodies.length) {
      const nextBody = pendingInputBodies.shift();
      await postJson('/api/input', nextBody, false);
    }
  } finally {
    inputInFlight = false;
    if (pendingInputBodies.length) {
      flushInputQueue();
    }
  }
}

function sendInput(urgentKeepalive = false) {
  const payload = buildInputPayload();
  if (urgentKeepalive) {
    pendingInputBodies = [];
    return postJson('/api/input', payload, true);
  }
  // Coalesce motion only; retain every button/connection transition so a
  // press and release during a delayed response still reach the native core.
  const last = pendingInputBodies[pendingInputBodies.length - 1];
  if (last && last.padDownMask === payload.padDownMask &&
      last.clickDown === payload.clickDown && last.padOnline === payload.padOnline &&
      last.stickOnline === payload.stickOnline) {
    pendingInputBodies[pendingInputBodies.length - 1] = payload;
  } else {
    pendingInputBodies.push(payload);
  }
  return flushInputQueue();
}

document.getElementById('stickOnline').onchange = sendInput;
document.getElementById('padOnline').onchange = sendInput;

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
  recomputeRightStickFromKeys();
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
  recomputeLeftStickFromKeys();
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

const keyBitMap = {
  KeyZ: 5, KeyJ: 5,
  ShiftLeft: 1, ShiftRight: 1, KeyC: 1, KeyL: 1,
  KeyX: 6, KeyK: 6,
  KeyY: 2, KeyH: 2,
  Tab: 0, KeyI: 0,
  Enter: 16, KeyP: 16
};

function releaseAllVirtualInputs(urgentKeepalive = false) {
  const hadAny = keyRightStick.size > 0 || keyLeftStick.size > 0 || draggingRight || draggingLeft ||
                 clickDown || padMask !== 0 || rawX !== 512 || rawY !== 512 || padRawX !== 512 || padRawY !== 512 ||
                 pendingInputBodies.length > 0 || inputInFlight;
  keyRightStick.clear();
  keyLeftStick.clear();
  draggingRight = false;
  draggingLeft = false;
  rawX = 512; rawY = 512;
  padRawX = 512; padRawY = 512;
  updateStickDot();
  updatePadStickDot();
  clickDown = false;
  clickBtn.classList.remove('active');
  padMask = 0;
  document.querySelectorAll('button[data-bit]').forEach(btn => btn.classList.remove('active'));
  if (hadAny) sendInput(urgentKeepalive === true);
}

window.addEventListener('blur', () => releaseAllVirtualInputs(true));
window.addEventListener('pagehide', () => releaseAllVirtualInputs(true));
document.addEventListener('visibilitychange', () => {
  if (document.hidden) releaseAllVirtualInputs(true);
});

window.addEventListener('keydown', e => {
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  if (e.target && e.target.tagName === 'INPUT') return;
  if (['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.code)) {
    e.preventDefault();
    if (!e.repeat) { keyRightStick.add(e.code); recomputeRightStickFromKeys(); sendInput(); }
  } else if (['KeyW','KeyA','KeyS','KeyD'].includes(e.code)) {
    e.preventDefault();
    if (!e.repeat) { keyLeftStick.add(e.code); recomputeLeftStickFromKeys(); sendInput(); }
  } else if (e.code === 'Space') {
    e.preventDefault();
    if (!e.repeat) { clickDown = true; clickBtn.classList.add('active'); sendInput(); }
  } else if (e.code === 'KeyR') {
    e.preventDefault();
    if (!e.repeat) postJson('/api/action', { action: 3 });
  } else if (e.code === 'KeyG') {
    e.preventDefault();
    if (!e.repeat) postJson('/api/action', { action: 6 });
  } else if (e.code in keyBitMap) {
    e.preventDefault();
    if (!e.repeat) { padMask |= (1 << keyBitMap[e.code]); sendInput(); }
  }
});

window.addEventListener('keyup', e => {
  if (['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.code)) {
    keyRightStick.delete(e.code); recomputeRightStickFromKeys(); sendInput();
  } else if (['KeyW','KeyA','KeyS','KeyD'].includes(e.code)) {
    keyLeftStick.delete(e.code); recomputeLeftStickFromKeys(); sendInput();
  } else if (e.code === 'Space') {
    clickDown = false; clickBtn.classList.remove('active'); sendInput();
  } else if (e.code in keyBitMap) {
    padMask &= ~(1 << keyBitMap[e.code]); sendInput();
  }
});

document.getElementById('startBtn').onclick = () => postJson('/api/action', { action: 1 });
document.getElementById('pauseBtn').onclick = () => postJson('/api/action', { action: 2 });
document.getElementById('restartBtn').onclick = () => postJson('/api/action', { action: 3 });
document.getElementById('helpBtn').onclick = () => postJson('/api/action', { action: 4 });
document.getElementById('autoBtn').onclick = () => postJson('/api/action', { action: 6 });
document.getElementById('hudBtn').onclick = () => postJson('/api/action', { action: 5 });
document.getElementById('demoBtn').onclick = () => postJson('/api/demo', {});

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

const volRange = document.getElementById('volRange');
const volVal = document.getElementById('volVal');
const muteBtn = document.getElementById('muteBtn');
const musicBtn = document.getElementById('musicBtn');
const playWavBtn = document.getElementById('playWavBtn');
let uiMuted = false;
let uiMusic = true;
function syncAudioUi() {
  volVal.textContent = uiMuted ? 'MUTE' : (volRange.value + '/10');
  muteBtn.classList.toggle('active', uiMuted);
  musicBtn.textContent = uiMusic ? 'Music: ON' : 'Music: OFF';
  postJson('/api/audio', { volume: Number(volRange.value), muted: uiMuted, musicEnabled: uiMusic });
}
volRange.onchange = syncAudioUi;
muteBtn.onclick = () => {
  uiMuted = !uiMuted;
  if (!uiMuted && Number(volRange.value) === 0) volRange.value = 2;
  syncAudioUi();
};
musicBtn.onclick = () => {
  uiMusic = !uiMusic;
  syncAudioUi();
};
playWavBtn.onclick = () => {
  // User-gesture-only host WAV playback (16 kHz stereo C++ synth; does not test ESP32-S3 hardware DAC).
  const a = new Audio('/api/audio.wav?t=' + Date.now() + '&vol=' + Number(volRange.value));
  a.play().catch(() => {});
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
    const fuelText = s.unlimited ? 'INF' : (s.fuel + '%');
    const ammoText = s.unlimited ? 'INF' : s.ammo;
    const armorText = s.unlimited ? 'INVINCIBLE' : `${s.lives} / ${s.hull}`;
    const idleLeft = s.mode === 'AUTO' ? 'AUTO ACTIVE' : `${Math.max(0, 30 - s.idleSec).toFixed(0)}s`;
    const audText = s.muted ? 'MUTE' : `${s.volume}/10`;
    document.getElementById('metrics').innerHTML = `
      <div><strong>State / Mode:</strong> ${s.state} / ${s.mode}</div>
      <div><strong>Area / Route:</strong> ${s.scene} (${s.area}/6 L${s.routeLaps} T${s.tier})</div>
      <div><strong>Score / Idle&rarr;AUTO:</strong> ${s.score} / ${idleLeft}</div>
      <div><strong>Creative Best:</strong> ${s.creativeBestScore} (${s.creativeBestDistM}m)</div>
      <div><strong>Auto Best:</strong> ${s.autoBestScore} (${s.autoBestDistM}m)</div>
      <div><strong>Distance:</strong> ${s.distanceMeters} m</div>
      <div><strong>Lives / Armor:</strong> ${armorText}</div>
      <div><strong>Fuel / Gadget:</strong> ${fuelText} / ${s.special}:${ammoText}</div>
      <div><strong>Audio / Music:</strong> ${audText} / ${s.musicEnabled ? (s.musicPlaying ? 'PLAY' : 'PAUSE') : 'OFF'} (pk ${s.audioPeak})</div>
      <div><strong>FPS (sim):</strong> ${s.fps}</div>
      <div><strong>Xfer Gap:</strong> ${s.hasTransferGap ? s.transferLastGapMs + ' (max ' + s.transferMaxGapMs + ') ms' : '--'}</div>
      <div><strong>Lat O/N/Max:</strong> ${s.hasLatency ? s.lastOldestLatencyMs + '/' + s.lastLatestLatencyMs + '/' + s.maxInputLatencyMs + ' ms' : '--'}</div>
      <div><strong>Input Gap max:</strong> ${s.inputMaxGapMs} ms</div>`;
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


def write_bw_gif(path: Path, width: int, height: int, frames: list, delay_cs: int = 8) -> None:
  header = b'GIF89a' + struct.pack('<HHBBB', width, height, 0x91, 0, 0)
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
  lib_path = build_dir / f'libroadchase_bridge{ext}'
  cxx = shlex.split(os.environ.get('CXX', 'c++'))
  sdk_flags = []
  if sys.platform == 'darwin' and '-isysroot' not in cxx:
    sdk = subprocess.check_output(['xcrun', '--show-sdk-path'], text=True).strip()
    if sdk:
      sdk_flags = ['-isysroot', sdk]
  subprocess.run(
      cxx + sdk_flags + [
          '-std=c++14', '-Wall', '-Wextra', '-Werror', '-O2', '-shared', '-fPIC',
          str(root / 'tools/roadchase_bridge.cpp'), '-o', str(lib_path),
      ],
      check=True,
  )
  return lib_path


class SimBridge:
  def __init__(self, lib_path: Path):
    self.lib = ctypes.CDLL(str(lib_path))
    self.lib.roadchase_sim_create.restype = ctypes.c_void_p
    self.lib.roadchase_sim_destroy.argtypes = [ctypes.c_void_p]
    self.lib.roadchase_sim_reset.argtypes = [ctypes.c_void_p]
    self.lib.roadchase_sim_action.argtypes = [ctypes.c_void_p, ctypes.c_int]
    self.lib.roadchase_sim_set_audio.argtypes = [
        ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int]
    self.lib.roadchase_sim_render_wav.argtypes = [
        ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
    self.lib.roadchase_sim_render_wav.restype = ctypes.c_int
    self.lib.roadchase_sim_set_stick.argtypes = [
        ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int]
    self.lib.roadchase_sim_set_pad.argtypes = [
        ctypes.c_void_p, ctypes.c_uint32, ctypes.c_int]
    self.lib.roadchase_sim_set_pad_stick.argtypes = [
        ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
    self.lib.roadchase_sim_set_timing.argtypes = [
        ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int]
    self.lib.roadchase_sim_start_demo.argtypes = [ctypes.c_void_p]
    self.lib.roadchase_sim_tick.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    self.lib.roadchase_sim_copy_pixels.argtypes = [
        ctypes.c_void_p, ctypes.POINTER(ctypes.c_uint8), ctypes.c_int]
    self.lib.roadchase_sim_get_stats.argtypes = [
        ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
    self.lib.roadchase_host_benchmark.argtypes = [
        ctypes.c_int, ctypes.c_char_p, ctypes.c_int]

    self.handle = self.lib.roadchase_sim_create()
    self.lock = threading.Lock()
    self._ticket_lock = threading.Lock()
    self._next_ticket = 0
    self._max_committed_ticket = 0
    self._client_max_seq: dict[str, int] = {}
    self.pix_buf = (ctypes.c_uint8 * (WIDTH * HEIGHT))()
    self.stat_buf = ctypes.create_string_buffer(4096)

  def next_arrival_ticket(self) -> int:
    with self._ticket_lock:
      self._next_ticket += 1
      return self._next_ticket

  def close(self) -> None:
    with self.lock:
      if self.handle:
        self.lib.roadchase_sim_destroy(self.handle)
        self.handle = None

  def state(self, dt_ms: int = 0) -> dict:
    with self.lock:
      if dt_ms > 0:
        self.lib.roadchase_sim_tick(self.handle, int(dt_ms))
      self.lib.roadchase_sim_copy_pixels(self.handle, self.pix_buf, WIDTH * HEIGHT)
      self.lib.roadchase_sim_get_stats(self.handle, self.stat_buf, len(self.stat_buf))
      return {
          'stats': json.loads(self.stat_buf.value.decode('utf-8')),
          'frame_bytes': bytes(self.pix_buf),
      }

  def reset(self, arrival_ticket: int | None = None) -> None:
    with self.lock:
      if arrival_ticket is not None and arrival_ticket > self._max_committed_ticket:
        self._max_committed_ticket = arrival_ticket
      self.lib.roadchase_sim_reset(self.handle)

  def action(self, action_id: int) -> None:
    with self.lock:
      self.lib.roadchase_sim_action(self.handle, int(action_id))

  def set_audio(self, data: dict) -> None:
    with self.lock:
      self.lib.roadchase_sim_set_audio(
          self.handle,
          int(data.get('volume', 2)),
          1 if data.get('muted', False) else 0,
          1 if data.get('musicEnabled', True) else 0,
      )

  def render_wav_bytes(self, volume: int = -1) -> bytes:
    with tempfile.NamedTemporaryFile(suffix='.wav', delete=False) as tf:
      tmp_path = Path(tf.name)
    try:
      with self.lock:
        ok = self.lib.roadchase_sim_render_wav(
            self.handle, str(tmp_path).encode('utf-8'), int(volume)
        )
      if ok != 1:
        raise RuntimeError('roadchase_sim_render_wav failed')
      return tmp_path.read_bytes()
    finally:
      tmp_path.unlink(missing_ok=True)

  def start_demo(self, arrival_ticket: int | None = None) -> None:
    with self.lock:
      if arrival_ticket is not None and arrival_ticket > self._max_committed_ticket:
        self._max_committed_ticket = arrival_ticket
      self.lib.roadchase_sim_start_demo(self.handle)

  def set_input(self, data: dict, arrival_ticket: int | None = None) -> bool:
    with self.lock:
      if arrival_ticket is not None and arrival_ticket <= self._max_committed_ticket:
        return False
      if 'clientId' in data and 'seq' in data:
        cid = str(data['clientId'])[:64]
        seq = int(data['seq'])
        if seq <= self._client_max_seq.get(cid, 0):
          return False
        if cid not in self._client_max_seq and len(self._client_max_seq) >= 32:
          oldest_cid = next(iter(self._client_max_seq))
          del self._client_max_seq[oldest_cid]
        self._client_max_seq[cid] = seq
      if arrival_ticket is not None:
        self._max_committed_ticket = arrival_ticket
      self.lib.roadchase_sim_set_stick(
          self.handle,
          int(data.get('rawX', 512)),
          int(data.get('rawY', 512)),
          1 if data.get('clickDown', False) else 0,
          1 if data.get('stickOnline', True) else 0,
      )
      self.lib.roadchase_sim_set_pad(
          self.handle,
          int(data.get('padDownMask', 0)),
          1 if data.get('padOnline', True) else 0,
      )
      if 'padRawX' in data or 'padRawY' in data:
        self.lib.roadchase_sim_set_pad_stick(
            self.handle,
            int(data.get('padRawX', 512)),
            int(data.get('padRawY', 512)),
        )
      return True

  def set_timing(self, data: dict) -> None:
    with self.lock:
      self.lib.roadchase_sim_set_timing(
          self.handle,
          int(data.get('baseMs', 16)),
          int(data.get('stallMs', 0)),
          int(data.get('stallEveryN', 0)),
      )

  def benchmark(self, frames: int = 500) -> dict:
    buf = ctypes.create_string_buffer(2048)
    self.lib.roadchase_host_benchmark(int(frames), buf, len(buf))
    return json.loads(buf.value.decode('utf-8'))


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
      elif self.path.startswith('/api/audio.wav'):
        vol = -1
        if 'vol=' in self.path:
          try:
            vol = int(self.path.split('vol=')[1].split('&')[0])
          except ValueError:
            vol = -1
        wav = bridge.render_wav_bytes(vol)
        self.send_response(HTTPStatus.OK)
        self.send_header('Content-Type', 'audio/wav')
        self.send_header('Content-Length', str(len(wav)))
        self.end_headers()
        self.wfile.write(wav)
      elif self.path.startswith('/api/benchmark'):
        self._send_json(bridge.benchmark(400))
      else:
        self.send_error(HTTPStatus.NOT_FOUND)

    def do_POST(self) -> None:
      arrival_ticket = bridge.next_arrival_ticket()
      length = int(self.headers.get('Content-Length', '0'))
      raw = self.rfile.read(length) if length > 0 else b'{}'
      data = json.loads(raw.decode('utf-8')) if raw else {}
      if self.path == '/api/input':
        applied = bridge.set_input(data, arrival_ticket)
        self._send_json({'ok': True, 'stale': not applied})
      elif self.path == '/api/action':
        bridge.action(int(data.get('action', 0)))
        self._send_json({'ok': True})
      elif self.path == '/api/timing':
        bridge.set_timing(data)
        self._send_json({'ok': True})
      elif self.path == '/api/audio':
        bridge.set_audio(data)
        self._send_json({'ok': True})
      elif self.path == '/api/demo':
        bridge.start_demo(arrival_ticket)
        self._send_json({'ok': True})
      elif self.path == '/api/reset':
        bridge.reset(arrival_ticket)
        self._send_json({'ok': True})
      else:
        self.send_error(HTTPStatus.NOT_FOUND)

  return Handler


def run_self_test_and_capture(bridge: SimBridge, capture_dir: Path | None) -> dict:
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
      assert 'HOST / SYNTHETIC LOCAL PREVIEW' in html
      assert '<meta name="viewport"' in html
      assert 'aspect-ratio: 4 / 3' in html
      assert 'Immediate Keyboard Controls' in html
      assert "'blur'" in html
      assert 'visibilitychange' in html
      assert 'pointercancel' in html

    # Verify Title -> Start -> Pause -> Resume -> Restart & sub-25ms tap pulse!
    post_json('/api/reset', {})
    post_json('/api/timing', {'baseMs': 0, 'stallMs': 0, 'stallEveryN': 0})
    st0 = get_json('/api/state?dt=40')
    assert st0['stats']['state'] == 'TITLE'

    # Sub-25ms START tap starts PLAY cleanly via 40ms virtual pulse!
    post_json('/api/input', {'rawX': 512, 'rawY': 512, 'clickDown': False, 'padDownMask': 1 << 16})
    post_json('/api/input', {'rawX': 512, 'rawY': 512, 'clickDown': False, 'padDownMask': 0})
    st_play = get_json('/api/state?dt=40')
    assert st_play['stats']['state'] == 'PLAY'

    for _ in range(8):
      st_play = get_json('/api/state?dt=40')
    assert st_play['stats']['distanceMeters'] > 5

    # Pause freezes distance/score; Restart resets cleanly!
    post_json('/api/action', {'action': 2})
    st_pause = get_json('/api/state?dt=40')
    assert st_pause['stats']['state'] == 'PAUSE'
    dist_paused = st_pause['stats']['distanceMeters']
    st_pause2 = get_json('/api/state?dt=80')
    assert st_pause2['stats']['distanceMeters'] == dist_paused

    post_json('/api/action', {'action': 3})
    st_rst = get_json('/api/state?dt=40')
    assert st_rst['stats']['state'] == 'PLAY'
    assert st_rst['stats']['score'] <= 10

    # Verify 27ms + 100ms stall tolerance keeps inputMaxGapMs == 10ms!
    post_json('/api/timing', {'baseMs': 27, 'stallMs': 100, 'stallEveryN': 5})
    post_json('/api/input', {'rawX': 220, 'rawY': 300, 'clickDown': True, 'padDownMask': 0})
    for _ in range(12):
      st_stall = get_json('/api/state?dt=40')
    assert st_stall['stats']['inputMaxGapMs'] == 10
    assert st_stall['stats']['displayMaxGapMs'] >= 100

    # Defect 3 regression against actual ThreadingHTTPServer + SimBridge:
    # 1) Open raw TCP socket for older held-right/fire POST, send headers + first body byte.
    # 2) Deliver complete neutral focus-loss (blur) POST on a second connection (accepted).
    # 3) Complete the remaining bytes of the older held-right/fire POST.
    # Final state MUST remain neutral (rawY == 512, clickDown == False), and a subsequent
    # simulated page reload (GET / + fresh clientId seq=1) must immediately regain control!
    post_json('/api/reset', {})
    post_json('/api/timing', {'baseMs': 0, 'stallMs': 0, 'stallEveryN': 0})
    post_json('/api/action', {'action': 1})  # Enter PLAY
    get_json('/api/state?dt=40')

    stale_body = json.dumps({
        'clientId': 'tab-1',
        'seq': 1,
        'rawX': 512,
        'rawY': 0,
        'clickDown': True,
        'stickOnline': True,
        'padRawX': 512,
        'padRawY': 512,
        'padDownMask': 1 << 5,
        'padOnline': True,
    }).encode('utf-8')
    stale_headers = (
        f'POST /api/input HTTP/1.1\r\n'
        f'Host: 127.0.0.1:{port}\r\n'
        f'Content-Type: application/json\r\n'
        f'Content-Length: {len(stale_body)}\r\n'
        f'Connection: close\r\n\r\n'
    ).encode('ascii')

    with socket.create_connection(('127.0.0.1', port), timeout=5) as slow_sock:
      slow_sock.sendall(stale_headers + stale_body[:1])
      # Give ThreadingHTTPServer handler thread a moment to enter do_POST and block on rfile.read
      time.sleep(0.03)

      # Deliver neutral focus-loss (blur) release completely while older body is still in flight
      blur_resp = post_json('/api/input', {
          'clientId': 'tab-1',
          'seq': 2,
          'rawX': 512,
          'rawY': 512,
          'clickDown': False,
          'stickOnline': True,
          'padRawX': 512,
          'padRawY': 512,
          'padDownMask': 0,
          'padOnline': True,
      })
      assert blur_resp.get('ok') is True

      # Now finish delivering the older held-right/fire POST body!
      slow_sock.sendall(stale_body[1:])
      raw_reply = b''
      while True:
        chunk = slow_sock.recv(1024)
        if not chunk:
          break
        raw_reply += chunk
      assert b'200' in raw_reply.splitlines()[0]

    st_after_race = get_json('/api/state?dt=40')
    assert st_after_race['stats']['rawY'] == 512, f"Stale body overwrote rawY: {st_after_race['stats']}"
    assert st_after_race['stats']['clickDown'] is False, f"Stale body overwrote clickDown: {st_after_race['stats']}"
    assert st_after_race['stats']['padDownMask'] == 0, f"Stale body overwrote padDownMask: {st_after_race['stats']}"

    # Also test network-reordered full POSTs from same tab (seq=3 arrives after seq=4):
    post_json('/api/input', {
        'clientId': 'tab-1', 'seq': 4,
        'rawX': 512, 'rawY': 512, 'clickDown': False, 'padDownMask': 0,
    })
    stale_reordered = post_json('/api/input', {
        'clientId': 'tab-1', 'seq': 3,
        'rawX': 512, 'rawY': 0, 'clickDown': True, 'padDownMask': 1 << 5,
    })
    assert stale_reordered.get('stale') is True
    st_after_reorder = get_json('/api/state?dt=40')
    assert st_after_reorder['stats']['rawY'] == 512
    assert st_after_reorder['stats']['clickDown'] is False

    # Simulate subsequent browser page reload (GET / + fresh clientId starting at seq=1):
    # New page reload must NOT be locked out by prior tab's higher seq!
    with urllib.request.urlopen(base + '/', timeout=5) as r_reload:
      assert r_reload.status == 200
    reload_resp = post_json('/api/input', {
        'clientId': 'tab-reloaded',
        'seq': 1,
        'rawX': 260,
        'rawY': 120,
        'clickDown': True,
        'stickOnline': True,
        'padRawX': 512,
        'padRawY': 512,
        'padDownMask': 0,
        'padOnline': True,
    })
    assert reload_resp.get('ok') is True and not reload_resp.get('stale', False)
    st_after_reload = get_json('/api/state?dt=40')
    assert st_after_reload['stats']['rawY'] == 120
    assert st_after_reload['stats']['clickDown'] is True

    # Run deterministic demo trace (0ms transfer so every 40ms frame is crisp for media capture)
    post_json('/api/timing', {'baseMs': 0, 'stallMs': 0, 'stallEveryN': 0})
    post_json('/api/demo', {})
    gif_frames = []
    title_px = None
    help_px = None
    action_px = None
    smoke_px = None
    low_fuel_px = None
    hud_hidden_px = None

    st_init = get_json('/api/state?dt=0')
    title_px = base64.b64decode(st_init['frame_b64'])

    for step_idx in range(175):
      st = get_json('/api/state?dt=40')
      px = base64.b64decode(st['frame_b64'])
      assert len(px) == WIDTH * HEIGHT
      if step_idx % 3 == 0 and len(gif_frames) < 42:
        gif_frames.append(px)
      if st['stats']['state'] == 'HELP' and help_px is None:
        help_px = px
      if st['stats']['state'] == 'PLAY' and st['stats']['score'] >= 1000 and action_px is None:
        action_px = px
      if (
          st['stats']['state'] == 'PLAY'
          and st['stats']['mode'] == 'CREATIVE'
          and st['stats']['unlimited'] is True
          and step_idx >= 84
          and smoke_px is None
      ):
        smoke_px = px
      if st['stats']['state'] == 'PLAY' and not st['stats']['overlayVisible'] and hud_hidden_px is None:
        hud_hidden_px = px

    assert title_px is not None
    assert help_px is not None
    assert action_px is not None
    assert smoke_px is not None
    assert hud_hidden_px is not None
    assert st['stats']['overlayVisible'] is True
    assert st['stats']['mode'] == 'CREATIVE'
    assert st['stats']['unlimited'] is True
    assert st['stats']['creativeBestScore'] > 1200
    assert st['stats']['autoBestScore'] == 0
    saved_creative_best = st['stats']['creativeBestScore']

    # Watch AUTO tour: fast-forward real autonomous driving across ALL 6 terrains + ROUTE COMPLETE!
    post_json('/api/action', {'action': 6})
    auto_px = None
    terrain_frames = {}
    route_complete_px = None
    for a_idx in range(360):
      st_a = get_json('/api/state?dt=500')
      px_a = base64.b64decode(st_a['frame_b64'])
      assert st_a['stats']['state'] == 'PLAY'
      assert st_a['stats']['mode'] == 'AUTO'
      assert st_a['stats']['protectedPlay'] is True and st_a['stats']['unlimited'] is True
      area_num = st_a['stats']['area']
      if a_idx >= 3 and area_num not in terrain_frames:
        terrain_frames[area_num] = px_a
        if len(gif_frames) < 62:
          gif_frames.append(px_a)
      elif a_idx % 8 == 0 and len(gif_frames) < 62:
        gif_frames.append(px_a)
      if area_num == 2 and auto_px is None:
        auto_px = px_a
      if st_a['stats']['routeLaps'] >= 1 and route_complete_px is None:
        route_complete_px = px_a
        gif_frames.append(px_a)
        break
    assert len(terrain_frames) == 6
    assert route_complete_px is not None
    assert auto_px is not None
    assert st_a['stats']['autoBestScore'] > 0
    assert st_a['stats']['creativeBestScore'] == saved_creative_best
    saved_auto_best = st_a['stats']['autoBestScore']

    # Human takeover from AUTO via deliberate stick deflection must start fresh CREATIVE run and keep autoBestScore.
    post_json('/api/input', {
        'seq': 10,
        'clientSession': 999,
        'rawX': 880,
        'rawY': 512,
        'clickDown': False,
        'stickOnline': True,
        'padRawX': 512,
        'padRawY': 512,
        'padDownMask': 0,
        'padOnline': True,
    })
    st_take = get_json('/api/state?dt=40')
    assert st_take['stats']['mode'] == 'CREATIVE'
    assert st_take['stats']['state'] == 'PLAY'
    assert st_take['stats']['score'] < 50
    assert st_take['stats']['autoBestScore'] >= saved_auto_best

    # Return stick to center & verify 30s idle from ST_TITLE enters MODE_AUTO automatically.
    post_json('/api/input', {
        'seq': 11,
        'clientSession': 999,
        'rawX': 512,
        'rawY': 512,
        'clickDown': False,
        'stickOnline': True,
        'padRawX': 512,
        'padRawY': 512,
        'padDownMask': 0,
        'padOnline': True,
    })
    post_json('/api/action', {'action': 3})  # Fresh CREATIVE play; test idle -> AUTO after 30 s
    for _ in range(760):
      st_idle = get_json('/api/state?dt=40')
    assert st_idle['stats']['mode'] == 'AUTO'
    assert st_idle['stats']['state'] == 'PLAY'

    # Verify MODE_NORMAL legacy low-fuel HUD badge regression via action=9.
    post_json('/api/action', {'action': 9})
    st_nf = get_json('/api/state?dt=40')
    assert st_nf['stats']['mode'] == 'NORMAL' and st_nf['stats']['fuel'] <= 25
    low_fuel_px = base64.b64decode(st_nf['frame_b64'])

    # Verify Pause audio card & session audio mute/volume/music controls.
    post_json('/api/action', {'action': 3})  # Enter Creative PLAY
    post_json('/api/action', {'action': 2})  # Enter PAUSE
    st_pause = get_json('/api/state?dt=40')
    assert st_pause['stats']['state'] == 'PAUSE'
    assert st_pause['stats']['volume'] == 2
    assert st_pause['stats']['musicEnabled'] is True
    assert st_pause['stats']['musicPlaying'] is False  # Music pauses cleanly in PAUSE
    pause_px = base64.b64decode(st_pause['frame_b64'])

    post_json('/api/audio', {'volume': 0, 'muted': True, 'musicEnabled': False})
    st_muted = get_json('/api/state?dt=80')
    assert st_muted['stats']['muted'] is True and st_muted['stats']['audioPeak'] == 0
    post_json('/api/audio', {'volume': 2, 'muted': False, 'musicEnabled': True})

    # Fetch and validate real host-synthesized WAV fixture (active section nonzero + mute tail zeros).
    with urllib.request.urlopen(base + '/api/audio.wav?vol=4', timeout=5) as wr:
      wav_bytes = wr.read()
    assert wav_bytes[:4] == b'RIFF' and wav_bytes[8:12] == b'WAVE'
    assert len(wav_bytes) > 44 + 40000 * 4
    pcm_samples = struct.unpack('<' + 'h' * ((len(wav_bytes) - 44) // 2), wav_bytes[44:])
    head_max = max(abs(x) for x in pcm_samples[:48000])
    tail_max = max(abs(x) for x in pcm_samples[-12000:])
    assert head_max > 200 and tail_max == 0

    bench = get_json('/api/benchmark')
    assert bench['kind'] == 'host_synthetic_benchmark'

    if capture_dir is not None:
      capture_dir.mkdir(parents=True, exist_ok=True)
      write_gray_png(capture_dir / 'roadchase_title.png', WIDTH, HEIGHT, title_px)
      write_gray_png(capture_dir / 'roadchase_help.png', WIDTH, HEIGHT, help_px)
      write_gray_png(capture_dir / 'roadchase_pause.png', WIDTH, HEIGHT, pause_px)
      write_gray_png(capture_dir / 'roadchase_action.png', WIDTH, HEIGHT, action_px)
      write_gray_png(capture_dir / 'roadchase_smoke.png', WIDTH, HEIGHT, smoke_px)
      write_gray_png(capture_dir / 'roadchase_auto.png', WIDTH, HEIGHT, auto_px)
      write_gray_png(capture_dir / 'roadchase_low_fuel.png', WIDTH, HEIGHT, low_fuel_px)
      write_gray_png(capture_dir / 'roadchase_hud_hidden.png', WIDTH, HEIGHT, hud_hidden_px)
      area_names = ['highway', 'lakeside', 'river_bridge', 'canyon_pass', 'snow_pass', 'downtown']
      for idx, slug in enumerate(area_names, start=1):
        write_gray_png(capture_dir / f'roadchase_area{idx}_{slug}.png', WIDTH, HEIGHT, terrain_frames[idx])
      write_gray_png(capture_dir / 'roadchase_route_complete.png', WIDTH, HEIGHT, route_complete_px)

      # Build 3x2 contact sheet (1200x600) across all 6 distinct monochrome terrains!
      cw, ch = WIDTH * 3, HEIGHT * 2
      contact = bytearray(cw * ch)
      for idx in range(6):
        tile = terrain_frames[idx + 1]
        ox = (idx % 3) * WIDTH
        oy = (idx // 3) * HEIGHT
        for y in range(HEIGHT):
          row_dst = (oy + y) * cw + ox
          row_src = y * WIDTH
          contact[row_dst:row_dst + WIDTH] = tile[row_src:row_src + WIDTH]
      for x in range(cw):
        contact[HEIGHT * cw + x] = 24
        contact[(HEIGHT - 1) * cw + x] = 24
      for col in (WIDTH, WIDTH * 2):
        for y in range(ch):
          contact[y * cw + col] = 24
          contact[y * cw + col - 1] = 24
      write_gray_png(capture_dir / 'roadchase_terrains_contact.png', cw, ch, bytes(contact))

      write_bw_gif(capture_dir / 'roadchase_demo.gif', WIDTH, HEIGHT, gif_frames, delay_cs=8)
      (capture_dir / 'roadchase_audio_sample.wav').write_bytes(wav_bytes)
      (capture_dir / 'host_benchmark.json').write_text(
          json.dumps(bench, indent=2) + '\n', encoding='utf-8'
      )
      print(f'SELF-TEST PASS + MEDIA WRITTEN: {capture_dir}')
    else:
      print('SELF-TEST PASS')
    print('HOST SYNTHETIC BENCHMARK:', json.dumps(bench))
    return bench
  finally:
    server.shutdown()
    server.server_close()


def main() -> None:
  root = Path(__file__).resolve().parents[1]
  checkout = root.parents[1]
  p = argparse.ArgumentParser(description=__doc__)
  p.add_argument('--port', type=int, default=8771)
  p.add_argument('--build-dir', type=Path, default=checkout.parent / 'build/roadchase-preview')
  p.add_argument('--self-test', action='store_true')
  p.add_argument('--benchmark', action='store_true')
  p.add_argument('--capture-media', type=Path, default=None)
  args = p.parse_args()

  if args.port == 8769:
    p.error('Port 8769 is reserved and must remain untouched; use 8771')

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
      run_self_test_and_capture(
          bridge, args.capture_media.resolve() if args.capture_media else None
      )
      return
    if args.benchmark:
      print(json.dumps(bridge.benchmark(1000), indent=2))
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
