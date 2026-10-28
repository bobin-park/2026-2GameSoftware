"""Preserve approved silhouette; staged side-collapse and UV facial expressions."""
import bpy
import hashlib
import json
import math
import shutil
from pathlib import Path
from mathutils import Euler, Matrix, Vector

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Monkey3D_Animation_v01/Woodland_Monkey_Animation_v01.blend'
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v02'
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'Textures').mkdir(exist_ok=True)
(OUT / 'Renders').mkdir(exist_ok=True)
source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
head = bpy.data.objects['Simple rounded A head']
body = bpy.data.objects['Unified sculpted body']
characters = [ob for ob in scene.objects if ob.type == 'MESH'
              and any(mod.type == 'ARMATURE' for mod in ob.modifiers)]
old_manifest = json.loads((SOURCE.parent / 'manifest.json').read_text(encoding='utf-8'))
rig.animation_data.action = None
for pose in rig.pose.bones:
    pose.location = (0, 0, 0)
    pose.rotation_euler = (0, 0, 0)
rig['foot_ik_enabled'] = 0.0
bpy.context.view_layer.update()


def smooth(value):
    value = max(0, min(1, value))
    return value*value*(3-2*value)


def ramp(u, a, b):
    return smooth((u-a)/(b-a))


def linear(rgb):
    return tuple(c/12.92 if c <= .04045 else ((c+.055)/1.055)**2.4 for c in rgb)


# Reuse the original procedural cream/fur paint under the approved baked face.
# Expression pixels are baked natively, while neutral keeps the exact old image.
original_material = head.data.materials[0]
bake_material = original_material.copy()
head.data.materials[0] = bake_material
nodes, links = bake_material.node_tree.nodes, bake_material.node_tree.links
base = next(node for node in nodes if node.type == 'MIX_RGB'
            and node.inputs[1].is_linked and node.inputs[2].is_linked
            and node.inputs[1].links[0].from_node.type == 'TEX_IMAGE'
            and node.inputs[1].links[0].from_node.image.name == 'Fur_BaseColor')
coordinates = next(node for node in nodes if node.type == 'SEPXYZ')
xx, yy, zz = [coordinates.outputs[name] for name in ['X', 'Y', 'Z']]


def calc(operation, a, b=None):
    node = nodes.new('ShaderNodeMath')
    node.operation = operation
    for i, value in enumerate([a] if b is None else [a, b]):
        if isinstance(value, (int, float)):
            node.inputs[i].default_value = value
        else:
            links.new(value, node.inputs[i])
    return node.outputs[0]


front = calc('LESS_THAN', yy, -.20)


def ellipse(cx, cz, rx, rz):
    x = calc('DIVIDE', calc('SUBTRACT', xx, cx), rx)
    z = calc('DIVIDE', calc('SUBTRACT', zz, cz), rz)
    distance = calc('ADD', calc('MULTIPLY', x, x), calc('MULTIPLY', z, z))
    return calc('MULTIPLY', calc('LESS_THAN', distance, 1), front)


current = base.outputs['Color']


def layer(mask, color):
    global current
    node = nodes.new('ShaderNodeMixRGB')
    links.new(mask, node.inputs[0])
    links.new(current, node.inputs[1])
    node.inputs[2].default_value = (*linear(color), 1)
    current = node.outputs[0]


def stroke(cx, width, curve, thickness, color):
    x = calc('DIVIDE', calc('SUBTRACT', xx, cx), width)
    height = curve(x)
    line = calc('LESS_THAN', calc('ABSOLUTE', calc('SUBTRACT', zz, height)), thickness)
    limit = calc('LESS_THAN', calc('ABSOLUTE', x), 1)
    layer(calc('MULTIPLY', calc('MULTIPLY', line, limit), front), color)


