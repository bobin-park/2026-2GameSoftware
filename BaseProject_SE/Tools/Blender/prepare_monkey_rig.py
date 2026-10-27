"""Refine approved game mesh weights, add foot IK and a tail equipment socket."""
import bpy
import json
import math
import shutil
import hashlib
from pathlib import Path
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Monkey3D_GameMesh_v01/Woodland_Monkey_GameMesh_v01.blend'
OUT = ROOT / 'Art/Blender/Monkey3D_Rig_v01'
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'Textures').mkdir(exist_ok=True)
(OUT / 'Renders').mkdir(exist_ok=True)
source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
body = bpy.data.objects['Unified sculpted body']
scene.frame_set(1)
rig.data.pose_position = 'REST'


def smooth(a, b, value):
    t = min(1, max(0, (value-a)/(b-a)))
    return t*t*(3-2*t)


def distance(point, bone):
    a, b = bone.head_local, bone.tail_local
    delta = b-a
    t = min(1, max(0, (point-a).dot(delta)/delta.length_squared))
    return (point-a-delta*t).length


def field(point, names, width=.065, limit=4):
    values = sorted((distance(point, rig.data.bones[name]), name) for name in names)[:limit]
    weights = [(name, math.exp(-((d-values[0][0])/width)**2)) for d, name in values]
    total = sum(weight for name, weight in weights)
    return {name: weight/total for name, weight in weights}


# Keep torso rotation independent of the distant limbs. Mix overlapping regions
# continuously, so shoulders/hips do not acquire a hard classification seam.
group_indices = {group.name: group.index for group in body.vertex_groups}
max_influences = 0
torso_limb_leak = 0
for vertex in body.data.vertices:
    point = body.matrix_world @ vertex.co
    side = 'L' if point.x < 0 else 'R'
    arm_height = max(smooth(.40, .56, point.z), smooth(.48, .60, abs(point.x)))
    arm_amount = smooth(.32, .50, abs(point.x))*arm_height
    leg_width = max(smooth(.07, .19, abs(point.x)), 1-smooth(.34, .48, point.z))
    leg_amount = (1-smooth(.53, .72, point.z))*leg_width
    leg_amount *= 1-arm_amount
    torso_amount = 1-arm_amount-leg_amount
    weights = {}
    memberships = [(torso_amount, ['pelvis', 'spine', 'chest'])]
    arm_names = ['scapula_'+side, 'upper_arm_'+side, 'forearm_'+side, 'hand_'+side]
    if abs(point.x) > .57 and point.z < .69:
        arm_names += [name for name in group_indices if name.startswith(('finger_'+side, 'thumb_'+side))]
    memberships.append((arm_amount, arm_names))
    leg_names = ['thigh_'+side, 'shin_'+side, 'foot_'+side]
    foot_amount = 1-smooth(.10, .16, point.z)
    foot_names = ['foot_'+side]
    foot_names += [name for name in group_indices if name.startswith(('toe_'+side, 'hallux_'+side))]
    memberships.append((leg_amount*(1-foot_amount), leg_names))
    memberships.append((leg_amount*foot_amount, foot_names))
    for amount, names in memberships:
        if amount < 1e-7:
            continue
        for name, weight in field(point, names).items():
            weights[name] = weights.get(name, 0)+amount*weight
    chosen = sorted(weights.items(), key=lambda pair: pair[1], reverse=True)[:8]
    total = sum(weight for name, weight in chosen)
    for group in list(vertex.groups):
        body.vertex_groups[group.group].remove([vertex.index])
    for name, weight in chosen:
        body.vertex_groups[name].add([vertex.index], weight/total, 'REPLACE')
    max_influences = max(max_influences, len(chosen))
    if abs(point.x) < .28 and .72 < point.z < 1.07:
        torso_limb_leak = max(torso_limb_leak, sum(weight/total for name, weight in chosen
                                                  if name.startswith(('thigh_', 'shin_', 'arm_', 'forearm_'))))

rig.animation_data.action = None
for pose in rig.pose.bones:
    pose.location = (0, 0, 0)
    pose.rotation_mode = 'XYZ'
    pose.rotation_euler = (0, 0, 0)
