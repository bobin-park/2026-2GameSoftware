"""Build a wooden rocking chair with curved timber runners and armrests."""
import math
import sys
from pathlib import Path

import bmesh
import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_dining_tables import box, decorate, exporter


def curved_timber(collection, name, x, path, width, thickness, pigment):
    profile = ((-.70, -1), (.70, -1), (1, -.65), (1, .65),
               (.70, 1), (-.70, 1), (-1, .65), (-1, -.65))
    points = []
    faces = [tuple(reversed(range(len(profile))))]
    for index, (y, z) in enumerate(path):
        start = path[max(0, index - 1)]
        end = path[min(len(path) - 1, index + 1)]
        dy, dz = end[0] - start[0], end[1] - start[1]
        length = math.hypot(dy, dz)
        for across, normal in profile:
            offset = normal * thickness * .5
            points.append((x + across * width * .5, y - dz / length * offset, z + dy / length * offset))
        if index > 0:
            prior = (index - 1) * len(profile)
            ring = index * len(profile)
            for corner in range(len(profile)):
                following = (corner + 1) % len(profile)
                faces.append((prior + corner, prior + following, ring + following, ring + corner))
    faces.append(tuple(range(len(points) - len(profile), len(points))))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    decorate(obj, lambda p: tuple(channel * (1 + .055 * math.sin(p.y * 18 + p.z * 11)) for channel in pigment))


bpy.ops.wm.read_factory_settings(use_empty=True)
root = bpy.context.scene.collection
chair = bpy.data.collections.new("Rocking Chair")
scratch = bpy.data.collections.new("Export Scratch")
root.children.link(chair)
root.children.link(scratch)

walnut = (.46, .28, .15)
oak = (.64, .414, .23)
for side in (-1, 1):
    x = side * .31
    runner = [(y, .047 + .245 * y * y + .055 * y ** 4)
              for y in (-.528 + i * .066 for i in range(17))]
    curved_timber(chair, "Bentwood rocker", x, runner, .106, .089, walnut)
    curved_timber(chair, "Swept rear post", x,
                  [(.245 + .154 * t * t, .075 + 1.003 * t) for t in (i / 10 for i in range(11))],
                  .106, .091, walnut)
    box(chair, "Front leg", (x, -.253, .276), (.113, .106, .422), walnut, .018, True)
    box(chair, "Arm spindle", (x, -.217, .572), (.073, .078, .228), walnut, .015)
    arm = [(y, .687 + .052 * (1 - (y / .34) ** 2)) for y in (-.325 + i * .065 for i in range(11))]
    curved_timber(chair, "Rounded armrest", x, arm, .148, .073, oak)
    box(chair, "Under-seat rail", (x, 0, .44), (.077, .54, .092), walnut, .014)
for index in range(5):
    y = (index - 2) * .115
    tone = tuple(channel - .018 * (index % 2) for channel in oak)
    box(chair, "Seat slat", (0, y, .495), (.613, .113, .077), tone, .018, segments=3)
for index in range(5):
    x = (index - 2) * .103
    curved_timber(chair, "Back slat", x, [(.281, .555), (.302, .690), (.338, .827), (.370, 1.041)],
                  .076, .054, oak)
box(chair, "Top crest", (0, .387, 1.058), (.689, .089, .109), oak, .032, segments=4)
box(chair, "Lower back rail", (0, .295, .596), (.591, .072, .082), walnut, .021, segments=3)

exporter.OUTPUT = exporter.ROOT / "SimpleGame/Assets/Models/Environment_v2"
result = exporter.export_asset(
    {"collection": chair.name, "file": "decor-rocking-chair.sgmesh", "triangles": 2900,
     "height": 1.13, "width": 1.10, "center_footprint": True}, scratch)
print(result, flush=True)