maps = {'Neutral': bpy.data.images['A_SimpleFace_BaseColor']}
for name in ['Blink', 'Happy', 'HappyBlink', 'Hit', 'Death']:
    current = base.outputs['Color']
    closed = name in ['Blink', 'HappyBlink', 'Hit', 'Death']
    for sign in [-1, 1]:
        ex = sign*.170
        if not closed:
            for cx, cz, rx, rz, color in [
                (ex, 2.080, .095, .108, (.94, .91, .82)),
                (ex+.004, 2.070, .057, .076, (.23, .105, .035)),
                (ex+.004, 2.068, .051, .068, (.43, .23, .09)),
                (ex+.006, 2.068, .028, .045, (.025, .018, .012)),
                (ex-.009, 2.102, .012, .014, (.99, .98, .93)),
                (ex+.019, 2.044, .005, .006, (.85, .81, .67)),
            ]:
                layer(ellipse(cx, cz, rx, rz), color)
        elif name == 'Hit':
            stroke(ex, .079, lambda x: calc('ADD', 2.063, calc('MULTIPLY', .022, calc('ABSOLUTE', x))),
                   .007, (.28, .13, .065))
        else:
            arch = .019 if name == 'HappyBlink' else -.007
            stroke(ex, .082, lambda x, arch=arch: calc('ADD', 2.062,
                   calc('MULTIPLY', arch, calc('SUBTRACT', 1, calc('MULTIPLY', x, x)))),
                   .006, (.28, .13, .065))
        brow_arch = .010 if name == 'Death' else .020
        brow_z = 2.257 if name in ['Happy', 'HappyBlink'] else 2.247
        stroke(ex, .074, lambda x, brow_arch=brow_arch, brow_z=brow_z:
               calc('ADD', brow_z, calc('MULTIPLY', brow_arch,
                    calc('SUBTRACT', 1, calc('MULTIPLY', x, x)))), .006, (.28, .13, .065))
    layer(ellipse(0, 1.958, .043, .027), (.23, .11, .055))
    layer(ellipse(-.009, 1.967, .012, .005), (.43, .24, .12))
    if name in ['Happy', 'HappyBlink']:
        mx = calc('DIVIDE', xx, .105)
        square = calc('MULTIPLY', mx, mx)
        top = calc('ADD', 1.840, calc('MULTIPLY', .025, square))
        bottom = calc('ADD', 1.800, calc('MULTIPLY', .065, square))
        mouth = calc('MULTIPLY', calc('LESS_THAN', calc('ABSOLUTE', mx), 1),
                     calc('MULTIPLY', calc('LESS_THAN', zz, top), calc('GREATER_THAN', zz, bottom)))
        mouth = calc('MULTIPLY', mouth, front)
        layer(mouth, (.25, .105, .060))
        layer(calc('MULTIPLY', mouth, ellipse(0, 1.840, .062, .008)), (.97, .92, .78))
        layer(calc('MULTIPLY', mouth, ellipse(0, 1.808, .040, .009)), (.76, .35, .25))
    elif name == 'Hit':
        layer(ellipse(0, 1.825, .037, .027), (.28, .12, .065))
    else:
        amount = .004 if name == 'Death' else .030
        stroke(0, .075 if name == 'Death' else .10,
               lambda x, amount=amount: calc('ADD', 1.821,
                      calc('MULTIPLY', amount, calc('MULTIPLY', x, x))),
               .0055, (.29, .13, .065))
    image = bpy.data.images.new('Face_'+name+'_v02', width=2048, height=2048, alpha=True)
    bake_node = nodes.new('ShaderNodeTexImage')
    bake_node.image = image
    nodes.active = bake_node
    emission = nodes.new('ShaderNodeEmission')
    links.new(current, emission.inputs['Color'])
    output = nodes.get('Material Output')
    links.new(emission.outputs[0], output.inputs['Surface'])
    bpy.ops.object.select_all(action='DESELECT')
    head.select_set(True)
    bpy.context.view_layer.objects.active = head
    scene.cycles.samples = 1
    scene.render.bake.use_selected_to_active = False
    bpy.ops.object.bake(type='EMIT', margin=16)
    image.filepath_raw = str(OUT / 'Textures' / (image.name+'.png'))
    image.file_format = 'PNG'
    image.save()
    image.pack()
    maps[name] = image
    print('FACE_MAP_READY', name, flush=True)

face_material = original_material.copy()
face_material.name = 'Approved hand painted face expressions v02'
head.data.materials[0] = face_material
nodes, links = face_material.node_tree.nodes, face_material.node_tree.links
rig['face_expression'] = 0
rig.id_properties_ui('face_expression').update(min=0, max=3,
    description='0 Neutral, 1 Happy, 2 Hit, 3 Death')
rig['face_blink'] = 0.0
rig.id_properties_ui('face_blink').update(min=0, max=1, description='Neutral/Happy eyelid closure')


