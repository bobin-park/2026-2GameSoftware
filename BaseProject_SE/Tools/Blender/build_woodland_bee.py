"""Build the woodland bee, its articulated parts, and approval renders."""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as p

p.start("WoodlandBee_v01")
p.setup_stage()
gold = p.material("Honey gold", (.70, .32, .045), roughness=.57)
fur = p.material("Ochre thorax fur", (.48, .185, .028))
dark = p.material("Walnut chitin", (.075, .035, .018))
eye = p.material("Glossy black eyes", (.021, .013, .009), roughness=.24)
glint = p.material("Warm eye catchlight", (.85, .62, .32))
vein = p.material("Amber wing veins", (.45, .28, .13))
membrane = p.material("Pale translucent membrane", (.78, .61, .38), roughness=.35)
nodes = membrane.node_tree.nodes
mix = nodes.new("ShaderNodeMixShader")
mix.inputs[0].default_value = .60
membrane.node_tree.links.new(nodes["Principled BSDF"].outputs[0], mix.inputs[1])
membrane.node_tree.links.new(nodes.new("ShaderNodeBsdfTransparent").outputs[0], mix.inputs[2])
membrane.node_tree.links.new(mix.outputs[0], nodes["Material Output"].inputs[0])


def pivot(name, position, parent=None):
    obj = bpy.data.objects.new(name, None)
    p.model.objects.link(obj)
    obj.parent = parent
    obj.location = position
    return obj


root = pivot("Flight root", (0, 0, 1.05))
abdomen = pivot("Abdomen hinge", (0, .30, .02), root)


def ell(name, position, scale, mat, parent=root):
    obj = p.ell(name, position, scale, mat)
    obj.parent = parent
    return obj


def tube(name, points, radii, mat, parent=root):
    obj = p.tube(name, points, radii, mat, 10)
    obj.parent = parent
    return obj


ell("Thorax", (0, 0, 0), (.44, .49, .40), fur)
ell("Head", (0, -.43, .02), (.37, .32, .31), gold)
profile = [(0, .18), (.12, .30), (.28, .40), (.48, .405), (.67, .355),
           (.84, .25), (1.01, .105), (1.07, .03)]
sides = 40
points = [(r * math.cos(a * math.tau / sides), y,
           .84 * r * math.sin(a * math.tau / sides) - .23*y)
          for y, r in profile for a in range(sides)]
faces = [(i*sides+j, (i+1)*sides+j, (i+1)*sides+(j+1)%sides, i*sides+(j+1)%sides)
         for i in range(len(profile)-1) for j in range(sides)]
obj = p.mesh("Striped abdomen", points, faces, dark)
obj.parent = abdomen
obj.data.materials.append(gold)
for face in obj.data.polygons:
    face.material_index = int(face.index // sides in (2, 4, 6))
sub = obj.modifiers.new("Rounded stripe contours", "SUBSURF")
sub.levels = sub.render_levels = 2
tube("Tapered stinger", [(0, .97, -.22), (0, 1.10, -.28), (0, 1.31, -.43)],
     [.095, .057, .004], dark, abdomen)

for side in (-1, 1):
    obj = ell("Compound eye", (.235*side, -.633, .074), (.144, .116, .169), eye)
    obj.rotation_euler.z = side*.35
    ell("Eye highlight", (.246*side, -.735, .13), (.032, .014, .032), glint)
    tube("Angular brow", [(.075*side, -.71, .145), (.18*side, -.71, .234),
                          (.31*side, -.64, .242)], [.027, .059, .024], gold)
    tube("Bent antenna", [(.14*side, -.52, .24), (.20*side, -.55, .49),
                          (.27*side, -.65, .59), (.34*side, -.78, .56)],
         [.036, .033, .026, .014], dark)
    for i in range(3):
        y = -.21 + i*.22
        tube("Jointed leg", [(.30*side, y, -.16), (.49*side, y+.06, -.32),
                            (.48*side, y-.07, -.54), (.40*side, y-.12, -.62)],
             [.062, .067, .043, .013], dark)

for ring in range(3):
    for i in range(13):
        a = math.tau * (i + ring*.33) / 13
        obj = ell("Layered thorax tuft", (.38*math.cos(a), -.16 + .17*ring, .33*math.sin(a)),
                  (.082, .19, .076), gold if ring == 0 else fur)
        obj.rotation_euler.y = -a

wings = []
for side in (-1, 1):
    for rear in (False, True):
        wing = pivot("Hind wing" if rear else "Fore wing",
                     (.20*side, .11 if rear else -.05, .29), root)
        wings.append((wing, side, rear))
        length = .94 if rear else 1.32
        outline = [(0, 0), (.28, -.12), (.62, -.17), (.93, -.055),
                   (1, .095), (.91, .22), (.62, .27), (.28, .17)]
        def point(u, v):
            return (side*u*length, v + (.65 if rear else .24)*u, .055*math.sin(math.pi*u))
        edge = [point(*uv) for uv in outline]
        obj = p.mesh("Wing membrane", edge + [point(.53, .045)],
                     [(i, (i+1)%8, 8) for i in range(8)], membrane)
        obj.parent = wing
        tube("Wing edge", edge + edge[:1], .013, vein, wing)
        tube("Wing midrib", [point(0, 0), point(.41, .025), point(.77, .075), point(1, .095)],
             [.021, .014, .010, .005], vein, wing)
        for u, v in outline[2:7]:
            tube("Wing branch", [point(u*.69, .04), point(u*.88, v*.63), point(u, v)],
                 [.009, .007, .004], vein, wing)

scene = bpy.context.scene
scene.render.fps = 30
scene.frame_end = 60
for frame in range(1, 61):
    wave = math.sin((frame - 1)*math.tau/5)
    for wing, side, rear in wings:
        wing.rotation_euler.y = -side*(.31 + .59*wave + (.12 if rear else 0))
        wing.keyframe_insert(data_path="rotation_euler", frame=frame)
for frame, y, z, curl in [(1, 0, 1.05, 0), (16, 0, 1.13, 0), (26, 0, 1.05, 0),
                           (34, .19, 1.18, -.95), (41, -.70, .90, -1.32),
                           (48, -.53, 1.00, -.60), (60, 0, 1.05, 0)]:
    root.location = (0, y, z)
    abdomen.rotation_euler.x = curl
    root.keyframe_insert(data_path="location", frame=frame)
    abdomen.keyframe_insert(data_path="rotation_euler", frame=frame)
for name, frame in [("Hover", 1), ("Windup", 34), ("Sting", 41), ("Recovery", 48)]:
    scene.timeline_markers.new(name, frame=frame)

folder = p.ROOT / "Art/Blender/WoodlandBee_v01"
folder.mkdir(parents=True, exist_ok=True)
scene.render.resolution_x = 1000
scene.render.resolution_y = 850
scene.cycles.samples = 20
scene.camera.data.ortho_scale = 3.5
for name, frame, target, offset in [
    ("hover", 3, (0, .26, 1.02), (3.8, -5, 3)),
    ("sting", 41, (0, -.55, .94), (4.6, -4, 2.7)),
]:
    scene.frame_set(frame)
    target = Vector(target)
    scene.camera.location = target + Vector(offset)
    scene.camera.rotation_euler = (target-scene.camera.location).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = str(folder / (name + ".png"))
    if name == "hover":
        bpy.ops.wm.save_as_mainfile(filepath=str(folder / "WoodlandBee_v01.blend"))
    bpy.ops.render.render(write_still=True)
