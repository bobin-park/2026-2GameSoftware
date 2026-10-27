"""Seven authoring clips, created only after the rig/resources commit."""
import bpy
import hashlib
import json
import math
import shutil
from pathlib import Path
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Monkey3D_Rig_v01/Woodland_Monkey_Rig_v01.blend'
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v01'
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'Textures').mkdir(exist_ok=True)
(OUT / 'Renders').mkdir(exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
body = bpy.data.objects['Unified sculpted body']
characters = [ob for ob in scene.objects if ob.type == 'MESH'
              and any(mod.type == 'ARMATURE' for mod in ob.modifiers)]
rest_points = [body.matrix_world @ vertex.co for vertex in body.data.vertices]
sole_indices = {side: [i for i, point in enumerate(rest_points) if point.z < .10 and point.x*sign > .08]
                for sign, side in [(-1, 'L'), (1, 'R')]}
rig.animation_data.action = None
for pose in rig.pose.bones:
    pose.location = (0, 0, 0)
    pose.rotation_mode = 'XYZ'
    pose.rotation_euler = (0, 0, 0)
bpy.context.view_layer.update()
control_rest = {name: rig.data.bones[name].matrix_local.copy() for name in
                ['foot_ik_L', 'foot_ik_R', 'knee_pole_L', 'knee_pole_R']}
root_axes = rig.data.bones['root'].matrix_local.to_3x3()
clip_specs = [
    ('Idle', 49, True, 13), ('Walk', 25, True, 7), ('Run', 17, True, 5),
    ('Harvest', 49, False, 23), ('ToolUse', 49, False, 23),
    ('Hit', 17, False, 5), ('Death', 49, False, 43),
]
manifest = {'source': str(SOURCE.relative_to(ROOT)),
            'source_sha256': hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
            'prerequisite_commit': '6d7cf2e', 'fps': 24, 'bones': 80,
            'scope': 'first animation pass, in-place clips; no game integration or facial animation',
            'clips': [], 'runtime_integrated': False}


def smooth(value):
    value = max(0, min(1, value))
    return value*value*(3-2*value)


def pulse(u, start, peak, end):
    if u < start or u > end:
        return 0
    if u < peak:
        return smooth((u-start)/(peak-start))
    return 1-smooth((u-peak)/(end-peak))


def set_world_root_translation(vector):
    rig.pose.bones['root'].location = root_axes.inverted() @ Vector(vector)


def target_matrix(name, offset):
    matrix = control_rest[name].copy()
    matrix.translation += Vector(offset)
    rig.pose.bones[name].matrix = matrix


def foot_levels():
    evaluated = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    levels = {side: min((body.matrix_world @ mesh.vertices[index].co).z for index in indices)
              for side, indices in sole_indices.items()}
    evaluated.to_mesh_clear()
    return levels


def all_lowest():
    lowest = float('inf')
    graph = bpy.context.evaluated_depsgraph_get()
    for ob in characters:
        evaluated = ob.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        lowest = min(lowest, min((ob.matrix_world @ vertex.co).z for vertex in mesh.vertices))
        evaluated.to_mesh_clear()
    return lowest


def render(name):
    camera = scene.camera
    camera.location = (4, -7, 3.6)
    target = (0, -.60, .65) if name == 'death' else (0, .16, 1.15)
    camera.rotation_euler = (Vector(target)-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = 3.65 if name == 'death' else 3.25
    scene.cycles.samples = 24
    scene.render.resolution_x = scene.render.resolution_y = 900
    scene.render.filepath = str(OUT / 'Renders' / (name+'.png'))
    bpy.ops.render.render(write_still=True)


for name, frames, loop, key_pose in clip_specs:
    action = bpy.data.actions.new('Monkey_Anim_v01_'+name)
    action.use_fake_user = True
    rig.animation_data.action = action
    contacts = []
    floor_errors = []
    for frame in range(1, frames+1):
        scene.frame_set(frame)
        u = (frame-1)/(frames-1)
        t = u*math.tau
        for pose in rig.pose.bones:
            pose.location = (0, 0, 0)
            pose.rotation_euler = (0, 0, 0)
        rig['foot_ik_enabled'] = 1.0
        root_shift = Vector((0, 0, 0))
        root_roll = 0
        foot_offsets = {'L': Vector((0, 0, 0)), 'R': Vector((0, 0, 0))}
        clearance = {'L': 0.0, 'R': 0.0}
        rig.pose.bones['chest'].rotation_euler.x = .010*math.sin(t)
        rig.pose.bones['head'].rotation_euler.y = .010*math.sin(t)
        for side in ['L', 'R']:
            rig.pose.bones['forearm_'+side].rotation_euler.x = -.06
        if name == 'Idle':
            root_shift.z = -.006*(1-math.cos(t))
            rig.pose.bones['head'].rotation_euler.y = .025*math.sin(t)
        elif name in ['Walk', 'Run']:
            stride = .115 if name == 'Walk' else .17
            height = .045 if name == 'Walk' else .075
            duty = .60 if name == 'Walk' else .55
            root_shift.z = -.012 if name == 'Walk' else -.037
            root_shift.z -= (.005 if name == 'Walk' else .010)*(1-math.cos(2*t))
            rig.pose.bones['chest'].rotation_euler.x = .035 if name == 'Walk' else .10
            for sign, side in [(-1, 'L'), (1, 'R')]:
                phase = (u + (0 if side == 'L' else .5)) % 1
                if phase < duty:
                    foot_offsets[side].y = -stride+2*stride*phase/duty
                    clearance[side] = 0
                else:
                    swing = (phase-duty)/(1-duty)
                    foot_offsets[side].y = stride-2*stride*smooth(swing)
                    clearance[side] = height*math.sin(math.pi*swing)**2
                foot_offsets[side].z = clearance[side]
                rig.pose.bones['upper_arm_'+side].rotation_euler.x = sign*(.22 if name == 'Walk' else .38)*math.sin(t)
                rig.pose.bones['forearm_'+side].rotation_euler.x = -.10-(.05 if name == 'Walk' else .15)*(1+sign*math.sin(t))
        elif name == 'Harvest':
            bend = pulse(u, .08, .40, .94)
            root_shift.z = -.045*bend
            rig.pose.bones['chest'].rotation_euler.x = .32*bend
            rig.pose.bones['spine'].rotation_euler.x = .12*bend
            rig.pose.bones['head'].rotation_euler.x = .10*bend
            for side in ['L', 'R']:
                rig.pose.bones['upper_arm_'+side].rotation_euler.x = -.85*bend
                rig.pose.bones['forearm_'+side].rotation_euler.x = -.10-.15*bend
                for digit in range(4):
                    rig.pose.bones['finger_'+side+'_'+str(digit)+'_1'].rotation_euler.x = .20*bend
        elif name == 'ToolUse':
            windup = pulse(u, .04, .25, .52)
            strike = pulse(u, .30, .46, .88)
            root_shift.z = -.018*strike
            rig.pose.bones['chest'].rotation_euler.x = -.07*windup+.16*strike
            rig.pose.bones['head'].rotation_euler.x = .05*strike
            for index in range(5):
                rig.pose.bones['tail_'+str(index)].rotation_euler.x = (.13*windup-.22*strike)*(1-index*.11)
                rig.pose.bones['tail_'+str(index)].rotation_euler.z = .06*windup-.12*strike
        elif name == 'Hit':
            recoil = pulse(u, 0, .22, .90)
            root_shift.y = .025*recoil
            root_shift.z = -.02*recoil
            rig.pose.bones['chest'].rotation_euler.x = -.19*recoil
            rig.pose.bones['head'].rotation_euler.x = -.14*recoil
            for side in ['L', 'R']:
                rig.pose.bones['upper_arm_'+side].rotation_euler.x = .16*recoil
        elif name == 'Death':
            fall = smooth(u/.82)
            rig['foot_ik_enabled'] = 0.0
            root_roll = 1.47*fall
            root_shift.y = -.12*fall
            rig.pose.bones['chest'].rotation_euler.x = .10*fall
            rig.pose.bones['head'].rotation_euler.x = -.08*fall
            rig.pose.bones['head'].rotation_euler.y = 0
            for sign, side in [(-1, 'L'), (1, 'R')]:
                rig.pose.bones['upper_arm_'+side].rotation_euler.x = -.45*fall
                rig.pose.bones['upper_arm_'+side].rotation_euler.z = sign*.16*fall
                rig.pose.bones['forearm_'+side].rotation_euler.x = -.20*fall
                rig.pose.bones['shin_'+side].rotation_euler.x = -.30*fall
            for index in range(5):
                rig.pose.bones['tail_'+str(index)].rotation_euler.x = (.65 if index == 0 else .05)*fall
        if name not in ['ToolUse', 'Death']:
            for index in range(5):
                rig.pose.bones['tail_'+str(index)].rotation_euler.z = .009*math.sin(t-index*.4)
        rig.pose.bones['root'].rotation_euler.x = root_roll
        set_world_root_translation(root_shift)
        bpy.context.view_layer.update()
        if name != 'Death':
            for side in ['L', 'R']:
                target_matrix('foot_ik_'+side, foot_offsets[side])
                target_matrix('knee_pole_'+side, (0, foot_offsets[side].y*.3, 0))
            bpy.context.view_layer.update()
            # Correct the evaluated skin sole, not only the ankle controller.
            for iteration in range(2):
                levels = foot_levels()
                for side in ['L', 'R']:
                    foot_offsets[side].z += clearance[side]-levels[side]
                    target_matrix('foot_ik_'+side, foot_offsets[side])
                bpy.context.view_layer.update()
            levels = foot_levels()
            planted = [side for side in ['L', 'R'] if clearance[side] < 1e-6]
            errors = [abs(levels[side]) for side in planted]
            floor_errors.extend(errors)
            contacts.append({'frame': frame, 'planted': planted, 'sole_height': levels,
                             'clearance': clearance})
        else:
            root_shift.z -= all_lowest()
            set_world_root_translation(root_shift)
            bpy.context.view_layer.update()
            floor_errors.append(abs(all_lowest()))
        rig.keyframe_insert(data_path='["foot_ik_enabled"]', frame=frame)
        for pose in rig.pose.bones:
            pose.keyframe_insert('location', frame=frame)
            pose.keyframe_insert('rotation_euler', frame=frame)
    info = {'name': name, 'action': action.name, 'start': 1, 'end': frames,
            'duration_seconds': (frames-1)/24, 'loop': loop, 'key_pose': key_pose,
            'in_place': True, 'max_ground_error': max(floor_errors, default=0),
            'contacts': contacts}
    if name in ['Walk', 'Run']:
        stride = .115 if name == 'Walk' else .17
        duty = .60 if name == 'Walk' else .55
        info['matching_forward_speed_author_units_per_second'] = 2*stride/((frames-1)/24*duty)
    if name == 'Harvest':
        info['event_frames'] = {'gather': 23}
    if name == 'ToolUse':
        info['event_frames'] = {'tail_tool_impact': 23}
    if name == 'Death':
        info['hold_from_frame'] = 41
    manifest['clips'].append(info)
    scene.frame_set(key_pose)
    render(name.lower())
    print('MONKEY_CLIP_READY', name, info['max_ground_error'], flush=True)

for source in SOURCE.parent.joinpath('Textures').glob('*.png'):
    shutil.copy2(source, OUT / 'Textures' / source.name)
for image in bpy.data.images:
    if image.packed_file:
        image.filepath_raw = '//Textures/'+image.name+'.png'
rig.animation_data.action = bpy.data.actions['Monkey_Anim_v01_Idle']
scene.frame_start, scene.frame_end, scene.render.fps = 1, 49, 24
scene.frame_set(1)
scene['animation_stage'] = 'seven essential first-pass clips; fixed painted face; in-place locomotion'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Woodland_Monkey_Animation_v01.blend'))
manifest['source_unchanged'] = hashlib.sha256(SOURCE.read_bytes()).hexdigest() == manifest['source_sha256']
assert manifest['source_unchanged']
(OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
print('MONKEY_ANIMATION_BUILD_COMPLETE', flush=True)
