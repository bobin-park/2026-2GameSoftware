"""Build a separate grizzly deformation/IK review source; never modify the approved sculpt."""
import hashlib
import json
import math
from pathlib import Path

import bpy
from mathutils import Vector
from mathutils.kdtree import KDTree

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Grizzly3D_v01/Woodland_Grizzly_3D_v01.blend'
OUT = ROOT / 'Art/Blender/Grizzly3D_Rig_v01'
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'Renders').mkdir(exist_ok=True)
source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene = bpy.context.scene
body = bpy.data.objects['Grizzly continuous sculpted body']
meshes = list(bpy.data.collections['Grizzly_Export_Visuals'].objects)
guides = list(bpy.data.collections['Coat_Ink_Guides_BAKE_LATER'].objects)
rig_data = bpy.data.armatures.new('Grizzly anatomy skeleton v01')
rig = bpy.data.objects.new('Grizzly_Rig_v01', rig_data)
scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active = rig
rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
segments = {}


def bone(name, head, tail, parent=None, deform=True):
    item = rig_data.edit_bones.new(name)
    item.head = head
    item.tail = tail
    item.use_deform = deform
    if parent:
        item.parent = rig_data.edit_bones[parent]
    if deform:
        segments[name] = (Vector(head), Vector(tail))
    return item


bone('CTRL_root', (0, 0, 0), (0, 0, .4), deform=False)
bone('pelvis', (0, 1.02, 1.25), (0, .55, 1.42), 'CTRL_root')
bone('spine', (0, .55, 1.42), (0, -.15, 1.65), 'pelvis')
bone('chest', (0, -.15, 1.65), (0, -.70, 1.80), 'spine')
bone('neck', (0, -.70, 1.80), (0, -1.18, 1.88), 'chest')
bone('head', (0, -1.18, 1.88), (0, -2.05, 1.70), 'neck')
bone('jaw', (0, -1.63, 1.36), (0, -2.27, 1.15), 'head')
for sign, side in [(-1, 'L'), (1, 'R')]:
    bone('ear.' + side, (sign * .53, -1.12, 2.15), (sign * .56, -1.12, 2.47), 'head')
    for limb in ['fore', 'hind']:
        if limb == 'fore':
            top = (sign * .66, -.25, 1.65)
            knee = (sign * .86, -.52, .94)
            ankle = (sign * .96, -1.08, .29)
            toe = (sign * .96, -1.55, .18)
            parent = 'chest'
            pole = (sign * 1.05, .70, .9)
        else:
            top = (sign * .59, .98, 1.23)
            knee = (sign * .70, 1.35, .60)
            ankle = (sign * .72, 1.12, .20)
            toe = (sign * .72, .72, .12)
            parent = 'pelvis'
            pole = (sign * .85, 2.4, .65)
        prefix = limb + '.' + side
        bone(prefix + '.upper', top, knee, parent)
        bone(prefix + '.lower', knee, ankle, prefix + '.upper')
        bone(prefix + '.paw', ankle, toe, prefix + '.lower')
        bone('CTRL_' + prefix + '.IK', ankle, toe, 'CTRL_root', False)
        bone('CTRL_' + prefix + '.pole', pole, Vector(pole) + Vector((0, 0, .2)), 'CTRL_root', False)
bpy.ops.object.mode_set(mode='OBJECT')
rig.show_in_front = True
rig_data.display_type = 'OCTAHEDRAL'


def distance(point, start, end):
    delta = end - start
    factor = max(0, min(1, (point - start).dot(delta) / delta.length_squared))
    return (point - start - delta * factor).length


def weights(point):
    x, y, z = point
    side = 'R' if x >= 0 else 'L'
    if y < -1.20 and z > .85 and abs(x) < .78:
        candidates = ['head', 'neck']
    elif abs(x) > .43 and z < 1.30:
        limb = 'fore' if y < .25 else 'hind'
        candidates = [limb + '.' + side + suffix for suffix in ['.upper', '.lower', '.paw']]
        candidates += ['chest' if limb == 'fore' else 'pelvis'] if z > .8 else []
    else:
        candidates = ['pelvis', 'spine', 'chest', 'neck', 'head']
    ranked = sorted((distance(point, *segments[name]), name) for name in candidates)[:3]
    values = [(name, math.exp(-dist * dist / .12)) for dist, name in ranked]
    total = sum(value for _, value in values)
    return [(name, value / total) for name, value in values]


body_weights = [weights(body.matrix_world @ vertex.co) for vertex in body.data.vertices]
tree = KDTree(len(body.data.vertices))
for vertex in body.data.vertices:
    tree.insert(body.matrix_world @ vertex.co, vertex.index)
