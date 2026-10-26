"""Validate the saved refined fire source; no source/game changes."""
import hashlib
import json
import math
from pathlib import Path
import sys

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from refine_campfire_fire import static_hash

ROOT = Path(__file__).resolve().parents[2]
FOLDER = ROOT / "Art/Blender/Campfire_v02"
report = json.loads((FOLDER / "manifest.json").read_text(encoding="utf-8"))
bpy.ops.wm.open_mainfile(filepath=str(FOLDER / "Woodland_Campfire_Fire_v02.blend"))
scene = bpy.context.scene
scene.view_layers[0].layer_collection.children["Campfire_FX_Separate_PREVIEW"].exclude = False
rig = bpy.data.objects["Campfire_FX_Rig"]
def pose(frame):
    scene.frame_set(frame)
    evaluated = rig.evaluated_get(bpy.context.evaluated_depsgraph_get())
    return [tuple(value for row in bone.matrix for value in row) for bone in evaluated.pose.bones]
start, peak, end = pose(1), pose(31), pose(121)
fx = bpy.data.collections["Campfire_FX_Separate_PREVIEW"]
meshes = [obj for obj in fx.objects if obj.type == "MESH"]
source = ROOT / report["source"]
checks = {
    "original_v01_preserved": hashlib.sha256(source.read_bytes()).hexdigest() == report["source_sha256"],
    "static_geometry_colors_unchanged": static_hash() == report["static_geometry_color_hash"],
    "finite_fx_geometry": all(math.isfinite(value) for obj in meshes for v in obj.data.vertices for value in v.co),
    "ten_volume_flame_layers": len([obj for obj in meshes if obj.name.startswith(("Fire_v02_Outer_", "Fire_v02_Core_"))]) == 10,
    "thirteen_sparks": len([obj for obj in meshes if obj.name.startswith("Fire_v02_Spark_")]) == 13,
    "eleven_bone_rig": len(rig.data.bones) == 11,
    "loop_closes": max(abs(a - b) for pa, pb in zip(start, end) for a, b in zip(pa, pb)) < 1e-5,
    "motion_present": max(abs(a - b) for pa, pb in zip(start, peak) for a, b in zip(pa, pb)) > .01,
    "root_fixed": max(abs(a - b) for a, b in zip(start[0], peak[0])) < 1e-6,
    "maps_packed": all(img.packed_file for img in bpy.data.images if img.source == "FILE"),
    "renders_exist": all((FOLDER / "Renders" / name).is_file() for name in
                          ("01_refined_comparison.png", "02_refined_night.png")),
}
(FOLDER / "validation.json").write_text(json.dumps(checks, indent=2), encoding="utf-8")
if not all(checks.values()):
    raise RuntimeError(repr(checks))
print("PASS: refined fire saved source, preserved v01/static meshes, FX layering, rig and renders; no game test.")
