"""Editable campfire art proposal only. No game/export/save/recipe files are changed.

Original mesh construction, existing approved stone/bark maps, separate FX rig and
lit/unlit collections. Run with installed Blender's bundled Python.
"""
import json
import math
from pathlib import Path
import random
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_style_pilot as base
import build_style_pilot_v02 as art

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Art/Blender/Campfire_v01"
RNG = random.Random(102610)


def collection(name):
    result = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(result)
    return result


def mapped(name, color, kind):
    images = []
    for channel in ("BaseColor", "Height", "Roughness", "NormalGL"):
        path = ROOT / "Art/Blender/MaterialPilot_v03/Textures" / (kind + "_" + channel + ".png")
        image = bpy.data.images.load(str(path), check_existing=True)
        image.colorspace_settings.name = "sRGB" if channel == "BaseColor" else "Non-Color"
        image.pack()
        images.append(image)
    return art.material(name, color, images)


def emission(name, color, strength):
    mat = base.material(name, color)
    node = mat.node_tree.nodes.get("Principled BSDF")
    node.inputs["Emission Color"].default_value = (*base.linear_color(color), 1)
    node.inputs["Emission Strength"].default_value = strength
    return mat


def cut_face(name, center, axis, radius, mat, target):
    axis = axis.normalized()
    u = axis.cross(Vector((0, 0, 1))).normalized()
    v = axis.cross(u).normalized()
    # Slightly eccentric growth rings are geometry, independent of shader procedural nodes.
    vertices = [center]
    uv = [(.5, .5)]
    for i in range(16):
        a = math.tau * i / 16
        vertices.append(center + (u * math.cos(a) + v * math.sin(a)) * radius)
        uv.append((.5 + .5 * math.cos(a), .5 + .5 * math.sin(a)))
    faces = [(0, 1 + i, 1 + (i + 1) % 16) for i in range(16)]
    obj = art.mesh_object(name, vertices, faces, uv, mat, target)
    for face in obj.data.polygons:
        face.use_smooth = False
    return u, v


def flame(name, position, height, width, phase, mat, target):
    vertices, uv, faces = [], [], []
    profile = (.45, .88, 1., .68, .32, .012)
    for j, factor in enumerate(profile):
        t = j / (len(profile) - 1)
        center = Vector(position) + Vector((width * math.sin(t * 4.5 + phase) * t,
                                            width * .42 * math.cos(t * 4 + phase) * t, height * t))
        for i in range(10):
            a = math.tau * i / 10
            vertices.append(center + Vector((math.cos(a) * width * factor,
                                               math.sin(a) * width * factor * .58, 0)))
            uv.append((i / 10, t))
    for j in range(len(profile) - 1):
        for i in range(10):
            a = j * 10 + i
            b = j * 10 + (i + 1) % 10
            faces.append((a, b, b + 10, a + 10))
    faces.append(tuple(reversed(range(10))))
    faces.append(tuple((len(profile) - 1) * 10 + i for i in range(10)))
    return art.mesh_object(name, vertices, faces, uv, mat, target)


def rig_flames(target, flames):
    data = bpy.data.armatures.new("Campfire_FX_Skeleton")
    rig = bpy.data.objects.new("Campfire_FX_Rig", data)
    target.objects.link(rig)
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    root = data.edit_bones.new("root")
    root.head, root.tail = (0, 0, 0), (0, 0, .2)
    for i, obj in enumerate(flames):
        bone = data.edit_bones.new("flame_%02d" % i)
        bone.parent = root
        bone.head, bone.tail = (0, 0, .22), (0, 0, .85)
    bpy.ops.object.mode_set(mode="OBJECT")
    for i, obj in enumerate(flames):
        group = obj.vertex_groups.new(name="flame_%02d" % i)
        group.add(list(range(len(obj.data.vertices))), 1., "REPLACE")
        modifier = obj.modifiers.new("Preview flame motion", "ARMATURE")
        modifier.object = rig
    for i, bone in enumerate(rig.pose.bones):
        if bone.name == "root":
            continue
        bone.rotation_mode = "XYZ"
        for frame in range(1, 122, 15):
            t = (frame - 1) / 120 * math.tau
            bone.rotation_euler = (.085 * (math.sin(t + i) - math.sin(i)),
                                   .065 * math.sin(t), 0)
            bone.keyframe_insert("rotation_euler", frame=frame, group=bone.name)
    rig.animation_data.action.name = "Campfire_Flame_Sway_4s_PREVIEW"
    rig.show_in_front = True
    rig.select_set(False)
    return rig


