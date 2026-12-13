"""Export the editable village houses as shared ground-prop meshes."""

import math
from pathlib import Path
import struct

import bpy
from mathutils import Vector
from mathutils.noise import noise


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "SimpleGame/Assets/Models/Environment_v1"


def reduced_grid(columns, rows, column_step, row_step, offset=0, reverse=False, material=0):
    row_indices = [*range(0, rows, row_step), rows]
    column_indices = [*range(0, columns, column_step), columns]
    for low, high in zip(row_indices, row_indices[1:]):
        for left, right in zip(column_indices, column_indices[1:]):
            a = offset + low * (columns + 1) + left
            b = offset + low * (columns + 1) + right
            c = offset + high * (columns + 1) + right
            d = offset + high * (columns + 1) + left
            if reverse:
                yield (a, c, b), material
                yield (a, d, c), material
            else:
                yield (a, b, c), material
                yield (a, c, d), material


def mesh_triangles(obj, data):
    if obj.name.startswith("Interior thatch liner"):
        yield from reduced_grid(224, 10, 4, 5, reverse=True)
        return
    if obj.name.startswith("Thatch course"):
        yield from reduced_grid(224, 10, 4, 3)
        return
    if obj.name.startswith("Projecting thatch entrance hood"):
        columns, rows = 62, 14
        underside = (columns + 1) * (rows + 1)
        yield from reduced_grid(columns, rows, 2, 3)
        yield from reduced_grid(columns, rows, 2, 3, offset=underside, reverse=True, material=1)
        for left in range(0, columns, 2):
            right = left + 2
            yield (right, left, underside + left), 1
            yield (right, underside + left, underside + right), 1
        return
        return
    if obj.name.startswith("Jute cinch"):
        sides = 7
        rings = [*range(0, 176, 8), 176]
        for low, high in zip(rings, rings[1:]):
            for side, next_side in ((0, 2), (2, 4), (4, 6), (6, 0)):
                a, b = low * sides + side, low * sides + next_side
                c, d = high * sides + next_side, high * sides + side
                yield (a, b, c), (low // 4 + side) % 4 == 0
                yield (a, c, d), (low // 4 + side) % 4 == 0
        return
    if obj.name.startswith(("Loose straw fibers", "Loose strands hanging", "Straw wrapped", "Folded straw")):
        ring_count = 3 if obj.name.startswith("Straw wrapped") else 4
        vertices_per_stem = ring_count * 3
        faces_per_stem = (ring_count - 1) * 3
        for start in range(0, len(data.vertices), 12 * vertices_per_stem):
            material = data.polygons[(start // vertices_per_stem) * faces_per_stem].material_index
            for ring in range(ring_count - 1):
                a = start + ring * 3
                yield (a, a + 2, a + 3), material
                yield (a + 2, a + 5, a + 3), material
        return
    data.calc_loop_triangles()
    for triangle in data.loop_triangles:
        yield tuple(triangle.vertices), triangle.material_index


def game_vector(vector):
    return Vector((vector.x, vector.z, -vector.y))


def export(stage, name, scale):
    source = ROOT / f"Art/Blender/VillageHouse_Stage{stage:02}"
    bpy.ops.wm.open_mainfile(filepath=str(source / f"VillageHouse_Stage{stage:02}.blend"))
    asset = next(c for c in bpy.context.scene.collection.children if c.name.startswith("Village House"))
    depsgraph = bpy.context.evaluated_depsgraph_get()
    ground = min((obj.matrix_world @ vertex.co).z for obj in asset.all_objects for vertex in obj.data.vertices)
    origin = Vector((0.0, ground, 0.0))
    payload = bytearray()
    for obj in asset.all_objects:
        # Keep the bevels on the focal entry pieces. Repeated roof shakes and wall
        # panels already carry irregular silhouettes in their base meshes.
        use_bevel = stage == 1 and obj.name.startswith(("Door jamb", "Door lintel", "Threshold"))
        evaluated = obj.evaluated_get(depsgraph) if use_bevel else obj
        data = evaluated.to_mesh() if use_bevel else obj.data
        try:
            colors = []
            grains = []
            for material in data.materials:
                ramp = next((node.color_ramp for node in material.node_tree.nodes
                             if node.type == "VALTORGB"), None)
                linear = ramp.evaluate(.53) if ramp else material.diffuse_color
                colors.append(tuple(min(1, channel) ** (1 / 2.2) for channel in linear[:3]))
                grains.append(ramp is not None)
            positions = [(game_vector(obj.matrix_world @ vertex.co) - origin) * scale for vertex in data.vertices]
            coordinates = [vertex.co for vertex in data.vertices]
            normal_rotation = obj.matrix_world.to_3x3().inverted().transposed()
            smooth = bool(data.polygons and data.polygons[0].use_smooth and "fibers" not in obj.name)
            for indices, material in mesh_triangles(obj, data):
                a, b, c = (positions[index] for index in indices)
                normal = (b - a).cross(c - a)
                if normal.length_squared <= 1e-15:
                    continue
                normal.normalize()
                for index in indices:
                    position = positions[index]
                    point = coordinates[index]
                    tint = 1.0
                    if grains[material]:
                        if stage == 0 and obj.name.startswith(("Thatch course", "Interior thatch liner")):
                            angle = math.atan2(point.x, -point.y)
                            tint += .11 * noise(Vector((angle * 124, point.z * 7, 1.4)))
                        elif stage == 1:
                            tint += .12 * noise(Vector((point.x * 4, point.y * 65, point.z * 65)))
                    shade_normal = normal
                    if smooth:
                        candidate = game_vector(normal_rotation @ data.vertices[index].normal).normalized()
                        if normal.dot(candidate) > .2:
                            shade_normal = candidate
                    color = (min(1.0, channel * tint) for channel in colors[material])
                    payload.extend(struct.pack("<10f", *position, *shade_normal, *color, 0.0))
        finally:
            if use_bevel:
                evaluated.to_mesh_clear()
    count = len(payload) // 40
    if not 0 < count <= 90000:
        raise RuntimeError(f"{name}: {count} vertices exceed the game mesh budget")
    checksum = 14695981039346656037
    for byte in payload:
        checksum = ((checksum ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    header = struct.pack("<8sIIIIQ", b"SGMESH1\0", 1, 40, count, len(payload), checksum)
    (OUTPUT / name).write_bytes(header + payload)
    print(f"{name}: {count // 3} triangles")


if __name__ == "__main__":
    export(0, "village-house-thatch.sgmesh", .178)
    export(1, "village-house-timber.sgmesh", .204)
