import bpy, json
from pathlib import Path
from mathutils import Vector
root=Path(__file__).resolve().parents[2]
out=root/'Art/Blender/Monkey3D_Animation_v06'
(out/'Renders').mkdir(parents=True, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(root/'Art/Blender/Monkey3D_Animation_v05/Woodland_Monkey_Animation_v05.blend'))
rig=bpy.data.objects['Monkey_Rig_v06']
body=bpy.data.objects['Unified sculpted body']
names=['pelvis','spine','chest','upper_arm_L','forearm_L','hand_L','thigh_L','shin_L','foot_L','foot_ik_L','knee_pole_L']
data={'bones':{n:{'head':list(rig.data.bones[n].head_local),'tail':list(rig.data.bones[n].tail_local),'axes':[list(r) for r in rig.data.bones[n].matrix_local.to_3x3()]} for n in names}}
rig.animation_data.action=bpy.data.actions['Monkey_Anim_v02_Run']
scene=bpy.context.scene
data['run']=[]
for frame in range(1,18):
    scene.frame_set(frame)
    data['run'].append({'frame':frame,'joints':{n:list(rig.pose.bones[n].head) for n in names},'feet':{s:list(rig.pose.bones['foot_'+s].head) for s in ['L','R']}})
scene.cycles.samples=8
scene.render.resolution_x=scene.render.resolution_y=640
for label, location in [('front',(4,-7,3.6)),('side',(6,0,2.7))]:
    camera=scene.camera
    camera.location=location
    camera.rotation_euler=(Vector((0,.1,1.15))-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.ortho_scale=3.2
    for frame in [1,5,9]:
        scene.frame_set(frame)
        scene.render.filepath=str(out/'Renders'/('before_'+label+'_'+str(frame)+'.png'))
        bpy.ops.render.render(write_still=True)
(out/'rig_analysis_before.json').write_text(json.dumps(data,indent=2),encoding='utf-8')
print('RIG_ANALYSIS',json.dumps(data['bones']),flush=True)
