#!/usr/bin/env python3
"""Host tests for xiao-qwiic-oled (ASan + UBSan); no hardware or USB access."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
repo = root.parents[1]
eyes = repo / 'projects/animatronic-eyes'


def stage_test_deps(inc_root: Path) -> None:
  staged = [
      (repo / 'projects/gravity-water/firmware/GravityWaterNesso/src/fluid',
       inc_root / 'deps/fluid', ['Particles.h', 'Gravity.h', 'Motion.h']),
      (repo / 'projects/gravity-water/firmware/GravityWaterFeather',
       inc_root / 'deps/water', ['GamepadCursor.h', 'FeatherAxes.h']),
      (repo / 'projects/orange-face/firmware/OrangeFace',
       inc_root / 'deps/orange', ['Reactions.h', 'Orientation.h']),
      (repo / 'projects/nesso-n1/firmware/NessoFace',
       inc_root / 'deps/nesso', ['Reactions.h', 'Orientation.h']),
  ]
  for src_dir, dst_dir, names in staged:
    dst_dir.mkdir(parents=True, exist_ok=True)
    for name in names:
      shutil.copy2(src_dir / name, dst_dir / name)


cxx = os.environ.get('CXX', 'g++')
test_names = [
    'mux_discovery_test',
    'gamepad_seesaw_test',
    'imu_lsm6ds3trc_test',
    'app_menu_test',
    'scene_overlay_test',
]

with tempfile.TemporaryDirectory(prefix='xiao-qwiic-tests-') as tmp:
  tmp_path = Path(tmp)
  inc_deps = tmp_path / 'inc'
  stage_test_deps(inc_deps)
  includes = [
      root / 'firmware/XiaoQwiicOled',
      inc_deps,
      eyes / 'firmware/AnimatronicEyes',
      eyes / 'firmware/NessoEyes',
      eyes / 'shared/opentoy',
      eyes / 'shared',
  ]
  for test_name in test_names:
    exe = tmp_path / test_name
    subprocess.run(
        [
            cxx,
            '-std=c++17',
            '-Wall',
            '-Wextra',
            '-Werror',
            '-fsanitize=address,undefined',
            '-g',
            *[f'-I{inc}' for inc in includes],
            str(root / f'tests/{test_name}.cpp'),
            '-o',
            str(exe),
        ],
        check=True,
    )
    subprocess.run([str(exe)], check=True)
print('PASS all xiao-qwiic-oled host checks')