def driven_value(property_name):
    node = nodes.new('ShaderNodeValue')
    node.label = property_name
    driver = node.outputs[0].driver_add('default_value').driver
    variable = driver.variables.new()
    variable.name = 'value'
    variable.targets[0].id = rig
    variable.targets[0].data_path = '["'+property_name+'"]'
    driver.expression = 'value'
    return node.outputs[0]


state = driven_value('face_expression')
blink = driven_value('face_blink')


def texture(image):
    node = nodes.new('ShaderNodeTexImage')
    node.image = image
    return node.outputs['Color']


def mix(factor, a, b):
    node = nodes.new('ShaderNodeMixRGB')
    links.new(factor, node.inputs[0])
    links.new(a, node.inputs[1])
    links.new(b, node.inputs[2])
    return node.outputs[0]


selected = texture(maps['Neutral'])
for number, name in [(1, 'Happy'), (2, 'Hit'), (3, 'Death')]:
    compare = nodes.new('ShaderNodeMath')
    compare.operation = 'COMPARE'
    links.new(state, compare.inputs[0])
    compare.inputs[1].default_value = number
    compare.inputs[2].default_value = .1
    color = texture(maps[name])
    if name == 'Happy':
        color = mix(blink, color, texture(maps['HappyBlink']))
    selected = mix(compare.outputs[0], selected, color)
# Apply the neutral blink only to neutral state; other mouths stay unchanged.
neutral_compare = nodes.new('ShaderNodeMath')
neutral_compare.operation = 'COMPARE'
links.new(state, neutral_compare.inputs[0])
neutral_compare.inputs[1].default_value = 0
neutral_compare.inputs[2].default_value = .1
multiply = nodes.new('ShaderNodeMath')
multiply.operation = 'MULTIPLY'
links.new(neutral_compare.outputs[0], multiply.inputs[0])
links.new(blink, multiply.inputs[1])
selected = mix(multiply.outputs[0], selected, texture(maps['Blink']))
links.new(selected, nodes.get('Principled BSDF').inputs['Base Color'])

# Preserve six body clips. New facial properties are recorded in their copies.
new_clips = []
for old in old_manifest['clips']:
    if old['name'] == 'Death':
        continue
    action = bpy.data.actions[old['action']].copy()
    action.name = old['action'].replace('_v01_', '_v02_')
    action.use_fake_user = True
    rig.animation_data.action = action
    for frame in range(1, old['end']+1):
        scene.frame_set(frame)
        rig['face_expression'] = 0
        rig['face_blink'] = 0.0
        if old['name'] == 'Idle':
            rig['face_blink'] = max(0, 1-abs(frame-30)/2)
        elif old['name'] == 'Harvest' and 20 <= frame <= 37:
            rig['face_expression'] = 1
        elif old['name'] == 'Hit' and 2 <= frame <= 12:
            rig['face_expression'] = 2
        rig.keyframe_insert(data_path='["face_expression"]', frame=frame)
        rig.keyframe_insert(data_path='["face_blink"]', frame=frame)
    info = dict(old)
    info['action'] = action.name
    new_clips.append(info)

rig.animation_data.action = None
for pose in rig.pose.bones:
    pose.location = (0, 0, 0)
    pose.rotation_euler = (0, 0, 0)
controls = {name: rig.data.bones[name].matrix_local.copy() for name in
            ['foot_ik_L', 'foot_ik_R', 'knee_pole_L', 'knee_pole_R']}
root_rest = rig.data.bones['root'].matrix_local.copy()
pivot = rig.data.bones['pelvis'].head_local.copy()
death = bpy.data.actions.new('Monkey_Anim_v02_Death')
death.use_fake_user = True
rig.animation_data.action = death
death_samples = []
fk_bridge = {}


def levels():
    result = {}
    graph = bpy.context.evaluated_depsgraph_get()
    for ob in characters:
        evaluated = ob.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        result[ob.name] = min((ob.matrix_world @ vertex.co).z for vertex in mesh.vertices)
        evaluated.to_mesh_clear()
    return result


