#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Host checks for Dither Gallery: JS parity, ASan/UBSan C++ suites, manifest, and preview self-test."""
import hashlib
import json
import os
import re
import shlex
import struct
import subprocess
import tempfile
from pathlib import Path


def read_image_size(path: Path) -> tuple[int, int]:
  data = path.read_bytes()
  if path.suffix.lower() == '.png':
    if data[:8] != b'\x89PNG\r\n\x1a\n' or data[12:16] != b'IHDR':
      raise AssertionError(f'Invalid PNG header: {path}')
    return struct.unpack('>II', data[16:24])
  if path.suffix.lower() == '.gif':
    if data[:6] not in (b'GIF87a', b'GIF89a'):
      raise AssertionError(f'Invalid GIF header: {path}')
    return struct.unpack('<HH', data[6:10])
  raise AssertionError(f'Unsupported image extension: {path}')


def extract_c_string(text: str, name: str) -> str:
  m = re.search(rf'constexpr\s+char\s+{re.escape(name)}\s*\[\]\s*=\s*"([^"]+)"', text)
  if not m:
    raise AssertionError(f'Missing C++ constant: {name}')
  return m.group(1)


def check_manifest(root: Path, checkout: Path) -> None:
  manifest = json.loads((root / 'app-manifest.json').read_text(encoding='utf-8'))
  meta = (root / 'engine/DitherMetadata.h').read_text(encoding='utf-8')
  assert manifest['app_id'] == extract_c_string(meta, 'appId')
  assert manifest['display_name_short'] == extract_c_string(meta, 'appName')
  assert manifest['firmware_version'] == extract_c_string(meta, 'version')
  assert manifest['version_created'] == extract_c_string(meta, 'created')
  assert manifest['hardware_target'] == extract_c_string(meta, 'target')
  assert manifest['battery']['display_text'] == extract_c_string(meta, 'batteryText')
  state = manifest['status']
  assert isinstance(state['installed'], bool) and isinstance(state['live_verified'], bool)
  assert not state['live_verified'] or state['installed']
  if state['installed'] or state['live_verified']:
    assert (checkout / state['verification_record']).is_file()
    assert re.fullmatch(r'[0-9a-f]{40}', state['installed_source'])
  assert len(manifest['effects']) == 8
  assert len(manifest['algorithms']) == 9

  ref_html = checkout / manifest['original_source']['reference_html']
  assert ref_html.is_file()
  sha = hashlib.sha256(ref_html.read_bytes()).hexdigest()
  assert sha == manifest['original_source']['sha256'], f'Reference HTML hash mismatch: {sha}'

  for field in ('guide', 'integration_notes', 'engine_dir', 'source_dir', 'build_tool', 'preview_tool'):
    assert (checkout / manifest[field]).exists(), f'Missing path: {manifest[field]}'

  for prev in manifest['previews']:
    assert prev['provenance'] == 'HOST_SIMULATED'
    img = checkout / prev['path']
    assert img.is_file(), f'Missing preview: {img}'
    w, h = read_image_size(img)
    assert (w, h) == (prev['width'], prev['height']), f'Size mismatch {img}: {(w, h)}'
  print('PASS Dither Gallery manifest, reference hash, and preview media verification')


def check_jsc_golden(root: Path) -> None:
  jsc = Path('/System/Library/Frameworks/JavaScriptCore.framework/Versions/Current/Helpers/jsc')
  if not jsc.exists():
    print('SKIP jsc check (JavaScriptCore jsc helper not present on this host)')
    return
  out = subprocess.check_output(
      [str(jsc), str(root / 'tests/generate_golden.js'), '--', str(root / 'reference/index.html')],
      text=True,
  )
  live = json.loads(out)
  saved = json.loads((root / 'tests/golden_128x64.json').read_text(encoding='utf-8'))
  assert live == saved, 'Saved golden_128x64.json differs from live jsc evaluation of reference/index.html'
  print('PASS jsc golden_128x64.json matches reference/index.html')


def main() -> None:
  root = Path(__file__).resolve().parents[1]
  checkout = root.parents[1]
  cxx = shlex.split(os.environ.get('CXX', 'c++'))

  check_jsc_golden(root)
  with tempfile.TemporaryDirectory(prefix='dither-host-') as tmp:
    for src in sorted((root / 'tests').glob('*.cpp')):
      bin_path = Path(tmp) / src.stem
      cmd = cxx + [
          '-std=c++14', '-Wall', '-Wextra', '-Werror', '-O1', '-g',
          '-fsanitize=address,undefined', str(src), '-o', str(bin_path),
      ]
      subprocess.run(cmd, check=True)
      subprocess.run([str(bin_path)], check=True)

  subprocess.run(
      ['python3', str(root / 'tools/dither_preview.py'), '--self-test'],
      check=True,
  )
  check_manifest(root, checkout)
  print('PASS all Dither Gallery host checks')


if __name__ == '__main__':
  main()
