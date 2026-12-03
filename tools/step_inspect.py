#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Headless FreeCAD helper: inspect a STEP solid's mm bounds and export a derived STL mesh.

FreeCAD's STEP reader normalizes CAD units to millimeters (mm), so this helper
always reports bounds and exports tessellated STL geometry in mm without separate
unit-scaling overrides.

Run from the repository root with FreeCAD (`freecadcmd`) on PATH or at a standard
system installation path:
  python3 tools/step_inspect.py \
    --input hardware/qwiic-oled/source/5743-mini-gamepad-qt.step \
    --out-dir /tmp/opentoy-step-demo
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import shutil
import subprocess
import sys
from pathlib import Path

STEP_SUFFIXES = {".step", ".stp"}


def find_freecadcmd() -> str | None:
    """Locate a headless FreeCAD CLI binary."""
    for candidate in (
        os.environ.get("FREECADCMD"),
        shutil.which("freecadcmd"),
        shutil.which("FreeCADCmd"),
        "/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd",
    ):
        if candidate and Path(candidate).is_file():
            return candidate
    return None


def validate_step_args(
    input_path: Path,
    out_dir: Path,
    linear_deflection: float = 0.06,
    angular_deflection: float = 0.15,
) -> tuple[Path, Path]:
    """Validate STEP source path, output directory, and finite meshing parameters."""
    inp = input_path.resolve()
    out = out_dir.resolve()
    if not inp.is_file():
        raise FileNotFoundError(f"STEP input does not exist: {input_path}")
    if inp.suffix.lower() not in STEP_SUFFIXES:
        raise ValueError(
            f"Expected a STEP file (.step/.stp), got {inp.suffix or '<no suffix>'}: {input_path}"
        )
    if not math.isfinite(linear_deflection) or linear_deflection <= 0:
        raise ValueError(f"linear_deflection must be finite and > 0, got {linear_deflection}")
    if not math.isfinite(angular_deflection) or angular_deflection <= 0:
        raise ValueError(f"angular_deflection must be finite and > 0, got {angular_deflection}")
    if out == inp.parent:
        raise ValueError(
            f"Output directory must be distinct from source directory to preserve originals: {out}"
        )
    return inp, out


def verify_outputs(inp: Path, out: Path) -> tuple[Path, Path]:
    """Ensure expected derived STL and JSON outputs exist and are non-empty."""
    stl_path = out / f"{inp.stem}.stl"
    json_path = out / f"{inp.stem}-dimensions.json"
    for artifact in (stl_path, json_path):
        if not artifact.is_file() or artifact.stat().st_size == 0:
            raise RuntimeError(f"Expected non-empty output artifact missing: {artifact}")
    return stl_path, json_path


def inspect_and_export(
    inp: Path,
    out: Path,
    linear_deflection: float = 0.06,
    angular_deflection: float = 0.15,
) -> dict:
    """Import STEP in FreeCAD, compute mm bounding box, and export derived STL + JSON."""
    try:
        import FreeCAD as App  # type: ignore  # noqa: F401
        import MeshPart  # type: ignore
        import Part  # type: ignore
    except ImportError as exc:
        raise RuntimeError(
            "FreeCAD Python modules (FreeCAD, Part, MeshPart) are required. "
            "Install FreeCAD or set FREECADCMD."
        ) from exc

    shape = Part.Shape()
    shape.read(str(inp))
    if shape.isNull() or not shape.Faces:
        raise ValueError(f"STEP file produced empty geometry: {inp}")

    bb = shape.BoundBox
    if bb.XLength <= 0 and bb.YLength <= 0 and bb.ZLength <= 0:
        raise ValueError(f"STEP bounding box is degenerate: {inp}")

    out.mkdir(parents=True, exist_ok=True)
    stl_path = out / f"{inp.stem}.stl"
    json_path = out / f"{inp.stem}-dimensions.json"

    mesh = MeshPart.meshFromShape(
        Shape=shape,
        LinearDeflection=linear_deflection,
        AngularDeflection=angular_deflection,
        Relative=False,
    )
    mesh.write(str(stl_path))

    source_sha256 = hashlib.sha256(inp.read_bytes()).hexdigest()
    meta = {
        "source_file": inp.name,
        "source_sha256": source_sha256,
        "units": "mm",
        "solid_count": len(shape.Solids),
        "face_count": len(shape.Faces),
        "bounds_mm": {
            "min": [round(bb.XMin, 4), round(bb.YMin, 4), round(bb.ZMin, 4)],
            "max": [round(bb.XMax, 4), round(bb.YMax, 4), round(bb.ZMax, 4)],
        },
        "extent_mm": [
            round(bb.XLength, 4),
            round(bb.YLength, 4),
            round(bb.ZLength, 4),
        ],
        "derived_stl": stl_path.name,
        "triangles": mesh.CountFacets,
        "points": mesh.CountPoints,
        "tessellation": {
            "linear_deflection_mm": linear_deflection,
            "angular_deflection_rad": angular_deflection,
        },
    }
    json_path.write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    verify_outputs(inp, out)
    return meta


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    if argv is None:
        env_args = os.environ.get("OPENTOY_STEP_ARGS")
        if env_args:
            argv = json.loads(env_args)
        else:
            argv = sys.argv[1:]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", required=True, type=Path, help="Input .step/.stp file")
    parser.add_argument("--out-dir", required=True, type=Path, help="Directory for derived STL and JSON")
    parser.add_argument("--linear-deflection", type=float, default=0.06, help="Tessellation linear deflection (mm)")
    parser.add_argument("--angular-deflection", type=float, default=0.15, help="Tessellation angular deflection (rad)")
    return parser.parse_args(argv)


def main() -> int:
    args = parse_args()
    try:
        inp, out = validate_step_args(
            args.input,
            args.out_dir,
            args.linear_deflection,
            args.angular_deflection,
        )
        try:
            import FreeCAD  # type: ignore  # noqa: F401
            in_freecad = True
        except ImportError:
            in_freecad = False

        if not in_freecad:
            cmd = find_freecadcmd()
            if not cmd:
                raise RuntimeError(
                    "FreeCAD headless CLI (freecadcmd) not found on PATH and FreeCAD module is unavailable."
                )
            env = os.environ.copy()
            env["OPENTOY_STEP_ARGS"] = json.dumps(
                [
                    "--input",
                    str(inp),
                    "--out-dir",
                    str(out),
                    "--linear-deflection",
                    str(args.linear_deflection),
                    "--angular-deflection",
                    str(args.angular_deflection),
                ]
            )
            proc = subprocess.run(
                [
                    cmd,
                    "-c",
                    f"import runpy; runpy.run_path({str(Path(__file__).resolve())!r}, run_name='__main__')",
                ],
                env=env,
                check=False,
            )
            if proc.returncode != 0:
                return proc.returncode
            verify_outputs(inp, out)
            return 0

        meta = inspect_and_export(
            inp,
            out,
            args.linear_deflection,
            args.angular_deflection,
        )
    except (FileNotFoundError, ValueError, RuntimeError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
    print(json.dumps(meta, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
