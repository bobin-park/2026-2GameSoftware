"""Revise only running arm rotations; preserve the approved lower body."""
import bpy, hashlib, json, math, shutil
from pathlib import Path
from mathutils import Matrix, Vector
ROOT=Path(__file__).resolve().parents[2]
SOURCE=ROOT/'Art/Blender/Monkey3D_Animation_v06/Woodland_Monkey_Animation_v06.blend'
OUT=ROOT/'Art/Blender/Monkey3D_Animation_v07'
for folder in [OUT,OUT/'Renders',OUT/'Textures']:
    folder.mkdir(parents=True,exist_ok=True)
source_manifest=json.loads((SOURCE.parent/'manifest.json').read_text(encoding='utf-8'))
source_hash=hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene=bpy.context.scene
rig=bpy.data.objects['Monkey_Rig_v06']
action=bpy.data.actions['Monkey_Anim_v06_Run'].copy()
action.name='Monkey_Anim_v07_Run'
action.use_fake_user=True
rig.animation_data.action=action
arm_names=[prefix+side for side in ['L','R'] for prefix in ['upper_arm_','forearm_','hand_']]

def aim(name,direction):
    pose=rig.pose.bones[name]
    matrix=pose.matrix.copy()
    old=matrix.to_3x3() @ Vector((0,1,0))
    delta=old.rotation_difference(Vector(direction).normalized())
    center=matrix.translation.copy()
    pose.matrix=Matrix.Translation(center) @ delta.to_matrix().to_4x4() @ Matrix.Translation(-center) @ matrix
    bpy.context.view_layer.update()

samples=[]
for frame in range(1,22):
    scene.frame_set(frame)
    phase=(frame-1)/20*math.tau
    for name in arm_names:
        rig.pose.bones[name].rotation_euler=(0,0,0)
    bpy.context.view_layer.update()
    for side,sign in [('L',-1),('R',1)]:
        # Swing the complete bent chain instead of independently pinning forearms forward.
        swing=-sign*math.cos(phase)
        angle=.52*swing
        flex=math.radians(62)+.08*(-sign*math.sin(phase-.25))
        rotation=Matrix.Rotation(angle,3,'X')
        aim('upper_arm_'+side,rotation @ Vector((sign*.35,0,-1)))
        aim('forearm_'+side,rotation @ Vector((sign*.14,-math.sin(flex),-math.cos(flex))))
        # A small relaxed wrist bend follows the forearm, with no forced world aim.
        rig.pose.bones['hand_'+side].rotation_euler.x=-.025
    bpy.context.view_layer.update()
    samples.append({'frame':frame,'hands':{s:list(rig.pose.bones['hand_'+s].head) for s in ['L','R']}})
    for name in arm_names:
        rig.pose.bones[name].keyframe_insert('rotation_euler',frame=frame)
for layer in action.layers:
    for strip in layer.strips:
        for bag in strip.channelbags:
            for fc in bag.fcurves:
                if any('["'+name+'"]' in fc.data_path for name in arm_names):
                    for key in fc.keyframe_points:
                        key.interpolation='LINEAR'
scene.cycles.samples=12
scene.render.resolution_x=scene.render.resolution_y=900
for label,location in [('front',(4,-7,3.6)),('side',(6,0,2.7))]:
    camera=scene.camera
    camera.location=location
    camera.rotation_euler=(Vector((0,.1,1.15))-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.ortho_scale=3.2
    for frame in [1,5,11]:
        scene.frame_set(frame)
        scene.render.filepath=str(OUT/'Renders'/('arms_'+label+'_'+str(frame).zfill(3)+'.png'))
        bpy.ops.render.render(write_still=True)
for texture in (SOURCE.parent/'Textures').glob('*.png'):
    shutil.copy2(texture,OUT/'Textures'/texture.name)
manifest=dict(source_manifest)
manifest.update({'source':str(SOURCE.relative_to(ROOT)),'source_sha256':source_hash,
                 'source_unchanged':hashlib.sha256(SOURCE.read_bytes()).hexdigest()==source_hash,
                 'scope':'run arm rotations only; approved legs and remaining actions unchanged',
                 'arm_revision':{'bones':arm_names,'samples':samples}})
manifest['clips']=[dict(c) for c in source_manifest['clips']]
for clip in manifest['clips']:
    if clip['name']=='Run':
        clip['action']=action.name
scene.frame_start,scene.frame_end,scene.render.fps=1,21,24
scene.frame_set(1)
scene['animation_stage']='run arms v07: coherent shoulder swing and relaxed elbow follow-through'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Woodland_Monkey_Animation_v07.blend'))
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
print('RUN_ARMS_COMPLETE',flush=True)
