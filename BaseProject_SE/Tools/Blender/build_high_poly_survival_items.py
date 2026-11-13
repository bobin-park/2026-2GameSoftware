"""Build the poultice and field notebook approval models."""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props


def slab(name, location, size, material, radius):
    bpy.ops.mesh.primitive_cube_add(size=1, location=location)
    obj = bpy.context.object
    obj.name = name
    for collection in list(obj.users_collection):
        collection.objects.unlink(obj)
    props.model.objects.link(obj)
    obj.dimensions = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(material)
    bevel = obj.modifiers.new("Rounded edges", "BEVEL")
    bevel.width = radius
    bevel.segments = 5
    obj.modifiers.new("Weighted normals", "WEIGHTED_NORMAL")
    return obj


def poultice():
    rings = [(0.005, .04), (.10, .28), (.18, .45), (.34, .49), (.49, .44),
             (.65, .32), (.76, .21), (.82, .18), (.88, .23), (.99, .27), (1.04, .25)]
    sides = 96
    vertices = []
    for z, radius in rings:
        for i in range(sides):
            angle = i * math.tau / sides
            fold = .035 * math.cos(11 * angle) * (.25 + z)
            r = radius + fold
            vertices.append((r * math.cos(angle), .77 * r * math.sin(angle), z))
    faces = [(a, b, b + sides, a + sides)
             for row in range(len(rings) - 1) for i in range(sides)
             for a, b in [(row * sides + i, row * sides + (i + 1) % sides)]]
    faces.append(tuple(reversed(range(sides))))
    obj = props.mesh("Gathered linen pouch", vertices, faces, linen)
    subdiv = obj.modifiers.new("Cloth folds", "SUBSURF")
    subdiv.levels = 2
    shell = obj.modifiers.new("Linen thickness", "SOLIDIFY")
    shell.thickness = .012
    props.ell("Dark herbal filling", (0, 0, .91), (.205, .15, .082), herb)
    for z in (.79, .815, .84):
        props.ring("Twisted flax tie", (0, 0, z), (.202, .157), cord, .021)
    for sign in (-1, 1):
        props.tube("Tied bow loop", [(0, -.163, .816), (sign*.16, -.22, .90),
                                    (sign*.19, -.24, .81), (0, -.163, .816)], .021, cord, 12)
        props.tube("Loose tie end", [(0, -.17, .81), (sign*.13, -.22, .73),
                                     (sign*.20, -.25, .63)], [.021, .019, .015], cord, 12)
    tag = slab("Stitched herb label", (.013, -.353, .42), (.235, .047, .25), label_cloth, .022)
    tag.rotation_euler.x = .14
    props.tube("Herb stem emblem", [(0, -.391, .34), (.02, -.397, .43),
                                    (.035, -.407, .51)], .011, herb, 10)
    for x, z, tilt in [(-.037, .41, -.78), (.067, .45, .76), (.005, .47, -.56)]:
        sprig = props.ell("Embroidered leaf", (x, -.398, z), (.019, .011, .049), herb)
        sprig.rotation_euler.y = tilt


def notebook():
    slab("Back leather cover", (0, 0, .045), (1.08, 1.43, .085), leather, .04)
    for i in range(22):
        slab("Deckled paper layer", (.019 + .004 * math.sin(i), .003 * math.cos(i * 2),
                                    .089 + i * .009), (1.005, 1.34, .012),
             papers[i % len(papers)], .005)
    slab("Front leather cover", (0, 0, .318), (1.08, 1.43, .085), leather, .04)
    slab("Rounded leather spine", (-.515, 0, .185), (.145, 1.43, .34), spine, .067)
    slab("Inset cover panel", (0, .08, .366), (.64, .74, .026), spine, .013)
    props.ring("Stamped compass bezel", (0, .11, .386), (.23, .23), brass, .012)
    points = []
    for i in range(8):
        angle = i * math.tau / 8
        length = (.174 if i % 4 == 0 else .124) if i % 2 == 0 else .041
        points.append((math.cos(angle) * length, .11 + math.sin(angle) * length, .391))
    props.mesh("Compass rose inlay", points + [(0, .11, .406)],
               [(i, (i + 1) % 8, 8) for i in range(8)], brass, False)
    for y in (-.626, .626):
        for i in range(15):
            x = -.406 + i * .058
            props.tube("Hand stitch", [(x, y, .361), (x + .025, y, .374),
                                       (x + .035, y, .361)], .007, cord, 6)
    for x in (-.425, .425):
        for i in range(19):
            y = -.57 + i * .062
            props.tube("Hand stitch", [(x, y, .361), (x, y + .025, .374),
                                       (x, y + .035, .361)], .007, cord, 6)
    slab("Wraparound closing strap", (.18, -.405, .382), (.72, .13, .045), spine, .021)
    props.ell("Brass strap stud", (.35, -.405, .414), (.041, .041, .019), brass)
    slab("Cloth bookmark", (.13, -.716, .178), (.075, .21, .016), ribbon, .007)


