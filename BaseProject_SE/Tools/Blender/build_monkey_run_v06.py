"""Rebind knee centers, preserve other evaluated motions, and author a true run cycle."""
import bpy
import hashlib
import json
import math
import shutil
from pathlib import Path
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Monkey3D_Animation_v05/Woodland_Monkey_Animation_v05.blend'
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v06'
for folder in [OUT, OUT/'Renders', OUT/'Textures']:
    folder.mkdir(parents=True, exist_ok=True)
source_manifest = json.loads((SOURCE.parent/'manifest.json').read_text(encoding='utf-8'))
source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
body = bpy.data.objects['Unified sculpted body']
names = [b.name for b in rig.data.bones]
old_rest = {b.name: b.matrix_local.copy() for b in rig.data.bones}
old_inverse = {name: matrix.inverted() for name, matrix in old_rest.items()}
captured = {}
for clip in source_manifest['clips']:
    if clip['name'] == 'Run':
        continue
    rig.animation_data.action = bpy.data.actions[clip['action']]
    frames = []
    for frame in range(1, clip['end']+1):
        scene.frame_set(frame)
        bpy.context.view_layer.update()
        frames.append(({p.name: p.matrix.copy() @ old_inverse[p.name] for p in rig.pose.bones},
                       {key: float(rig.get(key, 0)) for key in ['face_expression', 'face_blink']}))
    captured[clip['name']] = frames
rig.animation_data.action = None
rig['foot_ik_enabled'] = 0.0
for pose in rig.pose.bones:
    pose.matrix_basis = Matrix.Identity(4)
rig.update_tag()
bpy.context.view_layer.update()
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode='EDIT')
changes = {}
for side, sign in [('L', -1), ('R', 1)]:
    thigh = rig.data.edit_bones['thigh_'+side]
    shin = rig.data.edit_bones['shin_'+side]
    previous = shin.head.copy()
    knee = Vector((sign*.21, -.055, .416))
    thigh.tail = knee
    shin.head = knee
    pole = rig.data.edit_bones['knee_pole_'+side]
    old_pole = pole.head.copy()
    pole.head = (sign*.21, -.90, .43)
    pole.tail = pole.head+Vector((0, 0, .12))
    changes[side] = {'old_knee': list(previous), 'new_knee': list(knee),
                     'old_pole': list(old_pole), 'new_pole': list(pole.head)}
bpy.ops.object.mode_set(mode='OBJECT')
new_rest = {b.name: b.matrix_local.copy() for b in rig.data.bones}
controls = {name: new_rest[name].copy() for name in names if name.startswith(('foot_ik_', 'knee_pole_'))}
clips = []
for source_clip in source_manifest['clips']:
    if source_clip['name'] == 'Run':
        continue
    clip = dict(source_clip)
    action = bpy.data.actions.new('Monkey_Anim_v06_'+clip['name'])
    action.use_fake_user = True
    rig.animation_data.action = action
    for frame, (deforms, properties) in enumerate(captured[clip['name']], 1):
        scene.frame_set(frame)
        targets = {name: deforms[name] @ new_rest[name] for name in names}
        for pose in rig.pose.bones:
            if pose.parent:
                basis = new_rest[pose.name].inverted() @ new_rest[pose.parent.name]
                basis = basis @ targets[pose.parent.name].inverted() @ targets[pose.name]
            else:
                basis = new_rest[pose.name].inverted() @ targets[pose.name]
            pose.matrix_basis = basis
            pose.keyframe_insert('location', frame=frame)
            pose.keyframe_insert('rotation_euler', frame=frame)
            pose.keyframe_insert('scale', frame=frame)
        rig['foot_ik_enabled'] = 0.0
        for key, value in properties.items():
            rig[key] = value
        for key in ['foot_ik_enabled', 'face_expression', 'face_blink']:
            rig.keyframe_insert(data_path='["'+key+'"]', frame=frame)
    clip['action'] = action.name
    clip['retargeted_skin_transforms'] = True
    clips.append(clip)

