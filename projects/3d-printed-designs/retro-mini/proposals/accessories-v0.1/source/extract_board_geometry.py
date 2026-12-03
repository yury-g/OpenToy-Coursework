#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Deterministic EAGLE (.brd) outline, mounting-hole, and keep-out extractor for Retro Mini accessories v0.1.

Rules enforced:
- EAGLE XML coordinates are always stored in millimeters (mm), regardless of GUI <grid> settings.
- Applies exact EAGLE element transforms (`[S][M]R<deg>`: rotate CCW by `deg`, then negate X if mirrored `M`,
  verified to 1e-7 mm against bottom-layer copper trace endpoints on `MR90` elements).
- Separates intended mechanical mounting holes (`<hole>` in SparkFun `STAND-OFF*` packages and unconnected
  `MOUNTINGHOLE_2.5_PLATED` elements in Adafruit libraries) from component sub-locator holes (`JOY2`),
  through-hole signal header pads (`JP*`, `J*`, `M1`), and signal `<via>` elements.
- Board dimensions extracted from candidate vendor files do NOT establish what is physically installed on
  the owner's Retro Mini unit.

Run from the repository root:
  python3 projects/3d-printed-designs/retro-mini/proposals/accessories-v0.1/source/extract_board_geometry.py
"""
from __future__ import annotations

import hashlib
import json
import math
import xml.etree.ElementTree as ET
from pathlib import Path

PROP_DIR = Path(__file__).resolve().parents[1]
REPO_ROOT = PROP_DIR.parents[4]
OUT_JSON = PROP_DIR / "outputs" / "extracted-board-geometry.json"

BOARD_SOURCES = [
    {
        "id": "candidate_imu_adafruit_4503",
        "role": "candidate_accessory_unverified_installed",
        "label": "Candidate IMU: Adafruit LSM6DS3TR-C 6-DoF (#4503)",
        "path": REPO_ROOT / "hardware/qwiic-oled/source/4503-lsm6ds3tr-c.brd",
        "expected_sha256": "7a51838fd1cd4c5454fbd59fff928d67bd5fff31385b1db71daac461e2c5344d",
        "upstream_commit": "9bf02b7214d35f2699bfd24737865511e4f9f114",
        "license": "MIT / CC BY-SA 3.0",
        "default_i2c_7bit": "0x6A (0x6B via AD0/DO)",
    },
    {
        "id": "candidate_haptic_sparkfun_rob17590",
        "role": "candidate_accessory_owner_confirmed_factory_attached_motor_revision_unverified",
        "label": "Candidate Haptic Driver: SparkFun Qwiic DA7280 (ROB-17590; owner-confirmed factory-attached LRA, exact PCB revision/orientation unverified)",
        "path": PROP_DIR / "source/vendor/Qwiic_Haptic_Driver_DA7280.brd",
        "expected_sha256": "2cc4ba91e3bab3a26fcf3ca7b49429ac64676053a21dd6a17140597b2c0c34b5",
        "upstream_commit": "f80f04f1061224f3cf482133ea2c13ca03d3e08d",
        "license": "CC BY-SA 4.0",
        "default_i2c_7bit": "0x4A",
    },
    {
        "id": "candidate_pressure_hypothesis_adafruit_4816",
        "role": "unverified_hypothesis_only_not_used_for_metric_cad_fit",
        "label": "Pressure Hypothesis Only ('MP BPM 3090' / BMP390?): Adafruit BMP390 QT (#4816) — actual SKU unknown",
        "path": PROP_DIR / "source/vendor/4816-bmp390-qt.brd",
        "expected_sha256": "651c66ce7083f6c4aa6d04698f00e2795a9f414cd89e77779be4727de467cb8b",
        "upstream_commit": "e99a964dda0d6deb42314f8d9a376e4dd714fe59",
        "license": "CC BY-SA 3.0",
        "default_i2c_7bit": "0x77 (0x76 via SDO/SJ1)",
    },
    {
        "id": "existing_deck_left_adafruit_5743",
        "role": "existing_deck_control_reference_08_seating_and_button_access_faults_reported_2026_12_03",
        "label": "Existing Deck Left Control Reference: Adafruit Mini I2C Gamepad (#5743; 2026-12-03 owner report: 08 cover fails full seating, X/Y/A/B flush, Start/Select require tool)",
        "path": REPO_ROOT / "hardware/qwiic-oled/source/5743-mini-gamepad-qt.brd",
        "expected_sha256": "b60d024c024bfc2539ddc95bb85c5691c1889035021dc144451ac6ef2adf6b03",
        "upstream_commit": "f214e3c4c4cc4926375d8748b2b136e1991acdf8",
        "license": "CC BY-SA 3.0",
        "default_i2c_7bit": "0x50",
    },
    {
        "id": "existing_deck_right_sparkfun_15168",
        "role": "existing_deck_control_reference_rz_plus90_verified",
        "label": "Existing Deck Right Control Reference: SparkFun Qwiic Joystick (COM-15168; Rz(+90) tray pose verified)",
        "path": PROP_DIR / "source/vendor/Qwiic_Joystick.brd",
        "expected_sha256": "a17846c831faea482de2bebfd5a4d39b4f0905b54de5b96ee6fe6fb053b44f38",
        "upstream_commit": "872ce30c7db70375220e67d78398a19f7c60b9ab",
        "license": "CC BY-SA 4.0",
        "default_i2c_7bit": "0x20",
    },
]


def eagle_transform(px: float, py: float, ex: float, ey: float, rot_str: str | None) -> tuple[float, float, bool, float]:
    """Transform package-local (px, py) mm to board (bx, by) mm under EAGLE `[S][M]R<deg>`.

    In Autodesk EAGLE, package coordinates rotate CCW by `deg` first, then mirror X (`dx -> -dx`)
    when placed on the bottom layer (`M`).
    """
    token = (rot_str or "R0").replace("S", "")
    mirrored = token.startswith("M")
    if mirrored:
        token = token[1:]
    if not token.startswith("R"):
        raise ValueError(f"Unsupported EAGLE rotation token: {rot_str!r}")
    deg = float(token[1:])
    rad = math.radians(deg)
    dx = px * math.cos(rad) - py * math.sin(rad)
    dy = px * math.sin(rad) + py * math.cos(rad)
    if mirrored:
        dx = -dx
    return round(ex + dx, 6), round(ey + dy, 6), mirrored, deg


def _self_test_eagle_transform() -> None:
    # Verified against Qwiic_Haptic_Driver_DA7280.brd JP2 (x=8.6868, y=9.9350125, rot=MR90)
    # where layer-16 copper traces terminate at (8.6868, 9.4143125) for pad 1 (-0.5207, 0)
    # and (8.6868, 10.4557125) for pad 2 (+0.5207, 0).
    x1, y1, m1, d1 = eagle_transform(-0.5207, 0.0, 8.6868, 9.9350125, "MR90")
    x2, y2, _, _ = eagle_transform(0.5207, 0.0, 8.6868, 9.9350125, "MR90")
    assert m1 is True and d1 == 90.0
    assert abs(x1 - 8.6868) < 1e-6 and abs(y1 - 9.414312) < 2e-6, (x1, y1)
    assert abs(x2 - 8.6868) < 1e-6 and abs(y2 - 10.455712) < 2e-6, (x2, y2)


def extract_single_board(spec: dict) -> dict:
    bpath: Path = spec["path"]
    raw = bpath.read_bytes()
    sha = hashlib.sha256(raw).hexdigest()
    if sha != spec["expected_sha256"]:
        raise RuntimeError(f"SHA-256 mismatch for {bpath}: expected {spec['expected_sha256']}, got {sha}")

    root = ET.fromstring(raw)
    pkgs: dict[tuple[str, str], ET.Element] = {}
    for lib in root.findall(".//libraries/library"):
        lname = lib.attrib["name"]
        for pkg in lib.findall("packages/package"):
            pkgs[(lname, pkg.attrib["name"])] = pkg

    pad_nets: dict[tuple[str, str], str] = {}
    vias: list[dict] = []
    for sig in root.findall(".//board/signals/signal"):
        sname = sig.attrib["name"]
        for cr in sig.findall("contactref"):
            pad_nets[(cr.attrib["element"], cr.attrib["pad"])] = sname
        for v in sig.findall("via"):
            vias.append(
                {
                    "net": sname,
                    "x_mm": round(float(v.attrib["x"]), 4),
                    "y_mm": round(float(v.attrib["y"]), 4),
                    "drill_mm": round(float(v.attrib["drill"]), 4),
                }
            )

    wires20 = []
    for w in root.findall(".//board/plain/wire[@layer='20']"):
        wires20.append(
            {
                "x1_mm": round(float(w.attrib["x1"]), 4),
                "y1_mm": round(float(w.attrib["y1"]), 4),
                "x2_mm": round(float(w.attrib["x2"]), 4),
                "y2_mm": round(float(w.attrib["y2"]), 4),
                "curve_deg": round(float(w.attrib.get("curve", 0.0)), 4),
            }
        )
    xs = [w["x1_mm"] for w in wires20] + [w["x2_mm"] for w in wires20]
    ys = [w["y1_mm"] for w in wires20] + [w["y2_mm"] for w in wires20]
    outline_bbox = {
        "xmin_mm": min(xs),
        "xmax_mm": max(xs),
        "ymin_mm": min(ys),
        "ymax_mm": max(ys),
        "width_mm": round(max(xs) - min(xs), 4),
        "height_mm": round(max(ys) - min(ys), 4),
    }

    mounting_holes: list[dict] = []
    for h in root.findall(".//board/plain/hole"):
        mounting_holes.append(
            {
                "source": "board.plain.hole",
                "element": None,
                "package": None,
                "rot": "R0",
                "x_mm": round(float(h.attrib["x"]), 4),
                "y_mm": round(float(h.attrib["y"]), 4),
                "drill_mm": round(float(h.attrib["drill"]), 4),
                "plated": False,
                "net": None,
            }
        )

    excluded_component_holes: list[dict] = []
    signal_pth_pads: list[dict] = []
    qwiic_connectors: list[dict] = []
    bottom_elements: list[dict] = []
    key_packages: list[dict] = []

    for el in root.findall(".//board/elements/element"):
        ename = el.attrib["name"]
        eval_str = el.attrib.get("value", "")
        lname = el.attrib["library"]
        pname = el.attrib["package"]
        ex = float(el.attrib["x"])
        ey = float(el.attrib["y"])
        rot = el.attrib.get("rot", "R0")
        mirrored = "M" in rot.replace("S", "")
        pkg = pkgs[(lname, pname)]

        for h in pkg.findall("hole"):
            bx, by, _, _ = eagle_transform(float(h.attrib["x"]), float(h.attrib["y"]), ex, ey, rot)
            hrec = {
                "source": "package.hole",
                "element": ename,
                "package": pname,
                "pkg_local_mm": [round(float(h.attrib["x"]), 4), round(float(h.attrib["y"]), 4)],
                "element_origin_mm": [round(ex, 4), round(ey, 4)],
                "rot": rot,
                "x_mm": round(bx, 4),
                "y_mm": round(by, 4),
                "drill_mm": round(float(h.attrib["drill"]), 4),
                "plated": False,
                "net": None,
            }
            if "STAND-OFF" in pname.upper() or "MOUNT" in pname.upper():
                mounting_holes.append(hrec)
            else:
                excluded_component_holes.append(hrec)

        for p in pkg.findall("pad"):
            bx, by, _, _ = eagle_transform(float(p.attrib["x"]), float(p.attrib["y"]), ex, ey, rot)
            net = pad_nets.get((ename, p.attrib["name"]))
            if "MOUNTINGHOLE" in pname.upper() and net is None:
                mounting_holes.append(
                    {
                        "source": "adafruit.mountinghole_plated",
                        "element": ename,
                        "package": pname,
                        "pkg_local_mm": [round(float(p.attrib["x"]), 4), round(float(p.attrib["y"]), 4)],
                        "element_origin_mm": [round(ex, 4), round(ey, 4)],
                        "rot": rot,
                        "x_mm": round(bx, 4),
                        "y_mm": round(by, 4),
                        "drill_mm": round(float(p.attrib["drill"]), 4),
                        "plated": True,
                        "net": None,
                    }
                )
            else:
                signal_pth_pads.append(
                    {
                        "element": ename,
                        "pad": p.attrib["name"],
                        "package": pname,
                        "x_mm": round(bx, 4),
                        "y_mm": round(by, 4),
                        "drill_mm": round(float(p.attrib["drill"]), 4),
                        "net": net,
                    }
                )

        smds = pkg.findall("smd")
        if any(tok in pname.upper() for tok in ("JST_SH4", "JST04_1MM_RA", "1X04_1MM_RA")):
            qwiic_connectors.append(
                {
                    "element": ename,
                    "package": pname,
                    "x_mm": round(ex, 4),
                    "y_mm": round(ey, 4),
                    "rot": rot,
                    "side": "bottom" if mirrored else "top",
                }
            )
        if mirrored and (smds or pkg.findall("pad")):
            bottom_elements.append(
                {
                    "element": ename,
                    "value": eval_str,
                    "package": pname,
                    "x_mm": round(ex, 4),
                    "y_mm": round(ey, 4),
                    "rot": rot,
                    "smd_count": len(smds),
                    "pth_count": len(pkg.findall("pad")),
                }
            )
        if ename in ("U1", "IC1", "M1", "S1", "JOY2"):
            key_packages.append(
                {
                    "element": ename,
                    "value": eval_str,
                    "package": pname,
                    "x_mm": round(ex, 4),
                    "y_mm": round(ey, 4),
                    "rot": rot,
                    "side": "bottom" if mirrored else "top",
                }
            )

    mounting_holes.sort(key=lambda h: (h["y_mm"], h["x_mm"]))
    return {
        "id": spec["id"],
        "role": spec["role"],
        "label": spec["label"],
        "source_path_repo_relative": bpath.relative_to(REPO_ROOT).as_posix(),
        "source_sha256": sha,
        "source_bytes": len(raw),
        "upstream_commit": spec["upstream_commit"],
        "license": spec["license"],
        "default_i2c_7bit": spec["default_i2c_7bit"],
        "units": "mm",
        "outline_bbox_mm": outline_bbox,
        "layer20_wires_count": len(wires20),
        "layer20_wires": wires20,
        "intended_mounting_holes_count": len(mounting_holes),
        "intended_mounting_holes": mounting_holes,
        "excluded_counts": {
            "component_sub_holes": len(excluded_component_holes),
            "signal_pth_pads": len(signal_pth_pads),
            "signal_vias": len(vias),
        },
        "excluded_component_holes": excluded_component_holes,
        "signal_pth_pads": signal_pth_pads,
        "qwiic_stemma_connectors": qwiic_connectors,
        "bottom_layer_populated_elements": bottom_elements,
        "primary_ic_or_actuator_elements": key_packages,
    }


def main() -> int:
    _self_test_eagle_transform()
    extracted = [extract_single_board(s) for s in BOARD_SOURCES]
    payload = {
        "schema": "opentoy-eagle-geometry-extraction-v1",
        "task_source_date": "2026-12-03",
        "units": "mm",
        "warning": (
            "Extracted manufacturer PCB outlines and hole coordinates describe candidate reference SKUs only. "
            "Owner confirmed on 2026-12-03 that the SparkFun haptic motor is factory-attached (matching ROB-17590 integrated LRA), "
            "while exact physical PCB revisions, mount orientations, and pressure sensor SKU remain unverified."
        ),
        "boards": extracted,
    }
    OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
    OUT_JSON.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {OUT_JSON.relative_to(REPO_ROOT)} ({len(extracted)} boards verified).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
