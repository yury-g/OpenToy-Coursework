#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Validate projects/waveshare-rlcd-4.2/apps-manifest.json paths, image dimensions & metadata."""
import json
import re
import struct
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
  raise AssertionError(f'Unsupported preview extension: {path}')


def extract_c_string(text: str, name: str) -> str:
  m = re.search(rf'(?:constexpr\s+char\s+|,\s*){re.escape(name)}\s*\[\]\s*=\s*"([^"]+)"', text)
  if not m:
    raise AssertionError(f'Constant {name} not found')
  return m.group(1)


def main() -> None:
  rlcd_root = Path(__file__).resolve().parents[1]
  checkout = rlcd_root.parents[1]
  manifest_path = rlcd_root / 'apps-manifest.json'
  manifest = json.loads(manifest_path.read_text(encoding='utf-8'))

  assert manifest['hardware_target'] == 'waveshare-esp32-s3-rlcd-4.2'
  assert manifest['display']['width'] == 400 and manifest['display']['height'] == 300

  suite_meta = (rlcd_root / 'firmware/RlcdSuite/SuiteMetadata.h').read_text(encoding='utf-8')
  suite = manifest['suite']
  assert suite['app_id'] == extract_c_string(suite_meta, 'suiteAppId')
  assert suite['version'] == extract_c_string(suite_meta, 'suiteVersion')
  assert suite['created'] == extract_c_string(suite_meta, 'suiteCreated')
  state = suite
  assert isinstance(state['installed'], bool) and isinstance(state['live_verified'], bool)
  assert not state['live_verified'] or state['installed']
  if state['installed'] or state['live_verified']:
    assert (checkout / state['verification_record']).is_file()
    assert re.fullmatch(r'[0-9a-f]{40}', state['installed_source'])

  for field in ('guide', 'source_dir', 'build_tool'):
    assert (checkout / suite[field]).exists(), f'Missing suite path: {suite[field]}'
  for prev in suite['previews']:
    assert prev['provenance'] == 'HOST_SIMULATED'
    img_path = checkout / prev['path']
    assert img_path.is_file(), f'Missing suite preview: {img_path}'
    w, h = read_image_size(img_path)
    assert (w, h) == (prev['width'], prev['height']), f'Size mismatch {img_path}: {(w, h)}'

  apps = manifest['apps']
  assert [a['app_id'] for a in apps] == ['road-chase', 'animatronic-eyes-1', 'dither-gallery', 'vibes-app']

  rc_meta = (rlcd_root / 'firmware/RoadChase/Metadata.h').read_text(encoding='utf-8')
  eyes_meta = (rlcd_root / 'firmware/RlcdEyes/Metadata.h').read_text(encoding='utf-8')
  dg_meta = (rlcd_root.parent / 'dither-gallery/engine/DitherMetadata.h').read_text(encoding='utf-8')
  vb_meta = (rlcd_root.parent / 'vibes/engine/VibesMetadata.h').read_text(encoding='utf-8')
  metas = {'road-chase': rc_meta, 'animatronic-eyes-1': eyes_meta, 'dither-gallery': dg_meta, 'vibes-app': vb_meta}

  for app in apps:
    meta_text = metas[app['app_id']]
    assert app['firmware_version'] == extract_c_string(meta_text, 'version')
    assert app['version_created'] == extract_c_string(meta_text, 'created')
    for field in ('guide', 'source_dir', 'build_tool'):
      assert (checkout / app[field]).exists(), f'Missing app path: {app[field]}'
    kinds = set()
    for prev in app['previews']:
      assert prev['provenance'] == 'HOST_SIMULATED'
      kinds.add(prev['kind'])
      img_path = checkout / prev['path']
      assert img_path.is_file(), f'Missing app preview: {img_path}'
      w, h = read_image_size(img_path)
      assert (w, h) == (prev['width'], prev['height']), f'Size mismatch {img_path}: {(w, h)}'
    assert {'png', 'gif'}.issubset(kinds), f'Expected png and gif previews for {app["app_id"]}'

  print('PASS RLCD apps-manifest validation (4 apps + RlcdSuite previews & metadata consistent)')


if __name__ == '__main__':
  main()
