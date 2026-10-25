"""Render the next woodland/banana/palm asset lineup using native Blender meshes.

The existing v02 broadleaf is rebuilt deterministically without editing its files.
New tree source, packed textures, rigs, and images stay in Trees_v01.
"""

import argparse
import json
import math
from pathlib import Path
import random
import sys

import bpy
from mathutils import Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_style_pilot_v02 as art


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Art" / "Blender" / "Trees_v01"
RNG = random.Random(102603)
art.OUTPUT = OUTPUT
art.base.OUTPUT = OUTPUT
art.base.SIZE = 1024


def recolor(obj, rgb, variation=.04):
    attribute = obj.data.color_attributes["Color"]
    for loop in obj.data.loops:
        p = obj.data.vertices[loop.vertex_index].co
        shade = 1 + variation * math.sin(p.z * 17 + p.x * 4)
        attribute.data[loop.index].color = (*art.base.linear_color(tuple(min(.98, c * shade) for c in rgb)), 1)
    return obj


def limb(name, points, radii, mat, collection, rgb, bone="crown", sides=12):
    obj = art.curved_limb(name, points, radii, mat, collection, sides)
    recolor(obj, rgb)
    obj["wind_bone"] = bone
    return obj


def banana_leaf(collection, mats, index, angle, length, width, z):
    direction = Vector((math.cos(angle), math.sin(angle), 0))
    across = Vector((-direction.y, direction.x, 0))
    origin = Vector((.01, 0, z))
    vertices, faces, uv, colors = [], [], [], []
    rib = []
    segments = 18
    for j in range(segments + 1):
        t = j / segments
        center = origin + direction * (length * t)
        center.z += .65 * math.sin(math.pi * t) - .38 * t * t
        rib.append(center)
        half_width = width * max(.008, math.sin(math.pi * t) ** .72)
        for i in range(5):
            side = (i - 2) / 2
            split = 1.0
            if i == (0 if index % 2 else 4):
                # Narrow tapered V-shaped tears, rather than missing square quads.
                split -= .43 * math.exp(-((j - (10 + index % 2)) / .36) ** 2)
                split -= .31 * math.exp(-((j - 14) / .36) ** 2)
            p = center + across * half_width * side * split * (1 + .035 * math.sin(j * 2 + index))
            p.z -= .085 * abs(side) * math.sin(t * math.pi)
            p.z += .018 * math.sin(j * 2.7 + side * 2 + index) * abs(side)
            vertices.append(p)
            uv.append((i / 4, t))
            c = (.42, .54, .23) if index % 3 else (.51, .60, .29)
            shade = .88 + .13 * t + .08 * (1 - abs(side))
            colors.append(tuple(v * shade for v in c))
    for j in range(segments):
        for i in range(4):
            a = j * 5 + i
            faces.append((a, a + 5, a + 6, a + 1))
    obj = art.mesh_object("Banana_Blade_%02d" % index, vertices, faces, uv,
                          mats["banana_leaf"], collection, colors, 1)
    obj["wind_bone"] = "frond_%02d" % index
    limb("Banana_Midrib_%02d" % index, rib, [.015 * (1 - t / segments) + .002 for t in range(segments + 1)],
         mats["banana_stem"], collection, (.53, .60, .28), "frond_%02d" % index, 8)
    return rib[-1]