for frame in range(1, 66):
    scene.frame_set(frame)
    u = (frame-1)/64
    for pose in rig.pose.bones:
        pose.location = (0, 0, 0)
        pose.rotation_euler = (0, 0, 0)
    crouch = ramp(u, .02, .30)
    release = ramp(u, 22/64, .78)
    fall = ramp(u, .30, .78)
    settle = ramp(u, .78, .87)
    roll = .05*crouch+1.48*fall-.05*settle
    root_translation = Vector((.16*fall, .015*crouch, -.15*crouch-.10*fall))
    rig['foot_ik_enabled'] = 1.0 if frame <= 22 else 0.0
    rig['face_expression'] = 0 if frame < 4 else 2 if frame < 12 else 3
    rig['face_blink'] = 0.0
    rig.pose.bones['chest'].rotation_euler.x = .12*crouch-.04*fall
    rig.pose.bones['spine'].rotation_euler.x = .06*crouch
    rig.pose.bones['head'].rotation_euler.x = .10*crouch-.18*fall
    rig.pose.bones['head'].rotation_euler.z = 1.10*fall
    for sign, side in [(-1, 'L'), (1, 'R')]:
        rig.pose.bones['upper_arm_'+side].rotation_euler.x = -.28*crouch-.10*fall
        rig.pose.bones['upper_arm_'+side].rotation_euler.z = sign*.60*fall
        rig.pose.bones['forearm_'+side].rotation_euler.x = -.30*crouch-.15*fall
        rig.pose.bones['thigh_'+side].rotation_euler.x = .30*release
        rig.pose.bones['shin_'+side].rotation_euler.x = -.85*release
        rig.pose.bones['foot_'+side].rotation_euler.x = .10*release
    if frame > 22:
        for side in ['L', 'R']:
            for prefix, final_angle in [('thigh_', .30), ('shin_', -.85), ('foot_', .10)]:
                name = prefix+side
                location, quaternion = fk_bridge[name]
                final = Euler((final_angle, 0, 0), 'XYZ').to_quaternion()
                rig.pose.bones[name].rotation_euler = quaternion.slerp(final, release).to_euler('XYZ')
                rig.pose.bones[name].location = location*(1-release)
    tail_fall = ramp(u, .38, .85)
    rig.pose.bones['tail_0'].rotation_euler.y = -1.15*tail_fall
    for index in range(1, 5):
        rig.pose.bones['tail_'+str(index)].rotation_euler.x = .05*tail_fall
        rig.pose.bones['tail_'+str(index)].rotation_euler.y = -.05*tail_fall

    def set_root():
        rotation = Matrix.Rotation(roll, 4, 'Y') @ Matrix.Rotation(.08*crouch, 4, 'X')
        transform = Matrix.Translation(root_translation) @ Matrix.Translation(pivot)
        transform = transform @ rotation @ Matrix.Translation(-pivot)
        rig.pose.bones['root'].matrix = transform @ root_rest
        # Let the broad skull/torso support the body rather than balancing on an ear.
        rig.pose.bones['head'].location = (0, 0, 0)
        bpy.context.view_layer.update()
        head_matrix = rig.pose.bones['head'].matrix.copy()
        head_matrix.translation.z -= .35*fall
        rig.pose.bones['head'].matrix = head_matrix

    set_root()
    bpy.context.view_layer.update()
    # Hold the ankle controls in world space during the initial collapse.
    for name, matrix in controls.items():
        target = matrix.copy()
        if name.startswith('foot_ik'):
            target.translation.z -= .0023128
        rig.pose.bones[name].matrix = target
    bpy.context.view_layer.update()
    for iteration in range(3):
        lowest = min(levels().values())
        if abs(lowest) < 1e-6:
            break
        root_translation.z -= lowest
        set_root()
        bpy.context.view_layer.update()
        if rig['foot_ik_enabled'] > .001:
            for name, matrix in controls.items():
                target = matrix.copy()
                if name.startswith('foot_ik'):
                    target.translation.z -= .0023128
                rig.pose.bones[name].matrix = target
            bpy.context.view_layer.update()
    heights = levels()
    if frame == 22:
        # Bake the last planted IK solution before releasing the feet, avoiding
        # a mismatched FK pose and the artificial vertical correction it causes.
        for side in ['L', 'R']:
            for prefix in ['thigh_', 'shin_', 'foot_']:
                name = prefix+side
                pose = rig.pose.bones[name]
                basis = pose.bone.matrix_local.inverted() @ pose.parent.bone.matrix_local
                basis = basis @ pose.parent.matrix.inverted() @ pose.matrix
                fk_bridge[name] = (basis.translation.copy(), basis.to_quaternion())
    death_samples.append({'frame': frame, 'minimum': min(heights.values()),
                          'head_minimum': heights[head.name], 'body_minimum': heights[body.name],
                          'root_height': rig.pose.bones['root'].matrix.translation.z,
                          'ik_influence': float(rig['foot_ik_enabled'])})
    for prop in ['foot_ik_enabled', 'face_expression', 'face_blink']:
        rig.keyframe_insert(data_path='["'+prop+'"]', frame=frame)
    for pose in rig.pose.bones:
        pose.keyframe_insert('location', frame=frame)
        pose.keyframe_insert('rotation_euler', frame=frame)

