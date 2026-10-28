"""Verify an arms-only revision with exact unchanged-channel comparison."""
import bpy, hashlib, json, math
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Art/Blender/Monkey3D_Animation_v07'
manifest=json.loads((OUT/'manifest.json').read_text(encoding='utf-8'))
source=ROOT/manifest['source']
allowed={ 'pose.bones["'+name+'"].rotation_euler' for name in manifest['arm_revision']['bones'] }

def signature(action):
    return {(fc.data_path,fc.array_index):[(tuple(k.co),tuple(k.handle_left),tuple(k.handle_right),k.interpolation) for k in fc.keyframe_points]
            for layer in action.layers for strip in layer.strips for bag in strip.channelbags for fc in bag.fcurves}

def lower_matrices(rig):
    return {p.name:p.matrix.copy() for p in rig.pose.bones if
            p.name.startswith(('thigh_','shin_','foot_','toe_','hallux_','knee_pole_')) or
            p.name in ['root','pelvis','spine','chest','head']}

bpy.ops.wm.open_mainfile(filepath=str(source))
rig=bpy.data.objects['Monkey_Rig_v06']
old_signatures={c['action']:signature(bpy.data.actions[c['action']]) for c in manifest['clips'] if c['name']!='Run'}
old_run=signature(bpy.data.actions['Monkey_Anim_v06_Run'])
rig.animation_data.action=bpy.data.actions['Monkey_Anim_v06_Run']
old_frames=[]
for index in range(41):
    t=1+index*.5
    bpy.context.scene.frame_set(int(t),subframe=t-int(t))
    old_frames.append(lower_matrices(rig))
bpy.ops.wm.open_mainfile(filepath=str(OUT/'Woodland_Monkey_Animation_v07.blend'))
rig=bpy.data.objects['Monkey_Rig_v06']
for name,old in old_signatures.items():
    assert signature(bpy.data.actions[name])==old
new_run=signature(bpy.data.actions['Monkey_Anim_v07_Run'])
assert old_run.keys()==new_run.keys()
changed=[key for key in old_run if old_run[key]!=new_run[key]]
assert changed and all(path in allowed for path,axis in changed),changed
rig.animation_data.action=bpy.data.actions['Monkey_Anim_v07_Run']
error=0
hands=[]
first=None
for index in range(41):
    t=1+index*.5
    bpy.context.scene.frame_set(int(t),subframe=t-int(t))
    current=lower_matrices(rig)
    for name,matrix in current.items():
        error=max(error,max(abs(matrix[r][c]-old_frames[index][name][r][c]) for r in range(4) for c in range(4)))
    points=[rig.pose.bones['hand_'+s].head.copy() for s in ['L','R']]
    assert all(math.isfinite(v) for point in points for v in point)
    if first is None:
        first=points
    hands.append(points)
assert error<.00001,error
loop_error=max((a-b).length for a,b in zip(first,hands[-1]))
assert loop_error<.00001,loop_error
max_step=max((a-b).length for prev,now in zip(hands,hands[1:]) for a,b in zip(prev,now))
assert max_step<.10,max_step
assert hashlib.sha256(source.read_bytes()).hexdigest()==manifest['source_sha256']
result={'source_unchanged':True,'other_actions_exact':True,'changed_channels':changed,
        'only_six_arm_bone_rotations_changed':True,'lower_body_and_torso_matrix_error':error,
        'subframe_samples':41,'hand_loop_error':loop_error,'max_half_frame_hand_step':max_step,
        'game_runtime_verified':False}
(OUT/'validation.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
print('RUN_ARMS_VALIDATED',json.dumps(result),flush=True)
