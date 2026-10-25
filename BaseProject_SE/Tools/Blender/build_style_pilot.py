"""Build editable Blender tone pilots; run with Blender --background --python this_file.

No engine files are modified. Procedural construction and textures are original,
deterministic, and require only Blender's bundled Python/numpy.
"""

import argparse
import json
import math
from pathlib import Path
import random
import sys

import bpy
import numpy as np
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Art" / "Blender" / "StylePilot_v01"
RNG = random.Random(1026)
SIZE = 512


def srgb_linear(value):
    return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4


def linear_color(rgb):
    return tuple(srgb_linear(c) for c in rgb)


def image_file(name, rgb, non_color=False):
    image = bpy.data.images.new(name, width=SIZE, height=SIZE, alpha=False)
    if non_color:
        image.colorspace_settings.name = "Non-Color"
    rgba = np.ones((SIZE, SIZE, 4), dtype=np.float32)
    rgba[:, :, :3] = np.clip(rgb, 0.0, 1.0)
    image.pixels.foreach_set(rgba.ravel())
    image.filepath_raw = str(OUTPUT / "Textures" / (name + ".png"))
    image.file_format = "PNG"
    image.save()
    image.pack()
    return image


def texture_set(kind, base):
    y, x = np.mgrid[0:SIZE, 0:SIZE] / SIZE
    grain = np.random.default_rng(1026).normal(0, 0.002, (SIZE, SIZE))
    broad = np.sin(2 * math.pi * x * 3) * np.sin(2 * math.pi * y * 2)
    if kind == "Bark":
        wave = 2 * math.pi * (x * 13 + 0.09 * np.sin(y * 2 * math.pi))
        grooves = np.maximum(0, np.cos(wave)) ** 12
        height = 0.55 - 0.24 * grooves + 0.025 * broad
        variation = 1.02 - 0.16 * grooves + 0.035 * broad + grain
    elif kind == "Foliage":
        height = 0.48 + 0.025 * broad
        variation = 1.0 + 0.055 * broad + grain
    elif kind == "Moss":
        dots = np.sin(x * math.pi * 34) * np.sin(y * math.pi * 30)
        height = 0.50 + 0.025 * broad + 0.015 * dots
        variation = 1 + 0.055 * broad + 0.025 * dots + grain
    else:
        height = 0.50 + 0.045 * broad + 0.018 * np.cos(x * math.pi * 12 + y * math.pi * 6)
        variation = 1 + 0.055 * broad + grain
    rgb = np.array(base)[None, None, :] * variation[:, :, None]
    color_map = image_file(kind + "_BaseColor", rgb)
    height_map = image_file(kind + "_Height", np.repeat(height[:, :, None], 3, axis=2), True)
    roughness = np.clip(0.84 + broad * 0.025, 0, 1)
    roughness_map = image_file(kind + "_Roughness", np.repeat(roughness[:, :, None], 3, axis=2), True)
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 2.5
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 2.5
    normal = np.stack((-dx, -dy, np.ones_like(dx)), axis=2)
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    normal_map = image_file(kind + "_NormalGL", normal * 0.5 + 0.5, True)
    return color_map, height_map, roughness_map, normal_map


def material(name, rgb, textures=None):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*linear_color(rgb), 1)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = mat.diffuse_color
    bsdf.inputs["Roughness"].default_value = 0.85
    bsdf.inputs["Specular IOR Level"].default_value = 0.22
    if not textures:
        return mat
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    for index, (label, image) in enumerate(zip(("BaseColor", "Height", "Roughness", "NormalGL"), textures)):
        node = nodes.new("ShaderNodeTexImage")
        node.image = image
        node.label = label
        node.location = (-650, 220 - index * 210)
        if index == 0:
            # Multiply a shared neutral texture by each material's palette tint.
            tint = nodes.new("ShaderNodeMixRGB")
            tint.blend_type = "MULTIPLY"
            tint.inputs[0].default_value = 1.0
            tint.inputs[2].default_value = (*linear_color(rgb), 1)
            tint.location = (-300, 220)
            links.new(node.outputs["Color"], tint.inputs[1])
            links.new(tint.outputs[0], bsdf.inputs["Base Color"])
        elif index == 1:
            bump = nodes.new("ShaderNodeBump")
            bump.inputs["Strength"].default_value = 0.13
            bump.inputs["Distance"].default_value = 0.018
            bump.location = (-50, -120)
            links.new(node.outputs["Color"], bump.inputs["Height"])
        elif index == 2:
            links.new(node.outputs["Color"], bsdf.inputs["Roughness"])
        else:
            normal = nodes.new("ShaderNodeNormalMap")
            normal.inputs["Strength"].default_value = 0.40
            normal.location = (-300, -300)
            links.new(node.outputs["Color"], normal.inputs["Color"])
            links.new(normal.outputs["Normal"], bump.inputs["Normal"])
            links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def move_collection(obj, collection):
    for parent in list(obj.users_collection):
        parent.objects.unlink(obj)
    collection.objects.link(obj)