def banana(collection, mats):
    stem = limb("Banana_Pseudostem", [(0, 0, .008), (-.03, .01, .28), (-.045, .01, .70),
                                      (-.02, 0, 1.16), (0, 0, 1.65), (.015, 0, 1.99)],
                [.23, .20, .17, .15, .12, .075], mats["banana_stem"], collection,
                (.51, .52, .28), sides=20)
    # Broad wrapped sheaths create a living fibrous pseudostem, not a wood trunk.
    for i in range(6):
        a = i * math.tau / 6
        d = Vector((math.cos(a), math.sin(a), 0))
        limb("Banana_Sheath_%02d" % i,
             [d * .20 + Vector((0, 0, .03)), d * .18 + Vector((-.02, 0, .36)),
              d * .13 + Vector((-.03, 0, .86)), d * .07 + Vector((0, 0, 1.43))],
             [.035, .047, .035, .008], mats["banana_stem"], collection,
             (.48 + i % 2 * .035, .49 + i % 2 * .04, .25), sides=8)
    tips = []
    for i in range(9):
        a = i * 2.39996
        tips.append(banana_leaf(collection, mats, i, a, 1.30 + (i % 3) * .15,
                                .27 + (i % 2) * .065, 1.78 + (i % 3) * .10))
    limb("Banana_Fruit_Stalk", [(0, 0, 1.92), (.08, -.20, 1.94), (.17, -.43, 1.68),
                                (.18, -.43, .92)], [.033, .036, .028, .014],
         mats["banana_stem"], collection, (.44, .49, .22), "fruit", 10)
    for row in range(3):
        for finger in range(5):
            a = (finger / 5 * math.tau) + row * .32
            d = Vector((math.cos(a), math.sin(a), 0))
            p = Vector((.18, -.43, 1.67 - row * .18))
            obj = limb("Banana_Fruit_%02d_%02d" % (row, finger),
                       [p + d * .035, p + d * .15 + Vector((0, 0, -.07)),
                        p + d * .20 + Vector((0, 0, -.18)),
                        p + d * .14 + Vector((0, 0, -.27))],
                       [.020, .047, .045, .012], mats["banana_fruit"], collection,
                       (.91, .73 + row * .014, .25), "fruit", 10)
            obj["world_attached_fruit"] = True
    bud = art.base.blob("Banana_Flower_Bud", (.18, -.43, .80), (.075, .085, .17),
                        mats["banana_bud"], collection, subdivision=3)
    bud["wind_bone"] = "fruit"
    # Only a few faded sheaths at ground level; no dense grass blanket.
    for i in range(3):
        a = 1.0 + i * 2
        limb("Banana_Base_Sheath_%02d" % i,
             [(math.cos(a) * .34, math.sin(a) * .34, .025),
              (math.cos(a) * .19, math.sin(a) * .19, .14), (0, 0, .49)],
             [.016, .046, .05], mats["banana_stem"], collection, (.48, .39, .22), "root", 8)
    return tips


def palm(collection, mats):
    points, radii = [], []
    for j in range(41):
        t = j / 40
        points.append((.42 * t * t, .09 * math.sin(t * math.pi), .008 + 3.05 * t))
        radii.append((.17 - .065 * t) * (1 + .045 * math.sin(j * math.pi)))
    trunk = limb("Palm_Curved_Trunk", points, radii, mats["palm_trunk"], collection,
                 (.55, .43, .28), sides=18)
    # Leaf-scar rings are authored geometry, independently readable at quarter view.
    for ring in range(17):
        t = (ring + .6) / 18
        center = Vector((.42 * t * t, .09 * math.sin(t * math.pi), .008 + 3.05 * t))
        radius = .17 - .065 * t
        circle = [center + Vector((math.cos(i / 24 * math.tau) * radius,
                                    math.sin(i / 24 * math.tau) * radius, 0)) for i in range(25)]
        limb("Palm_LeafScar_%02d" % ring, circle, [.007] * 25, mats["palm_trunk"], collection,
             (.46, .35, .22), sides=6)
    crown = Vector((.42, .0, 3.03))
    tips = []
    for i in range(10):
        a = i * 2.39996
        d = Vector((math.cos(a), math.sin(a), 0))
        across = Vector((-d.y, d.x, 0))
        length = 1.52 + (i % 3) * .12
        pts = []
        for j in range(19):
            t = j / 18
            p = crown + d * (length * t)
            p.z += .55 * math.sin(math.pi * t) - .86 * t * t + (i % 2) * .09
            pts.append(p)
        limb("Palm_Frond_Rib_%02d" % i, pts, [.023 * (1 - j / 18) + .003 for j in range(19)],
             mats["palm_leaf"], collection, (.45, .51, .24), "frond_%02d" % i, 8)
        batch = art.LeafBatch()
        for j in range(2, 18):
            t = j / 18
            width = .37 * math.sin(t * math.pi) ** .70
            for side in (-1, 1):
                start = pts[j]
                end = start + across * width * side + d * .16
                end.z -= .13 + .09 * t
                shade = .92 + RNG.random() * .12
                batch.add(start, end, .044, tuple(c * shade for c in (.48, .56, .25)), .025)
        obj = batch.create("Palm_Frond_Leaflets_%02d" % i, mats["palm_leaf"], collection)
        obj["wind_bone"] = "frond_%02d" % i
        tips.append(pts[-1])
    for i in range(3):
        a = i * math.tau / 3
        nut = art.base.blob("Palm_Coconut_%02d" % i,
                            crown + Vector((math.cos(a) * .20, math.sin(a) * .20, -.17)),
                            (.15, .135, .18), mats["coconut"], collection, subdivision=3)
        nut["wind_bone"] = "crown"
        nut["world_attached_fruit"] = True
    return tips


