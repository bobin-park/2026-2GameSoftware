"""Author right-hand ToolUse v08; preserve approved mesh and the other six actions."""
import bpy, hashlib, json, math
from pathlib import Path
from mathutils import Matrix, Vector

ROOT=Path(__file__).resolve().parents[2]
SOURCE=ROOT/'Art/Blender/Monkey3D_Animation_v07/Woodland_Monkey_Animation_v07.blend'
OUT=ROOT/'Art/Blender/Monkey3D_Animation_v08'
OUT.mkdir(parents=True,exist_ok=True)
before=hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene=bpy.context.scene
rig=bpy.data.objects['Monkey_Rig_v06']
manifest=json.loads((SOURCE.parent/'manifest.json').read_text(encoding='utf-8'))
action=bpy.data.actions[next(c['action'] for c in manifest['clips'] if c['name']=='ToolUse')].copy()
action.name='Monkey_Anim_v08_RightHandTool'
action.use_fake_user=True
rig.animation_data.action=action
rig.animation_data.action_slot=action.slots[0]
changed=['chest','spine','head','upper_arm_R','forearm_R','hand_R']
changed += [b.name for b in rig.pose.bones if b.name.startswith(('finger_R_','thumb_R_','tail_')) and b.name!='tail_grip']

def smooth(t):
    t=max(0.,min(1.,t))
    return t*t*(3-2*t)

def track(u, keys, direction=False):
    for (start,a),(end,b) in zip(keys,keys[1:]):
        if u<=end:
            t=smooth((u-start)/(end-start))
            return a.normalized().slerp(b.normalized(),t) if direction else a.lerp(b,t)
    return keys[-1][1].copy()

def aim(name,direction):
    pose=rig.pose.bones[name]
    m=pose.matrix.copy()
    rotation=(m.to_3x3()@Vector((0,1,0))).rotation_difference(direction.normalized())
    pose.matrix=Matrix.Translation(m.translation)@rotation.to_matrix().to_4x4()@Matrix.Translation(-m.translation)@m
    bpy.context.view_layer.update()

samples=[]
for frame in range(1,50):
    scene.frame_set(frame)
    u=(frame-1)/48
    twist=track(u,[(0,Vector((0,0,0))),(.22,Vector((-.08,0,-.18))),
                   (.46,Vector((.18,0,.14))),(.66,Vector((.12,0,.08))),(1,Vector((0,0,0)))])
    rig.pose.bones['chest'].rotation_euler=twist
    rig.pose.bones['spine'].rotation_euler=(twist.x*.35,0,twist.z*.25)
    rig.pose.bones['head'].rotation_euler=(twist.x*.25,0,-twist.z*.35)
    for i in range(5):
        rig.pose.bones['tail_'+str(i)].rotation_euler=(0,0,0)
    bpy.context.view_layer.update()
    target=track(u,[(0,Vector((.68,-.15,.66))),(.22,Vector((.67,.05,1.48))),
                    (.46,Vector((.62,-.38,.80))),(.66,Vector((.58,-.36,.70))),
                    (1,Vector((.68,-.15,.66)))])
    a=rig.pose.bones['upper_arm_R'].head.copy()
    b=rig.pose.bones['forearm_R'].head.copy()
    c=rig.pose.bones['hand_R'].head.copy()
    upper=(b-a).length
    lower=(c-b).length
    vector=target-a
    distance=min(vector.length,(upper+lower)*.965)
    direction=vector.normalized()
    target=a+direction*distance
    pole=Vector((1,.12,0))
    bend=(pole-direction*pole.dot(direction)).normalized()
    along=(upper*upper-lower*lower+distance*distance)/(2*distance)
    elbow=a+direction*along+bend*math.sqrt(max(0,upper*upper-along*along))
    aim('upper_arm_R',elbow-a)
    aim('forearm_R',target-rig.pose.bones['forearm_R'].head)
    shaft=track(u,[(0,Vector((.03,-.10,1))),(.22,Vector((.03,.45,.89))),
                   (.46,Vector((.03,-.92,-.38))),(.66,Vector((.02,-.94,-.34))),
                   (1,Vector((.03,-.10,1)))],direction=True).normalized()
    # Keep a stable roll axis as the haft passes through horizontal; projecting
    # world-forward here would flip the wrist by 180 degrees in the downswing.
    across=Vector((-1,0,0))
    across=(across-shaft*across.dot(shaft)).normalized()
    normal=shaft.cross(across).normalized()
    hand=Matrix(((shaft.x,across.x,normal.x,0),(shaft.y,across.y,normal.y,0),
                 (shaft.z,across.z,normal.z,0),(0,0,0,1)))
    hand.translation=rig.pose.bones['hand_R'].head
    rig.pose.bones['hand_R'].matrix=hand
    bpy.context.view_layer.update()
    for digit in range(4):
        for segment,angle in enumerate((.35,.45,.25)):
            rig.pose.bones[f'finger_R_{digit}_{segment}'].rotation_euler=(angle,0,0)
    rig.pose.bones['thumb_R_0'].rotation_euler=(.25,0,-.25)
    rig.pose.bones['thumb_R_1'].rotation_euler=(.40,0,0)
    bpy.context.view_layer.update()
    samples.append(dict(frame=frame,hand=list(rig.pose.bones['hand_R'].head),shaft=list(shaft)))
    for name in changed:
        pose=rig.pose.bones[name]
        for channel in ('location','rotation_euler','scale'):
            pose.keyframe_insert(channel,frame=frame)
for layer in action.layers:
    for strip in layer.strips:
        for bag in strip.channelbags:
            for fc in bag.fcurves:
                for key in fc.keyframe_points:
                    key.interpolation='LINEAR'
for image in bpy.data.images:
    if image.size[0] and image.source=='FILE' and not image.packed_file:
        image.pack()
manifest['source']=str(SOURCE.relative_to(ROOT))
manifest['source_sha256']=before
manifest['scope']='Right-hand ToolUse, closed fingers and torso follow-through; other six active actions unchanged'
manifest['clips']=[dict(c) for c in manifest['clips']]
for clip in manifest['clips']:
    if clip['name']=='ToolUse':
        clip['action']=action.name
manifest['right_tool_samples']=samples
scene.frame_start,scene.frame_end=1,49
scene.frame_set(1)
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Woodland_Monkey_Animation_v08.blend'))
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest()==before
manifest['source_unchanged']=True
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
print('RIGHT_HAND_TOOL_AUTHORING_OK',flush=True)
