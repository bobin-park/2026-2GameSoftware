"""Create a separate reduced mesh from approved v06; preserve the source file."""
import bpy
import bmesh
import hashlib
import json
import math
import shutil
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Monkey3D_v06/Woodland_Monkey_3D_v06.blend'
OUT = ROOT / 'Art/Blender/Monkey3D_GameMesh_v01'
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'Textures').mkdir(exist_ok=True)
(OUT / 'Renders').mkdir(exist_ok=True)
source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
rig.animation_data.action = bpy.data.actions['Monkey_v06_Idle']
scene.frame_set(1)
rig.data.pose_position = 'REST'
characters = [ob for ob in scene.objects if ob.type == 'MESH'
              and any(mod.type == 'ARMATURE' for mod in ob.modifiers)]
source_meshes = {ob.name: ob.data.copy() for ob in characters}
original_groups = {ob.name: [group.name for group in ob.vertex_groups] for ob in characters}


def counts(mesh):
    mesh.calc_loop_triangles()
    return {'vertices': len(mesh.vertices), 'triangles': len(mesh.loop_triangles)}


def mesh_surface(mesh, matrix):
    return BVHTree.FromPolygons([matrix @ vertex.co for vertex in mesh.vertices],
                               [list(poly.vertices) for poly in mesh.polygons])


