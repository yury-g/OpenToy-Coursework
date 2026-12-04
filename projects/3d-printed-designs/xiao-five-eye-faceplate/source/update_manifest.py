#!/usr/bin/env python3
"""Refresh or check the R1 artifact hashes after the documented generation steps."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    target = root / "verification/sha256.json"
    files = {}
    for path in sorted(root.rglob("*")):
        if not path.is_file() or path == target or "__pycache__" in path.parts or path.name == ".DS_Store":
            continue
        data = path.read_bytes()
        files[path.relative_to(root).as_posix()] = {"sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)}
    if args.check:
        saved = json.loads(target.read_text())
        if saved["files"] != files or saved["file_count"] != len(files):
            raise SystemExit("Artifact manifest differs; regenerate after reviewing the changed files.")
        print(f"Manifest check passed: {len(files)} files")
        return
    record = {"project": "xiao-five-eye-faceplate", "part_revision": "R1",
              "generated_at_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "file_count": len(files), "files": files}
    target.write_text(json.dumps(record, indent=2) + "\n")
    print(f"Updated {target.name}: {len(files)} files")


if __name__ == "__main__":
    main()
