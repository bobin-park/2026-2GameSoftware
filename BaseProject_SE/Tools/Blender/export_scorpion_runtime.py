"""Export the supplied Scorpion.blend without saving changes to its authoring scene.

Uses the existing SGMESH v2 instancing path: shared poses, UVs and a
1024px base/roughness + tangent-normal material. No runtime mesh rebuilding.
Run with Blender --background --python Tools/Blender/export_scorpion_runtime.py.
"""
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib

import bpy
from mathutils import Matrix, Vector
import numpy as np


ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Art/Blender/Scorpion/Scorpion.blend"
OUT = ROOT / "SimpleGame/Assets/Models/Environment_v2"
REVIEW = ROOT / "Art/Blender/Scorpion/Runtime"
COLLECTIONS = {"Trunk", "Armor plates", "Face", "Tail", "Pedipalps", "Walking legs"}
POSES = ("idle", "walk-a", "walk-b", "windup", "sting", "recover")
TAIL_BEND = {
    "windup": (-.20, -.03, -.04, -.07, -.10, -.09, -.05),
    # Extend the proximal segments forward while keeping the hook aimed down.
    "sting": (.91, .06, .03, .01, .04, .07, .14),
    "recover": (.30, .02, .02, .03, .05, .07, .09),
}
SIZE = 1024


def checksum(data):
    result = 14695981039346656037
    for byte in data:
        result = ((result ^ byte) * 1099511628211) & 0xffffffffffffffff
    return result


