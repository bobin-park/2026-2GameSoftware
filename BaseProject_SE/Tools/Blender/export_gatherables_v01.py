"""Export approved fibre/clay/mushroom collections without changing the art source."""
import bpy
import hashlib
import json
import math
import struct
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Gatherables_v02/Woodland_Gatherables_v02.blend'
OUT = ROOT / 'SimpleGame/Assets/Models/Gatherables_v1'
OUT.mkdir(parents=True, exist_ok=True)
SPECS = [('01_PlantFiber', 'plant-fiber', .75),
         ('03_ClayDeposit', 'clay', .75),
         ('04_MushroomPatch', 'mushroom', .28)]
digest = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
reports = []


def checksum(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    return value


def srgb(value):
    return 12.92 * value if value <= .0031308 else 1.055 * value ** (1 / 2.4) - .055


for collection, name, ratio in SPECS:
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    triangles = []
    for obj in bpy.data.collections[collection].objects:
        # These small authoring details remain in the source and the rendered icon.
        if ('central vein' in obj.name or obj.name.startswith('Radial underside gill') or
                obj.name.startswith(('Organic earth patch', 'Soft moss'))):
            continue
        if len(obj.data.polygons) > 100:
            modifier = obj.modifiers.new('Shared gatherable runtime reduction', 'DECIMATE')
            modifier.ratio = ratio
        evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        matrix = evaluated.matrix_world
        normal_matrix = matrix.to_3x3().inverted().transposed()
        for triangle in mesh.loop_triangles:
            base = mesh.materials[triangle.material_index].diffuse_color[:3]
            row = []
            for index, loop in zip(triangle.vertices, triangle.loops):
                p = matrix @ mesh.vertices[index].co
                n = (normal_matrix @ mesh.corner_normals[loop].vector).normalized()
                pigment = .93 + .07 * math.sin(p.x * 31 + p.y * 43 + p.z * 37)
                rgb = [srgb(max(0, min(1, channel * pigment))) for channel in base]
                row.append((p, n, rgb))
            triangles.append(row)
        evaluated.to_mesh_clear()
    positions = [p for triangle in triangles for p, _, _ in triangle]
    low = Vector([min(p[i] for p in positions) for i in range(3)])
    high = Vector([max(p[i] for p in positions) for i in range(3)])
    source_collection = bpy.data.collections[collection]
    pivot = Vector((source_collection.get('runtime_center_x', (low.x + high.x) / 2),
                    source_collection.get('runtime_center_y', (low.y + high.y) / 2), low.z))
    scale = source_collection.get('runtime_scale', .95 / max(high.x - low.x, high.y - low.y, high.z - low.z))
    records = []
    degenerate_triangles_skipped = 0
    for triangle in triangles:
        face = []
        for p, n, rgb in triangle:
            p = (p - pivot) * scale
            # Inspect the actual float32 positions the game loader will receive.
            face.append(struct.unpack('<10f', struct.pack('<10f', p.x, p.z, -p.y, n.x, n.z, -n.y, *rgb, 0.)))
        a, b, c = [Vector(vertex[:3]) for vertex in face]
        if (b - a).cross(c - a).length_squared <= 1e-16:
            degenerate_triangles_skipped += 1
            continue
        records.extend(face)
    payload = b''.join(struct.pack('<10f', *record) for record in records)
    header = struct.pack('<8sIIIIQ', b'SGMESH1\0', 1, 40, len(records), len(payload), checksum(payload))
    (OUT / (name + '.sgmesh')).write_bytes(header + payload)
    assert 0 < len(records) <= 90000
    assert all(math.isfinite(value) for record in records for value in record)
    reports.append(dict(file=name + '.sgmesh', collection=collection, source_sha256=digest,
                        vertices=len(records), triangles=len(records) // 3, bytes=len(header + payload),
                        degenerate_triangles_skipped=degenerate_triangles_skipped,
                        minimum=[min(v[i] for v in records) for i in range(3)],
                        maximum=[max(v[i] for v in records) for i in range(3)],
                        scale_from_source=scale, pivot_blender=list(pivot)))

# Render a three-cell atlas directly from the approved Blender source.
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene = bpy.context.scene
for collection in bpy.data.collections:
    if collection.name != 'Presentation_NOT_EXPORT':
        collection.hide_render = collection.name not in [spec[0] for spec in SPECS]
for obj in bpy.data.collections['Presentation_NOT_EXPORT'].objects:
    if obj.type in {'MESH', 'FONT'}:
        obj.hide_render = True
for i, (name, _, _) in enumerate(SPECS):
    collection = bpy.data.collections[name]
    points = [obj.matrix_world @ Vector(corner) for obj in collection.objects for corner in obj.bound_box]
    center = (min(p.x for p in points) + max(p.x for p in points)) / 2
    for obj in collection.objects:
        obj.location.x += (i - 1) * 2.25 - center
camera = scene.camera
target = Vector((0, 0, .55))
camera.location = target + Vector((0, -9, 7))
camera.rotation_euler = (target - camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.ortho_scale = 6.75
scene.render.resolution_x = 768
scene.render.resolution_y = 256
scene.render.resolution_percentage = 100
scene.render.film_transparent = True
scene.cycles.samples = 32
icon = ROOT / 'SimpleGame/Assets/UI/Items/gatherables-v1.png'
icon.parent.mkdir(parents=True, exist_ok=True)
scene.render.filepath = str(icon)
bpy.ops.render.render(write_still=True)
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest() == digest
(OUT / 'manifest.json').write_text(json.dumps(reports, indent=2) + '\n', encoding='utf-8')
print('GATHERABLE_EXPORT_OK', reports, flush=True)
