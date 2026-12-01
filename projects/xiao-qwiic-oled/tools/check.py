#!/usr/bin/env python3
"""Host tests for xiao-qwiic-oled (ASan + UBSan); no hardware or USB access."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
eyes = root.parent / 'animatronic-eyes'
includes = [
    root / 'firmware/XiaoQwiicOled',
    eyes / 'firmware/AnimatronicEyes',
    eyes / 'firmware/NessoEyes',
    eyes / 'shared/opentoy',
    eyes / 'shared',
]
cxx = os.environ.get('CXX', 'g++')
with tempfile.TemporaryDirectory(prefix='xiao-qwiic-tests-') as tmp:
  for test_name in ['mux_discovery_test', 'gamepad_seesaw_test', 'scene_overlay_test']:
    exe = Path(tmp) / test_name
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
