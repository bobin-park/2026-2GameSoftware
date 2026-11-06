"""Export approved drop geometry to shared v1 meshes and render the resin UI icon."""
import bpy
import hashlib
import json
import math
import struct
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'SimpleGame/Assets/Models/TreeDrops_v1'
OUT.mkdir(parents=True, exist_ok=True)
reports = []


def checksum(payload):
    value = 14695981039346656037
    for byte in payload:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    return value


def srgb(value):
    return 12.92 * value if value <= .0031308 else 1.055 * value ** (1/2.4) - .055


for source, collection, name in [
    ('Art/Blender/ResinDrop_v02/Woodland_Resin_Drop_v02.blend','Resin_Drop_Bowl','resin'),
    ('Art/Blender/Gatherables_v01/Woodland_Gatherables_v01.blend','02_FallenTwig','twig')]:
    path = ROOT / source
    original_hash = hashlib.sha256(path.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(path))
    triangles = []
    for obj in bpy.data.collections[collection].objects:
        if obj.name.startswith(('Organic earth patch','Soft moss')):
            continue
        if obj.type == 'MESH' and len(obj.data.polygons) > 200:
            reduction = obj.modifiers.new('Shared drop runtime reduction', 'DECIMATE')
            reduction.ratio = .4
        evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        transform = evaluated.matrix_world
        normal_transform = transform.to_3x3().inverted().transposed()
        for triangle in mesh.loop_triangles:
            material = mesh.materials[triangle.material_index]
            base = material.diffuse_color[:3]
            corners = []
            for index,loop in zip(triangle.vertices,triangle.loops):
                p = transform @ mesh.vertices[index].co
                n = (normal_transform @ mesh.corner_normals[loop].vector).normalized()
                grain = .94 + .06 * math.sin(p.x * 47 + p.y * 53 + p.z * 79)
                rgb = [srgb(max(0, min(1, c * grain))) for c in base]
                corners.append((p,n,rgb))
            triangles.append(corners)
        evaluated.to_mesh_clear()
    points = [v[0] for triangle in triangles for v in triangle]
    low = Vector([min(p[i] for p in points) for i in range(3)])
    high = Vector([max(p[i] for p in points) for i in range(3)])
    pivot = Vector(((low.x+high.x)/2,(low.y+high.y)/2,low.z))
    scale = .9 / max(high.x-low.x, high.y-low.y, high.z-low.z)
    records = []
    for triangle in triangles:
        for p,n,rgb in triangle:
            p = (p-pivot)*scale
            records.append((p.x,p.z,-p.y,n.x,n.z,-n.y,*rgb,0.))
    payload = b''.join(struct.pack('<10f',*record) for record in records)
    header = struct.pack('<8sIIIIQ', b'SGMESH1\0',1,40,len(records),len(payload),checksum(payload))
    (OUT/(name+'.sgmesh')).write_bytes(header+payload)
    assert len(records) <= 90000
    assert all(math.isfinite(value) for record in records for value in record)
    assert hashlib.sha256(path.read_bytes()).hexdigest() == original_hash
    reports.append(dict(file=name+'.sgmesh',source=source,source_sha256=original_hash,
                        vertices=len(records),triangles=len(triangles),bytes=len(header+payload),
                        material_scope='opaque display vertex colours; Blender transmission stays in icon/source'))
    if name == 'resin':
        scene = bpy.context.scene
        for obj in bpy.data.collections['Presentation_NOT_EXPORT'].objects:
            if obj.type == 'MESH':
                obj.hide_render = True
        scene.render.film_transparent = True
        scene.render.resolution_x = scene.render.resolution_y = 256
        scene.render.resolution_percentage = 100
        scene.cycles.samples = 48
        icon = ROOT/'SimpleGame/Assets/UI/Items/resin-bowl-v2.png'
        icon.parent.mkdir(parents=True,exist_ok=True)
        scene.render.filepath = str(icon)
        bpy.ops.render.render(write_still=True)
(OUT/'manifest.json').write_text(json.dumps(reports,indent=2)+'\n',encoding='utf-8')
print('TREE_DROP_EXPORT_OK',reports,flush=True)
