"""Check preserved clips/legs and continuous wrist roll in the saved v08 source."""
import bpy,json,hashlib,math
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
OLD=ROOT/'Art/Blender/Monkey3D_Animation_v07'
NEW=ROOT/'Art/Blender/Monkey3D_Animation_v08'
leg_names=['thigh_L','shin_L','foot_L','thigh_R','shin_R','foot_R']

def capture(folder,version):
    bpy.ops.wm.open_mainfile(filepath=str(folder/f'Woodland_Monkey_Animation_{version}.blend'))
    manifest=json.loads((folder/'manifest.json').read_text(encoding='utf-8'))
    rig=bpy.data.objects['Monkey_Rig_v06']
    result={}
    wrist=[]
    for clip in manifest['clips']:
        action=bpy.data.actions[clip['action']]
        rig.animation_data.action=action
        rig.animation_data.action_slot=action.slots[0]
        frames=range(clip['start'],clip['end']+1) if clip['name']=='ToolUse' else sorted(set([clip['start'],(clip['start']+clip['end'])//2,clip['end']]))
        for frame in frames:
            bpy.context.scene.frame_set(frame)
            bones=leg_names if clip['name']=='ToolUse' else list(rig.pose.bones.keys())
            for name in bones:
                result[(clip['name'],frame,name)]=tuple(v for row in rig.pose.bones[name].matrix for v in row)
            if clip['name']=='ToolUse':
                wrist.append(rig.pose.bones['hand_R'].matrix.to_quaternion())
    return result,wrist

before,_=capture(OLD,'v07')
after,wrist=capture(NEW,'v08')
assert before.keys()==after.keys()
error=max(abs(x-y) for key in before for x,y in zip(before[key],after[key]))
assert error<.00001,error
angles=[2*math.acos(min(1.,abs(a.dot(b)))) for a,b in zip(wrist,wrist[1:])]
assert max(angles)<.5,max(angles)
report=dict(preserved_clips_and_tool_legs_max_error=error,max_adjacent_wrist_angle_radians=max(angles),
            matrix_samples=len(before),runtime_verified=False)
(NEW/'validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print('RIGHT_TOOL_SOURCE_VALIDATION_OK',report,flush=True)
