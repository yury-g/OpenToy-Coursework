#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Headless Blender helper: import STL with explicit unit scaling and export PNG / GLB.

Run with Blender CLI from the repository root, for example:
  blender --background --python tools/blender_mesh_export.py -- \
    --input hardware/sticks3/originals/StickS3.stl --unit mm \
    --png /tmp/sticks3.png --glb /tmp/sticks3.glb
"""
from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path

UNIT_SCALES = {
    "mm": 0.001,
    "cm": 0.01,
    "m": 1.0,
}


def validate_blender_args(
    input_path: Path,
    unit: str,
    png_path: Path | None,
    glb_path: Path | None,
) -> float:
    """Validate input STL path, declared source unit, and output targets."""
    if unit not in UNIT_SCALES:
        raise ValueError(f"Unsupported unit {unit!r}; choose from {sorted(UNIT_SCALES)}")
    inp = input_path.resolve()
    if not inp.is_file():
        raise FileNotFoundError(f"STL input does not exist: {input_path}")
    if inp.suffix.lower() != ".stl":
        raise ValueError(f"Expected an STL mesh (.stl), got {inp.suffix or '<no suffix>'}: {input_path}")
    if png_path is None and glb_path is None:
        raise ValueError("Specify at least one output: --png and/or --glb")
    for out in (png_path, glb_path):
        if out is not None and out.resolve() == inp:
            raise ValueError(f"Output path must not overwrite source file: {out}")
    scale = UNIT_SCALES[unit]
    if not math.isfinite(scale) or scale <= 0:
        raise ValueError(f"Invalid unit scale: {scale}")
    return scale


def _pick_render_engine(scene) -> str:
    available = {item.identifier for item in scene.render.bl_rna.properties["engine"].enum_items}
    for candidate in ("CYCLES", "BLENDER_EEVEE_NEXT", "BLENDER_EEVEE", "BLENDER_WORKBENCH"):
        if candidate in available:
            return candidate
    return next(iter(available))


def export_mesh(
    input_path: Path,
    scale: float,
    png_path: Path | None,
    glb_path: Path | None,
    meta_path: Path | None = None,
    res_x: int = 960,
    res_y: int = 720,
) -> dict:
    """Import STL into Blender, frame an orthographic view, and write PNG / GLB."""
    try:
        import bpy  # type: ignore
        from mathutils import Vector  # type: ignore
    except ImportError as exc:
        raise RuntimeError(
            "Blender Python module (bpy) is required. Run via `blender --background --python ...`."
        ) from exc

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.length_unit = "MILLIMETERS"

    bpy.ops.wm.stl_import(filepath=str(input_path.resolve()), global_scale=scale)
    objs = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    if not objs or sum(len(o.data.polygons) for o in objs) == 0:
        raise ValueError(f"Imported STL contains no polygons: {input_path}")

    mat = bpy.data.materials.new("NeutralCAD")
    mat.diffuse_color = (0.76, 0.79, 0.82, 1.0)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf is not None:
        bsdf.inputs["Base Color"].default_value = (0.76, 0.79, 0.82, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.42
        bsdf.inputs["Metallic"].default_value = 0.08
    for o in objs:
        o.data.materials.clear()
        o.data.materials.append(mat)

    corners = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
    bmin = Vector((min(c.x for c in corners), min(c.y for c in corners), min(c.z for c in corners)))
    bmax = Vector((max(c.x for c in corners), max(c.y for c in corners), max(c.z for c in corners)))
    center = (bmin + bmax) * 0.5
    extent = bmax - bmin
    span = max(extent.x, extent.y, extent.z, 0.005)

    def aim(obj, target):
        obj.rotation_euler = (target - obj.location).to_track_quat("-Z", "Y").to_euler()

    for name, offset, energy in (
        ("Key", Vector((-1.4, -1.6, 2.0)) * span, 220.0 * span * span),
        ("Fill", Vector((1.6, -0.8, 1.2)) * span, 110.0 * span * span),
        ("Rim", Vector((0.4, 1.8, 1.4)) * span, 140.0 * span * span),
    ):
        ldata = bpy.data.lights.new(name, "AREA")
        ldata.energy = max(energy, 0.25)
        ldata.size = span * 1.2
        lobj = bpy.data.objects.new(name, ldata)
        scene.collection.objects.link(lobj)
        lobj.location = center + offset
        aim(lobj, center)

    cam_data = bpy.data.cameras.new("OrthoCam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = span * 1.45
    cam_data.clip_start = span * 0.01
    cam_data.clip_end = span * 50.0
    cam_obj = bpy.data.objects.new("OrthoCam", cam_data)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj
    cam_obj.location = center + Vector((1.15, -1.35, 1.15)) * span
    aim(cam_obj, center)

    scene.world = bpy.data.worlds.new("Studio")
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    if bg is not None:
        bg.inputs["Color"].default_value = (0.11, 0.14, 0.17, 1.0)
        bg.inputs["Strength"].default_value = 0.9

    if glb_path is not None:
        glb_path.parent.mkdir(parents=True, exist_ok=True)
        bpy.ops.object.select_all(action="DESELECT")
        for o in objs:
            o.select_set(True)
        bpy.ops.export_scene.gltf(
            filepath=str(glb_path.resolve()),
            export_format="GLB",
            use_selection=True,
        )

    if png_path is not None:
        png_path.parent.mkdir(parents=True, exist_ok=True)
        engine = _pick_render_engine(scene)
        scene.render.engine = engine
        if engine == "CYCLES":
            scene.cycles.samples = 24
            scene.cycles.use_denoising = True
        scene.render.resolution_x = res_x
        scene.render.resolution_y = res_y
        scene.render.resolution_percentage = 100
        scene.render.image_settings.file_format = "PNG"
        scene.render.filepath = str(png_path.resolve())
        bpy.ops.render.render(write_still=True)

    meta = {
        "source_stl": input_path.name,
        "global_scale": scale,
        "bounds_m": {"min": [round(v, 6) for v in bmin], "max": [round(v, 6) for v in bmax]},
        "extent_mm": [round(v * 1000.0, 3) for v in extent],
        "triangles": sum(len(o.data.polygons) for o in objs),
        "png": str(png_path) if png_path else None,
        "glb": str(glb_path) if glb_path else None,
    }
    if meta_path is not None:
        meta_path.parent.mkdir(parents=True, exist_ok=True)
        meta_path.write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    for out in (png_path, glb_path, meta_path):
        if out is not None and (not out.is_file() or out.stat().st_size == 0):
            raise RuntimeError(f"Expected non-empty output artifact missing: {out}")
    return meta


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    if argv is None:
        raw = sys.argv[1:]
        argv = raw[raw.index("--") + 1 :] if "--" in raw else raw
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", required=True, type=Path, help="Input .stl mesh")
    parser.add_argument("--unit", default="mm", choices=sorted(UNIT_SCALES), help="Source coordinate unit")
    parser.add_argument("--png", type=Path, default=None, help="Output PNG preview path")
    parser.add_argument("--glb", type=Path, default=None, help="Output GLB mesh path")
    parser.add_argument("--meta", type=Path, default=None, help="Optional JSON metadata path")
    return parser.parse_args(argv)


def main() -> int:
    args = parse_args()
    try:
        scale = validate_blender_args(args.input, args.unit, args.png, args.glb)
        meta = export_mesh(args.input, scale, args.png, args.glb, args.meta)
    except (FileNotFoundError, ValueError, RuntimeError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
    print(json.dumps(meta, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