def add_rig(collection, name, tips, crown_height, crown_x=0, fruit=False):
    data = bpy.data.armatures.new(name + "_Skeleton")
    rig = bpy.data.objects.new(name + "_Wind_Rig", data)
    collection.objects.link(rig)
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    root = data.edit_bones.new("root")
    root.head, root.tail = (0, 0, 0), (0, 0, crown_height * .55)
    crown = data.edit_bones.new("crown")
    crown.head, crown.tail = (0, 0, crown_height * .55), (crown_x, 0, crown_height)
    crown.parent = root
    for i, tip in enumerate(tips):
        bone = data.edit_bones.new("frond_%02d" % i)
        bone.head, bone.tail = (crown_x, 0, crown_height), tip
        bone.parent = crown
    if fruit:
        bone = data.edit_bones.new("fruit")
        bone.head, bone.tail = (.08, -.2, crown_height), (.18, -.43, .9)
        bone.parent = crown
    bpy.ops.object.mode_set(mode="OBJECT")
    for obj in collection.objects:
        if obj.type != "MESH":
            continue
        group_name = obj.get("wind_bone", "crown")
        group = obj.vertex_groups.new(name=group_name)
        root_group = None if group_name == "root" else obj.vertex_groups.new(name="root")
        for v in obj.data.vertices:
            z = (obj.matrix_world @ v.co).z
            weight = 1 if group_name == "root" or group_name.startswith("frond") or group_name == "fruit" else max(0, min(1, z / crown_height))
            group.add([v.index], weight, "REPLACE")
            if root_group:
                root_group.add([v.index], 1 - weight, "REPLACE")
            obj.data.attributes["sway_weight"].data[v.index].value = 0 if group_name == "root" else weight
        mod = obj.modifiers.new("Wind skin", "ARMATURE")
        mod.object = rig
    for index, bone in enumerate(rig.pose.bones):
        if bone.name == "root":
            continue
        bone.rotation_mode = "XYZ"
        amplitude = .028 if bone.name.startswith("frond") else .010
        phase = index * .48
        for frame in range(1, 122, 15):
            t = (frame - 1) / 120 * math.tau
            bone.rotation_euler = (amplitude * (math.sin(t + phase) - math.sin(phase)),
                                   amplitude * .5 * math.sin(t), 0)
            bone.keyframe_insert("rotation_euler", frame=frame, group=bone.name)
    rig.animation_data.action.name = name + "_Wind_4s"
    rig.show_in_front = True
    bpy.ops.object.select_all(action="DESELECT")
    return rig


def label(text, location, camera, mat, size, name):
    data = bpy.data.curves.new(name, "FONT")
    data.body, data.align_x, data.size = text, "CENTER", size
    font = Path("C:/Windows/Fonts/malgun.ttf")
    if font.exists():
        data.font = bpy.data.fonts.load(str(font))
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.location, obj.rotation_euler = location, camera.rotation_euler
    obj.data.materials.append(mat)
    obj.visible_shadow = False
    return obj


