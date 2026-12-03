#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""SIMULATION: Drive production SketchToy C++ controllers/engine/scheduler/renderer
via preview_server.SimBridge to draw an animated smiley face (smiley.gif + smiley.png).

All inputs go through virtual 10 ms I2C controller polls, Seesaw ADC/button debounce,
and 40 ms display scheduling (SIMULATED 15 ms base transfer, no injected stalls).
"""
import argparse
import ctypes
import math
from pathlib import Path
import struct
import sys
import zlib

TOOLS_DIR = Path(__file__).resolve().parent
if str(TOOLS_DIR) not in sys.path:
  sys.path.insert(0, str(TOOLS_DIR))

from preview_server import HEIGHT, SimBridge, WIDTH, compile_bridge, write_bw_gif, write_gray_png

# Exact SketchToy constants (Metadata.h / SketchControllers.h / SketchEngine.h).
DEADZONE = 72
MAX_SPEED_PX_PER_SEC = 160.0
STEP_MS = 10
STEP_MAX_PX = MAX_SPEED_PX_PER_SEC * (STEP_MS / 1000.0)  # 1.6 px per 10 ms

PIN_SELECT = 0
PIN_B = 1
PIN_Y = 2
PIN_A = 5
PIN_X = 6
PIN_START = 16


def f32(val: float) -> float:
  return ctypes.c_float(val).value


def decode_axis_f32(raw: int) -> float:
  """Exact mirror of SketchControllers::decodeAxis in 32-bit float."""
  clamped = max(0, min(1023, int(raw)))
  delta = clamped - 512
  if abs(delta) <= DEADZONE:
    return 0.0
  adj = delta - (DEADZONE if delta > 0 else -DEADZONE)
  scaled = f32(f32(float(adj)) / f32(439.0))
  return max(-1.0, min(1.0, scaled))


def encode_axis_for_velocity(v: float) -> int:
  """Invert decode_axis_f32 to nearest raw 10-bit ADC value [0..1023]."""
  if abs(v) < (0.5 / 439.0):
    return 512
  v = max(-1.0, min(1.0, v))
  if v > 0.0:
    raw = round(512.0 + DEADZONE + v * 439.0)
    if raw <= 512 + DEADZONE:
      raw = 512 + DEADZONE + 1
  else:
    raw = round(512.0 - DEADZONE + v * 439.0)
    if raw >= 512 - DEADZONE:
      raw = 512 - DEADZONE - 1
  return max(0, min(1023, int(raw)))


class SmileyDriver:
  def __init__(self, bridge: SimBridge):
    self.bridge = bridge
    # Open-loop 32-bit float state matching SketchEngine::posX, posY from reset.
    self.pos_x = f32(200.0)
    self.pos_y = f32(150.0)
    self.step_count = 0
    self.gif_frames: list[bytes] = []
    self.frame_hashes: set[int] = set()
    self.seen_modes: set[str] = set()
    self.max_input_gap_ms = 0
    self.last_stats: dict = {}
    self.last_frame: bytes = b''

  def _record(self, st: dict, capture_frame: bool) -> None:
    stats = st['stats']
    self.last_stats = stats
    assert stats['stickOnline'] is True, f"Right stick offline: {stats}"
    assert stats['padOnline'] is True, f"Left gamepad offline: {stats}"
    self.seen_modes.add(stats['mode'])
    self.max_input_gap_ms = max(self.max_input_gap_ms, int(stats['inputMaxGapMs']))
    px = st['frame_bytes']
    self.last_frame = px
    self.frame_hashes.add(zlib.crc32(px))
    if capture_frame:
      self.gif_frames.append(px)

  def _tick_10ms(
      self,
      *,
      raw_x: int = 512,
      raw_y: int = 512,
      click_down: bool = False,
      pad_raw_x: int = 512,
      pad_raw_y: int = 512,
      pad_down_mask: int = 0,
      capture_stride: int = 4,
  ) -> dict:
    # Always pass both sticks' neutral raw axes when idle.
    self.bridge.set_input({
        'rawX': int(raw_x),
        'rawY': int(raw_y),
        'clickDown': bool(click_down),
        'stickOnline': True,
        'padRawX': int(pad_raw_x),
        'padRawY': int(pad_raw_y),
        'padDownMask': int(pad_down_mask),
        'padOnline': True,
    })
    st = self.bridge.state(STEP_MS)
    self.step_count += 1
    self._record(st, capture_frame=(self.step_count % capture_stride == 0))
    return st

  def settle(self, ms: int = 80, click_down: bool = False) -> None:
    ticks = max(1, (ms + STEP_MS - 1) // STEP_MS)
    for _ in range(ticks):
      self._tick_10ms(click_down=click_down)

  def tap_button(self, pin: int, count: int = 1) -> None:
    bit = 1 << pin
    for _ in range(count):
      # Hold >= 40 ms (> 25 ms Seesaw debounce), then release >= 40 ms.
      for _ in range(4):
        self._tick_10ms(pad_down_mask=bit)
      for _ in range(4):
        self._tick_10ms(pad_down_mask=0)

  def move_to(
      self,
      tx: float,
      ty: float,
      *,
      erase: bool = False,
      bold: bool = False,
      max_ticks: int = 500,
  ) -> None:
    dt_sec = f32(0.01)
    speed = f32(MAX_SPEED_PX_PER_SEC)
    for _ in range(max_ticks):
      dx = float(tx) - self.pos_x
      dy = float(ty) - self.pos_y
      if max(abs(dx), abs(dy)) <= 0.02:
        break
      scale = max(STEP_MAX_PX, max(abs(dx), abs(dy)))
      req_vx = dx / scale
      req_vy = dy / scale

      if erase:
        # Left gamepad stick (#5743): vx = -decodeAxis(padRawX), vy = +decodeAxis(padRawY).
        p_raw_x = encode_axis_for_velocity(-req_vx)
        p_raw_y = encode_axis_for_velocity(req_vy)
        vx = f32(-decode_axis_f32(p_raw_x))
        vy = f32(decode_axis_f32(p_raw_y))
        self.pos_x = max(f32(0.0), min(f32(WIDTH - 1), f32(self.pos_x + f32(f32(vx * speed) * dt_sec))))
        self.pos_y = max(f32(0.0), min(f32(HEIGHT - 1), f32(self.pos_y + f32(f32(vy * speed) * dt_sec))))
        self._tick_10ms(pad_raw_x=p_raw_x, pad_raw_y=p_raw_y, click_down=False)
      else:
        # Right SparkFun stick (0x20): vx = -decodeAxis(rawY), vy = +decodeAxis(rawX).
        r_raw_y = encode_axis_for_velocity(-req_vx)
        r_raw_x = encode_axis_for_velocity(req_vy)
        vx = f32(-decode_axis_f32(r_raw_y))
        vy = f32(decode_axis_f32(r_raw_x))
        self.pos_x = max(f32(0.0), min(f32(WIDTH - 1), f32(self.pos_x + f32(f32(vx * speed) * dt_sec))))
        self.pos_y = max(f32(0.0), min(f32(HEIGHT - 1), f32(self.pos_y + f32(f32(vy * speed) * dt_sec))))
        self._tick_10ms(raw_x=r_raw_x, raw_y=r_raw_y, click_down=bold)

  def trace_arc(
      self,
      cx: float,
      cy: float,
      radius: float,
      deg_start: float,
      deg_end: float,
      segments: int,
      *,
      bold: bool = False,
  ) -> None:
    for i in range(1, segments + 1):
      ang = math.radians(deg_start + (deg_end - deg_start) * (i / segments))
      tx = cx + radius * math.cos(ang)
      ty = cy + radius * math.sin(ang)
      self.move_to(tx, ty, erase=False, bold=bold)


def artwork_bounds(frame_bytes: bytes, x0: int, x1: int, y0: int, y1: int) -> tuple[int, int, int, int, int]:
  """Inspect non-HUD artwork pixels inside [x0..x1] x [y0..y1]."""
  min_x, max_x = WIDTH, -1
  min_y, max_y = HEIGHT, -1
  dark_count = 0
  for y in range(y0, y1 + 1):
    row = y * WIDTH
    for x in range(x0, x1 + 1):
      if frame_bytes[row + x] < 128:
        dark_count += 1
        min_x = min(min_x, x)
        max_x = max(max_x, x)
        min_y = min(min_y, y)
        max_y = max(max_y, y)
  return dark_count, min_x, max_x, min_y, max_y


def run_smiley(bridge: SimBridge, out_dir: Path) -> dict:
  bridge.reset()
  bridge.set_timing({'baseMs': 15, 'stallMs': 0, 'stallEveryN': 0})

  driver = SmileyDriver(bridge)
  # Capture initial clean frame and settle both controllers online.
  st0 = bridge.state(0)
  driver._record(st0, capture_frame=True)
  driver.settle(80)

  # 1. Size 3 -> 1 px small eraser, travel cleanly to Left Eye (172, 110).
  driver.tap_button(PIN_SELECT, 2)
  driver.move_to(172.0, 110.0, erase=True)
  driver.settle(60)

  # 2. Left Eye: Round base 5 + BOLD (10 px wide), vertical pill (172, 110)->(172, 118).
  driver.tap_button(PIN_START, 4)  # 1 -> 5
  driver.settle(40, click_down=True)
  driver.move_to(172.0, 118.0, erase=False, bold=True)
  driver.settle(60, click_down=False)

  # Step 1 px outside bottom edge of 10px eye at 1px DRAW, then 1px ERASE removes that single
  # external pixel as we travel to Right Eye (leaving Left Eye 100% solid and uncut).
  driver.tap_button(PIN_SELECT, 4)  # 5 -> 1
  driver.move_to(177.0, 114.0, erase=False, bold=False)
  driver.move_to(228.0, 110.0, erase=True)
  driver.settle(60)

  # 3. Right Eye: Round base 5 + BOLD (10 px wide), symmetrical vertical pill (228, 110)->(228, 118).
  driver.tap_button(PIN_START, 4)  # 1 -> 5
  driver.settle(40, click_down=True)
  driver.move_to(228.0, 118.0, erase=False, bold=True)
  driver.settle(60, click_down=False)

  # Exit cleanly below Right Eye using 1px step + 1px ERASE travel to Smile start.
  driver.tap_button(PIN_SELECT, 4)  # 5 -> 1
  driver.move_to(228.0, 123.0, erase=False, bold=False)
  smile_cx, smile_cy, smile_r = 200.0, 136.0, 46.0
  sx0 = smile_cx + smile_r * math.cos(math.radians(145.0))
  sy0 = smile_cy + smile_r * math.sin(math.radians(145.0))
  driver.move_to(sx0, sy0, erase=True)
  driver.settle(60)

  # 4. Smile Arc: Round size 5, smooth arc 145 deg -> 35 deg.
  driver.tap_button(PIN_START, 4)  # 1 -> 5
  driver.trace_arc(smile_cx, smile_cy, smile_r, 145.0, 35.0, segments=26, bold=False)
  driver.settle(60)

  # Exit cleanly right of Smile end (outside 5px brush radius 2) with 1px ERASE to Outline start.
  ex0 = smile_cx + smile_r * math.cos(math.radians(35.0))
  ey0 = smile_cy + smile_r * math.sin(math.radians(35.0))
  driver.tap_button(PIN_SELECT, 4)  # 5 -> 1
  driver.move_to(ex0 + 3.0, ey0, erase=False, bold=False)
  face_cx, face_cy, face_r = 200.0, 136.0, 82.0
  driver.move_to(face_cx + face_r, face_cy, erase=True)
  driver.settle(60)

  # 5. Outer Face Circle last: Round size 5 (0 deg -> 360 deg around (200, 136), r=82).
  driver.tap_button(PIN_START, 4)  # 1 -> 5
  driver.trace_arc(face_cx, face_cy, face_r, 0.0, 360.0, segments=72, bold=False)

  # Settle display transfers so final presented cursor/stats match final open-loop target.
  driver.settle(200)

  # Hold finished face ~2.04 s (34 frames @ 6 cs = 60 ms/frame) for clear inspection.
  final_px = driver.last_frame
  for _ in range(34):
    driver.gif_frames.append(final_px)

  # Validate required invariants.
  final_stats = driver.last_stats
  assert final_stats['stickOnline'] is True and final_stats['padOnline'] is True
  assert final_stats['markedPixels'] > 2000, f"Unexpectedly few marks: {final_stats['markedPixels']}"
  assert driver.max_input_gap_ms == 10, f"Expected inputMaxGapMs==10, got {driver.max_input_gap_ms}"
  assert len(driver.frame_hashes) > 20, f"Expected changing frame hashes, got {len(driver.frame_hashes)}"
  assert {'DRAW', 'BOLD', 'ERASE'}.issubset(driver.seen_modes), f"Missing modes: {driver.seen_modes}"
  assert final_stats['overlayVisible'] is True
  assert abs(final_stats['cursorX'] - round(face_cx + face_r)) <= 1
  assert abs(final_stats['cursorY'] - round(face_cy)) <= 1

  # Verify rendered smiley fits cleanly inside x=100..300, y=40..230 (outside HUD strips).
  dark_count, min_x, max_x, min_y, max_y = artwork_bounds(final_px, 40, 360, 35, 234)
  assert dark_count > 2000
  assert 100 <= min_x and max_x <= 300, f"Smiley X bounds out of [100..300]: {min_x}..{max_x}"
  assert 40 <= min_y and max_y <= 230, f"Smiley Y bounds out of [40..230]: {min_y}..{max_y}"

  out_dir.mkdir(parents=True, exist_ok=True)
  png_path = out_dir / 'smiley.png'
  gif_path = out_dir / 'smiley.gif'
  write_gray_png(png_path, WIDTH, HEIGHT, final_px)
  delay_cs = 6  # 60 ms per frame -> ~12-16 s progression + 2.04 s hold
  write_bw_gif(gif_path, WIDTH, HEIGHT, driver.gif_frames, delay_cs=delay_cs)

  return {
      'sim_time_ms': final_stats['simTimeMs'],
      'gif_frames': len(driver.gif_frames),
      'gif_duration_sec': round(len(driver.gif_frames) * delay_cs / 100.0, 2),
      'hold_sec': round(34 * delay_cs / 100.0, 2),
      'marked_pixels': final_stats['markedPixels'],
      'input_max_gap_ms': driver.max_input_gap_ms,
      'transfers': final_stats['transfers'],
      'fps_sim': final_stats['fps'],
      'max_latency_ms': final_stats['maxInputLatencyMs'],
      'distinct_frame_hashes': len(driver.frame_hashes),
      'seen_modes': sorted(driver.seen_modes),
      'bbox': [min_x, min_y, max_x, max_y],
      'final_cursor': [final_stats['cursorX'], final_stats['cursorY']],
      'png_path': str(png_path),
      'gif_path': str(gif_path),
      'png_bytes': png_path.stat().st_size,
      'gif_bytes': gif_path.stat().st_size,
  }


def main() -> None:
  root = Path(__file__).resolve().parents[1]
  checkout = root.parents[1]
  p = argparse.ArgumentParser(description=__doc__)
  p.add_argument('--out-dir', type=Path, default=checkout / 'projects/sketch-toy/images')
  p.add_argument('--build-dir', type=Path, default=checkout.parent / 'build/smiley')
  args = p.parse_args()

  build_dir = args.build_dir.resolve()
  if build_dir.is_relative_to(checkout):
    p.error('Bridge build directory must be outside the Git checkout')

  lib_path = compile_bridge(root, build_dir)
  bridge = SimBridge(lib_path)
  try:
    summary = run_smiley(bridge, args.out_dir.resolve())
  finally:
    bridge.close()

  print('SIMULATION SMILEY PASS:', summary)


if __name__ == '__main__':
  main()
