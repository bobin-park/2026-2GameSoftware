"""Replace only the death clip with a relaxed forward fall; preserve v02 faces and other clips."""
import bpy
import hashlib
import json
import math
import shutil
from pathlib import Path
from mathutils import Euler, Matrix, Vector

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Monkey3D_Animation_v03/Woodland_Monkey_Animation_v03.blend'
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v04'
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'Textures').mkdir(exist_ok=True)
(OUT / 'Renders').mkdir(exist_ok=True)
source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
source_manifest = json.loads((SOURCE.parent / 'manifest.json').read_text(encoding='utf-8'))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
head = bpy.data.objects['Simple rounded A head']
body = bpy.data.objects['Unified sculpted body']
characters = [ob for ob in scene.objects if ob.type == 'MESH'
              and any(mod.type == 'ARMATURE' for mod in ob.modifiers)]
rig.animation_data.action = None
for pose in rig.pose.bones:
    pose.location = (0, 0, 0)
    pose.rotation_euler = (0, 0, 0)
controls = {name: rig.data.bones[name].matrix_local.copy() for name in
            ['foot_ik_L', 'foot_ik_R', 'knee_pole_L', 'knee_pole_R']}
pivot = rig.data.bones['pelvis'].head_local.copy()
root_rest = rig.data.bones['root'].matrix_local.copy()
action = bpy.data.actions.new('Monkey_Anim_v04_Death')
action.use_fake_user = True
rig.animation_data.action = action
fk_bridge = {}
samples = []


def ramp(value, a, b):
    t = max(0, min(1, (value-a)/(b-a)))
    return t*t*(3-2*t)


def levels():
    result = {}
    graph = bpy.context.evaluated_depsgraph_get()
    for ob in characters:
        evaluated = ob.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        result[ob.name] = min((ob.matrix_world @ vertex.co).z for vertex in mesh.vertices)
        evaluated.to_mesh_clear()
    return result


def place_controls():
    for name, rest in controls.items():
        matrix = rest.copy()
        if name.startswith('foot_ik'):
            matrix.translation.z -= .0023128
        rig.pose.bones[name].matrix = matrix
    bpy.context.view_layer.update()


for frame in range(1, 66):
    scene.frame_set(frame)
    u = (frame-1)/64
    for pose in rig.pose.bones:
        pose.location = (0, 0, 0)
        pose.rotation_euler = (0, 0, 0)
    buckle = ramp(u, .03, .28)
    release = ramp(u, 22/64, .78)
    fall = ramp(u, .28, .78)
    settle = ramp(u, .78, .87)
    # Facing is -Y. Positive world-X pitch falls forward.
    pitch = .12*buckle+1.46*fall-.01*settle
    root_translation = Vector((0, -.25*fall, -.13*buckle-.13*fall))
    rig['foot_ik_enabled'] = 1.0 if frame <= 22 else 0.0
    rig['face_expression'] = 0 if frame < 4 else 2 if frame < 12 else 3
    rig['face_blink'] = 0.0
    rig.pose.bones['chest'].rotation_euler.x = -.07*buckle+.04*fall
    rig.pose.bones['spine'].rotation_euler.x = -.025*buckle
    rig.pose.bones['head'].rotation_euler.x = .04*buckle+.035*fall
    for sign, side in [(-1, 'L'), (1, 'R')]:
        rig.pose.bones['upper_arm_'+side].rotation_euler.x = .05*buckle-.20*fall
        rig.pose.bones['upper_arm_'+side].rotation_euler.z = sign*.25*fall
        rig.pose.bones['forearm_'+side].rotation_euler.x = -.05*buckle-.20*fall
    if frame > 22:
        for side in ['L', 'R']:
            for prefix, angle in [('thigh_', -.08), ('shin_', -.12), ('foot_', .65)]:
                name = prefix+side
                location, quaternion = fk_bridge[name]
                target = Euler((angle, 0, 0), 'XYZ').to_quaternion()
                rig.pose.bones[name].rotation_euler = quaternion.slerp(target, release).to_euler('XYZ')
                rig.pose.bones[name].location = location*(1-release)
    # Sweep the tail beside the body before the torso reaches the floor.
    tail_swing = ramp(u, .10, .52)
    rig.pose.bones['tail_0'].rotation_euler.z = -1.45*tail_swing
    for index in range(1, 5):
        rig.pose.bones['tail_'+str(index)].rotation_euler.z = -.07*tail_swing
        rig.pose.bones['tail_'+str(index)].rotation_euler.x = .025*settle

    def set_root():
        rotation = Matrix.Rotation(pitch, 4, 'X')
        transform = Matrix.Translation(root_translation) @ Matrix.Translation(pivot)
        rig.pose.bones['root'].matrix = transform @ rotation @ Matrix.Translation(-pivot) @ root_rest

    set_root()
    bpy.context.view_layer.update()
    place_controls()
    for iteration in range(3):
        lowest = min(levels().values())
        if abs(lowest) < 1e-6:
            break
        root_translation.z -= lowest
        set_root()
        bpy.context.view_layer.update()
        if rig['foot_ik_enabled'] > .001:
            place_controls()
    if frame == 22:
        for side in ['L', 'R']:
            for prefix in ['thigh_', 'shin_', 'foot_']:
                name = prefix+side
                pose = rig.pose.bones[name]
                basis = pose.bone.matrix_local.inverted() @ pose.parent.bone.matrix_local
                basis = basis @ pose.parent.matrix.inverted() @ pose.matrix
                fk_bridge[name] = (basis.translation.copy(), basis.to_quaternion())
    contacts = levels()
    up = (rig.pose.bones['root'].matrix @ root_rest.inverted()).to_3x3() @ Vector((0, 0, 1))
    samples.append({'frame': frame, 'minimum': min(contacts.values()),
                    'body_minimum': contacts[body.name], 'head_minimum': contacts[head.name],
                    'pitch_world_x': pitch, 'up_world': list(up)})
    for property_name in ['foot_ik_enabled', 'face_expression', 'face_blink']:
        rig.keyframe_insert(data_path='["'+property_name+'"]', frame=frame)
    for pose in rig.pose.bones:
        pose.keyframe_insert('location', frame=frame)
        pose.keyframe_insert('rotation_euler', frame=frame)

