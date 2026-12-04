"""Render the monitoring dashboard's seasonal and model reference atlas."""
from pathlib import Path
import struct

import bpy
import numpy as np
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
MODELS = ROOT / "SimpleGame/Assets/Models/Environment_v2"
SIZE = 240
ENTRIES = (
    ("broadleaf", (.46, .66, .24)), ("broadleaf", (.42, .57, .24)),
    ("broadleaf", (.53, .48, .29)), ("broadleaf-winter", (.43, .46, .37)),
    ("resident-bear", None), ("resident-rabbit", None),
    ("resident-meerkat", None), ("resident-owl", None),
    ("bee-wing-mid", None), ("scorpion-idle", None), ("pillbug-idle", None),
)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "BLENDER_WORKBENCH"
scene.render.resolution_x = SIZE
scene.render.resolution_y = SIZE
scene.render.resolution_percentage = 100
scene.display.shading.light = "STUDIO"
scene.display.shading.color_type = "VERTEX"
scene.display.shading.background_type = "WORLD"
scene.display.shading.show_cavity = True
scene.display.shading.cavity_type = "BOTH"
scene.world = bpy.data.worlds.new("Reference background")
scene.world.color = (.76, .79, .72)
bpy.ops.object.camera_add()
camera = bpy.context.object
camera.data.type = "ORTHO"
scene.camera = camera

atlas = np.ones((SIZE * 3, SIZE * 4, 4), dtype=np.float32)
temp = str(ROOT / "Tools/Monitoring/.monitor-card.png")
for index, (name, ground) in enumerate(ENTRIES):
    data = (MODELS / (name + ".sgmesh")).read_bytes()
    magic, _, stride, count, length, _ = struct.unpack_from("<8sIIIIQ", data)
    assert magic == b"SGMESH1\0" and count % 3 == 0 and length == len(data) - 32
    rows = np.frombuffer(data, dtype="<f4", offset=32).reshape(count, stride // 4)
    points = rows[:, [0, 2, 1]].copy()
    points[:, 1] *= -1
    pigment = rows[:, 6:9].copy()
    low, high = points.min(axis=0), points.max(axis=0)
    span = float(max(high - low))
    if ground:
        leaves = (pigment[:, 1] > pigment[:, 0] * 1.03) & (points[:, 2] > low[2] + span * .3)
        if index == 2:
            pigment[leaves] = pigment[leaves] * .45 + np.array([.55, .23, .043])
        if index == 0:
            pigment[leaves] = pigment[leaves] * .9 + np.array([.03, .10, .02])
        extent = span * 3
        z = low[2] - .001
        points = np.concatenate((points, [
            [-extent, -extent, z], [extent, -extent, z], [extent, extent, z],
            [-extent, -extent, z], [extent, extent, z], [-extent, extent, z],
        ]))
        pigment = np.concatenate((pigment, [ground] * 6))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points.tolist(), [], [(i, i + 1, i + 2) for i in range(0, len(points), 3)])
    rgba = np.ones((len(points), 4), dtype=np.float32)
    rgba[:, :3] = np.clip(pigment, 0, 1)
    color = mesh.color_attributes.new(name="Pigment", type="BYTE_COLOR", domain="CORNER")
    color.data.foreach_set("color_srgb", rgba.ravel())
    mesh.color_attributes.active_color = color
    obj = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(obj)
    center = Vector((low + high) * .5)
    camera.location = center + Vector((1.55, -3, 1.4)) * span
    camera.rotation_euler = (center - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.ortho_scale = span * 1.25
    scene.render.filepath = temp
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(temp, check_existing=False)
    pixels = np.empty(SIZE * SIZE * 4, dtype=np.float32)
    image.pixels.foreach_get(pixels)
    x, y = (index % 4) * SIZE, (2 - index // 4) * SIZE
    atlas[y:y + SIZE, x:x + SIZE] = pixels.reshape(SIZE, SIZE, 4)
    bpy.data.images.remove(image)
    bpy.data.objects.remove(obj, do_unlink=True)
    bpy.data.meshes.remove(mesh)

image = bpy.data.images.new("Monitor atlas", width=SIZE * 4, height=SIZE * 3)
image.pixels.foreach_set(atlas.ravel())
image.filepath_raw = str(ROOT / "Tools/Monitoring/monitor-reference.png")
image.file_format = "PNG"
image.save()
Path(temp).unlink()
