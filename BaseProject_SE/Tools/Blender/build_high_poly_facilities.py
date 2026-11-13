"""Create high-poly facility sources and an orthographic approval render."""
import math
import random
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props


def attach(name, mat):
    obj = bpy.context.object
    obj.name = name
    for collection in list(obj.users_collection):
        collection.objects.unlink(obj)
    props.model.objects.link(obj)
    obj.data.materials.append(mat)
    return obj


def timber(name, position, size, mat, bevel=.04):
    bpy.ops.mesh.primitive_cube_add(size=1, location=position)
    obj = attach(name, mat)
    obj.dimensions = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bevel_mod = obj.modifiers.new("Soft worn edges", "BEVEL")
    bevel_mod.width = bevel
    bevel_mod.segments = 4
    obj.modifiers.new("Weighted corner normals", "WEIGHTED_NORMAL")
    return obj


def stone(name, position, size, mat):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, location=position)
    obj = attach(name, mat)
    obj.scale = size
    for vertex in obj.data.vertices:
        vertex.co *= rng.uniform(.89, 1.11)
    for face in obj.data.polygons:
        face.use_smooth = True
    return obj


def nail(x, y, z, front=False):
    return props.ell("Hammered nail", (x, y, z),
                     (.029, .013, .029) if front else (.029, .029, .014), iron)


def cooking():
    for x in (-.84, .84):
        for y in (-.48, .48):
            timber("Tapered workbench leg", (x, y, .54), (.19, .19, 1.08), dark_wood)
    for y in (-.48, .48):
        timber("Leg brace", (0, y, .32), (1.8, .13, .16), dark_wood)
    for i in range(4):
        timber("Worktop plank", (0, (i - 1.5) * .32, 1.10), (2.08, .31, .17), boards[i % 3])
    for y in (-.29, .01, .31):
        timber("Lower shelf slat", (0, y, .44), (1.8, .28, .085), boards[1])
    for i in range(11):
        a = i * math.tau / 11
        stone("Hearth masonry", (-.48 + .40 * math.cos(a), .40 * math.sin(a), 1.22),
              (.15, .14, .14), rocks[i % 3])
    for y in (-.24, .24):
        timber("Forged pot support", (-.48, y, 1.36), (.80, .065, .065), iron, .02)
    pot = props.lathe("Glazed clay pot", [(.17, 0), (.24, .03), (.30, .15), (.31, .31),
                                         (.27, .42), (.29, .46), (.27, .49), (.23, .48),
                                         (.23, .43), (.25, .31), (.24, .18), (.17, .08)], clay)
    pot.location = (-.48, 0, 1.39)
    for x in (-.81, -.15):
        props.ring("Clay loop handle", (x, 0, 1.70), (.105, .09), clay, .037, "XZ")
    timber("Cutting board", (.54, -.15, 1.215), (.56, .55, .07), boards[2])
    blade = timber("Kitchen knife blade", (.58, -.18, 1.27), (.33, .105, .022), iron, .013)
    grip = timber("Kitchen knife grip", (.79, -.18, 1.27), (.16, .075, .054), dark_wood, .024)
    blade.rotation_euler.z = grip.rotation_euler.z = -.12
    for i in range(4):
        stone("Split firewood on shelf", (-.40 + .22 * i, -.06, .56),
              (.09, .29, .08), boards[i % 3])


def chest():
    for x in (-.77, .77):
        timber("Chest foot runner", (x, 0, .085), (.23, 1.06, .17), dark_wood)
    for i in range(4):
        timber("Front chest board", (0, -.52, .245 + i * .17), (1.95, .14, .164), boards[i % 3], .027)
        timber("Back chest board", (0, .52, .245 + i * .17), (1.95, .14, .164), boards[(i + 1) % 3], .027)
    for x in (-.91, .91):
        timber("Solid chest end", (x, 0, .49), (.15, 1.00, .68), boards[0])
    timber("Recessed seam", (0, 0, .80), (1.97, 1.16, .085), dark_wood)
    steps = 16
    arch = [(math.cos(a * math.pi / steps) * .59,
             .825 + math.sin(a * math.pi / steps) * .37) for a in range(steps + 1)]
    for x in (-.97, .97):
        props.mesh("Curved lid end", [(x, y, z) for y, z in arch],
                   [tuple(range(len(arch)))], boards[1], False)
    for i in range(steps):
        y, z = arch[i]
        ny, nz = arch[i + 1]
        obj = timber("Barrel lid stave", (0, (y + ny) / 2, (z + nz) / 2),
                     (1.98, math.hypot(ny-y, nz-z) + .014, .088), boards[i % 3], .019)
        obj.rotation_euler.x = math.atan2(nz-z, ny-y)
    for x in (-.66, .66):
        props.tube("Curved forged strap", [(x, y * 1.02, z + .044) for y, z in arch], .051, iron, 12)
        timber("Front strap", (x, -.603, .59), (.112, .045, .42), iron, .018)
        for z in (.44, .62, .76):
            nail(x, -.638, z, front=True)
    timber("Brass latch plate", (0, -.625, .73), (.24, .07, .30), brass, .045)
    props.ell("Dark keyhole", (0, -.675, .72), (.034, .012, .047), iron)
    for x in (-.09, .09):
        nail(x, -.67, .81, front=True)