rig.data.pose_position = 'POSE'
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode='EDIT')
for side in ['L', 'R']:
    foot = rig.data.edit_bones['foot_'+side]
    control = rig.data.edit_bones.new('foot_ik_'+side)
    control.head, control.tail = foot.head.copy(), foot.tail.copy()
    control.parent = rig.data.edit_bones['root']
    control.use_deform = False
    knee = rig.data.edit_bones['shin_'+side].head.copy()
    pole = rig.data.edit_bones.new('knee_pole_'+side)
    pole.head = (knee.x, knee.y-.65, knee.z)
    pole.tail = pole.head+Vector((0, 0, .12))
    pole.parent = rig.data.edit_bones['root']
    pole.use_deform = False
socket = rig.data.edit_bones.new('tail_grip')
socket.head, socket.tail = (.50, .625, 1.20), (.50, .625, 1.40)
socket.parent = rig.data.edit_bones['tail_4']
socket.use_deform = False
bpy.ops.object.mode_set(mode='OBJECT')
controls = rig.data.collections.new('Foot IK and tail socket')
for bone in rig.data.bones:
    if not bone.use_deform:
        controls.assign(bone)
rig['foot_ik_enabled'] = 0.0
rig.id_properties_ui('foot_ik_enabled').update(min=0, max=1,
    description='0 keeps existing FK clips; 1 enables ankle targets and knee poles')
ik_constraints = []
for side in ['L', 'R']:
    constraint = rig.pose.bones['shin_'+side].constraints.new('IK')
    constraint.name = 'Foot plant two bone IK'
    constraint.target, constraint.subtarget = rig, 'foot_ik_'+side
    constraint.pole_target, constraint.pole_subtarget = rig, 'knee_pole_'+side
    constraint.chain_count = 2
    constraint.use_stretch = False
    constraint.iterations = 64
    rig.pose.bones['thigh_'+side].ik_stretch = 0
    rig.pose.bones['shin_'+side].ik_stretch = 0
    rotation = rig.pose.bones['foot_'+side].constraints.new('COPY_ROTATION')
    rotation.name = 'Foot follows ankle controller'
    rotation.target, rotation.subtarget = rig, 'foot_ik_'+side
    rotation.target_space = rotation.owner_space = 'WORLD'
    for item in [constraint, rotation]:
        driver = item.driver_add('influence').driver
        variable = driver.variables.new()
        variable.name = 'enabled'
        variable.targets[0].id = rig
        variable.targets[0].data_path = '["foot_ik_enabled"]'
        driver.expression = 'enabled'
    ik_constraints.append((side, constraint))
rig['foot_ik_enabled'] = 1.0
bpy.context.view_layer.update()
pole_angles = {}
for side, constraint in ik_constraints:
    expected = rig.data.bones['shin_'+side].head_local.copy()
    best = (1e9, 0)
    for index in range(144):
        angle = -math.pi+index*math.tau/144
        constraint.pole_angle = angle
        bpy.context.view_layer.update()
        error = (rig.pose.bones['shin_'+side].head-expected).length
        if error < best[0]:
            best = (error, angle)
    constraint.pole_angle = best[1]
    pole_angles[side] = {'angle': best[1], 'rest_knee_error': best[0]}
rig['foot_ik_enabled'] = 0.0
bpy.context.view_layer.update()

# Reuse the existing approved 2D torch only as an attachment preview.
torch_image = bpy.data.images.load(str(ROOT / 'SimpleGame/Assets/Sprites/Fire/torch-body-2d.png'))
torch_image.pack()
torch_image.filepath_raw = '//Textures/torch-body-2d.png'
shutil.copy2(ROOT / 'SimpleGame/Assets/Sprites/Fire/torch-body-2d.png', OUT / 'Textures/torch-body-2d.png')
torch_mat = bpy.data.materials.new('Existing 2D torch socket preview')
torch_mat.use_nodes = True
nodes, links = torch_mat.node_tree.nodes, torch_mat.node_tree.links
shader = nodes.get('Principled BSDF')
tex = nodes.new('ShaderNodeTexImage')
tex.image = torch_image
links.new(tex.outputs['Color'], shader.inputs['Base Color'])
links.new(tex.outputs['Alpha'], shader.inputs['Alpha'])
shader.inputs['Roughness'].default_value = .8
torch_mat.surface_render_method = 'DITHERED'
anchor = bpy.data.objects.new('Tail_Equipment_Anchor', None)
scene.collection.objects.link(anchor)
anchor.empty_display_type = 'ARROWS'
anchor.empty_display_size = .12
follow = anchor.constraints.new('COPY_TRANSFORMS')
follow.target, follow.subtarget = rig, 'tail_grip'
quad = bpy.data.meshes.new('Existing 2D torch quad')
quad.from_pydata([(-.30, -.27, 0), (.30, -.27, 0), (.30, .63, 0), (-.30, .63, 0)],
                 [], [(0, 1, 2, 3)])
