"""Export shared pillbug poses with vertex colors for the SGMESH renderer."""
import math
from pathlib import Path
import struct

import bpy
from mathutils import Vector, noise

from export_scorpion_runtime import checksum, to_game


ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "SimpleGame/Assets/Models/Environment_v2"
SOURCE = ROOT / "Art/Blender/JadePillbug/JadePillbug.blend"
POSES = (("idle", 1, 0), ("walk-a", 1, 1), ("walk-b", 1, -1),
         ("curl-a", 17, 0), ("curl-b", 24, 0), ("ball", 32, 0))


def export_pose(name, frame, stride, objects):
    scene = bpy.context.scene
    scene.frame_set(frame)
    if stride:
        for index in range(7):
            for side in (-1, 1):
                hip = bpy.data.objects[f"Hip {index:02d}.{side}"]
                phase = stride * side * (-1) ** index
                hip.rotation_euler.x += phase * .22
                hip.location.z += .08 * max(0, phase)
    bpy.context.view_layer.update()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    rows = []
    floor = math.inf
    for obj in objects:
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        matrix = evaluated.matrix_world
        linear = matrix.to_3x3()
        normal_matrix = linear.inverted().transposed()
        mesh.calc_loop_triangles()
        for tri in mesh.loop_triangles:
            points = [matrix @ mesh.vertices[i].co for i in tri.vertices]
            if (points[1] - points[0]).cross(points[2] - points[0]).length_squared < 1e-14:
                continue
            material = mesh.materials[mesh.polygons[tri.polygon_index].material_index]
            color = material.diffuse_color[:3]
            order = (0, 2, 1) if linear.determinant() < 0 else (0, 1, 2)
            for i in order:
                corner = tri.loops[i]
                vertex = mesh.vertices[tri.vertices[i]].co
                variation = 1 + .19 * noise.noise_vector(vertex * 7)[0] if color[0] > .02 else 1
                rgb = tuple(min(1, (c * variation) ** (1 / 2.2)) for c in color)
                normal = normal_matrix @ mesh.corner_normals[corner].vector
                if normal.length_squared < 1e-12:
                    normal = normal_matrix @ tri.normal
                point = to_game(points[i])
                floor = min(floor, point.y)
                rows.append((point, to_game(normal.normalized()), rgb))
        evaluated.to_mesh_clear()

    scale = .5
    pivot = Vector((0, floor, 0))
    payload = bytearray()
    for point, normal, rgb in rows:
        position = (point - pivot) * scale
        assert max(map(abs, position)) < 2 and abs(normal.length_squared - 1) < .001
        payload.extend(struct.pack("<10f", *position, *normal, *rgb, 0))
    assert 0 < len(rows) <= 90000 and len(rows) % 3 == 0
    header = struct.pack("<8sIIIIQ", b"SGMESH1\0", 1, 40, len(rows), len(payload), checksum(payload))
    (OUT / f"pillbug-{name}.sgmesh").write_bytes(header + payload)
    print(f"pillbug {name}: {len(rows) // 3} triangles", flush=True)


if __name__ == "__main__":
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    collections = ("01 | Dorsal armour", "02 | Walking limbs", "03 | Head and sternites")
    objects = sorted((obj for name in collections for obj in bpy.data.collections[name].objects
                      if obj.type == "MESH"), key=lambda obj: obj.name)
    for obj in objects:
        if len(obj.data.polygons) > 80:
            reduction = obj.modifiers.new("Runtime triangle budget", "DECIMATE")
            reduction.ratio = .13
    for pose in POSES:
        export_pose(*pose, objects)
