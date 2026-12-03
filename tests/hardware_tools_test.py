# SPDX-License-Identifier: MIT
"""Offline tests for hardware inventory checks, role classification, and CAD helper boundaries."""
from __future__ import annotations

import hashlib
import json
import math
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from blender_mesh_export import validate_blender_args  # noqa: E402
from check_hardware_inventory import (  # noqa: E402
    check_hardware_inventory,
    infer_role,
    refresh_manifests,
)
from step_inspect import validate_step_args  # noqa: E402


class HardwareInventoryTests(unittest.TestCase):
    def test_real_repo_inventory_and_links(self):
        errors = check_hardware_inventory(ROOT)
        self.assertEqual(errors, [])

    def test_schematics_png_classified_as_preview(self):
        self.assertEqual(infer_role(Path("uno-q/schematics/page-01.png")), "preview")
        self.assertEqual(infer_role(Path("nesso-n1/schematics/nesso-n1.png")), "preview")
        self.assertEqual(infer_role(Path("uno-q/originals/ABX00162-schematics.pdf")), "original")
        self.assertEqual(infer_role(Path("feather/source/5691-reverse-tft-feather.step")), "original")

    def test_detects_missing_and_stale_and_broken_link_and_bad_sources(self):
        with tempfile.TemporaryDirectory(prefix="opentoy-inv-") as tmp:
            repo = Path(tmp)
            hw = repo / "hardware"
            dev = hw / "board-a"
            dev.mkdir(parents=True)
            (hw / "README.md").write_text("[Board A](board-a/README.md)\n", encoding="utf-8")
            (dev / "README.md").write_text("[Missing](source/nope.step)\n", encoding="utf-8")
            (dev / "source").mkdir()
            sample = dev / "source" / "part.step"
            sample.write_text("ISO-10303-21;\n", encoding="utf-8")
            sample_sha = hashlib.sha256(sample.read_bytes()).hexdigest()
            (dev / "sources.json").write_text(
                json.dumps(
                    {
                        "device": "Board A",
                        "landing_page": "https://example.com/board-a",
                        "resources": [
                            {
                                "id": "step-model",
                                "category": "cad",
                                "status": "mirrored",
                                "original_url": "https://example.com/part.step",
                                "landing_page": "https://example.com/board-a",
                                "archived_path": "source/part.step",
                                "source_commit": None,
                                "source_published_at": None,
                                "retrieved_at": "2026-12-03",
                                "checked_at": "2026-12-03T10:00:00Z",
                                "sha256": "f" * 64,
                                "bytes": sample.stat().st_size,
                                "license": "MIT",
                            }
                        ],
                    }
                ),
                encoding="utf-8",
            )
            inv = {
                "inventory_generated_at": "2026-12-03T10:00:00Z",
                "files": [
                    {"path": "README.md", "bytes": 1, "sha256": "0" * 64, "role": "docs", "provenance": "README.md"},
                    {
                        "path": "board-a/README.md",
                        "bytes": (dev / "README.md").stat().st_size,
                        "sha256": hashlib.sha256((dev / "README.md").read_bytes()).hexdigest(),
                        "role": "docs",
                        "provenance": "board-a/README.md",
                    },
                    {
                        "path": "board-a/sources.json",
                        "bytes": (dev / "sources.json").stat().st_size,
                        "sha256": hashlib.sha256((dev / "sources.json").read_bytes()).hexdigest(),
                        "role": "manifest",
                        "provenance": "board-a/README.md",
                    },
                ],
            }
            (hw / "inventory.json").write_text(json.dumps(inv), encoding="utf-8")
            errors = check_hardware_inventory(repo)
            joined = "\n".join(errors)
            self.assertIn("Missing in hardware/inventory.json: board-a/source/part.step", joined)
            self.assertIn("Stale inventory entry README.md", joined)
            self.assertIn("Broken local link in hardware/board-a/README.md: source/nope.step", joined)
            self.assertIn("Invalid UTC ISO8601 timestamp", joined)
            self.assertIn("Stale hash/size in hardware/board-a/sources.json", joined)
            self.assertNotEqual(sample_sha, "f" * 64)

    def test_refresh_does_not_restamp_source_timestamps(self):
        with tempfile.TemporaryDirectory(prefix="opentoy-ref-") as tmp:
            repo = Path(tmp)
            hw = repo / "hardware"
            dev = hw / "board-a"
            dev.mkdir(parents=True)
            (hw / "README.md").write_text("# HW\n", encoding="utf-8")
            (dev / "README.md").write_text("# A\n", encoding="utf-8")
            src = dev / "sources.json"
            original_src = {
                "device": "Board A",
                "landing_page": "https://example.com",
                "resources": [
                    {
                        "id": "doc",
                        "category": "datasheet",
                        "status": "linked_only",
                        "original_url": "https://example.com/a.pdf",
                        "landing_page": "https://example.com",
                        "archived_path": None,
                        "source_commit": None,
                        "source_published_at": "2025-01-01",
                        "retrieved_at": None,
                        "checked_at": "2026-11-17T00:00:00Z",
                        "sha256": None,
                        "bytes": None,
                        "license": "Unclear",
                    }
                ],
            }
            src.write_text(json.dumps(original_src, indent=2) + "\n", encoding="utf-8")
            refresh_manifests(repo)
            self.assertEqual(json.loads(src.read_text(encoding="utf-8")), original_src)
            inv = json.loads((hw / "inventory.json").read_text(encoding="utf-8"))
            self.assertIn("inventory_generated_at", inv)
            self.assertNotIn("checked_date", inv)


