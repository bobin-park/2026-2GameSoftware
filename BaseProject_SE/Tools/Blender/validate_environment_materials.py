"""Independent v2/PNG checks and Blender reimport previews, not game/FPS verification."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import sys

import bpy
import numpy as np
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[2]
RUNTIME = ROOT / "SimpleGame/Assets/Models/Environment_v2"
ART = ROOT / "Art/Blender/MaterialPilot_v03"
REPORT = {"checks": [], "assets": {}, "maps": {}, "game_render_verified": False,
          "performance_verified": False}


def check(name, value):
    REPORT["checks"].append({"name": name, "passed": bool(value)})
    if not value:
        raise RuntimeError("Material export check failed: " + name)


def checksum(payload):
    result = 14695981039346656037
    for byte in payload:
        result = ((result ^ byte) * 1099511628211) & 0xffffffffffffffff
    return result


def load_mesh(name, budget, layers):
    data = (RUNTIME / name).read_bytes()
    magic, version, stride, count, length, hash_value = struct.unpack_from("<8sIIIIQ", data)
    check(name + "_format", magic == b"SGMESH1\0" and version == 2 and stride == 68)
    check(name + "_length_budget", len(data) == 32 + length and length == count * 68 and
          0 < count <= budget * 3 and count % 3 == 0)
    check(name + "_checksum", checksum(data[32:]) == hash_value)
    rows = list(struct.iter_unpack("<17f", data[32:]))
    check(name + "_finite", all(math.isfinite(v) for row in rows for v in row))
    check(name + "_normal_tangent", all(abs(sum(v * v for v in row[3:6]) - 1) < .01 and
          abs(sum(v * v for v in row[12:15]) - 1) < .01 and
          abs(sum(row[3 + i] * row[12 + i] for i in range(3))) < .01 and row[15] in (-1, 1)
          for row in rows))
    check(name + "_uv", all(abs(v) <= 64 for row in rows for v in row[10:12]))
    check(name + "_layers", {int(row[16]) for row in rows} == set(layers) and
          all(rows[i][16] == rows[i + 1][16] == rows[i + 2][16] for i in range(0, count, 3)))
    old = ROOT / "SimpleGame/Assets/Models/Environment_v1" / name
    original = list(struct.iter_unpack("<10f", old.read_bytes()[32:]))
    check(name + "_approved_geometry_color_sway_unchanged", len(rows) == len(original) and
          all(row[:10] == previous for row, previous in zip(rows, original)))
    REPORT["assets"][name] = {"triangles": count // 3, "bytes": len(data),
                            "sha256": hashlib.sha256(data).hexdigest()}
    return rows


def load_maps():
    data = (RUNTIME / "material_settings.sgmat").read_bytes()
    header = struct.unpack_from("<8sIIIIQ", data)
    check("material_descriptor", header[:5] == (b"SGMAT1\0\0", 1, 1024, 4, 64) and len(data) == 96 and
          checksum(data[32:]) == header[5])
    for kind in ("bark", "leaf", "stone", "moss"):
        for suffix, non_color in (("color_rough", False), ("normal_height", True)):
            name = kind + "_" + suffix + ".png"
            path = RUNTIME / name
            raw = path.read_bytes()
            check(name + "_png_rgba", raw[:8] == b"\x89PNG\r\n\x1a\n" and raw[25] == 6)
            bitmap = bpy.data.images.load(str(path), check_existing=False)
            bitmap.alpha_mode = "CHANNEL_PACKED"
            bitmap.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
            check(name + "_size", tuple(bitmap.size) == (1024, 1024))
            pixels = np.empty(1024 * 1024 * 4, dtype=np.float32)
            bitmap.pixels.foreach_get(pixels)
            rgba = pixels.reshape(1024, 1024, 4)
            check(name + "_finite", np.isfinite(rgba).all() and rgba.min() >= 0 and rgba.max() <= 1)
            # Record lower-left raw channel data for an independent WIC/vertical-flip test.
            REPORT["maps"][name] = {"sha256": hashlib.sha256(raw).hexdigest(), "bytes": len(raw),
                                   "bottom_left": rgba[0, 0].tolist(),
                                   "alpha_min": float(rgba[:, :, 3].min()),
                                   "alpha_max": float(rgba[:, :, 3].max())}
            if non_color:
                normal = rgba[:, :, :3] * 2 - 1
                check(name + "_unit_normals_unpremultiplied", np.abs((normal ** 2).sum(axis=2) - 1).max() < .025)
                check(name + "_height_data", .01 < rgba[:, :, 3].min() < rgba[:, :, 3].max() < .99)
            else:
                check(name + "_roughness_data", .6 < rgba[:, :, 3].min() < 1)
                rgb = rgba[:, :, :3]
                decoded = np.where(rgb <= .04045, rgb / 12.92, ((rgb + .055) / 1.055) ** 2.4)
                mean = decoded.mean(axis=(0, 1), dtype=np.float64)
                REPORT["maps"][name]["linear_mean"] = mean.tolist()
                check(name + "_linear_neutral_palette", np.abs(mean - .5).max() < .004)
            bpy.data.images.remove(bitmap)


def linear(value):
    return value / 12.92 if value <= .04045 else ((value + .055) / 1.055) ** 2.4


def mesh(name, rows, location, scale, materials):
    data = bpy.data.meshes.new(name)
    data.from_pydata([(r[0], -r[2], r[1]) for r in rows], [],
                     [(i, i + 1, i + 2) for i in range(0, len(rows), 3)])
    data.update()
    for mat in materials:
        data.materials.append(mat)
    for i, polygon in enumerate(data.polygons):
        polygon.use_smooth = True
        polygon.material_index = int(rows[i * 3][16])
    data.normals_split_custom_set([(r[3], -r[5], r[4]) for r in rows])
    uv = data.uv_layers.new(name="UVMap")
    for item, row in zip(uv.data, rows):
        item.uv = row[10:12]
    color = data.color_attributes.new(name="Color", type="FLOAT_COLOR", domain="POINT")
    for item, row in zip(color.data, rows):
        item.color = (*(linear(v) for v in row[6:9]), 1)
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.location, obj.scale = location, (scale,) * 3


def render(tree, rock):
    bpy.ops.wm.open_mainfile(filepath=str(ART / "Forest_Materials_Emphasized_v03.blend"))
    materials = [next(mat for mat in bpy.data.materials if mat.get("runtime_layer") == i) for i in range(4)]
    check("authoring_material_graphs", all(mat.use_nodes and any(node.type == "NORMAL_MAP" for node in
          mat.node_tree.nodes) and any(node.type == "BUMP" for node in mat.node_tree.nodes) for mat in materials))
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    scene = bpy.context.scene
    for collection in list(scene.collection.children):
        scene.collection.children.unlink(collection)
    mesh("Runtime_Broadleaf_v2", tree, (-1, 0, 0), 2.6, materials)
    mesh("Runtime_MossRock_v2", rock, (1.2, -.15, 0), 1.8, materials)
    bpy.ops.mesh.primitive_plane_add(size=200)
    ground = bpy.context.object
    ground.location.z = -.004
    mat = bpy.data.materials.new("Preview_Ground_Not_Exported")
    mat.use_nodes = True
    mat.node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value = (.19, .23, .09, 1)
    mat.node_tree.nodes.get("Principled BSDF").inputs["Roughness"].default_value = .95
    ground.data.materials.append(mat)
    bpy.ops.object.camera_add(location=(7, -11, 8))
    camera = bpy.context.object
    camera.data.type, camera.data.ortho_scale = "ORTHO", 7.6
    scene.camera = camera
    bpy.ops.object.light_add(type="AREA", location=(-3, -4, 8))
    bpy.context.object.data.energy = 1000
    bpy.context.object.data.shape, bpy.context.object.data.size = "DISK", 5
    scene.world.use_nodes = True
    scene.world.node_tree.nodes.get("Background").inputs["Color"].default_value = (.55, .60, .50, 1)
    scene.world.node_tree.nodes.get("Background").inputs["Strength"].default_value = .6
    scene.render.engine = "CYCLES"
    scene.cycles.device, scene.cycles.samples = "CPU", 32
    scene.cycles.use_denoising = True
    scene.render.threads_mode, scene.render.threads = "FIXED", 8
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.frame_set(1)
    folder = ART / "Renders"
    folder.mkdir(parents=True, exist_ok=True)
    for name, eye, target, ortho, size in (
        ("01_materials_overview.png", (7, -11, 8), (0, 0, 1.2), 7.6, (1920, 1080)),
        ("02_bark_detail.png", (2, -5, 2.2), (-1, 0, .85), 1.7, (1280, 960)),
        ("03_rock_detail.png", (4, -5, 3.5), (1.2, -.15, .4), 2.5, (1280, 960)),
    ):
        camera.location = eye
        camera.rotation_euler = (Vector(target) - camera.location).to_track_quat("-Z", "Y").to_euler()
        camera.data.ortho_scale = ortho
        scene.render.resolution_x, scene.render.resolution_y = size
        scene.render.filepath = str(folder / name)
        bpy.ops.render.render(write_still=True)
    REPORT["preview_scope"] = "Blender reimport of exported v2 geometry/UV/normals with authored material graphs; not game shaders/FPS"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--render", action="store_true")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    ART.mkdir(parents=True, exist_ok=True)
    try:
        tree = load_mesh("broadleaf.sgmesh", 6000, (0, 1))
        rock = load_mesh("moss_rock.sgmesh", 3000, (2, 3))
        load_maps()
        if args.render:
            render(tree, rock)
    finally:
        (ART / "validation.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    print("ENVIRONMENT_MATERIALS_VALIDATED", json.dumps(REPORT))


if __name__ == "__main__":
    main()