new_clips.append({'name': 'Death', 'action': death.name, 'start': 1, 'end': 65,
                  'duration_seconds': 64/24, 'loop': False, 'key_pose': 57,
                  'hold_from_frame': 57, 'phases': ['loss_of_balance', 'knees_buckle', 'side_fall', 'settle'],
                  'samples': death_samples})
preview_action = bpy.data.actions['Monkey_Anim_v02_Idle'].copy()
preview_action.name = 'Monkey_FacePreview_v02'
preview_action.use_fake_user = True
rig.animation_data.action = preview_action
for frame in range(1, 98):
    scene.frame_set(frame)
    rig['face_expression'] = 0 if frame < 25 else 1 if frame < 49 else 2 if frame < 73 else 3
    rig['face_blink'] = max(0, 1-abs(frame-13)/2) if frame < 25 else max(0, 1-abs(frame-37)/2) if frame < 49 else 0
    rig.keyframe_insert(data_path='["face_expression"]', frame=frame)
    rig.keyframe_insert(data_path='["face_blink"]', frame=frame)

# Use integer states without cross-state interpolation; eyelid closure stays smooth.
for action in [bpy.data.actions[clip['action']] for clip in new_clips]+[preview_action]:
    for layer_data in action.layers:
        for strip in layer_data.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    if curve.data_path in ['["face_expression"]', '["foot_ik_enabled"]']:
                        for key in curve.keyframe_points:
                            key.interpolation = 'CONSTANT'

scene.cycles.samples = 24
scene.render.resolution_x = scene.render.resolution_y = 900
camera = scene.camera


def render(name, target, scale, location=(4, -7, 3.6)):
    camera.location = location
    camera.rotation_euler = (Vector(target)-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = scale
    scene.render.filepath = str(OUT / 'Renders' / (name+'.png'))
    bpy.ops.render.render(write_still=True)


rig.animation_data.action = death
for frame in [1, 17, 29, 41, 53, 65]:
    scene.frame_set(frame)
    render('death_'+str(frame).zfill(3), (.45, .05, 1.0), 3.8)
rig.animation_data.action = preview_action
for name, frame in [('neutral', 1), ('blink', 13), ('happy', 29), ('hit', 55), ('death_face', 79)]:
    scene.frame_set(frame)
    render('face_'+name, (0, -.02, 1.654), 1.78, (2, -6, 3.0))
for source in (SOURCE.parent / 'Textures').glob('*.png'):
    shutil.copy2(source, OUT / 'Textures' / source.name)
for image in bpy.data.images:
    if image.packed_file:
        image.filepath_raw = '//Textures/'+image.name+('.png' if not image.name.endswith('.png') else '')
rig.animation_data.action = bpy.data.actions['Monkey_Anim_v02_Idle']
scene.frame_start, scene.frame_end, scene.render.fps = 1, 49, 24
scene.frame_set(1)
scene['animation_stage'] = 'staged side-collapse and four UV face expressions with eyelid closure'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Woodland_Monkey_Animation_v02.blend'))
manifest = {'source': str(SOURCE.relative_to(ROOT)), 'source_sha256': source_hash,
            'source_unchanged': hashlib.sha256(SOURCE.read_bytes()).hexdigest() == source_hash,
            'fps': 24, 'clips': new_clips, 'face_preview': preview_action.name,
            'face_properties': {'face_expression': {'0': 'Neutral', '1': 'Happy', '2': 'Hit', '3': 'Death'},
                                'face_blink': [0, 1]},
            'face_maps': {name: image.name for name, image in maps.items()}, 'runtime_integrated': False}
(OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
print('MONKEY_DEATH_FACES_COMPLETE', flush=True)
