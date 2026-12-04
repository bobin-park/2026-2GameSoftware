"""Render the title meadow using the meshes shipped with the game."""
import math
from pathlib import Path
import random
import struct
import sys

import bpy
from mathutils import Vector
import numpy as np


ASSETS = Path(__file__).resolve().parents[2] / "SimpleGame/Assets"
RANDOM = random.Random(1064)
PLACEMENTS = []


def material(name, color, emission=False):
    result = bpy.data.materials.new(name)
    result.diffuse_color = (*color, 1)
    result.use_nodes = True
    if emission:
        nodes = result.node_tree.nodes
        light = nodes.new("ShaderNodeEmission")
        light.inputs["Color"].default_value = (*color, 1)
        result.node_tree.links.new(light.outputs[0], nodes.get("Material Output").inputs["Surface"])
    return result


def mesh_object(name, points, faces, surface):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    mesh.materials.append(surface)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def import_model(path, surface):
    data = (ASSETS / "Models" / f"{path}.sgmesh").read_bytes()
    magic, _, stride, count, length, _ = struct.unpack_from("<8sIIIIQ", data)
    assert magic == b"SGMESH1\0" and count % 3 == 0 and length == len(data) - 32
    rows = np.frombuffer(data, dtype="<f4", offset=32).reshape(count, stride // 4)
    points = rows[:, [0, 2, 1]].copy()
    points[:, 1] *= -1
    points[:, 2] -= points[:, 2].min()
    mesh = bpy.data.meshes.new(path)
    mesh.from_pydata(points.tolist(), [], [(i, i + 1, i + 2) for i in range(0, count, 3)])
    mesh.materials.append(surface)
    pigment = mesh.color_attributes.new(name="Pigment", type="BYTE_COLOR", domain="CORNER")
    colors = np.ones((count, 4), dtype=np.float32)
    colors[:, :3] = np.clip(rows[:, 6:9], 0, 1)
    pigment.data.foreach_set("color_srgb", colors.ravel())
    return mesh


def ground_height(x, y):
    height = .26 * math.cos(.28 * x + y * .14) + .12 * math.sin(y * .42 + x * .29)
    for cx, cy, sx, sy, rise in [
        (-12, 15, 8, 8, 1.4), (14, 17, 9, 11, 1.8), (-20, 40, 17, 10, 4.0),
        (10, 45, 14, 12, 4.3), (32, 58, 19, 11, 5.0), (-7, 68, 26, 13, 5.9),
    ]:
        height += rise * math.exp(-((x - cx) / sx) ** 2 - ((y - cy) / sy) ** 2)
    return height


def place(name, mesh, x, y, scale, angle=0):
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.location = (x, y, ground_height(x, y))
    obj.scale = (scale,) * 3
    obj.rotation_euler.z = angle
    PLACEMENTS.append((name, obj))


def export_cloud(obj, path):
    decimate = obj.modifiers.new("Game mesh", "DECIMATE")
    decimate.ratio = min(1, 1800 / len(obj.data.polygons))
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    mesh.calc_loop_triangles()
    bottom = min(v.co.z for v in mesh.vertices)
    top = max(v.co.z for v in mesh.vertices)
    center_x = (min(v.co.x for v in mesh.vertices) + max(v.co.x for v in mesh.vertices)) * .5
    normalization = 2.0
    payload = bytearray()
    for triangle in mesh.loop_triangles:
        for index in triangle.vertices:
            vertex = mesh.vertices[index]
            x, y, z = vertex.co
            nx, ny, nz = vertex.normal
            t = math.sqrt((z - bottom) / (top - bottom))
            color = (.69 + .30 * t, .79 + .20 * t, .94 + .06 * t)
            payload += struct.pack("<10f", (x - center_x) / normalization,
                                   (z - bottom) / normalization, -y / normalization,
                                   nx, nz, -ny, *color, 0)
    checksum = 14695981039346656037
    for byte in payload:
        checksum = ((checksum ^ byte) * 1099511628211) & 0xffffffffffffffff
    path.write_bytes(struct.pack("<8sIIIIQ", b"SGMESH1\0", 1, 40, len(payload) // 40,
                                 len(payload), checksum) + payload)
    x, y, z = obj.location
    scale = obj.scale.x
    evaluated.to_mesh_clear()
    return (x + center_x * scale, z + bottom * scale, -y, scale * normalization, 0)


def cloud(name, center, scale, surface, puffs, seed):
    # Fuse the main lobes and smaller billows into a closed, gently uneven surface.
    rng = random.Random(seed)
    lobes = list(puffs)
    for x, y, z, sx, sy, sz in puffs:
        for _ in range(3):
            angle = rng.uniform(-.70, math.pi + .50)
            r = rng.uniform(.25, .44)
            lobes.append((x + sx * .81 * math.cos(angle), y - sy * rng.uniform(.2, .65),
                          z + sz * .79 * math.sin(angle), r * rng.uniform(.93, 1.28), r, r * .92))
    objects = []
    for x, y, z, sx, sy, sz in lobes:
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, location=(x, y, z))
        obj = bpy.context.object
        obj.scale = (sx, sy, sz)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        objects.append(obj)
    for obj in objects:
        obj.select_set(True)
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = name
    obj.data.remesh_voxel_size = .033
    bpy.ops.object.voxel_remesh()
    smoothing = obj.modifiers.new(name="Rounded cloud transitions", type="SMOOTH")
    smoothing.factor = 1.18
    smoothing.iterations = 14
    bpy.ops.object.modifier_apply(modifier=smoothing.name)
    texture = bpy.data.textures.new(name + " billow variation", type="CLOUDS")
    texture.noise_scale = .32
    texture.noise_depth = 1
    displacement = obj.modifiers.new(name="Soft lobe irregularity", type="DISPLACE")
    displacement.texture = texture
    displacement.texture_coords = "LOCAL"
    displacement.strength = .14
    bpy.ops.object.modifier_apply(modifier=displacement.name)
    bpy.ops.object.shade_smooth()
    obj.data.materials.append(surface)
    obj.location += Vector(center)
    obj.scale = (scale,) * 3
    return obj


bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 36
scene.cycles.use_denoising = True
scene.render.resolution_x = 1600
scene.render.resolution_y = 1000
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGB"
scene.view_settings.view_transform = "Standard"

world = bpy.data.worlds.new("Meadow daylight")
world.use_nodes = True
world.node_tree.nodes["Background"].inputs["Color"].default_value = (.62, .78, 1, 1)
world.node_tree.nodes["Background"].inputs["Strength"].default_value = .45
scene.world = world
bpy.ops.object.light_add(type="SUN", rotation=(.50, -.55, -.42))
bpy.context.object.data.energy = 1.8
bpy.context.object.data.angle = .16
bpy.context.object.data.color = (1, .91, .77)

plant_surface = material("Game asset pigment", (.35, .55, .20))
nodes = plant_surface.node_tree.nodes
color = nodes.new("ShaderNodeVertexColor")
color.layer_name = "Pigment"
shader = nodes.get("Principled BSDF")
shader.inputs["Roughness"].default_value = .78
plant_surface.node_tree.links.new(color.outputs["Color"], shader.inputs["Base Color"])
models = {name: import_model(path, plant_surface) for name, path in {
    "wood": "Environment_v2/broadleaf", "palm": "Environment_v2/palm", "banana": "Environment_v2/banana",
    "grass": "Gatherables_v1/plant-fiber", "mushroom": "Gatherables_v1/mushroom",
    "flower": "Environment_v1/night-flower",
}.items()}

