"""Build five high-poly food masters and their review sheet in Blender."""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props


def attach(obj, name, material):
    for collection in list(obj.users_collection):
        collection.objects.unlink(obj)
    props.model.objects.link(obj)
    obj.name = name
    obj.data.materials.append(material)
    return obj


def block(name, position, dimensions, material, bevel=.04, segments=8):
    bpy.ops.mesh.primitive_cube_add(size=1, location=position)
    obj = attach(bpy.context.object, name, material)
    obj.dimensions = dimensions
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    modifier = obj.modifiers.new("Rounded edges", "BEVEL")
    modifier.width = bevel
    modifier.segments = segments
    modifier.harden_normals = True
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    obj.modifiers.new("Preserve flat faces", "WEIGHTED_NORMAL")
    return obj


def morsel(name, position, scale, material, angle=0):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=48, ring_count=24, location=position)
    obj = attach(bpy.context.object, name, material)
    obj.scale = scale
    obj.rotation_euler.z = angle
    for vertex in obj.data.vertices:
        p = vertex.co
        p *= 1 + .037 * math.sin(p.x * 11 + p.y * 8) * math.cos(p.z * 13)
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    return obj


def leaf(name, x, y, z, length, width, angle, material):
    points = [(-.50, 0, .02), (-.41, -.24, .035), (-.24, -.44, .05),
              (.03, -.50, .02), (.24, -.42, .035), (.41, -.25, .09),
              (.50, 0, .15), (.40, .22, .09), (.22, .43, .045),
              (.01, .49, .03), (-.25, .39, .06), (-.42, .21, .035), (0, 0, .115)]
    c, s = math.cos(angle), math.sin(angle)
    vertices = [(x + a * length * c - b * width * s,
                 y + a * length * s + b * width * c, z + h) for a, b, h in points]
    obj = props.mesh(name, vertices, [(i, (i + 1) % 12, 12) for i in range(12)], material, True)
    smooth = obj.modifiers.new("Smooth folded leaf surface", "SUBSURF")
    smooth.levels = smooth.render_levels = 4
    smooth.boundary_smooth = "PRESERVE_CORNERS"
    smooth.subdivision_type = "SIMPLE"
    wave = bpy.data.textures.new(name + " ripples", type="CLOUDS")
    wave.noise_scale = .13
    displacement = obj.modifiers.new("Leaf surface ripples", "DISPLACE")
    displacement.texture = wave
    displacement.strength = .025
    modifier = obj.modifiers.new("Leaf thickness", "SOLIDIFY")
    modifier.thickness = .023
    if width > .3:
        def point(a, b, h):
            return (x + a * length * c - b * width * s,
                    y + a * length * s + b * width * c, z + h)

        props.tube("Raised central leaf vein",
                   [point(-.47, 0, .033), point(0, 0, .128), point(.47, 0, .155)],
                   [.008, .011, .003], vein, 5)
        for side in (-1, 1):
            for step in (-.22, -.04, .14):
                props.tube("Secondary leaf vein",
                           [point(step, 0, .125 - abs(step) * .15),
                            point(step + .11, side * .21, .10),
                            point(step + .18, side * .34, .067)],
                           [.005, .004, .002], vein, 4)


def banana_slice(x, y, z, angle, glazed=False):
    obj = props.lathe("Banana slice", [(.10, 0), (.128, .02), (.13, .07),
                                     (.115, .092), (.045, .096)],
                      gold if glazed else banana, sides=48)
    obj.location = (x, y, z)
    obj.scale.x = 1.25
    obj.rotation_euler.z = angle
    for i in range(5):
        seed_angle = angle + i * math.tau / 5
        obj = props.lathe("Banana seed mark", [(.003, 0), (.004, .001), (.002, .002)], toasted, sides=10)
        obj.location = (x + .021 * math.cos(seed_angle), y + .021 * math.sin(seed_angle), z + .098)


def ration():
    block("Dried ration bundle", (0, 0, .23), (1.24, .70, .45), dark_leaf, .16)
    leaf("Overlapping leaf flap", 0, 0, .37, 1.39, .77, .15, green)
    for x in (-.31, .29):
        props.tube("Fibre binding", [(x, -.35, .12), (x, -.37, .32), (x, -.24, .46),
                                     (x, .22, .46), (x, .37, .32), (x, .35, .12)],
                   .026, cord, 5)
    for side in (-1, 1):
        props.tube("Binding knot loop", [(.29, -.16, .50), (.29 + side*.13, -.10, .52),
                                       (.29 + side*.11, -.19, .51), (.29, -.16, .50)],
                   .022, cord, 6)


def lunch():
    block("Lunch box base", (0, 0, .10), (1.39, .94, .20), wood)
    for x in (-.66, .66):
        block("Side rim", (x, 0, .25), (.09, .94, .24), wood)
    for y in (-.43, .43):
        block("End rim", (0, y, .25), (1.32, .09, .24), wood)
    block("Divider", (.10, 0, .23), (.055, .80, .17), cord, .01)
    leaf("Leaf lining", -.23, 0, .19, .71, .64, 0, green)
    for i, y in enumerate((-.24, 0, .24)):
        banana_slice(-.25, y, .28 + .015 * (i % 2), i * .3)
        morsel("Coconut piece", (.36, y, .32), (.17, .12, .10), cream, -.3 * i)