# Recalibrate each knee pole to the newly centered rest knee.
rig.animation_data.action = None
for pose in rig.pose.bones:
    pose.matrix_basis = Matrix.Identity(4)
rig['foot_ik_enabled'] = 1.0
rig.update_tag()
bpy.context.view_layer.update()
pole_angles = {}
for side in ['L', 'R']:
    constraint = next(c for c in rig.pose.bones['shin_'+side].constraints if c.type == 'IK')
    expected = rig.data.bones['shin_'+side].head_local
    best = (1e9, 0)
    for index in range(360):
        angle = -math.pi+index*math.tau/360
        constraint.pole_angle = angle
        bpy.context.view_layer.update()
        error = (rig.pose.bones['shin_'+side].head-expected).length
        if error < best[0]:
            best = (error, angle)
    constraint.pole_angle = best[1]
    pole_angles[side] = {'angle': best[1], 'rest_knee_error': best[0]}
action = bpy.data.actions.new('Monkey_Anim_v06_Run')
action.use_fake_user = True
rig.animation_data.action = action
sole_indices = {side: [v.index for v in body.data.vertices
                       if (body.matrix_world @ v.co).z < .10 and (body.matrix_world @ v.co).x*sign > .08]
                for side, sign in [('L', -1), ('R', 1)]}
root_axes = new_rest['root'].to_3x3()
root_pivot = rig.data.bones['pelvis'].head_local.copy()


def smooth(t):
    t = max(0, min(1, t))
    return t*t*(3-2*t)


def aim(name, direction):
    pose = rig.pose.bones[name]
    matrix = pose.matrix.copy()
    delta = (matrix.to_3x3() @ Vector((0, 1, 0))).rotation_difference(Vector(direction).normalized())
    center = matrix.translation.copy()
    pose.matrix = Matrix.Translation(center) @ delta.to_matrix().to_4x4() @ Matrix.Translation(-center) @ matrix
    bpy.context.view_layer.update()


def foot_levels():
    evaluated = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    levels = {s: min((body.matrix_world @ mesh.vertices[i].co).z for i in ids)
              for s, ids in sole_indices.items()}
    evaluated.to_mesh_clear()
    return levels


contacts = []
for frame in range(1, 22):
    scene.frame_set(frame)
    u = (frame-1)/20
    phase = u*math.tau
    for pose in rig.pose.bones:
        pose.matrix_basis = Matrix.Identity(4)
    rig['foot_ik_enabled'] = 1.0
    rig['face_expression'] = 0.0
    rig['face_blink'] = 0.0
    rig.update_tag()
    root_drop = -.085-.025*math.cos(2*phase-.8*math.pi)
    shift = Vector((.012*math.sin(phase), 0, root_drop))
    root_transform = Matrix.Translation(shift) @ Matrix.Translation(root_pivot)
    rig.pose.bones['root'].matrix = root_transform @ Matrix.Rotation(.12, 4, 'X') @ Matrix.Translation(-root_pivot) @ new_rest['root']
    rig.pose.bones['chest'].rotation_euler.y = .035*math.sin(phase)
    rig.pose.bones['head'].rotation_euler.x = -.065
    bpy.context.view_layer.update()
    for side, sign in [('L', -1), ('R', 1)]:
        # Opposite arm advances with the leg; aim in world space, not mirrored local axes.
        swing = -sign*math.cos(phase)
        aim('upper_arm_'+side, (sign*.15, .58*swing, -.85))
        aim('forearm_'+side, (sign*.08, -.78+.20*swing, -.25))
        rig.pose.bones['hand_'+side].rotation_euler.x = -.06
    for index in range(5):
        rig.pose.bones['tail_'+str(index)].rotation_euler.z = .035*math.sin(phase-index*.40)
        rig.pose.bones['tail_'+str(index)].rotation_euler.x = .018*math.sin(2*phase-index*.35)
    bpy.context.view_layer.update()
    clearances = {}
    targets = {}
    planted = []
    for side, offset in [('L', 0), ('R', .5)]:
        p = (u+offset) % 1
        duty = .40
        if p < duty:
            travel = p/duty
            y = -.22+.44*travel
            clearance = 0.0
            roll = -.10*(1-smooth(travel/.25))+.27*smooth((travel-.60)/.40)
            planted.append(side)
        else:
            travel = (p-duty)/(1-duty)
            y = .22-.44*smooth(travel)
            clearance = .17*math.sin(math.pi*travel)
            roll = .27*(1-smooth(travel))-.10*smooth(travel)
        target = controls['foot_ik_'+side].copy()
        center = target.translation.copy()+Vector((0, y, clearance))
        target = Matrix.Rotation(roll, 4, 'X') @ target
        target.translation = center
        targets[side] = target
        clearances[side] = clearance
        rig.pose.bones['foot_ik_'+side].matrix = target
        pole = controls['knee_pole_'+side].copy()
        pole.translation.y += y*.15
        rig.pose.bones['knee_pole_'+side].matrix = pole
    bpy.context.view_layer.update()
    for iteration in range(3):
        levels = foot_levels()
        for side in ['L', 'R']:
            targets[side].translation.z += clearances[side]-levels[side]
            rig.pose.bones['foot_ik_'+side].matrix = targets[side]
        bpy.context.view_layer.update()
    levels = foot_levels()
    contacts.append({'frame': frame, 'planted': planted, 'sole_height': levels,
                     'clearance': clearances,
                     'ankle_target_error': {s: (rig.pose.bones['shin_'+s].tail-targets[s].translation).length for s in ['L', 'R']}})
    for key in ['foot_ik_enabled', 'face_expression', 'face_blink']:
        rig.keyframe_insert(data_path='["'+key+'"]', frame=frame)
    for pose in rig.pose.bones:
        pose.keyframe_insert('location', frame=frame)
        pose.keyframe_insert('rotation_euler', frame=frame)
        pose.keyframe_insert('scale', frame=frame)

