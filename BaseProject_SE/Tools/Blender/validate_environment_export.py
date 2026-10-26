"""Independently read runtime files and optionally render their vertex-color geometry in Blender.

The preview is a reimport check, not an OpenGL game screenshot or an FPS measurement.
"""

import argparse
import json
import math
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[2]
INPUT = ROOT / "SimpleGame/Assets/Models/Environment_v1"
OUTPUT = ROOT / "Art/Blender/RuntimeImport_v01"
REPORT = {"checks": [], "assets": {}, "game_render_verified": False, "performance_verified": False}


def check(name, condition):
    REPORT["checks"].append({"name": name, "passed": bool(condition)})
    if not condition:
        raise RuntimeError("Environment export check failed: " + name)


def load(name, budget, tree):
    data = (INPUT / name).read_bytes()
    check(name + "_header", len(data) >= 32)
    magic, version, stride, count, length, expected = struct.unpack_from("<8sIIIIQ", data)
    check(name + "_format", magic == b"SGMESH1\0" and version == 1 and stride == 40)
    check(name + "_capacity", 0 < count <= 90000 and count % 3 == 0 and count <= budget * 3)
    check(name + "_length", len(data) == 32 + length and length == count * stride)
    payload = data[32:]
    checksum = 14695981039346656037
    for byte in payload:
        checksum = ((checksum ^ byte) * 1099511628211) & 0xffffffffffffffff
    check(name + "_checksum", checksum == expected)
    rows = list(struct.iter_unpack("<10f", payload))
    check(name + "_finite", all(math.isfinite(value) for row in rows for value in row))
    check(name + "_normal", all(abs(sum(v * v for v in row[3:6]) - 1) <= .01 for row in rows))
    check(name + "_colors_sway", all(0 <= value <= 1 for row in rows for value in row[6:]))
    minimum = [min(row[i] for row in rows) for i in range(3)]
    maximum = [max(row[i] for row in rows) for i in range(3)]
    check(name + "_ground_bounds", abs(minimum[1]) <= 1e-6 and max(abs(v) for row in rows for v in row[:3]) <= 2)
    check(name + "_wind", all(row[9] == 0 for row in rows if row[1] < .01) and
          (max(row[9] for row in rows) > .9 if tree else max(row[9] for row in rows) == 0))
    REPORT["assets"][name] = {"triangles": count // 3, "bytes": len(data), "minimum": minimum, "maximum": maximum}
    return rows


def linear(value):
    return value / 12.92 if value <= .04045 else ((value + .055) / 1.055) ** 2.4


def add_mesh(name, rows, location, scale):
    mesh = bpy.data.meshes.new(name)
    # Inverse of the export rotation, determinant +1. Reuse normals, not just the positions.
    positions = [(row[0], -row[2], row[1]) for row in rows]
    faces = [(i, i + 1, i + 2) for i in range(0, len(rows), 3)]
    mesh.from_pydata(positions, [], faces)
    mesh.update()
    for polygon in mesh.polygons:
        polygon.use_smooth = True
    mesh.normals_split_custom_set([(row[3], -row[5], row[4]) for row in rows])
    attribute = mesh.color_attributes.new(name="Color", type="FLOAT_COLOR", domain="POINT")
    for item, row in zip(attribute.data, rows):
        item.color = (*(linear(value) for value in row[6:9]), 1)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = location
    obj.scale = (scale,) * 3
    mat = bpy.data.materials.new(name + "_VertexColor_Only")
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    color = nodes.new("ShaderNodeVertexColor")
    color.layer_name = "Color"
    bsdf = nodes.get("Principled BSDF")
    links.new(color.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = .9
    bsdf.inputs["Specular IOR Level"].default_value = .12
    mesh.materials.append(mat)


def render(tree, rock):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    add_mesh("Runtime_Broadleaf", tree, (-1.0, 0, 0), 2.6)
    add_mesh("Runtime_MossRock", rock, (1.2, -.15, 0), 1.8)
    bpy.ops.mesh.primitive_plane_add(size=200)
    ground = bpy.context.object
    material = bpy.data.materials.new("Preview_Ground_Not_Exported")
    material.use_nodes = True
    material.node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value = (.19, .23, .09, 1)
    material.node_tree.nodes.get("Principled BSDF").inputs["Roughness"].default_value = .95
    ground.data.materials.append(material)
    ground.location.z = -.004
    bpy.ops.object.camera_add(location=(7, -11, 8))
    camera = bpy.context.object
    camera.rotation_euler = (Vector((0, 0, 1.2)) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 7.6
    scene = bpy.context.scene
    scene.camera = camera
    bpy.ops.object.light_add(type="AREA", location=(-3, -4, 8))
    bpy.context.object.data.energy = 1000
    bpy.context.object.data.shape = "DISK"
    bpy.context.object.data.size = 5
    scene.world.use_nodes = True
    background = scene.world.node_tree.nodes.get("Background")
    background.inputs["Color"].default_value = (.55, .60, .50, 1)
    background.inputs["Strength"].default_value = .6
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 8
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = str(OUTPUT / "Renders/01_exported_mesh_check.png")
    (OUTPUT / "Renders").mkdir(parents=True, exist_ok=True)
    bpy.ops.render.render(write_still=True)
    REPORT["preview"] = "Renders/01_exported_mesh_check.png"
    REPORT["preview_scope"] = "Blender reimport of runtime triangles/normals/vertex colors; no game render, maps or skinning"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--render", action="store_true")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    OUTPUT.mkdir(parents=True, exist_ok=True)
    try:
        tree = load("broadleaf.sgmesh", 6000, True)
        rock = load("moss_rock.sgmesh", 3000, False)
        if args.render:
            render(tree, rock)
    finally:
        (OUTPUT / "validation.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    print("ENVIRONMENT_EXPORT_VALIDATED", json.dumps(REPORT))


if __name__ == "__main__":
    main()
