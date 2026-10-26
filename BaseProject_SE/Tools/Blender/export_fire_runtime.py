"""Bake approved Blender fire to a shared sprite sheet and torch to a billboard.

No new runtime volume pass: campfire static volume geometry uses the existing mesh loader.
Original .blend sources remain unchanged. Generated PNGs are Blender asset bakes, not mockups.
"""
import json
from pathlib import Path
import sys

import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_environment_meshes as geometry

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "SimpleGame/Assets/Sprites/Fire"
ART = ROOT / "Art/Blender/FireRuntime_v01"


def solo(collection_name):
    scene = bpy.context.scene
    for child in scene.view_layers[0].layer_collection.children:
        child.exclude = child.name != collection_name
    for obj in list(scene.objects):
        if not obj.users_collection or all(c.name != collection_name for c in obj.users_collection):
            obj.hide_render = True
    return scene


def camera(scene, position, target, scale):
    data = bpy.data.cameras.new("Runtime_Bake_Camera")
    obj = bpy.data.objects.new(data.name, data)
    scene.collection.objects.link(obj)
    obj.location = position
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()
    data.type, data.ortho_scale = "ORTHO", scale
    scene.camera = obj


def bake_torch():
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / "Art/Blender/Torch_v01/Woodland_Handheld_Torch_v01.blend"))
    scene = solo("Torch_Static_Handle_Head")
    scene.render.film_transparent = True
    scene.render.resolution_x, scene.render.resolution_y = 256, 1024
    scene.render.resolution_percentage = 100
    scene.render.image_settings.color_mode = "RGBA"
    scene.cycles.samples = 24
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = .8
    camera(scene, (0, -5, .54), (0, 0, .54), 1.20)
    scene.render.filepath = str(OUT / "torch-body.png")
    bpy.ops.render.render(write_still=True)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    ART.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / "Art/Blender/Campfire_v02/Woodland_Campfire_Fire_v02.blend"))
    scene = solo("Campfire_Static_Stones_Logs")
    geometry.OUTPUT = ROOT / "SimpleGame/Assets/Models/Environment_v1"
    scratch = bpy.data.collections.new("Runtime_Export_Temporary")
    scene.collection.children.link(scratch)
    asset = geometry.export_asset({"collection": "Campfire_Static_Stones_Logs", "file": "campfire.sgmesh",
        "triangles": 6000, "height": .60, "width": 1., "center_footprint": True}, scratch)
    bpy.data.collections.remove(scratch)

    # Render emission on black; derive straight alpha from luminance so wisps survive PNG alpha.
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / "Art/Blender/Campfire_v02/Woodland_Campfire_Fire_v02.blend"))
    scene = solo("Campfire_FX_Separate_PREVIEW")
    scene.use_nodes = False
    scene.compositing_node_group = None
    scene.render.film_transparent = False
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0, 0, 0, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0
    scene.cycles.samples = 16
    scene.cycles.volume_step_rate = 1.
    scene.render.resolution_x = scene.render.resolution_y = 256
    scene.render.resolution_percentage = 100
    scene.render.image_settings.color_mode = "RGBA"
    camera(scene, (0, -6, .88), (0, 0, .88), 1.75)
    sheet = np.zeros((1024, 1024, 4), dtype=np.float32)
    for index in range(16):
        scene.frame_set(1 + index * 120 // 16)
        path = ART / ("fire_%02d.png" % index)
        scene.render.filepath = str(path)
        bpy.ops.render.render(write_still=True)
        bitmap = bpy.data.images.load(str(path), check_existing=False)
        pixels = np.empty(256 * 256 * 4, dtype=np.float32)
        bitmap.pixels.foreach_get(pixels)
        pixels = pixels.reshape(256, 256, 4)
        rgb = pixels[:, :, :3]
        alpha = np.clip(np.max(rgb, axis=2) * 1.3, 0, 1)
        pixels[:, :, :3] = rgb / np.maximum(alpha[:, :, None], .001)
        pixels[:, :, 3] = alpha
        # Blender pixels are bottom-up; shader frame zero is top-left.
        x, y = index % 4 * 256, (3 - index // 4) * 256
        sheet[y:y + 256, x:x + 256] = pixels
        bpy.data.images.remove(bitmap)
    result = bpy.data.images.new("Approved_Fire_16_Frames", width=1024, height=1024, alpha=True)
    result.alpha_mode = "STRAIGHT"
    result.colorspace_settings.name = "Non-Color"
    # Store display RGB, matching existing sprite loader's display-to-linear shader conversion.
    rgb = sheet[:, :, :3]
    sheet[:, :, :3] = np.where(rgb <= .0031308, rgb * 12.92, 1.055 * np.maximum(rgb, 0) ** (1 / 2.4) - .055)
    result.pixels.foreach_set(np.clip(sheet, 0, 1).ravel())
    result.filepath_raw, result.file_format = str(OUT / "fire-loop.png"), "PNG"
    result.save()

    bake_torch()
    report = {"campfire": asset, "fire_frames": 16, "fire_sheet_size": 1024,
              "loop_seconds": 4, "torch_grip_v": .28333333, "torch_flame_v": .90833333,
              "scope": "Blender bakes and mesh only; no full game/FPS verification"}
    (ART / "manifest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print("FIRE_RUNTIME_EXPORTED", json.dumps(report))


if __name__ == "__main__":
    if "--torch-only" in sys.argv:
        bake_torch()
    else:
        main()