for clip_action in [bpy.data.actions[c['action']] for c in clips]+[action]:
    for layer in clip_action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for fc in bag.fcurves:
                    for key in fc.keyframe_points:
                        key.interpolation = 'CONSTANT' if fc.data_path in ['["face_expression"]', '["foot_ik_enabled"]'] else 'LINEAR'
clips.append({'name': 'Run', 'action': action.name, 'start': 1, 'end': 21, 'duration_seconds': 20/24,
              'loop': True, 'key_pose': 5, 'in_place': True, 'contacts': contacts,
              'matching_forward_speed_author_units_per_second': .44/(20/24*.40),
              'stance_fraction': .40})
scene.cycles.samples = 12
scene.render.resolution_x = scene.render.resolution_y = 900
camera = scene.camera
for label, location in [('front', (4, -7, 3.6)), ('side', (6, 0, 2.7))]:
    camera.location = location
    camera.rotation_euler = (Vector((0, .1, 1.15))-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = 3.2
    for frame in [1, 5, 9, 13, 17]:
        scene.frame_set(frame)
        scene.render.filepath = str(OUT/'Renders'/('run_'+label+'_'+str(frame).zfill(3)+'.png'))
        bpy.ops.render.render(write_still=True)
for texture in (SOURCE.parent/'Textures').glob('*.png'):
    shutil.copy2(texture, OUT/'Textures'/texture.name)
manifest = dict(source_manifest)
manifest.update({'source': str(SOURCE.relative_to(ROOT)), 'source_sha256': source_hash,
    'source_unchanged': hashlib.sha256(SOURCE.read_bytes()).hexdigest() == source_hash,
    'scope': 'knee rebind and true run cycle; other active clips preserve sampled deformation',
    'clips': clips, 'rig_changes': changes, 'pole_calibration': pole_angles,
    'legacy_actions': 'Earlier actions remain archival only; use manifest v06 actions with new rest rig'})
rig.animation_data.action = action
scene.frame_start, scene.frame_end, scene.render.fps = 1, 21, 24
scene.frame_set(1)
scene['animation_stage'] = 'centered knees, retargeted preserved actions, run v06'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Woodland_Monkey_Animation_v06.blend'))
(OUT/'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
print('RUN_V06_COMPLETE', json.dumps(contacts), flush=True)
