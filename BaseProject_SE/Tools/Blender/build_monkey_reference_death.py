"""Author a kneel-collapse death from visual study of Mixamo's forward variant."""
import bpy
import hashlib
import json
import math
import shutil
from pathlib import Path
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Monkey3D_Animation_v04/Woodland_Monkey_Animation_v04.blend'
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v05'
for folder in [OUT, OUT / 'Textures', OUT / 'Renders']:
    folder.mkdir(parents=True, exist_ok=True)
source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
source_manifest = json.loads((SOURCE.parent / 'manifest.json').read_text(encoding='utf-8'))
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
body = bpy.data.objects['Unified sculpted body']
head = bpy.data.objects['Simple rounded A head']
characters = [ob for ob in scene.objects if ob.type == 'MESH'
              and any(mod.type == 'ARMATURE' for mod in ob.modifiers)]
source_death = next(c for c in source_manifest['clips'] if c['name'] == 'Death')
rig.animation_data.action = bpy.data.actions[source_death['action']]
scene.frame_set(65)
final_rotations = {p.name: p.rotation_euler.to_quaternion() for p in rig.pose.bones}
rig.animation_data.action = None
rig['foot_ik_enabled'] = 0.0
root_rest = rig.data.bones['root'].matrix_local.copy()
pivot = rig.data.bones['pelvis'].head_local.copy()


def reset():
    for pose in rig.pose.bones:
        pose.location = (0, 0, 0)
        pose.rotation_euler = (0, 0, 0)
    bpy.context.view_layer.update()


def aim(name, direction):
    pose = rig.pose.bones[name]
    matrix = pose.matrix.copy()
    old = matrix.to_3x3() @ Vector((0, 1, 0))
    turn = old.rotation_difference(Vector(direction).normalized()).to_matrix().to_4x4()
    center = matrix.translation.copy()
    pose.matrix = Matrix.Translation(center) @ turn @ Matrix.Translation(-center) @ matrix
    bpy.context.view_layer.update()


reset()
# Knees are below the pelvis; shins fold backward, with loose forearms forward.
for side, sign in [('L', -1), ('R', 1)]:
    aim('thigh_'+side, (sign*.12, -.06, -1))
    aim('shin_'+side, (sign*.05, 1, .08))
    aim('foot_'+side, (0, .8, .15))
    aim('upper_arm_'+side, (sign*.18, -.55, -.8))
    aim('forearm_'+side, (sign*.12, -.9, .15))
kneel_rotations = {p.name: p.rotation_euler.to_quaternion() for p in rig.pose.bones}
reset()
standing_rotations = {p.name: p.rotation_euler.to_quaternion() for p in rig.pose.bones}
action = bpy.data.actions.new('Monkey_Anim_v05_Death')
action.use_fake_user = True
rig.animation_data.action = action


def ramp(frame, start, end):
    t = max(0, min(1, (frame-start)/(end-start)))
    return t*t*(3-2*t)


def curve(frame, keys):
    for (a, va), (b, vb) in zip(keys, keys[1:]):
        if frame <= b:
            return va+(vb-va)*ramp(frame, a, b)
    return keys[-1][1]


def levels():
    graph = bpy.context.evaluated_depsgraph_get()
    result = {}
    for ob in characters:
        evaluated = ob.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        result[ob.name] = min((ob.matrix_world @ v.co).z for v in mesh.vertices)
        evaluated.to_mesh_clear()
    return result