def build(render=True):
    for directory in (OUTPUT, OUTPUT / "Textures", OUTPUT / "Renders"):
        directory.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 64
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 1800, 1050
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 1, 120
    scene.view_settings.view_transform = "Standard"
    scene.world = bpy.data.worlds.new("Warm neutral studio")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.50, .54, .57, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = .45
    maps = {kind: art.textures(kind) for kind in ("Bark", "Leaf")}
    mats = {"bark": art.material("Warm carved bark", (.46, .315, .19), maps["Bark"]),
            "leaf": art.material("Painted olive leaves", (.53, .59, .28), maps["Leaf"]),
            "banana_stem": art.material("Banana fibrous sheaths", (.51, .52, .28), maps["Bark"]),
            "banana_leaf": art.material("Banana broad leaves", (.46, .56, .25), maps["Leaf"]),
            "banana_fruit": art.material("Warm banana yellow", (.91, .74, .25), maps["Leaf"]),
            "banana_bud": art.material("Dusty plum flower", (.43, .24, .31), maps["Leaf"]),
            "palm_trunk": art.material("Palm warm fiber", (.55, .43, .28), maps["Bark"]),
            "palm_leaf": art.material("Palm olive fronds", (.48, .56, .25), maps["Leaf"]),
            "coconut": art.material("Coconut husk", (.46, .31, .16), maps["Bark"])}
    names = ("Tree_Broadleaf", "Tree_Banana", "Tree_Palm")
    collections = []
    for name in names:
        collection = bpy.data.collections.new(name)
        scene.collection.children.link(collection)
        collections.append(collection)
    art.RNG.seed(102602)
    centers = art.build_tree(collections[0], mats)
    art.make_rig(collections[0], centers)
    banana_tips = banana(collections[1], mats)
    add_rig(collections[1], "Banana", banana_tips, 1.90, fruit=True)
    palm_tips = palm(collections[2], mats)
    add_rig(collections[2], "Palm", palm_tips, 3.03, .42)
    for collection in collections:
        for obj in collection.objects:
            if obj.type == "MESH":
                # Ground-centered sources are retained for the future exporter.
                for v in obj.data.vertices:
                    v.co.z = max(v.co.z, .008 - obj.location.z)
                obj.data.update()
    stage = bpy.data.collections.new("Preview_Stage_NOT_EXPORT")
    scene.collection.children.link(stage)
    positions = [Vector((-2.65, -2.65, 0)), Vector((0, 0, 0)), Vector((2.65, 2.65, 0))]
    earth = art.base.material("Quiet earth sage", (.56, .59, .40))
    for collection, p in zip(collections, positions):
        obj = bpy.data.objects.new(collection.name + "_Display", None)
        obj.instance_type, obj.instance_collection, obj.location = "COLLECTION", collection, p
        stage.objects.link(obj)
        bpy.context.view_layer.layer_collection.children[collection.name].exclude = True
        bpy.ops.mesh.primitive_cylinder_add(vertices=80, radius=1.72, depth=.10, location=p + Vector((0, 0, -.055)))
        plinth = bpy.context.object
        plinth.name = collection.name + "_Preview_Platform"
        plinth.data.materials.append(earth)
        art.base.move_collection(plinth, stage)
        bevel = plinth.modifiers.new("Soft earth edge", "BEVEL")
        bevel.width, bevel.segments = .045, 3
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -.14))
    floor = bpy.context.object
    floor.data.materials.append(art.base.material("Parchment backdrop", (.82, .79, .68)))
    art.base.move_collection(floor, stage)
    art.base.area_light("Warm afternoon key", (-3, -5, 9), 1450, (1, .88, .72), 7)
    art.base.area_light("Soft sky fill", (6, 2, 8), 850, (.78, .86, 1), 7)
    data = bpy.data.cameras.new("Game quarter view")
    camera = bpy.data.objects.new(data.name, data)
    scene.collection.objects.link(camera)
    target = Vector((0, 0, 1.30))
    camera.location = target + Vector((10, -10, 10))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    data.type, data.ortho_scale = "ORTHO", 11.9
    scene.camera = camera
    ink = art.base.material("Warm charcoal lettering", (.24, .20, .14))
    up = camera.rotation_euler.to_matrix() @ Vector((0, 1, 0))
    toward_camera = camera.rotation_euler.to_matrix() @ Vector((0, 0, 1))
    for text, p in zip(("활엽수", "바나나나무", "야자수"), positions):
        label(text, p + up * -1.42 + toward_camera * 2.5, camera, ink, .20, "Label_" + text)
    label("숲과 강가의 나무 3종", target + up * 2.55, camera, ink, .24, "Collection_Title")
    label("Blender  /  Woodland · Banana · Palm", target + up * 2.22, camera, ink, .11, "Collection_Subtitle")
    scene.frame_set(1)
    scene["scope"] = "Three-tree resource image preview; not engine import or runtime validation"
    source = OUTPUT / "Woodland_Banana_Palm_v01.blend"
    # Pack font and textures so the saved authoring scene is portable.
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(source))
    if render:
        scene.render.filepath = str(OUTPUT / "Renders" / "01_tree_collection.png")
        bpy.ops.render.render(write_still=True)
        # Unlabelled closer render for each new species, from the same game yaw.
        for obj in scene.objects:
            if obj.type == "FONT":
                obj.hide_render = True
        for name, p in zip(names[1:], positions[1:]):
            target = p + Vector((0, 0, 1.40))
            camera.location = target + Vector((8, -8, 8))
            camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
            data.ortho_scale = 4.9
            scene.render.resolution_x, scene.render.resolution_y = 1200, 1100
            scene.render.filepath = str(OUTPUT / "Renders" / ("02_banana_detail.png" if name == "Tree_Banana"
                                                              else "03_palm_detail.png"))
            bpy.ops.render.render(write_still=True)
    report = {"stage": "next_asset_image_preview", "source": source.name,
              "assets": {c.name: art.asset_report(c) for c in collections},
              "runtime": "not imported; existing sprites/items/collision unchanged",
              "textures": "2 shared 1024px sets, each BaseColor/Height/Roughness/NormalGL",
              "animation": "each tree has a 4 second wind loop; source rigs, no engine skinning"}
    (OUTPUT / "manifest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print("TREE_COLLECTION_COMPLETE", json.dumps(report))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--no-render", action="store_true")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    build(not args.no_render)
