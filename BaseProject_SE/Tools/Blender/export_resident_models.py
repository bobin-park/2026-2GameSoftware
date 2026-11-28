"""Export the three resident meshes from the shared Idle scene."""
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_scorpion_runtime import checksum, to_game

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "SimpleGame/Assets/Models/Environment_v2"
SOURCE = ROOT / "Art/Blender/VillageNpcIdle_v08/VillageNpcIdle_v08.blend"


def export_resident(name):
    objects = [obj for obj in bpy.data.collections[name].objects if obj.type == "MESH"]
    rig = next(obj for obj in bpy.data.collections[name].objects if obj.type == "ARMATURE")
    graph = bpy.context.evaluated_depsgraph_get()
    for obj in objects:
        faces = len(obj.evaluated_get(graph).data.polygons)
        if faces > 800:
            reduction = obj.modifiers.new("Runtime mesh budget", "DECIMATE")
            reduction.ratio = min(1, 900 / faces)
    bpy.context.view_layer.update()
    graph = bpy.context.evaluated_depsgraph_get()
    rows = []
    for obj in objects:
        evaluated = obj.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        matrix = evaluated.matrix_world
        normals = matrix.to_3x3().inverted().transposed()
        mesh.calc_loop_triangles()
        for triangle in mesh.loop_triangles:
            polygon = mesh.polygons[triangle.polygon_index]
            material = mesh.materials[polygon.material_index] if mesh.materials else None
            color = tuple(c ** (1 / 2.2) for c in material.diffuse_color[:3]) if material else (.72,) * 3
            points = [matrix @ mesh.vertices[index].co for index in triangle.vertices]
            if (points[1] - points[0]).cross(points[2] - points[0]).length_squared < 1e-14:
                continue
            for index, corner in enumerate(triangle.loops):
                normal = to_game((normals @ mesh.corner_normals[corner].vector).normalized())
                point = to_game(points[index] - rig.location)
                rows.append((point, normal, color))
        evaluated.to_mesh_clear()

    floor = min(point.y for point, _, _ in rows)
    payload = bytearray()
    for point, normal, color in rows:
        position = point - Vector((0, floor, 0))
        axis = Vector((0, 1, 0)) if abs(normal.y) < .9 else Vector((1, 0, 0))
        tangent = axis.cross(normal).normalized()
        payload.extend(struct.pack("<17f", *position, *normal, *color, 0, 0, 0, *tangent, 1, 0))
    assert 0 < len(rows) <= 90000 and len(rows) % 3 == 0
    header = struct.pack("<8sIIIIQ", b"SGMESH1\0", 2, 68, len(rows), len(payload), checksum(payload))
    (OUT / f"resident-{name.lower()}.sgmesh").write_bytes(header + payload)
    print(f"{name}: {len(rows) // 3} triangles", flush=True)


if __name__ == "__main__":
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    bpy.context.scene.frame_set(1)
    for name in ("Bear", "Rabbit", "Meerkat"):
        export_resident(name)