tree.balance()
lower_names = ('Lower jaw', 'Ochre lower lip', 'Recessed muted tongue', 'Lower canine', 'Lower incisor')
all_meshes = list(dict.fromkeys(meshes + guides))
for obj in all_meshes:
    if obj.type != 'MESH':
        continue
    obj.vertex_groups.clear()
    groups = {name: obj.vertex_groups.new(name=name) for name in segments}
    for vertex in obj.data.vertices:
        point = obj.matrix_world @ vertex.co
        if obj == body:
            influence = body_weights[vertex.index]
        elif obj.name.startswith(lower_names):
            influence = [('jaw', 1.0)]
        elif 'ear' in obj.name:
            influence = [('ear.' + ('L' if point.x < 0 else 'R'), 1.0)]
        elif point.y < -1.65 and point.z > 1.0:
            influence = [('head', 1.0)]
        else:
            _, index, _ = tree.find(point)
            influence = body_weights[index]
        for name, value in influence:
            groups[name].add([vertex.index], value, 'REPLACE')
    modifier = obj.modifiers.new('Grizzly skin deformation', 'ARMATURE')
    modifier.object = rig
    modifier.use_deform_preserve_volume = True

# IK targets start exactly at the ankle. Pole controls are available but unbound
# until an animator chooses the bend plane; avoid a rest-pose pole snap.
for side in ['L', 'R']:
    for limb in ['fore', 'hind']:
        prefix = limb + '.' + side
        constraint = rig.pose.bones[prefix + '.lower'].constraints.new('IK')
        constraint.name = 'Two segment nonstretch foot IK'
        constraint.target = rig
        constraint.subtarget = 'CTRL_' + prefix + '.IK'
        constraint.chain_count = 2
        constraint.use_stretch = False
        rig.pose.bones[prefix + '.upper'].ik_stretch = 0
        rig.pose.bones[prefix + '.lower'].ik_stretch = 0
        rotation = rig.pose.bones[prefix + '.paw'].constraints.new('COPY_ROTATION')
        rotation.name = 'Independent paw orientation'
        rotation.target = rig
        rotation.subtarget = 'CTRL_' + prefix + '.IK'
        rotation.owner_space = 'WORLD'
        rotation.target_space = 'WORLD'
rig['pole_controls'] = 'Optional unbound bend-plane handles; IK uses rest bend plane'
rig['scope'] = 'Rig review only; no game export or production animation'
scene['scope'] = rig['scope']
output = OUT / 'Woodland_Grizzly_Rig_v01.blend'
bpy.ops.wm.save_as_mainfile(filepath=str(output))

scene.render.resolution_x = 900
scene.render.resolution_y = 900
scene.render.resolution_percentage = 100
for name in ['rest', 'forepaw-lift', 'head-jaw']:
    for pose in rig.pose.bones:
        pose.location = (0, 0, 0)
        pose.rotation_mode = 'XYZ'
        pose.rotation_euler = (0, 0, 0)
    if name == 'forepaw-lift':
        # Convert desired world offset to the target bone's local coordinates.
        target = rig.pose.bones['CTRL_fore.R.IK']
        target.location = target.bone.matrix_local.to_3x3().inverted() @ Vector((0, -.20, .45))
    if name == 'head-jaw':
        rig.pose.bones['head'].rotation_euler.y = .22
        rig.pose.bones['jaw'].rotation_euler.x = .14
    bpy.context.view_layer.update()
    scene.render.filepath = str(OUT / 'Renders' / (name + '.png'))
    bpy.ops.render.render(write_still=True)

mesh_names = [obj.name for obj in all_meshes]
# Reopen neutral source and validate persisted weights, finite deformation and IK reach.
bpy.ops.wm.open_mainfile(filepath=str(output))
rig = bpy.data.objects['Grizzly_Rig_v01']
count = 0
for object_name in mesh_names:
    current = bpy.data.objects[object_name]
    for vertex in current.data.vertices:
        total = sum(group.weight for group in vertex.groups)
        assert abs(total - 1) < .0001, (current.name, vertex.index, total)
        assert len(vertex.groups) <= 3
        count += 1
    evaluated = current.evaluated_get(bpy.context.evaluated_depsgraph_get())
    assert all(math.isfinite(value) for vertex in evaluated.data.vertices for value in vertex.co)
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest() == source_hash
target = rig.pose.bones['CTRL_fore.R.IK']
target.location = target.bone.matrix_local.to_3x3().inverted() @ Vector((0, -.20, .45))
bpy.context.view_layer.update()
foot_error = (rig.pose.bones['fore.R.lower'].tail - target.head).length
assert foot_error < .02, foot_error
report = dict(source_sha256=source_hash, bones=len(rig.data.bones), weighted_vertices=count,
              normalized_weights=True, maximum_influences=3, runtime_verified=False,
              animation_created=False, source_unchanged=True, lifted_forepaw_ik_error=foot_error)
(OUT / 'validation.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
print('GRIZZLY_RIG_VALIDATION_OK', report, flush=True)
