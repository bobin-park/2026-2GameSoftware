"""Fit relaxed prone limbs against the actual skinned surface."""
import bpy
from mathutils import Matrix


def relax_prone(rig, body, characters, action, pivot, root_rest):
    scene = bpy.context.scene
    scene.frame_set(57)
    groups = {}
    for side in ['L', 'R']:
        for part in ['hand', 'foot']:
            prefixes = ('finger_'+side, 'thumb_'+side) if part == 'hand' else ('toe_'+side, 'hallux_'+side)
            ids = {g.index for g in body.vertex_groups if g.name == part+'_'+side or g.name.startswith(prefixes)}
            groups[part+'_'+side] = [v.index for v in body.data.vertices
                                    if sum(g.weight for g in v.groups if g.group in ids) > .5]
    assert all(groups.values()), {k: len(v) for k, v in groups.items()}
    original = {p.name: p.rotation_euler.copy() for p in rig.pose.bones}
    base_root = rig.pose.bones['root'].matrix.copy()
    parameters = [('root_pitch', 0), ('head', 0), ('neck', 0)]
    for side in ['L', 'R']:
        parameters += [(name+'_'+side, axis) for name in
                       ['upper_arm', 'forearm', 'thigh', 'shin', 'foot'] for axis in [0, 1, 2]]
    values = [0.0]*len(parameters)

    def evaluate(values, contacts_only=False):
        rig.pose.bones['root'].matrix = base_root
        for name, rotation in original.items():
            if name != 'root':
                rig.pose.bones[name].rotation_euler = rotation
        for (name, axis), value in zip(parameters, values):
            if name == 'root_pitch':
                center = base_root @ root_rest.inverted() @ pivot
                rig.pose.bones['root'].matrix = Matrix.Translation(center) @ Matrix.Rotation(value, 4, 'X') @ Matrix.Translation(-center) @ base_root
            else:
                rig.pose.bones[name].rotation_euler[axis] += value
        bpy.context.view_layer.update()
        graph = bpy.context.evaluated_depsgraph_get()
        minimum = 1e9
        contacts = {}
        for ob in characters:
            evaluated = ob.evaluated_get(graph)
            mesh = evaluated.to_mesh()
            heights = [(ob.matrix_world @ v.co).z for v in mesh.vertices]
            minimum = min(minimum, min(heights))
            if ob == body:
                contacts = {name: min(heights[i] for i in indices) for name, indices in groups.items()}
                contacts['torso'] = min(heights[i] for i, v in enumerate(body.data.vertices)
                                        if abs((body.matrix_world @ v.co).x) < .22 and .8 < (body.matrix_world @ v.co).z < 1.25)
            evaluated.to_mesh_clear()
        contacts = {name: height-minimum for name, height in contacts.items()}
        if contacts_only:
            return contacts
        return sum((height-.004)**2 for height in contacts.values()) + .00002*sum(v*v for v in values)

    best = evaluate(values)
    for step in [.24, .12, .06, .03, .015]:
        for sweep in range(4):
            changed = False
            for index, (name, axis) in enumerate(parameters):
                candidates = []
                for direction in [-1, 1]:
                    trial = values.copy()
                    trial[index] += direction*step
                    if abs(trial[index]) > (.40 if name == 'root_pitch' else 1.35):
                        continue
                    candidates.append((evaluate(trial), trial))
                if candidates:
                    score, trial = min(candidates, key=lambda item: item[0])
                    if score < best:
                        best, values = score, trial
                        changed = True
            if not changed:
                break
    contacts = evaluate(values, True)
    print('RELAXED_FINAL_CONTACTS', contacts, 'DELTAS', values, flush=True)
    for frame in range(23, 66):
        scene.frame_set(frame)
        t = max(0, min(1, (frame-23)/30))
        weight = t*t*(3-2*t)
        root = rig.pose.bones['root']
        matrix = root.matrix.copy()
        center = matrix @ root_rest.inverted() @ pivot
        root.matrix = Matrix.Translation(center) @ Matrix.Rotation(values[0]*weight, 4, 'X') @ Matrix.Translation(-center) @ matrix
        for (name, axis), value in zip(parameters[1:], values[1:]):
            rig.pose.bones[name].rotation_euler[axis] += value*weight
        bpy.context.view_layer.update()
        graph = bpy.context.evaluated_depsgraph_get()
        low = 1e9
        for ob in characters:
            evaluated = ob.evaluated_get(graph)
            mesh = evaluated.to_mesh()
            low = min(low, min((ob.matrix_world @ v.co).z for v in mesh.vertices))
            evaluated.to_mesh_clear()
        matrix = root.matrix.copy()
        matrix.translation.z -= low
        root.matrix = matrix
        bpy.context.view_layer.update()
        for pose in rig.pose.bones:
            pose.keyframe_insert('location', frame=frame)
            pose.keyframe_insert('rotation_euler', frame=frame)
    return {'contact_regions': groups, 'final_contacts': contacts,
            'parameter_deltas': values, 'parameters': parameters}
