"""Reopen v05: preserve v02 faces/clips and verify forward death direction/contact."""
import bpy
import hashlib
import json
import math
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v05'
manifest = json.loads((OUT / 'manifest.json').read_text(encoding='utf-8'))
source = ROOT / manifest['source']
assert hashlib.sha256(source.read_bytes()).hexdigest() == manifest['source_sha256']
bpy.ops.wm.open_mainfile(filepath=str(source))
source_rig = bpy.data.objects['Monkey_Rig_v06']
source_head = bpy.data.objects['Simple rounded A head']
head_coords = [tuple(vertex.co) for vertex in source_head.data.vertices]
head_uvs = [tuple(loop.uv) for loop in source_head.data.uv_layers.active.data]
def action_signature(action):
    return [(fc.data_path, fc.array_index,
             [(tuple(k.co), k.interpolation) for k in fc.keyframe_points])
            for layer in action.layers for strip in layer.strips
            for bag in strip.channelbags for fc in bag.fcurves]

source_signatures = {}
source_samples = {}
for clip in manifest['clips']:
    if clip['name'] == 'Death':
        continue
    source_rig.animation_data.action = bpy.data.actions[clip['action']]
    source_signatures[clip['action']] = action_signature(source_rig.animation_data.action)
    for frame in [1, clip['key_pose'], clip['end']]:
        bpy.context.scene.frame_set(frame)
        body = bpy.data.objects['Unified sculpted body']
        evaluated = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        source_samples[(clip['name'], frame)] = [body.matrix_world @ mesh.vertices[index].co
                                                 for index in range(0, len(mesh.vertices), 19)]
        evaluated.to_mesh_clear()
bpy.ops.wm.open_mainfile(filepath=str(OUT / 'Woodland_Monkey_Animation_v05.blend'))
rig = bpy.data.objects['Monkey_Rig_v06']
head = bpy.data.objects['Simple rounded A head']
body = bpy.data.objects['Unified sculpted body']
assert head_coords == [tuple(vertex.co) for vertex in head.data.vertices]
assert head_uvs == [tuple(loop.uv) for loop in head.data.uv_layers.active.data]
characters = [ob for ob in bpy.context.scene.objects if ob.type == 'MESH'
              and any(mod.type == 'ARMATURE' for mod in ob.modifiers)]
unchanged_error = 0
for clip in manifest['clips']:
    if clip['name'] == 'Death':
        continue
    rig.animation_data.action = bpy.data.actions[clip['action']]
    assert source_signatures[clip['action']] == action_signature(rig.animation_data.action)
    for frame in [1, clip['key_pose'], clip['end']]:
        bpy.context.scene.frame_set(frame)
        evaluated = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        current = [body.matrix_world @ mesh.vertices[index].co for index in range(0, len(mesh.vertices), 19)]
        previous = source_samples[(clip['name'], frame)]
        unchanged_error = max(unchanged_error, max((a-b).length for a, b in zip(previous, current)))
        evaluated.to_mesh_clear()
# Skin/IK reevaluation differs by a few float32 ULPs; action keys must match exactly.
assert unchanged_error < 1e-5, unchanged_error
death = next(clip for clip in manifest['clips'] if clip['name'] == 'Death')
rig.animation_data.action = bpy.data.actions[death['action']]
minimum = 1e9
ground_error = 0
hold_reference = None
hold_error = 0
max_frame_step = 0
previous = None
final_contacts = {}
for frame in range(1, 80):
    bpy.context.scene.frame_set(frame)
    graph = bpy.context.evaluated_depsgraph_get()
    sample = []
    lowest = 1e9
    for ob in characters:
        evaluated = ob.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        points = [ob.matrix_world @ vertex.co for vertex in mesh.vertices]
        assert all(math.isfinite(value) for point in points for value in point)
        contact = min(point.z for point in points)
        lowest = min(lowest, contact)
        sample.extend(points[::19])
        if frame == 79:
            final_contacts[ob.name] = contact
        evaluated.to_mesh_clear()
    minimum = min(minimum, lowest)
    ground_error = max(ground_error, abs(lowest))
    if previous is not None:
        max_frame_step = max(max_frame_step, max((a-b).length for a, b in zip(previous, sample)))
    previous = sample
    if frame >= death['hold_from_frame']:
        if hold_reference is None:
            hold_reference = sample
        hold_error = max(hold_error, max((a-b).length for a, b in zip(hold_reference, sample)))
