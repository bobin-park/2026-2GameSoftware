"""Read-only source inspection plus a validation report; no game or source mutation."""
import json
import math
from pathlib import Path

import bpy

ROOT = Path(__file__).resolve().parents[2]
FOLDER = ROOT / "Art/Blender/Campfire_v01"
bpy.ops.wm.open_mainfile(filepath=str(FOLDER / "Woodland_Campfire_v01.blend"))
scene = bpy.context.scene
for layer in scene.view_layers[0].layer_collection.children:
    layer.exclude = False
rig = bpy.data.objects["Campfire_FX_Rig"]
def pose(frame):
    scene.frame_set(frame)
    evaluated = rig.evaluated_get(bpy.context.evaluated_depsgraph_get())
    return [tuple(value for row in bone.matrix for value in row) for bone in evaluated.pose.bones]
start, peak, end = pose(1), pose(31), pose(121)
meshes = [obj for name in ("Campfire_Static_Stones_Logs", "Campfire_FX_Separate_PREVIEW")
          for obj in bpy.data.collections[name].objects if obj.type == "MESH"]
checks = {
    "source_reopens": True,
    "finite_geometry": all(math.isfinite(v) for obj in meshes for vertex in obj.data.vertices for v in vertex.co),
    "uv_color_sway": all(obj.data.uv_layers and "Color" in obj.data.color_attributes and
                         "sway_weight" in obj.data.attributes for obj in meshes),
    "maps_packed": all(img.packed_file for img in bpy.data.images if img.source == "FILE"),
    "nine_fx_bones": len(rig.data.bones) == 9,
    "four_second_loop": max(abs(a - b) for pa, pb in zip(start, end) for a, b in zip(pa, pb)) < 1e-5,
    "bone_motion": max(abs(a - b) for pa, pb in zip(start, peak) for a, b in zip(pa, pb)) > .01,
    "root_fixed": max(abs(a - b) for a, b in zip(start[0], peak[0])) < 1e-6,
    "two_renders": all((FOLDER / "Renders" / name).is_file() for name in
                       ("01_lit_unlit_comparison.png", "02_night_detail.png")),
}
(FOLDER / "validation.json").write_text(json.dumps(checks, indent=2), encoding="utf-8")
if not all(checks.values()):
    raise RuntimeError(repr(checks))
print("PASS: campfire saved source, packed maps, geometry and four-second FX rig loop; no engine import.")
