"""Bake monitor flipbooks from the approved player actions and runtime monster meshes."""
import json
from pathlib import Path
import struct

import bpy
from mathutils import Vector
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "Tools/Monitoring"
PLAYER = ROOT / "Art/Blender/Monkey3D_Animation_v07"
MODELS = ROOT / "SimpleGame/Assets/Models/Environment_v2"
SIZE = 160
COLUMNS = 10
TEMP = OUT / ".motion-frame.png"


def setup(scene, color):
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x = scene.render.resolution_y = SIZE
    scene.render.resolution_percentage = 100
    scene.render.image_settings.media_type = "IMAGE"
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = str(TEMP)
    scene.display.shading.color_type = color
    scene.display.shading.light = "STUDIO"
    scene.display.shading.background_type = "WORLD"
    scene.display.shading.show_cavity = True
    scene.render.film_transparent = False
    if not scene.world:
        scene.world = bpy.data.worlds.new("Motion background")
    scene.world.color = (.66, .71, .65)


def frame():
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(str(TEMP), check_existing=False)
    pixels = np.empty(SIZE * SIZE * 4, dtype=np.float32)
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    return pixels.reshape(SIZE, SIZE, 4)


def save_atlas(name, frames):
    rows = (len(frames) + COLUMNS - 1) // COLUMNS
    atlas = np.ones((rows * SIZE, COLUMNS * SIZE, 4), dtype=np.float32)
    for index, pixels in enumerate(frames):
        x = (index % COLUMNS) * SIZE
        y = (rows - 1 - index // COLUMNS) * SIZE
        atlas[y:y + SIZE, x:x + SIZE] = pixels
    image = bpy.data.images.new(name, width=COLUMNS * SIZE, height=rows * SIZE)
    image.pixels.foreach_set(atlas.ravel())
    image.filepath_raw = str(OUT / (name + ".png"))
    image.file_format = "PNG"
    image.save()


def player_atlas():
    bpy.ops.wm.open_mainfile(filepath=str(PLAYER / "Woodland_Monkey_Animation_v07.blend"))
    scene = bpy.context.scene
    setup(scene, "TEXTURE")
    camera = scene.camera
    camera.location = (4, -7, 3.1)
    camera.rotation_euler = (Vector((0, -.16, 1.05)) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.ortho_scale = 3.5
    rig = bpy.data.objects["Monkey_Rig_v06"]
    manifest = json.loads((PLAYER / "manifest.json").read_text(encoding="utf-8"))
    frames = []
    for clip in manifest["clips"]:
        action = bpy.data.actions[clip["action"]]
        rig.animation_data.action = action
        if action.slots:
            rig.animation_data.action_slot = action.slots[0]
        for instant in range(clip["start"], clip["end"] + (not clip["loop"]), 2):
            scene.frame_set(instant)
            frames.append(frame())
    save_atlas("motion-player", frames)


def monster_atlas():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    setup(scene, "VERTEX")
    scene.render.film_transparent = True
    bpy.ops.object.camera_add()
    camera = bpy.context.object
    camera.data.type = "ORTHO"
    scene.camera = camera
    groups = (
        ("bee-wing-up", "bee-wing-mid", "bee-wing-down", "bee-windup", "bee-sting-reach", "bee-recover", "bee-dead"),
        ("pillbug-idle", "pillbug-walk-a", "pillbug-walk-b", "pillbug-curl-a", "pillbug-curl-b", "pillbug-ball"),
        ("scorpion-idle", "scorpion-windup", "scorpion-straighten", "scorpion-thrust", "scorpion-recover",
         "scorpion-walk-a", "scorpion-walk-b", "scorpion-sting"),
    )
    frames = []
    for group in groups:
        meshes = []
        for name in group:
            data = (MODELS / (name + ".sgmesh")).read_bytes()
            magic, _, stride, count, length, _ = struct.unpack_from("<8sIIIIQ", data)
            assert magic == b"SGMESH1\0" and count % 3 == 0 and length == len(data) - 32
            rows = np.frombuffer(data, dtype="<f4", offset=32).reshape(count, stride // 4)
            points = rows[:, [0, 2, 1]].copy()
            points[:, 1] *= -1
            meshes.append((name, points, rows[:, 6:9]))
        bounds = np.concatenate([mesh[1] for mesh in meshes])
        low, high = bounds.min(axis=0), bounds.max(axis=0)
        extent = float(max(high - low))
        center = Vector((low + high) / 2)
        camera.location = center + Vector((1.75, -3, 1.5)) * extent
        camera.rotation_euler = (center - camera.location).to_track_quat("-Z", "Y").to_euler()
        camera.data.ortho_scale = extent * 1.20
        for name, points, pigment in meshes:
            mesh = bpy.data.meshes.new(name)
            mesh.from_pydata(points.tolist(), [], [(i, i + 1, i + 2) for i in range(0, len(points), 3)])
            color = mesh.color_attributes.new(name="Pigment", type="BYTE_COLOR", domain="CORNER")
            rgba = np.ones((len(points), 4), dtype=np.float32)
            rgba[:, :3] = pigment
            color.data.foreach_set("color_srgb", rgba.ravel())
            mesh.color_attributes.active_color = color
            obj = bpy.data.objects.new(name, mesh)
            scene.collection.objects.link(obj)
            frames.append(frame())
            bpy.data.objects.remove(obj, do_unlink=True)
            bpy.data.meshes.remove(mesh)
    save_atlas("motion-monsters", frames)


if __name__ == "__main__":
    try:
        player_atlas()
        monster_atlas()
    finally:
        TEMP.unlink(missing_ok=True)
