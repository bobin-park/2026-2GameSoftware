"""Handheld torch art approval model; no runtime/item/save changes."""
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_campfire_preview as camp
import refine_campfire_fire as fire

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Art/Blender/Torch_v01"


def main():
    (OUTPUT / "Renders").mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.cycles.volume_step_rate = .5
    scene.render.resolution_x, scene.render.resolution_y = 1600, 1200
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 1, 120
    scene.view_settings.view_transform = "AgX"
    scene.world = bpy.data.worlds.new("Torch woodland studio")
    scene.world.use_nodes = True
    background = scene.world.node_tree.nodes["Background"]
    background.inputs[0].default_value = (.55, .60, .55, 1)
    background.inputs[1].default_value = .38
    body = camp.collection("Torch_Static_Handle_Head")
    fx = camp.collection("Torch_FX_PREVIEW")
    stage = camp.collection("Presentation_NOT_EXPORT")
    bark = camp.mapped("Torch warm carved wood", (.46, .30, .16), "Bark")
    cloth = camp.base.material("Torch flax wrap", (.66, .56, .36))
    scorch = camp.base.material("Torch scorched linen", (.24, .19, .12))
    rope = camp.base.material("Torch natural cord", (.42, .32, .18))
    cut = camp.base.material("Torch end grain", (.61, .43, .24))
    camp.art.curved_limb("Torch_Wood_Handle", [(0, 0, 0), (.006, .004, .24),
        (-.008, .003, .56), (.008, 0, .85), (.005, 0, 1.02)],
        [.034, .037, .041, .044, .046], bark, body, sides=14)
    # A tapered, overlapping fabric head; the lower grip remains narrow enough for a small hand.
    camp.art.curved_limb("Torch_Head_Core", [(0, 0, .79), (0, 0, .90), (0, 0, 1.04), (0, 0, 1.08)],
                          [.058, .082, .072, .052], scorch, body, sides=16)
    for i in range(7):
        z = .79 + i * .038
        radius = .060 + .021 * math.sin((i + .5) / 7 * math.pi)
        line = [Vector((math.cos(j / 32 * math.tau) * radius,
                         math.sin(j / 32 * math.tau) * radius, z + .014 * j / 32)) for j in range(33)]
        camp.art.curved_limb("Torch_Linen_Band_%02d" % i, line, [.016] * len(line),
                             scorch if i >= 5 else cloth, body, sides=6)
    for z in (.20, .23, .26, .29, .32, .35):
        line = [Vector((math.cos(j / 24 * math.tau) * .040,
                         math.sin(j / 24 * math.tau) * .040, z + j / 24 * .015)) for j in range(25)]
        camp.art.curved_limb("Torch_Grip_Cord_%.2f" % z, line, [.005] * 25, rope, body, sides=4)
    camp.cut_face("Torch_Handle_Bottom", Vector((0, 0, -.001)), Vector((0, 0, -1)), .032, cut, body)
    for name, position in (("Grip_Anchor", (0, 0, .28)), ("Flame_Anchor", (0, 0, 1.03))):
        anchor = bpy.data.objects.new(name, None)
        body.objects.link(anchor)
        anchor.location = position
        anchor.empty_display_type, anchor.empty_display_size = "ARROWS", .10
    outer = fire.volume_material("Torch_Amber_Flame")
    core = fire.volume_material("Torch_Hot_Core", hot=True)
    flames = []
    for i, (p, h, w) in enumerate((((0, 0, 1.03), .43, .094),
                                   ((-.055, .01, 1.02), .30, .060),
                                   ((.055, -.02, 1.03), .34, .060))):
        flames.append(fire.tongue("Torch_Flame_Outer_%d" % i, p, h, w, i * 1.4, outer, fx))
        flames.append(fire.tongue("Torch_Flame_Core_%d" % i, p, h * .72, w * .62, i * 1.4, core, fx))
    rig = camp.rig_flames(fx, flames)
    rig.name = "Torch_FX_Rig_PREVIEW"
    # Correct the common wind helper's pivot for this narrower, higher fire source.
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for bone in rig.data.edit_bones:
        if bone.name != "root":
            bone.head, bone.tail = (0, 0, 1.03), (0, 0, 1.40)
    bpy.ops.object.mode_set(mode="OBJECT")
    rig.select_set(False)
    rig.animation_data.action.name = "Torch_Fire_4s_PREVIEW"
    ember = camp.emission("Torch ember flecks", (1., .38, .04), 5.)
    for i in range(6):
        p = Vector((math.sin(i * 2.4) * .09, math.cos(i * 2.4) * .065, 1.18 + i * .065))
        camp.art.curved_limb("Torch_Spark_%d" % i, [p, p + Vector((.002, 0, .012))],
                             [.0016, .0004], ember, fx, sides=4)
    # Lit and unlit instances have identical bodies and clearly show relative flame size.
    positions = (Vector((-.32, -.32, 0)), Vector((.32, .32, 0)))
    for i, p in enumerate(positions):
        obj = bpy.data.objects.new("Torch_Display_%d" % i, None)
        obj.instance_type, obj.instance_collection, obj.location = "COLLECTION", body, p
        stage.objects.link(obj)
        if i == 1:
            obj = bpy.data.objects.new("Torch_Fire_Display", None)
            obj.instance_type, obj.instance_collection, obj.location = "COLLECTION", fx, p
            stage.objects.link(obj)
    for name in (body.name, fx.name):
        scene.view_layers[0].layer_collection.children[name].exclude = True
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -.006))
    plane = bpy.context.object
    plane.data.materials.append(camp.base.material("Torch parchment stage", (.73, .71, .63)))
    camp.base.move_collection(plane, stage)
    camp.base.area_light("Torch soft key", (-2, -3, 5), 300, (1., .90, .74), 4)
    camp.base.area_light("Torch sky fill", (3, 2, 4), 150, (.78, .86, 1.), 4)
    lamp_data = bpy.data.lights.new("Torch fire light PREVIEW", "POINT")
    lamp_data.energy, lamp_data.color, lamp_data.shadow_soft_size = 5., (1., .32, .06), .18
    lamp = bpy.data.objects.new(lamp_data.name, lamp_data)
    stage.objects.link(lamp)
    lamp.location = positions[1] + Vector((0, 0, 1.16))
    camera_data = bpy.data.cameras.new("Torch quarter view")
    camera = bpy.data.objects.new(camera_data.name, camera_data)
    scene.collection.objects.link(camera)
    target = Vector((0, 0, .75))
    camera.location = target + Vector((5, -7, 3.0))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera_data.type, camera_data.ortho_scale = "ORTHO", 2.5
    scene.camera = camera
    up = camera.rotation_euler.to_matrix() @ Vector((0, 1, 0))
    toward = camera.rotation_euler.to_matrix() @ Vector((0, 0, 1))
    ink = camp.base.material("Torch dark lettering", (.25, .22, .16))
    camp.label("휴대용 횃불 · 모델 제안", target + up * .70 + toward * 2, camera, ink, .063)
    for text, p in zip(("꺼진 상태", "점화 상태"), positions):
        camp.label(text, p + up * -.13 + toward * 2, camera, ink, .043)
    scene.frame_set(31)
    scene["scope"] = "Torch art approval only; grip/flame anchors are authoring markers, not player attachment"
    scene["runtime_boundary"] = "No character/item 3D conversion; future shared-quad fire and item representation require integration"
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.preferences.filepaths.file_preview_type = "NONE"
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(OUTPUT / "Woodland_Handheld_Torch_v01.blend"))
    scene.render.filepath = str(OUTPUT / "Renders/01_torch_comparison.png")
    bpy.ops.render.render(write_still=True)
    for obj in scene.objects:
        if obj.type == "FONT":
            obj.hide_render = True
    target = positions[1] + Vector((0, 0, 1.0))
    camera.location = target + Vector((5, -7, 2.7))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera_data.ortho_scale = 1.12
    scene.render.resolution_x, scene.render.resolution_y = 1200, 1200
    background.inputs[0].default_value = (.13, .20, .32, 1)
    background.inputs[1].default_value = .10
    bpy.data.objects["Torch soft key"].data.energy = 35
    bpy.data.objects["Torch sky fill"].data.energy = 45
    lamp_data.energy = 8.
    scene.render.filepath = str(OUTPUT / "Renders/02_torch_night_detail.png")
    bpy.ops.render.render(write_still=True)
    meshes = [obj for obj in body.objects if obj.type == "MESH"]
    for obj in meshes:
        obj.data.calc_loop_triangles()
    checks = {"grip_anchor": "Grip_Anchor" in body.objects,
              "flame_anchor": "Flame_Anchor" in body.objects,
              "body_fx_separate": len(meshes) > 0 and len(flames) == 6,
              "body_attributes": all(obj.data.uv_layers and "Color" in obj.data.color_attributes for obj in meshes),
              "packed_maps": all(img.packed_file for img in bpy.data.images if img.source == "FILE")}
    if not all(checks.values()):
        raise RuntimeError(repr(checks))
    report = {"scope": scene["scope"], "checks": checks,
              "body_triangles": sum(len(obj.data.loop_triangles) for obj in meshes),
              "fx_bones": len(rig.data.bones), "game_imported": False, "user_approved": False}
    (OUTPUT / "manifest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print("TORCH_PREVIEW_COMPLETE", json.dumps(report))


if __name__ == "__main__":
    main()
