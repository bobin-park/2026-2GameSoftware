"""Reopen the reduced source and check topology, UVs, weights, loops and provenance."""
import bpy
import bmesh
import hashlib
import json
import math
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Monkey3D_GameMesh_v01'
report = json.loads((OUT / 'mesh_report.json').read_text(encoding='utf-8'))
source = ROOT / report['source']
assert hashlib.sha256(source.read_bytes()).hexdigest() == report['source_sha256']
bpy.ops.wm.open_mainfile(filepath=str(source))
source_head = bpy.data.objects['Simple rounded A head']
face_coordinates = [tuple(vertex.co) for vertex in source_head.data.vertices]
face_uvs = [tuple(loop.uv) for loop in source_head.data.uv_layers.active.data]
bpy.ops.wm.open_mainfile(filepath=str(OUT / 'Woodland_Monkey_GameMesh_v01.blend'))
rig = bpy.data.objects['Monkey_Rig_v06']
assert len(rig.data.bones) == 75
head = bpy.data.objects['Simple rounded A head']
assert face_coordinates == [tuple(vertex.co) for vertex in head.data.vertices]
assert face_uvs == [tuple(loop.uv) for loop in head.data.uv_layers.active.data]
body = bpy.data.objects['Unified sculpted body']
bm = bmesh.new()
bm.from_mesh(body.data)
assert all(edge.is_manifold for edge in bm.edges), 'Body has nonmanifold edges'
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
bm.free()
assert components == 1
meshes = [ob for ob in bpy.context.scene.objects if ob.type == 'MESH'
          and any(mod.type == 'ARMATURE' for mod in ob.modifiers)]
assert len(meshes) == 8
for ob in meshes:
    assert ob.data.uv_layers
    assert not ob.name.startswith('TEMP_')
    assert not any(mod.type == 'DECIMATE' for mod in ob.modifiers)
    for vertex in ob.data.vertices:
        assert len(vertex.groups) <= 8
        assert abs(sum(group.weight for group in vertex.groups)-1) < 1e-5
        assert all(math.isfinite(value) for value in vertex.co)
assert len(list((OUT / 'Textures').glob('*.png'))) == 8
for image in bpy.data.images:
    if image.name.startswith(('Fur_', 'Cream_', 'Palm_', 'Brush_', 'A_SimpleFace', 'Monkey_Game_Body')):
        assert image.packed_file, image.name
        assert all(image.size), image.name
assert len(list((OUT / 'Renders').glob('*.png'))) == 8
max_loop = 0
max_sole = 0
for action_name in ['Monkey_v06_Idle', 'Monkey_v06_Walk']:
    rig.animation_data.action = bpy.data.actions[action_name]
    endpoints = []
    for frame in [1, 7, 13, 19, 25]:
        bpy.context.scene.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        snapshot = []
        for ob in meshes:
            evaluated = ob.evaluated_get(graph)
            mesh = evaluated.to_mesh()
            coordinates = [ob.matrix_world @ vertex.co for vertex in mesh.vertices]
            assert all(math.isfinite(value) for point in coordinates for value in point)
            if ob == body:
                max_sole = max(max_sole, abs(min(point.z for point in coordinates)))
            snapshot.extend(coordinates)
            evaluated.to_mesh_clear()
        if frame in [1, 25]:
            endpoints.append(snapshot)
    max_loop = max(max_loop, max((a-b).length for a, b in zip(*endpoints)))
assert max_loop < 1e-4, max_loop
assert max_sole < .006, max_sole
max_pose_error = max(row['meshes']['Unified sculpted body']['max']
                     for row in report['pose_surface_comparisons'])
assert max_pose_error < .030, max_pose_error
assert report['after_total']['vertices'] < report['before_total']['vertices']*.5
result = {'native_reopen': True, 'source_sha256_unchanged': True,
          'face_mesh_and_uv_unchanged': True, 'body_closed_manifold': True,
          'body_components': components, 'max_bone_influences': 8,
          'normalized_weights': True, 'packed_maps': 8,
          'max_loop_error': max_loop, 'max_sole_offset': max_sole,
          'max_sampled_pose_surface_error': max_pose_error,
          'manual_quad_retopology': False, 'game_runtime_verified': False}
(OUT / 'validation.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
print('MONKEY_GAME_MESH_VALIDATED', json.dumps(result))