def png(path, pixels):
    """Write raw RGBA without view-transform, premultiplication or color-space conversion."""
    data = np.rint(np.clip(pixels, 0, 1) * 255).astype(np.uint8)
    def chunk(kind, payload):
        return (struct.pack(">I", len(payload)) + kind + payload +
                struct.pack(">I", zlib.crc32(kind + payload)))
    raw = b"".join(b"\0" + row.tobytes() for row in data[::-1])
    path.write_bytes(b"\x89PNG\r\n\x1a\n" +
                     chunk(b"IHDR", struct.pack(">2I5B", SIZE, SIZE, 8, 6, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(raw, 8)) + chunk(b"IEND", b""))


def texture(name):
    image = bpy.data.images[name].copy()
    image.colorspace_settings.name = "Non-Color"
    image.scale(SIZE, SIZE)
    values = np.empty(SIZE * SIZE * 4, dtype=np.float32)
    image.pixels.foreach_get(values)
    bpy.data.images.remove(image)
    return values.reshape(SIZE, SIZE, 4)


def pack_material():
    base = texture("Scorpion_BaseColor")
    orm = texture("Scorpion_ORM")
    normal = texture("Scorpion_Normal")
    # Source ORM: R=occlusion, G=roughness, B=metalness (dielectric shell).
    linear = np.where(base[:, :, :3] <= .04045, base[:, :, :3] / 12.92,
                      ((base[:, :, :3] + .055) / 1.055) ** 2.4)
    linear *= (.82 + .18 * orm[:, :, 0:1])
    base[:, :, :3] = np.where(linear <= .0031308, linear * 12.92,
                              1.055 * linear ** (1 / 2.4) - .055)
    base[:, :, 3] = orm[:, :, 1]
    vectors = normal[:, :, :3] * 2 - 1
    lengths = np.linalg.norm(vectors, axis=2, keepdims=True)
    vectors = np.where(lengths > 1e-6, vectors / np.maximum(lengths, 1e-6), (0, 0, 1))
    normal[:, :, :3] = vectors * .5 + .5
    normal[:, :, 3] = .5  # Source has no height map; do not invent height from normals.
    png(OUT / "scorpion_color_rough.png", base)
    png(OUT / "scorpion_normal_height.png", normal)
    return base


def posed_matrix(obj, pose):
    matrix = obj.matrix_world.copy()
    pivot = matrix.translation.copy()
    if obj.name.startswith("Walking leg") and pose in ("walk-a", "walk-b"):
        side = -1 if obj.name.endswith(".L") else 1
        index = int(obj.name.split()[2].split(".")[0])
        phase = (1 if (index + (side > 0)) % 2 else -1) * (1 if pose == "walk-a" else -1)
        # Alternating tetrapod gait. Rotation at the actual hip keeps the attachment fixed.
        swing = Matrix.Rotation(phase * side * .12, 4, "Z")
        lift = Matrix.Rotation(side * -.065 if phase > 0 else 0, 4, "Y")
        matrix = Matrix.Translation(pivot) @ swing @ lift @ Matrix.Translation(-pivot) @ matrix
    if pose in TAIL_BEND:
        tail = list(bpy.data.collections["Tail"].objects)
        if obj in tail:
            bend = Matrix.Identity(4)
            for index, segment in enumerate(tail):
                joint = segment.matrix_world.translation.copy()
                if index:
                    joint = joint.lerp(tail[index - 1].matrix_world.translation, .5)
                bend = (bend @ Matrix.Translation(joint) @
                        Matrix.Rotation(TAIL_BEND[pose][index], 4, "X") @ Matrix.Translation(-joint))
                if segment == obj:
                    break
            extended = bend @ matrix
            reach = {"windup": 0., "sting": 1.65, "recover": .72}[pose]
            # Offset grows from the low tail base toward the distal rings. Use the
            # same source-space height for every ring to carry the joints forward.
            base_height = tail[0].matrix_world.translation.z
            extended[1] -= reach * (matrix[2] - Vector((0, 0, 0, base_height)))
            matrix = extended
        if "movable finger" in obj.name:
            side = -1 if obj.name.endswith(".L") else 1
            closure = {"windup": .10, "sting": -.16, "recover": -.06}[pose]
            matrix = (Matrix.Translation(pivot) @ Matrix.Rotation(side * closure, 4, "Z") @
                      Matrix.Translation(-pivot) @ matrix)
    return matrix


def to_game(v):
    return Vector((v.x, v.z, -v.y))


def export_pose(objects, pose, pivot, scale, base):
    rows = []
    repairs = 0
    skipped = 0
    for obj in objects:
        mesh = obj.data
        mesh.calc_loop_triangles()
        mesh.calc_tangents(uvmap=mesh.uv_layers.active.name)
        matrix = posed_matrix(obj, pose)
        linear = matrix.to_3x3()
        normal_matrix = linear.inverted().transposed()
        mirrored = linear.determinant() < 0
        for triangle in mesh.loop_triangles:
            loops = list(triangle.loops)
            if mirrored:
                loops.reverse()
            tri = []
            for loop in loops:
                p = to_game((matrix @ mesh.vertices[mesh.loops[loop].vertex_index].co - pivot) * scale)
                n = normal_matrix @ mesh.corner_normals[loop].vector
                if n.length_squared < 1e-12:
                    n = normal_matrix @ triangle.normal
                    repairs += 1
                n.normalize()
                tangent = linear @ mesh.loops[loop].tangent
                tangent -= n * tangent.dot(n)
                if tangent.length_squared < 1e-12:
                    tangent = (Vector((0, 0, 1)) if abs(n.z) < .9 else Vector((1, 0, 0))).cross(n)
                    repairs += 1
                tangent.normalize()
                n, tangent = to_game(n), to_game(tangent)
                uv = mesh.uv_layers.active.data[loop].uv
                x = min(SIZE - 1, max(0, int(uv.x * SIZE)))
                y = min(SIZE - 1, max(0, int(uv.y * SIZE)))
                color = base[y, x, :3]  # Meaningful color fallback if texture files are missing.
                sign = mesh.loops[loop].bitangent_sign * (-1 if mirrored else 1)
                tri.append((*p, *n, *color, 0., *uv, *tangent, sign or 1., 4.))
            a, b, c = (Vector(row[:3]) for row in tri)
            if (b - a).cross(c - a).length_squared <= 1e-16:
                skipped += 1
            else:
                rows.extend(tri)
    data = np.array(rows, dtype="<f4")
    assert 0 < len(rows) <= 90000 and len(rows) % 3 == 0
    assert np.isfinite(data).all() and np.abs(data[:, :3]).max() < 2
    assert np.max(np.abs(np.linalg.norm(data[:, 3:6], axis=1) - 1)) < .001
    assert np.max(np.abs(np.sum(data[:, 3:6] * data[:, 12:15], axis=1))) < .001
    payload = data.tobytes()
    name = "scorpion-" + pose + ".sgmesh"
    (OUT / name).write_bytes(struct.pack("<8sIIIIQ", b"SGMESH1\0", 2, 68, len(rows),
                                        len(payload), checksum(payload)) + payload)
    return dict(file=name, triangles=len(rows) // 3, vertices=len(rows), bytes=32 + len(payload),
                minimum=data[:, :3].min(axis=0).tolist(), maximum=data[:, :3].max(axis=0).tolist(),
                repaired_normals_tangents=repairs, skipped_degenerate_triangles=skipped)


def main():
    original_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    OUT.mkdir(parents=True, exist_ok=True)
    REVIEW.mkdir(parents=True, exist_ok=True)
    objects = sorted((o for o in bpy.data.objects if o.type == "MESH" and
                      any(c.name in COLLECTIONS for c in o.users_collection)), key=lambda o: o.name)
    assert len(objects) == 39, "Unexpected source: inspect collection membership before export"
    # Tangent generation requires triangles/quads; apply only in this unsaved scene.
    for obj in objects:
        bpy.context.view_layer.objects.active = obj
        modifier = obj.modifiers.new("Runtime UV triangulation", "TRIANGULATE")
        if hasattr(modifier, "keep_custom_normals"):
            modifier.keep_custom_normals = True
        bpy.ops.object.modifier_apply(modifier=modifier.name)
    points = [obj.matrix_world @ v.co for obj in objects for v in obj.data.vertices]
    minimum = Vector(tuple(min(p[i] for p in points) for i in range(3)))
    maximum = Vector(tuple(max(p[i] for p in points) for i in range(3)))
    # Pivot under the body's center, not the moving sting or claw bounds.
    pivot = Vector((0, 0, minimum.z))
    scale = 1.2 / max((maximum - minimum).x, (maximum - minimum).y)
    tail = list(bpy.data.collections["Tail"].objects)
    tip = next(obj for obj in tail if obj.name.startswith("Telson"))
    strike_tip = max(-(posed_matrix(tip, "sting") @ v.co).y for v in tip.data.vertices)
    front = max(-(posed_matrix(obj, "sting") @ v.co).y
                for obj in objects if obj not in tail for v in obj.data.vertices)
    clearance = (strike_tip - front) * scale
    assert clearance > .04, "Stinger must extend past both pincers at impact"
    print(f"Stinger clearance ahead of pincers: {clearance:.3f} mesh units", flush=True)
    base = pack_material()
    assets = [export_pose(objects, pose, pivot, scale, base) for pose in POSES]
    manifest = dict(source=SOURCE.relative_to(ROOT).as_posix(), source_sha256=original_hash,
                    source_saved=False, coordinate_transform="Blender (x,y,z) -> game (x,z,-y)",
                    forward="+Z", scale_from_source=scale, pivot_blender=list(pivot),
                    format="SGMESH1", version=2, material_layer=4, texture_size=SIZE,
                    animation="idle / alternating walking poses / articulated tail windup, sting and recovery",
                    assets=assets, game_render_verified=False, performance_verified=False)
    assert hashlib.sha256(SOURCE.read_bytes()).hexdigest() == original_hash
    (OUT / "scorpion-manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print("SCORPION_EXPORTED", json.dumps(manifest))


if __name__ == "__main__":
    main()
