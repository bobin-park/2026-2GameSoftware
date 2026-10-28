"""Check rebind preservation, contacts, reach, loop closure and unchanged weights."""
import bpy
import hashlib
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT/'Art/Blender/Monkey3D_Animation_v06'
manifest = json.loads((OUT/'manifest.json').read_text(encoding='utf-8'))
SOURCE = ROOT/manifest['source']
old_manifest = json.loads((SOURCE.parent/'manifest.json').read_text(encoding='utf-8'))
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest() == manifest['source_sha256']


def sample():
    points = []
    graph = bpy.context.evaluated_depsgraph_get()
    for ob in bpy.context.scene.objects:
        if ob.type != 'MESH' or not any(m.type == 'ARMATURE' for m in ob.modifiers):
            continue
        evaluated = ob.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        points.extend([ob.matrix_world @ mesh.vertices[i].co for i in range(0, len(mesh.vertices), 19)])
        evaluated.to_mesh_clear()
    return points


def mesh_signature(body):
    return ([tuple(v.co) for v in body.data.vertices],
            [tuple(loop.uv) for loop in body.data.uv_layers.active.data],
            [[(g.group, g.weight) for g in v.groups] for v in body.data.vertices])


bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
rig = bpy.data.objects['Monkey_Rig_v06']
body_signature = mesh_signature(bpy.data.objects['Unified sculpted body'])
head_signature = mesh_signature(bpy.data.objects['Simple rounded A head'])
old_frames = {}
for clip in old_manifest['clips']:
    if clip['name'] == 'Run':
        continue
    rig.animation_data.action = bpy.data.actions[clip['action']]
    for frame in range(1, clip['end']+1):
        bpy.context.scene.frame_set(frame)
        old_frames[(clip['name'], frame)] = sample()
bpy.ops.wm.open_mainfile(filepath=str(OUT/'Woodland_Monkey_Animation_v06.blend'))
rig = bpy.data.objects['Monkey_Rig_v06']
body = bpy.data.objects['Unified sculpted body']
assert body_signature == mesh_signature(body), 'Mesh/UV/weights changed'
assert head_signature == mesh_signature(bpy.data.objects['Simple rounded A head'])
preserved_error = 0
for clip in manifest['clips']:
    if clip['name'] == 'Run':
        continue
    rig.animation_data.action = bpy.data.actions[clip['action']]
    for frame in range(1, clip['end']+1):
        bpy.context.scene.frame_set(frame)
        current = sample()
        previous = old_frames[(clip['name'], frame)]
        preserved_error = max(preserved_error, max((a-b).length for a, b in zip(current, previous)))
assert preserved_error < .0001, preserved_error
run = next(c for c in manifest['clips'] if c['name'] == 'Run')
rig.animation_data.action = bpy.data.actions[run['action']]
sole_indices = {side: [v.index for v in body.data.vertices
                       if (body.matrix_world @ v.co).z < .10 and (body.matrix_world @ v.co).x*sign > .08]
                for side, sign in [('L', -1), ('R', 1)]}
minimum = 1e9
max_reach_error = 0
max_contact_error = 0
airborne = []
joint_step = 0
last_knees = None
first = None
records = []
for half_frame in range(2, 43):
    frame = half_frame/2
    bpy.context.scene.frame_set(int(frame), subframe=frame-int(frame))
    graph = bpy.context.evaluated_depsgraph_get()
    evaluated = body.evaluated_get(graph)
    mesh = evaluated.to_mesh()
    heights = [(body.matrix_world @ v.co).z for v in mesh.vertices]
    assert all(math.isfinite(z) for z in heights)
    feet = {side: min(heights[i] for i in ids) for side, ids in sole_indices.items()}
    evaluated.to_mesh_clear()
    minimum = min(minimum, min(heights))
    if frame.is_integer():
        if min(feet.values()) > .015:
            airborne.append(int(frame))
        record = run['contacts'][int(frame)-1]
        for side in record['planted']:
            max_contact_error = max(max_contact_error, abs(feet[side]))
    knees = [rig.pose.bones['shin_'+s].head.copy() for s in ['L', 'R']]
    if last_knees:
        joint_step = max(joint_step, max((a-b).length for a, b in zip(knees, last_knees)))
    last_knees = knees
    for side in ['L', 'R']:
        target = rig.pose.bones['foot_ik_'+side].head
        max_reach_error = max(max_reach_error, (rig.pose.bones['shin_'+side].tail-target).length)
    if frame == 1:
        first = sample()
    if frame == 21:
        loop_error = max((a-b).length for a, b in zip(sample(), first))
    records.append({'frame': frame, 'feet': feet})
assert minimum > -.006, minimum
assert max_contact_error < .003, max_contact_error
assert max_reach_error < .003, max_reach_error
assert loop_error < .0001, loop_error
assert len(airborne) >= 2, airborne
assert joint_step < .15, joint_step
for side in ['L', 'R']:
    knee = rig.data.bones['shin_'+side].head_local
    expected = manifest['rig_changes'][side]['new_knee']
    assert max(abs(a-b) for a, b in zip(knee, expected)) < 1e-6
    constraint = next(c for c in rig.pose.bones['shin_'+side].constraints if c.type == 'IK')
    assert constraint.chain_count == 2 and not constraint.use_stretch
result = {'source_unchanged': True, 'mesh_uv_weights_unchanged': True,
          'preserved_clips_frames_checked': len(old_frames), 'preserved_deformation_max_error': preserved_error,
          'run_subframe_samples': len(records), 'minimum_skin_z': minimum,
          'max_stance_contact_error': max_contact_error, 'max_ankle_target_error': max_reach_error,
          'loop_seam_error': loop_error, 'airborne_frames': airborne,
          'max_half_frame_knee_step': joint_step, 'records': records, 'game_runtime_verified': False}
(OUT/'validation.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
print('RUN_V06_VALIDATED', json.dumps({k:v for k,v in result.items() if k != 'records'}), flush=True)