for layer in action.layers:
    for strip in layer.strips:
        for bag in strip.channelbags:
            for curve in bag.fcurves:
                if curve.data_path in ['["face_expression"]', '["foot_ik_enabled"]']:
                    for key in curve.keyframe_points:
                        key.interpolation = 'CONSTANT'

import sys
sys.path.insert(0, str(Path(__file__).parent))
from monkey_prone_contact import relax_prone
relaxation = relax_prone(rig, body, characters, action, pivot, root_rest)
samples = []
for sample_frame in range(1, 66):
    scene.frame_set(sample_frame)
    contacts = levels()
    up = (rig.pose.bones['root'].matrix @ root_rest.inverted()).to_3x3() @ Vector((0, 0, 1))
    samples.append({'frame': sample_frame, 'minimum': min(contacts.values()),
                    'body_minimum': contacts[body.name], 'head_minimum': contacts[head.name],
                    'up_world': list(up)})
scene.cycles.samples = 12
scene.render.resolution_x = scene.render.resolution_y = 900
camera = scene.camera


def render(name, location=(4, -7, 3.6)):
    camera.location = location
    camera.rotation_euler = (Vector((0, -.55, .85))-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = 3.8
    scene.render.filepath = str(OUT / 'Renders' / (name+'.png'))
    bpy.ops.render.render(write_still=True)


for frame in [1, 17, 29, 41, 53, 65]:
    scene.frame_set(frame)
    render('death_'+str(frame).zfill(3))
render('death_065_side', (6, -.5, 3))
for texture in (SOURCE.parent / 'Textures').glob('*.png'):
    shutil.copy2(texture, OUT / 'Textures' / texture.name)
for image in bpy.data.images:
    if image.packed_file:
        image.filepath_raw = '//Textures/'+image.name+('.png' if not image.name.endswith('.png') else '')
manifest = dict(source_manifest)
manifest['source'] = str(SOURCE.relative_to(ROOT))
manifest['source_sha256'] = source_hash
manifest['source_unchanged'] = hashlib.sha256(SOURCE.read_bytes()).hexdigest() == source_hash
manifest['relaxation'] = relaxation
manifest['death_direction'] = 'forward_negative_authoring_Y, world_X_pitch_only'
manifest['clips'] = [dict(clip) for clip in source_manifest['clips'] if clip['name'] != 'Death']
manifest['clips'].append({'name': 'Death', 'action': action.name, 'start': 1, 'end': 65,
    'duration_seconds': 64/24, 'loop': False, 'key_pose': 57, 'hold_from_frame': 57,
    'phases': ['knees_buckle', 'fall_forward', 'relaxed_limb_contact', 'settle'], 'samples': samples})
rig.animation_data.action = bpy.data.actions['Monkey_Anim_v02_Idle']
scene.frame_start, scene.frame_end, scene.render.fps = 1, 49, 24
scene.frame_set(1)
scene['animation_stage'] = 'forward relaxed death replacement; v02 face and six body clips preserved'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Woodland_Monkey_Animation_v04.blend'))
(OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
print('MONKEY_FORWARD_DEATH_COMPLETE', samples[-1], flush=True)
