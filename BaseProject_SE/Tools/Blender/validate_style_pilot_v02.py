"""Blender source checks for the v02 quality revision; no game execution."""

import json
from pathlib import Path

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Art" / "Blender" / "StylePilot_v02"
bpy.ops.wm.open_mainfile(filepath=str(OUTPUT / "Forest_Tone_Pilots_v02.blend"))
scene = bpy.context.scene
report = {"checks": [], "assets": {}}


def check(label, valid):
    report["checks"].append({"name": label, "passed": bool(valid)})
    if not valid:
        (OUTPUT / "validation.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        raise RuntimeError("v02 validation failed: " + label)


for name in ("Pilot_v02_Broadleaf", "Pilot_v02_MossRock"):
    bpy.context.view_layer.layer_collection.children[name].exclude = False
    meshes = [obj for obj in bpy.data.collections[name].objects if obj.type == "MESH"]
    check(name + "_attributes", bool(meshes) and all(obj.data.uv_layers and obj.data.materials
          and "Color" in obj.data.color_attributes and "sway_weight" in obj.data.attributes for obj in meshes))
    check(name + "_finite_geometry", all(abs(c) < 20 for obj in meshes for v in obj.data.vertices for c in v.co))
    check(name + "_valid_sway", all(0 <= item.value <= 1 for obj in meshes
                                   for item in obj.data.attributes["sway_weight"].data))
    triangles = 0
    for obj in meshes:
        obj.data.calc_loop_triangles()
        triangles += len(obj.data.loop_triangles)
    ground = min((obj.matrix_world @ v.co).z for obj in meshes for v in obj.data.vertices)
    check(name + "_ground", -.01 <= ground <= .04)
    report["assets"][name] = {"source_triangles": triangles, "ground_min_z": round(ground, 6)}

leaves = [obj for obj in bpy.data.collections["Pilot_v02_Broadleaf"].objects
          if obj.name.startswith("LeafSpray_")]
check("leaf_sprays_count", len(leaves) == 9)
check("leaf_front_faces_up", all(poly.normal.z > 0 for obj in leaves for poly in obj.data.polygons))
rig = bpy.data.objects["Broadleaf_v02_Wind_Rig"]
check("wind_rig", len(rig.data.bones) == 11 and rig.animation_data.action is not None)
check("leaf_skinning", all(any(mod.type == "ARMATURE" and mod.object == rig for mod in obj.modifiers)
                          and len(obj.vertex_groups) >= 3 for obj in leaves))
check("static_rocks", all(obj.type != "ARMATURE" for obj in bpy.data.collections["Pilot_v02_MossRock"].objects))
conforming = True
for index in range(3):
    host = bpy.data.objects["Sculpted_Boulder_%02d" % index].data
    patch = bpy.data.objects["Soft_Moss_%02d" % index].data
    tree = BVHTree.FromPolygons([v.co for v in host.vertices], [list(p.vertices) for p in host.polygons])
    for vertex in patch.vertices:
        p = vertex.co
        hit, _, _, _ = tree.ray_cast(Vector((p.x, p.y, 2)), Vector((0, 0, -1)), 4)
        if hit is None or not .0035 <= p.z - hit.z <= .0045:
            conforming = False
            break
check("moss_follows_host_surface", conforming)


def vertices_at_frame(obj, frame):
    scene.frame_set(frame)
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    result = [v.co.copy() for v in mesh.vertices]
    evaluated.to_mesh_clear()
    return result


leaf = leaves[4]
start = vertices_at_frame(leaf, 1)
peak = vertices_at_frame(leaf, 31)
end = vertices_at_frame(leaf, 121)
movement = max((a - b).length for a, b in zip(start, peak))
closure = max((a - b).length for a, b in zip(start, end))
check("wind_deformation", movement > .005)
check("wind_loop_closed", closure < .00001)
report["wind"] = {"max_displacement": round(movement, 6), "loop_error": round(closure, 8)}
images = [image for image in bpy.data.images if image.name.endswith(("_BaseColor", "_Height", "_Roughness", "_NormalGL"))]
check("packed_1024_textures", len(images) == 16 and all(image.packed_file and tuple(image.size) == (1024, 1024)
                                                       for image in images))
check("png_texture_files", len(list((OUTPUT / "Textures").glob("*.png"))) == 16)
check("render_artifacts", all((OUTPUT / "Renders" / name).exists() for name in
                            ("01_day_quarterview.png", "02_vertex_color_approximation.png", "03_rock_detail.png")))
check("v01_preserved", (ROOT / "Art/Blender/StylePilot_v01/Forest_Tone_Pilots_v01.blend").exists())
report["scope"] = "Blender source, evaluated wind, textures and renders; game import/performance not tested"
(OUTPUT / "validation.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
print("STYLE_PILOT_V02_VALIDATED", json.dumps(report))
