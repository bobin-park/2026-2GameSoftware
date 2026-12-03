"""Build the low oval tea table and export its game mesh."""
import math
import sys
from pathlib import Path

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_dining_tables import box, decorate, exporter


def oval_slab(collection, name, rings, radii, pigment):
    sides = 40
    points = []
    faces = []
    for height, fraction in rings:
        for side in range(sides):
            angle = math.tau * side / sides
            x = math.cos(angle)
            y = math.sin(angle)
            points.append((math.copysign(abs(x) ** .86, x) * fraction * radii[0],
                           math.copysign(abs(y) ** .86, y) * fraction * radii[1], height))
    faces.append(tuple(reversed(range(sides))))
    for ring in range(len(rings) - 1):
        for side in range(sides):
            a = ring * sides + side
            b = ring * sides + (side + 1) % sides
            faces.append((a, b, b + sides, a + sides))
    faces.append(tuple(range(len(points) - sides, len(points))))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    decorate(obj, pigment)


def oak(vertex):
    x, y, z = vertex
    grain = .024 * math.sin(28 * y + 5 * x + math.sin(11 * x))
    edge = .82 if z < .442 else 1
    return tuple((channel + grain) * edge for channel in (.67, .45, .26))


bpy.ops.wm.read_factory_settings(use_empty=True)
root = bpy.context.scene.collection
table = bpy.data.collections.new("Low Tea Table")
scratch = bpy.data.collections.new("Export Scratch")
root.children.link(table)
root.children.link(scratch)

walnut = (.46, .265, .143)
for x in (-.39, .39):
    for y in (-.193, .193):
        box(table, "Tapered leg", (x, y, .197), (.110, .095, .394), walnut, .018, taper=True, segments=3)
for x in (-.381, .381):
    box(table, "Lower shelf brace", (x, 0, .125), (.122, .429, .057), walnut, .013, segments=3)
for y in (-.188, .188):
    box(table, "Shaped apron", (0, y, .365), (.855, .054, .085), walnut, .019, segments=3)

oval_slab(table, "Lower oval shelf", ((.139, .92), (.148, 1.), (.169, 1.), (.178, .94)),
          (.420, .239), lambda _: (.55, .337, .178))
oval_slab(table, "Rounded oak tabletop",
          ((.393, .90), (.402, .97), (.423, 1.), (.444, .997), (.461, .960), (.47, .912)),
          (.568, .348), oak)

exporter.OUTPUT = exporter.ROOT / "SimpleGame/Assets/Models/Environment_v2"
result = exporter.export_asset(
    {"collection": table.name, "file": "decor-tea-table.sgmesh", "triangles": 2100,
     "height": .47, "width": 1.14, "center_footprint": True}, scratch)
print(result, flush=True)