def label(text, location, camera, mat, size):
    data = bpy.data.curves.new(text, "FONT")
    data.body, data.align_x, data.size = text, "CENTER", size
    path = Path("C:/Windows/Fonts/malgun.ttf")
    if path.exists():
        data.font = bpy.data.fonts.load(str(path))
    obj = bpy.data.objects.new(text, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.location, obj.rotation_euler = location, camera.rotation_euler
    obj.data.materials.append(mat)
    return obj


def main():
    (OUTPUT / "Renders").mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 40
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 1, 120
    scene.view_settings.view_transform = "AgX"
    scene.world = bpy.data.worlds.new("Soft woodland studio")
    scene.world.use_nodes = True
    world = scene.world.node_tree.nodes["Background"]
    world.inputs[0].default_value = (.64, .67, .58, 1)
    world.inputs[1].default_value = .45

    foundation = collection("Campfire_Static_Stones_Logs")
    fx = collection("Campfire_FX_Separate_PREVIEW")
    stage = collection("Presentation_NOT_EXPORT")
    stone = mapped("Warm weathered stone", (.55, .55, .47), "Stone")
    dark_stone = mapped("Soot darkened inner stones", (.38, .37, .31), "Stone")
    bark = mapped("Warm split firewood bark", (.43, .27, .14), "Bark")
    cut = base.material("Honey wood end grain", (.66, .46, .25))
    grain = base.material("End grain and split lines", (.32, .19, .09))
    ash = base.material("Quiet charcoal ash", (.19, .18, .15))
    ember = emission("Low warm embers", (.86, .24, .055), 1.8)
    orange = emission("Clay orange flame edge", (.98, .33, .055), 1.0)
    gold = emission("Soft golden flame core", (1., .67, .17), 1.6)

    # Grounded hand-shaped stones, slightly flattened and irregular, no dense grass skirt.
    for i in range(12):
        a = math.tau * i / 12
        radial = .75 + RNG.uniform(-.025, .025)
        obj = base.blob("Ring_Stone_%02d" % i,
                        (math.cos(a) * radial, math.sin(a) * radial, .13),
                        (.245 + RNG.uniform(-.02, .02), .17, .15),
                        dark_stone if i in (2, 5, 8) else stone, foundation, subdivision=2, irregular=.09)
        obj.rotation_euler.z = a + math.pi / 2 + RNG.uniform(-.1, .1)
        for vertex in obj.data.vertices:
            vertex.co.z = max(vertex.co.z, -.12)
        # Retain broad facets; soft vertices, not perfectly spherical river pebbles.
        for face in obj.data.polygons:
            face.use_smooth = False
    base.blob("Ash_bed", (0, 0, .055), (.60, .60, .055), ash, foundation, subdivision=2)
    for i in range(5):
        a = .30 + (i % 2) * math.pi / 2 + i * .10
        along = Vector((math.cos(a), math.sin(a), .05 if i % 2 else -.03)).normalized()
        across = Vector((-math.sin(a), math.cos(a), 0))
        center = across * ((i // 2 - 1) * .22) + Vector((0, 0, .16 + (i % 2) * .15))
        length = 1.03 - i * .025
        radius = .105 + i % 2 * .015
        points = [center + along * ((j / 4 - .5) * length) + Vector((0, 0, .012 * math.sin(j)))
                  for j in range(5)]
        obj = art.curved_limb("Split_Log_%02d" % i, points, [radius] * 5, bark, foundation, sides=12)
        for end in (0, 1):
            axis = along * (-1 if end == 0 else 1)
            p = points[0 if end == 0 else -1] + axis * .003
            u, v = cut_face("Log_%02d_End_%d" % (i, end), p, axis, radius * .92, cut, foundation)
            for ring in (0.31, .57, .81):
                line = [p + axis * .0015 + (u * math.cos(j / 24 * math.tau) +
                        v * math.sin(j / 24 * math.tau)) * radius * ring *
                        (1 + .06 * math.sin(j * .7 + i)) for j in range(25)]
                art.curved_limb("End_Ring_%02d_%d_%d" % (i, end, int(ring * 100)),
                                line, [.0019] * 25, grain, foundation, sides=3)
            art.curved_limb("End_Split_%02d_%d" % (i, end),
                            [p + u * radius * .15, p + u * radius * .45 + v * .012,
                             p + u * radius * .89], [.002, .004, .002], grain, foundation, sides=3)
    for i in range(10):
        a = RNG.random() * math.tau
        radius = RNG.uniform(.14, .52)
        base.blob("Coal_%02d" % i, (math.cos(a) * radius, math.sin(a) * radius, .11),
                  (.065, .05, .045), ash, foundation, subdivision=1)
        base.blob("Ember_%02d" % i, (math.cos(a) * radius, math.sin(a) * radius, .15),
                  (.045, .022, .012), ember, fx, subdivision=1)
    flames = []
    for i, (p, h, w) in enumerate((((0, .06, .26), .92, .23),
                                  ((-.22, -.02, .23), .61, .16),
                                  ((.23, -.03, .28), .70, .17),
                                  ((.04, -.16, .23), .57, .145))):
        flames.append(flame("Flame_Outer_%02d" % i, p, h, w, i * 1.4, orange, fx))
        inner = Vector(p) + Vector((.02, -.08, .008))
        flames.append(flame("Flame_Core_%02d" % i, inner, h * .70, w * .62, i * 1.4, gold, fx))
    rig = rig_flames(fx, flames)
    scene.frame_set(1)

    # Separate collection instances make a true extinguished and burning comparison.
    positions = (Vector((-1.20, -1.20, 0)), Vector((1.20, 1.20, 0)))
    display = []
    for index, p in enumerate(positions):
        obj = bpy.data.objects.new("Display_Base_%d" % index, None)
        obj.instance_type, obj.instance_collection, obj.location = "COLLECTION", foundation, p
        stage.objects.link(obj)
        display.append(obj)
        if index == 1:
            fire = bpy.data.objects.new("Display_Fire", None)
            fire.instance_type, fire.instance_collection, fire.location = "COLLECTION", fx, p
            stage.objects.link(fire)
            display.append(fire)
        bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=1.16, depth=.065, location=p + Vector((0, 0, -.035)))
        plinth = bpy.context.object
        plinth.name = "Earth_Platform_%d_NOT_EXPORT" % index
        plinth.data.materials.append(base.material("Muted olive earth %d" % index, (.43, .47, .30)))
        base.move_collection(plinth, stage)
    for name in (foundation.name, fx.name):
        scene.view_layers[0].layer_collection.children[name].exclude = True
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -.085))
    floor = bpy.context.object
    floor.data.materials.append(base.material("Warm parchment stage", (.75, .73, .64)))
    base.move_collection(floor, stage)
    key = base.area_light("Soft afternoon key", (-3, -4, 7), 650, (1., .91, .77), 5)
    fill = base.area_light("Soft sky fill", (4, 3, 6), 350, (.79, .88, 1.), 5)
    light_data = bpy.data.lights.new("Local fire glow PREVIEW", "POINT")
    light_data.energy, light_data.color, light_data.shadow_soft_size = 24, (1., .30, .055), .45
    fire_light = bpy.data.objects.new(light_data.name, light_data)
    stage.objects.link(fire_light)
    fire_light.location = positions[1] + Vector((0, 0, .70))
    camera_data = bpy.data.cameras.new("Quarter_view_preview")
    camera = bpy.data.objects.new(camera_data.name, camera_data)
    scene.collection.objects.link(camera)
    target = Vector((0, 0, .30))
    camera.location = target + Vector((8, -8, 7))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera_data.type, camera_data.ortho_scale = "ORTHO", 6.5
    scene.camera = camera
    ink = base.material("Dark warm lettering", (.26, .23, .16))
    up = camera.rotation_euler.to_matrix() @ Vector((0, 1, 0))
    toward = camera.rotation_euler.to_matrix() @ Vector((0, 0, 1))
    labels = [label("모닥불 · 모델 제안", target + up * 1.42 + toward * 2, camera, ink, .18)]
    for text, p in zip(("꺼진 상태", "점화 상태"), positions):
        labels.append(label(text, p + up * -.86 + toward * 2.4, camera, ink, .12))
    scene["scope"] = "Art approval preview only; no engine, recipe, fuel, light or save implementation"
    scene["fx_boundary"] = "Flame mesh/rig is a visual proposal; final runtime FX should reuse sprite/quad path"
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.preferences.filepaths.file_preview_type = "NONE"
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(OUTPUT / "Woodland_Campfire_v01.blend"))
    scene.render.filepath = str(OUTPUT / "Renders/01_lit_unlit_comparison.png")
    bpy.ops.render.render(write_still=True)
    # Keep the saved source in the neutral day setup; second shot is a night lighting proposal only.
    for obj in labels:
        obj.hide_render = True
    target = positions[1] + Vector((0, 0, .40))
    camera.location = target + Vector((7, -9, 7))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera_data.ortho_scale = 2.85
    scene.render.resolution_x, scene.render.resolution_y = 1400, 1100
    world.inputs[0].default_value = (.16, .23, .38, 1)
    world.inputs[1].default_value = .11
    # area_light returns its object in the shared helper.
    bpy.data.objects["Soft afternoon key"].data.energy = 65
    bpy.data.objects["Soft sky fill"].data.energy = 90
    light_data.energy = 38
    scene.render.filepath = str(OUTPUT / "Renders/02_night_detail.png")
    bpy.ops.render.render(write_still=True)

    meshes = [obj for obj in foundation.objects if obj.type == "MESH"]
    fx_meshes = [obj for obj in fx.objects if obj.type == "MESH"]
    def triangles(objects):
        for obj in objects:
            obj.data.calc_loop_triangles()
        return sum(len(obj.data.loop_triangles) for obj in objects)
    checks = {
        "static_fx_separated": bool(meshes) and bool(fx_meshes),
        "uv_color_sway": all(obj.data.uv_layers and "Color" in obj.data.color_attributes and
                             "sway_weight" in obj.data.attributes for obj in meshes + fx_meshes),
        "grounded": min((obj.matrix_world @ v.co).z for obj in meshes for v in obj.data.vertices) >= -.001,
        "rig": len(rig.data.bones) == len(flames) + 1 and rig.animation_data.action is not None,
        "packed_maps": all(image.packed_file for image in bpy.data.images if image.source == "FILE"),
        "renders": all((OUTPUT / "Renders" / name).is_file() for name in
                       ("01_lit_unlit_comparison.png", "02_night_detail.png")),
    }
    report = {"scope": scene["scope"], "source": "Woodland_Campfire_v01.blend",
              "static_triangles": triangles(meshes), "fx_preview_triangles": triangles(fx_meshes),
              "fx_preview_bones": len(rig.data.bones), "checks": checks,
              "game_imported": False, "user_art_approved": False, "performance_verified": False}
    (OUTPUT / "manifest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    if not all(checks.values()):
        raise RuntimeError(repr(checks))
    print("CAMPFIRE_PREVIEW_COMPLETE", json.dumps(report))


if __name__ == "__main__":
    main()