def finish_mesh(obj, mat, collection, sway=0.0):
    obj.data.materials.append(mat)
    move_collection(obj, collection)
    obj["sway_weight"] = sway
    obj["export_asset"] = collection.name
    # Color is stored in linear space, matching Blender material tint. Runtime
    # transfer/gamma must be explicitly agreed in the next pipeline milestone.
    color = obj.data.color_attributes.new(name="Color", type="FLOAT_COLOR", domain="CORNER")
    for item in color.data:
        item.color = mat.diffuse_color
    weights = obj.data.attributes.new("sway_weight", "FLOAT", "POINT")
    for item in weights.data:
        item.value = sway
    return obj


def tube(name, points, radii, mat, collection, sides=10):
    vertices, faces, uv = [], [], []
    for j, (point, radius) in enumerate(zip(points, radii)):
        for i in range(sides + 1):
            angle = 2 * math.pi * i / sides
            vertices.append((point[0] + math.cos(angle) * radius,
                             point[1] + math.sin(angle) * radius, point[2]))
            uv.append((i / sides, j / (len(points) - 1)))
    for j in range(len(points) - 1):
        for i in range(sides):
            a = j * (sides + 1) + i
            faces.append((a, a + 1, a + sides + 2, a + sides + 1))
    faces.extend((tuple(reversed(range(sides))),
                  tuple((len(points) - 1) * (sides + 1) + i for i in range(sides))))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    layer = mesh.uv_layers.new(name="UVMap")
    for face in mesh.polygons:
        face.use_smooth = len(face.vertices) == 4
        for loop in face.loop_indices:
            layer.data[loop].uv = uv[mesh.loops[loop].vertex_index]
    return finish_mesh(obj, mat, collection)


def blob(name, center, scale, mat, collection, subdivision=2, irregular=0.07, sway=0):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=subdivision, radius=1, location=center)
    obj = bpy.context.object
    obj.name = name
    for vertex in obj.data.vertices:
        p = vertex.co
        noise = 1 + irregular * (math.sin(p.x * 4 + p.z * 3) + 0.45 * math.cos(p.y * 5 - p.z * 4))
        p *= noise
        p.x *= scale[0]
        p.y *= scale[1]
        p.z *= scale[2]
    for poly in obj.data.polygons:
        poly.use_smooth = True
    # Sphere mapping is explicit and editable, including seam correction.
    layer = obj.data.uv_layers.new(name="UVMap")
    for face in obj.data.polygons:
        coords = []
        for loop in face.loop_indices:
            p = obj.data.vertices[obj.data.loops[loop].vertex_index].co
            n = Vector((p.x / scale[0], p.y / scale[1], p.z / scale[2])).normalized()
            coords.append((math.atan2(n.y, n.x) / (2 * math.pi) + 0.5,
                           math.asin(max(-1, min(1, n.z))) / math.pi + 0.5))
        seam = max(c[0] for c in coords) - min(c[0] for c in coords) > 0.5
        for loop, (u, v) in zip(face.loop_indices, coords):
            layer.data[loop].uv = (u + (1 if seam and u < 0.5 else 0), v)
    return finish_mesh(obj, mat, collection, sway)


