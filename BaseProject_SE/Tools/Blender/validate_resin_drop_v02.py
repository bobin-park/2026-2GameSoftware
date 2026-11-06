"""Reopen resin art source and inspect evaluated geometry without changing it."""
import bpy
import hashlib
import json
import math
from pathlib import Path

root = Path(__file__).resolve().parents[2]
folder = root / 'Art/Blender/ResinDrop_v02'
source = folder / 'Woodland_Resin_Drop_v02.blend'
digest = hashlib.sha256(source.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(source))
objects = bpy.data.collections['Resin_Drop_Bowl'].objects
triangles = 0
for obj in objects:
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    assert mesh and len(mesh.vertices) > 0
    assert all(math.isfinite(value) for vertex in mesh.vertices for value in vertex.co)
    mesh.calc_loop_triangles()
    triangles += len(mesh.loop_triangles)
    assert len(mesh.materials) > 0
    evaluated.to_mesh_clear()
assert len([obj for obj in objects if obj.name.startswith('Irregular amber resin chunk')]) == 4
assert bpy.data.objects.get('Shallow wooden collection bowl')
assert hashlib.sha256(source.read_bytes()).hexdigest() == digest
report = dict(source_sha256=digest, objects=len(objects), triangles=triangles,
              source_reopened=True, game_applied=False, scope=bpy.context.scene['scope'])
(folder / 'validation.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
print('RESIN_DROP_NATIVE_VALIDATION_OK', report, flush=True)