quad.uv_layers.new(name='UVMap')
for loop, uv in zip(quad.uv_layers.active.data, [(0, 0), (1, 0), (1, 1), (0, 1)]):
    loop.uv = uv
preview = bpy.data.objects.new('PREVIEW_existing_2D_torch', quad)
scene.collection.objects.link(preview)
preview.parent = anchor
quad.materials.append(torch_mat)
preview.hide_render = True
preview.hide_viewport = True
anchor['purpose'] = 'Tail tool socket; local +Y is shaft/up, local +Z is quad normal'

scene.cycles.samples = 24
scene.render.resolution_x = scene.render.resolution_y = 900
camera = scene.camera


def render(name, location=(4, -7, 3.6), target=(0, .16, 1.15), scale=3.05):
    camera.location = location
    camera.rotation_euler = (Vector(target)-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = scale
    scene.render.filepath = str(OUT / 'Renders' / (name+'.png'))
    bpy.ops.render.render(write_still=True)


rig.animation_data.action = bpy.data.actions['Monkey_v06_Walk']
scene.frame_set(7)
render('01_weighted_walk')
rig.animation_data.action = None
for pose in rig.pose.bones:
    pose.location = (0, 0, 0)
    pose.rotation_euler = (0, 0, 0)
rig['foot_ik_enabled'] = 1.0
bpy.context.view_layer.update()
targets = {name: rig.pose.bones[name].matrix.copy() for name in
           ['foot_ik_L', 'foot_ik_R', 'knee_pole_L', 'knee_pole_R']}
plant_results = []
for index, (shift, drop) in enumerate([(-.025, -.025), (0, 0), (.025, -.04)]):
    rig.pose.bones['root'].location = (shift, drop, 0)
    bpy.context.view_layer.update()
    for name, matrix in targets.items():
        rig.pose.bones[name].matrix = matrix
    bpy.context.view_layer.update()
    errors = {side: (rig.pose.bones['shin_'+side].tail-targets['foot_ik_'+side].translation).length
              for side in ['L', 'R']}
    plant_results.append({'root_shift': shift, 'root_drop': drop, 'ankle_target_error': errors})
    if index == 2:
        render('02_ik_planted_body_shift')
rig.pose.bones['root'].location = (0, 0, 0)
bpy.context.view_layer.update()
for name, matrix in targets.items():
    rig.pose.bones[name].matrix = matrix
rig['foot_ik_enabled'] = 0.0
rig.animation_data.action = bpy.data.actions['Monkey_v06_Idle']
scene.frame_set(1)
preview.hide_viewport = False
preview.hide_render = False
render('03_tail_2d_torch_socket')
preview.hide_render = True
preview.hide_viewport = True
render('04_front_default')
for source in SOURCE.parent.joinpath('Textures').glob('*.png'):
    shutil.copy2(source, OUT / 'Textures' / source.name)
for image in bpy.data.images:
    if image.packed_file:
        image.filepath_raw = '//Textures/'+image.name+'.png'
rig['rig_stage'] = 'regional skin weights, foot IK switch, tail grip attachment'
scene['remaining_work'] = 'production animation clips and runtime integration'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Woodland_Monkey_Rig_v01.blend'))
report = {'source_sha256': source_hash,
          'source_unchanged': hashlib.sha256(SOURCE.read_bytes()).hexdigest() == source_hash,
          'bones': len(rig.data.bones), 'max_body_influences': max_influences,
          'torso_limb_leak': torso_limb_leak, 'pole_calibration': pole_angles,
          'plant_tests': plant_results, 'socket': 'tail_grip',
          'socket_parent': 'tail_4', 'preview_uses_existing_2d_torch': True,
          'default_ik_enabled': 0, 'runtime_integrated': False}
(OUT / 'rig_report.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('MONKEY_RIG_PREPARED', json.dumps(report), flush=True)
