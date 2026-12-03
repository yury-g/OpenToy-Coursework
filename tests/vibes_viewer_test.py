# SPDX-License-Identifier: MIT
"""Automated tests for The Vibes Are People catalog, WASM provenance, and Pages export."""
from __future__ import annotations

import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VIBES_DIR = ROOT / "projects/vibes"


class VibesViewerTests(unittest.TestCase):
    def test_catalog_and_generated_metadata_sync(self):
        subprocess.run(
            [sys.executable, str(ROOT / "library/visual-techniques/tools/validate_catalog.py")],
            check=True,
        )

    def test_wasm_provenance_and_no_private_paths(self):
        prov = json.loads((VIBES_DIR / "viewer/wasm/provenance.json").read_text(encoding="utf-8"))
        self.assertFalse(prov["contains_firmware_binary_or_keys"])
        self.assertTrue(prov["sourceSha256"])
        for rel, expected in prov["sourceSha256"].items():
            actual = hashlib.sha256((ROOT / rel).read_bytes()).hexdigest()
            self.assertEqual(actual, expected, f"Stale WASM source: {rel}")
        for fname, meta in prov["outputs"].items():
            fpath = VIBES_DIR / "viewer/wasm" / fname
            raw = fpath.read_bytes()
            self.assertEqual(len(raw), meta["bytes"])
            self.assertEqual(hashlib.sha256(raw).hexdigest(), meta["sha256"])

        private_prefix = b"/" + b"Users/"
        for base in (ROOT / "library/visual-techniques", VIBES_DIR):
            for fp in base.rglob("*"):
                if fp.is_file() and fp.suffix not in {".png", ".gif", ".wasm"}:
                    self.assertNotIn(
                        private_prefix,
                        fp.read_bytes(),
                        f"Private host path leaked into {fp.relative_to(ROOT)}",
                    )

    def test_pages_export_includes_vibes_viewer_and_rewrites_links(self):
        with tempfile.TemporaryDirectory(prefix="opentoy-vibes-pages-") as tmp:
            out_dir = Path(tmp) / "site"
            subprocess.run(
                [sys.executable, str(ROOT / "tools/build_interactive_viewers.py"), "--output", str(out_dir)],
                check=True,
            )
            exported_html = out_dir / "vibes/index.html"
            self.assertTrue(exported_html.is_file())
            self.assertTrue((out_dir / "vibes/app.js").is_file())
            self.assertTrue((out_dir / "vibes/styles.css").is_file())
            self.assertTrue((out_dir / "vibes/wasm/vibes_sim.js").is_file())
            self.assertTrue((out_dir / "vibes/wasm/vibes_sim.wasm").is_file())
            html_text = exported_html.read_text(encoding="utf-8")
            self.assertIn(
                "https://github.com/yury-g/OpenToy-Coursework/blob/main/projects/vibes/README.md",
                html_text,
            )
            self.assertIn(
                "https://github.com/yury-g/OpenToy-Coursework/blob/main/library/visual-techniques/CLASS.md",
                html_text,
            )
            self.assertIn('href="../LICENSE.txt"', html_text)


if __name__ == "__main__":
    unittest.main()
