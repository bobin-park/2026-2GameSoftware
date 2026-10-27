"""Check saved native study; does not validate gameplay or final animation."""
import bpy
import bmesh
import json
import math
from pathlib import Path

root = Path(__file__).resolve().parents[2]
out = root / 'Art/Blender/Monkey_Reference_Restart'
bpy.ops.wm.open_mainfile(filepath=str(out / 'Monkey_Reference_Restart.blend'))
rig = bpy.data.objects['Monkey_Restart_Rig']
assert len(rig.data.bones) == 12
body = bpy.data.objects['Single oval body with connected limbs']
bm = bmesh.new()
bm.from_mesh(body.data)
assert all(edge.is_manifold for edge in bm.edges)
remaining = set(bm.verts)
components = 0
while remaining:
    components += 1
    pending = [remaining.pop()]
    while pending:
        vertex = pending.pop()
        for edge in vertex.link_edges:
            other = edge.other_vert(vertex)
            if other in remaining:
                remaining.remove(other)
                pending.append(other)
assert components == 1
bm.free()
weighted = 0
for ob in bpy.data.objects:
    if ob.type != 'MESH' or ob.parent != rig:
        continue
    weighted += 1
    for vertex in ob.data.vertices:
        assert all(math.isfinite(value) for value in vertex.co)
        assert abs(sum(group.weight for group in vertex.groups)-1) < 1e-5
assert len(list((out / 'Renders').glob('*.png'))) == 4
report = {
    'native_reopen': True,
    'body_closed_manifold': True,
    'body_components': components,
    'weighted_meshes': weighted,
    'bones': 12,
    'weights_normalized': True,
    'game_tested': False,
    'animation_tested': False,
}
(out / 'validation.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('RESTART_VALIDATION_OK', json.dumps(report))
