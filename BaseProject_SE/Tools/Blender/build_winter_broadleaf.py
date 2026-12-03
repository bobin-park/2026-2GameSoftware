"""Build a shared winter mesh using the original broadleaf bark and tapered twig forks."""

import json
import math
import random
import struct
from pathlib import Path

import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
MODELS = ROOT / "SimpleGame/Assets/Models/Environment_v2"
SOURCE = MODELS / "broadleaf.sgmesh"
DESTINATION = MODELS / "broadleaf-winter.sgmesh"
RECORD = struct.Struct("<17f")
HEADER = struct.Struct("<8sIIIIQ")

# Crown attachment coordinates from build_style_pilot_v02.build_tree.
CROWN_TIPS = [
    (-.72, -.13, 2.00), (.65, -.13, 2.10), (-.18, .53, 2.24),
    (.38, .43, 2.41), (-.38, -.45, 2.42), (.28, -.41, 2.56),
    (-.16, .03, 2.78), (-.65, .28, 2.40), (.75, .17, 2.46),
]


def checksum(payload):
    value = 14695981039346656037
    for byte in payload:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    return value


def append_branch(rows, centers, radii, pigment, sides=7):
    rings = []
    traveled = 0.
    for step, center in enumerate(centers):
        if step:
            traveled += (center - centers[step - 1]).length
        axis = (centers[min(step + 1, len(centers) - 1)] - centers[max(0, step - 1)]).normalized()
        right = axis.cross(Vector((0, 0, 1))).normalized()
        across = axis.cross(right)
        ring = []
        for side in range(sides + 1):
            angle = math.tau * side / sides
            normal = right * math.cos(angle) + across * math.sin(angle)
            tangent = -right * math.sin(angle) + across * math.cos(angle)
            radius = radii[step] * (1. + .08 * math.sin(angle * 3. + step * .4))
            point = center + normal * radius
            tone = .95 + .05 * math.cos(angle * 2. + step * .8)
            color = tuple(channel * tone for channel in pigment)
            ring.append((*point, *normal, *color, 0., side / sides, traveled * 5., *tangent, 1., 0.))
        rings.append(ring)
    for start, end in zip(rings, rings[1:]):
        for side in range(sides):
            rows.extend((start[side], start[side + 1], end[side + 1],
                         start[side], end[side + 1], end[side]))


def build():
    geometry = SOURCE.read_bytes()
    magic, version, stride, count, byte_count, _ = HEADER.unpack_from(geometry)
    if magic != b"SGMESH1\0" or version != 2 or stride != RECORD.size or HEADER.size + byte_count != len(geometry):
        raise ValueError("Unexpected broadleaf mesh format")
    vertices = list(RECORD.iter_unpack(geometry[HEADER.size:]))
    assert len(vertices) == count
    rows = [row for row in vertices if row[16] == 0.]
    assert len(rows) % 3 == 0
    old_rows = len(rows)

    metadata = json.loads((MODELS / "manifest.json").read_text(encoding="utf-8"))
    asset = next(asset for asset in metadata["assets"] if asset["file"] == SOURCE.name)
    pivot = Vector(asset["pivot_blender"])
    scale = asset["scale_from_source"]
    randomizer = random.Random(73128)

    def runtime(position):
        p = (Vector(position) - pivot) * scale
        return Vector((p.x, p.z, -p.y))

    for index, tip in enumerate(CROWN_TIPS):
        # Split near the last two segments of each existing thick limb.
        end = runtime(tip)
        lower = runtime((tip[0] * .8, tip[1] * .8, tip[2] - .13))
        axis = (end - lower).normalized()
        outward = Vector((end.x, 0, end.z))
        if outward.length < .045:
            outward = Vector((.2, 0, -.5))
        outward.normalize()
        lateral = Vector((outward.z, 0, -outward.x))
        pigment = (.42 + .026 * (index % 3), .264 + .013 * (index % 4), .136 + .008 * (index % 2))
        for fork in range(3):
            sign = -1 if (index + fork) % 2 else 1
            start = lower.lerp(end, [.16, .46, .71][fork])
            aim = (outward * (.42 + .18 * fork) + lateral * sign * (.61 - .095 * fork)
                   + Vector((0, .44 + .29 * randomizer.random(), 0))).normalized()
            length = randomizer.uniform(.139, .235) * (1. - .085 * fork)
            elbow = start + aim * length * .48 + axis * .010
            tip_point = start + aim * length + Vector((0, .026, 0)) + lateral * sign * .012
            append_branch(rows, [start, elbow, tip_point], [.013, .0073, .0015], pigment)
            child_aim = (aim * .67 - lateral * sign * .57 + Vector((0, .33, 0))).normalized()
            child_length = randomizer.uniform(.064, .111)
            append_branch(rows, [elbow, elbow + child_aim * child_length * .52,
                                 elbow + child_aim * child_length + Vector((0,.009,0))],
                          [.006, .0033, .00095], pigment, sides=5)
        extension = end + (axis + Vector((0,.56,0))).normalized() * randomizer.uniform(.083,.144)
        append_branch(rows, [lower.lerp(end,.8), end, extension], [.009, .0054, .0011], pigment, sides=6)

    assert all(math.isfinite(component) for row in rows for component in row)
    assert len(rows) // 3 < 2400
    payload = b"".join(RECORD.pack(*row) for row in rows)
    DESTINATION.write_bytes(HEADER.pack(magic, version, stride, len(rows), len(payload), checksum(payload)) + payload)
    print(f"winter broadleaf triangles={len(rows) // 3}, retained bark triangles={old_rows // 3}")
    return rows


def render(rows):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    vertices = [(row[0], -row[2], row[1]) for row in rows]
    geometry = bpy.data.meshes.new("Leafless broadleaf")
    geometry.from_pydata(vertices, [], [(i, i+1, i+2) for i in range(0, len(rows), 3)])
    geometry.update()
    for face in geometry.polygons:
        face.use_smooth = True
    geometry.normals_split_custom_set([(row[3], -row[5], row[4]) for row in rows])
    color = geometry.color_attributes.new(name="Bark pigment", type="BYTE_COLOR", domain="CORNER")
    color.data.foreach_set("color_srgb", [value for row in rows for value in (*row[6:9], 1.)])
    geometry.color_attributes.active_color = color
    tree = bpy.data.objects.new("Winter broadleaf", geometry)
    scene.collection.objects.link(tree)
    bpy.ops.object.camera_add(location=(2,-3,2))
    camera = bpy.context.object
    camera.rotation_euler = (Vector((0,0,.57))-camera.location).to_track_quat("-Z","Y").to_euler()
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 1.55
    scene.camera = camera
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.color_type = "VERTEX"
    scene.display.shading.light = "STUDIO"
    scene.world = bpy.data.worlds.new("Neutral winter preview")
    scene.world.color = (.24, .26, .22)
    scene.display.shading.show_cavity = True
    scene.display.shading.cavity_type = "BOTH"
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x = 640
    scene.render.resolution_y = 640
    scene.render.resolution_percentage = 100
    output = ROOT / "x64/ItemIconBake/winter-broadleaf.png"
    output.parent.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(output)
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    render(build())