assert minimum > -.002, minimum
assert ground_error < .003, ground_error
assert hold_error < 1e-4, hold_error
assert final_contacts[body.name] < .03, final_contacts
assert final_contacts[head.name] < .03, final_contacts
assert max_frame_step < .25, max_frame_step
rig.animation_data.action = None
tree = head.data.materials[0].node_tree
state = next(node for node in tree.nodes if node.type == 'VALUE' and node.label == 'face_expression')
blink = next(node for node in tree.nodes if node.type == 'VALUE' and node.label == 'face_blink')
for expression in range(4):
    rig['face_expression'] = expression
    rig['face_blink'] = .65 if expression < 2 else 0
    rig.update_tag()
    bpy.context.view_layer.update()
    assert abs(state.outputs[0].default_value-expression) < .001
    assert abs(blink.outputs[0].default_value-rig['face_blink']) < .001
for name in manifest['face_maps'].values():
    image = bpy.data.images[name]
    assert image.packed_file and tuple(image.size) == (2048, 2048), name
assert len(list((OUT / 'Renders').glob('*.png'))) == 8
# Re-evaluate the final death pose after the facial-controller exercise.
rig.animation_data.action = bpy.data.actions[death['action']]
bpy.context.scene.frame_set(79)
up = (rig.pose.bones['root'].matrix @ rig.data.bones['root'].matrix_local.inverted()).to_3x3() @ Vector((0, 0, 1))
assert abs(up.x) < .001 and up.y < -.90 and abs(up.z) < .45, tuple(up)
evaluated = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
mesh = evaluated.to_mesh()
limb_contacts = {name: min((body.matrix_world @ mesh.vertices[i].co).z for i in indices)
                 for name, indices in manifest['relaxation']['contact_regions'].items()}
evaluated.to_mesh_clear()
assert all(-.002 < distance < .025 for distance in limb_contacts.values()), limb_contacts
bpy.context.scene.frame_set(26)
knee_heights = {side: rig.pose.bones['shin_'+side].head.z for side in ['L', 'R']}
evaluated = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
mesh = evaluated.to_mesh()
knee_surface = {}
for side in ['L', 'R']:
    rest_knee = rig.data.bones['shin_'+side].head_local
    region = [v.index for v in body.data.vertices
              if ((body.matrix_world @ v.co)-rest_knee).length < .19]
    assert region
    knee_surface[side] = min((body.matrix_world @ mesh.vertices[i].co).z for i in region)
evaluated.to_mesh_clear()
print('KNEE_SURFACE', knee_surface, flush=True)
assert max(knee_surface.values()) < .04, knee_surface
result = {'kneeling_surface_heights': knee_surface, 'kneeling_bone_heights': knee_heights, 'limb_ground_distances': limb_contacts, 'forward_direction_verified': True, 'final_up_world': list(up), 'native_reopen': True, 'source_unchanged': True, 'head_mesh_uv_unchanged': True,
          'six_body_clips_max_sample_error': unchanged_error, 'death_frames_evaluated': 79,
          'minimum_world_z': minimum, 'maximum_ground_contact_error': ground_error,
          'death_hold_error': hold_error, 'max_per_frame_sample_movement': max_frame_step,
          'final_body_ground_distance': final_contacts[body.name],
          'final_head_ground_distance': final_contacts[head.name],
          'four_expression_controls': True, 'blink_control': True,
          'face_maps_packed': 6, 'game_runtime_verified': False}
(OUT / 'validation.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
print('MONKEY_FORWARD_DEATH_VALIDATED', json.dumps(result), flush=True)