samples = []
for frame in range(1, 80):
    scene.frame_set(frame)
    reset()
    kneel = ramp(frame, 10, 26)
    collapse = ramp(frame, 32, 54)
    settle = ramp(frame, 52, 69)
    for pose in rig.pose.bones:
        if pose.name == 'root':
            continue
        rotation = standing_rotations[pose.name].slerp(kneel_rotations[pose.name], kneel)
        # Forearms and ankles follow after the chest; no rigid simultaneous fall.
        delayed = collapse
        if pose.name.startswith(('forearm_', 'hand_')):
            delayed = ramp(frame, 37, 62)
        if pose.name.startswith(('shin_', 'foot_')):
            delayed = ramp(frame, 39, 67)
        if pose.name.startswith('tail_'):
            delayed = ramp(frame, 26, 65)
        pose.rotation_euler = rotation.slerp(final_rotations[pose.name], delayed).to_euler('XYZ')
    pitch = curve(frame, [(1, 0), (12, .22), (26, .06), (32, .12), (43, .75),
                           (52, 1.57), (58, 1.55), (69, 1.57), (79, 1.57)])
    # Brief slump before the kneel; chest follows forward as support gives way.
    slump = ramp(frame, 2, 12)*(1-ramp(frame, 18, 28))
    rig.pose.bones['chest'].rotation_euler.x += .16*slump
    rig.pose.bones['head'].rotation_euler.x += .10*slump
    # Small unequal recoil after contact, then gravity draws the legs down.
    recoil = math.sin(math.pi*max(0, min(1, (frame-49)/17)))
    if 49 < frame < 66:
        rig.pose.bones['shin_L'].rotation_euler.y += .14*recoil
        rig.pose.bones['shin_R'].rotation_euler.y -= .08*recoil
    transform = Matrix.Translation((0, -.34*collapse, 0)) @ Matrix.Translation(pivot)
    rig.pose.bones['root'].matrix = transform @ Matrix.Rotation(pitch, 4, 'X') @ Matrix.Translation(-pivot) @ root_rest
    rig['foot_ik_enabled'] = 0.0
    rig['face_expression'] = 0 if frame < 4 else 2 if frame < 16 else 3
    rig['face_blink'] = 0.0
    rig.update_tag()
    bpy.context.view_layer.update()
    for iteration in range(2):
        lowest = min(levels().values())
        matrix = rig.pose.bones['root'].matrix.copy()
        matrix.translation.z -= lowest
        rig.pose.bones['root'].matrix = matrix
        bpy.context.view_layer.update()
    contacts = levels()
    samples.append({'frame': frame, 'minimum': min(contacts.values()),
                    'body_minimum': contacts[body.name], 'head_minimum': contacts[head.name],
                    'root_pitch': pitch,
                    'knee_heights': [rig.pose.bones['shin_'+s].head.z for s in ['L', 'R']]})
    for name in ['foot_ik_enabled', 'face_expression', 'face_blink']:
        rig.keyframe_insert(data_path='["'+name+'"]', frame=frame)
    for pose in rig.pose.bones:
        pose.keyframe_insert('location', frame=frame)
        pose.keyframe_insert('rotation_euler', frame=frame)

for layer in action.layers:
    for strip in layer.strips:
        for bag in strip.channelbags:
            for fc in bag.fcurves:
                if fc.data_path in ['["face_expression"]', '["foot_ik_enabled"]']:
                    for key in fc.keyframe_points:
                        key.interpolation = 'CONSTANT'

scene.cycles.samples = 12
scene.render.resolution_x = scene.render.resolution_y = 900
scene.render.resolution_percentage = 100
camera = scene.camera


def render(name, location=(4, -7, 3.6)):
    camera.location = location
    camera.rotation_euler = (Vector((0, -.55, .85))-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = 3.8
    scene.render.filepath = str(OUT / 'Renders' / (name+'.png'))
    bpy.ops.render.render(write_still=True)


for frame in [1, 13, 25, 37, 49, 61, 79]:
    scene.frame_set(frame)
    render('death_'+str(frame).zfill(3))
render('death_079_side', (6, -.5, 3))
for texture in (SOURCE.parent / 'Textures').glob('*.png'):
    shutil.copy2(texture, OUT / 'Textures' / texture.name)
manifest = dict(source_manifest)
manifest['source'] = str(SOURCE.relative_to(ROOT))
manifest['source_sha256'] = source_hash
manifest['source_unchanged'] = hashlib.sha256(SOURCE.read_bytes()).hexdigest() == source_hash
manifest['scope'] = 'Native keyframe reinterpretation of observed Mixamo forward death; no imported motion data'
manifest['reference'] = {'url': 'https://www.mixamo.com/#/?page=1&query=two+handed+sword+death&type=Motion%2CMotionPack',
                         'name': 'Two Handed Sword Death', 'variant': 'Falling Forward Death',
                         'observed_frame_count': 79, 'overdrive': 50,
                         'adaptation': 'kneeling and delayed limb collapse; prone finish instead of reference roll'}
manifest['clips'] = [dict(c) for c in source_manifest['clips'] if c['name'] != 'Death']
manifest['clips'].append({'name': 'Death', 'action': action.name, 'start': 1, 'end': 79,
    'duration_seconds': 78/24, 'loop': False, 'key_pose': 69, 'hold_from_frame': 69,
    'phases': ['slump', 'knees_contact', 'support_loss', 'forward_collapse', 'limb_settle'], 'samples': samples})
rig.animation_data.action = bpy.data.actions['Monkey_Anim_v02_Idle']
scene.frame_start, scene.frame_end, scene.render.fps = 1, 49, 24
scene.frame_set(1)
scene['animation_stage'] = 'Mixamo forward death visual study; native kneel-collapse adaptation v05'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Woodland_Monkey_Animation_v05.blend'))
(OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
print('MONKEY_REFERENCE_DEATH_COMPLETE', samples[-1], flush=True)