meadow = material("Short meadow grass", (.235, .42, .077))
ground_nodes = meadow.node_tree.nodes
noise = ground_nodes.new("ShaderNodeTexNoise")
noise.inputs["Scale"].default_value = 3.8
ramp = ground_nodes.new("ShaderNodeValToRGB")
ramp.color_ramp.elements[0].color = (.12, .26, .037, 1)
ramp.color_ramp.elements[1].color = (.33, .51, .096, 1)
meadow.node_tree.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
position = ground_nodes.new("ShaderNodeNewGeometry")
axis = ground_nodes.new("ShaderNodeSeparateXYZ")
haze_range = ground_nodes.new("ShaderNodeMapRange")
haze_range.inputs["From Min"].default_value = 15
haze_range.inputs["From Max"].default_value = 81
haze_range.inputs["To Max"].default_value = .84
haze = ground_nodes.new("ShaderNodeMixRGB")
haze.inputs[2].default_value = (.23, .43, .41, 1)
surface = ground_nodes.get("Principled BSDF")
meadow.node_tree.links.new(position.outputs["Position"], noise.inputs["Vector"])
meadow.node_tree.links.new(position.outputs["Position"], axis.inputs[0])
meadow.node_tree.links.new(axis.outputs["Y"], haze_range.inputs["Value"])
meadow.node_tree.links.new(haze_range.outputs[0], haze.inputs[0])
meadow.node_tree.links.new(ramp.outputs["Color"], haze.inputs[1])
meadow.node_tree.links.new(haze.outputs[0], surface.inputs["Base Color"])
width = 145
points = [(x, y, ground_height(x, y)) for y in range(-55, 95) for x in range(-72, 73)]
faces = [(i, i + 1, i + width + 1, i + width) for i in range(width * 149) if i % width < width - 1]
terrain = mesh_object("Rolling meadow", points, faces, meadow)
terrain.data.polygons.foreach_set("use_smooth", np.ones(len(faces), dtype=bool))

sky = material("Sky gradient", (.35, .65, .77), True)
sky_nodes = sky.node_tree.nodes
geometry = sky_nodes.new("ShaderNodeNewGeometry")
split = sky_nodes.new("ShaderNodeSeparateXYZ")
gradient = sky_nodes.new("ShaderNodeMapRange")
gradient.inputs["From Min"].default_value = -3
gradient.inputs["From Max"].default_value = 7
palette = sky_nodes.new("ShaderNodeValToRGB")
palette.color_ramp.elements[0].color = (.59, .85, .84, 1)
palette.color_ramp.elements[1].color = (.16, .51, .74, 1)
sky.node_tree.links.new(geometry.outputs["Position"], split.inputs[0])
sky.node_tree.links.new(split.outputs["Z"], gradient.inputs["Value"])
sky.node_tree.links.new(gradient.outputs[0], palette.inputs["Fac"])
sky.node_tree.links.new(palette.outputs["Color"], next(node for node in sky_nodes if node.type == "EMISSION").inputs[0])
mesh_object("Sky", [(-110, 105, -35), (110, 105, -35), (110, 105, 30), (-110, 105, 30)], [(0, 1, 2, 3)], sky)

cloud_white = material("Cloud daylight", (.81, .87, .96))
cloud_nodes = cloud_white.node_tree.nodes
cloud_links = cloud_white.node_tree.links
cloud_shader = cloud_nodes.get("Principled BSDF")
cloud_shader.inputs["Roughness"].default_value = .98
cloud_shader.inputs["Subsurface Weight"].default_value = .22
cloud_shader.inputs["Subsurface Scale"].default_value = .33
cloud_shader.inputs["Emission Strength"].default_value = .17
cloud_coordinates = cloud_nodes.new("ShaderNodeTexCoord")
cloud_height = cloud_nodes.new("ShaderNodeSeparateXYZ")
cloud_palette = cloud_nodes.new("ShaderNodeValToRGB")
cloud_palette.color_ramp.interpolation = "EASE"
cloud_palette.color_ramp.elements[0].color = (.43, .57, .76, 1)
cloud_palette.color_ramp.elements[1].color = (.97, .93, .88, 1)
cloud_palette.color_ramp.elements.new(.45).color = (.72, .82, .94, 1)
cloud_links.new(cloud_coordinates.outputs["Generated"], cloud_height.inputs[0])
cloud_links.new(cloud_height.outputs["Z"], cloud_palette.inputs[0])
cloud_links.new(cloud_palette.outputs[0], cloud_shader.inputs["Base Color"])
cloud_links.new(cloud_palette.outputs[0], cloud_shader.inputs["Emission Color"])