def leaf(name, start, end, width, mat, collection):
    start, end = Vector(start), Vector(end)
    along = end - start
    across = Vector((-along.y, along.x, 0)).normalized() * width
    mid = start.lerp(end, 0.48)
    vertices = [start, mid + across, end, mid - across, mid + Vector((0, 0, 0.06))]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)])
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    layer = mesh.uv_layers.new(name="UVMap")
    coords = [(0.5, 0), (0, 0.5), (0.5, 1), (1, 0.5), (0.5, 0.5)]
    for loop in mesh.loops:
        layer.data[loop.index].uv = coords[loop.vertex_index]
    solid = obj.modifiers.new("Leaf thickness", "SOLIDIFY")
    solid.thickness = 0.012
    return finish_mesh(obj, mat, collection, 1)


def tree(collection, mats):
    tube("Trunk_Curved", [(0, 0, 0), (-0.03, 0, .42), (.03, .01, .95),
                           (.13, .01, 1.5), (.10, .02, 2.05)],
         [.22, .17, .13, .10, .04], mats["bark"], collection, 12)
    for i in range(6):
        angle = i * math.tau / 6 + .25
        x, y = math.cos(angle), math.sin(angle)
        tube("Root_%02d" % i, [(x * .42, y * .38, .025), (x * .24, y * .22, .12), (0, 0, .42)],
             [.045, .09, .12], mats["bark"], collection, 7)
    branches = [(-.62, -.10, 1.85), (.70, .08, 1.98), (.06, .54, 2.14), (-.30, -.53, 2.15)]
    for i, tip in enumerate(branches):
        obj = tube("Branch_%02d" % i, [(.04, 0, 1.0 + i * .10),
                                      (tip[0] * .55, tip[1] * .55, 1.60 + i * .05), tip],
                   [.105, .065, .018], mats["bark"], collection, 8)
        obj["sway_weight"] = .15
    clumps = [((-.64, -.06, 2.03), (.66, .59, .50), 0),
              ((.63, .05, 2.12), (.68, .56, .53), 1),
              ((.04, .46, 2.32), (.64, .60, .56), 2),
              ((-.13, -.43, 2.36), (.69, .57, .51), 1),
              ((.16, .06, 2.66), (.65, .56, .49), 2),
              ((-.48, .35, 2.40), (.54, .50, .43), 0),
              ((.57, -.35, 2.45), (.50, .47, .43), 1)]
    for i, (center, scale, shade) in enumerate(clumps):
        blob("Canopy_%02d" % i, center, scale, mats["leaf%d" % shade], collection,
             subdivision=2, irregular=.07, sway=.75)
    # A few broad leaves break up the silhouette without dense micro-detail.
    for i in range(14):
        a = i * 2.39996
        p = (math.cos(a) * 1.02, math.sin(a) * .83, 2.13 + (i % 4) * .16)
        q = (p[0] * 1.20, p[1] * 1.20, p[2] - .17)
        leaf("EdgeLeaf_%02d" % i, p, q, .10, mats["leaf%d" % (i % 3)], collection)

    rig_data = bpy.data.armatures.new("Broadleaf_Wind_Skeleton")
    rig = bpy.data.objects.new("Broadleaf_Wind_Rig", rig_data)
    collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    root = rig_data.edit_bones.new("root")
    root.head, root.tail = (0, 0, 0), (0, 0, 1.05)
    crown = rig_data.edit_bones.new("crown")
    crown.head, crown.tail = (0, 0, 1.05), (.10, 0, 2.7)
    crown.parent = root
    bpy.ops.object.mode_set(mode="OBJECT")
    rig.show_in_front = True
    for obj in list(collection.objects):
        if obj.type != "MESH":
            continue
        group_root = obj.vertex_groups.new(name="root")
        group_crown = obj.vertex_groups.new(name="crown")
        for v in obj.data.vertices:
            z = (obj.matrix_world @ v.co).z
            weight = max(0, min(1, (z - .8) / 1.1))
            group_root.add([v.index], 1 - weight, "REPLACE")
            group_crown.add([v.index], weight, "REPLACE")
        mod = obj.modifiers.new("Wind skin", "ARMATURE")
        mod.object = rig
    bone = rig.pose.bones["crown"]
    bone.rotation_mode = "XYZ"
    for frame, angle in [(1, 0), (31, .028), (61, 0), (91, -.028), (121, 0)]:
        bone.rotation_euler = (.010 * math.sin(frame * math.pi / 60), angle, 0)
        bone.keyframe_insert("rotation_euler", frame=frame, group="crown")
    rig.animation_data.action.name = "Broadleaf_Wind_Loop_4s"
    rig["animation_note"] = "Current runtime vertex format does not carry skinning; Blender wind preview only."
    bpy.ops.object.select_all(action="DESELECT")


