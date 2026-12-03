#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Deterministically generate C++14 offline catalog metadata from library/visual-techniques/catalog.json."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path

LIB_DIR = Path(__file__).resolve().parents[1]
REPO_ROOT = LIB_DIR.parents[1]
DEFAULT_CATALOG = LIB_DIR / "catalog.json"
DEFAULT_OUT = REPO_ROOT / "projects/vibes/engine/VibesCatalogGenerated.h"


def c_str(text: str) -> str:
    escaped = (
        text.replace("\\", "\\\\")
        .replace('"', '\\"')
        .replace("\n", "\\n")
        .replace("\r", "")
    )
    return f'"{escaped}"'


def render_header(catalog: dict, catalog_sha256: str) -> str:
    techniques = catalog["techniques"]
    scenes = [t for t in techniques if t["kind"] == "scene"]
    kernels = [t for t in techniques if t["kind"] == "kernel"]

    lines: list[str] = [
        "// SPDX-License-Identifier: MIT",
        "// GENERATED FILE — DO NOT EDIT BY HAND.",
        "// Source: library/visual-techniques/catalog.json",
        f"// Catalog SHA-256: {catalog_sha256}",
        "// Generator: library/visual-techniques/tools/generate_metadata.py",
        "#pragma once",
        "",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        "namespace vibes_app {",
        "namespace catalog {",
        "",
        f"constexpr char kCatalogSchema[] = {c_str(catalog['schema'])};",
        f"constexpr char kCatalogVersion[] = {c_str(catalog['version'])};",
        f"constexpr char kCatalogUpdated[] = {c_str(catalog['updated'])};",
        f"constexpr char kCatalogSha256[] = {c_str(catalog_sha256)};",
        f"constexpr size_t kSceneCount = {len(scenes)};",
        f"constexpr size_t kKernelCount = {len(kernels)};",
        f"constexpr size_t kTotalTechniqueCount = {len(techniques)};",
        "constexpr size_t kMaxParams = 3;",
        "constexpr size_t kMaxSources = 4;",
        "",
        "struct ParamMeta {",
        "  const char* id;",
        "  const char* label;",
        "  int minVal;",
        "  int maxVal;",
        "  int defaultVal;",
        "};",
        "",
        "struct SourceMeta {",
        "  const char* shortId;",
        "  const char* title;",
        "  const char* url;",
        "  const char* role;",
        "};",
        "",
        "struct TechniqueMeta {",
        "  const char* id;",
        "  const char* name;",
        "  const char* shortName;",
        "  const char* family;",
        "  const char* mechanism;",
        "  const char* teachingNote;",
        "  const char* vibesLink;",
        "  const char* histCredit;",
        "  const char* algoRef;",
        "  const char* implLicense;",
        "  const char* browserStatus;",
        "  const char* rlcdStatus;",
        "  const char* featherStatus;",
        "  bool isGalleryScene;",
        "  uint8_t galleryEffectIndex;",
        "  uint8_t paramCount;",
        "  ParamMeta params[kMaxParams];",
        "  uint8_t sourceCount;",
        "  SourceMeta sources[kMaxSources];",
        "};",
        "",
        "struct KernelMeta {",
        "  const char* id;",
        "  const char* name;",
        "  const char* shortName;",
        "  const char* mechanism;",
        "  const char* teachingNote;",
        "  const char* vibesLink;",
        "  const char* histCredit;",
        "  const char* algoRef;",
        "  const char* implLicense;",
        "  uint8_t sourceCount;",
        "  SourceMeta sources[kMaxSources];",
        "};",
        "",
        "inline const TechniqueMeta* scenes() {",
        f"  static const TechniqueMeta kScenes[{len(scenes)}] = {{",
    ]

    gallery_order = ["ocean", "plasma", "noise", "rain", "stars", "spiral", "life", "waveform"]

    for t in scenes:
        is_gallery = t["id"] in gallery_order
        gallery_idx = gallery_order.index(t["id"]) if is_gallery else 255
        params = t["parameters"][:3]
        sources = t["primary_sources"][:4]
        lines.append("      {")
        lines.append(f"          {c_str(t['id'])},")
        lines.append(f"          {c_str(t['name'])},")
        lines.append(f"          {c_str(t['short_name'])},")
        lines.append(f"          {c_str(t['family'])},")
        lines.append(f"          {c_str(t['mechanism'])},")
        lines.append(f"          {c_str(t['teaching_approximation'])},")
        lines.append(f"          {c_str(t['vibes_deep_link'])},")
        lines.append(f"          {c_str(t['provenance_roles']['historical_contribution'])},")
        lines.append(f"          {c_str(t['provenance_roles']['algorithm_reference'])},")
        lines.append(f"          {c_str(t['provenance_roles']['implementation_author_license'])},")
        lines.append(f"          {c_str(t['browser_status'])},")
        lines.append(f"          {c_str(t['device_status']['waveshare-rlcd-4.2'])},")
        lines.append(f"          {c_str(t['device_status']['feather'])},")
        lines.append(f"          {'true' if is_gallery else 'false'},")
        lines.append(f"          {gallery_idx},")
        lines.append(f"          {len(params)},")
        lines.append("          {")
        for idx in range(3):
            if idx < len(params):
                p = params[idx]
                lines.append(
                    f"              {{{c_str(p['id'])}, {c_str(p['label'])}, {p['min']}, {p['max']}, {p['default']}}},"
                )
            else:
                lines.append('              {"", "", 0, 0, 0},')
        lines.append("          },")
        lines.append(f"          {len(sources)},")
        lines.append("          {")
        for idx in range(4):
            if idx < len(sources):
                s = sources[idx]
                lines.append(
                    f"              {{{c_str(s['short_id'])}, {c_str(s['title'])}, {c_str(s['url'])}, {c_str(s['role'])}}},"
                )
            else:
                lines.append('              {"", "", "", ""},')
        lines.append("          },")
        lines.append("      },")

    lines.extend([
        "  };",
        "  return kScenes;",
        "}",
        "",
        "inline const KernelMeta* kernels() {",
        f"  static const KernelMeta kKernels[{len(kernels)}] = {{",
    ])

    for k in kernels:
        sources = k["primary_sources"][:4]
        lines.append("      {")
        lines.append(f"          {c_str(k['id'])},")
        lines.append(f"          {c_str(k['name'])},")
        lines.append(f"          {c_str(k['short_name'])},")
        lines.append(f"          {c_str(k['mechanism'])},")
        lines.append(f"          {c_str(k['teaching_approximation'])},")
        lines.append(f"          {c_str(k['vibes_deep_link'])},")
        lines.append(f"          {c_str(k['provenance_roles']['historical_contribution'])},")
        lines.append(f"          {c_str(k['provenance_roles']['algorithm_reference'])},")
        lines.append(f"          {c_str(k['provenance_roles']['implementation_author_license'])},")
        lines.append(f"          {len(sources)},")
        lines.append("          {")
        for idx in range(4):
            if idx < len(sources):
                s = sources[idx]
                lines.append(
                    f"              {{{c_str(s['short_id'])}, {c_str(s['title'])}, {c_str(s['url'])}, {c_str(s['role'])}}},"
                )
            else:
                lines.append('              {"", "", "", ""},')
        lines.append("          },")
        lines.append("      },")

    lines.extend([
        "  };",
        "  return kKernels;",
        "}",
        "",
        "inline const TechniqueMeta& sceneMeta(size_t idx) {",
        "  return scenes()[(idx < kSceneCount) ? idx : 0];",
        "}",
        "",
        "inline const KernelMeta& kernelMeta(size_t idx) {",
        "  return kernels()[(idx < kKernelCount) ? idx : 0];",
        "}",
        "",
        "}  // namespace catalog",
        "}  // namespace vibes_app",
        "",
    ])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--catalog", type=Path, default=DEFAULT_CATALOG)
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    raw = args.catalog.read_bytes()
    catalog = json.loads(raw.decode("utf-8"))
    sha = hashlib.sha256(raw).hexdigest()
    rendered = render_header(catalog, sha)

    if args.check:
        if not args.out.is_file():
            raise SystemExit(f"Missing generated header: {args.out}")
        current = args.out.read_text(encoding="utf-8")
        if current != rendered:
            raise SystemExit(f"Stale generated header {args.out}; rerun generate_metadata.py")
        print(f"PASS generated metadata matches {args.catalog.name} ({sha[:12]})")
        return 0

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(rendered, encoding="utf-8")
    print(f"Generated {args.out.relative_to(REPO_ROOT)} ({len(rendered)} bytes, sha256={sha[:12]})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
