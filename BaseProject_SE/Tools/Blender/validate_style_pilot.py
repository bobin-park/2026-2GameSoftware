"""Inspect the saved pilot in Blender, including evaluated rig deformation."""

import json
from pathlib import Path

import bpy
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Art" / "Blender" / "StylePilot_v01"
bpy.ops.wm.open_mainfile(filepath=str(OUTPUT / "Forest_Tone_Pilots_v01.blend"))
scene = bpy.context.scene
report = {"checks": [], "assets": {}}


def check(label, valid):
    report["checks"].append({"name": label, "passed": bool(valid)})
    if not valid:
        raise RuntimeError("Pilot check failed: " + label)


for name in ("Pilot_Broadleaf", "Pilot_MossRock"):
    layer = bpy.context.view_layer.layer_collection.children[name]
    layer.exclude = False
    meshes = [obj for obj in bpy.data.collections[name].objects if obj.type == "MESH"]
    check(name + "_uv_color_sway", all(obj.data.uv_layers and "Color" in obj.data.color_attributes
                                       and "sway_weight" in obj.data.attributes for obj in meshes))
    check(name + "_materials", all(obj.data.materials for obj in meshes))
    tris = 0
    for obj in meshes:
        obj.data.calc_loop_triangles()
        tris += len(obj.data.loop_triangles)
    bottom = min((obj.matrix_world @ vertex.co).z for obj in meshes for vertex in obj.data.vertices)
    check(name + "_ground_origin", -.001 <= bottom <= .04)
    report["assets"][name] = {"mesh_objects": len(meshes), "source_triangles": tris,
                             "ground_min_z": round(bottom, 6)}

rig = bpy.data.objects["Broadleaf_Wind_Rig"]
check("tree_has_skeleton_action", len(rig.data.bones) == 2 and rig.animation_data.action is not None)
check("rock_is_static", all(obj.type != "ARMATURE" for obj in bpy.data.collections["Pilot_MossRock"].objects))
canopy = bpy.data.objects["Canopy_04"]


def evaluated_point(frame):
    scene.frame_set(frame)
    graph = bpy.context.evaluated_depsgraph_get()
    evaluated = canopy.evaluated_get(graph)
    mesh = evaluated.to_mesh()
    point = evaluated.matrix_world @ mesh.vertices[0].co
    evaluated.to_mesh_clear()
    return Vector(point)


start = evaluated_point(1)
peak = evaluated_point(31)
end = evaluated_point(121)
movement = (peak - start).length
report["wind_displacement"] = round(movement, 6)
check("wind_deforms_mesh", movement > .005)
check("wind_loop_closes", (end - start).length < .00001)
check("texture_files", len(list((OUTPUT / "Textures").glob("*.png"))) == 16)
textures = [image for image in bpy.data.images if image.name.endswith(("_BaseColor", "_Height", "_Roughness", "_NormalGL"))]
check("textures_packed", len(textures) == 16 and all(image.packed_file for image in textures))
check("renders_exist", all((OUTPUT / "Renders" / name).exists()
                           for name in ("01_day_quarterview.png", "02_vertex_color_approximation.png")))
report["scope"] = "Blender source/rig/artifact checks only; not game visual or performance validation"
(OUTPUT / "validation.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
print("STYLE_PILOT_VALIDATED", json.dumps(report))