def rocks(collection, mats):
    shapes = [((0, .03, .43), (.72, .58, .62)),
              ((.57, -.13, .24), (.43, .40, .34)),
              ((-.47, -.20, .18), (.32, .30, .26))]
    for i, (center, scale) in enumerate(shapes):
        rock = blob("Boulder_%02d" % i, center, scale, mats["stone"], collection, irregular=.12)
        for v in rock.data.vertices:
            v.co.z = max(v.co.z, -center[2] + .025)
        rock.data.update()
        cap_vertices, cap_faces = [], []
        for face in rock.data.polygons:
            # Select patches of top-facing stone, not a floating moss ellipsoid.
            if face.normal.z < .38 or face.center.x + .5 * face.center.y > .24:
                continue
            ids = []
            for index in face.vertices:
                v = rock.data.vertices[index]
                ids.append(len(cap_vertices))
                cap_vertices.append(v.co + v.normal * .012)
            cap_faces.append(ids)
        mesh = bpy.data.meshes.new("MossCap_%02d" % i)
        mesh.from_pydata(cap_vertices, [], cap_faces)
        mesh.update()
        obj = bpy.data.objects.new(mesh.name, mesh)
        collection.objects.link(obj)
        obj.location = center
        layer = mesh.uv_layers.new(name="UVMap")
        for loop in mesh.loops:
            p = mesh.vertices[loop.vertex_index].co
            layer.data[loop.index].uv = (.5 + p.x * .5, .5 + p.y * .5)
        for poly in mesh.polygons:
            poly.use_smooth = True
        finish_mesh(obj, mats["moss"], collection)


def area_light(name, location, power, color, size):
    data = bpy.data.lights.new(name, "AREA")
    data.energy, data.color, data.shape, data.size = power, color, "DISK", size
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = location
    obj.rotation_euler = (Vector((0, 0, .8)) - obj.location).to_track_quat("-Z", "Y").to_euler()
    return obj


