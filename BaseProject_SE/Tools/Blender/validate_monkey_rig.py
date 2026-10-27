"""Reopen authoring rig, exercise IK and socket; no engine/game claim."""
import bpy
import bmesh
import hashlib
import json
import math
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Monkey3D_Rig_v01'
report = json.loads((OUT / 'rig_report.json').read_text(encoding='utf-8'))
source = ROOT / 'Art/Blender/Monkey3D_GameMesh_v01/Woodland_Monkey_GameMesh_v01.blend'
assert hashlib.sha256(source.read_bytes()).hexdigest() == report['source_sha256']
bpy.ops.wm.open_mainfile(filepath=str(OUT / 'Woodland_Monkey_Rig_v01.blend'))
rig = bpy.data.objects['Monkey_Rig_v06']
body = bpy.data.objects['Unified sculpted body']
assert len(rig.data.bones) == 80
for name in ['foot_ik_L', 'foot_ik_R', 'knee_pole_L', 'knee_pole_R', 'tail_grip']:
    assert not rig.data.bones[name].use_deform
assert rig.data.bones['tail_grip'].parent.name == 'tail_4'
assert rig['foot_ik_enabled'] == 0
assert report['torso_limb_leak'] < 1e-6
for vertex in body.data.vertices:
    assert len(vertex.groups) <= 8
    assert abs(sum(group.weight for group in vertex.groups)-1) < 1e-5
bm = bmesh.new()
bm.from_mesh(body.data)
assert all(edge.is_manifold for edge in bm.edges)
bm.free()
rig.animation_data.action = None
for pose in rig.pose.bones:
    pose.location = (0, 0, 0)
    pose.rotation_euler = (0, 0, 0)
rig['foot_ik_enabled'] = 1.0
bpy.context.view_layer.update()
assert rig.pose.bones['shin_L'].constraints['Foot plant two bone IK'].influence > .99
controls = ['foot_ik_L', 'foot_ik_R', 'knee_pole_L', 'knee_pole_R']
matrices = {name: rig.pose.bones[name].matrix.copy() for name in controls}
max_target_error = 0
sole_ranges = {'L': [], 'R': []}
rest_points = [body.matrix_world @ vertex.co for vertex in body.data.vertices]
for x, z in [(-.025, -.025), (0, 0), (.025, -.04)]:
    rig.pose.bones['root'].location = (x, z, 0)
    bpy.context.view_layer.update()
    for name, matrix in matrices.items():
        rig.pose.bones[name].matrix = matrix
    bpy.context.view_layer.update()
    for side in ['L', 'R']:
        max_target_error = max(max_target_error,
            (rig.pose.bones['shin_'+side].tail-matrices['foot_ik_'+side].translation).length)
    evaluated = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    for sign, side in [(-1, 'L'), (1, 'R')]:
        sole = min((body.matrix_world @ mesh.vertices[index].co).z
                   for index, point in enumerate(rest_points) if point.z < .10 and point.x*sign > .08)
        sole_ranges[side].append(sole)
    assert all(math.isfinite(value) for vertex in mesh.vertices for value in vertex.co)
    evaluated.to_mesh_clear()
assert max_target_error < 1e-4, max_target_error
sole_drift = max(max(values)-min(values) for values in sole_ranges.values())
assert sole_drift < .002, sole_drift
anchor = bpy.data.objects['Tail_Equipment_Anchor']
rig['foot_ik_enabled'] = 0.0
rig.pose.bones['root'].location = (0, 0, 0)
bpy.context.view_layer.update()
before = anchor.matrix_world.translation.copy()
rig.pose.bones['tail_4'].rotation_euler.x = .45
bpy.context.view_layer.update()
after = anchor.matrix_world.translation.copy()
expected = rig.matrix_world @ rig.pose.bones['tail_grip'].matrix
socket_error = max(abs(a-b) for row_a, row_b in zip(anchor.matrix_world, expected)
                   for a, b in zip(row_a, row_b))
assert socket_error < 1e-5
assert (after-before).length > .005
preview = bpy.data.objects['PREVIEW_existing_2D_torch']
assert preview.parent == anchor
assert preview.hide_render and preview.hide_viewport
assert bpy.data.images['torch-body-2d.png'].packed_file
assert len(list((OUT / 'Renders').glob('*.png'))) == 4
validation = {'native_reopen': True, 'source_unchanged': True, 'bones': 80,
              'body_manifold': True, 'normalized_weights': True, 'max_ankle_target_error': max_target_error,
              'max_sole_drift_during_root_shift': sole_drift, 'socket_transform_error': socket_error,
              'socket_follows_tail': True, 'game_runtime_verified': False}
(OUT / 'validation.json').write_text(json.dumps(validation, indent=2), encoding='utf-8')
print('MONKEY_RIG_VALIDATED', json.dumps(validation))
