#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Validate library/visual-techniques catalog, devices, schema, and deterministic C++ metadata."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

LIB_DIR = Path(__file__).resolve().parents[1]
REPO_ROOT = LIB_DIR.parents[1]

EXPECTED_DEVICES = {
    "waveshare-rlcd-4.2",
    "feather",
    "nesso-n1",
    "waveshare-1.47b",
    "waveshare-1.69",
    "waveshare-1.85c",
    "xiao-qwiic-oled",
    "tab5",
    "uno-q",
    "crowpanel",
}


def fail(msg: str) -> None:
    raise SystemExit(f"CATALOG VALIDATION FAILED: {msg}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--skip-path-checks", action="store_true",
                        help="Allow runnable/visual paths that are still under construction")
    args = parser.parse_args()

    schema_path = LIB_DIR / "schema.json"
    catalog_path = LIB_DIR / "catalog.json"
    devices_path = LIB_DIR / "devices.json"
    if not schema_path.is_file() or not catalog_path.is_file() or not devices_path.is_file():
        fail("Missing schema.json, catalog.json, or devices.json")

    schema = json.loads(schema_path.read_text(encoding="utf-8"))
    catalog = json.loads(catalog_path.read_text(encoding="utf-8"))
    devices_doc = json.loads(devices_path.read_text(encoding="utf-8"))

    # 1. Top-level checks
    if catalog.get("schema") != schema["properties"]["schema"]["const"]:
        fail(f"Unexpected catalog schema: {catalog.get('schema')}")
    if not re.match(r"^\d+\.\d+\.\d+$", catalog.get("version", "")):
        fail("Invalid catalog semver")
    if not re.match(r"^\d{4}-\d{2}-\d{2}$", catalog.get("updated", "")):
        fail("Invalid catalog updated date")

    # 2. Source inventory checks
    src_ids = set()
    for src in catalog.get("source_inventory", []):
        sid = src.get("id", "")
        if not sid or sid in src_ids:
            fail(f"Duplicate or empty source_inventory id: {sid}")
        src_ids.add(sid)
        if not re.match(r"^https?://", src.get("url", "")):
            fail(f"Invalid source URL for {sid}")
        if src.get("local_path"):
            lp = REPO_ROOT / src["local_path"]
            if not lp.is_file():
                fail(f"Missing local_path in source_inventory: {src['local_path']}")
            if src.get("sha256"):
                actual_sha = hashlib.sha256(lp.read_bytes()).hexdigest()
                if actual_sha != src["sha256"]:
                    fail(f"SHA-256 mismatch for {src['local_path']}: expected {src['sha256']} got {actual_sha}")

    # 3. Techniques validation
    techniques = catalog.get("techniques", [])
    if len(techniques) < 6:
        fail("Expected at least 6 catalog techniques")

    seen_ids = set()
    seen_short_names = set()
    seen_param_ids_per_tech = set()
    scenes = []
    kernels = []

    for tech in techniques:
        tid = tech.get("id", "")
        if not re.match(r"^[a-z0-9-]+$", tid) or tid in seen_ids:
            fail(f"Duplicate or invalid technique id: {tid}")
        seen_ids.add(tid)

        sname = tech.get("short_name", "")
        if not (2 <= len(sname) <= 14) or sname in seen_short_names:
            fail(f"Invalid or duplicate short_name '{sname}' for {tid}")
        seen_short_names.add(sname)

        kind = tech.get("kind")
        if kind == "scene":
            scenes.append(tid)
        elif kind == "kernel":
            kernels.append(tid)
        else:
            fail(f"Unknown kind '{kind}' for {tid}")

        link = tech.get("vibes_deep_link", "")
        if not link.startswith("https://thevibesarepeople.com/"):
            fail(f"Invalid Vibes deep link for {tid}: {link}")

        seen_pids = set()
        for p in tech.get("parameters", []):
            pid = p.get("id", "")
            if not pid or pid in seen_pids:
                fail(f"Invalid or duplicate param id '{pid}' in {tid}")
            seen_pids.add(pid)
            seen_param_ids_per_tech.add((tid, pid))
            if p.get("type") != "int":
                fail(f"Unsupported param type in {tid}.{pid}")
            if not (p["min"] <= p["default"] <= p["max"]):
                fail(f"Out-of-bounds default in {tid}.{pid}: {p}")

        roles = tech.get("provenance_roles", {})
        for req_role in ("historical_contribution", "algorithm_reference", "implementation_author_license"):
            if not roles.get(req_role) or len(roles[req_role].strip()) < 5:
                fail(f"Missing provenance role '{req_role}' in {tid}")

        sources = tech.get("primary_sources", [])
        if not sources:
            fail(f"Missing primary_sources in {tid}")
        for s in sources:
            if not s.get("short_id") or not re.match(r"^https?://", s.get("url", "")):
                fail(f"Invalid primary source in {tid}: {s}")

        dev_status = tech.get("device_status", {})
        for req_dev in ("waveshare-rlcd-4.2", "feather"):
            st = dev_status.get(req_dev)
            if st not in ("proposed", "host_tested", "target_built", "physically_observed", "unsupported"):
                fail(f"Invalid device_status[{req_dev}] in {tid}: {st}")
            if st == "physically_observed":
                fail(f"False physically_observed claim for {tid} on {req_dev}")

        if not args.skip_path_checks:
            for rel in tech.get("runnable_example_paths", []):
                if not (REPO_ROOT / rel).exists():
                    fail(f"Missing runnable_example_path in {tid}: {rel}")
            for rel in tech.get("visual_example_paths", []):
                if not (REPO_ROOT / rel).exists():
                    fail(f"Missing visual_example_path in {tid}: {rel}")

    # 4. Devices matrix checks
    devs = devices_doc.get("devices", [])
    dev_ids = {d["id"] for d in devs}
    if dev_ids != EXPECTED_DEVICES:
        fail(f"Device catalog mismatch: missing={EXPECTED_DEVICES - dev_ids} extra={dev_ids - EXPECTED_DEVICES}")
    for d in devs:
        if not d.get("display", {}).get("dimensions_verified"):
            fail(f"Unverified dimensions for {d['id']}")
        if not (REPO_ROOT / d["guide"]).exists() or not (REPO_ROOT / d["hardware_ref"]).exists():
            fail(f"Missing guide or hardware_ref for {d['id']}")
        if d.get("vibes_app_status") == "physically_observed":
            fail(f"Device {d['id']} cannot claim physically_observed before hardware check")

    # 5. Privacy / host-path leak check across library/visual-techniques
    private_prefix = b"/" + b"Users/"
    for fp in LIB_DIR.rglob("*"):
        if fp.is_file() and private_prefix in fp.read_bytes():
            fail(f"Private host path leaked into {fp.relative_to(REPO_ROOT)}")

    # 6. Check deterministic metadata generation
    subprocess.run(
        [sys.executable, str(LIB_DIR / "tools/generate_metadata.py"), "--check"],
        check=True,
    )

    print(
        f"PASS catalog validation: {len(scenes)} scenes, {len(kernels)} kernels, "
        f"{len(devs)} verified device profiles, deterministic C++ metadata synced."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