props.start("HighPolySurvivalItems")
props.setup_stage()
linen = props.material("Warm woven linen", (.48, .35, .19), weave=True)
cord = props.material("Flax cord and stitching", (.66, .49, .25), weave=True)
label_cloth = props.material("Pale linen label", (.64, .49, .29), weave=True)
herb = props.material("Olive herbal embroidery", (.14, .22, .071), weave=True)
leather = props.material("Chestnut leather", (.25, .083, .028), roughness=.64)
spine = props.material("Dark leather", (.15, .045, .015), roughness=.55)
brass = props.material("Aged brass", (.60, .34, .086), roughness=.40)
brass.node_tree.nodes["Principled BSDF"].inputs["Metallic"].default_value = .48
ribbon = props.material("Rust dyed bookmark", (.47, .095, .037), weave=True)
papers = [props.material("Parchment " + str(i), color) for i, color in enumerate(
    [(.77, .63, .40), (.82, .69, .47), (.71, .56, .33)])]

scene = bpy.context.scene
scene.view_settings.exposure = -.12
camera = scene.camera
camera.location = (1.1, -6.0, 5.8)
camera.rotation_euler = (Vector((0, 0, .35)) - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.ortho_scale = 4.1
scene.render.resolution_x = 1440
scene.render.resolution_y = 900
scene.cycles.samples = 24
font = bpy.data.fonts.load("C:/Windows/Fonts/malgun.ttf")
ink = props.material("Caption ink", (.06, .039, .024))

for key, title, build, x in [
    ("HerbalPoultice", "응급 찜질팩", poultice, -.96),
    ("FieldNotebook", "탐사 수첩", notebook, .91),
]:
    props.model = bpy.data.collections.new("Model_" + key)
    scene.collection.children.link(props.model)
    build()
    bpy.context.view_layer.update()
    triangles = 0
    for obj in props.model.objects:
        evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        assert mesh.uv_layers.active and mesh.materials
        assert all(math.isfinite(c) for v in mesh.vertices for c in v.co)
        triangles += len(mesh.loop_triangles)
        evaluated.to_mesh_clear()
    print("SURVIVAL_ITEM", key, triangles, flush=True)
    scene.collection.children.unlink(props.model)
    instance = bpy.data.objects.new(key, None)
    instance.instance_type = "COLLECTION"
    instance.instance_collection = props.model
    instance.location.x = x
    props.stage.objects.link(instance)
    caption = bpy.data.curves.new(title, "FONT")
    caption.body = title
    caption.font = font
    caption.align_x = "CENTER"
    caption.size = .16
    caption.materials.append(ink)
    obj = bpy.data.objects.new(title, caption)
    obj.location = (x, -1.02, .026)
    obj.rotation_euler = camera.rotation_euler
    props.stage.objects.link(obj)

folder = props.ROOT / "Art/Blender/HighPolySurvivalItems_v01"
folder.mkdir(parents=True, exist_ok=True)
bpy.ops.file.pack_all()
scene.render.filepath = "//preview.png"
bpy.ops.wm.save_as_mainfile(filepath=str(folder / "HighPolySurvivalItems_v01.blend"))
bpy.ops.render.render(write_still=True)