west = cloud("West cumulus", (-10.1, 20, 7.2), 1.31, cloud_white, [
    (-1.59, .25, -.17, .95, .67, .51), (-.91, .16, .30, .79, .74, .76),
    (-.27, .34, .70, .91, .80, 1.02), (.58, .05, .44, .85, .76, .83),
    (1.32, .21, .15, .84, .68, .63), (1.91, .14, -.19, .70, .47, .43),
    (-.35, -.44, -.04, .99, .65, .54), (.64, -.41, -.19, 1.07, .62, .51),
], 72)
east = cloud("East cumulus", (11.45, 27, 6.9), 1.26, cloud_white, [
    (-1.64, .08, -.29, 1.04, .59, .43), (-.81, .26, .02, .92, .70, .59),
    (.02, .21, .31, .92, .84, .75), (.74, .18, .49, .72, .65, .74),
    (1.36, .25, .06, .77, .66, .52), (1.91, .31, -.16, .56, .47, .37),
    (.09, -.42, -.21, 1.12, .65, .48), (.91, -.37, -.18, .83, .58, .46),
], 221)

for name, x, y, scale, angle in [
    ("wood", -7.2, -.5, 4.95, .45), ("wood", -9.8, 11, 2.25, 1.55),
    ("banana", -7.6, 15, 1.50, 2.4), ("wood", -11.4, 21, 1.95, 1.15),
    ("palm", 8.0, 6.5, 3.55, .4), ("banana", 9.6, 15.5, 2.26, 1.1),
    ("wood", 10.9, 20.2, 2.09, 2.1), ("wood", 6.6, 23, 1.35, .3),
    ("mushroom", 6.05, -5.0, 2.20, .42), ("mushroom", 7.1, -4.1, 1.33, 2.1),
    ("mushroom", -7.7, -6, 1.08, .9),
]:
    place(name, models[name], x, y, scale, angle)

for side in (-1, 1):
    for i in range(46):
        x = side * RANDOM.uniform(3.9, 11.0)
        y = RANDOM.uniform(-16.0, 12.0)
        name = "flower" if i % 5 == 0 else "grass"
        place(name, models[name], x, y, RANDOM.uniform(.46, 1.15), RANDOM.uniform(0, math.tau))

bpy.ops.object.camera_add(location=(0, -30, 7.25))
camera = bpy.context.object
camera.data.lens = 54
camera.data.clip_end = 180
camera.rotation_euler = (Vector((0, 2, 3.65)) - camera.location).to_track_quat("-Z", "Y").to_euler()
scene.camera = camera
scene.render.filepath = str(ASSETS / "UI/start-menu-background.png")
if "--menu-assets" in sys.argv:
    kinds = {"wood": "Tree", "palm": "PalmTree", "banana": "BananaTree",
             "grass": "FiberPlant", "mushroom": "MushroomPatch", "flower": "NightFlower"}
    data = []
    for name, obj in PLACEMENTS:
        x, y, z = obj.location
        data.append((kinds[name], (x, z, -y, obj.scale.x, obj.rotation_euler.z)))
        obj.visible_camera = False
    for cloud_obj, kind, file in [(west, "MenuCloudWest", "menu-cloud-west.sgmesh"),
                                  (east, "MenuCloudEast", "menu-cloud-east.sgmesh")]:
        data.append((kind, export_cloud(cloud_obj, ASSETS / "Models/Environment_v1" / file)))
        cloud_obj.hide_render = True
    layout = ASSETS.parent / "StartMenuSceneLayout.inc"
    layout.write_text("// Generated by Tools/Blender/render_start_menu_background.py --menu-assets.\n" +
                      "".join("    {EnvironmentModel::" + kind + ", " +
                              ", ".join(f"{value:.6f}f" for value in values) + "},\n"
                              for kind, values in data), encoding="ascii")
    scene.render.filepath = str(ASSETS / "UI/start-menu-landscape.png")
bpy.ops.render.render(write_still=True)