def surface_error(a, b, matrix, sample_budget=10000):
    errors = []
    for first, second in [(a, b), (b, a)]:
        tree = mesh_surface(second, matrix)
        step = max(1, len(first.vertices) // sample_budget)
        for vertex_index in range(0, len(first.vertices), step):
            vertex = first.vertices[vertex_index]
            found = tree.find_nearest(matrix @ vertex.co)
            assert found[0] is not None
            errors.append(found[3])
    errors.sort()
    return {'sampled_vertices': len(errors), 'max': max(errors),
            'p95': errors[int(.95*(len(errors)-1))],
            'rms': math.sqrt(sum(value*value for value in errors)/len(errors))}


def normalize_weights(ob):
    maximum = 0
    for vertex in ob.data.vertices:
        groups = sorted([(group.group, group.weight) for group in vertex.groups
                         if group.weight > 1e-7], key=lambda pair: pair[1], reverse=True)
        keep = groups[:8]
        total = sum(weight for index, weight in keep)
        assert total > 0, (ob.name, vertex.index)
        for group in list(vertex.groups):
            ob.vertex_groups[group.group].remove([vertex.index])
        for index, weight in keep:
            ob.vertex_groups[index].add([vertex.index], weight/total, 'REPLACE')
        maximum = max(maximum, len(keep))
    return maximum


report = {'source': str(SOURCE.relative_to(ROOT)), 'source_sha256': source_hash,
          'method': 'adaptive collapse simplification; preserves joint density, not manual quad retopology',
          'bones': len(rig.data.bones), 'runtime_integrated': False,
          'meshes': {}, 'source_unchanged': False}

for ob in characters:
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    before = counts(ob.data)
    ratio = 1.0
    protected = None
    if ob.name == 'Unified sculpted body':
        ratio = .25
        protected = ob.vertex_groups.new(name='TEMP_simplification_density')
        joints = [rig.matrix_world @ rig.data.bones[name].head_local
                  for name in ['forearm_L', 'forearm_R', 'hand_L', 'hand_R',
                               'shin_L', 'shin_R', 'foot_L', 'foot_R',
                               'upper_arm_L', 'upper_arm_R', 'thigh_L', 'thigh_R']]
        for vertex in ob.data.vertices:
            point = ob.matrix_world @ vertex.co
            distance = min((point-joint).length for joint in joints)
            # Lower collapse influence retains more samples around joint bends.
            influence = .10 + .90*min(1, (distance/.15)**2)
            if point.z < .20 or abs(point.x) > .59:
                influence = min(influence, .15)
            protected.add([vertex.index], influence, 'REPLACE')
    elif ob.name.startswith('Simple rounded ear') or ob.name.startswith('Simple cream ear'):
        ratio = .55
    elif ob.name == 'Tapered prehensile tail':
        ratio = .70
    elif ob.name == 'Single soft forelock':
        ratio = .75
    # The approved facial surface and its baked UV paint remain unchanged.
    if ratio < 1:
        modifier = ob.modifiers.new('Game mesh density reduction', 'DECIMATE')
        modifier.decimate_type = 'COLLAPSE'
        modifier.ratio = ratio
        modifier.use_collapse_triangulate = True
        if protected:
            modifier.vertex_group = protected.name
            modifier.vertex_group_factor = 1
            # Preserve the actual source asymmetry instead of forcing a mirror.
            modifier.use_symmetry = False
        bpy.ops.object.modifier_move_to_index(modifier=modifier.name, index=0)
        bpy.ops.object.modifier_apply(modifier=modifier.name)
    if protected:
        ob.vertex_groups.remove(ob.vertex_groups['TEMP_simplification_density'])
    maximum = normalize_weights(ob)
    error = surface_error(source_meshes[ob.name], ob.data, ob.matrix_world)
    report['meshes'][ob.name] = {'before': before, 'after': counts(ob.data),
                                'rest_surface_error_world_units': error,
                                'max_bone_influences': maximum,
                                'uv_layers': len(ob.data.uv_layers)}
    assert ob.data.uv_layers
    assert error['max'] < .015, (ob.name, error)

# Keep private reference objects only during comparison; they are never saved.
reference = []
for ob in characters:
    old = bpy.data.objects.new('TEMP_REFERENCE_'+ob.name, source_meshes[ob.name])
    scene.collection.objects.link(old)
    old.matrix_world = ob.matrix_world.copy()
    for name in original_groups[ob.name]:
        old.vertex_groups.new(name=name)
    modifier = old.modifiers.new('Reference skin', 'ARMATURE')
    modifier.object = rig
    reference.append((ob, old))

# Bake the original smooth vertex-painted boundary into the reduced body's UVs.
# Without this transfer, collapsing a broad belly triangle blurs the cream mask.
low, high = next((ob, old) for ob, old in reference if ob.name == 'Unified sculpted body')
bpy.ops.object.select_all(action='DESELECT')
low.select_set(True)
bpy.context.view_layer.objects.active = low
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=.004)
bpy.ops.object.mode_set(mode='OBJECT')
source_material = high.data.materials[0]
high_material = source_material.copy()
high.data.materials[0] = high_material
nodes, links = high_material.node_tree.nodes, high_material.node_tree.links
bsdf = nodes.get('Principled BSDF')
color_socket = bsdf.inputs['Base Color'].links[0].from_socket
output = next(node for node in nodes if node.type == 'OUTPUT_MATERIAL')
emission = nodes.new('ShaderNodeEmission')
links.new(color_socket, emission.inputs['Color'])
links.new(emission.outputs[0], output.inputs['Surface'])
target_material = source_material.copy()
target_material.name = 'Game body baked cream boundary'
low.data.materials[0] = target_material
baked = bpy.data.images.new('Monkey_Game_Body_BaseColor', width=2048, height=2048)
target_node = target_material.node_tree.nodes.new('ShaderNodeTexImage')
target_node.image = baked
target_material.node_tree.nodes.active = target_node
high.select_set(True)
scene.cycles.samples = 1
scene.render.bake.use_selected_to_active = True
scene.render.bake.cage_extrusion = .025
scene.render.bake.max_ray_distance = .065
bpy.ops.object.bake(type='EMIT', margin=12)
scene.render.bake.use_selected_to_active = False
baked.filepath_raw = str(OUT / 'Textures/Monkey_Game_Body_BaseColor.png')
baked.file_format = 'PNG'
baked.save()
baked.pack()
target_material.node_tree.links.new(target_node.outputs['Color'],
                                    target_material.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
high.data.materials[0] = source_material
bpy.data.materials.remove(high_material)
report['body_color_transfer'] = 'original high resolution body material baked to new 2048px UV texture'

rig.data.pose_position = 'POSE'
report['pose_surface_comparisons'] = []
for action_name in ['Monkey_v06_Idle', 'Monkey_v06_Walk']:
    rig.animation_data.action = bpy.data.actions[action_name]
    for frame in [1, 7, 13, 19, 25]:
        scene.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        values = {}
        for ob, old in reference:
            current_eval = ob.evaluated_get(graph)
            old_eval = old.evaluated_get(graph)
            current_mesh = current_eval.to_mesh()
            old_mesh = old_eval.to_mesh()
            values[ob.name] = surface_error(old_mesh, current_mesh, ob.matrix_world, 3000)
            current_eval.to_mesh_clear()
            old_eval.to_mesh_clear()
        report['pose_surface_comparisons'].append({'action': action_name, 'frame': frame,
                                                   'meshes': values})

scene.cycles.samples = 32
scene.render.resolution_x = scene.render.resolution_y = 1000
camera = scene.camera
views = [
    ('front', (4, -7, 3.6), (0, .16, 1.15), 3.05, 'Monkey_v06_Idle', 1),
    ('walk', (4, -7, 3.6), (0, .16, 1.15), 3.05, 'Monkey_v06_Walk', 7),
    ('rear', (-4, 7, 3.6), (0, .16, 1.15), 3.05, 'Monkey_v06_Idle', 1),
    ('face', (2, -6, 3.0), (0, -.02, 1.654), 1.78, 'Monkey_v06_Idle', 1),
]
for name, location, target, scale, action, frame in views:
    camera.location = location
    camera.rotation_euler = (Vector(target)-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = scale
    rig.animation_data.action = bpy.data.actions[action]
    scene.frame_set(frame)
    for mode in ['source', 'game']:
        for ob, old in reference:
            ob.hide_render = mode == 'source'
            old.hide_render = mode != 'source'
        scene.render.filepath = str(OUT / 'Renders' / (name+'_'+mode+'.png'))
        bpy.ops.render.render(write_still=True)

for ob, old in reference:
    ob.hide_render = False
    bpy.data.objects.remove(old, do_unlink=True)
for mesh in source_meshes.values():
    if mesh.users == 0:
        bpy.data.meshes.remove(mesh)
for image in bpy.data.images:
    if image.packed_file:
        name = Path(image.filepath_raw).name
        source = SOURCE.parent / 'Textures' / name
        if source.is_file():
            shutil.copy2(source, OUT / 'Textures' / name)
            image.filepath_raw = '//Textures/' + name
        elif image.name == 'Monkey_Game_Body_BaseColor':
            image.filepath_raw = '//Textures/Monkey_Game_Body_BaseColor.png'
rig.animation_data.action = bpy.data.actions['Monkey_v06_Idle']
scene.frame_set(1)
camera.location = (4, -7, 3.6)
camera.rotation_euler = (Vector((0, .16, 1.15))-camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.ortho_scale = 3.05
scene['mesh_stage'] = 'v06 approved silhouette, adaptive game mesh preparation v01'
scene['remaining_work'] = 'manual joint loop retopology where needed, IK, final animation, runtime integration'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Woodland_Monkey_GameMesh_v01.blend'))
report['before_total'] = {key: sum(row['before'][key] for row in report['meshes'].values())
                          for key in ['vertices', 'triangles']}
report['after_total'] = {key: sum(row['after'][key] for row in report['meshes'].values())
                         for key in ['vertices', 'triangles']}
report['source_unchanged'] = hashlib.sha256(SOURCE.read_bytes()).hexdigest() == source_hash
assert report['source_unchanged']
(OUT / 'mesh_report.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('GAME_MESH_PREPARATION_COMPLETE', json.dumps({key: report[key] for key in
      ['before_total', 'after_total', 'source_unchanged']}))