def garden():
    for x in (-1.02, 1.02):
        timber("Side retaining board", (x, 0, .16), (.17, 1.55, .29), boards[0])
    for y in (-.70, .70):
        timber("End retaining board", (0, y, .16), (1.93, .15, .29), boards[1])
    for x in (-1, 1):
        for y in (-.68, .68):
            timber("Corner stake", (x, y, .21), (.23, .23, .42), dark_wood)
            nail(x, y, .435)
    timber("Garden soil base", (0, 0, .13), (1.91, 1.25, .23), earth)
    for x in (-.62, 0, .62):
        ridge = stone("Raised planting row", (x, 0, .23), (.26, .60, .145), earth)
        ridge.rotation_euler.z = rng.uniform(-.05, .05)
    for _ in range(45):
        x, y = rng.uniform(-.89, .89), rng.uniform(-.56, .56)
        size = rng.uniform(.025, .085)
        stone("Soil clod", (x, y, .29), (size, size * .76, size * .55), soils[rng.randrange(3)])
    timber("Planting marker stake", (.87, .50, .49), (.065, .075, .48), dark_wood, .015)
    marker = timber("Blank wooden planting marker", (.87, .47, .68), (.28, .058, .17), boards[2], .025)
    marker.rotation_euler.y = -.12


props.start("HighPolyFacilities")
props.setup_stage()
rng = random.Random(1731)
boards = [props.material("Honey oak", (.31, .15, .054)),
          props.material("Weathered oak", (.23, .102, .039)),
          props.material("Freshly cut oak", (.41, .22, .077))]
for mat in boards:
    nodes = mat.node_tree.nodes
    noise = next(node for node in nodes if node.type == "TEX_NOISE")
    coords = nodes.new("ShaderNodeTexCoord")
    stretch = nodes.new("ShaderNodeVectorMath")
    stretch.operation = "MULTIPLY"
    stretch.inputs[1].default_value = (.22, 4.0, 2.0)
    mat.node_tree.links.new(coords.outputs["Object"], stretch.inputs[0])
    mat.node_tree.links.new(stretch.outputs[0], noise.inputs["Vector"])
dark_wood = props.material("Dark oak end grain", (.17, .069, .024))
iron = props.material("Forged iron", (.086, .091, .084), roughness=.43)
iron.node_tree.nodes["Principled BSDF"].inputs["Metallic"].default_value = .55
brass = props.material("Aged brass", (.49, .28, .078), roughness=.42)
brass.node_tree.nodes["Principled BSDF"].inputs["Metallic"].default_value = .48
clay = props.material("Fired clay", (.46, .16, .072), roughness=.47)
earth = props.material("Dark garden loam", (.14, .068, .028))
soils = [earth, props.material("Dry loam", (.21, .115, .051)), dark_wood]
rocks = [props.material("Hearth stone " + str(i), color) for i, color in enumerate(
    [(.28, .27, .23), (.36, .34, .27), (.23, .24, .21)])]

scene = bpy.context.scene
camera = scene.camera
camera.location = (0, -9, 6.8)
target = Vector((0, 0, .58))
camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.ortho_scale = 10.4
scene.render.resolution_x = 1700
scene.render.resolution_y = 850
scene.cycles.samples = 20
font = bpy.data.fonts.load("C:/Windows/Fonts/malgun.ttf")
ink = props.material("Caption ink", (.045, .031, .020))

for key, title, builder, x in [
    ("CookingStation", "조리대", cooking, -3.15),
    ("StorageChest", "보관함", chest, 0),
    ("GardenBed", "작은 텃밭", garden, 3.15),
]:
    props.model = bpy.data.collections.new("Model_" + key)
    scene.collection.children.link(props.model)
    builder()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    triangles = 0
    for obj in props.model.objects:
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        assert mesh.uv_layers.active and mesh.materials and all(
            math.isfinite(c) for v in mesh.vertices for c in v.co)
        mesh.calc_loop_triangles()
        triangles += len(mesh.loop_triangles)
        evaluated.to_mesh_clear()
    print("FACILITY", key, triangles, flush=True)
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
    caption.size = .28
    caption.materials.append(ink)
    label = bpy.data.objects.new(title, caption)
    label.location = (x, -1.28, .015)
    label.rotation_euler = camera.rotation_euler
    props.stage.objects.link(label)

folder = props.ROOT / "Art/Blender/HighPolyFacilities_v01"
folder.mkdir(parents=True, exist_ok=True)
bpy.ops.file.pack_all()
scene.render.filepath = "//preview.png"
bpy.ops.wm.save_as_mainfile(filepath=str(folder / "HighPolyFacilities_v01.blend"))
bpy.ops.render.render(write_still=True)
