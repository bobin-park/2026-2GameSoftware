"""Export the queen's wider, veined wings with the woodland bee's existing poses."""
from pathlib import Path
import sys

import bpy
from mathutils import Vector

folder = Path(__file__).resolve().parent
sys.path.insert(0, str(folder))
helper = folder / "export_crafting_props.py"
scope = {"__file__": str(helper)}
export_code = helper.read_text(encoding="utf-8").split("for key,name,ratio in SPECS:")[0]
export_code = export_code.replace("reduce.ratio = ratio",
                                  'reduce.ratio = 1 if obj.name.startswith(("Wing membrane", "Queen crown")) else ratio')
exec(compile(export_code, str(helper), "exec"), scope)

builder = folder / "build_woodland_bee.py"
source = builder.read_text(encoding="utf-8").split("folder = p.ROOT")[0]
start = source.index("        length = .94")
end = source.index("\nscene = bpy.context.scene", start)
source = source[:start] + """        length = 1.26 if rear else 1.79
        outline = [(0, 0), (.14, -.076), (.32, -.15), (.51, -.195),
                   (.70, -.202), (.86, -.168), (.96, -.095), (1, -.006),
                   (.995, .078), (.948, .147), (.86, .210), (.72, .248),
                   (.56, .247), (.40, .204), (.24, .132), (.11, .055)]
        def point(u, v):
            return (side*u*length, 1.24*v + (.65 if rear else .24)*u,
                    .074*math.sin(math.pi*u) - .06*abs(v))
        edge = [point(*uv) for uv in outline]
        center = len(edge)
        faces = [(i, (i+1)%center, center) if side > 0 else ((i+1)%center, i, center)
                 for i in range(center)]
        obj = p.mesh("Wing membrane", edge + [point(.54, .023)], faces, membrane)
        obj.parent = wing
        tube("Wing border", edge + edge[:1], .008, vein, wing)
        tube("Wing spine", [point(0, 0), point(.32, .015), point(.57, .039),
                             point(.79, .042), point(.947, .035)],
             [.018, .014, .010, .007, .004], vein, wing)
        for i in (3, 5, 7, 9, 11, 13):
            u, v = outline[i]
            tube("Wing vein", [point(u*.61, .024), point(u*.81, v*.47), point(u, v)],
                 [.010, .006, .003], vein, wing)
            if i in (3, 5, 9, 11):
                tip_u, tip_v = outline[i-1]
                tube("Wing secondary vein", [point(u*.81, v*.47), point(tip_u, tip_v)],
                     [.005, .0026], vein, wing)
""" + source[end:]
source = source.replace('(.78, .61, .38)', '(.83, .88, .92)').replace('(.45, .28, .13)', '(.43, .34, .24)')
exec(compile(source, str(builder), "exec"), {"__file__": str(builder)})

scope["OUT"] = scope["ROOT"] / "SimpleGame/Assets/Models/Environment_v2"
scene = bpy.context.scene
def add_queen_crown(collection):
    import math
    import craft_prop_common as p

    root = bpy.data.objects["Flight root"]
    gold = p.material("Queen crown gold", (.95, .52, .055), roughness=.32)
    rim = p.material("Queen crown bright rim", (1.0, .72, .19), roughness=.32)
    ruby = p.material("Queen crown garnet", (.48, .025, .035), roughness=.3)
    steps = 40
    points = []
    for ring in range(4):
        for i in range(steps):
            angle = math.tau*i/steps
            tooth = 1.0-abs(i%8-4)/4
            radius = (.228, .257, .216, .198)[ring]
            z = (.252, .364+.245*tooth**1.25, .364+.245*tooth**1.25, .252)[ring]
            points.append((radius*math.sin(angle), -.45+radius*.78*math.cos(angle), z))
    faces = [(band*steps+i,((band+1)%4)*steps+i,((band+1)%4)*steps+(i+1)%steps,band*steps+(i+1)%steps)
             for band in range(4) for i in range(steps)]
    crown = p.mesh("Queen crown band and five points", points, faces, gold)
    crown.parent = root
    border = [(.229*math.sin(math.tau*i/steps), -.45+.18*math.cos(math.tau*i/steps), .29)
              for i in range(steps+1)]
    band = p.tube("Queen crown raised rim", border, .018, rim, 6)
    band.parent = root
    jewel = p.ell("Queen crown front jewel", (0,-.648,.368), (.066,.027,.075), ruby)
    jewel.parent = root
    # Lift the complete crown above the forehead and clear the higher thorax.
    for obj in (crown, band, jewel):
        obj.location.y -= .10
        obj.location.z += .10
    assert all(obj.name in collection.objects for obj in (crown,band,jewel))


collection = bpy.data.collections["Model_WoodlandBee_v01"]
add_queen_crown(collection)
for name, frame in (("wing-mid", 1), ("wing-up", 2), ("wing-down", 5), ("windup", 34),
                    ("sting-reach", 38), ("sting", 41), ("recover", 49), ("dead", 1)):
    scene.frame_set(frame)
    bpy.data.objects["Flight root"].location.y = 0
    if name in ("sting", "sting-reach"):
        abdomen = bpy.data.objects["Abdomen hinge"]
        abdomen.rotation_euler.x = -2.35 if name == "sting" else -1.70
        abdomen.location.z -= .22 if name == "sting" else .13
    original = None
    if name in ("sting", "sting-reach", "recover"):
        stinger = bpy.data.objects["Tapered stinger"]
        original = [v.co.copy() for v in stinger.data.vertices]
        base = Vector((0, .97, -.22))
        axis = Vector((0, .34, -.21)).normalized()
        reach = {"sting": .40, "sting-reach": .22, "recover": .09}[name]
        for vertex in stinger.data.vertices:
            amount = max(0., min(1., (vertex.co - base).dot(axis) / .40))
            vertex.co += axis * (reach * amount)
        stinger.data.update()
    if name == "dead":
        for obj in collection.all_objects:
            if obj.type == "EMPTY" and obj.name.startswith(("Fore wing", "Hind wing")):
                obj.rotation_euler.y *= .25
                obj.rotation_euler.z += .65 if obj.location.x < 0 else -.65
    bpy.context.view_layer.update()
    scope["export"](collection, "queen-wasp-" + name, .23, scale=.58,
                    pivot=Vector((0, 0, .64)))
    if original is not None:
        for vertex, position in zip(stinger.data.vertices, original):
            vertex.co = position
        stinger.data.update()
