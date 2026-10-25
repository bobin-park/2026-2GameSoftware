"""Inspect the tree lineup and source wind rigs inside Blender."""

import json
from pathlib import Path

import bpy


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Art" / "Blender" / "Trees_v01"
bpy.ops.wm.open_mainfile(filepath=str(OUTPUT / "Woodland_Banana_Palm_v01.blend"))
scene = bpy.context.scene
report = {"checks": [], "assets": {}}


def check(name, valid):
    report["checks"].append({"name": name, "passed": bool(valid)})
    if not valid:
        (OUTPUT / "validation.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        raise RuntimeError("Tree collection check failed: " + name)


def evaluated_positions(obj, frame):
    scene.frame_set(frame)
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    result = [v.co.copy() for v in mesh.vertices]
    evaluated.to_mesh_clear()
    return result


for name, moving in (("Tree_Broadleaf", "LeafSpray_04"),
                     ("Tree_Banana", "Banana_Blade_04"),
                     ("Tree_Palm", "Palm_Frond_Leaflets_04")):
    bpy.context.view_layer.layer_collection.children[name].exclude = False
    collection = bpy.data.collections[name]
    meshes = [obj for obj in collection.objects if obj.type == "MESH"]
    rigs = [obj for obj in collection.objects if obj.type == "ARMATURE"]
    check(name + "_meshes_attributes", bool(meshes) and all(obj.data.uv_layers and obj.data.materials
          and "Color" in obj.data.color_attributes and "sway_weight" in obj.data.attributes for obj in meshes))
    check(name + "_rig_action", len(rigs) == 1 and rigs[0].animation_data.action is not None)
    check(name + "_skinning", all(any(mod.type == "ARMATURE" and mod.object == rigs[0]
                                     for mod in obj.modifiers) for obj in meshes))
    check(name + "_finite_geometry", all(abs(c) < 20 for obj in meshes for v in obj.data.vertices for c in v.co))
    check(name + "_normalized_weights", all(abs(sum(g.weight for g in v.groups) - 1) < .00001
                                             for obj in meshes for v in obj.data.vertices))
    bottom = min((obj.matrix_world @ v.co).z for obj in meshes for v in obj.data.vertices)
    check(name + "_ground_contact", -.001 <= bottom <= .02)
    obj = bpy.data.objects[moving]
    start = evaluated_positions(obj, 1)
    peak = evaluated_positions(obj, 31)
    end = evaluated_positions(obj, 121)
    movement = max((a - b).length for a, b in zip(start, peak))
    closure = max((a - b).length for a, b in zip(start, end))
    check(name + "_wind_moves", movement > .005)
    check(name + "_wind_loop", closure < .00001)
    triangles = 0
    for obj in meshes:
        obj.data.calc_loop_triangles()
        triangles += len(obj.data.loop_triangles)
    report["assets"][name] = {"source_triangles": triangles, "rig_bones": len(rigs[0].data.bones),
                             "ground_min_z": round(bottom, 6), "wind_displacement": round(movement, 6)}
textures = [image for image in bpy.data.images if image.name.endswith(("_BaseColor", "_Height", "_Roughness", "_NormalGL"))]
check("packed_maps", len(textures) == 8 and all(image.packed_file and tuple(image.size) == (1024, 1024)
                                               for image in textures))
check("three_species_render", (OUTPUT / "Renders/01_tree_collection.png").exists())
check("source_versions_preserved", all((ROOT / "Art/Blender" / name).is_dir()
                                        for name in ("StylePilot_v01", "StylePilot_v02")))
report["scope"] = "Blender source and rig checks only; game import and performance not tested"
(OUTPUT / "validation.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
print("TREE_COLLECTION_VALIDATED", json.dumps(report))