def warm_meal():
    props.lathe("Terracotta dish", [(.35, .025), (.43, .029), (.47, .05), (.56, .10),
                                   (.65, .16), (.70, .216), (.73, .253), (.734, .273),
                                   (.721, .291), (.698, .298), (.68, .285), (.65, .246),
                                   (.57, .194), (.47, .151), (.38, .145)], clay, sides=96)
    props.lathe("Cooked food", [(.48, .15), (.56, .19), (.57, .218), (.56, .228)], sauce, sides=64)
    for i in range(7):
        angle = i * math.tau / 7
        banana_slice(.36 * math.cos(angle), .36 * math.sin(angle), .225, angle, True)
    props.lathe("Glazed rim stripe", [(.726, .246), (.733, .260)], rim, sides=96)
    for i in range(3):
        leaf("Seaweed garnish", (i - 1) * .11, 0, .23, .39, .085, .45 + i * .55, dark_leaf)


def wrap():
    block("Folded leaf base", (-.08, 0, .17), (1.16, .71, .33), dark_leaf, .14)
    for i, y in enumerate((-.25, -.02, .21)):
        banana_slice(.30 + .035 * (i % 2), y, .28 + .02 * i, i * .25)
    leaf("Top leaf fold", -.22, 0, .34, .92, .85, -.10, green)
    props.tube("Diagonal tie", [(-.32, -.35, .19), (-.27, -.27, .43),
                              (-.23, .05, .46), (-.14, .35, .24)], .026, cord, 5)


def treat():
    for x, y, angle, size in [(-.30, -.19, .32, 1), (.32, -.04, -.3, .94), (-.12, .33, .8, .88)]:
        base = block("Toasted coconut edge", (x, y, .095), (.56*size, .43*size, .18), toasted, .075)
        top = block("Pale coconut centre", (x, y, .18), (.47*size, .35*size, .09), cream, .06)
        base.rotation_euler.z = top.rotation_euler.z = angle
        for i in range(7):
            a = i * 2.4
            chip = block("Toasted coconut shaving",
                         (x + .14 * math.cos(a), y + .09 * math.sin(a), .233),
                         (.065, .022, .013), gold if i % 2 else toasted, .006, segments=4)
            chip.rotation_euler.z = angle + a


props.start("LowPolyMeals")
props.setup_stage()
green = props.material("Fresh leaf", (.22, .36, .075))
dark_leaf = props.material("Dark leaf", (.085, .19, .042))
vein = props.material("Muted leaf veins", (.30, .40, .11))
cord = props.palette["rope"]
wood = props.palette["woodlight"]
clay = props.palette["clay"]
gold = props.material("Banana gold", (.83, .54, .11))
banana = props.material("Pale banana flesh", (.91, .72, .29), roughness=.62)
cream = props.material("Coconut flesh", (.89, .79, .56))
toasted = props.material("Toasted coconut", (.52, .24, .065))
sauce = props.material("Cooked glaze", (.44, .20, .047), roughness=.36)
rim = props.material("Dark glazed clay stripe", (.22, .065, .029))
font = bpy.data.fonts.load("C:/Windows/Fonts/malgun.ttf")
ink = props.material("Caption ink", (.06, .044, .029))
specs = [
    ("TrailRation", "휴대 식량", ration, -2.0, 1.05),
    ("FruitMeal", "과일 도시락", lunch, 0, 1.05),
    ("WarmMeal", "따뜻한 한 끼", warm_meal, 2.0, 1.05),
    ("PicnicWrap", "나들이 과일쌈", wrap, -1.1, -1.05),
    ("CoconutTreat", "코코넛 과자", treat, 1.1, -1.05),
]
scene = bpy.context.scene
camera = scene.camera
camera.location = (0, -8, 7.8)
camera.rotation_euler = (-camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.ortho_scale = 7.1
scene.render.resolution_x = 1800
scene.render.resolution_y = 1080
scene.cycles.samples = 24
for key, label, build, x, y in specs:
    props.model = bpy.data.collections.new("Model_" + key)
    scene.collection.children.link(props.model)
    build()
    bpy.context.view_layer.update()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    triangles = 0
    for obj in props.model.objects:
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        assert mesh.uv_layers.active and mesh.materials
        triangles += len(mesh.loop_triangles)
        evaluated.to_mesh_clear()
    assert 4000 < triangles < 90000, (key, triangles)
    print("FOOD_MODEL", key, triangles, flush=True)
    # Keep each source collection at its own origin. The review uses instances.
    scene.collection.children.unlink(props.model)
    instance = bpy.data.objects.new("Review " + key, None)
    instance.instance_type = "COLLECTION"
    instance.instance_collection = props.model
    instance.location = (x, y, 0)
    props.stage.objects.link(instance)
    caption = bpy.data.curves.new(label, "FONT")
    caption.body = label
    caption.font = font
    caption.align_x = "CENTER"
    caption.size = .19
    caption.materials.append(ink)
    obj = bpy.data.objects.new(label, caption)
    obj.location = (x, y - .78, .025)
    obj.rotation_euler = camera.rotation_euler
    props.stage.objects.link(obj)

folder = props.ROOT / "Art/Blender/HighPolyMeals_v01"
folder.mkdir(parents=True, exist_ok=True)
scene.render.filepath = "//preview.png"
bpy.ops.wm.save_as_mainfile(filepath=str(folder / "HighPolyMeals_v01.blend"))
bpy.ops.render.render(write_still=True)