def build(render=True):
    OUTPUT.mkdir(parents=True, exist_ok=True)
    (OUTPUT / "Textures").mkdir(exist_ok=True)
    (OUTPUT / "Renders").mkdir(exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 40
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 1400, 1000
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 1, 120
    scene.view_settings.view_transform = "Standard"
    scene.world = bpy.data.worlds.new("Warm neutral studio")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.50, .54, .57, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = .45
    maps = {kind: texture_set(kind, (1, 1, 1)) for kind in ("Bark", "Foliage", "Stone", "Moss")}
    mats = {
        "bark": material("Warm walnut bark", (.46, .30, .17), maps["Bark"]),
        "leaf0": material("Olive shade", (.37, .45, .24), maps["Foliage"]),
        "leaf1": material("Sage middle", (.49, .56, .29), maps["Foliage"]),
        "leaf2": material("Sunlit olive", (.59, .63, .34), maps["Foliage"]),
        "stone": material("Warm grey stone", (.60, .59, .53), maps["Stone"]),
        "moss": material("Soft moss", (.46, .51, .27), maps["Moss"]),
    }
    trees = bpy.data.collections.new("Pilot_Broadleaf")
    stones = bpy.data.collections.new("Pilot_MossRock")
    stage = bpy.data.collections.new("Preview_Stage_NOT_EXPORT")
    for collection in (trees, stones, stage):
        scene.collection.children.link(collection)
    tree(trees, mats)
    rocks(stones, mats)
    # Offset collection instances only. Source meshes retain ground-centered local origins.
    trees.hide_render = stones.hide_render = True
    for name, collection, location in [("Tree_display", trees, (-1.15, 0, 0)),
                                        ("Rock_display", stones, (1.55, -.35, 0))]:
        obj = bpy.data.objects.new(name, None)
        obj.instance_type, obj.instance_collection = "COLLECTION", collection
        stage.objects.link(obj)
        obj.location = location
    # hide_render on a collection also hides its instances, so exclude source
    # collections from the active view layer instead; collection instances still render.
    trees.hide_render = stones.hide_render = False
    layer = bpy.context.view_layer.layer_collection
    layer.children[trees.name].exclude = True
    layer.children[stones.name].exclude = True
    bpy.ops.mesh.primitive_cylinder_add(vertices=64, radius=1, depth=.12, location=(.1, 0, -.07))
    ground = bpy.context.object
    ground.name = "Preview terrain plinth"
    ground.scale = (3.6, 2.1, 1)
    move_collection(ground, stage)
    ground.data.materials.append(material("Quiet earth sage", (.56, .59, .40)))
    bevel = ground.modifiers.new("Soft earth edge", "BEVEL")
    bevel.width, bevel.segments = .07, 3
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -.16))
    floor = bpy.context.object
    floor.name = "Studio backdrop"
    floor.data.materials.append(material("Parchment background", (.82, .79, .68)))
    move_collection(floor, stage)
    area_light("Soft afternoon key", (-3, -4, 7), 650, (1.0, .88, .72), 5)
    area_light("Cool sky fill", (5, 1, 6), 350, (.78, .86, 1), 5)
    data = bpy.data.cameras.new("Game matched quarter view")
    camera = bpy.data.objects.new(data.name, data)
    scene.collection.objects.link(camera)
    target = Vector((0, 0, 1.15))
    # Blender (x,y,z) -> game (x,z,-y), so (+X,+Y,+Z) game view is (+X,-Y,+Z) here.
    camera.location = target + Vector((8, -8, 8))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    data.type, data.ortho_scale = "ORTHO", 7.4
    scene.camera = camera
    scene.frame_set(1)
    scene["pipeline_stage"] = "01 tone pilot; not engine runtime validation"
    scene["coordinates"] = "Blender Z up; next exporter maps (x,y,z) -> (x,z,-y), positive determinant"
    scene["wind_note"] = "4 second crown bone loop. Rock is intentionally static."
    source = OUTPUT / "Forest_Tone_Pilots_v01.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(source))
    if render:
        scene.render.filepath = str(OUTPUT / "Renders" / "01_day_quarterview.png")
        bpy.ops.render.render(write_still=True)
        # Untextured vertex-color approximation, no claim of engine-identical shading.
        links_to_restore = []
        for mat in mats.values():
            bsdf = mat.node_tree.nodes.get("Principled BSDF")
            for socket in (bsdf.inputs["Base Color"], bsdf.inputs["Normal"]):
                for link in list(socket.links):
                    links_to_restore.append((mat, link.from_socket, link.to_socket))
                    mat.node_tree.links.remove(link)
        scene.render.filepath = str(OUTPUT / "Renders" / "02_vertex_color_approximation.png")
        bpy.ops.render.render(write_still=True)
        for mat, from_socket, to_socket in links_to_restore:
            mat.node_tree.links.new(from_socket, to_socket)
    manifest = {
        "stage": "01_tone_pilot",
        "blender": bpy.app.version_string,
        "seed": 1026,
        "source": source.name,
        "meshes": {collection.name: sum(len(o.data.polygons) for o in collection.objects if o.type == "MESH")
                   for collection in (trees, stones)},
        "texture_sets": list(maps),
        "texture_size": SIZE,
        "maps": ["BaseColor (neutral shared modulation + material tint)", "Height", "Roughness", "NormalGL"],
        "rig": {"bones": ["root", "crown"], "action": "Broadleaf_Wind_Loop_4s", "fps": 30,
                "loop_frames": [1, 121], "display_range": [1, 120]},
        "runtime_status": "not exported or connected; no GPU skinning/normal map support added",
    }
    (OUTPUT / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print("STYLE_PILOT_COMPLETE", source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--no-render", action="store_true")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    build(not args.no_render)