class CadHelperBoundaryTests(unittest.TestCase):
    def test_step_inspect_rejects_invalid_sources_nonfinite_and_overwrite(self):
        with tempfile.TemporaryDirectory(prefix="opentoy-step-") as tmp:
            d = Path(tmp)
            stl = d / "mesh.stl"
            stl.write_text("solid x\nendsolid x\n", encoding="utf-8")
            step = d / "board.step"
            step.write_text("ISO-10303-21;\n", encoding="utf-8")
            out = d / "out"

            with self.assertRaises(FileNotFoundError):
                validate_step_args(d / "missing.step", out)
            with self.assertRaises(ValueError):
                validate_step_args(stl, out)
            with self.assertRaises(ValueError):
                validate_step_args(step, d)
            with self.assertRaises(ValueError):
                validate_step_args(step, out, linear_deflection=-0.1)
            with self.assertRaises(ValueError):
                validate_step_args(step, out, linear_deflection=math.nan)
            with self.assertRaises(ValueError):
                validate_step_args(step, out, angular_deflection=math.inf)
            inp_res, out_res = validate_step_args(step, out)
            self.assertEqual(inp_res, step.resolve())
            self.assertEqual(out_res, out.resolve())

    def test_blender_export_rejects_bad_units_and_sources(self):
        with tempfile.TemporaryDirectory(prefix="opentoy-bl-") as tmp:
            d = Path(tmp)
            stl = d / "part.stl"
            stl.write_text("solid x\nendsolid x\n", encoding="utf-8")
            step = d / "part.step"
            step.write_text("ISO-10303-21;\n", encoding="utf-8")
            png = d / "out.png"

            with self.assertRaises(ValueError):
                validate_blender_args(stl, "inches", png, None)
            with self.assertRaises(ValueError):
                validate_blender_args(step, "mm", png, None)
            with self.assertRaises(ValueError):
                validate_blender_args(stl, "mm", None, None)
            with self.assertRaises(ValueError):
                validate_blender_args(stl, "mm", stl, None)
            with self.assertRaises(FileNotFoundError):
                validate_blender_args(d / "missing.stl", "mm", png, None)
            self.assertAlmostEqual(validate_blender_args(stl, "mm", png, None), 0.001)
            self.assertAlmostEqual(validate_blender_args(stl, "m", None, d / "out.glb"), 1.0)


if __name__ == "__main__":
    unittest.main()
