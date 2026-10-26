"""Read saved torch source and validate authoring setup, not game attachment."""
import json
import math
from pathlib import Path

import bpy

ROOT = Path(__file__).resolve().parents[2]
FOLDER = ROOT / "Art/Blender/Torch_v01"
bpy.ops.wm.open_mainfile(filepath=str(FOLDER / "Woodland_Handheld_Torch_v01.blend"))
scene = bpy.context.scene
scene.view_layers[0].layer_collection.children["Torch_FX_PREVIEW"].exclude = False
rig = bpy.data.objects["Torch_FX_Rig_PREVIEW"]
def pose(frame):
    scene.frame_set(frame)
    evaluated = rig.evaluated_get(bpy.context.evaluated_depsgraph_get())
    return [tuple(v for row in bone.matrix for v in row) for bone in evaluated.pose.bones]
start, peak, end = pose(1), pose(31), pose(121)
body = bpy.data.collections["Torch_Static_Handle_Head"]
meshes = [obj for obj in body.objects if obj.type == "MESH"]
checks = {
    "grip_anchor": abs(bpy.data.objects["Grip_Anchor"].location.z - .28) < 1e-5,
    "flame_anchor": abs(bpy.data.objects["Flame_Anchor"].location.z - 1.03) < 1e-5,
    "finite_meshes": all(math.isfinite(v) for obj in meshes for vertex in obj.data.vertices for v in vertex.co),
    "body_attributes": all(obj.data.uv_layers and "Color" in obj.data.color_attributes for obj in meshes),
    "seven_fx_bones": len(rig.data.bones) == 7,
    "loop_closes": max(abs(a - b) for pa, pb in zip(start, end) for a, b in zip(pa, pb)) < 1e-5,
    "motion_present": max(abs(a - b) for pa, pb in zip(start, peak) for a, b in zip(pa, pb)) > .01,
    "root_fixed": max(abs(a - b) for a, b in zip(start[0], peak[0])) < 1e-6,
    "packed_maps": all(img.packed_file for img in bpy.data.images if img.source == "FILE"),
    "two_renders": all((FOLDER / "Renders" / name).is_file() for name in
                       ("01_torch_comparison.png", "02_torch_night_detail.png")),
}
(FOLDER / "validation.json").write_text(json.dumps(checks, indent=2), encoding="utf-8")
if not all(checks.values()):
    raise RuntimeError(repr(checks))
print("PASS: torch saved source, anchors, packed maps, seven-bone loop and images; no game attachment test.")
